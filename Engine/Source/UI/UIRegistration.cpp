// The UI module's types. Each registers itself; see Engine/Registries/AutoRegistration.h.
#include "Engine/Registries/AutoRegistration.h"
#include "Renderer/Textures/SpriteSheet.h"   // completes the widgets' sheet references
#include "UI/Animation/UITransition.h"
#include "UI/Cursor/Config_Cursor.h"
#include "UI/Cursor/CursorSubsystem.h"
#include "UI/Cursor/UICursor.h"
#include "UI/Styles/UIButtonStyle.h"
#include "UI/Animation/UITween.h"
#include "UI/Modifiers/UIAspectRatioModifier.h"
#include "UI/Modifiers/UIDateModifier.h"
#include "UI/Modifiers/UIInputTextModifier.h"
#include "UI/Modifiers/UIOutlineModifier.h"
#include "UI/Modifiers/UIShadowModifier.h"
#include "UI/Modifiers/UISizeLimitModifier.h"
#include "UI/Modifiers/UITransformModifier.h"
#include "UI/Modifiers/UITransitionModifier.h"
#include "UI/Modifiers/UITweenModifier.h"
#include "UI/Modifiers/UISoundModifier.h"
#include "UI/Sounds/UISoundSet.h"
#include "UI/UICanvasAsset.h"
#include "UI/UISubsystem.h"
#include "UI/Widgets/UIActionIcon.h"
#include "UI/Widgets/UIButton.h"
#include "UI/Widgets/UIImage.h"
#include "UI/Widgets/UIMask.h"
#include "UI/Widgets/UIPanel.h"
#include "UI/Widgets/UISafeArea.h"
#include "UI/Widgets/UIScrollBox.h"
#include "UI/Widgets/UIStack.h"
#include "UI/Widgets/UIText.h"

namespace Opaax
{
    // Widget classes a .opaaxui can name. Unknown types in a file are skipped.
    OPAAX_REGISTER_OBJECT(UIWidget);
    OPAAX_REGISTER_OBJECT(UIPanel);
    OPAAX_REGISTER_OBJECT(UIImage);
    OPAAX_REGISTER_OBJECT(UIText);
    OPAAX_REGISTER_OBJECT(UIButton);

    // The base of what a node's "Modifiers" can name. Unknown types in a file are skipped.
    OPAAX_REGISTER_OBJECT(UIModifier);
    OPAAX_REGISTER_OBJECT(UIPoseModifier);

    // A pose that stays: turned, scaled, moved, faded or tinted without touching layout.
    OPAAX_REGISTER_OBJECT(UITransformModifier);

    // A pose per interaction state (hovered, pressed...), eased to when the state changes.
    OPAAX_REGISTER_OBJECT(UITransitionModifier);

    // A transition's values as a preset asset, shared by the modifiers that name it.
    OPAAX_REGISTER_OBJECT(UITransition);
    OPAAX_REGISTER_OBJECT(UIButtonStyle);

    // Keyed poses over time as a preset asset: a pop-in, a fade, a pulse, a shake.
    OPAAX_REGISTER_OBJECT(UITween);

    // Plays a tween on its widget: on show, on hide, or when asked.
    OPAAX_REGISTER_OBJECT(UITweenModifier);
    OPAAX_REGISTER_OBJECT(UISoundModifier);
    OPAAX_REGISTER_OBJECT(UISoundSet);

    // Quad effects: a drop shadow, and a rim, drawn under the widget's own quads.
    OPAAX_REGISTER_OBJECT(UIShadowModifier);
    OPAAX_REGISTER_OBJECT(UIOutlineModifier);

    // Layout: a rect kept at an aspect ratio, a size kept between limits (stacks reserve the limited size).
    OPAAX_REGISTER_OBJECT(UIAspectRatioModifier);
    OPAAX_REGISTER_OBJECT(UISizeLimitModifier);

    // Text: today's date in a text widget.
    OPAAX_REGISTER_OBJECT(UIDateModifier);

    // Text: the keys that play an action, on the device in use.
    OPAAX_REGISTER_OBJECT(UIInputTextModifier);

    // The picture of those keys.
    OPAAX_REGISTER_OBJECT(UIActionIcon);

    // Masks its children: white shows, black hides.
    OPAAX_REGISTER_OBJECT(UIMask);

    // Keeps its children inside the screen's safe area.
    OPAAX_REGISTER_OBJECT(UISafeArea);

    // Lays its children out along an axis.
    OPAAX_REGISTER_OBJECT(UIStack);

    // A list that scrolls: laid out like a stack, clipped like a mask, moved by the wheel and by dragging.
    OPAAX_REGISTER_OBJECT(UIScrollBox);

    // An authored widget tree (.opaaxui). Each instance builds its own widgets from it.
    OPAAX_REGISTER_OBJECT(UICanvasAsset);

    // Created first: it routes raw input and consumes what the UI used, before input mapping runs.
    OPAAX_REGISTER_OBJECT(UISubsystem);

    // The mouse cursor: a picture asset, the game's cursor before the UI routes the pointer, its config.
    OPAAX_REGISTER_OBJECT(UICursor);
    OPAAX_REGISTER_OBJECT(CursorSubsystem);
    OPAAX_REGISTER_OBJECT(Config_Cursor);
}
