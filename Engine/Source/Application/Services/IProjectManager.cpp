#include "Application/Services/IProjectManager.h"
#include "Application/Services/IPaths.h"

#include "Core/IO/FileIO.h"
#include "Core/Log/Logger.h"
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
            const TDynArray<SplashScreenEntry>& SplashScreens() const override { return m_None; }

        private:
            TDynArray<SplashScreenEntry> m_None;
        };

        constexpr LogCategory LogProject{"Project"};

        // The splash list: entries without a screen or a positive time are dropped and said.
        void ReadSplashScreens(const nlohmann::json& InRoot, TDynArray<SplashScreenEntry>& OutEntries,
                               TDynArray<OpaaxString>* OutProblems)
        {
            const char* const lKey = Opaax_Project_Identity::PROJECT_SPLASH_SCREENS_KEY;
            if (!InRoot.contains(lKey))
            {
                return;
            }

            const auto lProblem = [OutProblems](OpaaxString InText)
            {
                if (OutProblems != nullptr)
                {
                    OutProblems->push_back(Move(InText));
                }
            };

            const nlohmann::json& lList = InRoot[lKey];
            if (!lList.is_array())
            {
                lProblem(OpaaxString::Format("'{}' is not a list: no splash", lKey));
                return;
            }

            for (Uint64 i = 0; i < lList.size(); ++i)
            {
                const nlohmann::json& lItem = lList[i];
                if (!lItem.is_object())
                {
                    lProblem(OpaaxString::Format("'{}' entry {} is not an object: skipped", lKey, i));
                    continue;
                }

                SplashScreenEntry lEntry;

                const auto lScreen = lItem.find(Opaax_Project_Identity::PROJECT_SPLASH_SCREEN_KEY);
                if (lScreen != lItem.end() && lScreen->is_string())
                {
                    lEntry.Screen = lScreen->get<OpaaxString>();
                }
                if (lEntry.Screen.IsEmpty())
                {
                    lProblem(OpaaxString::Format("'{}' entry {} has no screen: skipped", lKey, i));
                    continue;
                }

                const auto lSeconds = lItem.find(Opaax_Project_Identity::PROJECT_SPLASH_SECONDS_KEY);
                if (lSeconds != lItem.end() && lSeconds->is_number())
                {
                    lEntry.Seconds = lSeconds->get<float>();
                }
                if (!(lEntry.Seconds > 0.f))
                {
                    lProblem(OpaaxString::Format("'{}' entry {} ('{}') needs seconds above 0: skipped", lKey, i,
                                                 lEntry.Screen.CStr()));
                    continue;
                }

                const auto lSkippable = lItem.find(Opaax_Project_Identity::PROJECT_SPLASH_SKIPPABLE_KEY);
                if (lSkippable != lItem.end() && lSkippable->is_boolean())
                {
                    lEntry.bSkippable = lSkippable->get<bool>();
                }

                OutEntries.push_back(Move(lEntry));
            }
        }
    }

    namespace KEProjCFG = Opaax_Project_Identity;
    
    // =========================================================================
    // Parser
    // =========================================================================
    ProjectIdentity ParseProjectIdentity(const OpaaxString& InJsonText, TDynArray<OpaaxString>* OutProblems)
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

        ReadSplashScreens(lRoot, lOut.SplashScreens, OutProblems);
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
        TDynArray<OpaaxString> lProblems;
        m_Identity = ParseProjectIdentity(FileIO::ReadAllText(lFile), &lProblems);

        for (const OpaaxString& lProblem : lProblems)
        {
            OPAAX_LOG(LogProject, Warn, "{} ({})", lProblem.CStr(), lFile.CStr());
        }
    }
}
