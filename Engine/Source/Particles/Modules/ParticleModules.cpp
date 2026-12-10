#include "Core/Maths/Maths.h"
#include "Particles/Modules/EmitterModules.h"
#include "Particles/Modules/SpawnModules.h"
#include "Particles/Modules/UpdateModules.h"

namespace Opaax
{
    using enum EParticleChannel;

    // =============================================================================
    // Emitter
    // =============================================================================
    float SpawnRateModule::CountSpawns(const float InFrom, const float InTo, RandomStream& InRandom,
                                 const ParticleParameters& InParameters) const
    {
        return Rate.Pick(InRandom, InParameters) * (InTo - InFrom);
    }

    float SpawnBurstModule::CountSpawns(const float InFrom, const float InTo, RandomStream& InRandom,
                                  const ParticleParameters& InParameters) const
    {
        const bool bNow = Time >= InFrom && Time < InTo;
        return bNow ? static_cast<float>(static_cast<Uint32>(Maths::Max(Amount.Pick(InRandom, InParameters), 0.f) + 0.5f)) : 0.f;
    }

    // =============================================================================
    // Spawn
    // =============================================================================
    void InitializeParticleModule::Spawn(const ParticleSpawnSpan& InOutSpan, RandomStream& InRandom,
                                   const ParticleParameters& InParameters) const
    {
        for (Uint32 i = 0; i < InOutSpan.Count; ++i)
        {
            InOutSpan[AgeRate][i]                    = 1.f / Maths::Max(Lifetime.Pick(InRandom, InParameters), 1e-3f);
            InOutSpan[EParticleChannel::Size][i]     = Size.Pick(InRandom, InParameters);
            InOutSpan[EParticleChannel::Rotation][i] = Maths::DegreesToRadians(Rotation.Pick(InRandom, InParameters));
            InOutSpan[EParticleChannel::Spin][i]     = Maths::DegreesToRadians(Spin.Pick(InRandom, InParameters));

            const float    lMix   = InRandom.NextFloat();
            const Vector4F lColor = ColorA + (ColorB - ColorA) * lMix;
            InOutSpan[Red][i]   = lColor.r;
            InOutSpan[Green][i] = lColor.g;
            InOutSpan[Blue][i]  = lColor.b;
            InOutSpan[Alpha][i] = lColor.a;
        }
    }

    void SpawnShapeModule::Spawn(const ParticleSpawnSpan& InOutSpan, RandomStream& InRandom, const ParticleParameters&) const
    {
        for (Uint32 i = 0; i < InOutSpan.Count; ++i)
        {
            const float lA = InRandom.NextFloat();
            const float lB = InRandom.NextFloat();

            Vector2F lOffset{ lA - 0.5f, lB - 0.5f };
            if (Shape == EParticleShape::Ellipse)
            {
                // The root keeps the middle from being crowded.
                const float lRadius = 0.5f * Maths::Sqrt(lA);
                const float lAngle  = Maths::DegreesToRadians(lB * 360.f);
                lOffset = { lRadius * Maths::Cos(lAngle), lRadius * Maths::Sin(lAngle) };
            }

            InOutSpan[X][i] += lOffset.x * Size.x;
            InOutSpan[Y][i] += lOffset.y * Size.y;
        }
    }

    void AddVelocityModule::Spawn(const ParticleSpawnSpan& InOutSpan, RandomStream& InRandom,
                            const ParticleParameters& InParameters) const
    {
        for (Uint32 i = 0; i < InOutSpan.Count; ++i)
        {
            const float lSpeed = Speed.Pick(InRandom, InParameters);
            const float lAngle = Maths::DegreesToRadians(Direction + Spread * (InRandom.NextFloat() - 0.5f));
            InOutSpan[VelocityX][i] += lSpeed * Maths::Cos(lAngle);
            InOutSpan[VelocityY][i] += lSpeed * Maths::Sin(lAngle);
        }
    }

    // =============================================================================
    // Update — plain loops over arrays: the compiler runs several particles at once.
    // =============================================================================
    void GravityModule::Update(ParticleChunk& InOutChunk, const ParticleStep& InStep) const
    {
        const Vector2F lChange = Acceleration * InStep.Delta;
        float* const   lX      = InOutChunk[VelocityX];
        float* const   lY      = InOutChunk[VelocityY];
        for (Uint32 i = 0; i < InOutChunk.Count; ++i) { lX[i] += lChange.x; }
        for (Uint32 i = 0; i < InOutChunk.Count; ++i) { lY[i] += lChange.y; }
    }

    void DragModule::Update(ParticleChunk& InOutChunk, const ParticleStep& InStep) const
    {
        // Never turns a particle back, however strong.
        const float  lKept = 1.f / (1.f + Maths::Max(Strength, 0.f) * InStep.Delta);
        float* const lX    = InOutChunk[VelocityX];
        float* const lY    = InOutChunk[VelocityY];
        for (Uint32 i = 0; i < InOutChunk.Count; ++i) { lX[i] *= lKept; }
        for (Uint32 i = 0; i < InOutChunk.Count; ++i) { lY[i] *= lKept; }
    }

    void SizeOverLifeModule::Update(ParticleChunk& InOutChunk, const ParticleStep&) const
    {
        const TCurveTable<FloatCurve> lTable(Curve);
        const float* const            lAge = InOutChunk[Age];
        for (Uint32 i = 0; i < InOutChunk.Count; ++i) { InOutChunk.Scale[i] *= lTable.At(lAge[i]); }
    }

    void ColorOverLifeModule::Update(ParticleChunk& InOutChunk, const ParticleStep&) const
    {
        const TCurveTable<ColorGradient> lTable(Gradient);
        const float* const               lAge = InOutChunk[Age];
        for (Uint32 i = 0; i < InOutChunk.Count; ++i)
        {
            const Vector4F lColor = lTable.At(lAge[i]);
            InOutChunk.Tint[0][i] *= lColor.r;
            InOutChunk.Tint[1][i] *= lColor.g;
            InOutChunk.Tint[2][i] *= lColor.b;
            InOutChunk.Tint[3][i] *= lColor.a;
        }
    }

    void SheetAnimationModule::Update(ParticleChunk& InOutChunk, const ParticleStep&) const
    {
        const float        lFrames = static_cast<float>(InOutChunk.FrameCount) * Maths::Max(Cycles, 0.f);
        const float* const lAge    = InOutChunk[Age];
        for (Uint32 i = 0; i < InOutChunk.Count; ++i) { InOutChunk.Frame[i] = lAge[i] * lFrames; }
    }
}
