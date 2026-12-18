#include "Application/Services/IProjectManager.h"
#include "Application/Services/IPaths.h"

#include "Application/Services/ContentIO.h"
#include "Core/String/OpaaxStringJson.h"

#include <nlohmann/json.hpp>


namespace Opaax
{
    namespace
    {
        // =====================================================================
        // NullProjectManager — empty identity.
        // =====================================================================
        class NullProjectManager final : public IProjectManager
        {
        public:
            bool        IsNull()        const noexcept override { return true; }
            OpaaxString Name()          const override { return OpaaxString(); }
            OpaaxString Id()            const override { return OpaaxString(); }
            OpaaxString EngineVersion() const override { return OpaaxString(); }
            OpaaxString StartupLevel()  const override { return OpaaxString(); }
            OpaaxString LoadingScreen() const override { return OpaaxString(); }
            float       LoadingScreenMinSeconds() const override { return 0.f; }
            float       UIReferenceHeight() const override { return 1080.f; }
            OpaaxString GameInstanceClass() const override { return OpaaxString(); }
        };
    }

    namespace KEProjCFG = Opaax_Project_Identity;
    
    // =========================================================================
    // Parser
    // =========================================================================
    ProjectIdentity ParseProjectIdentity(const OpaaxString& InJsonText)
    {
        ProjectIdentity lOut;
        if (InJsonText.IsEmpty()) { return lOut; }

        nlohmann::json lRoot;
        try
        {
            lRoot = nlohmann::json::parse(InJsonText.CStr());
        }
        catch (const nlohmann::json::parse_error&)
        {
            return lOut;
        }

        const auto lReadString = [&lRoot](const char* InKey) -> OpaaxString
        {
            if (lRoot.contains(InKey) && lRoot[InKey].is_string())
            {
                return lRoot[InKey].get<OpaaxString>();
            }
            return OpaaxString();
        };

        lOut.Name          = lReadString(Opaax_Project_Identity::PROJECT_NAME_KEY);
        lOut.Id            = lReadString(Opaax_Project_Identity::PROJECT_ID_KEY);
        lOut.EngineVersion = lReadString(Opaax_Project_Identity::PROJECT_ENGINE_VERSION_KEY);
        lOut.StartupLevel  = lReadString(Opaax_Project_Identity::PROJECT_STARTUP_LEVEL_KEY);

        // Old keys, newest first.
        if (lOut.StartupLevel.IsEmpty())
        {
            lOut.StartupLevel = lReadString(Opaax_Project_Identity::PROJECT_STARTUP_LEVEL_KEY_LEGACY);
        }
        if (lOut.StartupLevel.IsEmpty())
        {
            lOut.StartupLevel = lReadString(Opaax_Project_Identity::PROJECT_STARTUP_LEVEL_KEY_DEFAULT);
        }

        lOut.LoadingScreen     = lReadString(Opaax_Project_Identity::PROJECT_LOADING_SCREEN_KEY);
        lOut.GameInstanceClass = lReadString(Opaax_Project_Identity::PROJECT_GAME_INSTANCE_CLASS_KEY);

        // Keeps the default if the key is missing or not a number.
        const auto lReadNumber = [&lRoot](const char* InKey, float& InOutValue)
        {
            if (lRoot.contains(InKey) && lRoot[InKey].is_number())
            {
                InOutValue = lRoot[InKey].get<float>();
            }
        };

        lReadNumber(Opaax_Project_Identity::PROJECT_LOADING_SCREEN_MIN_SECONDS_KEY, lOut.LoadingScreenMinSeconds);
        lReadNumber(Opaax_Project_Identity::PROJECT_UI_REFERENCE_HEIGHT_KEY, lOut.UIReferenceHeight);

        if (lOut.UIReferenceHeight <= 0.f)
        {
            lOut.UIReferenceHeight = 1080.f;
        }
        return lOut;
    }

    // =========================================================================
    // Type tag + null object (defined here so there is one of each).
    // =========================================================================
    ServiceTypeID IProjectManager::StaticTypeID() noexcept
    {
        static const int s_Tag = 0;
        return reinterpret_cast<ServiceTypeID>(&s_Tag);
    }

    IProjectManager& IProjectManager::Null()
    {
        static NullProjectManager s_Null;
        return s_Null;
    }

    // =========================================================================
    // ProjectManager
    // =========================================================================
    ProjectManager::ProjectManager(const IPaths& InPaths)
    {
        const OpaaxString lFile = InPaths.ProjectFile();
        m_Identity = ParseProjectIdentity(ContentIO::ReadAllText(lFile));
    }
}
