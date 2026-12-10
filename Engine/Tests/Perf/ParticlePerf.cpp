// Suite: particle micro-benchmarks, a particle per op: the whole step (births, deaths, four update
// modules, draw data) on one thread and on the job system. Release only: build.bat bench.
#include <doctest.h>

#include "Application/Services/IJobSystem.h"
#include "Particles/Modules/EmitterModules.h"
#include "Particles/Modules/SpawnModules.h"
#include "Particles/Modules/UpdateModules.h"
#include "Particles/ParticleSimulation.h"

#include "PerfBench.h"

using namespace Opaax;

TEST_SUITE("perf" * doctest::skip())
{
    TEST_CASE("perf: particle step")
    {
        JobSystem lJobs;

        for (const Uint32 lCount : { 2'000u, 10'000u, 50'000u })
        {
            for (IJobSystem* lSystem : { &IJobSystem::Null(), static_cast<IJobSystem*>(&lJobs) })
            {
                TStrongObjectPtr<ParticleSystem> lParticles = NewObject<ParticleSystem>();
                ParticleEmitter&                 lEmitter   = *lParticles->Emitters[0];
                lEmitter.MaxParticles = lCount;
                Cast<SpawnRateModule>(lEmitter.EmitterModules[0].Get())->Rate = { lCount * 2.f, lCount * 2.f };
                lEmitter.UpdateModules.emplace_back(NewObject<GravityModule>());
                lEmitter.UpdateModules.emplace_back(NewObject<DragModule>());
                lEmitter.UpdateModules.emplace_back(NewObject<SizeOverLifeModule>());

                ParticleSystemInstance lInstance(1);
                const auto lStep = [&]
                {
                    lInstance.BeginStep(*lParticles, 1.f / 60.f, { 0.f, 0.f }, 0.f);
                    lInstance.Simulate(*lSystem);
                };
                for (Uint32 i = 0; i < 120; ++i) { lStep(); }
                REQUIRE(lInstance.GetCount() > lCount * 9 / 10);

                const OpaaxString lLabel = OpaaxString::Format("particles {} {}", lCount, lSystem->IsNull() ? "one thread" : "jobs");
                Perf::ReportAndGate(lLabel.CStr(), Perf::Measure(lCount, 201, lStep), /*ns/op*/ 200.0);
            }
        }
    }
}
