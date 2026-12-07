#pragma once

#include <nlohmann/json.hpp>

#include "Automation/AutomationRunner.h"
#include "UI/Cursor/CursorSubsystem.h"

namespace Opaax
{
    class IEngine;

    // =============================================================================
    // CursorAutomation — the game's cursor for scripts and agents: which one shows and why
    //   (cursor.info), another one or back to the default (cursor.set), shown, hidden or back to the
    //   policy (cursor.visible). The answers are pure functions, tested without an app.
    // =============================================================================
    namespace CursorAutomation
    {
        /** What cursor.info reports. */
        struct CursorState
        {
            CursorSubsystem::CursorInUse InUse;
            bool bVisible  = true;
            bool bForced   = false;
            bool bConfined = false;
            bool bPointer  = true;    // the UI hears the pointer
            bool bApplied  = false;   // shown on a window (never in the editor)
        };

        /** Registers cursor.info, cursor.set and cursor.visible. */
        void Register(ICommandRegistry& InCommands, IEngine& InEngine);

        /**
         * cursor.info's answer: {cursor: {shape, asset}, source: widget|game|default, visible, forced,
         * confined, pointer, applied}.
         */
        nlohmann::json Describe(const CursorState& InState);

        /**
         * cursor.set's choice from {shape, asset}: a shape name (None, Arrow, Hand, Text, Crosshair) and
         * an asset path, either or both. False with OutError for an unknown shape or neither given.
         */
        bool ReadChoice(const nlohmann::json& InParams, CursorChoice& OutChoice, OpaaxString& OutError);

        /** What ui.click and ui.hover answer while the UI's pointer is off, empty while it is on. */
        OpaaxString PointerOffError(bool bInPointerEnabled);
    }
}
