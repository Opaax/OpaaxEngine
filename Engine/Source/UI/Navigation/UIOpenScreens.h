#pragma once

#include "Core/OpaaxTypes.h"
#include "Object/ObjectPtr.h"
#include "UI/UIWidget.h"

namespace Opaax
{
    class UICanvas;

    // =============================================================================
    // UIOpenScreens — the menus opened for the keys and a gamepad on one canvas, the last one on top, and
    //   the widget each had focused. A menu that hides is closed; it is remembered while its tree lives in
    //   the canvas, so opened again it finds its focus. It moves no focus: UICanvas does.
    // =============================================================================
    class UIOpenScreens
    {
    public:
        explicit UIOpenScreens(const UICanvas& InCanvas) noexcept : m_Canvas(InCanvas) {}

        UIOpenScreens(const UIOpenScreens&)            = delete;
        UIOpenScreens& operator=(const UIOpenScreens&) = delete;

        /** Puts InTree on top. @return False when it does not show in the canvas: nothing changes */
        bool Open(UIWidget& InTree);

        /** InTree is no longer a menu to play, though it may still show. @return False when it was not open */
        bool Close(const UIWidget& InTree);

        /** Closes the menus that hid, and forgets those whose tree is gone from the canvas. */
        void Update();

        /** Forgets every menu. */
        void Clear() { m_Screens.clear(); }

        /** The menu opened last that still shows, or null. */
        UIWidget* GetTop() const;

        /** InWidget is what GetTop focuses when it is played again. Nothing for a widget outside it. */
        void RememberFocus(UIWidget& InWidget);

        /** The widget InTree had focused, or null when it had none, or when that one left it. */
        UIWidget* GetRememberedFocus(const UIWidget& InTree) const;

    private:
        struct Screen
        {
            TWeakObjectPtr<UIWidget> Tree;
            TWeakObjectPtr<UIWidget> Focus;
            bool                     bOpen = false;
        };

        const Screen* Find(const UIWidget& InTree) const;
        Screen*       Find(const UIWidget& InTree);

        /** In the canvas, shown and not hiding. */
        bool IsShown(const UIWidget& InTree) const;

        const UICanvas&   m_Canvas;
        TDynArray<Screen> m_Screens;
    };
}
