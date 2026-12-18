// The Achievements module's types. Each registers itself; see Engine/Registries/AutoRegistration.h.
#include "Achievements/AchievementSave.h"
#include "Achievements/AchievementSubsystem.h"
#include "Achievements/Assets/AchievementSchema.h"
#include "Achievements/Config/Config_Achievements.h"
#include "Engine/Registries/AutoRegistration.h"

namespace Opaax
{
    OPAAX_REGISTER_OBJECT(AchievementSchema);
    OPAAX_REGISTER_OBJECT(Config_Achievements);

    // The player's state: made only for a project whose Achievements.config names a schema.
    OPAAX_REGISTER_OBJECT(AchievementSubsystem);
    OPAAX_REGISTER_OBJECT(AchievementSave);
}
