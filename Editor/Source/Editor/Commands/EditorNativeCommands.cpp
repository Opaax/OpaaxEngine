#include "Editor/Commands/EditorNativeCommands.h"

#include "Editor/Assets/AssetEditors.h"
#include "Editor/EditorContext.h"
#include "Editor/Extensions/EditorExtensionRegistrar.h"   // AssetTypes: a class's Create
#include "Editor/EditorLevelDocument.h"
#include "Editor/EditorMapDocument.h"
#include "Core/String/OpaaxPathString.h"
#include "Resources/Asset/AssetFile.h"
#include "Editor/Operation/EditorGizmo.hpp"   // SetMode
#include "Editor/Operation/EditorSelection.hpp"   // the primary selection
#include "Editor/Undo/EditorUndo.h"           // Undo / Redo
#include "Editor/Undo/EntityUndoables.h"      // EntityDelete
#include "World/Serialization/MapSerializer.h"   // CaptureEntities
#include "Editor/Operation/EntityOps.h"
#include "Editor/Operation/ExportOperations.h"
#include "Editor/Operation/FileOperations.h"
#include "Editor/Export/GameExport.h"
#include "Editor/Operation/LevelOperations.h"
#include "Editor/Operation/UICanvasOperations.h"
#include "Editor/EditorUICanvasDocument.h"
#include "Editor/Panels/UICanvasPanel.h"
#include "Application/OpaaxApplication.h"
#include "Application/Services/IProjectManager.h"   // new UI uses the project's reference height
#include "Engine/Registries/EngineRegistries.h"
#include "UI/UICanvasAsset.h"
#include "UI/UICanvasFile.h"
#include "Editor/Operation/ResourceOperations.h"   // SavedToDisk: a new canvas is announced
#include "Resources/Asset/AssetResource.h"
#include "Object/ObjectClassRegistry.h"
#include "Editor/Operation/MapOperations.h"
#include "Editor/Operation/NewLevelPlan.hpp"
#include "Editor/PIE/PlayInEditor.h"
#include "Editor/Panels/EditorPanels.h"
#include "Editor/Panels/PrefabPanel.h"
#include "Renderer/RenderTarget.hpp"   // PrefabPanel holds one by TUniquePtr (its dtor needs the type)
#include "Editor/Prefab/EditorPrefabDocument.h"

#include "Application/Services/IEngine.h"
#include "Core/Log/Logger.h"
#include "Application/Services/IPaths.h"
#include "Application/Services/ISaveStorage.h"
#include "Core/IO/FileSystem.h"
#include "Platform/Process.h"
#include "Save/SaveFileDecoder.h"
#include "Save/SaveKey.h"
#include "Platform/IFileSystem.h"
#include "Platform/Window/Window.h"
#include "Engine/Registries/EngineRegistries.h"
#include "World/Entity/Entity.h"   // EntityOps::Create returns one
#include "World/Entity/EntityHierarchy.h"   // Delete takes the subtree
#include "World/Level.h"
#include "World/World.h"
#include "World/WorldManager.h"
#include "World/Components/ComponentRegistry.h"
#include "World/Serialization/LevelFile.h"
#include "World/Serialization/MapData.h"
#include "World/Serialization/MapFile.h"

#include "Editor/UI/IEditorDialogs.h"

using namespace Opaax;

namespace
{
    constexpr LogCategory LogEditorCommands{"EditorCommands"};

    using namespace Opaax::Editor;

    /**
     * Runs InAction, which replaces the world: at once when bInDiscardEdits, else once nothing unsaved is
     * at risk or the user agreed to lose it.
     */
    void ReplacingWorld(EditorContext& InContext, const bool bInDiscardEdits, TFunction<void()> InAction)
    {
        if (bInDiscardEdits)
        {
            InAction();
            return;
        }
        LevelOps::ConfirmDiscardingEdits(InContext, Move(InAction));
    }

    /**
     * A map that belongs to no open level: a new world with an empty Level holding only this map.
     */
    void OpenStandaloneMap(EditorContext& InContext, const OpaaxString& InAbsPath, const bool bInDiscardEdits)
    {
        const OpaaxString lAssetRel = InContext.Paths.AbsoluteToAsset(InAbsPath);
        if (lAssetRel.IsEmpty())
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' is outside the project's Assets — a map has to be an asset of this project to be opened",
                      InAbsPath.CStr());
            return;
        }

        ReplacingWorld(InContext, bInDiscardEdits, [&InContext, lAssetRel]
        {
            World* const lWorld = InContext.Engine.OpenLevel(WorldSpec{OpaaxString(), EWorldMode::Edit});
            if (lWorld == nullptr || lWorld->GetLevel() == nullptr)
            {
                OPAAX_LOG(LogEditorCommands, Error, "Could not open a world for '{}'", lAssetRel.CStr());
                return;
            }

            lWorld->GetLevel()->Mount(lAssetRel);

            // No level file behind this world: an empty level path says so.
            LevelOps::AdoptOpen(InContext, OpaaxString());
        });
    }

    /**
     * A file-picker request: title, starting path, one extension.
     */
    FileDialogRequest MakeFileRequest(const char* InTitle, OpaaxString InDefaultPath,
                                      const char* InPattern, const char* InDescription)
    {
        FileDialogRequest lRequest;
        lRequest.Title             = OpaaxString(InTitle);
        lRequest.DefaultPath       = Move(InDefaultPath);
        lRequest.FilterDescription = OpaaxString(InDescription);
        lRequest.Filters.emplace_back(InPattern);

        return lRequest;
    }

    /**
     * New Map, after the destination was chosen.
     */
    void CreateMapAt(EditorContext& InContext, Level& InLevel, const OpaaxString& InAbsPath)
    {
        const OpaaxString lAssetRel = InContext.Paths.AbsoluteToAsset(InAbsPath);

        if (lAssetRel.IsEmpty())
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' is outside the project's Assets — a level can only name assets of this project",
                      InAbsPath.CStr());
            return;
        }

        // New means new: an existing file is refused (Open Map and Add Map are for those).
        if (InContext.FileSystem.IsPathExist(InAbsPath))
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' already exists — use Open Map or Level/Add Map... instead of overwriting it",
                      lAssetRel.CStr());
            return;
        }

        // Written before it is loaded (AddMap loads it from disk), with its own map id, so an empty map is
        // an ordinary map: saveable, removable, can be made persistent.
        MapData lData;
        lData.Id = MapFile::StemId(InAbsPath);

        if (!MapFile::Save(InAbsPath, lData))
        {
            return; // MapFile logged why
        }

        if (!InLevel.AddMap(lAssetRel))
        {
            return; // Level logged why
        }

        // Reconcile, not re-adopt: the new map gets a record, every other map keeps its baseline.
        InContext.LevelDocument.TrackMounted(InLevel, *InContext.Worlds.GetActiveWorld(),
                                             InContext.Engine.GetRegistries().Components(),
                                             InContext.Paths);

        // The map file and the level change land together.
        InContext.LevelDocument.SaveManifest(InLevel);

        // Focused: a new map is made to be filled.
        MapOps::Focus(InContext, lAssetRel);

        OPAAX_LOG(LogEditorCommands, Info, "Created '{}' in level '{}'",
                  lAssetRel.CStr(), InLevel.GetData().Name.CStr());
    }

    /** Add Map to Level, after a file was chosen. */
    void AddMapAt(EditorContext& InContext, Level& InLevel, const OpaaxString& InAbsPath)
    {
        const OpaaxString lAssetRel = InContext.Paths.AbsoluteToAsset(InAbsPath);

        if (lAssetRel.IsEmpty())
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' is outside the project's Assets — a manifest can only name assets of this project",
                      InAbsPath.CStr());
            return;
        }

        // Loaded immediately: every map of the level is in the world.
        if (InLevel.AddMap(lAssetRel))
        {
            // Reconcile, not re-adopt: re-adopting would reset every other map's baseline and hide its
            // unsaved edits.
            InContext.LevelDocument.TrackMounted(InLevel, *InContext.Worlds.GetActiveWorld(),
                                                 InContext.Engine.GetRegistries().Components(),
                                                 InContext.Paths);

            // Level structure is saved immediately (EditorLevelDocument::SaveManifest).
            InContext.LevelDocument.SaveManifest(InLevel);
        }
    }
}

namespace Opaax::Editor
{
    // =============================================================================
    // App
    // =============================================================================

    void ExportGameCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (InContext.Export.IsRunning())
        {
            OPAAX_LOG(LogGameExport, Warn, "An export is already running (to '{}')", InContext.Export.GetDestination());
            return;
        }

        FileDialogRequest lRequest;
        lRequest.Title       = "Export Game To";
        lRequest.DefaultPath = InContext.Paths.WorkspaceRoot() + OpaaxString("/");

        InContext.Dialogs.PickFolder(lRequest, [&InContext](const OpaaxString& InFolder)
        {
            ExportOps::Start(InContext, InFolder);
        });
    }

    void OpenSaveFolderCommand::Execute(EditorContext&, const Params&)
    {
        // Made when nothing was saved yet: the folder shown is where the saves will go.
        const OpaaxString lFolder = OpaaxApplication::GetAppService<ISaveStorage>().GetSaveDirectory();
        if (lFolder.IsEmpty() || !FileSystem::CreateDirectories(lFolder))
        {
            OPAAX_LOG(LogEditorCommands, Error, "No save folder to open ('{}')", lFolder.CStr());
            return;
        }

        if (!Process::OpenFolder(lFolder))
        {
            OPAAX_LOG(LogEditorCommands, Error, "Could not show the save folder '{}'", lFolder.CStr());
            return;
        }

        OPAAX_LOG(LogEditorCommands, Info, "Showing the save folder '{}'", lFolder.CStr());
    }

    void ReadSaveFileCommand::Execute(EditorContext& InContext, const Params&)
    {
        const OpaaxString lFolder = OpaaxApplication::GetAppService<ISaveStorage>().GetSaveDirectory();
        const OpaaxString lOutFolder = PathString::Join(InContext.Paths.UserDir(), "DecodedSaves");

        InContext.Dialogs.OpenFile(MakeFileRequest("Read Save File", lFolder + "/",
                                                   (OpaaxString("*") + ISaveStorage::SLOT_EXTENSION).CStr(), "Opaax Save"),
            [lOutFolder](const OpaaxString& InPath)
            {
                const OpaaxString lOut = PathString::Join(lOutFolder, PathString::Stem(InPath).ToString() + ".json");

                OpaaxString lError;
                if (!SaveFileDecoder::DecodeToFile(InPath, lOut, SaveKey::Get(), lError))
                {
                    OPAAX_LOG(LogEditorCommands, Error, "Save file not read: {}", lError.CStr());
                    return;
                }

                OPAAX_LOG(LogEditorCommands, Info, "Read '{}' as JSON: '{}'", InPath.CStr(), lOut.CStr());
                if (!Process::OpenFolder(lOutFolder))
                {
                    OPAAX_LOG(LogEditorCommands, Error, "Could not show the folder '{}'", lOutFolder.CStr());
                }
            });
    }

    void QuitCommand::Execute(EditorContext& InContext, const Params&)
    {
        OPAAX_LOG(LogEditorCommands, Info, "Exit requested");

        InContext.MainWindow.RequestClose();
    }

    void MinimizeWindowCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.MainWindow.Minimize();
    }

    void ToggleMaximizeWindowCommand::Execute(EditorContext& InContext, const Params&)
    {
        Window& lWindow = InContext.MainWindow;

        if (lWindow.IsMaximized()) { lWindow.Restore(); }
        else                       { lWindow.Maximize(); }
    }

    void TogglePanelCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        // Not logged here: EditorPanels::SetVisible logs it (also for the window's close button).
        InContext.Panels.SetVisible(InParams.PanelId, !InContext.Panels.IsVisible(InParams.PanelId));
    }

    // =============================================================================
    // Play in editor
    // =============================================================================

    void PlayCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.PIE.Play();
    }

    void TogglePauseCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.PIE.TogglePause();
    }

    void StepCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.PIE.Step();
    }

    void StopCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.PIE.Stop();
    }

    // =============================================================================
    // Map
    // =============================================================================

    void NewMapCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "New Map")) { return; }

        Level* const lLevel = MapOps::ActiveLevel(InContext);
        if (lLevel == nullptr) { return; }

        InContext.Dialogs.SaveFile(
            MakeFileRequest("New Map", InContext.Paths.AssetToAbsolute(OpaaxString("Maps/NewMap.opaaxmap")),
                            "*.opaaxmap", "Opaax Map"),
            [&InContext](const OpaaxString& InPicked)
            {
                NewMapAtCommand{}.Execute(InContext, MapPathParams{InPicked});
            });
    }

    void NewMapAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (!MapOps::CanEdit(InContext, "New Map")) { return; }

        Level* const lLevel = MapOps::ActiveLevel(InContext);
        if (lLevel == nullptr) { return; }

        CreateMapAt(InContext, *lLevel, InParams.AbsPath);
    }

    void OpenMapCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "Open Map")) { return; }

        InContext.Dialogs.OpenFile(
            MakeFileRequest("Open Map", InContext.Paths.AssetToAbsolute(OpaaxString("Maps/")),
                            "*.opaaxmap", "Opaax Map"),
            [&InContext](const OpaaxString& InPicked)
            {
                OpenMapAtCommand{}.Execute(InContext, MapPathParams{InPicked});
            });
    }

    void OpenMapAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (!MapOps::CanEdit(InContext, "Open Map")) { return; }

        // Which map is it? Read from the file's entities (paths come in different forms).
        MapData lData;
        if (!MapFile::Load(InParams.AbsPath, lData))
        {
            OPAAX_LOG(LogEditorCommands, Error, "Open Map FAILED for '{}' — nothing changed",
                      InParams.AbsPath.CStr());
            return;
        }

        const Level* const lLevel = MapOps::ActiveLevel(InContext);

        if (lLevel != nullptr && lLevel->IsMounted(lData.Id))
        {
            // Already in the world: nothing loads, only the cursor moves. The selection is kept, and nothing
            // is at risk (every map keeps its own baseline), so no confirmation.
            InContext.MapDocument.Focus(InParams.AbsPath);
            return;
        }

        OpenStandaloneMap(InContext, InParams.AbsPath, InParams.bDiscardEdits);
    }

    // =========================================================================
    // Entity — thin wrappers over EntityOps, so the Edit menu, the Hierarchy menus and the viewport keys
    // behave the same.
    // The Play-mode check lives here, not in the undo stack (it knows nothing about worlds).
    void UndoCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "Undo")) { return; }

        InContext.Undo.Undo(InContext);
    }

    void RedoCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "Redo")) { return; }

        InContext.Undo.Redo(InContext);
    }

    void CreateEntityCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        // The target map is in the payload; invalid means the focused map (all a menu entry can name).
        // The Hierarchy's header menu passes the clicked map.
        const MapId lMap = InParams.Map.IsValid() ? InParams.Map : InContext.MapDocument.GetMapId();

        EntityOps::Create(InContext, lMap, OpaaxString("Entity"));
    }

    void DeleteSelectedCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::DestroySelected(InContext);
    }

    void DuplicateSelectedCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::Duplicate(InContext, EUndoWorld::Active);
    }

    void CopySelectedCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::Copy(InContext, EUndoWorld::Active);
    }

    void CutSelectedCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::Cut(InContext, EUndoWorld::Active);
    }

    void PasteEntitiesCommand::Execute(EditorContext& InContext, const Params&)
    {
        // The focused map, as Create Entity's menu entry. Paste logs why when it refuses.
        EntityOps::Paste(InContext, EUndoWorld::Active, InContext.MapDocument.GetMapId());
    }

    void RenameSelectedCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        EntityOps::Rename(InContext, InContext.Selection.Get(), InParams.Name);
    }

    void AddComponentCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        EntityOps::AddComponent(InContext, InContext.Selection.Get(), InParams.TypeName);
    }

    void CopyComponentCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        EntityOps::CopyComponent(InContext, InContext.Selection.Get(), InParams.TypeName);
    }

    void PasteComponentCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::PasteComponent(InContext, InContext.Selection.Get());
    }

    void RemoveComponentCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        EntityOps::RemoveComponent(InContext, InContext.Selection.Get(), InParams.TypeName);
    }

    void TransformSelectedCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        EntityOps::TransformSelected(InContext, InParams);
    }

    void FocusSelectedCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::FocusSelected(InContext);
    }

    void GizmoTranslateCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.Gizmo.SetMode(EGizmoMode::Translate);
    }

    void GizmoRotateCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.Gizmo.SetMode(EGizmoMode::Rotate);
    }

    void GizmoScaleCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.Gizmo.SetMode(EGizmoMode::Scale);
    }

    void SaveMapCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "Save Map")) { return; }

        if (!InContext.MapDocument.HasMap())
        {
            SaveMapAsCommand{}.Execute(InContext, NoParams{}); // no file yet: ask where
            return;
        }

        // The focused map (a File menu command). The Hierarchy's per-map Save names its target.
        MapOps::Save(InContext, InContext.MapDocument.GetMapId());
    }

    void InstantiatePrefabAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        // The focused map, as for SaveMapCommand. EntityOps refuses (with a warning) when there is none.
        EntityOps::InstantiatePrefab(InContext, InParams.AbsPath, InContext.MapDocument.GetMapId());
    }

    void CreatePrefabFromSelectionCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "Create Prefab")) { return; }

        if (InContext.Selection.Count() == 0)
        {
            OPAAX_LOG(LogEditorCommands, Warn, "Create Prefab — nothing is selected.");
            return;
        }

        // Default name: the primary entity's name. Only a suggestion the dialog can change.
        OpaaxString lSuggested = OpaaxString("Prefab");
        if (World* const lWorld = InContext.Worlds.GetActiveWorld(); lWorld != nullptr)
        {
            Entity lPrimary{ InContext.Selection.Ids().front(), lWorld };
            if (lPrimary.IsValid()) { lSuggested = lPrimary.Get<EntityMeta>().Name; }
        }

        InContext.Dialogs.SaveFile(
            MakeFileRequest("Create Prefab",
                            InContext.Paths.AssetToAbsolute(
                                OpaaxString("Prefabs/") + lSuggested + OpaaxString(".opaaxprefab")),
                            "*.opaaxprefab", "Opaax Prefab"),
            [&InContext](const OpaaxString& InPicked)
            {
                EntityOps::CreatePrefabFromSelection(InContext, InPicked);
            });
    }

    void RevertToPrefabCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        EntityOps::RevertToPrefab(InContext, InParams.bWholeInstance);
    }

    void OpenPrefabAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (InContext.PrefabDocument.Open(InContext, InParams.AbsPath))
        {
            InContext.Panels.SetVisible(PrefabPanel::PanelID(), true);
        }
    }

    void SavePrefabCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.PrefabDocument.Save(InContext);
    }

    void SavePrefabAsVariantCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!InContext.PrefabDocument.IsOpen()) { return; }

        // "<Base>Variant.opaaxprefab", beside the base.
        const OpaaxString& lBase      = InContext.PrefabDocument.AbsPath();
        const Int32        lExtension = lBase.Find(".opaaxprefab");
        const OpaaxString  lSuggested = (lExtension >= 0 ? lBase.SubString(0, static_cast<Uint32>(lExtension)) : lBase)
                                        + OpaaxString("Variant.opaaxprefab");

        InContext.Dialogs.SaveFile(
            MakeFileRequest("Save As Variant", lSuggested, "*.opaaxprefab", "Opaax Prefab"),
            [&InContext](const OpaaxString& InPicked)
            {
                SavePrefabAsVariantAtCommand{}.Execute(InContext, PrefabPathParams{InPicked});
            });
    }

    void SavePrefabAsVariantAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (!InContext.PrefabDocument.IsOpen())
        {
            OPAAX_LOG(LogEditorCommands, Warn, "Save As Variant ignored — no prefab is open");
            return;
        }

        InContext.PrefabDocument.SaveAsVariant(InContext, InParams.AbsPath);   // logs what it wrote, or why not
    }

    void UndoPrefabCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.PrefabDocument.Undo().Undo(InContext);
    }

    void RedoPrefabCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.PrefabDocument.Undo().Redo(InContext);
    }

    void DeletePrefabSelectionCommand::Execute(EditorContext& InContext, const Params&)
    {
        EditorSelection& lSelection = InContext.PrefabDocument.Selection();
        World* const     lWorld     = InContext.PrefabDocument.GetWorld();

        if (!lSelection.HasSelection() || lWorld == nullptr || lSelection.GetWorld() != lWorld)
        {
            return;   // nothing selected (normal)
        }

        // Copy the handles first (the selection is about to be cleared), with the subtree (undo must
        // restore all of it).
        TDynArray<EntityID> lIds;
        EntityHierarchy::CollectSubtree(*lWorld, lSelection.Ids(), lIds);

        // Captured before destroying.
        EntityDelete lStep{ MapSerializer::CaptureEntities(
            *lWorld, InContext.Engine.GetRegistries().Components(), lIds), EUndoWorld::Prefab };

        lSelection.Clear();

        const Uint64 lCount = EntityOps::DestroyEntities(*lWorld, lIds);

        InContext.PrefabDocument.Undo().Record(Move(lStep));

        OPAAX_LOG(LogEditorCommands, Info, "Deleted {} entity(ies) from the prefab", lCount);
    }

    void CopyPrefabSelectionCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::Copy(InContext, EUndoWorld::Prefab);
    }

    void CutPrefabSelectionCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::Cut(InContext, EUndoWorld::Prefab);
    }

    void PasteIntoPrefabCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::Paste(InContext, EUndoWorld::Prefab, MapId());
    }

    void DuplicatePrefabSelectionCommand::Execute(EditorContext& InContext, const Params&)
    {
        EntityOps::Duplicate(InContext, EUndoWorld::Prefab);
    }

    void SaveMapAsCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "Save Map As")) { return; }

        InContext.Dialogs.SaveFile(
            MakeFileRequest("Save Map As",
                            InContext.MapDocument.HasMap()
                                ? InContext.MapDocument.AbsPath()
                                : InContext.Paths.AssetToAbsolute(OpaaxString("Maps/Untitled.opaaxmap")),
                            "*.opaaxmap", "Opaax Map"),
            [&InContext](const OpaaxString& InPicked)
            {
                SaveMapAsAtCommand{}.Execute(InContext, MapPathParams{InPicked});
            });
    }

    void SaveMapAsAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (!MapOps::CanEdit(InContext, "Save Map As")) { return; }

        const OpaaxString lAssetRel = InContext.Paths.AbsoluteToAsset(InParams.AbsPath);
        if (lAssetRel.IsEmpty())
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' is outside the project's Assets — a level can only name assets of this project",
                      InParams.AbsPath.CStr());
            return;
        }

        Level* const lLevel = MapOps::ActiveLevel(InContext);
        if (lLevel == nullptr) { return; }

        const MapId lMap = InContext.MapDocument.GetMapId();

        OpaaxString lPrevious;
        for (const Level::MountedMap& lMounted : lLevel->GetMountedMaps())
        {
            if (lMounted.Id == lMap) { lPrevious = lMounted.AssetRelPath; break; }
        }

        // The level first: it refuses a file another of its maps uses. Left on the old file, the level would
        // reopen without anything saved from now on.
        if (!lLevel->MoveMap(lMap, lAssetRel))
        {
            return; // Level logged why
        }

        if (!InContext.LevelDocument.SaveMapAs(lMap, InParams.AbsPath, *InContext.Worlds.GetActiveWorld(),
                                               InContext.Engine.GetRegistries().Components()))
        {
            lLevel->MoveMap(lMap, lPrevious);   // nothing written: the level keeps its file
            return;
        }

        // The level file names the new map file at once, as for any change of the level's maps.
        InContext.LevelDocument.SaveManifest(*lLevel);

        // The cursor follows the file just written; the record already moved with it.
        InContext.MapDocument.Focus(InParams.AbsPath);
    }

    // =============================================================================
    // Level — the level file is edited through the world's Level (it loads and unloads the maps).
    // =============================================================================

    void OpenLevelCommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.Dialogs.OpenFile(
            MakeFileRequest("Open Level", InContext.Paths.AssetToAbsolute(OpaaxString("Levels/")),
                            "*.opaaxlevel", "Opaax Level"),
            [&InContext](const OpaaxString& InPicked)
            {
                OpenLevelAtCommand{}.Execute(InContext, LevelPathParams{InPicked});
            });
    }

    void NewLevelCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "New Level")) { return; }

        InContext.Dialogs.SaveFile(
            MakeFileRequest("New Level", InContext.Paths.AssetToAbsolute(OpaaxString("Levels/NewLevel.opaaxlevel")),
                            "*.opaaxlevel", "Opaax Level"),
            [&InContext](const OpaaxString& InPicked)
            {
                NewLevelAtCommand{}.Execute(InContext, NewLevelParams{InPicked});
            });
    }

    void NewLevelAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (!MapOps::CanEdit(InContext, "New Level")) { return; }

        const OpaaxString lLevelRel = InContext.Paths.AbsoluteToAsset(InParams.LevelAbsPath);
        const OpaaxString lMapAbs   = InParams.MapAbsPath.IsEmpty()
                                          ? InContext.Paths.AssetToAbsolute(NewLevelPlan::DefaultMap(lLevelRel))
                                          : InParams.MapAbsPath;
        const OpaaxString lMapRel   = InContext.Paths.AbsoluteToAsset(lMapAbs);

        if (lLevelRel.IsEmpty() || lMapRel.IsEmpty())
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' or its map '{}' is outside the project's Assets — a level and its maps are assets of "
                      "this project", InParams.LevelAbsPath.CStr(), lMapAbs.CStr());
            return;
        }

        if (!NewLevelPlan::HasExtension(lLevelRel, LevelFile::LEVEL_EXTENSION)
            || !NewLevelPlan::HasExtension(lMapRel, MapFile::MAP_EXTENSION))
        {
            OPAAX_LOG(LogEditorCommands, Warn, "New Level needs a '{}' file and a '{}' map: got '{}' and '{}'",
                      LevelFile::LEVEL_EXTENSION, MapFile::MAP_EXTENSION, lLevelRel.CStr(), lMapRel.CStr());
            return;
        }

        // New means new: an existing file is refused (Open Level and Add Map are for those).
        for (const OpaaxString* lPath : { &InParams.LevelAbsPath, &lMapAbs })
        {
            if (InContext.FileSystem.IsPathExist(*lPath))
            {
                OPAAX_LOG(LogEditorCommands, Warn, "'{}' already exists — New Level does not overwrite it",
                          InContext.Paths.AbsoluteToAsset(*lPath).CStr());
                return;
            }
        }

        ReplacingWorld(InContext, InParams.bDiscardEdits, [&InContext, InParams, lLevelRel, lMapAbs, lMapRel]
        {
            // An empty map with its own id, then the level that names it: an ordinary level from the start.
            MapData lMap;
            lMap.Id = MapFile::StemId(lMapAbs);

            const LevelData lLevel = NewLevelPlan::Make(lLevelRel, lMapRel);
            if (!MapFile::Save(lMapAbs, lMap) || !LevelFile::Save(InParams.LevelAbsPath, lLevel))
            {
                return; // the file's writer logged why
            }

            if (InContext.Engine.OpenLevel(WorldSpec{lLevelRel, EWorldMode::Edit}) == nullptr)
            {
                OPAAX_LOG(LogEditorCommands, Error, "Could not open the new level '{}'", lLevelRel.CStr());
                return;
            }

            LevelOps::AdoptOpen(InContext, InParams.LevelAbsPath);
            OPAAX_LOG(LogEditorCommands, Info, "Created level '{}' with its map '{}'",
                      lLevelRel.CStr(), lMapRel.CStr());
        });
    }

    void OpenLevelAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (!MapOps::CanEdit(InContext, "Open Level")) { return; }

        const OpaaxString lAssetRel = InContext.Paths.AbsoluteToAsset(InParams.AbsPath);
        if (lAssetRel.IsEmpty())
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' is outside the project's Assets — a level has to be an asset of this project",
                      InParams.AbsPath.CStr());
            return;
        }

        // Read before the world is replaced: a file that is not a level changes nothing.
        LevelData lData;
        if (!InContext.FileSystem.IsPathExist(InParams.AbsPath) || !LevelFile::Load(InParams.AbsPath, lData))
        {
            OPAAX_LOG(LogEditorCommands, Warn, "'{}' is not a level (missing or unreadable) — nothing changed",
                      lAssetRel.CStr());
            return;
        }

        ReplacingWorld(InContext, InParams.bDiscardEdits, [&InContext, lAssetRel, InParams]
        {
            if (InContext.Engine.OpenLevel(WorldSpec{lAssetRel, EWorldMode::Edit}) == nullptr)
            {
                OPAAX_LOG(LogEditorCommands, Error, "Could not open level '{}'", lAssetRel.CStr());
                return;
            }

            LevelOps::AdoptOpen(InContext, InParams.AbsPath);
        });
    }

    // =============================================================================
    // UI canvas
    // =============================================================================

    void NewUICommand::Execute(EditorContext& InContext, const Params&)
    {
        InContext.Dialogs.SaveFile(
            MakeFileRequest("New UI", InContext.Paths.AssetToAbsolute(OpaaxString("UI/NewUI.opaaxui")),
                            "*.opaaxui", "Opaax UI Canvas"),
            [&InContext](const OpaaxString& InPicked)
            {
                NewUIAtCommand{}.Execute(InContext, UICanvasPathParams{InPicked});
            });
    }

    void NewUIAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (InContext.Paths.AbsoluteToAsset(InParams.AbsPath).IsEmpty())
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' is outside the project's Assets — a game can only load assets of this project",
                      InParams.AbsPath.CStr());
            return;
        }

        // New means new (as NewMapCommand): an existing canvas is not overwritten.
        if (InContext.FileSystem.IsPathExist(InParams.AbsPath))
        {
            OPAAX_LOG(LogEditorCommands, Warn,
                      "'{}' already exists — open it from the Resource Browser instead of overwriting it",
                      InParams.AbsPath.CStr());
            return;
        }

        // Authored at the project's reference height, so the panel shows what the game draws.
        const UICanvasFile::UICanvasDoc lDoc =
            UICanvasFile::MakeEmpty(OpaaxApplication::GetAppService<IProjectManager>().UIReferenceHeight());

        if (!UICanvasFile::Save(InParams.AbsPath, lDoc))
        {
            return;   // UICanvasFile logged why
        }

        // Announced as any new asset is (AssetEditors::Create): the Resource Browser lists it at once.
        ResourceOps::SavedToDisk<AssetResource>(InContext, InParams.AbsPath, UICanvasAsset::StaticClass().GetName());

        const ObjectClassRegistry& lClasses = OpaaxApplication::GetAppService<IEngine>().GetRegistries().ObjectClasses();

        if (InContext.UICanvasDocument.Open(InParams.AbsPath, lClasses))
        {
            InContext.Panels.SetVisible(UICanvasPanel::PanelID(), true);
        }
    }

    void SaveUICommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!InContext.UICanvasDocument.IsOpen())
        {
            OPAAX_LOG(LogEditorCommands, Warn, "Save UI ignored — no UI canvas is open");
            return;
        }

        UICanvasOps::Save(InContext);
    }

    void CloseUICommand::Execute(EditorContext& InContext, const Params&)
    {
        if (UICanvasOps::Close(InContext))
        {
            InContext.Panels.SetVisible(UICanvasPanel::PanelID(), false);
        }
    }

    void DeleteUIWidgetCommand::Execute(EditorContext& InContext, const Params&)
    {
        const TOptional<UIWidgetPath> lSelected = InContext.UICanvasDocument.Selection();
        if (!lSelected.has_value()) { return; }   // nothing selected (normal)

        UICanvasOps::RemoveWidget(InContext, *lSelected);   // the root: the canvas is left empty
    }

    void CopyUIWidgetCommand::Execute(EditorContext& InContext, const Params&)
    {
        UICanvasOps::CopySelected(InContext);
    }

    void CutUIWidgetCommand::Execute(EditorContext& InContext, const Params&)
    {
        UICanvasOps::CutSelected(InContext);
    }

    void PasteUIWidgetCommand::Execute(EditorContext& InContext, const Params&)
    {
        UICanvasOps::PasteFromClipboard(InContext);
    }

    void DuplicateUIWidgetCommand::Execute(EditorContext& InContext, const Params&)
    {
        UICanvasOps::DuplicateSelected(InContext);
    }

    void SaveLevelCommand::Execute(EditorContext& InContext, const Params&)
    {
        Level* const lLevel = MapOps::ActiveLevel(InContext);
        if (lLevel == nullptr || !InContext.LevelDocument.HasLevel())
        {
            OPAAX_LOG(LogEditorCommands, Warn, "Save Level ignored — no level file is open");
            return;
        }

        InContext.LevelDocument.SaveAll(*InContext.Worlds.GetActiveWorld(),
                                        InContext.Engine.GetRegistries().Components(), *lLevel);
    }

    void ResaveLevelCommand::Execute(EditorContext& InContext, const Params&)
    {
        Level* const lLevel = MapOps::ActiveLevel(InContext);
        if (lLevel == nullptr || !InContext.LevelDocument.HasLevel())
        {
            OPAAX_LOG(LogEditorCommands, Warn, "Resave Level ignored — no level file is open");
            return;
        }

        InContext.LevelDocument.SaveAll(*InContext.Worlds.GetActiveWorld(),
                                        InContext.Engine.GetRegistries().Components(), *lLevel,
                                        /*bInEvenUnchanged*/ true);
    }

    void AddMapToLevelCommand::Execute(EditorContext& InContext, const Params&)
    {
        if (!MapOps::CanEdit(InContext, "Add Map")) { return; }

        if (MapOps::ActiveLevel(InContext) == nullptr) { return; }

        InContext.Dialogs.OpenFile(
            MakeFileRequest("Add Map to Level", InContext.Paths.AssetToAbsolute(OpaaxString("Maps/")),
                            "*.opaaxmap", "Opaax Map"),
            [&InContext](const OpaaxString& InPicked)
            {
                AddMapToLevelAtCommand{}.Execute(InContext, MapPathParams{InPicked});
            });
    }

    void AddMapToLevelAtCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        if (!MapOps::CanEdit(InContext, "Add Map")) { return; }

        Level* const lLevel = MapOps::ActiveLevel(InContext);
        if (lLevel == nullptr) { return; }

        AddMapAt(InContext, *lLevel, InParams.AbsPath);
    }

    // =============================================================================
    // Assets
    // =============================================================================

    namespace
    {
        /** The asset a command acts on: its params' path, else the focused asset window's. Empty: none. */
        OpaaxString TargetAsset(EditorContext& InContext, const AssetPathParams& InParams, const char* InCommand)
        {
            if (!InParams.AbsPath.IsEmpty())
            {
                return InParams.AbsPath;
            }

            const AssetDocument* lFocused = InContext.Assets.GetFocused();
            if (lFocused == nullptr)
            {
                OPAAX_LOG(LogEditorCommands, Warn, "{} ignored — no asset window has the focus", InCommand);
                return OpaaxString();
            }

            return lFocused->GetAbsPath();
        }
    }

    void OpenAssetCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        InContext.Assets.Open(InParams.AbsPath);
    }

    void NewAssetCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        const ObjectClass* lClass = InContext.Engine.GetRegistries().ObjectClasses().FindByName(InParams.ClassName);
        if (lClass == nullptr)
        {
            OPAAX_LOG(LogEditorCommands, Warn, "New Asset ignored — no class '{}' is registered", InParams.ClassName);
            return;
        }

        // A class read from files of its own is made by its Create (a UI canvas), named after its label.
        const AssetTypeDesc* const lCreate = InContext.Extensions.AssetTypes().CreateOf(*lClass);
        if (lClass->IsReadFromSourceFiles() && lCreate == nullptr)
        {
            OPAAX_LOG(LogEditorCommands, Warn, "New Asset ignored — '{}' is read from files of its own, and its "
                      "type registers no Create", InParams.ClassName);
            return;
        }

        const OpaaxString lStem = lCreate != nullptr
                                      ? OpaaxString("New") + InContext.Extensions.AssetTypes().LabelOf(*lClass).Replace(" ", "")
                                      : OpaaxString("New") + lClass->GetName().ToString();
        const OpaaxString lExtension = lCreate != nullptr ? lCreate->CreateExtension
                                                          : OpaaxString(AssetFile::ASSET_EXTENSION);

        // New<Name>, then New<Name>1, New<Name>2...: a new asset never replaces a file.
        OpaaxString lPath = PathString::Join(InParams.FolderAbsPath, lStem + lExtension);
        for (Uint32 lNumber = 1; InContext.FileSystem.IsPathExist(lPath) && lNumber < 1000; ++lNumber)
        {
            lPath = PathString::Join(InParams.FolderAbsPath, lStem + OpaaxString::FromUInt(lNumber) + lExtension);
        }

        if (lCreate != nullptr)
        {
            lCreate->Create(InContext, lPath);
            return;
        }

        InContext.Assets.Create(lPath, *lClass);
    }

    void SaveAssetCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        const OpaaxString lPath = TargetAsset(InContext, InParams, "Save Asset");
        if (!lPath.IsEmpty())
        {
            InContext.Assets.Save(lPath);
        }
    }

    void SaveAllAssetsCommand::Execute(EditorContext& InContext, const Params&)
    {
        const Uint32 lSaved = InContext.Assets.SaveAll();
        OPAAX_LOG(LogEditorCommands, Info, "Save All Assets — {} asset(s) written", lSaved);
    }

    void CloseAssetCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        const OpaaxString lPath = TargetAsset(InContext, InParams, "Close Asset");
        if (!lPath.IsEmpty())
        {
            InContext.Assets.Close(lPath);
        }
    }

    void UndoAssetCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        const OpaaxString lPath = TargetAsset(InContext, InParams, "Undo");
        if (!lPath.IsEmpty())
        {
            InContext.Assets.Undo(lPath);
        }
    }

    void DuplicateFileCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        FileOps::Duplicate(InContext, InParams.AbsPath);   // logs what it wrote, or why not
    }

    void MoveFileCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        FileOps::Move(InContext, InParams.AbsPath, InParams.NewAbsPath);
    }

    void DeleteFileCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        FileOps::Delete(InContext, InParams.AbsPath);
    }

    void CopyFilesCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        FileOps::ToClipboard(InContext, InParams.AbsPaths, InParams.bCut);
    }

    void PasteFilesCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        FileOps::Paste(InContext, InParams.FolderAbsPath);
    }

    void RedoAssetCommand::Execute(EditorContext& InContext, const Params& InParams)
    {
        const OpaaxString lPath = TargetAsset(InContext, InParams, "Redo");
        if (!lPath.IsEmpty())
        {
            InContext.Assets.Redo(lPath);
        }
    }
}
