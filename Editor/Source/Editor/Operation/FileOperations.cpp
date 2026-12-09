#include "Editor/Operation/FileOperations.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/IEngine.h"
#include "Application/Services/IPaths.h"
#include "Core/IO/FileSystem.h"
#include "Core/Log/Logger.h"
#include "Core/String/OpaaxPathString.h"
#include "Core/String/UniqueName.h"
#include "Editor/Application/Services/EditorPaths.h"
#include "Editor/Assets/AssetDocument.hpp"
#include "Editor/Assets/AssetEditors.h"
#include "Editor/Clipboard/EditorClipboard.h"
#include "Editor/Clipboard/FileClipboard.hpp"
#include "Editor/Commands/EditorCommandRegistry.h"
#include "Editor/Commands/EditorNativeCommands.h"
#include "Editor/Commands/EditorNativeCommandsTags.hpp"
#include "Editor/EditorContext.h"
#include "Editor/EditorLevelDocument.h"
#include "Editor/EditorUICanvasDocument.h"
#include "Editor/Extensions/EditorExtensionRegistrar.h"
#include "Editor/Operation/FileNameRules.hpp"
#include "Editor/Operation/MapOperations.h"
#include "Editor/Operation/ResourceOperations.h"
#include "Editor/Prefab/EditorPrefabDocument.h"
#include "Editor/Resources/EditorResourceEvents.h"
#include "Editor/UI/IEditorDialogs.h"
#include "Engine/Config/Config.h"
#include "Engine/Registries/EngineRegistries.h"
#include "Platform/IPlatform.h"
#include "Resources/Asset/AssetReferences.h"
#include "Resources/Asset/AssetResource.h"
#include "Resources/ResourceFormat.h"   // NormalizeExtension
#include "World/Components/ComponentRegistry.h"
#include "World/Level.h"
#include "World/Prefab/PrefabFold.h"
#include "World/Prefab/ResourcePrefabResolver.h"
#include "World/Prefab/PrefabFile.h"
#include "World/Serialization/EntityClone.h"
#include "World/Serialization/LevelFile.h"
#include "World/Serialization/MapData.h"
#include "World/Serialization/MapFile.h"
#include "World/WorldManager.h"

namespace Opaax::Editor
{
    OPAAX_LOG_CATEGORY(FileOps);

    namespace
    {
        /** At most this many referencing files are listed in a question; the rest are counted. */
        constexpr Uint64 k_ListedFiles = 10;

        /** A map written under InTo with its own id and new entity guids. */
        bool DuplicateMap(EditorContext& InContext, const OpaaxString& InFrom, const OpaaxString& InTo, OpaaxString& OutError)
        {
            MapData lData;
            if (!MapFile::Load(InFrom, lData))
            {
                OutError = "the map could not be read (see the log)";
                return false;
            }

            const ComponentRegistry& lRegistry = InContext.Engine.GetRegistries().Components();
            ResourcePrefabResolver   lResolver(InContext.Paths, InContext.Resources, lRegistry);

            // Placements as entities, so their guids are made anew with the rest, then folded back.
            PrefabFold::Expand(lData, lResolver, lRegistry);

            EntityClone::Options lOptions;
            lOptions.OwnerMap            = MapFile::StemId(InTo);
            lOptions.bKeepOutsideParents = true;

            MapData lCopy = EntityClone::Clone(lData, lOptions, lRegistry);
            lCopy.Id      = lOptions.OwnerMap;

            PrefabFold::Fold(lCopy, lResolver, lRegistry);

            if (!MapFile::Save(InTo, lCopy))
            {
                OutError = "the copy could not be written (see the log)";
                return false;
            }
            return true;
        }

        /** Writes the file at InFrom to InTo (a map anew, see DuplicateMap). */
        bool CopyFile(EditorContext& InContext, const OpaaxString& InFrom, const OpaaxString& InTo, OpaaxString& OutError)
        {
            const bool bMap = NormalizeExtension(PathString::Extension(InFrom)) == NormalizeExtension(MapFile::MAP_EXTENSION);

            if (bMap ? !DuplicateMap(InContext, InFrom, InTo, OutError)
                     : !FileSystem::Copy(InFrom, InTo, /*bInOverwrite*/ false))
            {
                if (OutError.IsEmpty()) { OutError = "the file could not be copied"; }
                return false;
            }

            // Announced like a save, so the Resource Browser lists it.
            ResourceOps::SavedToDisk<AssetResource>(InContext, InTo);
            return true;
        }

        /** Where InAbsPath is after InFrom moved to InTo: itself when it was not inside. */
        OpaaxString Follow(const OpaaxString& InAbsPath, const OpaaxString& InFrom, const OpaaxString& InTo)
        {
            if (!FileNameRules::IsInside(OpaaxStringView(InAbsPath), OpaaxStringView(InFrom)))
            {
                return InAbsPath;
            }
            return InTo + InAbsPath.SubString(InFrom.GetLength());
        }

        bool Contains(const TDynArray<OpaaxString>& InPaths, const OpaaxString& InPath)
        {
            for (const OpaaxString& lPath : InPaths)
            {
                if (FileNameRules::EqualsIgnoreCase(OpaaxStringView(lPath), OpaaxStringView(InPath))) { return true; }
            }
            return false;
        }

        bool IsLevelDirty(EditorContext& InContext)
        {
            World* const lWorld = InContext.Worlds.GetActiveWorld();
            Level* const lLevel = MapOps::ActiveLevel(InContext);

            return lWorld != nullptr && lLevel != nullptr
                && InContext.LevelDocument.IsDirty(*lWorld, InContext.Engine.GetRegistries().Components(), *lLevel);
        }

        bool HasUnsavedDocuments(EditorContext& InContext)
        {
            return IsLevelDirty(InContext)
                || (InContext.PrefabDocument.IsOpen() && InContext.PrefabDocument.IsDirty(InContext))
                || (InContext.UICanvasDocument.IsOpen() && InContext.UICanvasDocument.IsDirty())
                || InContext.Assets.HasUnsaved();
        }

        /** Writes every open document with unsaved changes, so a reload from disk loses nothing. */
        void SaveOpenDocuments(EditorContext& InContext)
        {
            const EditorCommandRegistry& lCommands = InContext.Extensions.Commands();

            if (IsLevelDirty(InContext)) { lCommands.Execute(Tags::EDITOR_COMMAND_SAVE_LEVEL, InContext); }

            if (InContext.PrefabDocument.IsOpen() && InContext.PrefabDocument.IsDirty(InContext))
            {
                lCommands.Execute(Tags::EDITOR_COMMAND_SAVE_PREFAB, InContext);
            }

            if (InContext.UICanvasDocument.IsOpen() && InContext.UICanvasDocument.IsDirty())
            {
                lCommands.Execute(Tags::EDITOR_COMMAND_SAVE_UI, InContext);
            }

            InContext.Assets.SaveAll();
        }

        /**
         * The documents open on a moved or rewritten file, opened again from disk: their memory still
         * holds the old paths. A moved document opens at its new path.
         */
        void ReloadDocuments(EditorContext& InContext, const OpaaxString& InFrom, const OpaaxString& InTo,
                             const TDynArray<OpaaxString>& InRewritten)
        {
            // Loaded copies first, so the documents below are built from the new text.
            for (const OpaaxString& lFile : InRewritten)
            {
                InContext.Resources.Reload<AssetResource>(lFile.CStr());
            }

            // A config's file names assets too (a game's TAssetRef settings): read it again, so the Config
            // panel and the game see the new paths, and a later Save does not write the old ones back.
            for (const TStrongObjectPtr<Config>& lConfig : InContext.Configs.GetConfigs())
            {
                const OpaaxString lFile = PathString::Join(InContext.Paths.ConfigsDir(), lConfig->FileName());
                if (!Contains(InRewritten, lFile)) { continue; }

                if (lConfig->Load(lFile))
                {
                    lConfig->NotifyChanged();
                    OPAAX_LOG(LogFileOps, Info, "Reloaded the config '{}'", lConfig->FileName());
                }
            }

            const EditorCommandRegistry& lCommands = InContext.Extensions.Commands();

            // An asset's data is swapped in place by the reload above. Entities and placed prefabs hold
            // their paths in memory, as the level, map and prefab files wrote them: when one of those was
            // rewritten, the documents built from them are built again.
            const auto lRewrote = [&InRewritten](const OpaaxStringID InExtension)
            {
                for (const OpaaxString& lFile : InRewritten)
                {
                    if (NormalizeExtension(PathString::Extension(lFile)) == InExtension) { return true; }
                }
                return false;
            };
            const bool bPrefabs = lRewrote(NormalizeExtension(PrefabFile::PREFAB_EXTENSION));
            const bool bWorlds  = bPrefabs || lRewrote(NormalizeExtension(MapFile::MAP_EXTENSION))
                               || lRewrote(NormalizeExtension(LevelFile::LEVEL_EXTENSION));

            if (InContext.LevelDocument.HasLevel())
            {
                const OpaaxString lLevel = Follow(InContext.LevelDocument.AbsPath(), InFrom, InTo);
                if (bWorlds || lLevel != InContext.LevelDocument.AbsPath())
                {
                    OPAAX_LOG(LogFileOps, Info, "Reopening the level '{}' (its undo history is cleared)", lLevel.CStr());
                    lCommands.Execute(Tags::EDITOR_COMMAND_OPEN_LEVEL_AT, InContext, LevelPathParams{ lLevel, /*bDiscardEdits*/ true });
                }
            }

            if (InContext.PrefabDocument.IsOpen())
            {
                const OpaaxString lPrefab = Follow(InContext.PrefabDocument.AbsPath(), InFrom, InTo);
                if (bPrefabs || lPrefab != InContext.PrefabDocument.AbsPath())
                {
                    lCommands.Execute(Tags::EDITOR_COMMAND_OPEN_PREFAB_AT, InContext, PrefabPathParams{ lPrefab });
                }
            }

            if (InContext.UICanvasDocument.IsOpen())
            {
                const OpaaxString lCanvas = Follow(InContext.UICanvasDocument.AbsPath(), InFrom, InTo);
                if (Contains(InRewritten, lCanvas) || lCanvas != InContext.UICanvasDocument.AbsPath())
                {
                    InContext.UICanvasDocument.Open(lCanvas, InContext.Engine.GetRegistries().ObjectClasses());
                }
            }

            // Asset windows: the paths first, as closing one destroys its document.
            TDynArray<OpaaxString> lOpen;
            for (const AssetDocument* lDocument : InContext.Assets.GetOpen()) { lOpen.emplace_back(lDocument->GetAbsPath()); }

            for (const OpaaxString& lPath : lOpen)
            {
                const OpaaxString lNew = Follow(lPath, InFrom, InTo);
                if (lNew == lPath && !Contains(InRewritten, lPath)) { continue; }

                InContext.Assets.Close(lPath, /*bInDiscard*/ true);
                InContext.Assets.Open(lNew);
            }
        }

        /** "N file(s) name it ..." with the first ones listed, for a question. */
        OpaaxString ListReferencers(const EditorContext& InContext, const TDynArray<OpaaxString>& InFiles)
        {
            OpaaxString lText;
            for (Uint64 lIndex = 0; lIndex < InFiles.size() && lIndex < k_ListedFiles; ++lIndex)
            {
                const OpaaxString lAsset = InContext.Paths.AbsoluteToAsset(InFiles[lIndex]);
                lText += "\n  ";
                lText += lAsset.IsEmpty() ? PathString::FileName(InFiles[lIndex]).ToString() : lAsset;
            }
            if (InFiles.size() > k_ListedFiles)
            {
                lText += OpaaxString::Format("\n  ...and {} more", InFiles.size() - k_ListedFiles);
            }
            return lText;
        }

        /** Why InAbsPath cannot be deleted now; empty when it can. */
        OpaaxString CheckDelete(const EditorContext& InContext, const OpaaxString& InAbsPath)
        {
            if (!FileOps::IsInProject(InContext, InAbsPath) || InAbsPath == InContext.Paths.AssetsDir())
            {
                return OpaaxString("it is not in the project's assets (the engine's and the editor's content are read-only)");
            }
            if (!FileSystem::Exists(InAbsPath))
            {
                return OpaaxString("no such file");
            }

            const auto lHolds = [&InAbsPath](const OpaaxString& InOpen)
            {
                return !InOpen.IsEmpty() && FileNameRules::IsInside(OpaaxStringView(InOpen), OpaaxStringView(InAbsPath));
            };
            if (lHolds(InContext.LevelDocument.AbsPath()))    { return OpaaxString("it is the open level (or holds it): open another one first"); }
            if (lHolds(InContext.PrefabDocument.AbsPath()))   { return OpaaxString("it is the open prefab (or holds it): close it first"); }
            if (lHolds(InContext.UICanvasDocument.AbsPath())) { return OpaaxString("it is the open UI canvas (or holds it): close it first"); }

            if (!MapOps::CanEdit(InContext, "Delete File")) { return OpaaxString("the editor is in Play"); }
            return OpaaxString();
        }
    }

    // =============================================================================
    // Copies
    // =============================================================================
    OpaaxString FileOps::FreePathIn(const OpaaxString& InFolderAbsPath, const OpaaxString& InAbsPath)
    {
        const OpaaxString lExtension = FileSystem::IsDirectory(InAbsPath) ? OpaaxString()
                                                                         : PathString::Extension(InAbsPath).ToString();
        const OpaaxString lName      = PathString::FileName(InAbsPath).ToString();
        const OpaaxString lStem      = lName.SubString(0, lName.GetLength() - lExtension.GetLength());

        const OpaaxString lFree = UniqueName::Make(lStem, [&InFolderAbsPath, &lExtension](const OpaaxString& InCandidate)
        {
            return FileSystem::Exists(PathString::Join(InFolderAbsPath, InCandidate + lExtension));
        });

        return PathString::Join(InFolderAbsPath, lFree + lExtension);
    }

    OpaaxString FileOps::Duplicate(EditorContext& InContext, const OpaaxString& InAbsPath, OpaaxString* OutError)
    {
        OpaaxString lError;
        const auto  lRefuse = [&lError, OutError, &InAbsPath]()
        {
            OPAAX_LOG(LogFileOps, Warn, "Duplicate '{}' refused — {}", InAbsPath.CStr(), lError.CStr());
            if (OutError != nullptr) { *OutError = lError; }
            return OpaaxString();
        };

        if (InContext.Paths.AbsoluteToAsset(InAbsPath).IsEmpty())
        {
            lError = "it is outside the project's and the engine's assets";
            return lRefuse();
        }
        if (!FileSystem::IsFile(InAbsPath))
        {
            lError = "no such file";
            return lRefuse();
        }

        const OpaaxString lCopy = FreePathIn(PathString::Parent(InAbsPath), InAbsPath);
        if (!CopyFile(InContext, InAbsPath, lCopy, lError))
        {
            return lRefuse();
        }

        OPAAX_LOG(LogFileOps, Info, "Duplicated '{}' as '{}'", InAbsPath.CStr(), lCopy.CStr());
        return lCopy;
    }

    OpaaxString FileOps::CopyInto(EditorContext& InContext, const OpaaxString& InAbsPath, const OpaaxString& InFolderAbsPath,
                                  OpaaxString* OutError)
    {
        OpaaxString lError;
        const auto  lRefuse = [&lError, OutError, &InAbsPath]()
        {
            OPAAX_LOG(LogFileOps, Warn, "Paste '{}' refused — {}", InAbsPath.CStr(), lError.CStr());
            if (OutError != nullptr) { *OutError = lError; }
            return OpaaxString();
        };

        if (FileSystem::IsDirectory(InAbsPath))
        {
            lError = "folders are not copied (Cut and Paste moves one)";
            return lRefuse();
        }
        if (!FileSystem::IsFile(InAbsPath))
        {
            lError = "no such file";
            return lRefuse();
        }
        if (!IsInProject(InContext, InFolderAbsPath) || !FileSystem::IsDirectory(InFolderAbsPath))
        {
            lError = "the destination is not a folder of the project's assets";
            return lRefuse();
        }

        const OpaaxString lCopy = FreePathIn(InFolderAbsPath, InAbsPath);
        if (!CopyFile(InContext, InAbsPath, lCopy, lError))
        {
            return lRefuse();
        }

        OPAAX_LOG(LogFileOps, Info, "Copied '{}' to '{}'", InAbsPath.CStr(), lCopy.CStr());
        return lCopy;
    }

    OpaaxString FileOps::NewFolder(EditorContext& InContext, const OpaaxString& InParentAbsPath, const OpaaxString& InName,
                                   OpaaxString* OutError)
    {
        const auto lRefuse = [OutError, &InParentAbsPath](const OpaaxString& InWhy)
        {
            OPAAX_LOG(LogFileOps, Warn, "New Folder in '{}' refused — {}", InParentAbsPath.CStr(), InWhy.CStr());
            if (OutError != nullptr) { *OutError = InWhy; }
            return OpaaxString();
        };

        if (!IsInProject(InContext, InParentAbsPath) || !FileSystem::IsDirectory(InParentAbsPath))
        {
            return lRefuse(OpaaxString("it is not a folder of the project's assets"));
        }
        if (const OpaaxString lWhy = FileNameRules::Check(OpaaxStringView(InName)); !lWhy.IsEmpty())
        {
            return lRefuse(lWhy);
        }
        if (!MapOps::CanEdit(InContext, "New Folder")) { return lRefuse(OpaaxString("the editor is in Play")); }

        const OpaaxString lName = UniqueName::Make(InName, [&InParentAbsPath](const OpaaxString& InCandidate)
        {
            return FileSystem::Exists(PathString::Join(InParentAbsPath, InCandidate));
        });
        const OpaaxString lFolder = PathString::Join(InParentAbsPath, lName);

        if (!FileSystem::CreateDirectories(lFolder))
        {
            return lRefuse(OpaaxString("the file system refused"));
        }

        // Announced as a move from nowhere: the browsers rescan.
        InContext.ResourceEvents.OnResourceMoved.Broadcast(ResourceMovedEvent{ OpaaxString(), lFolder, /*bFolder*/ true });

        OPAAX_LOG(LogFileOps, Info, "Made the folder '{}'", InContext.Paths.AbsoluteToAsset(lFolder).CStr());
        return lFolder;
    }

    // =============================================================================
    // References
    // =============================================================================
    bool FileOps::IsInProject(const EditorContext& InContext, const OpaaxString& InAbsPath)
    {
        return FileNameRules::IsInside(OpaaxStringView(InAbsPath), OpaaxStringView(InContext.Paths.AssetsDir()));
    }

    TDynArray<OpaaxString> FileOps::ReferencePlaces(const EditorContext& InContext)
    {
        TDynArray<OpaaxString> lPlaces{ InContext.Paths.AssetsDir(), InContext.Paths.ConfigsDir(),
                                        InContext.Paths.ProjectFile() };
        if (InContext.EditorPathsOrNull != nullptr)
        {
            lPlaces.emplace_back(InContext.EditorPathsOrNull->EditorConfigsDir());
        }
        return lPlaces;
    }

    TDynArray<OpaaxString> FileOps::FindReferencers(const EditorContext& InContext, const OpaaxString& InAbsPath)
    {
        const OpaaxString lAsset = InContext.Paths.AbsoluteToAsset(InAbsPath);
        if (lAsset.IsEmpty())
        {
            return {};
        }

        return AssetReferences::FindReferencers(ReferencePlaces(InContext), OpaaxStringView(lAsset),
                                                FileSystem::IsDirectory(InAbsPath));
    }

    // =============================================================================
    // Moves
    // =============================================================================
    OpaaxString FileOps::RenamedPath(const OpaaxString& InAbsPath, const OpaaxString& InNewName, const bool bInFolder)
    {
        const OpaaxString lName = bInFolder ? InNewName : InNewName + PathString::Extension(InAbsPath).ToString();
        return PathString::Join(PathString::Parent(InAbsPath), lName);
    }

    OpaaxString FileOps::CheckMove(const EditorContext& InContext, const OpaaxString& InAbsPath, const OpaaxString& InNewAbsPath)
    {
        if (!IsInProject(InContext, InAbsPath) || InAbsPath == InContext.Paths.AssetsDir())
        {
            return OpaaxString("it is not in the project's assets (the engine's and the editor's content are read-only)");
        }
        if (!FileSystem::Exists(InAbsPath))
        {
            return OpaaxString("no such file");
        }

        if (const OpaaxString lWhy = FileNameRules::Check(PathString::FileName(InNewAbsPath)); !lWhy.IsEmpty())
        {
            return lWhy;
        }

        const OpaaxString lFolder = PathString::Parent(InNewAbsPath);
        if (!IsInProject(InContext, lFolder) || !FileSystem::IsDirectory(lFolder))
        {
            return OpaaxString("the destination is not a folder of the project's assets");
        }

        if (InAbsPath == InNewAbsPath)
        {
            return OpaaxString("it already has that name");
        }

        // A change of case only is the same file on Windows: not taken.
        const bool bCaseOnly = FileNameRules::EqualsIgnoreCase(OpaaxStringView(InAbsPath), OpaaxStringView(InNewAbsPath));
        if (!bCaseOnly && FileSystem::Exists(InNewAbsPath))
        {
            return OpaaxString::Format("'{}' is taken", PathString::FileName(InNewAbsPath).ToString());
        }

        if (FileSystem::IsDirectory(InAbsPath) && !bCaseOnly
            && FileNameRules::IsInside(OpaaxStringView(InNewAbsPath), OpaaxStringView(InAbsPath)))
        {
            return OpaaxString("a folder cannot go inside itself");
        }

        if (!MapOps::CanEdit(InContext, "Move File")) { return OpaaxString("the editor is in Play"); }

        return OpaaxString();
    }

    bool FileOps::MoveNow(EditorContext& InContext, const OpaaxString& InAbsPath, const OpaaxString& InNewAbsPath,
                          OpaaxString* OutError)
    {
        const auto lRefuse = [OutError, &InAbsPath](const OpaaxString& InWhy)
        {
            OPAAX_LOG(LogFileOps, Warn, "Move '{}' refused — {}", InAbsPath.CStr(), InWhy.CStr());
            if (OutError != nullptr) { *OutError = InWhy; }
            return false;
        };

        if (const OpaaxString lWhy = CheckMove(InContext, InAbsPath, InNewAbsPath); !lWhy.IsEmpty())
        {
            return lRefuse(lWhy);
        }

        const bool        bFolder = FileSystem::IsDirectory(InAbsPath);
        const OpaaxString lFrom   = InContext.Paths.AbsoluteToAsset(InAbsPath);
        const OpaaxString lTo     = InContext.Paths.AbsoluteToAsset(InNewAbsPath);

        // What is open is written first: it is reloaded from disk afterwards.
        SaveOpenDocuments(InContext);

        if (!FileSystem::Rename(InAbsPath, InNewAbsPath))
        {
            return lRefuse(OpaaxString("the file system refused (is it open in another program?)"));
        }

        const AssetReferences::Report lReport = AssetReferences::RewriteReferences(
            ReferencePlaces(InContext), { AssetReferences::PathMove{ lFrom, lTo, bFolder } });

        ReloadDocuments(InContext, InAbsPath, InNewAbsPath, lReport.Rewritten);

        InContext.ResourceEvents.OnResourceMoved.Broadcast(ResourceMovedEvent{ InAbsPath, InNewAbsPath, bFolder });

        OPAAX_LOG(LogFileOps, Info, "Moved '{}' to '{}' — {} path(s) rewritten in {} file(s){}", lFrom.CStr(), lTo.CStr(),
                  lReport.PathCount, lReport.Rewritten.size(),
                  lReport.Errors.empty() ? "" : " (some files could not be written: see above)");
        return true;
    }

    void FileOps::Move(EditorContext& InContext, const OpaaxString& InAbsPath, const OpaaxString& InNewAbsPath)
    {
        if (const OpaaxString lWhy = CheckMove(InContext, InAbsPath, InNewAbsPath); !lWhy.IsEmpty())
        {
            OPAAX_LOG(LogFileOps, Warn, "Move '{}' refused — {}", InAbsPath.CStr(), lWhy.CStr());
            return;
        }

        const TDynArray<OpaaxString> lUsers   = FindReferencers(InContext, InAbsPath);
        const bool                   bUnsaved = HasUnsavedDocuments(InContext);

        // Nothing names it and nothing is unsaved: done at once, as a file explorer does.
        if (lUsers.empty() && !bUnsaved)
        {
            MoveNow(InContext, InAbsPath, InNewAbsPath);
            return;
        }

        const bool        bRename = PathString::Parent(InAbsPath) == PathString::Parent(InNewAbsPath);
        OpaaxString       lText   = OpaaxString::Format("{} '{}' to '{}'?", bRename ? "Rename" : "Move",
                                                        InContext.Paths.AbsoluteToAsset(InAbsPath),
                                                        InContext.Paths.AbsoluteToAsset(InNewAbsPath));
        if (!lUsers.empty())
        {
            lText += OpaaxString::Format("\n\n{} file(s) name it and will be updated:", lUsers.size());
            lText += ListReferencers(InContext, lUsers);
        }
        lText += "\n\nUnsaved changes are saved first. The open documents that named it are reloaded "
                 "(their undo history is cleared).";

        InContext.Dialogs.Confirm(OpaaxString(bRename ? "Rename" : "Move"), lText,
            [&InContext, InAbsPath, InNewAbsPath](const EDialogAnswer InAnswer)
            {
                if (InAnswer == EDialogAnswer::Yes) { MoveNow(InContext, InAbsPath, InNewAbsPath); }
                else                                { OPAAX_LOG(LogFileOps, Info, "Move '{}' cancelled", InAbsPath.CStr()); }
            });
    }

    // =============================================================================
    // Delete
    // =============================================================================
    bool FileOps::DeleteNow(EditorContext& InContext, const OpaaxString& InAbsPath, OpaaxString* OutError)
    {
        const auto lRefuse = [OutError, &InAbsPath](const OpaaxString& InWhy)
        {
            OPAAX_LOG(LogFileOps, Warn, "Delete '{}' refused — {}", InAbsPath.CStr(), InWhy.CStr());
            if (OutError != nullptr) { *OutError = InWhy; }
            return false;
        };

        if (const OpaaxString lWhy = CheckDelete(InContext, InAbsPath); !lWhy.IsEmpty())
        {
            return lRefuse(lWhy);
        }

        const Uint64 lUsers = FindReferencers(InContext, InAbsPath).size();
        const bool   bFolder = FileSystem::IsDirectory(InAbsPath);

        // Its windows go first: they would save over the trashed file.
        TDynArray<OpaaxString> lOpen;
        for (const AssetDocument* lDocument : InContext.Assets.GetOpen()) { lOpen.emplace_back(lDocument->GetAbsPath()); }
        for (const OpaaxString& lPath : lOpen)
        {
            if (FileNameRules::IsInside(OpaaxStringView(lPath), OpaaxStringView(InAbsPath)))
            {
                InContext.Assets.Close(lPath, /*bInDiscard*/ true);
            }
        }

        if (!OpaaxApplication::GetAppService<IPlatform>().MoveToTrash(InAbsPath))
        {
            return lRefuse(OpaaxString("the trash refused it (is it open in another program?)"));
        }

        InContext.ResourceEvents.OnResourceMoved.Broadcast(ResourceMovedEvent{ InAbsPath, OpaaxString(), bFolder });

        OPAAX_LOG(LogFileOps, Info, "Sent '{}' to the trash", InAbsPath.CStr());
        if (lUsers > 0)
        {
            OPAAX_LOG(LogFileOps, Warn, "{} file(s) still name '{}': they show it as missing",
                      lUsers, InContext.Paths.AbsoluteToAsset(InAbsPath).CStr());
        }
        return true;
    }

    void FileOps::Delete(EditorContext& InContext, const OpaaxString& InAbsPath)
    {
        if (const OpaaxString lWhy = CheckDelete(InContext, InAbsPath); !lWhy.IsEmpty())
        {
            OPAAX_LOG(LogFileOps, Warn, "Delete '{}' refused — {}", InAbsPath.CStr(), lWhy.CStr());
            return;
        }

        const TDynArray<OpaaxString> lUsers = FindReferencers(InContext, InAbsPath);

        OpaaxString lText = OpaaxString::Format("Delete '{}'?\nIt goes to the Recycle Bin (the trash), where it can be "
                                                "restored.", InContext.Paths.AbsoluteToAsset(InAbsPath));
        if (!lUsers.empty())
        {
            lText += OpaaxString::Format("\n\n{} file(s) still name it and will show it as missing:", lUsers.size());
            lText += ListReferencers(InContext, lUsers);
        }

        InContext.Dialogs.Confirm(OpaaxString("Delete"), lText, [&InContext, InAbsPath](const EDialogAnswer InAnswer)
        {
            if (InAnswer == EDialogAnswer::Yes) { DeleteNow(InContext, InAbsPath); }
            else                                { OPAAX_LOG(LogFileOps, Info, "Delete '{}' cancelled", InAbsPath.CStr()); }
        });
    }

    // =============================================================================
    // Clipboard
    // =============================================================================
    void FileOps::ToClipboard(EditorContext& InContext, const TDynArray<OpaaxString>& InAbsPaths, const bool bInCut)
    {
        if (InAbsPaths.empty()) { return; }

        // A cut that could not be moved is refused now, not at paste time.
        if (bInCut)
        {
            for (const OpaaxString& lPath : InAbsPaths)
            {
                if (!IsInProject(InContext, lPath) || lPath == InContext.Paths.AssetsDir())
                {
                    OPAAX_LOG(LogFileOps, Warn, "Cut '{}' refused — the engine's and the editor's content are read-only "
                              "(Copy it instead)", lPath.CStr());
                    return;
                }
            }
        }

        InContext.Clipboard.Copy(EClipboardKind::Files, FileClipboard::Make(InAbsPaths, bInCut));
        OPAAX_LOG(LogFileOps, Info, "{} {} file(s): {}", bInCut ? "Cut" : "Copied", InAbsPaths.size(), InAbsPaths.front().CStr());
    }

    Uint32 FileOps::Paste(EditorContext& InContext, const OpaaxString& InFolderAbsPath)
    {
        nlohmann::json lData;
        OpaaxString    lError;
        if (!InContext.Clipboard.Read(EClipboardKind::Files, lData, lError))
        {
            OPAAX_LOG(LogFileOps, Info, "Paste: nothing to paste — {}", lError.CStr());
            return 0;
        }

        TDynArray<OpaaxString> lPaths;
        bool                   bCut = false;
        if (!FileClipboard::Read(lData, lPaths, bCut))
        {
            OPAAX_LOG(LogFileOps, Warn, "Paste: the clipboard's file copy names no file");
            return 0;
        }

        Uint32 lDone = 0;
        for (const OpaaxString& lPath : lPaths)
        {
            if (bCut)
            {
                // Pasted where it already is: nothing to move.
                if (PathString::Parent(lPath) == InFolderAbsPath) { continue; }

                Move(InContext, lPath, FreePathIn(InFolderAbsPath, lPath));
                ++lDone;
            }
            else if (!CopyInto(InContext, lPath, InFolderAbsPath).IsEmpty())
            {
                ++lDone;
            }
        }

        // A cut is pasted once, as in a file explorer.
        if (bCut) { InContext.Clipboard.SetText(OpaaxString()); }

        return lDone;
    }
}
