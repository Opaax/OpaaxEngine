#pragma once

#include <nlohmann/json.hpp>

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Resources/Asset/AssetRef.h"

namespace Opaax
{
    class ParticleSystem;

    // =============================================================================
    // ParticleSystemComponent — an effect playing where its entity is (a torch, a trail of dust). It stops
    //   with the entity; the particles alive then finish. It plays in the editor's viewport too.
    // =============================================================================
    struct ParticleSystemComponent
    {
        THardAssetRef<ParticleSystem> System;

        /** Off: gameplay starts it (ParticleSubsystem::Play). */
        bool bPlayOnStart = true;

        /** Picks its random numbers: effects with the same seed look alike. */
        Uint32 Seed = 0;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(ParticleSystemComponent, System, bPlayOnStart, Seed)

        OPAAX_PROPERTIES(ParticleSystemComponent,
                         OPAAX_PROP(System).SetTooltip("The effect it plays."),
                         OPAAX_PROP(bPlayOnStart).SetTooltip("Off: gameplay starts it."),
                         OPAAX_PROP(Seed).SetTooltip("Effects with the same seed look alike."))
    };
}
