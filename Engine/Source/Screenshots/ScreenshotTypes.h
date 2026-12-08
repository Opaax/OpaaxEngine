#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnum.h"
#include "Core/String/OpaaxString.hpp"
#include "Online/OnlineTypes.h"
#include "Renderer/Capture/FrameCapture.h"
#include "UI/UILayer.h"

namespace Opaax
{
    // =============================================================================
    // EScreenshotContent — what a screenshot shows.
    // =============================================================================
    enum class EScreenshotContent : Uint8
    {
        /** The world and the game's UI, as the player sees them, without the dev console. */
        WithUI,

        /** The world alone, before any UI (a photo mode). */
        WorldOnly
    };

    constexpr const char* ToString(const EScreenshotContent InContent) noexcept
    {
        switch (InContent)
        {
            case EScreenshotContent::WithUI:    return "WithUI";
            case EScreenshotContent::WorldOnly: return "WorldOnly";
        }
        return "Unknown";
    }

    /** Where in the frame InContent is read. */
    inline CapturePoint ToCapturePoint(const EScreenshotContent InContent) noexcept
    {
        return (InContent == EScreenshotContent::WorldOnly) ? CapturePoint::AfterWorld()
                                                            : CapturePoint::BelowUILayer(UILayer::Console);
    }

    // =============================================================================
    // ELocalScreenshotCopy — when a shot is also saved as a PNG in the player's folder.
    // =============================================================================
    enum class ELocalScreenshotCopy : Uint8
    {
        /** When no store library keeps it (offline, a store without one, the store failed). */
        WithoutLibrary,

        /** Every shot, the library's too. */
        Always,

        /** Never: a shot the library cannot keep is lost. */
        Never
    };

    constexpr const char* ToString(const ELocalScreenshotCopy InCopy) noexcept
    {
        switch (InCopy)
        {
            case ELocalScreenshotCopy::WithoutLibrary: return "WithoutLibrary";
            case ELocalScreenshotCopy::Always:         return "Always";
            case ELocalScreenshotCopy::Never:          return "Never";
        }
        return "Unknown";
    }

    /** A shot the game asks for (ScreenshotSubsystem::TakeScreenshot). */
    struct ScreenshotRequest
    {
        EScreenshotContent Content = EScreenshotContent::WithUI;

        /** Tags over those the listeners gave: a non-empty location and players replace theirs. */
        ScreenshotInfo Info;
    };

    /** What became of a shot. */
    struct ScreenshotResult
    {
        /** False when no frame could be read (no render device, the editor). */
        bool bTaken = false;

        /** The store's library: Ok with Id, Unavailable with no store, Unsupported without a library. */
        EOnlineResult      Library = EOnlineResult::Unavailable;
        OnlineScreenshotId Id;

        /** The PNG written in the player's folder, absolute; empty when none. */
        OpaaxString File;

        Uint32         Width  = 0;
        Uint32         Height = 0;
        ScreenshotInfo Info;
    };

    using FOnScreenshotTaken = TFunction<void(const ScreenshotResult&)>;
}

OPAAX_ENUM_VALUES(Opaax::EScreenshotContent, WithUI, WorldOnly)
OPAAX_ENUM_VALUES(Opaax::ELocalScreenshotCopy, WithoutLibrary, Always, Never)
