#pragma once

#include <nlohmann/json.hpp>

#include "Core/Maths/MathTypes.h"
#include "Core/Maths/Maths.h"        // Max
#include "Core/Maths/MathsJson.hpp"
#include "Core/Reflection/OpaaxEnum.h"
#include "Core/Reflection/OpaaxEnumJson.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Core/String/OpaaxStringID.hpp"
#include "Core/String/OpaaxStringIDJson.h"
#include "Resources/Asset/AssetRef.h"
#include "Physics/Collision/CollisionChannel.h"
#include "Physics/PhysicsTypes.h"

namespace Opaax
{
    /** Which way a mover's capsule lies: standing (along y) or lying (along x). */
    enum class EMoverAxis : Uint8
    {
        Vertical,
        Horizontal
    };

    /** Enum to string. */
    inline const char* ToString(const EMoverAxis InAxis) noexcept
    {
        switch (InAxis)
        {
        case EMoverAxis::Vertical:   return "Vertical";
        case EMoverAxis::Horizontal: return "Horizontal";
        }

        return "Vertical";
    }
}

OPAAX_ENUM_VALUES(Opaax::EMoverAxis, Vertical, Horizontal)

namespace Opaax
{
    class Mover;

    // =============================================================================
    // MoverInput — this step's intent, written by a controller (player, AI, ...) and read by
    //   the active mode. Runtime only, not saved.
    // =============================================================================
    struct MoverInput
    {
        /** Desired direction. Ground modes use x as a [-1..1] throttle and ignore y. */
        Vector2F MoveDir = { 0.f, 0.f };

        /** One-shot request, consumed by the mode. */
        bool bJump = false;
    };

    // =============================================================================
    // MoverComponent — kinematic movement driven by a MoveMode.
    //   Sweeps a capsule against the world and moves its Transform. Do not add a ColliderComponent too.
    //   Its Mover asset names its modes; each is a MoveMode asset, its step and its tuning.
    //   This holds the capsule (per entity) and the runtime state.
    //   The capsule stands or lies along its Axis; it does not turn with the Transform's rotation.
    // =============================================================================
    struct MoverComponent
    {
        // ---- modes (saved) ---------------------------------------------------------------------
        /** Asset-relative ("Movers/Hero.opaaxasset"). Empty: does not move. */
        TAssetRef<Opaax::Mover> Mover;

        /** Active mode. Invalid means the mover's default. */
        OpaaxStringID ModeName;

        // ---- collision capsule (saved) ---------------------------------------------------------
        /** Which way the capsule lies. Horizontal measures Height along x. */
        EMoverAxis Axis = EMoverAxis::Vertical;

        /** Capsule length along its axis, world units. Below twice the radius it becomes a circle. */
        float Height = 100.f;

        /** Capsule radius, world units. */
        float Radius = 25.f;

        /** Channels the capsule collides with. */
        ECollisionChannel Channel = ECollisionChannel::Pawn;

        // ---- state (runtime, not saved) --------------------------------------------------------
        Vector2F Velocity     = { 0.f, 0.f };
        bool     bGrounded    = false;
        Vector2F GroundNormal = { 0.f, 0.f };

        // ---- intent (runtime, not saved) -------------------------------------------------------
        MoverInput Input;

        /**
         * Requested mode change, applied by MoverSubsystem next step (with OnModeExit/OnModeEnter).
         * Invalid = none.
         */
        OpaaxStringID PendingMode;

        // Runtime fields are not saved. A save without Axis loads Vertical.
        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(MoverComponent, Mover, ModeName, Axis, Height, Radius, Channel)

        OPAAX_PROPERTIES(MoverComponent,
                         OPAAX_PROP(Mover).SetTooltip("The Mover asset naming this thing's modes."),
                         OPAAX_PROP(ModeName).SetTooltip("Which mode to start in.\n"
                                                         "Empty uses the mover's own default."),
                         OPAAX_PROP(Axis).SetTooltip("Which way the capsule lies.\n"
                                                     "Horizontal: Height is measured along x."),
                         OPAAX_PROP(Height).SetRange(1.f, 2048.f)
                                           .SetTooltip("Capsule length along its axis.\n"
                                                       "Below twice the radius it becomes a circle."),
                         OPAAX_PROP(Radius).SetRange(1.f, 1024.f),
                         OPAAX_PROP(Channel).SetTooltip("What this mover IS, for collision filtering."))

        /**
         * The capsule in local space, along Axis. The caps sit a radius in from each end, so the total
         * length is Height.
         */
        MoverCapsule BuildCapsule() const noexcept
        {
            const float lHalfSpan = Maths::Max(0.f, Height * 0.5f - Radius);

            MoverCapsule lCapsule;
            if (Axis == EMoverAxis::Horizontal)
            {
                lCapsule.Center1 = { -lHalfSpan, 0.f };
                lCapsule.Center2 = {  lHalfSpan, 0.f };
            }
            else
            {
                lCapsule.Center1 = { 0.f, -lHalfSpan };
                lCapsule.Center2 = { 0.f,  lHalfSpan };
            }
            lCapsule.Radius = Radius;
            return lCapsule;
        }

        /** The capsule's axis-aligned half size in local space (half width, half height). */
        Vector2F HalfExtents() const noexcept
        {
            const float lAlong = Maths::Max(Radius, Height * 0.5f);

            return Axis == EMoverAxis::Horizontal ? Vector2F{ lAlong, Radius } : Vector2F{ Radius, lAlong };
        }
    };
}
