#pragma once

#include "Core/Maths/RandomStream.h"
#include "Particles/Assets/ParticleSystem.h"
#include "Renderer/QuadInstance.h"

namespace Opaax
{
    class IJobSystem;

    // =============================================================================
    // ParticleEmitterInstance — the living particles of one emitter. BeginStep takes what the step needs on
    //   the main thread; Simulate may then run on any thread. The same seed and steps give the same
    //   particles, however many threads ran them.
    // =============================================================================
    class ParticleEmitterInstance
    {
    public:
        explicit ParticleEmitterInstance(const Uint64 InSeed) : m_Random(InSeed) {}

        /** Takes the emitter to simulate, the step, and how many particles are born in it. */
        void BeginStep(const TStrongObjectPtr<ParticleEmitter>& InEmitter, const ParticleStep& InStep, bool bInSpawns);

        /** Ages, kills, spawns, updates and moves the particles, and writes what is drawn. Draw order is birth order. */
        void Simulate(IJobSystem& InJobs);

        /** The sheet's frames, as QuadInstance::UV. None: the whole texture. */
        void SetFrames(TDynArray<TFixedArray<Uint16, 4>> InFrames) { m_Frames = Move(InFrames); }

        Uint32 GetCount() const noexcept { return m_Count; }

        /** True once it spawns no more and its last particle died. */
        bool IsFinished() const noexcept { return m_bSpawnedAll && m_Count == 0; }

        /** What the last step simulated with; null before the first. */
        const ParticleEmitter* GetEmitter() const noexcept { return m_Emitter.Get(); }

        const TDynArray<QuadInstance>& GetInstances() const noexcept { return m_Instances; }

        const TDynArray<float>& GetChannel(const EParticleChannel InChannel) const noexcept
        {
            return m_Channels[static_cast<Uint32>(InChannel)];
        }

    private:
        void AgeAndRemoveDead(IJobSystem& InJobs);
        void Spawn();
        void UpdateChunk(Uint32 InChunk);

        TFixedArray<TDynArray<float>, PARTICLE_CHANNEL_COUNT> m_Channels;
        Uint32                                                m_Count = 0;

        TDynArray<QuadInstance>           m_Instances;
        TDynArray<TFixedArray<Uint16, 4>> m_Frames;
        TDynArray<Uint32>                 m_Survivors;   // kept to reuse its memory

        TStrongObjectPtr<ParticleEmitter> m_Emitter;
        ParticleStep                      m_Step;
        RandomStream                      m_Random;

        float  m_LoopTime    = 0.f;     // seconds into its loop
        float  m_SpawnCarry  = 0.f;     // the part of a particle owed
        Uint32 m_SpawnCount  = 0;
        bool   m_bSpawnedAll = false;
    };

    // =============================================================================
    // ParticleSystemInstance — a ParticleSystem playing at one place.
    // =============================================================================
    class ParticleSystemInstance
    {
    public:
        explicit ParticleSystemInstance(const Uint64 InSeed = 0) : m_Seed(InSeed) {}

        /**
         * Main thread: starts a step of InDelta seconds with the emitter at InOrigin, turned by InRotation
         * (radians). InSystem may change between two steps: its particles go on, behaving as it says now.
         */
        void BeginStep(const ParticleSystem& InSystem, float InDelta, const Vector2F& InOrigin, float InRotation);

        /** Simulates every emitter's step. */
        void Simulate(IJobSystem& InJobs);

        /** Over the value the system gives it. From the next step. */
        void SetParameter(const OpaaxStringID InName, const float InValue) { m_Parameters.Set(InName, InValue); }

        /** No more births; the living go on to their end. */
        void Stop() noexcept { m_bStopped = true; }

        bool   IsFinished() const noexcept;
        Uint32 GetCount() const noexcept;

        TDynArray<ParticleEmitterInstance>&       GetEmitters() noexcept { return m_Emitters; }
        const TDynArray<ParticleEmitterInstance>& GetEmitters() const noexcept { return m_Emitters; }

    private:
        TDynArray<ParticleEmitterInstance> m_Emitters;
        ParticleParameters                 m_Parameters;
        Uint64                             m_Seed = 0;
        Vector2F                           m_Origin   = { 0.f, 0.f };
        bool                               m_bStarted = false;
        bool                               m_bStopped = false;
    };
}
