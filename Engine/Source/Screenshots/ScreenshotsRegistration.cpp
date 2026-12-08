// The Screenshots module's types. Each registers itself; see Engine/Registries/AutoRegistration.h.
#include "Engine/Registries/AutoRegistration.h"
#include "Screenshots/Config/Config_Screenshots.h"
#include "Screenshots/ScreenshotSubsystem.h"

namespace Opaax
{
    // Screenshots.config: the screenshot key, the store's key, the local copies.
    OPAAX_REGISTER_OBJECT(Config_Screenshots);

    // Every game gets one.
    OPAAX_REGISTER_OBJECT(ScreenshotSubsystem);
}
