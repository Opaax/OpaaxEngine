#pragma once

#include <nlohmann/json.hpp>

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringID.hpp"
#include "Editor/EditorUICanvasDocument.h"   // UIWidgetPath

namespace Opaax::Editor
{
    struct EditorContext;

    // =============================================================================
    // UICanvasOps — the UI canvas editor's actions. Each changes the open document and records an
    //   undo step holding the whole tree before and after. A gesture takes the text before, changes
    //   the tree, then records with the text after. Paths start at the file's root (the empty path);
    //   the root is edited like any widget but has no siblings: it is not moved, duplicated or
    //   reparented, and what goes to the top level goes under it. Removing it empties the canvas;
    //   then the next widget added or pasted becomes the root.
    // =============================================================================
    namespace UICanvasOps
    {
        /** The current tree as text (taken before a gesture starts). */
        OpaaxString Snapshot(EditorContext& InContext);

        /**
         * Adds a widget of type InType under InParent (the empty path: under the root; on an empty canvas,
         * the widget becomes the root).
         * @return The new widget's path. None when nothing is open or the type is not registered
         */
        TOptional<UIWidgetPath> AddWidget(EditorContext& InContext, OpaaxStringID InType, const UIWidgetPath& InParent);

        /** Removes the widget at InPath and its subtree. The root leaves the canvas empty. */
        bool RemoveWidget(EditorContext& InContext, const UIWidgetPath& InPath);

        /**
         * Moves the widget at InPath under InNewParent. The root, and a move into its own subtree, are refused.
         */
        bool ReparentWidget(EditorContext& InContext, const UIWidgetPath& InPath, const UIWidgetPath& InNewParent);

        /**
         * Moves the widget at InPath by InDelta places among its siblings (clamped). Sibling order is draw
         * order. The root is refused.
         */
        bool MoveWidget(EditorContext& InContext, const UIWidgetPath& InPath, Int32 InDelta);

        /**
         * Copies the widget at InPath, placed right after it, named "<Name> (1)". The root is refused.
         * @return Its path, none on failure
         */
        TOptional<UIWidgetPath> DuplicateWidget(EditorContext& InContext, const UIWidgetPath& InPath);

        /** The widget at InPath as text (for the clipboard), the root included. Empty when there is none. */
        OpaaxString CopyWidget(EditorContext& InContext, const UIWidgetPath& InPath);

        /** Pastes a subtree from text under InParent. @return Its path, none when the text is not a widget */
        TOptional<UIWidgetPath> PasteWidget(EditorContext& InContext, const OpaaxString& InText, const UIWidgetPath& InParent);

        // A widget's modifiers, by index in its list (UIModifier.h). One undo step each.

        /**
         * Adds a modifier of class InType at the end of the list of the widget at InPath.
         * @return Its index, or -1 when nothing is open, the widget is gone or the class is not a modifier
         */
        Int32 AddModifier(EditorContext& InContext, const UIWidgetPath& InPath, OpaaxStringID InType);

        /** Removes the widget's modifier at InIndex. */
        bool RemoveModifier(EditorContext& InContext, const UIWidgetPath& InPath, Uint32 InIndex);

        /** Moves the widget's modifier at InIndex by InDelta places (clamped). List order is pose order. */
        bool MoveModifier(EditorContext& InContext, const UIWidgetPath& InPath, Uint32 InIndex, Int32 InDelta);

        /**
         * Merges InValues into the widget's own fields (a button's Style, an image's Brush), as one undo step.
         * @param OutError Why nothing changed (no such widget, a value of the wrong type)
         */
        bool SetWidget(EditorContext& InContext, const UIWidgetPath& InPath, const nlohmann::json& InValues,
                       OpaaxString* OutError = nullptr);

        /**
         * Merges InValues into the fields of the widget's modifier at InIndex, as one undo step.
         * @param OutError Why nothing changed (no such modifier, a value of the wrong type)
         */
        bool SetModifier(EditorContext& InContext, const UIWidgetPath& InPath, Uint32 InIndex,
                         const nlohmann::json& InValues, OpaaxString* OutError = nullptr);

        // The selection and the editor's clipboard: what the panel's chords and its automation run.

        /** Puts the selected widget and its subtree on the clipboard. @return False when nothing is selected */
        bool CopySelected(EditorContext& InContext);

        /** Copies the selected widget, then removes it (one undo step, the removal). */
        bool CutSelected(EditorContext& InContext);

        /**
         * Pastes the clipboard's widget under the selection (the root when none) and selects it. Takes
         * the editor's copy, or a bare widget node (a copy made before the clipboard had kinds).
         * @param OutError Why nothing was pasted
         */
        TOptional<UIWidgetPath> PasteFromClipboard(EditorContext& InContext, OpaaxString* OutError = nullptr);

        /** Duplicates the selected widget beside it and selects the copy. The root is refused. */
        TOptional<UIWidgetPath> DuplicateSelected(EditorContext& InContext);

        /**
         * Closes an in-place property edit (the panel's DrawProperties).
         * @param InBefore The whole tree when the edit started (Snapshot)
         * @return True if a step was recorded, false if nothing changed
         */
        bool CommitEdit(EditorContext& InContext, const OpaaxString& InBefore, const char* InLabel);

        /** Writes the open canvas to its file, updates the dirty baseline, and reloads the resource. */
        bool Save(EditorContext& InContext);

        /**
         * Closes the open canvas, so its file is free (to delete, to move). Unsaved changes are asked about
         * first ("Close it and lose them?"), unless bInDiscard.
         * @return True when nothing is open any more; false when the user kept it
         */
        bool Close(EditorContext& InContext, bool bInDiscard = false);
    }
}
