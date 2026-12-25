#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringID.hpp"
#include "Input/Prompts/InputPrompt.h"

namespace Opaax
{
    // =============================================================================
    // IUIInputPrompts — how an action is played on the device in use, for the widgets that show it. A
    //   canvas holds one, set by its host (the game's UI subsystem, the editor's document), so a widget
    //   knows neither the input mapping nor the devices; without one, prompts stay as written.
    // =============================================================================
    class IUIInputPrompts
    {
    public:
        virtual ~IUIInputPrompts() = default;

        /** InAction's prompt, with no key when it has none on this device; empty for an unknown action. */
        virtual TOptional<InputPrompt> FindPrompt(OpaaxStringID InAction) const = 0;

        /** The path of the pictures for the device in use (an InputIconSet), empty for none. */
        virtual OpaaxString GetIconSetPath() const = 0;

        /**
         * Changes when a prompt may have: another device, another key, another context. The canvas reads it
         * every frame, and builds its widgets again when it did.
         */
        virtual Uint64 GetRevision() = 0;
    };
}
