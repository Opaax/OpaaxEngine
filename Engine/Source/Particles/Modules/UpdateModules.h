#pragma once

#include "Core/Color/ColorGradient.h"
#include "Core/Color/LinearColorJson.h"
#include "Core/Maths/FloatCurve.h"
#include "Core/Maths/MathsJson.hpp"
#include "Particles/ParticleModule.h"

namespace Opaax
{
    /** A constant pull: down, or any way (wind). */
    class GravityModule final : public ParticleUpdateModule
    {
        OPAAX_OBJECT(GravityModule, ParticleUpdateModule)

    public:
        Vector2F Acceleration = { 0.f, -300.f };

        OPAAX_PROPERTIES(GravityModule, OPAAX_PROP(Acceleration).SetTooltip("World units a second, each second."))

        void Update(ParticleChunk& InOutChunk, const ParticleStep& InStep) const override;
    };

    /** Slows particles down. */
    class DragModule final : public ParticleUpdateModule
    {
        OPAAX_OBJECT(DragModule, ParticleUpdateModule)

    public:
        float Strength = 2.f;

        OPAAX_PROPERTIES(DragModule, OPAAX_PROP(Strength).SetRange(0.f, 100.f).SetDragStep(0.05f)
                                                   .SetTooltip("0: none. Higher stops sooner."))

        void Update(ParticleChunk& InOutChunk, const ParticleStep& InStep) const override;
    };

    /** Grows or shrinks particles as they age. */
    class SizeOverLifeModule final : public ParticleUpdateModule
    {
        OPAAX_OBJECT(SizeOverLifeModule, ParticleUpdateModule)

    public:
        FloatCurve Curve{ { { 0.f, 1.f, EEase::Linear }, { 1.f, 0.f, EEase::Linear } } };

        OPAAX_PROPERTIES(SizeOverLifeModule, OPAAX_PROP(Curve).SetTooltip("Times the particle's size, from birth (0) to death (1)."))

        void Update(ParticleChunk& InOutChunk, const ParticleStep& InStep) const override;
    };

    /** Tints and fades particles as they age. */
    class ColorOverLifeModule final : public ParticleUpdateModule
    {
        OPAAX_OBJECT(ColorOverLifeModule, ParticleUpdateModule)

    public:
        ColorGradient Gradient{ { { 0.f, LinearColor(), EEase::Linear },
                                  { 1.f, LinearColor(1.f, 1.f, 1.f, 0.f), EEase::Linear } } };

        OPAAX_PROPERTIES(ColorOverLifeModule, OPAAX_PROP(Gradient).SetTooltip("Times the particle's colour, from birth (0) to death (1)."))

        void Update(ParticleChunk& InOutChunk, const ParticleStep& InStep) const override;
    };

    /** Plays the frames of the emitter's sheet over each particle's life. */
    class SheetAnimationModule final : public ParticleUpdateModule
    {
        OPAAX_OBJECT(SheetAnimationModule, ParticleUpdateModule)

    public:
        float Cycles = 1.f;

        OPAAX_PROPERTIES(SheetAnimationModule, OPAAX_PROP(Cycles).SetRange(0.f, 100.f).SetDragStep(0.1f)
                                                           .SetTooltip("How many times the sheet plays in a life."))

        void Update(ParticleChunk& InOutChunk, const ParticleStep& InStep) const override;
    };
}
