#pragma once

#include "Application/OpaaxApplication.h"
#include "Application/Services/IConfigSystem.h"
#include "Config/SandboxConfigData.h"
#include "Engine/Config/TConfig.h"

namespace Sandbox
{
    /** <ProjectRoot>/Configs/Sandbox.config (SandboxConfigData). */
    DECLARE_T_CONFIG(Sandbox, SandboxConfigData)

    /** The game's config, as loaded. */
    inline const SandboxConfigData& GetSandboxConfig()
    {
        return Opaax::OpaaxApplication::GetAppService<Opaax::IConfigSystem>().Get<Config_Sandbox>().GetData();
    }
}
