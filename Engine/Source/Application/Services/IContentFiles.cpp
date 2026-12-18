#include "Application/Services/IContentFiles.h"

#include "Application/Services/IPaths.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/String/OpaaxPathString.h"
#include "Resources/Pak/GamePak.h"

namespace Opaax
{
    namespace
    {
        // =====================================================================
        // NullContentFiles — the files on disk, used when no service is provided.
        // =====================================================================
        class NullContentFiles final : public IContentFiles
        {
        public:
            bool IsNull() const noexcept override { return true; }

            bool ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes) const override
            {
                return FileIO::ReadAllBytes(InAbsPath, OutBytes);
            }
            OpaaxString ReadAllText(const OpaaxString& InAbsPath) const override { return FileIO::ReadAllText(InAbsPath); }
            bool        IsFile(const OpaaxString& InAbsPath) const override { return FileSystem::IsFile(InAbsPath); }
        };

        OpaaxString CleanPath(const OpaaxString& InAbsPath)
        {
            return PathString::Normalize(PathString::Generic(InAbsPath));
        }

        /** A folder as the paths under it start, in any case. */
        OpaaxString RootPrefix(const OpaaxString& InRoot)
        {
            OpaaxString lRoot = Pak::LookupKey(CleanPath(InRoot));
            if (!lRoot.EndsWith("/")) { lRoot += "/"; }
            return lRoot;
        }
    }

    // =========================================================================
    // Type tag + null object (defined here so there is one of each).
    // =========================================================================
    ServiceTypeID IContentFiles::StaticTypeID() noexcept
    {
        static const int s_Tag = 0;
        return reinterpret_cast<ServiceTypeID>(&s_Tag);
    }

    IContentFiles& IContentFiles::Null()
    {
        static NullContentFiles s_Null;
        return s_Null;
    }

    // =========================================================================
    // ContentFiles
    // =========================================================================
    ContentFiles::ContentFiles(TUniquePtr<Pak::PakFile> InPak, const OpaaxString& InProjectRoot,
                               const OpaaxString& InEngineRoot)
        : m_Pak(Move(InPak))
        , m_ProjectRoot(RootPrefix(InProjectRoot))
        , m_EngineRoot(RootPrefix(InEngineRoot))
    {
    }

    TUniquePtr<ContentFiles> ContentFiles::Open(const IPaths& InPaths, const TOptional<Pak::GameKey>& InGameKey,
                                                const bool bInDevBuild, OpaaxString& OutError)
    {
        OutError = OpaaxString();
        if (bInDevBuild)
        {
            return MakeUnique<ContentFiles>();
        }

        const OpaaxString lPath = PathString::Join(InPaths.ProjectRoot(), GamePak::FILE_NAME);
        if (!FileSystem::IsFile(lPath))
        {
            if (!FileSystem::IsFile(InPaths.ProjectFile()))
            {
                OutError = "The game's files are missing: there is no '" + lPath + "'.";
            }
            return MakeUnique<ContentFiles>();
        }

        OpaaxString              lWhy;
        TUniquePtr<Pak::PakFile> lPak = Pak::PakFile::Open(lPath, Pak::DeriveKeys(InGameKey), lWhy);
        if (lPak == nullptr)
        {
            OutError = "The game's files cannot be used: '" + lPath + "': " + lWhy + ".";
            return MakeUnique<ContentFiles>();
        }

        OPAAX_LOG(LogContent, Info, "Content read from '{}': {} files", lPath.CStr(), lPak->GetEntries().size());
        return MakeUnique<ContentFiles>(Move(lPak), InPaths.ProjectRoot(), InPaths.EngineRoot());
    }

    OpaaxString ContentFiles::ToPakPath(const OpaaxString& InAbsPath) const
    {
        if (m_Pak == nullptr || InAbsPath.IsEmpty())
        {
            return OpaaxString();
        }

        const OpaaxString lPath = CleanPath(InAbsPath);
        const OpaaxString lKey  = Pak::LookupKey(lPath);
        if (lKey.StartsWith(m_ProjectRoot))
        {
            return OpaaxString(GamePak::PROJECT_FOLDER) + "/" + lPath.SubString(m_ProjectRoot.GetLength());
        }
        if (lKey.StartsWith(m_EngineRoot))
        {
            return OpaaxString(GamePak::ENGINE_FOLDER) + "/" + lPath.SubString(m_EngineRoot.GetLength());
        }
        return OpaaxString();
    }

    bool ContentFiles::ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes) const
    {
        const OpaaxString lPakPath = ToPakPath(InAbsPath);
        if (lPakPath.IsEmpty())
        {
            return FileIO::ReadAllBytes(InAbsPath, OutBytes);
        }

        const Pak::Entry* lEntry = m_Pak->Find(lPakPath);
        if (lEntry == nullptr)
        {
            return false;   // whoever asked says what is missing
        }

        OpaaxString lWhy;
        if (!m_Pak->Read(*lEntry, OutBytes, &lWhy))
        {
            OPAAX_LOG(LogContent, Error, "'{}' in '{}': {}", lEntry->Path.CStr(), m_Pak->GetPath().CStr(), lWhy.CStr());
            return false;
        }
        return true;
    }

    OpaaxString ContentFiles::ReadAllText(const OpaaxString& InAbsPath) const
    {
        TDynArray<Uint8> lBytes;
        return ReadAllBytes(InAbsPath, lBytes) ? FileIO::TextFromBytes(lBytes) : OpaaxString();
    }

    bool ContentFiles::IsFile(const OpaaxString& InAbsPath) const
    {
        const OpaaxString lPakPath = ToPakPath(InAbsPath);
        return lPakPath.IsEmpty() ? FileSystem::IsFile(InAbsPath) : m_Pak->Find(lPakPath) != nullptr;
    }

    ContentInfo ContentFiles::GetInfo() const
    {
        ContentInfo lInfo;
        if (m_Pak != nullptr)
        {
            lInfo.bPak  = true;
            lInfo.Files = static_cast<Uint32>(m_Pak->GetEntries().size());
        }
        return lInfo;
    }
}
