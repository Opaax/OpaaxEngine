// Suite: the resource system, with BinaryResource (leaf, Placeholder) and a local composite
// ManifestResource (FailFast, loads sub-manifests): dedup, refcounting, stale handles,
// dependency release, cycles, fail policies, byte counts, Pin and TypeID.
#include <doctest.h>

#include "../TestTempDir.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/OpaaxTypes.h"
#include "Application/Services/IJobSystem.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourceView.hpp"
#include "Resources/BinaryResource.hpp"

using namespace Opaax;

namespace
{
    // -------------------------------------------------------------------------
    // Per-test temp workspace: a unique dir under the OS temp path, removed on
    // destruction. Files are written and loaded by the same path string, so the
    // string passed to Load matches the string interned for dedup / cycles.
    // -------------------------------------------------------------------------
    struct TempWorkspace
    {
        TestTempDir Dir{ "Resources" };

        OpaaxString PathOf(const OpaaxStringView InName) const { return Dir.Sub(InName); }

        OpaaxString Write(const OpaaxStringView InName, const OpaaxString& InContents) const
        {
            const OpaaxString lPath = Dir.Sub(InName);
            FileIO::WriteAllText(lPath, InContents);
            return lPath;
        }
    };

    /** A binary resource's bytes as text, without the spaces around it. */
    OpaaxString TrimmedText(const TDynArray<Uint8>& InBytes)
    {
        const OpaaxStringView lText(reinterpret_cast<const char*>(InBytes.data()), static_cast<Uint32>(InBytes.size()));
        return lText.Trim().ToString();
    }

    // -------------------------------------------------------------------------
    // ManifestResource — test-local composite. A text file of child manifest paths;
    // each child is hard-acquired through LoadContext (refs chain -> release cascades).
    // FailFast: a missing child or a cycle fails the whole load.
    // -------------------------------------------------------------------------
    struct ManifestResource
    {
        TDynArray<ResourceRef<ManifestResource>> Children;

        static constexpr EFailPolicy FailPolicy = EFailPolicy::FailFast;

        static TOptional<ManifestResource> Load(const char* InPath, LoadContext& InCtx)
        {
            TDynArray<Uint8> lBytes;
            if (!FileIO::ReadAllBytes(InPath, lBytes)) { return NullOpt; }

            // One child path per line.
            const OpaaxStringView lText(reinterpret_cast<const char*>(lBytes.data()),
                                        static_cast<Uint32>(lBytes.size()));
            ManifestResource      lManifest;
            for (Uint32 lStart = 0; lStart < lText.GetLength();)
            {
                const Int32       lBreak     = lText.Find('\n', lStart);
                const Uint32      lEnd       = (lBreak < 0) ? lText.GetLength() : static_cast<Uint32>(lBreak);
                const OpaaxString lChildPath = lText.SubString(lStart, lEnd - lStart).Trim().ToString();
                lStart = lEnd + 1;
                if (lChildPath.IsEmpty()) { continue; }

                ResourceRef<ManifestResource> lChild = InCtx.Acquire<ManifestResource>(lChildPath.CStr());
                if (!lChild) { return NullOpt; } // FailFast: cycle / missing child fails us
                lManifest.Children.push_back(Move(lChild));
            }
            return lManifest;
        }

        static ManifestResource Placeholder() { return ManifestResource{}; }
    };

    // -------------------------------------------------------------------------
    // GpuLikeResource — records the thread Load ran on, and counts Initialize calls (main thread).
    // -------------------------------------------------------------------------
    struct GpuLikeResource
    {
        ThreadId        LoadThread{};
        int             InitCount = 0;

        static constexpr EFailPolicy FailPolicy = EFailPolicy::Placeholder;

        static TOptional<GpuLikeResource> Load(const char* InPath, LoadContext& /*InCtx*/)
        {
            if (!FileSystem::IsFile(InPath)) { return NullOpt; }
            GpuLikeResource lRes;
            lRes.LoadThread = ThisThread::GetId();
            return lRes;
        }

        void Initialize() { ++InitCount; } // main-thread initialize
        static GpuLikeResource Placeholder() { return GpuLikeResource{}; }
    };

    // Runs completions and GC until no T is loading (bounded). Stands in for the engine loop.
    template<CResource T>
    void PumpUntilIdle(ResourceManager& InMgr, JobSystem& InJobs)
    {
        for (int i = 0; i < 100000 && InMgr.template GetLoadingCount<T>() != 0; ++i)
        {
            InJobs.DrainCompletions();
            InMgr.Update(0.0);
            ThisThread::YieldNow();
        }
    }
}

// =============================================================================
TEST_CASE("Resources: same path dedups to one slot; refcount tracks claims")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    const OpaaxString lFile = lWs.Write("a.bin", "hello"); // 5 bytes

    ResourceRef<BinaryResource> lRefA = lMgr.Load<BinaryResource>(lFile.CStr());
    ResourceRef<BinaryResource> lRefB = lMgr.Load<BinaryResource>(lFile.CStr());

    CHECK(lRefA.IsValid());
    CHECK(lRefA.GetHandle() == lRefB.GetHandle());       // one copy per unique path
    CHECK(lMgr.GetLoadedCount<BinaryResource>() == 1);
    CHECK(lMgr.Resolve(lRefA.GetHandle()) != nullptr);
    CHECK(lMgr.Resolve(lRefA.GetHandle())->Bytes.size() == 5);
}

// =============================================================================
TEST_CASE("Resources: releasing the last ref unloads; stale handle resolves safe")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    const OpaaxString              lFile = lWs.Write("a.bin", "hello");
    ResourceHandle<BinaryResource> lStale;

    {
        ResourceRef<BinaryResource> lRef = lMgr.Load<BinaryResource>(lFile.CStr());
        lStale = lRef.GetHandle();
        CHECK(lMgr.GetLoadedCount<BinaryResource>() == 1);
    } // last ref dropped -> deferred unload (graveyard)

    // One-frame grace: still loaded + resolvable to real bytes until the next pump.
    CHECK(lMgr.GetLoadedCount<BinaryResource>() == 1);
    CHECK(lMgr.Resolve(lStale) != nullptr);
    CHECK(lMgr.Resolve(lStale)->Bytes.size() == 5);

    lMgr.Update(0.0); // pump -> collect the graveyard
    CHECK(lMgr.GetLoadedCount<BinaryResource>() == 0);

    // Placeholder policy: a stale handle never dangles — it resolves to the (empty)
    // placeholder, not a crash and not the old bytes.
    BinaryResource* lResolved = lMgr.Resolve(lStale);
    CHECK(lResolved != nullptr);
    CHECK(lResolved->Bytes.empty());

    // Reload reuses the slot with a bumped generation, so the stale handle stays stale.
    ResourceRef<BinaryResource> lFresh = lMgr.Load<BinaryResource>(lFile.CStr());
    CHECK(lFresh.GetHandle().Slot == lStale.Slot);
    CHECK(lFresh.GetHandle().Generation != lStale.Generation);
    CHECK(lMgr.Resolve(lStale)->Bytes.empty());          // still placeholder for the old gen
    CHECK(lMgr.Resolve(lFresh.GetHandle())->Bytes.size() == 5);
}

// =============================================================================
TEST_CASE("Resources: a dedup Load during the grace window resurrects the slot")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    const OpaaxString              lFile = lWs.Write("g.bin", "grace");
    ResourceHandle<BinaryResource> lHandle;

    {
        ResourceRef<BinaryResource> lRef = lMgr.Load<BinaryResource>(lFile.CStr());
        lHandle = lRef.GetHandle();
    } // released -> graveyard, still Loaded until the next pump

    // Load before the pump dedups onto the still-live slot: same slot AND generation
    // (no reload, no generation bump) — the pending grave entry will simply no-op.
    ResourceRef<BinaryResource> lRevived = lMgr.Load<BinaryResource>(lFile.CStr());
    CHECK(lRevived.GetHandle() == lHandle);
    CHECK(lMgr.GetLoadedCount<BinaryResource>() == 1);

    lMgr.Update(0.0);                                    // grave entry sees refcount>0 -> skipped
    CHECK(lMgr.GetLoadedCount<BinaryResource>() == 1);   // survived — still referenced by lRevived
    CHECK(lMgr.Resolve(lHandle) != nullptr);
    CHECK(lMgr.Resolve(lHandle)->Bytes.size() == 5);
}

// =============================================================================
TEST_CASE("Resources: a composite loads its dependencies; release cascades")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    const OpaaxString lChild1 = lWs.Write("c1.man", "");   // leaf manifests
    const OpaaxString lChild2 = lWs.Write("c2.man", "");
    const OpaaxString lParent = lWs.Write("p.man", lChild1 + "\n" + lChild2 + "\n");

    {
        ResourceRef<ManifestResource> lRoot = lMgr.Load<ManifestResource>(lParent.CStr());
        CHECK(lRoot.IsValid());
        CHECK(lMgr.GetLoadedCount<ManifestResource>() == 3); // parent + 2 children
    } // dropping the root enqueues it for deferred unload

    // Cascade unwinds one level per pump: the root's grave entry destroys the parent,
    // whose child refs then release into the NEXT pump's graveyard.
    CHECK(lMgr.GetLoadedCount<ManifestResource>() == 3); // grace (pre-pump)
    lMgr.Update(0.0);
    CHECK(lMgr.GetLoadedCount<ManifestResource>() == 2); // parent gone; children released, one-frame grace
    lMgr.Update(0.0);
    CHECK(lMgr.GetLoadedCount<ManifestResource>() == 0); // children collected
}

// =============================================================================
TEST_CASE("Resources: CollectReleased destroys what was released at once, the children it releases too")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    const OpaaxString lChild1 = lWs.Write("c1.man", "");
    const OpaaxString lChild2 = lWs.Write("c2.man", "");
    const OpaaxString lParent = lWs.Write("p.man", lChild1 + "\n" + lChild2 + "\n");
    const OpaaxString lKept   = lWs.Write("k.man", "");

    const ResourceRef<ManifestResource> lHeld = lMgr.Load<ManifestResource>(lKept.CStr());
    {
        ResourceRef<ManifestResource> lRoot = lMgr.Load<ManifestResource>(lParent.CStr());
        CHECK(lMgr.GetLoadedCount<ManifestResource>() == 4);
    } // released: Update would take two pumps, one level each

    const Uint64 lEpoch = lMgr.GetPumpEpoch();
    CHECK(lMgr.CollectReleased() == 3u);                 // the parent, then the children it released
    CHECK(lMgr.GetLoadedCount<ManifestResource>() == 1); // the one still held stays
    CHECK(lMgr.Resolve(lHeld.GetHandle()) != nullptr);
    CHECK(lMgr.GetPumpEpoch() > lEpoch);                 // pointers resolved before are stale

    CHECK(lMgr.CollectReleased() == 0u);                 // nothing released is left
}

// =============================================================================
TEST_CASE("Resources: a hard dependency cycle fails loudly, does not hang")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    SUBCASE("self cycle")
    {
        const OpaaxString lSelf = lWs.PathOf("self.man");
        lWs.Write("self.man", lSelf + "\n");             // lists itself

        ResourceRef<ManifestResource> lRoot = lMgr.Load<ManifestResource>(lSelf.CStr());
        CHECK_FALSE(lRoot.IsValid());
        CHECK(lMgr.GetLoadedCount<ManifestResource>() == 0);
    }

    SUBCASE("two-node cycle A -> B -> A")
    {
        const OpaaxString lA = lWs.PathOf("a.man");
        const OpaaxString lB = lWs.PathOf("b.man");
        lWs.Write("a.man", lB + "\n");
        lWs.Write("b.man", lA + "\n");

        ResourceRef<ManifestResource> lRoot = lMgr.Load<ManifestResource>(lA.CStr());
        CHECK_FALSE(lRoot.IsValid());
        CHECK(lMgr.GetLoadedCount<ManifestResource>() == 0);
    }
}

// =============================================================================
TEST_CASE("Resources: Placeholder resolves to a substitute, FailFast resolves to null")
{
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    // Invalid handle, Placeholder policy -> non-null empty placeholder.
    BinaryResource* lPlaceholder = lMgr.Resolve(ResourceHandle<BinaryResource>{});
    CHECK(lPlaceholder != nullptr);

    // Invalid handle, FailFast policy -> null (a placeholder there would lie).
    ManifestResource* lNull = lMgr.Resolve(ResourceHandle<ManifestResource>{});
    CHECK(lNull == nullptr);
}

// =============================================================================
TEST_CASE("Resources: a failed load applies the fail policy (Placeholder vs FailFast)")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    SUBCASE("Placeholder leaf: missing file -> invalid handle but Get yields placeholder")
    {
        ResourceRef<BinaryResource> lRef = lMgr.Load<BinaryResource>(lWs.PathOf("missing.bin").CStr());
        CHECK_FALSE(lRef.IsValid());                     // the load failed
        CHECK(lRef.Get() != nullptr);                    // ...but a texture-like type still renders
        CHECK(lRef.Get()->Bytes.empty());
        CHECK(lMgr.GetLoadedCount<BinaryResource>() == 0);
    }

    SUBCASE("FailFast composite: a missing child fails the parent")
    {
        const OpaaxString lParent = lWs.Write("p.man", lWs.PathOf("missing.man") + "\n");
        ResourceRef<ManifestResource> lRoot = lMgr.Load<ManifestResource>(lParent.CStr());
        CHECK_FALSE(lRoot.IsValid());
        CHECK(lMgr.GetLoadedCount<ManifestResource>() == 0);
    }
}

// =============================================================================
TEST_CASE("Resources: bytes accounting reflects loaded payloads")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    OpaaxString lBig;
    for (Uint32 i = 0; i < 1234; ++i) { lBig += 'x'; }
    const OpaaxString lFile = lWs.Write("big.bin", lBig);

    {
        ResourceRef<BinaryResource> lRef = lMgr.Load<BinaryResource>(lFile.CStr());
        CHECK(lMgr.GetBytes<BinaryResource>() == 1234);
    }
    CHECK(lMgr.GetBytes<BinaryResource>() == 1234); // grace: accounted until the pump
    lMgr.Update(0.0);
    CHECK(lMgr.GetBytes<BinaryResource>() == 0);
}

// =============================================================================
TEST_CASE("Resources: Pin bridges a data handle to a lifetime claim")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    const OpaaxString lFile = lWs.Write("pin.bin", "data");

    ResourceRef<BinaryResource>    lRef    = lMgr.Load<BinaryResource>(lFile.CStr());
    ResourceHandle<BinaryResource> lHandle = lRef.GetHandle();

    {
        ResourceRef<BinaryResource> lPinned = lMgr.Pin(lHandle);
        CHECK(lPinned.IsValid());
        CHECK(lMgr.GetLoadedCount<BinaryResource>() == 1); // shared, still one slot
    }
    CHECK(lMgr.Resolve(lHandle) != nullptr);               // lRef still holds it

    // Pin cannot resurrect a dead handle.
    ResourceHandle<BinaryResource> lDead;
    {
        ResourceRef<BinaryResource> lTmp = lMgr.Load<BinaryResource>(lWs.Write("t.bin", "z").CStr());
        lDead = lTmp.GetHandle();
    }
    lMgr.Update(0.0); // pump past the grace so the slot is actually destroyed
    ResourceRef<BinaryResource> lPinnedDead = lMgr.Pin(lDead);
    CHECK_FALSE(lPinnedDead.IsValid());
}

// =============================================================================
TEST_CASE("Resources: ResourceTypeID is unique per type and stable within a run")
{
    CHECK(ResourceTypeID::Get<BinaryResource>()   == ResourceTypeID::Get<BinaryResource>());
    CHECK(ResourceTypeID::Get<ManifestResource>() == ResourceTypeID::Get<ManifestResource>());
    CHECK(ResourceTypeID::Get<BinaryResource>()   != ResourceTypeID::Get<ManifestResource>());
}

// =============================================================================
TEST_CASE("Resources: LoadAsync loads off the main thread and publishes at the pump")
{
    TempWorkspace   lWs;
    JobSystem       lJobs(1);   // >=1 real worker so onComplete defers to a drain (not inline)
    ResourceManager lMgr;
    lMgr.SetJobSystem(lJobs);
    REQUIRE(lMgr.Startup());

    const OpaaxString lFile = lWs.Write("g.bin", "x");

    ResourceRef<GpuLikeResource> lRef = lMgr.LoadAsync<GpuLikeResource>(lFile.CStr());
    CHECK(lRef.IsValid());                                       // a Loading claim, returned immediately
    CHECK(lMgr.GetLoadingCount<GpuLikeResource>() == 1);
    CHECK(lMgr.GetLoadedCount<GpuLikeResource>() == 0);
    GpuLikeResource* lWhileLoading = lMgr.Resolve(lRef.GetHandle());
    REQUIRE(lWhileLoading != nullptr);                           // resolves to the placeholder while Loading

    PumpUntilIdle<GpuLikeResource>(lMgr, lJobs);

    CHECK(lMgr.GetLoadingCount<GpuLikeResource>() == 0);
    CHECK(lMgr.GetLoadedCount<GpuLikeResource>() == 1);

    GpuLikeResource* lLoaded = lMgr.Resolve(lRef.GetHandle());
    REQUIRE(lLoaded != nullptr);
    // The mid-load Resolve returned the placeholder, a different object: compared by identity
    // (both have the same fields, and the placeholder is initialized too).
    CHECK(lLoaded != lWhileLoading);
    CHECK(lLoaded->InitCount == 1);                              // Initialize ran exactly once...
    CHECK(lLoaded->LoadThread != ThisThread::GetId());    // ...and Load ran on a worker thread
}

// =============================================================================
TEST_CASE("Resources: the placeholder is INITIALISED, like any other payload")
{
    // A GPU-backed placeholder must be uploaded, or it would draw nothing.
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    GpuLikeResource* lPlaceholder = lMgr.Resolve(ResourceHandle<GpuLikeResource>{});
    REQUIRE(lPlaceholder != nullptr);
    CHECK(lPlaceholder->InitCount == 1);

    // Built ONCE per pool, not per resolve.
    CHECK(lMgr.Resolve(ResourceHandle<GpuLikeResource>{}) == lPlaceholder);
    CHECK(lPlaceholder->InitCount == 1);
}

// =============================================================================
TEST_CASE("Resources: an async Ref dropped while still Loading is abandoned, not leaked")
{
    TempWorkspace   lWs;
    JobSystem       lJobs(1);
    ResourceManager lMgr;
    lMgr.SetJobSystem(lJobs);
    REQUIRE(lMgr.Startup());

    const OpaaxString lFile = lWs.Write("d.bin", "drop");

    {
        ResourceRef<BinaryResource> lRef = lMgr.LoadAsync<BinaryResource>(lFile.CStr());
        CHECK(lMgr.GetLoadingCount<BinaryResource>() == 1);
    } // ref dropped WHILE the slot is still Loading -> refcount must decrement to 0

    PumpUntilIdle<BinaryResource>(lMgr, lJobs); // worker fills; publish sees refcount 0 -> abandons

    CHECK(lMgr.GetLoadingCount<BinaryResource>() == 0);
    CHECK(lMgr.GetLoadedCount<BinaryResource>()  == 0); // abandoned, NOT leaked at flush
    CHECK(lMgr.GetBytes<BinaryResource>()        == 0);
}

// =============================================================================
TEST_CASE("Resources: LoadAsync completion callback fires Loaded and can retain the resource")
{
    TempWorkspace   lWs;
    JobSystem       lJobs(1);
    ResourceManager lMgr;
    lMgr.SetJobSystem(lJobs);
    REQUIRE(lMgr.Startup());

    const OpaaxString lFile = lWs.Write("cb.bin", "hello"); // 5 bytes

    int                         lFired  = 0;
    bool                        lFailed = true;
    ResourceRef<BinaryResource> lKept;

    // Fire-and-forget: we do NOT keep the returned Ref — the internal claim keeps it alive.
    lMgr.LoadAsync<BinaryResource>(lFile.CStr(),
        [&](LoadAsyncResult<BinaryResource> InResult)
        {
            ++lFired;
            lFailed = InResult.bFailed;
            lKept   = InResult.Ref; // retain it
        });

    CHECK(lFired == 0); // callbacks fire on a pump, never inside LoadAsync

    for (int i = 0; i < 100000 && lFired == 0; ++i)
    {
        lJobs.DrainCompletions();
        lMgr.Update(0.0);
        ThisThread::YieldNow();
    }

    CHECK(lFired == 1);
    CHECK_FALSE(lFailed);
    CHECK(lKept.IsValid());
    CHECK(lMgr.GetLoadedCount<BinaryResource>() == 1);          // retained -> stays loaded
    CHECK(lMgr.Resolve(lKept.GetHandle())->Bytes.size() == 5);
}

// =============================================================================
TEST_CASE("Resources: LoadAsync completion callback reports failure for a missing file")
{
    TempWorkspace   lWs;
    JobSystem       lJobs(1);
    ResourceManager lMgr;
    lMgr.SetJobSystem(lJobs);
    REQUIRE(lMgr.Startup());

    int  lFired  = 0;
    bool lFailed = false;
    bool lRefValid = true;

    lMgr.LoadAsync<BinaryResource>(lWs.PathOf("nope.bin").CStr(),
        [&](LoadAsyncResult<BinaryResource> InResult)
        {
            ++lFired;
            lFailed   = InResult.bFailed;
            lRefValid = InResult.Ref.IsValid();
        });

    for (int i = 0; i < 100000 && lFired == 0; ++i)
    {
        lJobs.DrainCompletions();
        lMgr.Update(0.0);
        ThisThread::YieldNow();
    }

    CHECK(lFired == 1);
    CHECK(lFailed);
    CHECK_FALSE(lRefValid);                                     // no Ref delivered on failure
    CHECK(lMgr.GetLoadingCount<BinaryResource>() == 0);
    CHECK(lMgr.GetLoadedCount<BinaryResource>()  == 0);
}

// =============================================================================
TEST_CASE("Resources: a callback that drops the result lets the resource unload")
{
    TempWorkspace   lWs;
    JobSystem       lJobs(1);
    ResourceManager lMgr;
    lMgr.SetJobSystem(lJobs);
    REQUIRE(lMgr.Startup());

    const OpaaxString lFile = lWs.Write("ff.bin", "bye");

    int lFired = 0;
    lMgr.LoadAsync<BinaryResource>(lFile.CStr(),
        [&](LoadAsyncResult<BinaryResource> InResult) { ++lFired; /* drop InResult.Ref */ });

    for (int i = 0; i < 100000 && lFired == 0; ++i)
    {
        lJobs.DrainCompletions();
        lMgr.Update(0.0);
        ThisThread::YieldNow();
    }

    CHECK(lFired == 1);
    // Internal claim released when the callback fired -> unloads on the next pump.
    lMgr.Update(0.0);
    CHECK(lMgr.GetLoadedCount<BinaryResource>() == 0);
}

// =============================================================================
TEST_CASE("Resources: LoadAsync loads a composite subtree on the worker")
{
    TempWorkspace   lWs;
    JobSystem       lJobs(1);
    ResourceManager lMgr;
    lMgr.SetJobSystem(lJobs);
    REQUIRE(lMgr.Startup());

    const OpaaxString lChild1 = lWs.Write("c1.man", "");
    const OpaaxString lChild2 = lWs.Write("c2.man", "");
    const OpaaxString lParent = lWs.Write("p.man", lChild1 + "\n" + lChild2 + "\n");

    ResourceRef<ManifestResource> lRoot = lMgr.LoadAsync<ManifestResource>(lParent.CStr());
    CHECK(lRoot.IsValid());

    PumpUntilIdle<ManifestResource>(lMgr, lJobs);

    CHECK(lMgr.GetLoadingCount<ManifestResource>() == 0);
    CHECK(lMgr.GetLoadedCount<ManifestResource>() == 3);         // parent + 2 children, all off-thread
    REQUIRE(lRoot.Get() != nullptr);
    CHECK(lRoot.Get()->Children.size() == 2);

    // Deferred unload cascades for async-loaded composites too.
    lRoot = ResourceRef<ManifestResource>{};
    lMgr.Update(0.0);                                            // parent unloads -> releases children
    lMgr.Update(0.0);                                            // children unload
    CHECK(lMgr.GetLoadedCount<ManifestResource>() == 0);
}

// =============================================================================
TEST_CASE("Resources: CheckedView flags a Resolve pointer held across a pump")
{
    TempWorkspace   lWs;
    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    const OpaaxString lFile = lWs.Write("v.bin", "view");
    ResourceRef<BinaryResource> lRef = lMgr.Load<BinaryResource>(lFile.CStr());

    CheckedView<BinaryResource> lView = CheckedResolve(lMgr, lRef.GetHandle());
    CHECK_FALSE(lView.IsStale());
    CHECK(lView.Get() != nullptr);         // safe within the frame it was taken
    CHECK(lView->Bytes.size() == 4);

    lMgr.Update(0.0);                      // pump -> epoch advances
    CHECK(lView.IsStale());                // a cached view is now flagged (Get() would assert in debug)
}

// =============================================================================
// Reload — same slot, new data. A ref taken before the reload must see the change
// (e.g. the editor saves a sheet a sprite already holds).
// =============================================================================
TEST_CASE("ResourceManager::Reload: a ref taken BEFORE the reload sees the new payload")
{
    TempWorkspace lWs;
    const OpaaxString lPath = lWs.Write("hot.bin", "before");

    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    ResourceRef<BinaryResource> lHeld = lMgr.Load<BinaryResource>(lPath.CStr());
    REQUIRE(lHeld.IsValid());
    REQUIRE(TrimmedText(lHeld.Get()->Bytes) == "before");

    lWs.Write("hot.bin", "after!");

    CHECK(lMgr.Reload<BinaryResource>(lPath.CStr()));

    // The same claim, never taken again.
    CHECK(lHeld.IsValid());
    CHECK(TrimmedText(lHeld.Get()->Bytes) == "after!");

    lMgr.Shutdown();
}

TEST_CASE("ResourceManager::Reload: a path nobody holds is FALSE, and is not a failure")
{
    TempWorkspace lWs;
    const OpaaxString lPath = lWs.Write("cold.bin", "x");

    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    // Not loaded: nothing to update, and no load either.
    CHECK_FALSE(lMgr.Reload<BinaryResource>(lPath.CStr()));
    CHECK(lMgr.GetLoadedCount<BinaryResource>() == 0u);

    lMgr.Shutdown();
}

TEST_CASE("ResourceManager::Reload: a failed re-read KEEPS the resident payload")
{
    TempWorkspace lWs;
    const OpaaxString lPath = lWs.Write("vanish.bin", "original");

    ResourceManager lMgr;
    REQUIRE(lMgr.Startup());

    ResourceRef<BinaryResource> lHeld = lMgr.Load<BinaryResource>(lPath.CStr());
    REQUIRE(lHeld.IsValid());

    FileSystem::Remove(lPath);

    // Blanking a live resource because a re-read failed is worse than keeping something stale.
    CHECK_FALSE(lMgr.Reload<BinaryResource>(lPath.CStr()));
    CHECK(lHeld.IsValid());
    CHECK(TrimmedText(lHeld.Get()->Bytes) == "original");

    lMgr.Shutdown();
}
