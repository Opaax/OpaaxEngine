#pragma once

#include "Core/Color/LinearColor.h"
#include "Core/Color/LinearColorJson.h"
#include "Core/Maths/MathsJson.hpp"
#include "Core/Reflection/OpaaxEnum.h"
#include "Particles/ParticleModule.h"

namespace Opaax
{
    /** Where in its area a particle is born. */
    enum class EParticleShape : Uint8
    {
        Ellipse,
        Box
    };

    /** Enum to string. */
    inline const char* ToString(const EParticleShape InShape) noexcept
    {
        return InShape == EParticleShape::Box ? "Box" : "Ellipse";
    }
}

OPAAX_ENUM_VALUES(Opaax::EParticleShape, Ellipse, Box)

namespace Opaax
{
    /** How long particles live and how they look at birth. */
    class InitializeParticleModule final : public ParticleSpawnModule
    {
        OPAAX_OBJECT(InitializeParticleModule, ParticleSpawnModule)

    public:
        ParticleValue Lifetime{ 0.6f, 1.f };
        ParticleValue Size{ 8.f, 16.f };
        ParticleValue Rotation;
        ParticleValue Spin;
        LinearColor   ColorA;
        LinearColor   ColorB;

        OPAAX_PROPERTIES(InitializeParticleModule,
                         OPAAX_PROP(Lifetime).SetRange(0.f, 60.f).SetDragStep(0.01f).SetTooltip("Seconds."),
                         OPAAX_PROP(Size).SetRange(0.f, 4096.f).SetTooltip("World units."),
                         OPAAX_PROP(Rotation).SetRange(-360.f, 360.f).SetTooltip("Degrees."),
                         OPAAX_PROP(Spin).SetRange(-3600.f, 3600.f).SetTooltip("Degrees a second."),
                         OPAAX_PROP(ColorA).SetTooltip("Each particle takes a colour between A and B."),
                         OPAAX_PROP(ColorB))

        void Spawn(const ParticleSpawnSpan& InOutSpan, RandomStream& InRandom,
                   const ParticleParameters& InParameters) const override;
    };

    /** Spreads the births over an area around the emitter. */
    class SpawnShapeModule final : public ParticleSpawnModule
    {
        OPAAX_OBJECT(SpawnShapeModule, ParticleSpawnModule)

    public:
        EParticleShape Shape = EParticleShape::Ellipse;
        Vector2F       Size  = { 50.f, 50.f };

        OPAAX_PROPERTIES(SpawnShapeModule,
                         OPAAX_PROP(Shape),
                         OPAAX_PROP(Size).SetRange(0.f, 100000.f).SetTooltip("Full width and height, in world units."))

        void Spawn(const ParticleSpawnSpan& InOutSpan, RandomStream& InRandom,
                   const ParticleParameters& InParameters) const override;
    };

    /** Sends particles off in a cone. */
    class AddVelocityModule final : public ParticleSpawnModule
    {
        OPAAX_OBJECT(AddVelocityModule, ParticleSpawnModule)

    public:
        ParticleValue Speed{ 50.f, 150.f };
        float         Direction = 90.f;
        float         Spread    = 60.f;

        OPAAX_PROPERTIES(AddVelocityModule,
                         OPAAX_PROP(Speed).SetRange(0.f, 100000.f).SetTooltip("World units a second."),
                         OPAAX_PROP(Direction).SetRange(-360.f, 360.f).SetTooltip("Degrees: 0 is right, 90 is up."),
                         OPAAX_PROP(Spread).SetRange(0.f, 360.f).SetTooltip("The cone's full angle. 360: every way."))

        void Spawn(const ParticleSpawnSpan& InOutSpan, RandomStream& InRandom,
                   const ParticleParameters& InParameters) const override;
    };
}
