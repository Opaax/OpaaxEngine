#include "Screenshots/ScreenshotFileName.h"

namespace Opaax::ScreenshotFileName
{
    namespace
    {
        constexpr Uint32 MAX_PER_SECOND = 1000;
    }

    OpaaxString Make(const DateTime& InTime, const Uint32 InIndex)
    {
        OpaaxString lName = OpaaxString::Format("Screenshot_{:04}-{:02}-{:02}_{:02}-{:02}-{:02}", InTime.Year, InTime.Month,
                                                InTime.Day, InTime.Hour, InTime.Minute, InTime.Second);
        if (InIndex >= 2)
        {
            lName += OpaaxString::Format("_{}", InIndex);
        }
        lName += ".png";
        return lName;
    }

    OpaaxString FirstFree(const DateTime& InTime, const TFunction<bool(const OpaaxString&)>& InExists)
    {
        for (Uint32 lIndex = 1; lIndex <= MAX_PER_SECOND; ++lIndex)
        {
            OpaaxString lName = Make(InTime, lIndex);
            if (!InExists || !InExists(lName))
            {
                return lName;
            }
        }
        return {};
    }
}
