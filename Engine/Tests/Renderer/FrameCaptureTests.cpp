// Suite: FrameCapture (Renderer/Capture/FrameCapture.h) — every request of a frame gets that frame once,
// in the order asked; a request made while the frame is handed out waits for the next one; a PNG sink
// writes the file, and writes nothing without pixels. No device here: reading the backbuffer is checked
// by TestWorld's screenshots and the --capture run.
#include <doctest.h>

#include "../TestTempDir.h"
#include "Core/Image/PngWriter.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/OpaaxTypes.h"
#include "Renderer/Capture/FrameCapture.h"

using namespace Opaax;

namespace
{
    // 2x1 RGBA: red, then green.
    TDynArray<Uint8> TwoPixels()
    {
        return TDynArray<Uint8>{ 255, 0, 0, 255, 0, 255, 0, 255 };
    }
}

TEST_CASE("FrameCapture: every request gets the frame once, in the order asked")
{
    FrameCapture     lCapture;
    TDynArray<Int32> lOrder;
    Uint32           lWidthSeen = 0;

    CHECK_FALSE(lCapture.HasRequests());

    lCapture.Request([&](const TDynArray<Uint8>& InRGBA, const Uint32 InWidth, Uint32)
    {
        lOrder.push_back(1);
        lWidthSeen = InWidth;
        CHECK(InRGBA.size() == 8);
    });
    lCapture.Request([&](const TDynArray<Uint8>&, Uint32, Uint32) { lOrder.push_back(2); });
    lCapture.Request(nullptr);   // ignored

    CHECK(lCapture.HasRequests());

    lCapture.Resolve(TwoPixels(), 2, 1);
    REQUIRE(lOrder.size() == 2);
    CHECK(lOrder[0] == 1);
    CHECK(lOrder[1] == 2);
    CHECK(lWidthSeen == 2);

    // Answered: the next frame gives them nothing.
    CHECK_FALSE(lCapture.HasRequests());
    lCapture.Resolve(TwoPixels(), 2, 1);
    CHECK(lOrder.size() == 2);
}

TEST_CASE("FrameCapture: a request made while a frame is handed out gets the next frame")
{
    FrameCapture lCapture;
    Int32        lNextFrames = 0;

    lCapture.Request([&](const TDynArray<Uint8>&, Uint32, Uint32)
    {
        lCapture.Request([&](const TDynArray<Uint8>&, Uint32, Uint32) { ++lNextFrames; });
    });

    lCapture.Resolve(TwoPixels(), 2, 1);
    CHECK(lNextFrames == 0);
    CHECK(lCapture.HasRequests());

    lCapture.Resolve(TwoPixels(), 2, 1);
    CHECK(lNextFrames == 1);
}

TEST_CASE("FrameCapture: a PNG request writes the frame, and nothing without pixels")
{
    const TestTempDir lDir("FrameCapture");

    FrameCapture lCapture;
    const OpaaxString lPng = lDir.Sub("Shots/Frame.png");
    lCapture.RequestPng(lPng);
    lCapture.Resolve(TwoPixels(), 2, 1);

    TDynArray<Uint8> lBytes;
    REQUIRE(FileIO::ReadAllBytes(lPng, lBytes));
    CHECK(lBytes == PngWriter::Encode(2, 1, 4, TwoPixels().data()));

    const OpaaxString lNone = lDir.Sub("None.png");
    lCapture.RequestPng(lNone);
    lCapture.Resolve(TDynArray<Uint8>{}, 0, 0);
    CHECK_FALSE(FileSystem::Exists(lNone));
}
