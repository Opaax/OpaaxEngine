#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IPaths.h"

#include "Core/IO/FileSystem.h"
#include "Core/Log/Logger.h"
#include "Engine/Config/ConfigKeyMoves.h"
#include "Core/String/OpaaxPathString.h"
#include "Object/ObjectClass.h"
#include "Object/ObjectClassRegistry.h"

namespace Opaax
{
    namespace
    {
        // =====================================================================
        // NullConfigSystem — in-memory configs (defaults), never touches disk.
        // =====================================================================
        class NullConfigSystem final : public IConfigSystem
        {
        public:
            bool IsNull() const noexcept override { return true; }
            void SaveAll() override {}

        protected:
            void OnConfigRegistered(Config&) override {}   // defaults only
            bool SaveConfig(const ObjectClass&) override { return false; }
        };
    }

    // =========================================================================
    // Type tag + null object (defined here so there is one of each).
    // =========================================================================
    ServiceTypeID IConfigSystem::StaticTypeID() noexcept
    {
        static const int s_Tag = 0;
        return reinterpret_cast<ServiceTypeID>(&s_Tag);
    }

    IConfigSystem& IConfigSystem::Null()
    {
        static NullConfigSystem s_Null;
        return s_Null;
    }

    // =========================================================================
    // Registry
    // =========================================================================
    Config* IConfigSystem::FindConfig(const ObjectClass& InClass) const noexcept
    {
        for (const TStrongObjectPtr<Config>& lConfig : m_Configs)
        {
            if (&lConfig->GetClass() == &InClass) { return lConfig.Get(); }
        }

        return nullptr;
    }

    Config* IConfigSystem::FindConfigByName(const OpaaxStringView InName) const
    {
        const OpaaxStringID lName(InName.ToString());
        for (const TStrongObjectPtr<Config>& lConfig : m_Configs)
        {
            if (lConfig->GetName() == lName) { return lConfig.Get(); }
        }

        return nullptr;
    }

    Config& IConfigSystem::FindOrCreate(const ObjectClass& InClass)
    {
        if (Config* lFound = FindConfig(InClass))
        {
            return *lFound;
        }

        // Named after its file ("Engine.config" -> "Engine"): the Config panel lists it by that name.
        const Config* const lDefault = static_cast<const Config*>(InClass.GetDefaultObject());
        m_Configs.emplace_back(Cast<Config>(InClass.CreateInstance(Config::NameFromFile(lDefault->FileName()))));
        Config& lConfig = *m_Configs.back();

        // Registered before the hook, so a config reading others while loading finds itself.
        OnConfigRegistered(lConfig);

        m_OnConfigAdded.Broadcast(lConfig);

        return lConfig;
    }

    void IConfigSystem::RegisterClasses(const ObjectClassRegistry& InClasses)
    {
        for (const ObjectClass* lClass : InClasses.GetClassesOf(Config::StaticClass(), /*bInConcreteOnly*/ true))
        {
            FindOrCreate(*lClass);
        }
    }

    // =========================================================================
    // ConfigSystem
    // =========================================================================
    ConfigSystem::ConfigSystem(const IPaths& InPaths, const EConfigFiles InFiles)
        : m_ConfigsDir(InPaths.ConfigsDir())
        , m_Files(InFiles)
    {
        // Before any config reads its file: values that moved to another config are moved in the files.
        if (m_Files == EConfigFiles::Writable)
        {
            ConfigKeyMoves::UpgradeFiles(m_ConfigsDir);
        }
        else if (const Uint32 lMoves = ConfigKeyMoves::FindMoves(m_ConfigsDir); lMoves > 0)
        {
            OPAAX_LOG(LogConfigSystem, Warn, "{} value(s) in '{}' moved to another config and are not read: start a dev "
                      "build of the game once, it rewrites the files.", lMoves, m_ConfigsDir.CStr());
        }
    }

    OpaaxString ConfigSystem::JoinConfigPath(const char* InFileName) const
    {
        if (m_ConfigsDir.IsEmpty())
        {
            return OpaaxString(InFileName);
        }
        
        // The directory may contain non-ASCII characters.
        return PathString::Join(m_ConfigsDir, InFileName);
    }

    void ConfigSystem::OnConfigRegistered(Config& InConfig)
    {
        const OpaaxString lPath    = JoinConfigPath(InConfig.FileName());
        const bool        bMissing = !FileSystem::Exists(lPath);

        // False means the file exists but could not be read: warn, since it runs on defaults.
        if (!InConfig.Load(lPath))
        {
            OPAAX_LOG(LogConfigSystem, Warn,
                      "Config [{}] could not be read — running on defaults. Fix or delete '{}'.",
                      InConfig.FileName(), lPath.CStr());
            return;
        }

        // Written so that it can be found and edited.
        if (bMissing && m_Files == EConfigFiles::Writable && !InConfig.Save(lPath))
        {
            OPAAX_LOG(LogConfigSystem, Warn, "Config [{}]: the default file '{}' could not be written.",
                      InConfig.FileName(), lPath.CStr());
        }

        OPAAX_LOG(LogConfigSystem, Trace, "Config [{}] Created", InConfig.FileName());
    }

    bool ConfigSystem::SaveConfig(const ObjectClass& InClass)
    {
        if (m_Files == EConfigFiles::ReadOnly)
        {
            OPAAX_LOG(LogConfigSystem, Warn, "Config '{}' not saved: a ship build does not write the project's configs. "
                      "What a player changes goes in their settings (IUserSettings).", InClass.GetName().CStr());
            return false;
        }

        Config* lConfig = FindConfig(InClass);
        return lConfig != nullptr && lConfig->Save();
    }

    void ConfigSystem::SaveAll()
    {
        if (m_Files == EConfigFiles::ReadOnly)
        {
            OPAAX_LOG(LogConfigSystem, Warn, "Configs not saved: a ship build does not write the project's configs.");
            return;
        }

        for (const TStrongObjectPtr<Config>& lConfig : GetConfigs())
        {
            lConfig->Save();
        }
    }
}
