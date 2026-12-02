#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

namespace Opaax
{
    /**
     * Receives a captured frame: RGBA pixels, rows from top to bottom, opaque, and its size. With no
     * frame to read (no render device), the pixels are empty and the size 0.
     */
    using CaptureSink = TFunction<void(const TDynArray<Uint8>& InRGBA, Uint32 InWidth, Uint32 InHeight)>;

    // =============================================================================
    // FrameCapture — the frames asked for, read once the frame is drawn (world, UI, editor) and before
    //   it is shown. Anyone asks (a script's screenshot, --capture, later a screenshot key or a store's
    //   screenshot library) with a sink saying what to do with the pixels; the renderer reads the
    //   backbuffer once for every request of the frame (RendererManager::Present).
    // =============================================================================
    class FrameCapture
    {
    public:
        /** Gives InSink this frame once it is drawn. */
        void Request(CaptureSink InSink);

        /** Saves this frame as a PNG at InAbsPath (its folders are made) once it is drawn. */
        void RequestPng(const OpaaxString& InAbsPath);

        bool HasRequests() const noexcept { return !m_Sinks.empty(); }

        /**
         * Gives the frame to every request, then forgets them. Empty pixels and a 0 size mean no frame
         * could be read: each sink still answers.
         */
        void Resolve(const TDynArray<Uint8>& InRGBA, Uint32 InWidth, Uint32 InHeight);

        /** A sink that writes the frame as a PNG at InAbsPath, and logs what it did. */
        static CaptureSink ToPng(const OpaaxString& InAbsPath);

    private:
        TDynArray<CaptureSink> m_Sinks;
    };
}
