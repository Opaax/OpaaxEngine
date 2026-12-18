#include "UI/Cursor/UICursor.h"

#include "Application/Services/IPaths.h"
#include "Application/Services/ContentIO.h"
#include "Core/Log/Logger.h"
#include "Core/Maths/Maths.h"

namespace Opaax
{
    inline constexpr LogCategory LogUICursor{"UICursor"};

    const DecodedImage* UICursor::GetPixels(const IPaths& InPaths) const
    {
        if (m_bPixelsRead && m_PixelsPath == Image.Path)
        {
            return m_Pixels.IsEmpty() ? nullptr : &m_Pixels;
        }

        m_bPixelsRead = true;
        m_PixelsPath  = Image.Path;
        m_Pixels      = DecodedImage{};
        if (Image.IsEmpty())
        {
            return nullptr;
        }

        TDynArray<Uint8> lBytes;
        if (!ContentIO::ReadAllBytes(InPaths.AssetToAbsolute(Image.Path), lBytes) || !DecodeImageRgba(lBytes, m_Pixels))
        {
            OPAAX_LOG(LogUICursor, Warn, "Cursor picture '{}' did not load: the cursor falls back to the OS's",
                      Image.Path.CStr());
            return nullptr;
        }
        return &m_Pixels;
    }

    void UICursor::PostEditChange()
    {
        Size      = Maths::Clamp(Size, 1.f, 256.f);
        HotSpot.x = Maths::Clamp(HotSpot.x, 0.f, 1.f);
        HotSpot.y = Maths::Clamp(HotSpot.y, 0.f, 1.f);

        // Read again at next use: the picture may be another one.
        m_bPixelsRead = false;
    }
}
