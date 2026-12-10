#pragma once

#include "Core/Reflection/OpaaxEnum.h"
#include "Object/Object.h"
#include "Object/ObjectMacros.h"
#include "Particles/ParticleModule.h"
#include "Renderer/Materials/Material2D.h"     // complete: an object visits its asset references
#include "Renderer/RenderLayer.h"
#include "Renderer/Textures/SpriteSheet.h"
#include "Renderer/Textures/Texture2D.h"
#include "Resources/Asset/AssetRef.h"

namespace Opaax
{
    /** How particles cover what is behind them. */
    enum class EParticleBlend : Uint8
    {
        Alpha,   // over it: dust, smoke
        Glow     // added to it: sparks, fire
    };

    /** Enum to string. */
    inline const char* ToString(const EParticleBlend InBlend) noexcept
    {
        return InBlend == EParticleBlend::Glow ? "Glow" : "Alpha";
    }
}

OPAAX_ENUM_VALUES(Opaax::EParticleBlend, Alpha, Glow)

namespace Opaax
{
    // =============================================================================
    // ParticleEmitter — one kind of particle of a ParticleSystem: how many, how they behave (its three
    //   stacks of modules, run in order) and how they are drawn. A new one has modules to start from.
    //   Jobs read it while the editor edits its system: it is replaced, never changed, once it plays.
    // =============================================================================
    class ParticleEmitter final : public Object
    {
        OPAAX_OBJECT(ParticleEmitter, Object)

    public:
        ParticleEmitter();

        OpaaxString Label    = OpaaxString("Emitter");
        bool        bEnabled = true;

        /** Particles alive at once; births past it are dropped. */
        Uint32 MaxParticles = 1000;

        /** Seconds it spawns for, then again when it loops. */
        float Duration = 1.f;
        bool  bLoop    = true;

        /** Particles follow the emitter; otherwise they stay where they were born. */
        bool bLocalSpace = false;

        /** An image or a sheet, which wins; neither draws plain squares. */
        TAssetRef<Texture2D>   Texture;
        TAssetRef<SpriteSheet> Sheet;
        Int32                  Frame = 0;

        TAssetRef<Material2D>  Material;
        EParticleBlend         Blend = EParticleBlend::Alpha;

        /** A particle's height for a width of 1. */
        float                  Aspect = 1.f;

        ERenderLayer           Layer        = ERenderLayer::Default;
        Int16                  OrderInLayer = 0;

        TDynArray<TStrongObjectPtr<ParticleEmitterModule>> EmitterModules;
        TDynArray<TStrongObjectPtr<ParticleSpawnModule>>   SpawnModules;
        TDynArray<TStrongObjectPtr<ParticleUpdateModule>>  UpdateModules;

        OPAAX_PROPERTIES(ParticleEmitter,
                         OPAAX_PROP(Label),
                         OPAAX_PROP(bEnabled),
                         OPAAX_PROP(MaxParticles).SetRange(1.f, 1000000.f).SetTooltip("Alive at once; births past it are dropped."),
                         OPAAX_PROP(Duration).SetRange(0.01f, 600.f).SetDragStep(0.01f)
                                             .SetTooltip("Seconds it spawns for, then again when it loops."),
                         OPAAX_PROP(bLoop),
                         OPAAX_PROP(bLocalSpace).SetTooltip("Particles follow the emitter.\n"
                                                            "Off: they stay where they were born."),
                         OPAAX_PROP(EmitterModules).SetTooltip("How many particles are born, and when."),
                         OPAAX_PROP(SpawnModules).SetTooltip("What each starts with."),
                         OPAAX_PROP(UpdateModules).SetTooltip("What happens to it each step."),
                         OPAAX_PROP(Texture).SetTooltip("Ignored while a Sheet is set. Neither: plain squares."),
                         OPAAX_PROP(Sheet).SetTooltip("Its Frame, or all of them with a SheetAnimationModule."),
                         OPAAX_PROP(Frame).SetRange(0.f, 4096.f),
                         OPAAX_PROP(Material).SetTooltip("How they take light, as a sprite's."),
                         OPAAX_PROP(Blend).SetTooltip("Alpha: over what is behind (dust, smoke).\n"
                                                      "Glow: added to it (sparks, fire)."),
                         OPAAX_PROP(Aspect).SetRange(0.01f, 100.f).SetDragStep(0.01f)
                                           .SetTooltip("A particle's height for a width of 1."),
                         OPAAX_PROP(Layer),
                         OPAAX_PROP(OrderInLayer).SetTooltip("At the same order, particles are over sprites."))

        //~Begin Object interface
        const char* GetEditorTitle() const override { return Label.IsEmpty() ? Super::GetEditorTitle() : Label.CStr(); }
        //~End Object interface
    };
}
