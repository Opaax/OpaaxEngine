#pragma once

#include "Core/Log/Logger.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "UI/UIAudioPlayer.h"
#include "UI/UICanvas.h"
#include "Editor/UI/UIAuthoredTree.hpp"   // UIWidgetPath

namespace Opaax
{
    class UIWidget;
    class ObjectClassRegistry;
}

namespace Opaax::Editor
{
    inline constexpr LogCategory LogEditorUICanvasDocument{"EditorUICanvasDocument"};

    // =============================================================================
    // EditorUICanvasDocument — the open .opaaxui, its canvas, the selection, and whether it changed
    //   since the last save. Owns a real UICanvas: the panel previews it by rendering it. The file's
    //   root is mounted under the canvas's own root, as the game mounts it (UIAuthoredTree); paths
    //   start at the file's root, and the canvas's own root is not in the file.
    // =============================================================================
    class EditorUICanvasDocument
    {
        // =============================================================================
        // Ctor
        // =============================================================================
    public:
        /** Its canvas is not ticked: tweens that play on show do not start in the editor. */
        EditorUICanvasDocument() { m_Canvas.SetTicked(false); }

        EditorUICanvasDocument(const EditorUICanvasDocument&)            = delete;
        EditorUICanvasDocument& operator=(const EditorUICanvasDocument&) = delete;

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        /** Reads InAbsPath and makes it the open document. On failure the previous one stays open. */
        bool Open(const OpaaxString& InAbsPath, const ObjectClassRegistry& InClasses);

        /** Closes the document. Discards unsaved edits (the caller asks first). */
        void Close();

        /** Takes the current tree as the new baseline. Called after a successful Save. */
        void MarkSaved();

        /** Replaces the whole tree from text (used by undo). */
        bool RestoreFrom(const OpaaxString& InText, const ObjectClassRegistry& InClasses);

        // =============================================================================
        // Preview play — the canvas runs as in the game: ticked, its Show tweens played, the pointer
        // routed to it. Nothing saved changes; stopping puts everything back at rest.
        // =============================================================================
    public:
        bool IsPreviewPlaying() const noexcept { return m_bPreviewPlaying; }

        /**
         * On: the canvas is ticked, shown and heard. Off: UICanvas::ResetRuntime, then not ticked, and the
         * sounds it loaded are let go (they would otherwise outlive the engine's resources at exit).
         */
        void SetPreviewPlaying(bool bInPlaying);

        /** The sound files the playing preview keeps loaded; 0 when it is stopped. */
        Uint64 GetHeldSoundCount() const noexcept { return m_Audio ? m_Audio->GetHeldClipCount() : 0; }

        // =============================================================================
        // Get
        // =============================================================================
    public:
        bool               IsOpen()  const noexcept { return !m_AbsPath.IsEmpty(); }
        const OpaaxString& AbsPath() const noexcept { return m_AbsPath; }

        /** The file name, for the panel title ("Hud.opaaxui"). Empty when none is open. */
        OpaaxString FileName() const;

        UICanvas&       GetCanvas()       noexcept { return m_Canvas; }
        const UICanvas& GetCanvas() const noexcept { return m_Canvas; }

        /** The file's root, the top of the edited tree. Null when nothing is open or the canvas is empty. */
        UIWidget*       FileRoot()       { return UIAuthoredTree::FileRoot(m_Canvas.Root()); }
        const UIWidget* FileRoot() const { return UIAuthoredTree::FileRoot(m_Canvas.Root()); }

        /** The tree as it would be written (compared by IsDirty, carried by undo steps). */
        OpaaxString Serialize() const;

        /** Whether the tree differs from what was last written. Recomputed each time. */
        bool IsDirty() const;

        /** Makes InRoot the file's root, in place of any (an empty canvas's first widget). @return It */
        UIWidget* SetFileRoot(TStrongObjectPtr<UIWidget> InRoot);

        /** Removes the file's root and its tree: the canvas is empty. */
        void ClearFileRoot() { UIAuthoredTree::Clear(m_Canvas.Root()); }

        // =============================================================================
        // Selection — a path, so a rebuilt tree cannot leave it dangling. The empty path is the file's
        // root; nothing selected has no path.
        // =============================================================================
    public:
        const TOptional<UIWidgetPath>& Selection() const noexcept { return m_Selected; }
        bool HasSelection() const noexcept { return m_Selected.has_value(); }
        bool IsSelected(const UIWidgetPath& InPath) const { return m_Selected.has_value() && *m_Selected == InPath; }
        /** Selects InPath; none clears the selection. */
        void Select(TOptional<UIWidgetPath> InPath) { m_Selected = Move(InPath); }
        void ClearSelection() { m_Selected.reset(); }

        /** The selected widget, or null when nothing is selected or the path names nothing. */
        UIWidget*       SelectedWidget();
        const UIWidget* SelectedWidget() const;

        /** The widget at InPath from the file's root, or null. The empty path is the root. */
        UIWidget*       Resolve(const UIWidgetPath& InPath);
        const UIWidget* Resolve(const UIWidgetPath& InPath) const;

        /** InWidget's path from the file's root; none for a widget outside the file (the canvas's root). */
        TOptional<UIWidgetPath> PathOf(const UIWidget& InWidget) const;

        /**
         * The widget a click at InCanvasPoint selects: the deepest visible one, last drawn first, the
         * file's root included. Unlike HitTest, ignores bHitTestable (panels and masks must be
         * selectable). None outside the file's root.
         */
        TOptional<UIWidgetPath> PickAt(const Vector2F& InCanvasPoint) const;

        // =============================================================================
        // Members
        // =============================================================================
    private:
        OpaaxString  m_AbsPath;
        UICanvas     m_Canvas;
        /** The preview's sounds (UI bus), made while it plays; silent without an audio device. */
        TUniquePtr<UIAudioPlayer> m_Audio;
        TOptional<UIWidgetPath> m_Selected;

        /** The serialized text at the last Open/Save (what IsDirty compares against). */
        OpaaxString m_Baseline;

        bool m_bPreviewPlaying = false;
    };
}
