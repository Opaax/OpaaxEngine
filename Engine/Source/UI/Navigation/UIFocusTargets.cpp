#include "UI/Navigation/UIFocusTargets.h"

#include "Core/Algo/Algo.h"
#include "UI/Navigation/UIFocusSearch.h"
#include "UI/UIWidget.h"

namespace Opaax::UIFocusTargets
{
    namespace
    {
        /** InTree's widgets that take the focus now, in draw order. */
        void CollectFocusable(UIWidget& InTree, TDynArray<UIWidget*>& OutWidgets)
        {
            if (InTree.CanTakeFocus())
            {
                OutWidgets.push_back(&InTree);
            }
            for (const TStrongObjectPtr<UIWidget>& lChild : InTree.GetChildren())
            {
                CollectFocusable(*lChild, OutWidgets);
            }
        }

        /** The widget InName names in InScreen, null for no name; a name that is not there is logged. */
        UIWidget* FindNamed(UIWidget& InScreen, const OpaaxString& InName, const char* InField)
        {
            if (InName.IsEmpty())
            {
                return nullptr;
            }

            UIWidget* const lFound = InScreen.FindByName(InName);
            if (lFound == nullptr)
            {
                OPAAX_LOG(LogUINavigation, Warn, "Navigation.{} names '{}', which is not in the screen '{}'", InField,
                          InName.CStr(), InScreen.Name.CStr());
            }
            return lFound;
        }

        UIWidget* FindNearest(UIWidget& InScreen, const UIWidget& InFrom, const EUINavAction InDirection)
        {
            TDynArray<UIWidget*> lWidgets;
            CollectFocusable(InScreen, lWidgets);
            Algo::RemoveIf(lWidgets, [&InFrom](const UIWidget* InWidget) { return InWidget == &InFrom; });

            TDynArray<Bounds2D> lBounds;
            lBounds.reserve(lWidgets.size());
            for (const UIWidget* lWidget : lWidgets)
            {
                lBounds.push_back(lWidget->GetBounds());
            }

            const TOptional<Uint64> lNearest = UIFocusSearch::FindNearest(InFrom.GetBounds(), lBounds, InDirection);
            return lNearest.has_value() ? lWidgets[*lNearest] : nullptr;
        }
    }

    UIWidget& FindFirst(UIWidget& InScreen)
    {
        UIWidget* const lDefault = FindNamed(InScreen, InScreen.Navigation.DefaultFocus, "DefaultFocus");
        if (lDefault != nullptr && lDefault->CanTakeFocus())
        {
            return *lDefault;
        }

        TDynArray<UIWidget*> lWidgets;
        CollectFocusable(InScreen, lWidgets);
        return !lWidgets.empty() ? *lWidgets.front() : InScreen;
    }

    UIWidget* FindNeighbour(UIWidget& InScreen, UIWidget& InFrom, const EUINavAction InDirection)
    {
        // Each widget once: names may lead round through disabled ones.
        TDynArray<const UIWidget*> lPassed;

        UIWidget* lAt = &InFrom;
        while (lAt != nullptr && !Algo::Contains(lPassed, lAt))
        {
            lPassed.push_back(lAt);
            lAt = FindNamed(InScreen, lAt->Navigation.GetNeighbour(InDirection), ToString(InDirection));
            if (lAt == &InFrom)
            {
                return nullptr;
            }
            if (lAt != nullptr && lAt->CanTakeFocus())
            {
                return lAt;
            }
        }
        return FindNearest(InScreen, InFrom, InDirection);
    }

    UIWidget* FindFrom(const UIWidget& InScreen, UIWidget* InWidget)
    {
        if (InWidget == nullptr || !InWidget->IsInTreeOf(InScreen))
        {
            return nullptr;
        }
        for (UIWidget* lNode = InWidget; lNode != InScreen.GetParent(); lNode = lNode->GetParent())
        {
            if (lNode->CanTakeFocus())
            {
                return lNode;
            }
        }
        return nullptr;
    }

    UIWidget* FindBackButton(UIWidget& InScreen)
    {
        UIWidget* const lButton = FindNamed(InScreen, InScreen.Navigation.BackButton, "BackButton");
        return lButton != nullptr && lButton->IsInteractable() && lButton->IsShownInTree() ? lButton : nullptr;
    }
}
