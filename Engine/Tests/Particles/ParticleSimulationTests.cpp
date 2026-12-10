// Suite: the particle simulation (Particles/ParticleSimulation.h) — births, deaths, modules, parameters,
// the same particles on any number of threads, and a system's file. No world, no GPU.
#include <doctest.h>

#include "Application/Services/IJobSystem.h"
#include "Object/ObjectClassRegistry.h"
#include "Particles/Modules/EmitterModules.h"
#include "Particles/Modules/SpawnModules.h"
#include "Particles/Modules/UpdateModules.h"
#include "Particles/ParticleSimulation.h"

using namespace Opaax;

namespace
{
    constexpr float STEP = 1.f / 60.f;

    /** A system of one emitter with empty stacks, its particles still at the origin. */
    struct Fixture
    {
        TStrongObjectPtr<ParticleSystem> System  = NewObject<ParticleSystem>();
        ParticleEmitter&                 Emitter = *System->Emitters[0];
        ParticleSystemInstance           Instance{ 7 };

        Fixture()
        {
            Emitter.EmitterModules.clear();
            Emitter.SpawnModules.clear();
            Emitter.UpdateModules.clear();
        }

        template<typename TModule, typename TList>
        TModule& Add(TList& InOutList)
        {
            TStrongObjectPtr<TModule> lModule = NewObject<TModule>();
            InOutList.emplace_back(lModule);
            return *lModule;
        }

        void Burst(const float InCount, const float InLifetime)
        {
            Add<SpawnBurstModule>(Emitter.EmitterModules).Amount = { InCount, InCount };
            Add<InitializeParticleModule>(Emitter.SpawnModules).Lifetime = { InLifetime, InLifetime };
            Emitter.bLoop = false;
        }

        void Step(const Uint32 InSteps = 1, const Vector2F& InOrigin = { 0.f, 0.f }, const float InRotation = 0.f,
                  IJobSystem& InJobs = IJobSystem::Null())
        {
            for (Uint32 i = 0; i < InSteps; ++i)
            {
                Instance.BeginStep(*System, STEP, InOrigin, InRotation);
                Instance.Simulate(InJobs);
            }
        }

        const ParticleEmitterInstance& First() const { return Instance.GetEmitters()[0]; }
    };
}

TEST_CASE("Particles: a burst spawns its count once, and each dies at the end of its life")
{
    Fixture lFixture;
    lFixture.Burst(25.f, 0.5f);

    lFixture.Step();
    CHECK(lFixture.Instance.GetCount() == 25);
    CHECK_FALSE(lFixture.Instance.IsFinished());

    lFixture.Step(28);
    CHECK(lFixture.Instance.GetCount() == 25);
    CHECK(lFixture.First().GetInstances().size() == 25);

    // Born within the first step: half a second later, all are gone.
    lFixture.Step(2);
    CHECK(lFixture.Instance.GetCount() == 0);
    CHECK_FALSE(lFixture.Instance.IsFinished());   // its Duration is 1 second

    lFixture.Step(30);
    CHECK(lFixture.Instance.IsFinished());
}

TEST_CASE("Particles: a loop bursts again each time, whatever its length in steps")
{
    for (const float lDuration : { 0.1f, 0.25f, 1.f / 30.f, 0.07f })
    {
        Fixture lFixture;
        lFixture.Burst(1.f, 60.f);
        lFixture.Emitter.bLoop    = true;
        lFixture.Emitter.Duration = lDuration;

        // 9.92 seconds: away from the end of a loop for each of them.
        lFixture.Step(595);
        CHECK(lFixture.Instance.GetCount() == static_cast<Uint32>(Maths::Floor(595.f * STEP / lDuration)) + 1);
    }
}

TEST_CASE("Particles: a rate owes the parts of particles to the next steps, and the cap holds")
{
    Fixture lFixture;
    SpawnRateModule& lRate = lFixture.Add<SpawnRateModule>(lFixture.Emitter.EmitterModules);
    lFixture.Add<InitializeParticleModule>(lFixture.Emitter.SpawnModules).Lifetime = { 60.f, 60.f };
    lRate.Rate = { 25.f, 25.f };

    lFixture.Step(120);
    CHECK(Maths::Abs(static_cast<Int32>(lFixture.Instance.GetCount()) - 50) <= 1);

    lRate.Rate = { 5000.f, 5000.f };
    lFixture.Emitter.MaxParticles = 300;
    lFixture.Step(60);
    CHECK(lFixture.Instance.GetCount() == 300);
}

TEST_CASE("Particles: the dead leave the others in birth order")
{
    Fixture lFixture;
    lFixture.Add<SpawnRateModule>(lFixture.Emitter.EmitterModules).Rate = { 600.f, 600.f };
    lFixture.Add<InitializeParticleModule>(lFixture.Emitter.SpawnModules).Lifetime = { 0.2f, 1.f };
    lFixture.Step(90);

    // Age over age rate is the seconds since birth: never more for a later particle.
    const ParticleEmitterInstance& lEmitter = lFixture.First();
    REQUIRE(lEmitter.GetCount() > 100);
    Uint32 lOutOfOrder = 0;
    float  lLast       = 1000.f;
    for (Uint32 i = 0; i < lEmitter.GetCount(); ++i)
    {
        const float lSeconds = lEmitter.GetChannel(EParticleChannel::Age)[i] / lEmitter.GetChannel(EParticleChannel::AgeRate)[i];
        lOutOfOrder += lSeconds > lLast + STEP ? 1u : 0u;
        lLast = lSeconds;
    }
    CHECK(lOutOfOrder == 0);
}

TEST_CASE("Particles: the same seed gives the same particles on one thread and on many")
{
    const auto lRun = [](IJobSystem& InJobs)
    {
        Fixture lFixture;
        lFixture.System->Emitters.clear();
        for (Uint32 i = 0; i < 3; ++i)
        {
            TStrongObjectPtr<ParticleEmitter> lEmitter = NewObject<ParticleEmitter>();
            Cast<SpawnRateModule>(lEmitter->EmitterModules[0].Get())->Rate = { 20000.f, 20000.f };
            lEmitter->MaxParticles = 50000;
            lEmitter->UpdateModules.emplace_back(NewObject<GravityModule>());
            lEmitter->UpdateModules.emplace_back(NewObject<SizeOverLifeModule>());
            lFixture.System->Emitters.emplace_back(lEmitter);
        }
        lFixture.Step(90, { 10.f, 20.f }, 0.5f, InJobs);

        TDynArray<QuadInstance> lAll;
        for (const ParticleEmitterInstance& lEmitter : lFixture.Instance.GetEmitters())
        {
            lAll.insert(lAll.end(), lEmitter.GetInstances().begin(), lEmitter.GetInstances().end());
        }
        return lAll;
    };

    JobSystem                     lJobs;
    const TDynArray<QuadInstance> lOne  = lRun(IJobSystem::Null());
    const TDynArray<QuadInstance> lMany = lRun(lJobs);

    REQUIRE(lOne.size() == lMany.size());
    CHECK(lOne.size() > 30000);

    Uint32 lDifferent = 0;
    for (Uint64 i = 0; i < lOne.size(); ++i)
    {
        lDifferent += lOne[i].Position != lMany[i].Position || lOne[i].Size != lMany[i].Size
                   || lOne[i].Color[3] != lMany[i].Color[3] ? 1u : 0u;
    }
    CHECK(lDifferent == 0);
}

TEST_CASE("Particles: velocity, gravity and drag")
{
    Fixture lFixture;
    lFixture.Burst(1.f, 10.f);
    AddVelocityModule& lVelocity = lFixture.Add<AddVelocityModule>(lFixture.Emitter.SpawnModules);
    lVelocity.Speed     = { 100.f, 100.f };
    lVelocity.Direction = 0.f;
    lVelocity.Spread    = 0.f;

    // Turned a quarter: sent right, it goes up. Born halfway through the first step.
    lFixture.Step(60, { 0.f, 0.f }, Maths::DegreesToRadians(90.f));
    CHECK(lFixture.First().GetInstances()[0].Position.x == doctest::Approx(0.f).epsilon(0.01));
    CHECK(lFixture.First().GetInstances()[0].Position.y == doctest::Approx(100.f - 0.5f * 100.f * STEP).epsilon(0.001));

    lFixture.Add<GravityModule>(lFixture.Emitter.UpdateModules).Acceleration = { 0.f, -60.f };
    lFixture.Step(60);
    CHECK(lFixture.First().GetInstances()[0].Velocity.y == doctest::Approx(40.f).epsilon(0.001));

    lFixture.Emitter.UpdateModules.clear();
    lFixture.Add<DragModule>(lFixture.Emitter.UpdateModules).Strength = 1000.f;
    lFixture.Step(60);
    CHECK(lFixture.First().GetInstances()[0].Velocity.y >= 0.f);
    CHECK(lFixture.First().GetInstances()[0].Velocity.y < 0.01f);
}

TEST_CASE("Particles: size and colour over life, and a disabled module")
{
    Fixture lFixture;
    lFixture.Burst(1.f, 1.f);
    Cast<InitializeParticleModule>(lFixture.Emitter.SpawnModules[0].Get())->Size = { 20.f, 20.f };
    SizeOverLifeModule& lSize = lFixture.Add<SizeOverLifeModule>(lFixture.Emitter.UpdateModules);
    lFixture.Add<ColorOverLifeModule>(lFixture.Emitter.UpdateModules);

    lFixture.Step(31);
    const QuadInstance& lHalf = lFixture.First().GetInstances()[0];
    CHECK(lHalf.Size == doctest::Approx(10.f).epsilon(0.03));
    CHECK(static_cast<float>(lHalf.Color[3]) == doctest::Approx(127.f).epsilon(0.03));
    CHECK(lHalf.Color[0] == 255);

    lSize.bEnabled = false;
    lFixture.Step();
    CHECK(lFixture.First().GetInstances()[0].Size == doctest::Approx(20.f));
}

TEST_CASE("Particles: born inside their shape")
{
    Fixture lFixture;
    lFixture.Burst(500.f, 1.f);
    SpawnShapeModule& lShape = lFixture.Add<SpawnShapeModule>(lFixture.Emitter.SpawnModules);
    lShape.Size = { 40.f, 20.f };
    lFixture.Step(1, { 100.f, 0.f });

    Uint32 lOutside = 0;
    Uint32 lRight   = 0;
    for (const QuadInstance& lQuad : lFixture.First().GetInstances())
    {
        const float lX = (lQuad.Position.x - 100.f) / 20.f;
        const float lY = lQuad.Position.y / 10.f;
        lOutside += lX * lX + lY * lY > 1.0001f ? 1u : 0u;
        lRight   += lX > 0.f ? 1u : 0u;
    }
    CHECK(lOutside == 0);
    CHECK(lRight > 200);
    CHECK(lRight < 300);
}

TEST_CASE("Particles: they stay where they were born, or follow the emitter in local space")
{
    for (const bool bLocal : { false, true })
    {
        Fixture lFixture;
        lFixture.Burst(1.f, 10.f);
        lFixture.Emitter.bLocalSpace = bLocal;
        lFixture.Step(1, { 5.f, 0.f });
        lFixture.Step(1, { 11.f, 0.f });

        const QuadInstance& lQuad = lFixture.First().GetInstances()[0];
        CHECK(lQuad.Position.x == doctest::Approx(bLocal ? 11.f : 5.f));
        CHECK(lQuad.Velocity.x == doctest::Approx(bLocal ? 360.f : 0.f));
    }
}

TEST_CASE("Particles: a value is multiplied by the parameter it names")
{
    Fixture lFixture;
    lFixture.Burst(10.f, 10.f);
    Cast<SpawnBurstModule>(lFixture.Emitter.EmitterModules[0].Get())->Amount.Parameter = OPAAX_ID("Impact");
    lFixture.System->Parameters.emplace_back(ParticleParameter{ OPAAX_ID("Impact"), 2.f });

    SUBCASE("The system's default")
    {
        lFixture.Step();
        CHECK(lFixture.Instance.GetCount() == 20);
    }

    SUBCASE("What gameplay set")
    {
        lFixture.Instance.SetParameter(OPAAX_ID("Impact"), 0.5f);
        lFixture.Step();
        CHECK(lFixture.Instance.GetCount() == 5);
    }
}

TEST_CASE("Particles: a sheet's frames play over life")
{
    Fixture lFixture;
    lFixture.Burst(1.f, 1.f);
    lFixture.Add<SheetAnimationModule>(lFixture.Emitter.UpdateModules);
    lFixture.Step();
    lFixture.Instance.GetEmitters()[0].SetFrames({ { 0, 0, 1, 1 }, { 1, 0, 2, 1 }, { 2, 0, 3, 1 }, { 3, 0, 4, 1 } });

    lFixture.Step();
    CHECK(lFixture.First().GetInstances()[0].UV[0] == 0);
    lFixture.Step(35);
    CHECK(lFixture.First().GetInstances()[0].UV[0] == 2);
    lFixture.Step(20);
    CHECK(lFixture.First().GetInstances()[0].UV[0] == 3);
}

TEST_CASE("Particles: stopped, the living finish; an edited system goes on with its particles")
{
    Fixture lFixture;
    lFixture.Add<SpawnRateModule>(lFixture.Emitter.EmitterModules).Rate = { 60.f, 60.f };
    lFixture.Add<InitializeParticleModule>(lFixture.Emitter.SpawnModules).Lifetime = { 0.5f, 0.5f };
    lFixture.Step(20);
    const Uint32 lLiving = lFixture.Instance.GetCount();
    REQUIRE(lLiving >= 19);

    // What the editor does: the values read back into the system as new emitters.
    ObjectClassRegistry lClasses;
    lClasses.Register<ParticleEmitter>();
    lClasses.Register<SpawnRateModule>();
    lClasses.Register<InitializeParticleModule>();
    const nlohmann::json   lJson = ParticleSystem::StaticClass().WriteProperties(*lFixture.System);
    TDynArray<OpaaxString> lBad;
    ParticleSystem::StaticClass().ReadProperties(*lFixture.System, lJson, &lBad, &lClasses);
    REQUIRE(lBad.empty());
    CHECK(ParticleSystem::StaticClass().WriteProperties(*lFixture.System) == lJson);

    lFixture.Step();
    CHECK(lFixture.Instance.GetCount() >= lLiving);

    lFixture.Instance.Stop();
    lFixture.Step(10);
    CHECK(lFixture.Instance.GetCount() > 0);
    lFixture.Step(30);
    CHECK(lFixture.Instance.IsFinished());
}

TEST_CASE("Curves: between keys in any order, flat outside, shaped by the ease; the table follows")
{
    FloatCurve lCurve;
    CHECK(lCurve.Evaluate(0.5f) == 1.f);

    lCurve.Keys = { { 0.75f, 10.f, EEase::Linear }, { 0.25f, 0.f, EEase::Linear } };
    CHECK(lCurve.Evaluate(0.f) == 0.f);
    CHECK(lCurve.Evaluate(0.5f) == doctest::Approx(5.f));
    CHECK(lCurve.Evaluate(1.f) == 10.f);

    const TCurveTable<FloatCurve> lTable(lCurve);
    CHECK(lTable.At(0.6f) == doctest::Approx(lCurve.Evaluate(0.6f)));
    CHECK(lTable.At(2.f) == 10.f);

    lCurve.Keys[1].Ease = EEase::QuadIn;
    CHECK(lCurve.Evaluate(0.5f) == doctest::Approx(2.5f));

    ColorGradient lGradient;
    CHECK(lGradient.Evaluate(0.3f) == Vector4F{ 1.f, 1.f, 1.f, 1.f });
}
