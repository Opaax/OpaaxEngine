#pragma once

#include <nlohmann/json.hpp>

#include "Core/Maths/MathTypes.h"
#include "Core/Maths/MathsJson.hpp"
#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnumJson.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Core/String/OpaaxString.hpp"
#include "Platform/Window/CursorTypes.h"
#include "Renderer/Textures/ImageDecode.h"
#include "Renderer/Textures/Texture2D.h"   // complete: an asset class visits its texture reference
#include "Resources/Asset/Asset.h"
#include "Resources/Asset/AssetRef.h"

namespace Opaax
{
    class IPaths;

    // =============================================================================
    // UICursor — a mouse cursor picture: an image, the point that clicks (its hot spot, a 0-1 fraction
    //   of the picture, so it holds at any picture or cursor size) and its height in UI reference
    //   pixels, so it keeps its size on screen at any resolution. It keeps its own
    //   decoded pixels: the texture's are dropped once they are on the GPU.
    // =============================================================================
    class UICursor final : public Asset
    {
        OPAAX_OBJECT(UICursor, Asset)

    public:
        TAssetRef<Texture2D> Image;
        Vector2F             HotSpot = { 0.f, 0.f };
        float                Size    = 32.f;

        OPAAX_PROPERTIES(UICursor,
                         OPAAX_PROP(Image).SetTooltip("The cursor's picture."),
                         OPAAX_PROP(HotSpot).SetRange(0.f, 1.f).SetFlags(EPropertyFlags::Slider)
                                            .SetTooltip("The point that clicks, as a fraction of the picture from "
                                                        "its top-left: (0, 0) top-left, (0.5, 0.5) centre, (1, 1) "
                                                        "bottom-right."),
                         OPAAX_PROP(Size).SetRange(1.f, 256.f).SetDragStep(1.f)
                                         .SetTooltip("Height on screen in UI reference pixels: scaled with the window's height."))

        /**
         * The picture's pixels (RGBA8, top row first), read from its file on first use and kept.
         * @return null when the picture is unset or does not load
         */
        const DecodedImage* GetPixels(const IPaths& InPaths) const;

        //~Begin Object interface
        /** Keeps Size between 1 and 256 and the hot spot between 0 and 1; a new picture is read again. */
        void PostEditChange() override;
        //~End Object interface

    private:
        // Read on first use: the path they were read from, so a changed picture is read again.
        mutable DecodedImage m_Pixels;
        mutable OpaaxString  m_PixelsPath;
        mutable bool         m_bPixelsRead = false;
    };

    /**
     * A cursor to show: an OS shape or a UICursor asset; the asset wins when both are set. Unset (both
     * empty): the next one in line (the parent widget's, the game's, the default).
     */
    struct CursorChoice
    {
        ECursorShape          Shape = ECursorShape::None;
        TAssetRef<UICursor>   Asset;

        bool IsSet() const noexcept { return Shape != ECursorShape::None || !Asset.IsEmpty(); }

        bool operator==(const CursorChoice& InOther) const noexcept
        {
            return Shape == InOther.Shape && Asset == InOther.Asset;
        }

        // _WITH_DEFAULT: a missing key keeps its default.
        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(CursorChoice, Shape, Asset)

        OPAAX_PROPERTIES(CursorChoice,
                         OPAAX_PROP(Shape).SetTooltip("An OS cursor shape. None: not set here."),
                         OPAAX_PROP(Asset).SetTooltip("A cursor picture (UICursor asset): wins over Shape."))
    };
}
