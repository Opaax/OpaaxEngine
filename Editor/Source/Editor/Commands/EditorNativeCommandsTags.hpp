#pragma once

#include "Core/Tag/OpaaxTag.h"

namespace Opaax::Editor::Tags
{
    // The editor's own command tags. inline: a namespace-scope const would give every TU its own copy.

    //Miscs
    inline const OpaaxTag EDITOR_COMMAND_QUIT = OpaaxTag("Editor.Command.Quit");

    // Export
    inline const OpaaxTag EDITOR_COMMAND_EXPORT_GAME = OpaaxTag("Editor.Command.ExportGame");

    // Saves — the folder of the player's save slots, shown in the system's file browser.
    inline const OpaaxTag EDITOR_COMMAND_OPEN_SAVE_FOLDER = OpaaxTag("Editor.Command.OpenSaveFolder");
    inline const OpaaxTag EDITOR_COMMAND_READ_SAVE_FILE   = OpaaxTag("Editor.Command.ReadSaveFile");

    //Window — the title bar buttons. Close is EDITOR_COMMAND_QUIT (the X and File/Exit are the same).
    inline const OpaaxTag EDITOR_COMMAND_MINIMIZE_WINDOW        = OpaaxTag("Editor.Command.MinimizeWindow");
    inline const OpaaxTag EDITOR_COMMAND_TOGGLE_MAXIMIZE_WINDOW = OpaaxTag("Editor.Command.ToggleMaximizeWindow");

    //Panels — one tag for every panel; the panel is the PanelIdParams payload.
    inline const OpaaxTag EDITOR_COMMAND_TOGGLE_PANEL = OpaaxTag("Editor.Command.TogglePanel");

    //Play in editor
    inline const OpaaxTag EDITOR_COMMAND_PLAY         = OpaaxTag("Editor.Command.Play");
    inline const OpaaxTag EDITOR_COMMAND_TOGGLE_PAUSE = OpaaxTag("Editor.Command.TogglePause");
    inline const OpaaxTag EDITOR_COMMAND_STEP         = OpaaxTag("Editor.Command.Step");
    inline const OpaaxTag EDITOR_COMMAND_STOP         = OpaaxTag("Editor.Command.Stop");

    //Undo
    inline const OpaaxTag EDITOR_COMMAND_UNDO = OpaaxTag("Editor.Command.Undo");
    inline const OpaaxTag EDITOR_COMMAND_REDO = OpaaxTag("Editor.Command.Redo");

    //Entity
    inline const OpaaxTag EDITOR_COMMAND_CREATE_ENTITY  = OpaaxTag("Editor.Command.CreateEntity");
    inline const OpaaxTag EDITOR_COMMAND_DELETE_ENTITY  = OpaaxTag("Editor.Command.DeleteEntity");
    inline const OpaaxTag EDITOR_COMMAND_FOCUS_SELECTED = OpaaxTag("Editor.Command.FocusSelected");

    //Entity copies, the selection being the subject
    inline const OpaaxTag EDITOR_COMMAND_DUPLICATE_ENTITY = OpaaxTag("Editor.Command.DuplicateEntity");
    inline const OpaaxTag EDITOR_COMMAND_COPY_ENTITY      = OpaaxTag("Editor.Command.CopyEntity");
    inline const OpaaxTag EDITOR_COMMAND_CUT_ENTITY       = OpaaxTag("Editor.Command.CutEntity");
    inline const OpaaxTag EDITOR_COMMAND_PASTE_ENTITY     = OpaaxTag("Editor.Command.PasteEntity");

    //The Inspector's three. Field edits have no tag: the panel records those steps itself.
    inline const OpaaxTag EDITOR_COMMAND_RENAME_SELECTED  = OpaaxTag("Editor.Command.RenameSelected");
    inline const OpaaxTag EDITOR_COMMAND_ADD_COMPONENT    = OpaaxTag("Editor.Command.AddComponent");
    inline const OpaaxTag EDITOR_COMMAND_REMOVE_COMPONENT = OpaaxTag("Editor.Command.RemoveComponent");
    inline const OpaaxTag EDITOR_COMMAND_COPY_COMPONENT   = OpaaxTag("Editor.Command.CopyComponent");
    inline const OpaaxTag EDITOR_COMMAND_PASTE_COMPONENT  = OpaaxTag("Editor.Command.PasteComponent");

    //The gizmo's per-frame drag. Records nothing (the viewport records one step per drag).
    inline const OpaaxTag EDITOR_COMMAND_TRANSFORM_SELECTED = OpaaxTag("Editor.Command.TransformSelected");

    //Gizmo modes, one tag each so W/E/R can reach them.
    inline const OpaaxTag EDITOR_COMMAND_GIZMO_TRANSLATE = OpaaxTag("Editor.Command.GizmoTranslate");
    inline const OpaaxTag EDITOR_COMMAND_GIZMO_ROTATE    = OpaaxTag("Editor.Command.GizmoRotate");
    inline const OpaaxTag EDITOR_COMMAND_GIZMO_SCALE     = OpaaxTag("Editor.Command.GizmoScale");

    //Level
    inline const OpaaxTag EDITOR_COMMAND_NEW_LEVEL      = OpaaxTag("Editor.Command.NewLevel");
    inline const OpaaxTag EDITOR_COMMAND_NEW_LEVEL_AT   = OpaaxTag("Editor.Command.NewLevelAt");
    inline const OpaaxTag EDITOR_COMMAND_OPEN_LEVEL     = OpaaxTag("Editor.Command.OpenLevel");
    inline const OpaaxTag EDITOR_COMMAND_OPEN_LEVEL_AT  = OpaaxTag("Editor.Command.OpenLevelAt");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_LEVEL     = OpaaxTag("Editor.Command.SaveLevel");
    inline const OpaaxTag EDITOR_COMMAND_RESAVE_LEVEL   = OpaaxTag("Editor.Command.ResaveLevel");
    inline const OpaaxTag EDITOR_COMMAND_ADD_MAP_TO_LEVEL    = OpaaxTag("Editor.Command.AddMapToLevel");
    inline const OpaaxTag EDITOR_COMMAND_ADD_MAP_TO_LEVEL_AT = OpaaxTag("Editor.Command.AddMapToLevelAt");

    //Map
    inline const OpaaxTag EDITOR_COMMAND_NEW_MAP        = OpaaxTag("Editor.Command.NewMap");
    inline const OpaaxTag EDITOR_COMMAND_NEW_MAP_AT     = OpaaxTag("Editor.Command.NewMapAt");
    inline const OpaaxTag EDITOR_COMMAND_OPEN_MAP       = OpaaxTag("Editor.Command.OpenMap");
    inline const OpaaxTag EDITOR_COMMAND_OPEN_MAP_AT    = OpaaxTag("Editor.Command.OpenMapAt");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_MAP       = OpaaxTag("Editor.Command.SaveMap");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_MAP_AS    = OpaaxTag("Editor.Command.SaveMapAs");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_MAP_AS_AT = OpaaxTag("Editor.Command.SaveMapAsAt");

    //Prefab
    inline const OpaaxTag EDITOR_COMMAND_INSTANTIATE_PREFAB_AT =
        OpaaxTag("Editor.Command.InstantiatePrefabAt");
    inline const OpaaxTag EDITOR_COMMAND_CREATE_PREFAB_FROM_SELECTION =
        OpaaxTag("Editor.Command.CreatePrefabFromSelection");
    inline const OpaaxTag EDITOR_COMMAND_REVERT_TO_PREFAB =
        OpaaxTag("Editor.Command.RevertToPrefab");
    inline const OpaaxTag EDITOR_COMMAND_OPEN_PREFAB_AT =
        OpaaxTag("Editor.Command.OpenPrefabAt");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_PREFAB =
        OpaaxTag("Editor.Command.SavePrefab");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_PREFAB_AS_VARIANT =
        OpaaxTag("Editor.Command.SavePrefabAsVariant");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_PREFAB_AS_VARIANT_AT =
        OpaaxTag("Editor.Command.SavePrefabAsVariantAt");
    inline const OpaaxTag EDITOR_COMMAND_UNDO_PREFAB =
        OpaaxTag("Editor.Command.UndoPrefab");
    inline const OpaaxTag EDITOR_COMMAND_REDO_PREFAB =
        OpaaxTag("Editor.Command.RedoPrefab");
    inline const OpaaxTag EDITOR_COMMAND_DELETE_PREFAB_SELECTION =
        OpaaxTag("Editor.Command.DeletePrefabSelection");
    inline const OpaaxTag EDITOR_COMMAND_COPY_PREFAB_SELECTION =
        OpaaxTag("Editor.Command.CopyPrefabSelection");
    inline const OpaaxTag EDITOR_COMMAND_CUT_PREFAB_SELECTION =
        OpaaxTag("Editor.Command.CutPrefabSelection");
    inline const OpaaxTag EDITOR_COMMAND_PASTE_INTO_PREFAB =
        OpaaxTag("Editor.Command.PasteIntoPrefab");
    inline const OpaaxTag EDITOR_COMMAND_DUPLICATE_PREFAB_SELECTION =
        OpaaxTag("Editor.Command.DuplicatePrefabSelection");

    //UI
    inline const OpaaxTag EDITOR_COMMAND_NEW_UI           = OpaaxTag("Editor.Command.NewUI");
    inline const OpaaxTag EDITOR_COMMAND_NEW_UI_AT        = OpaaxTag("Editor.Command.NewUIAt");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_UI          = OpaaxTag("Editor.Command.SaveUI");
    inline const OpaaxTag EDITOR_COMMAND_CLOSE_UI         = OpaaxTag("Editor.Command.CloseUI");
    inline const OpaaxTag EDITOR_COMMAND_DELETE_UI_WIDGET    = OpaaxTag("Editor.Command.DeleteUIWidget");
    inline const OpaaxTag EDITOR_COMMAND_COPY_UI_WIDGET      = OpaaxTag("Editor.Command.CopyUIWidget");
    inline const OpaaxTag EDITOR_COMMAND_CUT_UI_WIDGET       = OpaaxTag("Editor.Command.CutUIWidget");
    inline const OpaaxTag EDITOR_COMMAND_PASTE_UI_WIDGET     = OpaaxTag("Editor.Command.PasteUIWidget");
    inline const OpaaxTag EDITOR_COMMAND_DUPLICATE_UI_WIDGET = OpaaxTag("Editor.Command.DuplicateUIWidget");

    // Assets: every .opaaxasset, whatever its class, in a window of its own. The asset is the
    // AssetPathParams payload; an empty path means the focused asset window.
    inline const OpaaxTag EDITOR_COMMAND_OPEN_ASSET      = OpaaxTag("Editor.Command.OpenAsset");
    inline const OpaaxTag EDITOR_COMMAND_NEW_ASSET       = OpaaxTag("Editor.Command.NewAsset");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_ASSET      = OpaaxTag("Editor.Command.SaveAsset");
    inline const OpaaxTag EDITOR_COMMAND_SAVE_ALL_ASSETS = OpaaxTag("Editor.Command.SaveAllAssets");
    inline const OpaaxTag EDITOR_COMMAND_CLOSE_ASSET     = OpaaxTag("Editor.Command.CloseAsset");
    inline const OpaaxTag EDITOR_COMMAND_UNDO_ASSET      = OpaaxTag("Editor.Command.UndoAsset");
    inline const OpaaxTag EDITOR_COMMAND_REDO_ASSET      = OpaaxTag("Editor.Command.RedoAsset");

    // A content file, copied beside itself (the Resource Browser's Duplicate).
    inline const OpaaxTag EDITOR_COMMAND_DUPLICATE_FILE  = OpaaxTag("Editor.Command.DuplicateFile");

    // Content files as files (the Resource Browser's F2, Delete, Ctrl+C / X / V, drag and drop).
    inline const OpaaxTag EDITOR_COMMAND_MOVE_FILE       = OpaaxTag("Editor.Command.MoveFile");
    inline const OpaaxTag EDITOR_COMMAND_DELETE_FILE     = OpaaxTag("Editor.Command.DeleteFile");
    inline const OpaaxTag EDITOR_COMMAND_COPY_FILES      = OpaaxTag("Editor.Command.CopyFiles");
    inline const OpaaxTag EDITOR_COMMAND_PASTE_FILES     = OpaaxTag("Editor.Command.PasteFiles");
}
