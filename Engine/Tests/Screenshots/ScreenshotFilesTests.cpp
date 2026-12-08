// Suite: ScreenshotFiles (Core/Image/ImageConvert.h, Screenshots/ScreenshotFileName.h, Renderer/Capture/IFrameReader.h):
// a frame's pixels made RGB for a store, the names of the shots saved on disk, the null frame reader.
#include <doctest.h>

#include "Core/Image/ImageConvert.h"
#include "Renderer/Capture/IFrameReader.h"
#include "Screenshots/ScreenshotFileName.h"

using namespace Opaax;

TEST_CASE("ImageConvert: RgbaToRgb drops the alpha and keeps the rows")
{
    // 2x2: red, green / blue, white, each with another alpha.
    const TDynArray<Uint8> lRGBA = { 255, 0, 0, 10,   0, 255, 0, 20,
                                     0, 0, 255, 30,   255, 255, 255, 40 };
    const TDynArray<Uint8> lRGB = ImageConvert::RgbaToRgb(lRGBA, 2, 2);
    const TDynArray<Uint8> lExpected = { 255, 0, 0,   0, 255, 0,
                                         0, 0, 255,   255, 255, 255 };
    CHECK(lRGB == lExpected);

    CHECK(ImageConvert::RgbaToRgb(lRGBA, 0, 2).empty());
    CHECK(ImageConvert::RgbaToRgb(lRGBA, 3, 2).empty());
}

TEST_CASE("ScreenshotFileName: the date and time, then a number for more shots in the same second")
{
    DateTime lTime;
    lTime.Year   = 2026;
    lTime.Month  = 12;
    lTime.Day    = 8;
    lTime.Hour   = 9;
    lTime.Minute = 5;
    lTime.Second = 7;

    CHECK(ScreenshotFileName::Make(lTime) == "Screenshot_2026-12-08_09-05-07.png");
    CHECK(ScreenshotFileName::Make(lTime, 1) == "Screenshot_2026-12-08_09-05-07.png");
    CHECK(ScreenshotFileName::Make(lTime, 2) == "Screenshot_2026-12-08_09-05-07_2.png");

    TDynArray<OpaaxString> lTaken;
    const auto lExists = [&lTaken](const OpaaxString& InName)
    {
        for (const OpaaxString& lName : lTaken)
        {
            if (lName == InName)
            {
                return true;
            }
        }
        return false;
    };

    CHECK(ScreenshotFileName::FirstFree(lTime, lExists) == "Screenshot_2026-12-08_09-05-07.png");
    lTaken.push_back("Screenshot_2026-12-08_09-05-07.png");
    lTaken.push_back("Screenshot_2026-12-08_09-05-07_2.png");
    CHECK(ScreenshotFileName::FirstFree(lTime, lExists) == "Screenshot_2026-12-08_09-05-07_3.png");
    CHECK(ScreenshotFileName::FirstFree(lTime, [](const OpaaxString&) { return true; }).IsEmpty());
}

TEST_CASE("IFrameReader: the null reader answers at once with no frame")
{
    bool bAnswered = false;
    IFrameReader::Null().ReadFrame([&bAnswered](const TDynArray<Uint8>& InRGBA, const Uint32 InWidth, const Uint32 InHeight)
    {
        bAnswered = true;
        CHECK(InRGBA.empty());
        CHECK(InWidth == 0);
        CHECK(InHeight == 0);
    });
    CHECK(bAnswered);
}
