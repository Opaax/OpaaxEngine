// The Input module's types. Each registers itself; see Engine/Registries/AutoRegistration.h.
#include "Engine/Registries/AutoRegistration.h"
#include "Input/Assets/InputActionAsset.h"
#include "Input/Assets/InputMappingContextAsset.h"
#include "Input/Config_Input.h"
#include "Input/Device/InputDeviceSubsystem.h"
#include "Input/Mapping/InputMappingSubsystem.h"
#include "Input/Prompts/InputIconSet.h"

namespace Opaax
{
    // Gameplay binds to actions; a mapping context says which keys trigger them.
    OPAAX_REGISTER_OBJECT(InputActionAsset);
    OPAAX_REGISTER_OBJECT(InputMappingContextAsset);

    // The pictures of a device's keys, for the prompts.
    OPAAX_REGISTER_OBJECT(InputIconSet);

    // How the gamepads are read.
    OPAAX_REGISTER_OBJECT(Config_Input);

    // Before the cursor and the UI, which follow the device in the same frame.
    OPAAX_REGISTER_OBJECT(InputDeviceSubsystem);

    // After the UI subsystem (order 100): the UI consumes the input it used first.
    OPAAX_REGISTER_OBJECT(InputMappingSubsystem);
}
