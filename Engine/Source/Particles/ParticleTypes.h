#pragma once

#include "Core/Maths/MathTypes.h"
#include "Core/Maths/RandomStream.h"
#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Core/String/OpaaxStringID.hpp"
#include "Core/String/OpaaxStringIDJson.h"

namespace Opaax
{
    /** What a particle keeps from one step to the next. Each is an array of floats, one per particle. */
    enum class EParticleChannel : Uint8
    {
        X, Y,
        VelocityX, VelocityY,
        Age,                    // 0 at birth, 1 at death
        AgeRate,                // 1 / lifetime
        Size,
        Rotation, Spin,         // radians, radians a second
        Red, Green, Blue, Alpha,
        Count
    };

    inline constexpr Uint32 PARTICLE_CHANNEL_COUNT = static_cast<Uint32>(EParticleChannel::Count);

    /** Most particles a module is given at once. */
    inline constexpr Uint32 PARTICLE_CHUNK_SIZE = 2048;

    // =============================================================================
    // ParticleParameters — numbers gameplay gives a playing system by name ("ImpactSpeed").
    // =============================================================================
    class ParticleParameters
    {
    public:
        void Set(const OpaaxStringID InName, const float InValue)
        {
            for (TPair<OpaaxStringID, float>& lEntry : m_Values)
            {
                if (lEntry.first == InName) { lEntry.second = InValue; return; }
            }
            m_Values.emplace_back(InName, InValue);
        }

        /** InName's value; 1 for an unknown or an empty name, which multiplies nothing. */
        float Get(const OpaaxStringID InName) const noexcept
        {
            for (const TPair<OpaaxStringID, float>& lEntry : m_Values)
            {
                if (lEntry.first == InName) { return lEntry.second; }
            }
            return 1.f;
        }

        const TDynArray<TPair<OpaaxStringID, float>>& GetAll() const noexcept { return m_Values; }
        void Clear() noexcept { m_Values.clear(); }

    private:
        TDynArray<TPair<OpaaxStringID, float>> m_Values;
    };

    // =============================================================================
    // ParticleValue — a number picked between Min and Max (the same: always that one), times a parameter
    //   when it names one.
    // =============================================================================
    struct ParticleValue
    {
        float         Min = 0.f;
        float         Max = 0.f;
        OpaaxStringID Parameter;

        ParticleValue() = default;
        ParticleValue(const float InMin, const float InMax) : Min(InMin), Max(InMax) {}

        float Pick(RandomStream& InRandom, const ParticleParameters& InParameters) const
        {
            return InRandom.Range(Min, Max) * InParameters.Get(Parameter);
        }

        OPAAX_PROPERTIES(ParticleValue,
                         OPAAX_PROP(Min),
                         OPAAX_PROP(Max),
                         OPAAX_PROP(Parameter).SetTooltip("Multiplied by this parameter of the system. Empty: as it is."))
    };

    /** Particles just born, for a spawn module. */
    struct ParticleSpawnSpan
    {
        TFixedArray<float*, PARTICLE_CHANNEL_COUNT> Channels{};
        Uint32                                      Count = 0;

        float* operator[](const EParticleChannel InChannel) const noexcept
        {
            return Channels[static_cast<Uint32>(InChannel)];
        }
    };

    /**
     * A chunk of living particles, for an update module. What only this step's picture needs is started
     * afresh each step: Scale and Tint at 1 (they multiply the particle's Size and colour), Frame at the
     * emitter's.
     */
    struct ParticleChunk : ParticleSpawnSpan
    {
        float* Scale = nullptr;
        float* Tint[4] = {};
        float* Frame = nullptr;

        /** The frames of the emitter's sheet (1 without one). */
        Uint32 FrameCount = 1;
    };
}
