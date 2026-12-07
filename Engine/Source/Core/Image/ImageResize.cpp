#include "Core/Image/ImageResize.h"

#include "Core/Maths/Maths.h"

namespace Opaax
{
    namespace
    {
        struct ResizeTap
        {
            Uint32 Index  = 0;
            float  Weight = 0.f;
        };

        /** For each output texel along one axis, the input texels it reads and their weights (summing to 1). */
        TDynArray<TDynArray<ResizeTap>> BuildTaps(const Uint32 InCount, const Uint32 OutCount)
        {
            TDynArray<TDynArray<ResizeTap>> lTaps(OutCount);
            const float lScale = static_cast<float>(InCount) / static_cast<float>(OutCount);

            for (Uint32 lOut = 0; lOut < OutCount; ++lOut)
            {
                TDynArray<ResizeTap>& lList = lTaps[lOut];

                if (lScale > 1.f)
                {
                    // Shrinking: the input texels the output one covers, by how much of each.
                    const float  lStart = static_cast<float>(lOut) * lScale;
                    const float  lEnd   = static_cast<float>(lOut + 1u) * lScale;
                    const Uint32 lFirst = static_cast<Uint32>(Maths::FloorToInt32(lStart));
                    const Uint32 lLast  = Maths::Min(static_cast<Uint32>(Maths::CeilToInt32(lEnd)), InCount);
                    for (Uint32 lIn = lFirst; lIn < lLast; ++lIn)
                    {
                        const float lCover = Maths::Min(lEnd, static_cast<float>(lIn + 1u))
                                           - Maths::Max(lStart, static_cast<float>(lIn));
                        if (lCover > 0.f)
                        {
                            lList.push_back({ lIn, lCover });
                        }
                    }
                }
                else
                {
                    // Growing: between the two nearest texel centres.
                    const float lCentre = (static_cast<float>(lOut) + 0.5f) * lScale - 0.5f;
                    const Int32 lBelow  = Maths::FloorToInt32(lCentre);
                    const float lFrac   = lCentre - static_cast<float>(lBelow);
                    const Int32 lLastIn = static_cast<Int32>(InCount) - 1;
                    lList.push_back({ static_cast<Uint32>(Maths::Clamp(lBelow, 0, lLastIn)), 1.f - lFrac });
                    lList.push_back({ static_cast<Uint32>(Maths::Clamp(lBelow + 1, 0, lLastIn)), lFrac });
                }

                float lSum = 0.f;
                for (const ResizeTap& lTap : lList)
                {
                    lSum += lTap.Weight;
                }
                for (ResizeTap& lTap : lList)
                {
                    lTap.Weight = lSum > 0.f ? lTap.Weight / lSum : 0.f;
                }
            }
            return lTaps;
        }
    }

    TDynArray<Uint8> ResizeRgba(const TDynArray<Uint8>& InRgba, const Uint32 InWidth, const Uint32 InHeight,
                                const Uint32 OutWidth, const Uint32 OutHeight)
    {
        const size_t lInTexels = static_cast<size_t>(InWidth) * static_cast<size_t>(InHeight);
        if (InWidth == 0u || InHeight == 0u || OutWidth == 0u || OutHeight == 0u || InRgba.size() != lInTexels * 4u)
        {
            return {};
        }

        if (InWidth == OutWidth && InHeight == OutHeight)
        {
            return InRgba;
        }

        // Premultiplied: a transparent texel adds no colour to its neighbours.
        TDynArray<float> lSource(lInTexels * 4u);
        for (size_t lTexel = 0; lTexel < lInTexels; ++lTexel)
        {
            const float lAlpha = static_cast<float>(InRgba[lTexel * 4u + 3u]) / 255.f;
            for (size_t lChannel = 0; lChannel < 3u; ++lChannel)
            {
                lSource[lTexel * 4u + lChannel] = static_cast<float>(InRgba[lTexel * 4u + lChannel]) * lAlpha;
            }
            lSource[lTexel * 4u + 3u] = lAlpha;
        }

        const TDynArray<TDynArray<ResizeTap>> lColumns = BuildTaps(InWidth, OutWidth);
        const TDynArray<TDynArray<ResizeTap>> lRows    = BuildTaps(InHeight, OutHeight);

        // Across first (OutWidth x InHeight), then down.
        TDynArray<float> lAcross(static_cast<size_t>(OutWidth) * InHeight * 4u, 0.f);
        for (Uint32 lY = 0; lY < InHeight; ++lY)
        {
            for (Uint32 lX = 0; lX < OutWidth; ++lX)
            {
                float* const lOut = &lAcross[(static_cast<size_t>(lY) * OutWidth + lX) * 4u];
                for (const ResizeTap& lTap : lColumns[lX])
                {
                    const float* const lIn = &lSource[(static_cast<size_t>(lY) * InWidth + lTap.Index) * 4u];
                    for (size_t lChannel = 0; lChannel < 4u; ++lChannel)
                    {
                        lOut[lChannel] += lIn[lChannel] * lTap.Weight;
                    }
                }
            }
        }

        TDynArray<Uint8> lResult(static_cast<size_t>(OutWidth) * OutHeight * 4u, 0u);
        for (Uint32 lY = 0; lY < OutHeight; ++lY)
        {
            for (Uint32 lX = 0; lX < OutWidth; ++lX)
            {
                float lTexel[4] = { 0.f, 0.f, 0.f, 0.f };
                for (const ResizeTap& lTap : lRows[lY])
                {
                    const float* const lIn = &lAcross[(static_cast<size_t>(lTap.Index) * OutWidth + lX) * 4u];
                    for (size_t lChannel = 0; lChannel < 4u; ++lChannel)
                    {
                        lTexel[lChannel] += lIn[lChannel] * lTap.Weight;
                    }
                }

                Uint8* const lOut  = &lResult[(static_cast<size_t>(lY) * OutWidth + lX) * 4u];
                const float  lAlpha = lTexel[3];
                for (size_t lChannel = 0; lChannel < 3u; ++lChannel)
                {
                    const float lStraight = lAlpha > 0.f ? lTexel[lChannel] / lAlpha : 0.f;
                    lOut[lChannel] = static_cast<Uint8>(Maths::Clamp(Maths::RoundToInt32(lStraight), 0, 255));
                }
                lOut[3] = static_cast<Uint8>(Maths::Clamp(Maths::RoundToInt32(lAlpha * 255.f), 0, 255));
            }
        }
        return lResult;
    }
}
