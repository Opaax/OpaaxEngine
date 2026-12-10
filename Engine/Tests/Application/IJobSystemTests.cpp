// Suite: IJobSystem worker pool. Exercises the real JobSystem (Submit/Wait, ParallelFor,
// deferred OnComplete via DrainCompletions) plus the null object, which runs every job
// inline on the calling thread.
#include <doctest.h>

#include "Application/Services/IJobSystem.h"
#include "Application/Services/AppServiceLocator.h"
#include "Core/OpaaxTypes.h"

using namespace Opaax;

TEST_CASE("JobSystem: Submit runs the work; Wait blocks until it has run")
{
    JobSystem lJobs;
    CHECK(lJobs.GetWorkerCount() >= 1);

    TAtomic<bool> lRan{false};
    JobHandle lHandle = lJobs.Submit([&lRan] { lRan.store(true, EMemoryOrder::Release); });

    lJobs.Wait(lHandle);
    CHECK(lRan.load(EMemoryOrder::Acquire));
    CHECK(lHandle.IsComplete());
}

TEST_CASE("JobSystem: OnComplete is deferred until DrainCompletions (main-thread marshalling)")
{
    JobSystem lJobs;

    TAtomic<bool> lWorkRan{false};
    TAtomic<bool> lCompleteRan{false};

    JobHandle lHandle = lJobs.Submit(
        [&lWorkRan]     { lWorkRan.store(true, EMemoryOrder::Release); },
        [&lCompleteRan] { lCompleteRan.store(true, EMemoryOrder::Release); });

    lJobs.Wait(lHandle);
    CHECK(lWorkRan.load(EMemoryOrder::Acquire));
    CHECK_FALSE(lCompleteRan.load(EMemoryOrder::Acquire)); // never runs without a drain

    // The worker pushes OnComplete just after Wait wakes; drain until it lands.
    for (int i = 0; i < 2000 && !lCompleteRan.load(EMemoryOrder::Acquire); ++i)
    {
        lJobs.DrainCompletions();
        ThisThread::YieldNow();
    }
    CHECK(lCompleteRan.load(EMemoryOrder::Acquire));
}

TEST_CASE("JobSystem: ParallelFor covers every index in [0, count)")
{
    JobSystem lJobs;

    const Uint32 lCount = 1000;
    TDynArray<int> lHits;
    lHits.resize(lCount, 0);

    // Each index is written by exactly one chunk — distinct elements, no data race.
    lJobs.ParallelFor(lCount, [&lHits](Uint32 InIndex) { lHits[InIndex] = 1; }, 64);

    int lSum = 0;
    for (Uint32 i = 0; i < lCount; ++i) { lSum += lHits[i]; }
    CHECK(lSum == static_cast<int>(lCount));
}

TEST_CASE("JobSystem: ParallelFor runs each index once, whatever the chunks")
{
    JobSystem lJobs;

    for (const Uint32 lGrain : { 0u, 1u, 7u, 64u, 5000u })
    {
        TDynArray<TAtomic<Uint32>> lHits(1000);
        lJobs.ParallelFor(1000, [&lHits](const Uint32 InIndex) { lHits[InIndex].fetch_add(1); }, lGrain);

        Uint32 lWrong = 0;
        for (const TAtomic<Uint32>& lHit : lHits) { lWrong += lHit.load() != 1 ? 1u : 0u; }
        CHECK(lWrong == 0);
    }

    bool bRan = false;
    lJobs.ParallelFor(0, [&bRan](Uint32) { bRan = true; });
    CHECK_FALSE(bRan);
}

TEST_CASE("JobSystem: a ParallelFor inside another one finishes")
{
    JobSystem lJobs;

    TAtomic<Uint32> lTotal{0};
    lJobs.ParallelFor(64, [&lJobs, &lTotal](Uint32)
    {
        lJobs.ParallelFor(100, [&lTotal](Uint32) { lTotal.fetch_add(1); }, 10);
    });
    CHECK(lTotal.load() == 6400);
}

TEST_CASE("JobSystem: ParallelFor finishes while every worker is busy")
{
    JobSystem lJobs;

    // Every worker is held until the loop is over: the calling thread has to run it all.
    TAtomic<bool>   bRelease{false};
    TAtomic<Uint32> lHeld{0};
    for (Uint32 lWorker = 0; lWorker < lJobs.GetWorkerCount(); ++lWorker)
    {
        lJobs.Submit([&bRelease, &lHeld]
        {
            lHeld.fetch_add(1);
            while (!bRelease.load()) { ThisThread::YieldNow(); }
        });
    }
    while (lHeld.load() < lJobs.GetWorkerCount()) { ThisThread::YieldNow(); }

    Uint32 lRan = 0;
    lJobs.ParallelFor(100, [&lRan](Uint32) { ++lRan; }, 10);
    CHECK(lRan == 100);

    bRelease.store(true);
}

TEST_CASE("JobSystem: StartParallelFor is done once Finish returns")
{
    JobSystem lJobs;

    TAtomic<Uint32> lRan{0};
    ParallelTask lTask = lJobs.StartParallelFor(500, [&lRan](Uint32) { lRan.fetch_add(1); }, 16);
    CHECK(lTask.IsPending());

    lTask.Finish();
    CHECK(lRan.load() == 500);
    CHECK_FALSE(lTask.IsPending());

    lTask.Finish();   // nothing left to do
    CHECK(lRan.load() == 500);

    // Without workers, Finish runs it.
    Uint32 lInline = 0;
    ParallelTask lAlone = IJobSystem::Null().StartParallelFor(20, [&lInline](Uint32) { ++lInline; });
    CHECK(lInline == 0);
    lAlone.Finish();
    CHECK(lInline == 20);
}

TEST_CASE("IJobSystem: the null system runs jobs inline and is never null")
{
    AppServiceLocator lLocator;
    IJobSystem& lSys = lLocator.Get<IJobSystem>(); // unprovided -> NullJobSystem
    CHECK(lSys.IsNull());
    CHECK(&lSys == &IJobSystem::Null());
    CHECK(lSys.GetWorkerCount() == 0);

    // Inline: work + OnComplete both run on the calling thread, no Wait / DrainCompletions.
    TAtomic<bool> lWorkRan{false};
    TAtomic<bool> lCompleteRan{false};
    lSys.Submit(
        [&lWorkRan]     { lWorkRan.store(true, EMemoryOrder::Release); },
        [&lCompleteRan] { lCompleteRan.store(true, EMemoryOrder::Release); });

    CHECK(lWorkRan.load(EMemoryOrder::Acquire));
    CHECK(lCompleteRan.load(EMemoryOrder::Acquire));
}
