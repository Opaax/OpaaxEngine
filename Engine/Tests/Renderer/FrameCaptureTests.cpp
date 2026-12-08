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

TEST_CASE("FrameCapture: each point is read at its moment of the frame")
{
    using EStage = CapturePoint::EStage;

    // After the world pass: only the world point.
    CHECK(FrameCapture::IsDue(CapturePoint::AfterWorld(), ECaptureMoment::AfterWorld, 0));
    CHECK_FALSE(FrameCapture::IsDue(CapturePoint::BelowUILayer(1000), ECaptureMoment::AfterWorld, 0));
    CHECK_FALSE(FrameCapture::IsDue(CapturePoint::WholeFrame(), ECaptureMoment::AfterWorld, 0));

    // Before a canvas of layer 1000 (the console): a point below 1000 is due, one below a higher layer is not.
    CHECK(FrameCapture::IsDue(CapturePoint::BelowUILayer(1000), ECaptureMoment::BeforeLayer, 1000));
    CHECK(FrameCapture::IsDue(CapturePoint::BelowUILayer(500), ECaptureMoment::BeforeLayer, 1000));
    CHECK_FALSE(FrameCapture::IsDue(CapturePoint::BelowUILayer(1000), ECaptureMoment::BeforeLayer, 0));
    CHECK_FALSE(FrameCapture::IsDue(CapturePoint::AfterWorld(), ECaptureMoment::BeforeLayer, 1000));

    // Every canvas drawn: what is left below a layer is due; the frame waits for Present.
    CHECK(FrameCapture::IsDue(CapturePoint::BelowUILayer(1000), ECaptureMoment::AfterUI, 0));
    CHECK_FALSE(FrameCapture::IsDue(CapturePoint::WholeFrame(), ECaptureMoment::AfterUI, 0));

    // Present takes everything.
    for (const EStage lStage : { EStage::World, EStage::UI, EStage::Frame })
    {
        CHECK(FrameCapture::IsDue(CapturePoint{ lStage, 0 }, ECaptureMoment::Present, 0));
    }
}

TEST_CASE("FrameCapture: a frame drawn world, game UI, console gives each request its own read")
{
    FrameCapture        lCapture;
    TDynArray<Uint8>    lWorldSeen;
    TDynArray<Uint8>    lUISeen;
    TDynArray<Uint8>    lFrameSeen;
    Uint32              lCalls = 0;

    lCapture.Request([&](const TDynArray<Uint8>& InRGBA, Uint32, Uint32) { lFrameSeen = InRGBA; ++lCalls; });
    lCapture.Request([&](const TDynArray<Uint8>& InRGBA, Uint32, Uint32) { lWorldSeen = InRGBA; ++lCalls; },
                     CapturePoint::AfterWorld());
    lCapture.Request([&](const TDynArray<Uint8>& InRGBA, Uint32, Uint32) { lUISeen = InRGBA; ++lCalls; },
                     CapturePoint::BelowUILayer(1000));

    // As the renderer goes: the world, a game canvas (0), the console canvas (1000), the present.
    const TDynArray<Uint8> lWorld   = { 1, 1, 1, 255 };
    const TDynArray<Uint8> lGameUI  = { 2, 2, 2, 255 };
    const TDynArray<Uint8> lConsole = { 3, 3, 3, 255 };

    REQUIRE(lCapture.HasDue(ECaptureMoment::AfterWorld));
    lCapture.ResolveDue(ECaptureMoment::AfterWorld, 0, lWorld, 1, 1);

    CHECK_FALSE(lCapture.HasDue(ECaptureMoment::BeforeLayer, 0));
    REQUIRE(lCapture.HasDue(ECaptureMoment::BeforeLayer, 1000));
    lCapture.ResolveDue(ECaptureMoment::BeforeLayer, 1000, lGameUI, 1, 1);

    CHECK_FALSE(lCapture.HasDue(ECaptureMoment::AfterUI));
    lCapture.Resolve(lConsole, 1, 1);

    CHECK(lCalls == 3);
    CHECK(lWorldSeen == lWorld);
    CHECK(lUISeen == lGameUI);
    CHECK(lFrameSeen == lConsole);
    CHECK_FALSE(lCapture.HasRequests());
}

TEST_CASE("FrameCapture: a point not read in the frame gets the whole frame at Present")
{
    // No view on the window (the editor): the world point is never read on its own.
    FrameCapture lCapture;
    bool         bAnswered = false;
    lCapture.Request([&bAnswered](const TDynArray<Uint8>& InRGBA, Uint32, Uint32)
    {
        bAnswered = true;
        CHECK(InRGBA.size() == 4);
    }, CapturePoint::AfterWorld());

    lCapture.Resolve(TDynArray<Uint8>{ 9, 9, 9, 255 }, 1, 1);
    CHECK(bAnswered);
}
