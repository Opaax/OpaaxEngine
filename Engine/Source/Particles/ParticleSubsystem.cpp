#include "Particles/ParticleSubsystem.h"

#include "Application/Services/IJobSystem.h"
#include "Application/Services/IPaths.h"
#include "Core/Algo/Algo.h"
#include "Core/Maths/Maths.h"
#include "Core/Profiling/Profiler.h"
#include "Core/Time/Clock.h"
#include "Particles/ParticleSystemComponent.h"
#include "Resources/Asset/AssetResource.h"
#include "World/Components/TransformComponent.h"
#include "World/Entity/Entity.h"
#include "World/Entity/EntityHierarchy.h"
#include "World/Systems/WorldContext.h"
#include "World/World.h"

namespace Opaax
{
    namespace
    {
        double MillisecondsSince(const Uint64 InStart) { return static_cast<double>(Clock::NowNanoseconds() - InStart) / 1e6; }
    }

    // =========================================================================
    // Playing
    // =========================================================================
    ParticlePlaying& ParticleSubsystem::Add()
    {
        // Each is an allocation of its own: adding one never moves those a job simulates.
        TUniquePtr<ParticlePlaying> lPlaying;
        if (m_Ended.empty())
        {
            lPlaying = MakeUnique<ParticlePlaying>();
        }
        else
        {
            lPlaying = Move(m_Ended.back());
            m_Ended.pop_back();
        }

        lPlaying->Id     = m_NextId++;
        lPlaying->Source = ENTITY_NONE;
        lPlaying->Asset  = TAssetHandle<ParticleSystem>();
        lPlaying->Owned.Reset();
        lPlaying->Instance.Restart(lPlaying->Id);

        m_Playing.emplace_back(Move(lPlaying));
        return *m_Playing.back();
    }

    Uint32 ParticleSubsystem::Spawn(const TAssetRef<ParticleSystem>& InSystem, const Vector2F& InPosition, const float InRotation)
    {
        if (InSystem.IsEmpty())
        {
            return 0;
        }

        TAssetHandle<ParticleSystem> lSystem = LoadAsset(GetContext().Resources, GetContext().Paths, InSystem);
        if (lSystem.Get() == nullptr)
        {
            return 0;   // the loader logged why
        }

        ParticlePlaying& lPlaying = Add();
        lPlaying.Asset    = Move(lSystem);
        lPlaying.Position = InPosition;
        lPlaying.Rotation = InRotation;
        return lPlaying.Id;
    }

    Uint32 ParticleSubsystem::Spawn(TStrongObjectPtr<ParticleSystem> InSystem, const Vector2F& InPosition, const float InRotation)
    {
        if (!InSystem)
        {
            return 0;
        }

        ParticlePlaying& lPlaying = Add();
        lPlaying.Owned    = Move(InSystem);
        lPlaying.Position = InPosition;
        lPlaying.Rotation = InRotation;
        return lPlaying.Id;
    }

    Uint32 ParticleSubsystem::Play(const EntityID InSource)
    {
        for (const TUniquePtr<ParticlePlaying>& lPlaying : m_Playing)
        {
            if (lPlaying->Source == InSource)
            {
                lPlaying->Source = ENTITY_NONE;
                lPlaying->Instance.Stop();
            }
        }

        Entity lEntity(InSource, &GetWorld());
        const ParticleSystemComponent* lComponent = lEntity.IsValid() ? lEntity.TryGet<ParticleSystemComponent>() : nullptr;
        if (lComponent == nullptr)
        {
            return 0;
        }

        const ParticleSystemComponent lSettings = *lComponent;
        const TransformComponent      lAt       = EntityHierarchy::WorldTransform(lEntity);

        TAssetRef<ParticleSystem> lSystem;
        lSystem.Path = lSettings.System.Path;

        const Uint32 lId = Spawn(lSystem, lAt.Position, lAt.Rotation);
        if (ParticlePlaying* lPlaying = Find(lId))
        {
            lPlaying->Source     = InSource;
            lPlaying->SourcePath = lSettings.System.Path;
            lPlaying->Instance.Restart(lSettings.Seed);
        }
        return lId;
    }

    ParticlePlaying* ParticleSubsystem::Find(const Uint32 InId)
    {
        for (const TUniquePtr<ParticlePlaying>& lPlaying : m_Playing)
        {
            if (lPlaying->Id == InId) { return lPlaying.get(); }
        }
        return nullptr;
    }

    void ParticleSubsystem::SetParameter(const Uint32 InId, const OpaaxStringID InName, const float InValue)
    {
        if (ParticlePlaying* lPlaying = Find(InId)) { lPlaying->Instance.SetParameter(InName, InValue); }
    }

    void ParticleSubsystem::Stop(const Uint32 InId)
    {
        if (ParticlePlaying* lPlaying = Find(InId)) { lPlaying->Instance.Stop(); }
    }

    void ParticleSubsystem::Clear()
    {
        m_Task.Finish();
        m_Stepped.clear();
        m_Playing.clear();
        m_SeenSources.clear();
    }

    Uint32 ParticleSubsystem::GetCount()
    {
        Finish();

        Uint32 lCount = 0;
        for (const TUniquePtr<ParticlePlaying>& lPlaying : m_Playing) { lCount += lPlaying->Instance.GetCount(); }
        return lCount;
    }

    // =========================================================================
    // Step
    // =========================================================================
    void ParticleSubsystem::Finish()
    {
        if (!m_Task.IsPending())
        {
            return;
        }

        OPAAX_STAT_SCOPE("ParticlesFinish");
        const Uint64 lStart = Clock::NowNanoseconds();
        m_Task.Finish();
        m_MainThreadMs += MillisecondsSince(lStart);
    }

    void ParticleSubsystem::FollowSources()
    {
        World& lWorld = GetWorld();

        // Collected first: playing loads the effect, which must not happen inside the view.
        TDynArray<EntityID> lToPlay;
        lWorld.Each<ParticleSystemComponent>([&](const EntityID InEntity, const ParticleSystemComponent& InComponent)
        {
            if (!InComponent.System.IsEmpty() && m_SeenSources.insert(static_cast<Uint32>(InEntity)).second
                && InComponent.bPlayOnStart)
            {
                lToPlay.push_back(InEntity);
            }
        });

        for (const TUniquePtr<ParticlePlaying>& lPlaying : m_Playing)
        {
            if (lPlaying->Source == ENTITY_NONE) { continue; }

            Entity lEntity(lPlaying->Source, &lWorld);
            const ParticleSystemComponent* lComponent = lEntity.IsValid() ? lEntity.TryGet<ParticleSystemComponent>() : nullptr;
            if (lComponent == nullptr || lComponent->System.IsEmpty())
            {
                // Gone: a component put back on the entity is a new one.
                m_SeenSources.erase(static_cast<Uint32>(lPlaying->Source));
                lPlaying->Source = ENTITY_NONE;
                lPlaying->Instance.Stop();
                continue;
            }

            const TransformComponent lAt = EntityHierarchy::WorldTransform(lEntity);
            lPlaying->Position = lAt.Position;
            lPlaying->Rotation = lAt.Rotation;

            // Another effect picked in the Inspector.
            if (lComponent->System.Path != lPlaying->SourcePath) { lToPlay.push_back(lPlaying->Source); }
        }

        for (const EntityID lSource : lToPlay) { Play(lSource); }
    }

    TDynArray<TFixedArray<Uint16, 4>> ParticleSubsystem::LoadFrames(const ParticleEmitter& InEmitter) const
    {
        TDynArray<TFixedArray<Uint16, 4>> lFrames;
        if (InEmitter.Sheet.IsEmpty())
        {
            return lFrames;
        }

        const WorldContext&             lContext = GetContext();
        const TAssetHandle<SpriteSheet> lSheet   = LoadAsset(lContext.Resources, lContext.Paths, InEmitter.Sheet);
        if (lSheet.Get() == nullptr)
        {
            return lFrames;
        }

        const TAssetHandle<Texture2D> lTexture = LoadAsset(lContext.Resources, lContext.Paths, lSheet.Get()->Texture);
        if (lTexture.Get() == nullptr)
        {
            return lFrames;
        }

        const auto lPack = [](const float InValue) { return static_cast<Uint16>(Maths::Clamp(InValue, 0.f, 1.f) * 65535.f + 0.5f); };
        for (const SpriteFrame& lFrame : lSheet.Get()->Frames)
        {
            const SpriteUVRect lUV = MakeFrameUV(lFrame, lTexture.Get()->GetWidth(), lTexture.Get()->GetHeight());
            lFrames.push_back({ lPack(lUV.UVMin.x), lPack(lUV.UVMin.y), lPack(lUV.UVMax.x), lPack(lUV.UVMax.y) });
        }
        return lFrames;
    }

    void ParticleSubsystem::FixedUpdate(const double InFixedDeltaTime)
    {
        OPAAX_STAT_SCOPE("Particles");

        const Uint64 lStart = Clock::NowNanoseconds();

        // Several steps in a frame: the one before was not drawn.
        m_Task.Finish();
        FollowSources();

        // The effects that ended keep their arrays for the next ones.
        Uint32 lAlive = 0;
        for (TUniquePtr<ParticlePlaying>& lPlaying : m_Playing)
        {
            if (lPlaying->Get() == nullptr || lPlaying->Instance.IsFinished()) { m_Ended.emplace_back(Move(lPlaying)); }
            else                                                              { lAlive += lPlaying->Instance.GetCount(); }
        }
        Algo::RemoveIf(m_Playing, [](const TUniquePtr<ParticlePlaying>& InPlaying) { return InPlaying == nullptr; });

        m_Stepped.clear();
        for (const TUniquePtr<ParticlePlaying>& lPlaying : m_Playing)
        {
            lPlaying->Instance.BeginStep(*lPlaying->Get(), static_cast<float>(InFixedDeltaTime), lPlaying->Position,
                                         Maths::DegreesToRadians(lPlaying->Rotation));

            for (ParticleEmitterInstance& lEmitter : lPlaying->Instance.GetEmitters())
            {
                if (lEmitter.TakeEmitterChanged()) { lEmitter.SetFrames(LoadFrames(*lEmitter.GetEmitter())); }
                m_Stepped.emplace_back(&lEmitter);
            }
        }

        IJobSystem* const lJobs = GetContext().Jobs;
        if (lJobs == nullptr || lAlive < MIN_PARTICLES_FOR_JOBS)
        {
            for (ParticleEmitterInstance* lEmitter : m_Stepped) { lEmitter->Simulate(IJobSystem::Null()); }
        }
        else
        {
            m_Task = lJobs->StartParallelFor(static_cast<Uint32>(m_Stepped.size()), [this, lJobs](const Uint32 InIndex)
            {
                m_Stepped[InIndex]->Simulate(*lJobs);
            });
        }
        m_MainThreadMs = MillisecondsSince(lStart);
    }

    void ParticleSubsystem::Shutdown()
    {
        Clear();
        m_Ended.clear();
    }
}
