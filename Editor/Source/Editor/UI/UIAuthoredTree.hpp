#pragma once

#include "Core/Algo/Algo.h"
#include "Core/OpaaxTypes.h"
#include "UI/UIWidget.h"

namespace Opaax::Editor
{
    /**
     * A widget's position as child indices from the file's root: {0, 2} is the root's first child's
     * third child; the empty path is the root itself. Used instead of pointers because an undo
     * replaces the whole tree.
     */
    using UIWidgetPath = TDynArray<Uint32>;

    // =============================================================================
    // UIAuthoredTree — a canvas file open in the editor. The file's root is one widget like the
    //   others (a row prefab's root is the row). It is mounted as the only child of a screen-sized
    //   environment (the preview canvas's own root), as the game mounts it; the environment is not
    //   in the file and no path reaches it. The root has no siblings: it is not moved, duplicated or
    //   reparented, and nothing goes beside it. Removing it empties the canvas (as deleting a Godot
    //   scene's root does); the next widget added becomes the root.
    // =============================================================================
    namespace UIAuthoredTree
    {
        /** Removes everything mounted in InEnvironment. */
        inline void Clear(UIWidget& InEnvironment)
        {
            while (!InEnvironment.GetChildren().empty())
            {
                InEnvironment.RemoveChild(*InEnvironment.GetChildren().front());
            }
        }

        /** Mounts InFileRoot as InEnvironment's only child; null leaves it empty. @return The root, or null */
        inline UIWidget* Mount(UIWidget& InEnvironment, TStrongObjectPtr<UIWidget> InFileRoot)
        {
            Clear(InEnvironment);
            return InFileRoot ? InEnvironment.AddChild(Move(InFileRoot)) : nullptr;
        }

        /** The file's root, or null when nothing is mounted. */
        inline UIWidget* FileRoot(UIWidget& InEnvironment)
        {
            return InEnvironment.GetChildren().empty() ? nullptr : InEnvironment.GetChildren().front().Get();
        }

        inline const UIWidget* FileRoot(const UIWidget& InEnvironment)
        {
            return InEnvironment.GetChildren().empty() ? nullptr : InEnvironment.GetChildren().front().Get();
        }

        /** The widget at InPath under InRoot, or null if it names nothing. */
        inline const UIWidget* Resolve(const UIWidget& InRoot, const UIWidgetPath& InPath)
        {
            const UIWidget* lNode = &InRoot;

            for (const Uint32 lIndex : InPath)
            {
                if (lIndex >= lNode->GetChildren().size())
                {
                    return nullptr;   // no longer there
                }
                lNode = lNode->GetChildren()[lIndex].Get();
            }
            return lNode;
        }

        inline UIWidget* Resolve(UIWidget& InRoot, const UIWidgetPath& InPath)
        {
            return const_cast<UIWidget*>(Resolve(static_cast<const UIWidget&>(InRoot), InPath));
        }

        /** InWidget's path from InRoot; none when InWidget is not in InRoot's subtree. */
        inline TOptional<UIWidgetPath> PathOf(const UIWidget& InRoot, const UIWidget& InWidget)
        {
            UIWidgetPath lPath;

            const UIWidget* lNode = &InWidget;
            for (; lNode != &InRoot; lNode = lNode->GetParent())
            {
                const UIWidget* const lParent = lNode->GetParent();
                if (lParent == nullptr)
                {
                    return {};   // reached the top without meeting InRoot
                }

                const TDynArray<TStrongObjectPtr<UIWidget>>& lSiblings = lParent->GetChildren();
                for (Uint32 lIndex = 0; lIndex < lSiblings.size(); ++lIndex)
                {
                    if (lSiblings[lIndex].Get() == lNode)
                    {
                        lPath.emplace_back(lIndex);
                        break;
                    }
                }
            }

            // Built leaf to root; a path reads root to leaf.
            Algo::Reverse(lPath);
            return lPath;
        }

        /** Deepest visible widget of InNode's subtree containing InPoint, last child first; null if none. */
        inline const UIWidget* DeepestAt(const UIWidget& InNode, const Vector2F& InPoint)
        {
            if (!InNode.bVisible)
            {
                return nullptr;
            }

            const TDynArray<TStrongObjectPtr<UIWidget>>& lChildren = InNode.GetChildren();
            for (auto lIt = lChildren.rbegin(); lIt != lChildren.rend(); ++lIt)
            {
                if (const UIWidget* lHit = DeepestAt(**lIt, InPoint))
                {
                    return lHit;
                }
            }

            return InNode.GetBounds().Contains(InPoint) ? &InNode : nullptr;
        }

        /**
         * The widget a click at InPoint selects: the deepest visible one, last drawn first, the root
         * included. Ignores bHitTestable (panels and masks must be selectable). None outside the root.
         */
        inline TOptional<UIWidgetPath> PickAt(const UIWidget& InRoot, const Vector2F& InPoint)
        {
            const UIWidget* const lHit = DeepestAt(InRoot, InPoint);
            return lHit != nullptr ? PathOf(InRoot, *lHit) : TOptional<UIWidgetPath>{};
        }

        // =============================================================================
        // Rules
        // =============================================================================

        /** Whether InPath names the file's root. */
        inline bool IsRoot(const UIWidgetPath& InPath) { return InPath.empty(); }

        /** Whether InMaybeAncestor is InPath or one of its ancestors. */
        inline bool IsInside(const UIWidgetPath& InPath, const UIWidgetPath& InMaybeAncestor)
        {
            if (InMaybeAncestor.size() > InPath.size()) { return false; }

            for (Uint64 lIndex = 0; lIndex < InMaybeAncestor.size(); ++lIndex)
            {
                if (InPath[lIndex] != InMaybeAncestor[lIndex]) { return false; }
            }
            return true;
        }

        /**
         * Whether the widget at InPath may be moved among its siblings, duplicated beside itself or
         * reparented: not the root, which has none. Any widget may be removed, the root included.
         */
        inline bool CanMove(const UIWidgetPath& InPath) { return !IsRoot(InPath); }

        /** Whether the widget at InPath may move under InNewParent: not the root, not into itself. */
        inline bool CanReparent(const UIWidgetPath& InPath, const UIWidgetPath& InNewParent)
        {
            return CanMove(InPath) && !IsInside(InNewParent, InPath);
        }
    }
}
