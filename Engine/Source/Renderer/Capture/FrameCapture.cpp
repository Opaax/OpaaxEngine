#include "Renderer/Capture/FrameCapture.h"

#include "Core/Image/PngWriter.h"
#include "Core/Log/Logger.h"

namespace Opaax
{
    namespace
    {
        constexpr LogCategory LogFrameCapture{"FrameCapture"};
    }

    void FrameCapture::Request(CaptureSink InSink, const CapturePoint InPoint)
    {
        if (InSink)
        {
            m_Requests.push_back(CaptureRequest{ Move(InSink), InPoint });
        }
    }

    void FrameCapture::RequestPng(const OpaaxString& InAbsPath, const CapturePoint InPoint)
    {
        Request(ToPng(InAbsPath), InPoint);
    }

    bool FrameCapture::IsDue(const CapturePoint& InPoint, const ECaptureMoment InMoment, const Int32 InLayer) noexcept
    {
        switch (InMoment)
        {
            case ECaptureMoment::AfterWorld:  return InPoint.Stage == CapturePoint::EStage::World;
            case ECaptureMoment::BeforeLayer: return InPoint.Stage == CapturePoint::EStage::UI && InPoint.BelowLayer <= InLayer;
            case ECaptureMoment::AfterUI:     return InPoint.Stage == CapturePoint::EStage::UI;
            case ECaptureMoment::Present:     return true;
        }
        return false;
    }

    bool FrameCapture::HasDue(const ECaptureMoment InMoment, const Int32 InLayer) const
    {
        for (const CaptureRequest& lRequest : m_Requests)
        {
            if (IsDue(lRequest.Point, InMoment, InLayer))
            {
                return true;
            }
        }
        return false;
    }

    void FrameCapture::ResolveDue(const ECaptureMoment InMoment, const Int32 InLayer, const TDynArray<Uint8>& InRGBA,
                                  const Uint32 InWidth, const Uint32 InHeight)
    {
        // Taken first: a sink may ask for the next frame.
        TDynArray<CaptureSink> lDue;
        for (auto lIt = m_Requests.begin(); lIt != m_Requests.end();)
        {
            if (IsDue(lIt->Point, InMoment, InLayer))
            {
                lDue.push_back(Move(lIt->Sink));
                lIt = m_Requests.erase(lIt);
            }
            else
            {
                ++lIt;
            }
        }

        for (const CaptureSink& lSink : lDue)
        {
            lSink(InRGBA, InWidth, InHeight);
        }
    }

    void FrameCapture::Resolve(const TDynArray<Uint8>& InRGBA, const Uint32 InWidth, const Uint32 InHeight)
    {
        // A world or UI capture still here was not read at its point: no view drew on the backbuffer (the
        // editor draws the game in a panel). It gets the frame as shown.
        for (const CaptureRequest& lRequest : m_Requests)
        {
            if (lRequest.Point.Stage != CapturePoint::EStage::Frame)
            {
                OPAAX_LOG(LogFrameCapture, Warn, "A capture before the UI was not read there (no game view on the "
                                                 "window this frame): it gets the whole frame");
                break;
            }
        }

        ResolveDue(ECaptureMoment::Present, 0, InRGBA, InWidth, InHeight);
    }

    CaptureSink FrameCapture::ToPng(const OpaaxString& InAbsPath)
    {
        return [InAbsPath](const TDynArray<Uint8>& InRGBA, const Uint32 InWidth, const Uint32 InHeight)
        {
            if (InRGBA.empty())
            {
                OPAAX_LOG(LogFrameCapture, Error, "'{}': no frame to read (no render device)", InAbsPath.CStr());
                return;
            }

            if (!PngWriter::Write(InAbsPath, InWidth, InHeight, 4, InRGBA.data()))
            {
                OPAAX_LOG(LogFrameCapture, Error, "'{}' could not be written", InAbsPath.CStr());
                return;
            }

            OPAAX_LOG(LogFrameCapture, Info, "Frame captured to '{}' ({}x{})", InAbsPath.CStr(), InWidth, InHeight);
        };
    }
}
