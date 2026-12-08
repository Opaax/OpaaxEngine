#pragma once

#include "Renderer/Capture/FrameCapture.h"

namespace Opaax
{
    // =============================================================================
    // IFrameReader — reads the frame being drawn for a game's code (a screenshot key), without reaching
    //   the renderer: the game context gives one (GameInstanceContext::Frames).
    // =============================================================================
    class IFrameReader
    {
    public:
        virtual ~IFrameReader() = default;

        /**
         * Gives InSink this frame once it is drawn: RGBA, rows from top to bottom. With no frame to read
         * (no render device), InSink answers with no pixels and a 0 size.
         */
        virtual void ReadFrame(CaptureSink InSink) = 0;

        /** No frame ever: each request answers at once with no pixels. */
        static IFrameReader& Null();
    };
}
