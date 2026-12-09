#pragma once

#include "Core/Log/Logger.h"
#include "Core/String/OpaaxString.hpp"
#include "Resources/Asset/AssetHandle.h"
#include "Editor/Extensions/AssetTypeRegistry.h"   // FAssetActivate
#include "Editor/Panels/IEditorPanel.h"
#include "Editor/Resources/FolderColors.hpp"
#include "Editor/Resources/ResourceScan.h"
#include "Editor/UI/IEditorUIBackend.h"                  // EditorImage

namespace Opaax
{
    OPAAX_LOG_CATEGORY(ResourceBrowserPanel);

    struct ResourceFormatEntry;
    class Texture2D;
}

namespace Opaax::Editor
{
    struct EditorContext;
    struct ResourceMovedEvent;
    struct ResourceSavedEvent;

    // =============================================================================
    // ResourceBrowserPanel — the "Resource Browser": the project's files on disk, in three views
    //   (tiles, tree, list) over one scanned tree. A file browser: nothing is loaded. A file's icon,
    //   label and double-click action come from ResourceTypeRegistry.
    //   Rescanned only on Startup and Refresh (not every frame).
    //   One file or folder is selected at a time: F2 renames it in place, Delete sends it to the trash,
    //   Ctrl+C / X / V / D copy, cut, paste and duplicate (FileOps), and a file or folder dragged on a
    //   folder moves there. Only the project's assets change; the engine's and the editor's content is
    //   read-only (it can be copied into the project).
    // =============================================================================
    class ResourceBrowserPanel final : public IEditorPanel
    {
        // =============================================================================
        // Statics
        // =============================================================================
    public:
        OPAAX_EDITOR_PANEL_NAME(Resource Browser);
        
        // =============================================================================
        // Ctor - Dtor
        // =============================================================================
    public:
        explicit ResourceBrowserPanel(EditorContext& InContext);
        ~ResourceBrowserPanel() override;

        // =============================================================================
        // Copy delete
        // =============================================================================
    public:
        ResourceBrowserPanel(const ResourceBrowserPanel&)            = delete;
        ResourceBrowserPanel& operator=(const ResourceBrowserPanel&) = delete;

        // =============================================================================
        // Types
        // =============================================================================
    private:
        /** Tiles = grid (default), Tree = folder outline, List = flat. */
        enum class EBrowserView : Uint8 { Tiles, Tree, List };

        /** How one asset class looks, built once at Startup from AssetTypes(). */
        struct AssetChrome
        {
            OpaaxString             Label;
            OpaaxString             Glyph;
            TAssetHandle<Texture2D> Icon;

            /** What a double-click does; empty opens the asset's window. */
            FAssetActivate          Activate;
        };

        /** What a key, a menu entry or a drop asked for; run after the draw, as it rescans the lists drawn. */
        enum class EFileAction : Uint8 { None, Duplicate, Move, CopyInto, Delete, Copy, Cut, Paste, NewFolder };

        struct PendingFileAction
        {
            EFileAction Action = EFileAction::None;
            OpaaxString AbsPath;   // the file or folder acted on
            OpaaxString Target;    // Move: its new path; CopyInto, Paste and NewFolder: the folder
        };

        /** One file: an asset (its resource format, its class's look), or neither for any other file. */
        struct FileType
        {
            const ResourceFormatEntry* Format = nullptr;
            const AssetChrome*         Asset  = nullptr;
        };

        // =============================================================================
        // Functions
        // =============================================================================
    private:
        /** Rescans every root and logs the result per root. */
        void Refresh();

        void DrawToolbar();
        void DrawBreadcrumb();
        void DrawTiles();
        void DrawTree();
        void DrawList();

        void DrawFolderNode(const ResourceFolder& InFolder, const ResourceRoot& InRoot, bool bIsRoot);
        void DrawListFolder(const ResourceFolder& InFolder, const ResourceRoot& InRoot, Uint64& InOutRowCount);
        void DrawFolderTile(const OpaaxString& InName, const OpaaxString& InAbsPath, bool& bOutEnter);
        void DrawFileTile(const ResourceFile& InFile, const ResourceRoot& InRoot);
        void DrawFileRow(const ResourceFile& InFile, const ResourceRoot& InRoot, const char* InDisplayName);

        /**
         * Selection, tooltip and double-click for the last submitted item (tree row or tile).
         */
        void ApplyFileBehavior(const ResourceFile& InFile, const ResourceRoot& InRoot, bool bClicked);

        /** @return The file's display path, "<Root>/<RelPath>" */
        OpaaxString FullPathOf(const ResourceFile& InFile, const ResourceRoot& InRoot) const;

        /**
         * Resolves a file: the engine gives the resource type of its extension, the editor gives how the
         * type looks. Either may be missing.
         */
        FileType FindType(const ResourceFile& InFile) const;

        /**
         * What an asset file holds, for its drag payload: its class then each parent, by name id (read at
         * scan time).
         * @return Empty for other files, and for a class no module registered
         */
        TDynArray<Uint32> KindsOf(const ResourceFile& InFile) const;

        /** @return The chrome's label, else the format's label, else "Unknown type" */
        static const char* LabelOf(const FileType& InType);

        /** @return The type's fallback text, else the unknown-type glyph (used when there is no icon image) */
        static const char* GlyphOf(const FileType& InType);

        /** Builds each asset class's look once, at Startup, its icon loaded. */
        void LoadTypeIcons();

        /**
         * New Folder, then the New Asset menu: the classes an asset can be made of, by category. Picking
         * one writes a new asset in InFolderAbsPath and opens it.
         */
        void DrawNewAssetMenu(const OpaaxString& InFolderAbsPath);

        /** A document wrote a file: rescans when it is one the browser does not list yet. */
        void HandleResourceSaved(const ResourceSavedEvent& InEvent);

        /** @return True if the scanned roots list InAbsPath */
        bool IsListed(const OpaaxString& InAbsPath) const;

        /** A file or folder moved or went to the trash: rescans, and the selection and the shown folder follow. */
        void HandleResourceMoved(const ResourceMovedEvent& InEvent);

        // ---- Selection and file actions ------------------------------------------------------

        void Select(const OpaaxString& InAbsPath, bool bInFolder);

        /** True when InAbsPath may be renamed, moved or deleted: in the project's assets, not their root. */
        bool IsEditable(const OpaaxString& InAbsPath) const;

        /** Where Paste and New Asset go: the folder shown (Tiles), else the selected folder or file's folder. */
        OpaaxString TargetFolder() const;

        /** An item's folder, absolute (a root's own folder for its tree). */
        static OpaaxString FolderAbsOf(const ResourceFolder& InFolder, const ResourceRoot& InRoot);

        /** F2, Delete and Ctrl+C / X / V / D while the panel has focus and no text field has the keyboard. */
        void HandleKeys();

        /** Opens the text field on the selected item: a file's name without its extension, a folder's whole. */
        void BeginRename();

        /**
         * The text field of a rename, in place of InAbsPath's label, InWidth wide. Red, with the reason,
         * while the name is refused or taken. Enter or a click away renames, Escape cancels.
         */
        void DrawRenameField(const OpaaxString& InAbsPath, float InWidth);

        /** True when InAbsPath shows the rename field this frame. */
        bool IsRenaming(const OpaaxString& InAbsPath) const { return !m_RenamingAbs.IsEmpty() && m_RenamingAbs == InAbsPath; }

        /** Rename, Duplicate, Copy, Cut, Paste, Delete for the item InAbsPath (greyed where they do not apply). */
        void DrawItemMenuEntries(const OpaaxString& InAbsPath, bool bInFolder);

        /** A dragged file or folder dropped on the last item, the folder InFolderAbs: moved there (copied from read-only content). */
        void AcceptMoveDrop(const OpaaxString& InFolderAbs);

        /** The last item becomes a drag source carrying the folder InAbsPath. */
        void BeginFolderDrag(const OpaaxString& InAbsPath, const OpaaxString& InName);

        /** False, with a warning naming InVerb, while the editor plays: files change only in Edit. */
        bool CanChangeFiles(const char* InVerb) const;

        /** Runs m_Pending through the file commands. */
        void RunPendingAction();

        // ---- Folder colours ------------------------------------------------------------------

        /** <Project>/Editor/Configs/FolderColors.json; empty without an edited project. */
        OpaaxString FolderColorsFile() const;

        /** Reads the colours (at startup, and after a move rewrote the file). */
        void LoadFolderColors();

        /** The colour of the folder InAbsPath, packed for ImGui; 0 when it has none. */
        Uint32 FolderTintOf(const OpaaxString& InAbsPath) const;

        /** Gives InAbsPath a colour, or takes it away (bInClear), and writes the file. */
        void SetFolderColor(const OpaaxString& InAbsPath, Uint32 InRgb, bool bInClear);

        /** The Colour submenu of a project folder: the presets, then Clear. */
        void DrawFolderColorMenu(const OpaaxString& InAbsPath);

        /**
         * The type's icon image.
         * @return An invalid image if the type has none, there is no editor space, or the file is missing
         *   (the glyph is drawn instead)
         */
        EditorImage IconOf(const FileType& InType) const;

        /**
         * What a tile shows: the file's own image if already loaded, else its type's icon. Never loads.
         */
        EditorImage TileImageOf(const ResourceFile& InFile, const FileType& InType) const;

        /**
         * An icon path made absolute: the project's editor space first, then the editor's own
         * (so a game can override an icon).
         * @return Empty without an editor space
         */
        OpaaxString ResolveIconPath(const OpaaxString& InIconRel) const;

        /** The image at InAbsPath, loaded and kept. Empty for an empty path. */
        TAssetHandle<Texture2D> LoadIcon(const OpaaxString& InAbsPath) const;

        bool MatchesFilter(const ResourceFile& InFile) const;

        /** @return True if this folder or anything under it has a file passing the filter */
        bool FolderHasMatch(const ResourceFolder& InFolder) const;

        /**
         * The folder m_TilePath names, truncating the path at the first missing segment.
         * @return nullptr at Home (the roots are the tiles)
         */
        const ResourceFolder* ResolveTileFolder();

        /** @return The root m_TilePath[0] names, or nullptr */
        const ResourceRoot* ResolveTileRoot() const;

        // =============================================================================
        // Override
        // =============================================================================
    public:
        //~Begin IEditorPanel interface
        /** Builds the root list, then scans. */
        void            Startup()               override;

        /** Nothing the world render depends on. */
        void            OnPreRender()           override {}

        /** Toolbar and breadcrumb pinned, content scrolling below. */
        void            DrawContents()          override;

        /** Releases the icon claims (the ResourceManager and GL context are still alive). */
        void            Shutdown()              override;

        PanelWindowStyle GetWindowStyle() const override { return { { 520.f, 320.f } }; }
        //~End IEditorPanel interface

        // =============================================================================
        // Members
        // =============================================================================
    private:
        EditorContext& m_Context;

        // Project and Editor roots.
        TDynArray<ResourceRoot> m_Roots;

        EBrowserView            m_View = EBrowserView::Tiles;

        // Tiles navigation: [] = Home (the roots), ["Project"], ["Project","Waves"], ...
        TDynArray<OpaaxString>  m_TilePath;

        OpaaxString             m_Filter;

        // The selected file or folder, absolute (the browser's own, not EditorSelection).
        OpaaxString             m_SelectedAbs;
        bool                    m_bSelectedFolder = false;

        // The F2 text field, on the item m_RenamingAbs names (empty: none).
        OpaaxString             m_RenamingAbs;
        bool                    m_bRenamingFolder = false;
        char                    m_RenameBuffer[256] = {};
        bool                    m_bRenameFocus  = false;   // focus the field on its first frame
        bool                    m_bRenameActive = false;   // the field has had the keyboard
        Uint32                  m_RenameFrames  = 0;       // frames drawn without ever getting it

        PendingFileAction       m_Pending;

        // The project's folder colours, by asset path (FolderColors.json).
        TDynArray<FolderColors::Entry> m_FolderColors;

        // An asset class's name id -> its look. Built once at Startup.
        TUnorderedMap<Uint32, AssetChrome> m_AssetChrome;
    };
}
