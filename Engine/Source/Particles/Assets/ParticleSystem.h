#pragma once

#include "Particles/Assets/ParticleEmitter.h"
#include "Resources/Asset/Asset.h"

namespace Opaax
{
    /** A number gameplay can give a playing system, and its value until then. */
    struct ParticleParameter
    {
        OpaaxStringID Name;
        float         Default = 1.f;

        OPAAX_PROPERTIES(ParticleParameter, OPAAX_PROP(Name), OPAAX_PROP(Default).SetDragStep(0.01f))
    };

    // =============================================================================
    // ParticleSystem — an effect: its emitters, played together at one place, and the parameters their
    //   modules' values are multiplied by.
    // =============================================================================
    class ParticleSystem final : public Asset
    {
        OPAAX_OBJECT(ParticleSystem, Asset)

    public:
        ParticleSystem() { Emitters.emplace_back(NewObject<ParticleEmitter>()); }

        TDynArray<ParticleParameter>                 Parameters;
        TDynArray<TStrongObjectPtr<ParticleEmitter>> Emitters;

        OPAAX_PROPERTIES(ParticleSystem,
                         OPAAX_PROP(Parameters).SetTooltip("Numbers gameplay sets by name.\n"
                                                           "A module's value names one to be multiplied by it."),
                         OPAAX_PROP(Emitters))
    };
}
