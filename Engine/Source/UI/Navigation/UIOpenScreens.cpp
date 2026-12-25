#include "UI/Navigation/UIOpenScreens.h"

#include "Core/Algo/Algo.h"

namespace Opaax
{
    bool UIOpenScreens::Open(UIWidget& InTree)
    {
        if (!IsShown(InTree))
        {
            return false;
        }

        Screen lScreen;
        if (const Screen* const lKnown = Find(InTree))
        {
            lScreen = *lKnown;
        }
        lScreen.Tree  = &InTree;
        lScreen.bOpen = true;

        Algo::RemoveIf(m_Screens, [&InTree](const Screen& InScreen) { return InScreen.Tree.Get() == &InTree; });
        m_Screens.push_back(lScreen);
        return true;
    }

    bool UIOpenScreens::Close(const UIWidget& InTree)
    {
        Screen* const lScreen = Find(InTree);
        if (lScreen == nullptr || !lScreen->bOpen)
        {
            return false;
        }
        lScreen->bOpen = false;
        return true;
    }

    void UIOpenScreens::Update()
    {
        Algo::RemoveIf(m_Screens, [this](const Screen& InScreen)
        {
            const UIWidget* const lTree = InScreen.Tree.Get();
            return lTree == nullptr || lTree->GetCanvas() != &m_Canvas;
        });

        // Hidden is closed: shown again, it waits to be opened.
        for (Screen& lScreen : m_Screens)
        {
            lScreen.bOpen = lScreen.bOpen && IsShown(*lScreen.Tree.Get());
        }
    }

    UIWidget* UIOpenScreens::GetTop() const
    {
        for (auto lIt = m_Screens.rbegin(); lIt != m_Screens.rend(); ++lIt)
        {
            UIWidget* const lTree = lIt->Tree.Get();
            if (lIt->bOpen && lTree != nullptr && IsShown(*lTree))
            {
                return lTree;
            }
        }
        return nullptr;
    }

    void UIOpenScreens::RememberFocus(UIWidget& InWidget)
    {
        const UIWidget* const lTop = GetTop();
        if (lTop != nullptr && InWidget.IsInTreeOf(*lTop))
        {
            Find(*lTop)->Focus = &InWidget;
        }
    }

    UIWidget* UIOpenScreens::GetRememberedFocus(const UIWidget& InTree) const
    {
        const Screen* const lScreen = Find(InTree);
        UIWidget* const     lFocus  = lScreen != nullptr ? lScreen->Focus.Get() : nullptr;
        return lFocus != nullptr && lFocus->IsInTreeOf(InTree) ? lFocus : nullptr;
    }

    const UIOpenScreens::Screen* UIOpenScreens::Find(const UIWidget& InTree) const
    {
        for (const Screen& lScreen : m_Screens)
        {
            if (lScreen.Tree.Get() == &InTree) { return &lScreen; }
        }
        return nullptr;
    }

    UIOpenScreens::Screen* UIOpenScreens::Find(const UIWidget& InTree)
    {
        for (Screen& lScreen : m_Screens)
        {
            if (lScreen.Tree.Get() == &InTree) { return &lScreen; }
        }
        return nullptr;
    }

    bool UIOpenScreens::IsShown(const UIWidget& InTree) const
    {
        return InTree.GetCanvas() == &m_Canvas && InTree.IsShownInTree() && !InTree.IsHidingInTree();
    }
}
