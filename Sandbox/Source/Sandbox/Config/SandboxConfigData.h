#pragma once

#include <nlohmann/json.hpp>

#include "Core/Reflection/OpaaxProperty.h"
#include "Input/Assets/InputMappingContextAsset.h"   // complete: the config's properties visit its references
#include "Renderer/Text/FontFace.h"
#include "Resources/Asset/AssetRef.h"
#include "UI/UICanvasAsset.h"
#include "World/Serialization/LevelAsset.h"

namespace Sandbox
{
    // =============================================================================
    // SandboxConfigData — the assets the game's code uses, named in data: the editor rewrites these
    //   paths when a file is renamed or moved, which it cannot do in code. Configs/Sandbox.config.
    // =============================================================================
    struct SandboxConfigData
    {
        /** The HUD tree, mounted in every played world. */
        Opaax::TAssetRef<Opaax::UICanvasAsset> HudCanvas;

        /** The pause menu's tree, mounted under its modal root. */
        Opaax::TAssetRef<Opaax::UICanvasAsset> PauseMenuCanvas;

        /** The face of the pause menu's button labels. */
        Opaax::TAssetRef<Opaax::FontFace> PauseMenuFont;

        /** Next Level swaps between these two. */
        Opaax::TAssetRef<Opaax::LevelAsset> MainLevel;
        Opaax::TAssetRef<Opaax::LevelAsset> PhysicsLevel;

        /** The keys the player plays with. */
        Opaax::TAssetRef<Opaax::InputMappingContextAsset> GameplayInput;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(SandboxConfigData, HudCanvas, PauseMenuCanvas, PauseMenuFont,
                                                    MainLevel, PhysicsLevel, GameplayInput)

        OPAAX_PROPERTIES(SandboxConfigData,
                         OPAAX_PROP(HudCanvas).SetTooltip("The HUD, mounted in every played world."),
                         OPAAX_PROP(PauseMenuCanvas).SetTooltip("The pause menu's tree (Escape)."),
                         OPAAX_PROP(PauseMenuFont).SetTooltip("The face of the pause menu's button labels."),
                         OPAAX_PROP(MainLevel).SetTooltip("Next Level goes here from any other level."),
                         OPAAX_PROP(PhysicsLevel).SetTooltip("Next Level goes here from the main level."),
                         OPAAX_PROP(GameplayInput).SetTooltip("The input mapping context the player plays with."))
    };
}
