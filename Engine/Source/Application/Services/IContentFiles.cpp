#include "Application/Services/IContentFiles.h"

#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"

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
    bool ContentFiles::ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes) const
    {
        return FileIO::ReadAllBytes(InAbsPath, OutBytes);
    }

    OpaaxString ContentFiles::ReadAllText(const OpaaxString& InAbsPath) const
    {
        return FileIO::ReadAllText(InAbsPath);
    }

    bool ContentFiles::IsFile(const OpaaxString& InAbsPath) const
    {
        return FileSystem::IsFile(InAbsPath);
    }
}
