// The Achievements module's types. Each registers itself; see Engine/Registries/AutoRegistration.h.
#include "Achievements/Assets/AchievementSchema.h"
#include "Achievements/Config/Config_Achievements.h"
#include "Engine/Registries/AutoRegistration.h"

namespace Opaax
{
    OPAAX_REGISTER_OBJECT(AchievementSchema);
    OPAAX_REGISTER_OBJECT(Config_Achievements);
}
