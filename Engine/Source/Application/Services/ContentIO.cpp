#include "Application/Services/ContentIO.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IContentFiles.h"

namespace Opaax::ContentIO
{
    bool ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes)
    {
        return OpaaxApplication::GetAppService<IContentFiles>().ReadAllBytes(InAbsPath, OutBytes);
    }

    OpaaxString ReadAllText(const OpaaxString& InAbsPath)
    {
        return OpaaxApplication::GetAppService<IContentFiles>().ReadAllText(InAbsPath);
    }

    bool IsFile(const OpaaxString& InAbsPath)
    {
        return OpaaxApplication::GetAppService<IContentFiles>().IsFile(InAbsPath);
    }
}
