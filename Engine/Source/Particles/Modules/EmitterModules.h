#pragma once

#include "Particles/ParticleModule.h"

namespace Opaax
{
    /** A steady flow. */
    class SpawnRateModule final : public ParticleEmitterModule
    {
        OPAAX_OBJECT(SpawnRateModule, ParticleEmitterModule)

    public:
        ParticleValue Rate{ 50.f, 50.f };

        OPAAX_PROPERTIES(SpawnRateModule, OPAAX_PROP(Rate).SetRange(0.f, 100000.f).SetTooltip("Particles a second."))

        float CountSpawns(float InFrom, float InTo, RandomStream& InRandom,
                          const ParticleParameters& InParameters) const override;
    };

    /** A group at once. */
    class SpawnBurstModule final : public ParticleEmitterModule
    {
        OPAAX_OBJECT(SpawnBurstModule, ParticleEmitterModule)

    public:
        float         Time = 0.f;
        ParticleValue Amount{ 20.f, 20.f };

        OPAAX_PROPERTIES(SpawnBurstModule,
                         OPAAX_PROP(Time).SetRange(0.f, 60.f).SetDragStep(0.01f)
                                         .SetTooltip("Seconds after the emitter starts, and after each loop."),
                         OPAAX_PROP(Amount).SetRange(0.f, 100000.f).SetTooltip("How many particles."))

        float CountSpawns(float InFrom, float InTo, RandomStream& InRandom,
                          const ParticleParameters& InParameters) const override;
    };
}
