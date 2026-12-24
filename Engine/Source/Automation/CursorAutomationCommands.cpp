#include "Automation/CursorAutomationCommands.h"

#include "Application/Services/IEngine.h"
#include "Core/String/OpaaxStringJson.h"
#include "Engine/GameInstance/GameInstance.h"
#include "Engine/GameInstance/GameInstanceManager.h"
#include "UI/UISubsystem.h"

namespace Opaax::CursorAutomation
{
    namespace
    {
        constexpr ECursorShape SHAPES[] = { ECursorShape::None, ECursorShape::Arrow, ECursorShape::Hand,
                                            ECursorShape::Text, ECursorShape::Crosshair };

        /** The running game's cursor subsystem, and its UI (may be null), or null with OutError. */
        CursorSubsystem* GameCursor(IEngine& InEngine, UISubsystem*& OutUI, OpaaxString& OutError)
        {
            GameInstance* const lGame = InEngine.GetGameInstances().GetGameInstance();
            OutUI = (lGame != nullptr) ? lGame->GetSubsystems().GetSubsystem<UISubsystem>() : nullptr;
            CursorSubsystem* const lCursor = (lGame != nullptr) ? lGame->GetSubsystems().GetSubsystem<CursorSubsystem>()
                                                                : nullptr;
            if (lCursor == nullptr)
            {
                OutError = "no game is running: the cursor belongs to the game (play a level first)";
            }
            return lCursor;
        }

        CursorState StateOf(const CursorSubsystem& InCursor, const UISubsystem* InUI)
        {
            CursorState lState;
            lState.InUse     = InCursor.GetCursorInUse();
            lState.bVisible  = InCursor.IsVisible();
            lState.bForced   = InCursor.IsVisibilityForced();
            lState.bConfined = InCursor.IsConfined();
            lState.bPointer  = InUI == nullptr || InUI->IsPointerEnabled();
            lState.bApplied  = InCursor.IsApplied();
            return lState;
        }

        /** cursor.info's answer for the running game. */
        AutomationResult Info(IEngine& InEngine)
        {
            OpaaxString            lError;
            UISubsystem*           lUI     = nullptr;
            CursorSubsystem* const lCursor = GameCursor(InEngine, lUI, lError);
            if (lCursor == nullptr)
            {
                return AutomationResult::Fail(lError);
            }
            return AutomationResult::Ok(Describe(StateOf(*lCursor, lUI)));
        }
    }

    nlohmann::json Describe(const CursorState& InState)
    {
        const CursorChoice& lChoice = InState.InUse.Choice;
        return nlohmann::json{
            { "cursor", { { "shape", ToString(lChoice.Shape) }, { "asset", lChoice.Asset.Path } } },
            { "source", ToString(InState.InUse.Source) },
            { "visible", InState.bVisible },
            { "forced", InState.bForced },
            { "confined", InState.bConfined },
            { "pointer", InState.bPointer },
            { "applied", InState.bApplied } };
    }

    bool ReadChoice(const nlohmann::json& InParams, CursorChoice& OutChoice, OpaaxString& OutError)
    {
        OutChoice = CursorChoice{};

        const bool bHasShape = InParams.contains("shape");
        const bool bHasAsset = InParams.contains("asset");
        if (!bHasShape && !bHasAsset)
        {
            OutError = "give a {shape} (None, Arrow, Hand, Text, Crosshair), an {asset} (a UICursor's path), "
                       "or {reset: true} for the default";
            return false;
        }

        if (bHasShape)
        {
            const OpaaxString lName  = InParams.value("shape", OpaaxString());
            bool              bFound = false;
            for (const ECursorShape lShape : SHAPES)
            {
                if (lName == ToString(lShape))
                {
                    OutChoice.Shape = lShape;
                    bFound          = true;
                }
            }
            if (!bFound)
            {
                OutError = "'" + lName + "' is no cursor shape: None, Arrow, Hand, Text or Crosshair";
                return false;
            }
        }

        OutChoice.Asset.Path = InParams.value("asset", OpaaxString());
        return true;
    }

    OpaaxString PointerOffError(const bool bInPointerEnabled)
    {
        if (bInPointerEnabled)
        {
            return OpaaxString();
        }
        return OpaaxString("the UI's pointer is off (UISubsystem::SetPointerEnabled, or the cursor is hidden): "
                           "show the cursor with cursor.visible {visible: true} first, or move the mouse if a gamepad "
                           "was used last (input.mouse)");
    }

    void Register(ICommandRegistry& InCommands, IEngine& InEngine)
    {
        InCommands.Add(CommandSpec("cursor.info",
            "The game's cursor: {cursor: {shape, asset}, source: widget|game|default, visible, forced, confined, "
            "pointer (the UI hears it), applied (shown on a window: never in the editor)}."),
            [&InEngine](const nlohmann::json&)
            {
                return Info(InEngine);

            });

        InCommands.Add(CommandSpec("cursor.set",
            "Sets the game's cursor, shown when no widget sets one: {shape} (None, Arrow, Hand, Text, Crosshair) "
            "and/or {asset} (a UICursor, which wins), or {reset: true} for Cursor.config's default. Answers as "
            "cursor.info, the frame after.")
                .Param("shape", ECommandParamType::String, "an OS cursor shape").Optional()
                .Param("asset", ECommandParamType::String, "a UICursor asset's path").Optional()
                .Param("reset", ECommandParamType::Bool, "back to the default").Optional(),
            [&InEngine](const nlohmann::json& InParams)
            {
                OpaaxString            lError;
                UISubsystem*           lUI     = nullptr;
                CursorSubsystem* const lCursor = GameCursor(InEngine, lUI, lError);
                if (lCursor == nullptr)
                {
                    return AutomationResult::Fail(lError);
                }

                if (InParams.value("reset", false))
                {
                    lCursor->ResetCursor();
                }
                else
                {
                    CursorChoice lChoice;
                    if (!ReadChoice(InParams, lChoice, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    lCursor->SetCursor(lChoice);
                }

                // Answered once the subsystem has run a frame with it.
                AutomationResult lResult = AutomationResult::Ok(nlohmann::json::object());
                lResult.WaitFrames = 1;
                lResult.Answer     = [&InEngine]() { return Info(InEngine); };

                return lResult;
            });

        InCommands.Add(CommandSpec("cursor.visible",
            "Forces the game's cursor shown {visible: true} or hidden {visible: false} (a hidden cursor turns the "
            "UI's pointer off), or gives it back to Cursor.config's policy {policy: true}. Answers as cursor.info, "
            "the frame after.")
                .Param("visible", ECommandParamType::Bool, "shown or hidden").Optional()
                .Param("policy", ECommandParamType::Bool, "back to the policy").Optional(),
            [&InEngine](const nlohmann::json& InParams)
            {
                OpaaxString            lError;
                UISubsystem*           lUI     = nullptr;
                CursorSubsystem* const lCursor = GameCursor(InEngine, lUI, lError);
                if (lCursor == nullptr)
                {
                    return AutomationResult::Fail(lError);
                }

                if (InParams.value("policy", false))
                {
                    lCursor->ReleaseVisible();
                }
                else if (InParams.contains("visible") && InParams["visible"].is_boolean())
                {
                    lCursor->SetVisible(InParams["visible"].get<bool>());
                }
                else
                {
                    return AutomationResult::Fail("give {visible: true|false}, or {policy: true} to give it back to "
                                                  "Cursor.config");
                }

                AutomationResult lResult = AutomationResult::Ok(nlohmann::json::object());
                lResult.WaitFrames = 1;
                lResult.Answer     = [&InEngine]() { return Info(InEngine); };

                return lResult;
            });
    }
}
