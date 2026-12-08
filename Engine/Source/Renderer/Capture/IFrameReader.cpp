#include "Renderer/Capture/IFrameReader.h"

namespace Opaax
{
    namespace
    {
        class NullFrameReader final : public IFrameReader
        {
        public:
            void ReadFrame(CaptureSink InSink, CapturePoint) override
            {
                if (InSink)
                {
                    InSink(TDynArray<Uint8>{}, 0, 0);
                }
            }
        };
    }

    IFrameReader& IFrameReader::Null()
    {
        static NullFrameReader s_Null;
        return s_Null;
    }
}
