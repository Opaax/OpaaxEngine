#include "Renderer/Capture/FrameCapture.h"

#include "Core/Image/PngWriter.h"
#include "Core/Log/Logger.h"

namespace Opaax
{
    namespace
    {
        constexpr LogCategory LogFrameCapture{"FrameCapture"};
    }

    void FrameCapture::Request(CaptureSink InSink)
    {
        if (InSink)
        {
            m_Sinks.push_back(Move(InSink));
        }
    }

    void FrameCapture::RequestPng(const OpaaxString& InAbsPath)
    {
        Request(ToPng(InAbsPath));
    }

    void FrameCapture::Resolve(const TDynArray<Uint8>& InRGBA, const Uint32 InWidth, const Uint32 InHeight)
    {
        // Taken first: a sink may ask for the next frame.
        TDynArray<CaptureSink> lSinks = Move(m_Sinks);
        m_Sinks.clear();

        for (const CaptureSink& lSink : lSinks)
        {
            lSink(InRGBA, InWidth, InHeight);
        }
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
