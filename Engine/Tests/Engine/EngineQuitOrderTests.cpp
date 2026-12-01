// Suite: the engine's quit order for GPU resources — the resource manager added before the renderer,
// as Engine::RegisterNativeSubsystems does, so the renderer shuts down first and destroys what was
// released before its device ends; what is never released is destroyed after the device and neither
// writes into it nor frees through it. A fake renderer and device stand in for the OpenGL ones (no
// GL here): the real quit is checked by TestWorld/Tests/PaintTextureQuit.json.
#include <doctest.h>

#include "Core/OpaaxTypes.h"
#include "Engine/Subsystems/EngineSubsystem.h"
#include "Resources/ResourceManager.h"
#include "RHI/RHIDeviceLifetime.h"

using namespace Opaax;

namespace
{
    /** What the test reads of the fake renderer's device. Owned by the test, so it outlives the device. */
    struct QuitProbe
    {
        RHIDeviceLifetime Device;
        ResourceManager*  Resources = nullptr;

        bool   bDeviceEnded        = false;
        Uint32 Collected           = 0;   // by the renderer, before its device ended
        Uint32 LiveAtDeviceEnd     = 0;
        Uint32 WritableAtDeviceEnd = 0;
        Uint32 DestroyedBeforeEnd  = 0;   // textures destroyed while the device lived
        Uint32 DestroyedAfterEnd   = 0;
    };

    QuitProbe*& CurrentProbe()
    {
        static QuitProbe* s_Probe = nullptr;
        return s_Probe;
    }

    // -------------------------------------------------------------------------
    // A texture made on the fake device, counted among its writable textures like a paintable one.
    // Its destructor does what OpenGLTexture2D's does: free only while the device lives.
    // -------------------------------------------------------------------------
    struct FakeGpuTexture
    {
        RHIDeviceLink Device;

        explicit FakeGpuTexture(RHIDeviceLink InDevice) : Device(Move(InDevice)) { Device.CountWritable(); }

        ~FakeGpuTexture()
        {
            QuitProbe* lProbe = CurrentProbe();
            if (lProbe == nullptr)
            {
                return;
            }

            if (Device.IsDeviceAlive()) { ++lProbe->DestroyedBeforeEnd; }
            else                        { ++lProbe->DestroyedAfterEnd; }
        }
    };

    // -------------------------------------------------------------------------
    // A resource holding a GPU texture, as a RuntimeTexture's Texture2D does; put in the manager with Add.
    // -------------------------------------------------------------------------
    struct PaintedTile
    {
        TUniquePtr<FakeGpuTexture> Gpu;

        static constexpr EFailPolicy FailPolicy = EFailPolicy::FailFast;
        static TOptional<PaintedTile> Load(const char* /*InPath*/, LoadContext& /*InCtx*/) { return NullOpt; }
        static PaintedTile Placeholder() { return PaintedTile{}; }
    };

    PaintedTile MakeTile(QuitProbe& InProbe)
    {
        PaintedTile lTile;
        lTile.Gpu = MakeUnique<FakeGpuTexture>(InProbe.Device.MakeLink());
        return lTile;
    }

    // -------------------------------------------------------------------------
    // The renderer's shutdown, as RendererManager::Shutdown does it: what was released is destroyed,
    // then the device ends.
    // -------------------------------------------------------------------------
    class FakeRendererSubsystem final : public EngineSubsystem
    {
        OPAAX_OBJECT(FakeRendererSubsystem, EngineSubsystem)

    public:
        void Shutdown() override
        {
            QuitProbe& lProbe = *CurrentProbe();
            lProbe.Collected  = lProbe.Resources->CollectReleased();

            lProbe.LiveAtDeviceEnd     = lProbe.Device.GetLiveCount();
            lProbe.WritableAtDeviceEnd = lProbe.Device.GetWritableCount();
            lProbe.Device.End();
            lProbe.bDeviceEnded = true;
        }
    };

    // -------------------------------------------------------------------------
    // The engine's subsystems in the engine's order, started.
    // -------------------------------------------------------------------------
    struct QuitEngine
    {
        EngineSubsystemMgr Subsystems;

        explicit QuitEngine(QuitProbe& InProbe)
        {
            CurrentProbe() = &InProbe;

            Subsystems.Add<ResourceManager>();
            Subsystems.Add<FakeRendererSubsystem>();
            Subsystems.StartupAll();

            InProbe.Resources = Subsystems.GetSubsystem<ResourceManager>();
            REQUIRE(InProbe.Resources != nullptr);
        }

        ~QuitEngine() { CurrentProbe() = nullptr; }

        /** What Engine::TearDown then Engine::Shutdown run, with no frame between. */
        void Quit()
        {
            Subsystems.TearDownAll();
            Subsystems.ShutdownAll();
        }
    };
}

TEST_SUITE("EngineQuitOrder")
{
    TEST_CASE("a paintable texture released, then the engine shut down at once: destroyed while its device lives")
    {
        QuitProbe  lProbe;
        QuitEngine lEngine(lProbe);

        {
            const ResourceRef<PaintedTile> lTile = lProbe.Resources->Add("/Runtime/Tile", MakeTile(lProbe));
            REQUIRE(lTile.IsValid());
            CHECK(lProbe.Device.GetWritableCount() == 1u);
        } // released, as its world releases it at teardown: no frame runs to collect it

        lEngine.Quit();

        CHECK(lProbe.bDeviceEnded);
        CHECK(lProbe.Collected == 1u);
        CHECK(lProbe.DestroyedBeforeEnd == 1u);
        CHECK(lProbe.DestroyedAfterEnd == 0u);
        CHECK(lProbe.LiveAtDeviceEnd == 0u);
        CHECK(lProbe.WritableAtDeviceEnd == 0u);
    }

    TEST_CASE("a paintable texture never released: destroyed after its device, which it does not write into")
    {
        QuitProbe  lProbe;
        QuitEngine lEngine(lProbe);

        ResourceRef<PaintedTile> lHeld = lProbe.Resources->Add("/Runtime/Tile", MakeTile(lProbe));
        REQUIRE(lHeld.IsValid());

        // The resource manager shuts down after the renderer: its flush destroys the leak (logged).
        lEngine.Quit();

        CHECK(lProbe.Collected == 0u);
        CHECK(lProbe.LiveAtDeviceEnd == 1u);
        CHECK(lProbe.WritableAtDeviceEnd == 1u);
        CHECK(lProbe.DestroyedBeforeEnd == 0u);
        CHECK(lProbe.DestroyedAfterEnd == 1u);
        CHECK(lProbe.Resources->GetLoadedCount<PaintedTile>() == 0u);

        // Not written after the device's end: the counts read what the device last saw.
        CHECK(lProbe.Device.GetLiveCount() == 1u);
        CHECK(lProbe.Device.GetWritableCount() == 1u);

        // The handle outlived the flush: letting go of it now does nothing.
        lHeld = ResourceRef<PaintedTile>{};
        CHECK(lProbe.Resources->GetLoadedCount<PaintedTile>() == 0u);
    }
}
