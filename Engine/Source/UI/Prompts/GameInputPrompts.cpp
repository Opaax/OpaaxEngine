#include "UI/Prompts/GameInputPrompts.h"

#include "Input/Config_Input.h"
#include "Input/Device/InputDeviceSubsystem.h"
#include "Input/Mapping/InputMappingSubsystem.h"
#include "UI/Navigation/UINavigator.h"

namespace Opaax
{
    TOptional<InputPrompt> GameInputPrompts::FindPrompt(const OpaaxStringID InAction) const
    {
        if (const InputAction* const lMenu = m_Sources.Navigator.FindAction(InAction))
        {
            return MakeInputPrompt(*lMenu, m_Sources.Navigator.GetBindings(), ReadDevice(), m_Sources.Layout);
        }

        const InputAction* const lAction = m_Sources.Mapping != nullptr ? m_Sources.Mapping->FindAction(InAction) : nullptr;
        if (lAction == nullptr)
        {
            return NullOpt;
        }
        return MakeInputPrompt(*lAction, m_Sources.Mapping->FindActionBindings(InAction), ReadDevice(), m_Sources.Layout);
    }

    OpaaxString GameInputPrompts::GetIconSetPath() const
    {
        return FindIconSetPath(ReadDevice());
    }

    Uint64 GameInputPrompts::GetRevision()
    {
        // The path is only copied when it is another one: this runs every frame.
        const KeysState    lKeys    = ReadKeys();
        const OpaaxString& lIconSet = FindIconSetPath(lKeys.Device);
        if (lKeys != m_SeenKeys || lIconSet != m_SeenIconSet)
        {
            m_SeenKeys    = lKeys;
            m_SeenIconSet = lIconSet;
            ++m_Revision;
        }
        return m_Revision;
    }

    InputPromptDevice GameInputPrompts::ReadDevice() const
    {
        return m_Sources.Device != nullptr
             ? InputPromptDevice{ m_Sources.Device->GetDevice(), m_Sources.Device->GetGamepadType() }
             : InputPromptDevice{};
    }

    GameInputPrompts::KeysState GameInputPrompts::ReadKeys() const
    {
        return { ReadDevice(), m_Sources.Mapping != nullptr ? m_Sources.Mapping->GetKeysRevision() : 0,
                 m_Sources.Navigator.GetRevision() };
    }

    const OpaaxString& GameInputPrompts::FindIconSetPath(const InputPromptDevice& InDevice) const
    {
        return m_Sources.Config.GetData().Icons.For(InDevice).Path;
    }
}
