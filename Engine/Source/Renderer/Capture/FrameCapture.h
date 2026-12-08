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
    // CapturePoint — where in the frame a capture is read: the whole frame, the world before any UI,
    //   or the world with the UI canvases below a layer (the game's UI without the dev console).
    // =============================================================================
    struct CapturePoint
    {
        enum class EStage : Uint8
        {
            /** After the world pass, before any canvas. */
            World,

            /** After the canvases below BelowLayer. */
            UI,

            /** The frame as shown, editor included. */
            Frame
        };

        EStage Stage = EStage::Frame;

        /** For UI: canvases of a lower layer are in the read, this layer and above are not. */
        Int32 BelowLayer = 0;

        static CapturePoint WholeFrame() noexcept { return {}; }
        static CapturePoint AfterWorld() noexcept { return { EStage::World, 0 }; }
        static CapturePoint BelowUILayer(const Int32 InLayer) noexcept { return { EStage::UI, InLayer }; }

        bool operator==(const CapturePoint& InOther) const noexcept
        {
            return Stage == InOther.Stage && (Stage != EStage::UI || BelowLayer == InOther.BelowLayer);
        }
    };

    /** A moment of the frame where the renderer can read it for the captures due then. */
    enum class ECaptureMoment : Uint8
    {
        /** The world pass of the shown view ended. */
        AfterWorld,

        /** A canvas of the layer given is about to be drawn over the shown view. */
        BeforeLayer,

        /** Every canvas over the shown view is drawn. */
        AfterUI,

        /** The frame is about to be shown: every capture left is read. */
        Present
    };

    // =============================================================================
    // FrameCapture — the frames asked for, each read at its point (CapturePoint) of the frame. Anyone
    //   asks (a script's screenshot, --capture, a screenshot key) with a sink saying what to do with
    //   the pixels; the renderer reads the backbuffer once per moment that has captures due
    //   (RendererManager::RenderFrame for the world and the UI, RendererManager::Present for the rest).
    // =============================================================================
    class FrameCapture
    {
    public:
        /** Gives InSink this frame at InPoint once it is drawn there. */
        void Request(CaptureSink InSink, CapturePoint InPoint = CapturePoint::WholeFrame());

        /** Saves this frame at InPoint as a PNG at InAbsPath (its folders are made) once it is drawn. */
        void RequestPng(const OpaaxString& InAbsPath, CapturePoint InPoint = CapturePoint::WholeFrame());

        bool HasRequests() const noexcept { return !m_Requests.empty(); }

        /** True when a capture is due at InMoment (InLayer: the layer of BeforeLayer). */
        bool HasDue(ECaptureMoment InMoment, Int32 InLayer = 0) const;

        /**
         * Gives the frame to the captures due at InMoment, then forgets them. Empty pixels and a 0 size
         * mean no frame could be read: each sink still answers.
         */
        void ResolveDue(ECaptureMoment InMoment, Int32 InLayer, const TDynArray<Uint8>& InRGBA, Uint32 InWidth,
                        Uint32 InHeight);

        /** Gives the frame to every capture left: the frame as shown. */
        void Resolve(const TDynArray<Uint8>& InRGBA, Uint32 InWidth, Uint32 InHeight);

        /** True when a capture at InPoint is read at InMoment (InLayer: the layer of BeforeLayer). */
        static bool IsDue(const CapturePoint& InPoint, ECaptureMoment InMoment, Int32 InLayer) noexcept;

        /** A sink that writes the frame as a PNG at InAbsPath, and logs what it did. */
        static CaptureSink ToPng(const OpaaxString& InAbsPath);

    private:
        struct CaptureRequest
        {
            CaptureSink  Sink;
            CapturePoint Point;
        };

        TDynArray<CaptureRequest> m_Requests;
    };
}
