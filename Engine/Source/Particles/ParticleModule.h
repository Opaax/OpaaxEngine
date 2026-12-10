#pragma once

#include "Object/Object.h"
#include "Object/ObjectMacros.h"
#include "Particles/ParticleTypes.h"

// =============================================================================
// ================================== USAGE ====================================
// =============================================================================
//   class WindModule final : public Opaax::ParticleUpdateModule
//   {
//       OPAAX_OBJECT(WindModule, Opaax::ParticleUpdateModule)
//
//   public:
//       float Strength = 100.f;
//       OPAAX_PROPERTIES(WindModule, OPAAX_PROP(Strength))
//
//       void Update(Opaax::ParticleChunk& InOutChunk, const Opaax::ParticleStep& InStep) const override
//       {
//           float* lVelocityX = InOutChunk[Opaax::EParticleChannel::VelocityX];
//           for (Opaax::Uint32 i = 0; i < InOutChunk.Count; ++i) { lVelocityX[i] += Strength * InStep.Delta; }
//       }
//   };
//   OPAAX_REGISTER_OBJECT(WindModule);
// =============================================================================
// ================================ END USAGE ==================================
// =============================================================================

namespace Opaax
{
    /** The step being simulated. */
    struct ParticleStep
    {
        /** Seconds. */
        float              Delta = 0.f;

        /** Where the emitter is, where it was a step before, and how it is turned (radians). */
        Vector2F           Origin         = { 0.f, 0.f };
        Vector2F           PreviousOrigin = { 0.f, 0.f };
        float              Rotation       = 0.f;

        ParticleParameters Parameters;
    };

    // =============================================================================
    // ParticleModule — a piece of how an emitter's particles behave, in one of its three stacks. Modules
    //   run on worker threads, several at once on the same object: they keep no state, and touch
    //   nothing but what they are given.
    // =============================================================================
    class ParticleModule : public Object
    {
        OPAAX_ABSTRACT_OBJECT(ParticleModule, Object)

    public:
        bool bEnabled = true;

        OPAAX_PROPERTIES(ParticleModule, OPAAX_PROP(bEnabled))
    };

    /** How many particles are born. Runs on the main thread. */
    class ParticleEmitterModule : public ParticleModule
    {
        OPAAX_ABSTRACT_OBJECT(ParticleEmitterModule, ParticleModule)

    public:
        /**
         * The particles born between InFrom (included) and InTo, in seconds of the emitter's loop. A part
         * of one is kept for the next step.
         */
        virtual float CountSpawns(float InFrom, float InTo, RandomStream& InRandom,
                                  const ParticleParameters& InParameters) const = 0;
    };

    /** What particles start with: their position around the emitter and their velocity, before it turns them. */
    class ParticleSpawnModule : public ParticleModule
    {
        OPAAX_ABSTRACT_OBJECT(ParticleSpawnModule, ParticleModule)

    public:
        virtual void Spawn(const ParticleSpawnSpan& InOutSpan, RandomStream& InRandom,
                           const ParticleParameters& InParameters) const = 0;
    };

    /** What happens to living particles each step, before they move by their velocity. */
    class ParticleUpdateModule : public ParticleModule
    {
        OPAAX_ABSTRACT_OBJECT(ParticleUpdateModule, ParticleModule)

    public:
        virtual void Update(ParticleChunk& InOutChunk, const ParticleStep& InStep) const = 0;
    };
}
