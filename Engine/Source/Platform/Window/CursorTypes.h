#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"   // OPAAX_ENUM_VALUES

namespace Opaax
{
    // =============================================================================
    // Cursor types — what a window is asked to show for the mouse: an OS shape or an image, shown or
    //   hidden, kept inside the window or not. Pure helpers beside them, tested without a window.
    // =============================================================================

    /** An OS cursor shape. None: the OS's own default (the arrow). */
    enum class ECursorShape : Uint8
    {
        None,
        Arrow,
        Hand,
        Text,
        Crosshair
    };

    inline const char* ToString(const ECursorShape InShape) noexcept
    {
        switch (InShape)
        {
        case ECursorShape::None:      return "None";
        case ECursorShape::Arrow:     return "Arrow";
        case ECursorShape::Hand:      return "Hand";
        case ECursorShape::Text:      return "Text";
        case ECursorShape::Crosshair: return "Crosshair";
        }
        return "None";
    }
}

OPAAX_ENUM_VALUES(Opaax::ECursorShape, None, Arrow, Hand, Text, Crosshair)

namespace Opaax
{
    /**
     * A cursor picture for the window: RGBA8 pixels, top row first, and the point that clicks (the hot
     * spot) in pixels from the top-left. Key names the picture at this size: the window makes the OS
     * cursor once per key and keeps it.
     */
    struct CursorImage
    {
        Uint64           Key    = 0;
        Int32            Width  = 0;
        Int32            Height = 0;
        Int32            HotX   = 0;
        Int32            HotY   = 0;
        TDynArray<Uint8> Rgba;

        bool IsValid() const noexcept
        {
            return Width > 0 && Height > 0
                && Rgba.size() == static_cast<size_t>(Width) * static_cast<size_t>(Height) * 4u;
        }
    };

    /** How a window shows its cursor: free, hidden over it, or held inside it. */
    enum class ECursorMode : Uint8
    {
        Normal,
        Hidden,
        Captured
    };

    /** The mode a window sets for a visible or hidden, confined or free cursor. */
    struct CursorModeChoice
    {
        ECursorMode Mode   = ECursorMode::Normal;

        // Held inside the window and hidden: a held cursor is shown, so it gets a blank picture.
        bool        bBlank = false;

        bool operator==(const CursorModeChoice& InOther) const noexcept
        {
            return Mode == InOther.Mode && bBlank == InOther.bBlank;
        }
    };

    /**
     * The window's cursor mode for these wishes. One mode at a time: hidden and held together is the
     * held mode with a blank picture.
     */
    constexpr CursorModeChoice ResolveCursorMode(const bool bInVisible, const bool bInConfined) noexcept
    {
        if (bInConfined)
        {
            return CursorModeChoice{ ECursorMode::Captured, !bInVisible };
        }
        return CursorModeChoice{ bInVisible ? ECursorMode::Normal : ECursorMode::Hidden, false };
    }
}
