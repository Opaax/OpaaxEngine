#pragma once

#include <nlohmann/json.hpp>

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnumJson.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Core/String/OpaaxStringID.hpp"
#include "Core/String/OpaaxStringIDJson.h"
#include "Input/InputKeyNames.h"   // EKeyCode saved by name
#include "Input/Prompts/InputPrompt.h"
#include "Renderer/Textures/SpriteSheet.h"   // complete: an asset class visits its sheet reference
#include "Resources/Asset/Asset.h"
#include "Resources/Asset/AssetRef.h"

namespace Opaax
{
    /** A key's picture: a frame of the set's sheet. */
    struct InputIcon
    {
        EKeyCode Key = EKeyCode::None;

        /** The frame's name in the sheet. */
        OpaaxStringID Frame;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(InputIcon, Key, Frame)

        OPAAX_PROPERTIES(InputIcon,
                         OPAAX_PROP(Key).SetTooltip("The key or button. A keyboard's letter is the one printed on it."),
                         OPAAX_PROP(Frame).SetTooltip("The name of its frame in the sheet."))
    };

    // =============================================================================
    // InputIconSet — the pictures of one device's keys, cut from one sprite sheet: one set for the
    //   keyboard and mouse, one for each type of gamepad (Input.config, Icons). A key it does not list is
    //   written instead.
    // =============================================================================
    class InputIconSet final : public Asset
    {
        OPAAX_OBJECT(InputIconSet, Asset)

    public:
        TAssetRef<SpriteSheet> Sheet;
        TDynArray<InputIcon>   Icons;

        OPAAX_PROPERTIES(InputIconSet,
                         OPAAX_PROP(Sheet).SetTooltip("The sheet the pictures are cut from."),
                         OPAAX_PROP(Icons).SetTooltip("Which frame shows which key. A key not listed is written."))

        /** The name of InKey's frame, invalid when the set has no picture for it. */
        OpaaxStringID FindFrame(EKeyCode InKey) const noexcept;
    };

    // =============================================================================
    // InputIconSets — the set each device shows (Input.config). An empty one: its keys are written.
    // =============================================================================
    struct InputIconSets
    {
        TAssetRef<InputIconSet> KeyboardMouse;

        /** A gamepad of no known type shows these too. */
        TAssetRef<InputIconSet> Xbox;
        TAssetRef<InputIconSet> PlayStation;
        TAssetRef<InputIconSet> Switch;

        const TAssetRef<InputIconSet>& For(const InputPromptDevice& InDevice) const noexcept;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(InputIconSets, KeyboardMouse, Xbox, PlayStation, Switch)

        OPAAX_PROPERTIES(InputIconSets,
                         OPAAX_PROP(KeyboardMouse).SetTooltip("The pictures of the keys and the mouse buttons. Empty: written."),
                         OPAAX_PROP(Xbox).SetTooltip("The pictures of an Xbox gamepad's buttons, and of one of no known type."),
                         OPAAX_PROP(PlayStation).SetTooltip("The pictures of a PlayStation gamepad's buttons."),
                         OPAAX_PROP(Switch).SetTooltip("The pictures of a Switch gamepad's buttons."))
    };
}
