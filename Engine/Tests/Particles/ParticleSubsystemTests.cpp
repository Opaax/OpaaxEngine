// Suite: ParticleSubsystem — the effects of a world: spawned in code or by a component, stepped with it,
// held by a pause, stopped with their entity, simulated on jobs, cleared while one runs.
#include <doctest.h>

#include "../TestFolderPaths.h"
#include "../TestTempDir.h"
#include "Application/Services/IJobSystem.h"
#include "Engine/Config/EngineConfigData.h"
#include "Engine/Subsystems/EngineEventBus.h"
#include "Input/InputManager.h"
#include "Particles/Modules/EmitterModules.h"
#include "Object/ObjectClassRegistry.h"
#include "Particles/Modules/SpawnModules.h"
#include "Particles/Modules/UpdateModules.h"
#include "Particles/ParticleSubsystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "Renderer/DebugDraw.h"
#include "Resources/Asset/AssetFile.h"
#include "Resources/ResourceManager.h"
#include "World/Components/TransformComponent.h"
#include "World/Entity/Entity.h"
#include "World/Systems/WorldContext.h"
#include "World/World.h"
#include "World/WorldManager.h"

using namespace Opaax;

namespace
{
    constexpr double STEP = 1.0 / 60.0;

    struct ParticleWorld
    {
        TestTempDir         Dir{ "ParticleSubsystem" };
        TestFolderPaths     Paths{ Dir.Path() };
        ObjectClassRegistry Classes;

        ResourceManager  Resources;
        EngineEventBus   Events;
        DebugDraw        Debug;
        EngineConfigData Config;
        InputManager     Input;
        JobSystem        Jobs;
        WorldManager     Worlds;

        World*             TheWorld  = nullptr;
        ParticleSubsystem* Particles = nullptr;

        ParticleWorld()
        {
            Classes.Register<ParticleSystem>();
            Classes.Register<ParticleEmitter>();
            Classes.Register<SpawnBurstModule>();
            Classes.Register<InitializeParticleModule>();
            Classes.Register<AddVelocityModule>();
            Classes.Register<ColorOverLifeModule>();
            Resources.SetObjectClasses(&Classes);

            TheWorld = Worlds.CreateWorld("Particles", EWorldMode::Play);
            REQUIRE(TheWorld != nullptr);

            WorldContext lContext{ *TheWorld, Resources, Paths, Events, Input, Config,
                                   /*Actions*/ nullptr, /*UI*/ nullptr, Debug };
            lContext.Jobs = &Jobs;
            TheWorld->SetContext(lContext);
            TheWorld->GetSubsystems().Add<ParticleSubsystem>();
            TheWorld->GetSubsystems().StartupAll();

            Particles = TheWorld->GetSubsystems().GetSubsystem<ParticleSubsystem>();
            REQUIRE(Particles != nullptr);
            REQUIRE(Worlds.SetActiveWorld(TheWorld));
        }

        /** A frame that takes InSteps fixed steps. */
        void Frame(const Uint32 InSteps = 1)
        {
            Worlds.Update(STEP);
            for (Uint32 i = 0; i < InSteps; ++i) { Worlds.FixedUpdate(STEP); }
        }

        /** One emitter that bursts InCount particles living InLifetime seconds, once. */
        static TStrongObjectPtr<ParticleSystem> MakeBurst(const float InCount, const float InLifetime)
        {
            TStrongObjectPtr<ParticleSystem> lSystem  = NewObject<ParticleSystem>();
            ParticleEmitter&                 lEmitter = *lSystem->Emitters[0];
            lEmitter.bLoop        = false;
            lEmitter.Duration     = 0.1f;
            lEmitter.MaxParticles = 100000;

            TStrongObjectPtr<SpawnBurstModule> lBurst = NewObject<SpawnBurstModule>();
            lBurst->Amount = { InCount, InCount };
            lBurst->Amount.Parameter = OPAAX_ID("Impact");
            lEmitter.EmitterModules.clear();
            lEmitter.EmitterModules.emplace_back(lBurst);
            Cast<InitializeParticleModule>(lEmitter.SpawnModules[0].Get())->Lifetime = { InLifetime, InLifetime };
            return lSystem;
        }
    };
}

TEST_CASE("ParticleSubsystem: a burst plays from the next step, then is let go and its memory reused")
{
    ParticleWorld lWorld;
    const Uint32  lId = lWorld.Particles->Spawn(ParticleWorld::MakeBurst(30.f, 0.2f), { 10.f, 0.f });
    CHECK(lId != 0);
    CHECK(lWorld.Particles->GetCount() == 0);

    lWorld.Frame();
    CHECK(lWorld.Particles->GetCount() == 30);

    lWorld.Frame(15);
    CHECK(lWorld.Particles->GetCount() == 0);
    CHECK(lWorld.Particles->GetPlaying().empty());

    const Uint32 lNext = lWorld.Particles->Spawn(ParticleWorld::MakeBurst(7.f, 0.2f), { 0.f, 0.f });
    CHECK(lNext != lId);
    lWorld.Frame();
    CHECK(lWorld.Particles->GetCount() == 7);

    CHECK(lWorld.Particles->Spawn(TStrongObjectPtr<ParticleSystem>(), { 0.f, 0.f }) == 0);
    CHECK(lWorld.Particles->Spawn(TAssetRef<ParticleSystem>(), { 0.f, 0.f }) == 0);
}

TEST_CASE("ParticleSubsystem: a paused world holds its particles still")
{
    ParticleWorld lWorld;
    lWorld.Particles->Spawn(ParticleWorld::MakeBurst(10.f, 1.f), { 0.f, 0.f });
    lWorld.Frame(5);
    lWorld.Particles->Finish();
    const Vector2F lAt = lWorld.Particles->GetPlaying()[0]->Instance.GetEmitters()[0].GetInstances()[0].Position;

    lWorld.Worlds.SetPaused(true);
    lWorld.Frame(200);
    CHECK(lWorld.Particles->GetCount() == 10);
    CHECK(lWorld.Particles->GetPlaying()[0]->Instance.GetEmitters()[0].GetInstances()[0].Position == lAt);

    lWorld.Worlds.SetPaused(false);
    lWorld.Frame(60);
    CHECK(lWorld.Particles->GetCount() == 0);
}

TEST_CASE("ParticleSubsystem: a component's effect follows its entity, changes with it, and outlives it")
{
    ParticleWorld lWorld;
    REQUIRE(AssetFile::Save(lWorld.Dir.Sub("Long.opaaxasset"), *ParticleWorld::MakeBurst(10.f, 1.f)));
    REQUIRE(AssetFile::Save(lWorld.Dir.Sub("Other.opaaxasset"), *ParticleWorld::MakeBurst(3.f, 1.f)));

    Entity lEntity = lWorld.TheWorld->CreateEntity("Torch");
    lEntity.Get<TransformComponent>().Position = { 50.f, 0.f };
    lEntity.Add<ParticleSystemComponent>().System.Path = OpaaxString("Long.opaaxasset");

    lWorld.Frame();
    REQUIRE(lWorld.Particles->GetPlaying().size() == 1);
    CHECK(lWorld.Particles->GetCount() == 10);
    CHECK(lWorld.Particles->GetPlaying()[0]->Source == lEntity.GetHandle());

    lEntity.Get<TransformComponent>().Position = { 80.f, 0.f };
    lWorld.Frame();
    CHECK(lWorld.Particles->GetPlaying()[0]->Position == Vector2F{ 80.f, 0.f });

    // Another file: it plays, and the first one's particles finish.
    lEntity.Get<ParticleSystemComponent>().System.Path = OpaaxString("Other.opaaxasset");
    lWorld.Frame();
    CHECK(lWorld.Particles->GetCount() == 13);

    // Started again by gameplay.
    CHECK(lWorld.Particles->Play(lEntity.GetHandle()) != 0);
    lWorld.Frame();
    CHECK(lWorld.Particles->GetCount() == 16);

    lWorld.TheWorld->DestroyEntity(lEntity);
    lWorld.Frame();
    CHECK(lWorld.Particles->GetCount() == 16);
    lWorld.Frame(65);
    CHECK(lWorld.Particles->GetPlaying().empty());

    // Not on start: only when asked.
    Entity lQuiet = lWorld.TheWorld->CreateEntity("Quiet");
    ParticleSystemComponent& lSettings = lQuiet.Add<ParticleSystemComponent>();
    lSettings.System.Path  = OpaaxString("Long.opaaxasset");
    lSettings.bPlayOnStart = false;
    lWorld.Frame(3);
    CHECK(lWorld.Particles->GetPlaying().empty());
}

TEST_CASE("ParticleSubsystem: parameters and Stop reach the effect they name")
{
    ParticleWorld lWorld;
    const Uint32  lHard = lWorld.Particles->Spawn(ParticleWorld::MakeBurst(10.f, 1.f), { 0.f, 0.f });
    const Uint32  lNone = lWorld.Particles->Spawn(ParticleWorld::MakeBurst(10.f, 1.f), { 0.f, 0.f });
    lWorld.Particles->SetParameter(lHard, OPAAX_ID("Impact"), 3.f);
    lWorld.Particles->Stop(lNone);
    lWorld.Particles->Stop(12345);

    lWorld.Frame();
    CHECK(lWorld.Particles->GetCount() == 30);
}

TEST_CASE("ParticleSubsystem: thousands of particles run on jobs, the same as without, at any steps a frame")
{
    const auto lRun = [](const bool bInJobs, const Uint32 InStepsAFrame)
    {
        ParticleWorld lWorld;
        if (!bInJobs) { lWorld.TheWorld->GetContext()->Jobs = nullptr; }
        lWorld.Particles->Spawn(ParticleWorld::MakeBurst(20000.f, 1.f), { 0.f, 0.f });
        for (Uint32 lSteps = 0; lSteps < 12; lSteps += InStepsAFrame) { lWorld.Frame(InStepsAFrame); }
        lWorld.Particles->Finish();
        return lWorld.Particles->GetPlaying()[0]->Instance.GetEmitters()[0].GetInstances();
    };

    const TDynArray<QuadInstance> lExpected = lRun(false, 1);
    REQUIRE(lExpected.size() == 20000);

    for (const Uint32 lSteps : { 1u, 3u })
    {
        const TDynArray<QuadInstance> lGot = lRun(true, lSteps);
        REQUIRE(lGot.size() == lExpected.size());

        Uint32 lDifferent = 0;
        for (Uint64 i = 0; i < lGot.size(); ++i) { lDifferent += lGot[i].Position != lExpected[i].Position ? 1u : 0u; }
        CHECK(lDifferent == 0);
    }
}

TEST_CASE("ParticleSubsystem: cleared, spawned into and destroyed while a step runs on jobs")
{
    ParticleWorld lWorld;
    for (Uint32 i = 0; i < 20; ++i)
    {
        for (Uint32 lEffect = 0; lEffect < 20; ++lEffect)
        {
            lWorld.Particles->Spawn(ParticleWorld::MakeBurst(2000.f, 1.f), { 0.f, 0.f });
        }
        lWorld.Frame(2);
        lWorld.Particles->Spawn(ParticleWorld::MakeBurst(10.f, 1.f), { 0.f, 0.f });   // the step still runs
        if (i % 2 == 0) { lWorld.Particles->Clear(); }
    }
    CHECK(lWorld.Particles->GetCount() > 0);

    // A level change while one runs.
    lWorld.Frame();
    lWorld.Worlds.DestroyWorld(lWorld.TheWorld);
    CHECK(lWorld.Worlds.GetActiveWorld() == nullptr);
}

TEST_CASE("ParticleSystemComponent: JSON round trip, and the defaults of an old map")
{
    ParticleSystemComponent lComponent;
    lComponent.System.Path  = OpaaxString("Particles/Torch.opaaxasset");
    lComponent.bPlayOnStart = false;
    lComponent.Seed         = 9;

    const ParticleSystemComponent lRead = nlohmann::json(lComponent).get<ParticleSystemComponent>();
    CHECK(lRead.System.Path == lComponent.System.Path);
    CHECK_FALSE(lRead.bPlayOnStart);
    CHECK(lRead.Seed == 9);

    CHECK(nlohmann::json::object().get<ParticleSystemComponent>().bPlayOnStart);
}
