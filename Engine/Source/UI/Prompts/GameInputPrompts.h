#pragma once

#include "Core/OpaaxTypes.h"
#include "Input/Prompts/InputIconSet.h"
#include "UI/Prompts/UIInputPrompts.h"

namespace Opaax
{
    class Config_Input;
    class InputDeviceSubsystem;
    class InputMappingSubsystem;
    class UINavigator;

    // =============================================================================
    // GameInputPrompts — the running game's prompts: the device the player uses, the keys they gave the
    //   actions of the contexts in use, and the menus' own keys (UI.Accept, UI.Back).
    // =============================================================================
    class GameInputPrompts final : public IUIInputPrompts
    {
    public:
        /** What it reads, all outliving it. A game may have no mapping and no device: no action is known then. */
        struct Sources
        {
            const InputMappingSubsystem* Mapping = nullptr;
            const InputDeviceSubsystem*  Device  = nullptr;
            const UINavigator&           Navigator;
            const Config_Input&          Config;
            FKeyLayoutName               Layout;
        };

        explicit GameInputPrompts(Sources InSources) : m_Sources(Move(InSources)) {}

        //~Begin IUIInputPrompts interface
        TOptional<InputPrompt> FindPrompt(OpaaxStringID InAction) const override;
        OpaaxString            GetIconSetPath() const override;
        Uint64                 GetRevision() override;
        //~End IUIInputPrompts interface

    private:
        /** What a prompt's keys depend on. */
        struct KeysState
        {
            InputPromptDevice Device;
            Uint64            MappingRevision    = 0;
            Uint64            NavigationRevision = 0;

            bool operator==(const KeysState&) const noexcept = default;
        };

        InputPromptDevice  ReadDevice() const;
        KeysState          ReadKeys() const;
        const OpaaxString& FindIconSetPath(const InputPromptDevice& InDevice) const;

        Sources m_Sources;

        // What GetRevision saw last: another one gives other prompts.
        KeysState   m_SeenKeys;
        OpaaxString m_SeenIconSet;
        Uint64      m_Revision = 0;
    };
}
