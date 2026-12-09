#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

namespace Opaax::Editor
{
    struct EditorContext;

    // =============================================================================
    // FileOps — actions on content files as files (the Resource Browser's). Not undone: a file written
    //   is kept, as Create Prefab's is; a deleted one goes to the OS's trash.
    //   A rename or a move rewrites the paths that name the file in the project's data (levels, maps,
    //   prefabs, canvases, assets, configs, the project file), then reloads the open documents that
    //   held them. Paths written in code are never rewritten (CMake/CheckAssetPaths.cmake keeps code
    //   free of them).
    // =============================================================================
    namespace FileOps
    {
        /**
         * Copies the file at InAbsPath, as saved, beside it under the next free name ("Grunt 1.opaaxasset").
         * A map gets its own map id and new entity guids (prefab placements included, references among its
         * entities re-pointed): a copy keeping them would have its entities dropped, or collide, in a level
         * holding both.
         * @param OutError Why nothing was written
         * @return The copy's absolute path, or empty
         */
        OpaaxString Duplicate(EditorContext& InContext, const OpaaxString& InAbsPath, OpaaxString* OutError = nullptr);

        /**
         * Copies the file at InAbsPath into InFolderAbsPath, under its name or the next free one, as
         * Duplicate does. The file may come from the engine's or the editor's content; the folder must be
         * in the project's assets. Folders are not copied.
         * @return The copy's absolute path, or empty (OutError says why)
         */
        OpaaxString CopyInto(EditorContext& InContext, const OpaaxString& InAbsPath, const OpaaxString& InFolderAbsPath,
                             OpaaxString* OutError = nullptr);

        /**
         * Makes a folder named InName in InParentAbsPath (of the project's assets), or the next free name
         * there ("New Folder 1"). Refused in Play and for a name Windows refuses.
         * @return The folder's absolute path, or empty (OutError says why)
         */
        OpaaxString NewFolder(EditorContext& InContext, const OpaaxString& InParentAbsPath,
                              const OpaaxString& InName = OpaaxString("New Folder"), OpaaxString* OutError = nullptr);

        /** True when InAbsPath is the project's assets folder or under it: what may be renamed, moved, deleted. */
        bool IsInProject(const EditorContext& InContext, const OpaaxString& InAbsPath);

        /** The folders and files whose text may name a project asset: Assets/, Configs/, Editor/Configs/, the .opaaxproj. */
        TDynArray<OpaaxString> ReferencePlaces(const EditorContext& InContext);

        /** The data files that name InAbsPath (a folder: anything under it), sorted. */
        TDynArray<OpaaxString> FindReferencers(const EditorContext& InContext, const OpaaxString& InAbsPath);

        /**
         * Why InAbsPath cannot become InNewAbsPath: outside the project, missing, taken (a change of case
         * only is allowed), a folder into itself, a name Windows refuses, or the editor is in Play.
         * @return Empty when it can
         */
        OpaaxString CheckMove(const EditorContext& InContext, const OpaaxString& InAbsPath, const OpaaxString& InNewAbsPath);

        /**
         * Renames or moves a file or a folder now, without asking: saves the open documents, moves it,
         * rewrites the paths that named it, reloads the documents that held them, and announces the move
         * (EditorResourceEvents::OnResourceMoved).
         * @return False when nothing moved (OutError says why)
         */
        bool MoveNow(EditorContext& InContext, const OpaaxString& InAbsPath, const OpaaxString& InNewAbsPath,
                     OpaaxString* OutError = nullptr);

        /**
         * MoveNow, after a question when files name it or documents have unsaved changes (they are
         * saved first). The answer may come later (a dialog).
         */
        void Move(EditorContext& InContext, const OpaaxString& InAbsPath, const OpaaxString& InNewAbsPath);

        /**
         * InAbsPath under a new name in its folder. A file keeps its extension when InNewName has none.
         * @return The new absolute path
         */
        OpaaxString RenamedPath(const OpaaxString& InAbsPath, const OpaaxString& InNewName, bool bInFolder);

        /** InAbsPath's name in InFolderAbsPath, or the next free one there ("Grunt 1"). */
        OpaaxString FreePathIn(const OpaaxString& InFolderAbsPath, const OpaaxString& InAbsPath);

        /**
         * Sends a file or a folder to the OS's trash now, without asking. Refused for the open level, the
         * open prefab or canvas (or a folder holding one), and in Play. Its asset window is closed.
         * @return False when it is still there (OutError says why)
         */
        bool DeleteNow(EditorContext& InContext, const OpaaxString& InAbsPath, OpaaxString* OutError = nullptr);

        /** DeleteNow, after a question that lists the files still naming it. */
        void Delete(EditorContext& InContext, const OpaaxString& InAbsPath);

        /** Puts InAbsPaths on the clipboard (EClipboardKind::Files): copied, or cut to be moved by Paste. */
        void ToClipboard(EditorContext& InContext, const TDynArray<OpaaxString>& InAbsPaths, bool bInCut);

        /**
         * The clipboard's files into InFolderAbsPath, each under its name or the next free one there:
         * copied (CopyInto), or moved after a Cut (Move, which may ask first; the clipboard is then
         * emptied).
         * @return How many were copied or moved (a move waiting for its answer counts)
         */
        Uint32 Paste(EditorContext& InContext, const OpaaxString& InFolderAbsPath);
    }
}
