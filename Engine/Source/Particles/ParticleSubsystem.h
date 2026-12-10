#pragma once

#include "Core/Jobs/ParallelTask.h"
#include "Core/Log/Logger.h"
#include "Particles/ParticleSimulation.h"
#include "Resources/Asset/AssetHandle.h"
#include "World/Entity/EntityTypes.h"
#include "World/Systems/WorldSubsystem.h"

// =============================================================================
// ================================== USAGE ====================================
// =============================================================================
// In a behaviour, with a TAssetRef<ParticleSystem> Dust property:
//
//   void Rabbit::OnLanded(float InSpeed)
//   {
//       const Uint32 lDust = SpawnParticles(Dust, GetTransform().Position);
//       GetSubsystem<ParticleSubsystem>()->SetParameter(lDust, OPAAX_ID("Impact"), InSpeed / 500.f);
//   }
// =============================================================================
// ================================ END USAGE ==================================
// =============================================================================

namespace Opaax
{
    // =============================================================================
    // ParticlePlaying — an effect under way.
    // =============================================================================
    struct ParticlePlaying
    {
        /** What Stop and SetParameter take. Never 0. */
        Uint32 Id = 0;

        /** Loaded from its file, or made in code. */
        TAssetHandle<ParticleSystem>     Asset;
        TStrongObjectPtr<ParticleSystem> Owned;

        /** Played by a ParticleSystemComponent: its entity, and the file it named then. */
        EntityID    Source = ENTITY_NONE;
        OpaaxString SourcePath;

        Vector2F               Position = { 0.f, 0.f };
        float                  Rotation = 0.f;   // degrees
        ParticleSystemInstance Instance;

        /** The effect, or null when its file did not load. */
        const ParticleSystem* Get() const { return Owned ? Owned.Get() : Asset.Get(); }
    };

    // =============================================================================
    // ParticleSubsystem — the effects of a world, stepped with it: paused, they hold still, and they are the
    //   same at any frame rate. A step starts on the job system and is finished when the world is drawn.
    //   Edit worlds have one: the effects placed in a level play in the viewport. They are never saved.
    // =============================================================================
    class ParticleSubsystem final : public WorldSubsystem
    {
        OPAAX_OBJECT(ParticleSubsystem, WorldSubsystem)

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        /** With fewer particles than this alive, a step runs at once: waking the workers would cost more. */
        static constexpr Uint32 MIN_PARTICLES_FOR_JOBS = 4096;

        /**
         * Plays InSystem at InPosition, turned by InRotation (degrees), from the next step, until it ends.
         * @return What Stop and SetParameter take; 0 when it is empty or did not load
         */
        Uint32 Spawn(const TAssetRef<ParticleSystem>& InSystem, const Vector2F& InPosition, float InRotation = 0.f);
        Uint32 Spawn(TStrongObjectPtr<ParticleSystem> InSystem, const Vector2F& InPosition, float InRotation = 0.f);

        /** Plays InSource's ParticleSystemComponent from its start; the one under way stops. 0 as Spawn. */
        Uint32 Play(EntityID InSource);

        /** Gives the effect InId a parameter, from its next step. */
        void SetParameter(Uint32 InId, OpaaxStringID InName, float InValue);

        /** No more births for the effect InId; its living particles finish. */
        void Stop(Uint32 InId);

        /** Ends every effect now, its particles with it. Those of entities start again at the next step. */
        void Clear();

        /** Waits for the step under way, taking part in it: then its particles can be read. */
        void Finish();

        /** The effects under way. Finish first to read their particles. */
        const TDynArray<TUniquePtr<ParticlePlaying>>& GetPlaying() const noexcept { return m_Playing; }

        /** The particles alive. */
        Uint32 GetCount();

        /** What the last step took of the main thread, in milliseconds: starting it and finishing it. */
        double GetMainThreadMs() const noexcept { return m_MainThreadMs; }

        // =============================================================================
        // Override
        // =============================================================================
    public:
        //~Begin WorldSubsystem interface
        /** After gameplay, so an effect spawned in a step is seen in it. */
        Int32 GetTickOrder() const override { return WorldSubsystemOrder::Presentation + 70; }

        void FixedUpdate(double InFixedDeltaTime) override;
        void Shutdown() override;
        //~End WorldSubsystem interface

        // =============================================================================
        // Members
        // =============================================================================
    private:
        /** An effect to fill, one that ended when there is one: its arrays are reused. */
        ParticlePlaying& Add();

        ParticlePlaying* Find(Uint32 InId);

        /** Plays the components seen for the first time, follows their entities, stops those gone. */
        void FollowSources();

        /** Where each frame of InEmitter's sheet is in its texture. */
        TDynArray<TFixedArray<Uint16, 4>> LoadFrames(const ParticleEmitter& InEmitter) const;

        TDynArray<TUniquePtr<ParticlePlaying>> m_Playing;
        TDynArray<TUniquePtr<ParticlePlaying>> m_Ended;

        /** The entities whose component was seen, for bPlayOnStart. */
        TUnorderedSet<Uint32> m_SeenSources;

        /** The step under way, and the emitters it simulates. */
        ParallelTask                        m_Task;
        TDynArray<ParticleEmitterInstance*> m_Stepped;

        Uint32 m_NextId       = 1;
        double m_MainThreadMs = 0.0;
    };
}
