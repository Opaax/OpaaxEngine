// Suite: CursorPolicy — when the game's cursor shows, from Cursor.config: hidden while the game alone
// takes the input, shown by a move, hidden again when still or on a key; kept in a borderless or
// fullscreen window while it has the focus.
#include <doctest.h>

#include "../Platform/FakeWindow.h"

#include "UI/Cursor/CursorConfigData.h"
#include "UI/Cursor/CursorController.h"
#include "UI/Cursor/CursorPolicy.h"

using namespace Opaax;

namespace
{
    constexpr EUIInputMode GAME = EUIInputMode::GameOnly;

    bool Visible(const CursorConfigData& InConfig, const EUIInputMode InMode, const bool bInMoved,
                 const bool bInKey, const float InIdle, const bool bInShownByMove, const bool bInGamepad = false)
    {
        return CursorPolicy::IsVisible(InConfig, InMode, bInMoved, bInKey, InIdle, bInShownByMove, bInGamepad);
    }
}

TEST_CASE("CursorPolicy: shown whenever the UI takes the pointer")
{
    const CursorConfigData lConfig;
    CHECK(Visible(lConfig, EUIInputMode::GameAndUI, false, false, 100.f, false));
    CHECK(Visible(lConfig, EUIInputMode::UIOnly, false, true, 100.f, false));
}

TEST_CASE("CursorPolicy: hidden while the game alone takes the input, shown on a move")
{
    const CursorConfigData lConfig;
    CHECK_FALSE(Visible(lConfig, GAME, false, false, 0.f, false));
    CHECK(Visible(lConfig, GAME, true, false, 0.f, false));

    // Shown by a move: stays while the mouse is still for less than the idle time.
    CHECK(Visible(lConfig, GAME, false, false, lConfig.HideAfterIdle * 0.5f, true));
}

TEST_CASE("CursorPolicy: hidden again after the idle time, or on a key press")
{
    const CursorConfigData lConfig;
    CHECK_FALSE(Visible(lConfig, GAME, false, false, lConfig.HideAfterIdle, true));
    CHECK_FALSE(Visible(lConfig, GAME, false, true, 0.f, true));

    // A move in the same frame as a key wins: the player is using the mouse.
    CHECK(Visible(lConfig, GAME, true, true, 0.f, true));
}

TEST_CASE("CursorPolicy: each part can be turned off")
{
    CursorConfigData lNeverHidden;
    lNeverHidden.bHideInGame = false;
    CHECK(Visible(lNeverHidden, GAME, false, false, 100.f, false));

    CursorConfigData lNoShowOnMove;
    lNoShowOnMove.bShowOnMove = false;
    CHECK_FALSE(Visible(lNoShowOnMove, GAME, true, false, 0.f, false));

    CursorConfigData lNoIdle;
    lNoIdle.HideAfterIdle = 0.f;   // never hidden for being still
    CHECK(Visible(lNoIdle, GAME, false, false, 1000.f, true));

    CursorConfigData lNoKey;
    lNoKey.bHideOnKey = false;
    CHECK(Visible(lNoKey, GAME, false, true, 0.f, true));
}

TEST_CASE("CursorPolicy: hidden while a gamepad is used, menus included, unless turned off")
{
    CursorConfigData lConfig;
    CHECK_FALSE(Visible(lConfig, EUIInputMode::UIOnly, false, false, 0.f, false, true));
    CHECK_FALSE(Visible(lConfig, EUIInputMode::GameAndUI, true, false, 0.f, false, true));
    CHECK_FALSE(Visible(lConfig, GAME, true, false, 0.f, true, true));

    lConfig.bHideOnGamepad = false;
    CHECK(Visible(lConfig, EUIInputMode::UIOnly, false, false, 0.f, false, true));
}

TEST_CASE("CursorPolicy: the defaults")
{
    const CursorConfigData lConfig;
    CHECK(lConfig.bHideOnGamepad);
    CHECK(lConfig.bHideInGame);
    CHECK(lConfig.bShowOnMove);
    CHECK(lConfig.HideAfterIdle == doctest::Approx(2.f));
    CHECK(lConfig.bHideOnKey);
}

// =============================================================================
// Kept in the window
// =============================================================================
TEST_CASE("CursorPolicy: confined in borderless and fullscreen, never in a plain window")
{
    const CursorConfigData lConfig;
    CHECK(CursorPolicy::IsConfined(lConfig, EWindowMode::Borderless, true));
    CHECK(CursorPolicy::IsConfined(lConfig, EWindowMode::Fullscreen, true));
    CHECK_FALSE(CursorPolicy::IsConfined(lConfig, EWindowMode::Windowed, true));

    CursorConfigData lOff;
    lOff.bConfineInFullscreen = false;
    CHECK_FALSE(CursorPolicy::IsConfined(lOff, EWindowMode::Borderless, true));
}

TEST_CASE("CursorPolicy: freed when the window loses the focus, confined again on its return")
{
    const CursorConfigData lConfig;
    Tests::FakeWindow      lWindow;
    lWindow.Mode = EWindowMode::Borderless;

    CursorController lController;
    lController.Attach(&lWindow, true);

    const auto Frame = [&]()
    {
        CursorWish lWish;
        lWish.bConfined = CursorPolicy::IsConfined(lConfig, lWindow.GetWindowMode(), lWindow.IsFocused());
        lController.Apply(lWish, 1080.f);
    };

    Frame();
    CHECK(lWindow.bConfined);

    lWindow.bFocused = false;   // another program in front
    Frame();
    CHECK_FALSE(lWindow.bConfined);

    lWindow.bFocused = true;
    Frame();
    CHECK(lWindow.bConfined);
    CHECK(lWindow.ConfinedCalls == 3);

    // The player picks a plain window in the settings.
    lWindow.Mode = EWindowMode::Windowed;
    Frame();
    CHECK_FALSE(lWindow.bConfined);
}