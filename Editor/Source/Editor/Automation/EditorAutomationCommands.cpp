#include "Editor/Automation/EditorAutomationCommands.h"

#include "Achievements/AchievementStorePage.h"
#include "Achievements/Assets/AchievementSchema.h"
#include "Application/Services/IEngine.h"
#include "Application/Services/IPaths.h"
#include "Automation/AutomationRunner.h"
#include "Automation/EngineAutomationCommands.h"
#include "Core/IO/FileSystem.h"
#include "Core/Image/ImageSample.h"
#include "Core/Image/PngWriter.h"
#include "Core/Maths/Maths.h"
#include "Core/String/OpaaxPathString.h"
#include "Core/String/OpaaxStringJson.h"
#include "Core/Tag/OpaaxTag.h"
#include "Editor/Assets/AssetEditors.h"
#include "Editor/Assets/Editors/AchievementSchemaEditor.h"
#include "Editor/Assets/IAssetEditor.h"
#include "Editor/Camera/CameraPreview.hpp"
#include "Editor/Camera/EditorCamera.h"
#include "Editor/Clipboard/EditorClipboard.h"
#include "Editor/Commands/EditorNativeCommands.h"
#include "Editor/Commands/EditorNativeCommandsTags.hpp"
#include "Editor/EditorContext.h"
#include "Editor/EditorLevelDocument.h"
#include "Editor/EditorMapDocument.h"
#include "Editor/EditorUICanvasDocument.h"
#include "Editor/Panels/UICanvasPanel.h"   // ui.close hides it
#include "Editor/Operation/UICanvasOperations.h"
#include "UI/UIWidget.h"
#include "Editor/Extensions/EditorExtensionRegistrar.h"
#include "Editor/Operation/EditorSelection.hpp"
#include "Editor/Operation/EditorViewport.hpp"
#include "Editor/Operation/EntityOps.h"
#include "Editor/Operation/ExportOperations.h"
#include "Editor/Operation/FileNameRules.hpp"
#include "Editor/Operation/FileOperations.h"
#include "Editor/Operation/MapOperations.h"
#include "Editor/Operation/NewLevelPlan.hpp"
#include "Editor/Panels/EditorPanels.h"
#include "Editor/PIE/PlayInEditor.h"
#include "Editor/Export/GameExport.h"
#include "Editor/Prefab/EditorPrefabDocument.h"
#include "Editor/Resources/AssetFileClass.hpp"
#include "Editor/Undo/ComponentUndoables.h"
#include "Editor/Undo/EditorUndo.h"
#include "Editor/Undo/UndoWorld.h"
#include "Editor/UI/EditorInputPrompts.h"
#include "Editor/UI/GuardedEditorDialogs.hpp"
#include "RHI/Framebuffer.h"
#include "Engine/Registries/EngineRegistries.h"
#include "Platform/IFileSystem.h"
#include "Renderer/Camera/CameraManager.h"
#include "Renderer/CameraView.h"
#include "Resources/Asset/AssetFile.h"
#include "Resources/ResourceFormat.h"   // NormalizeExtension
#include "UI/UICanvasFile.h"
#include "World/Entity/Entity.h"
#include "World/Level.h"
#include "World/Prefab/PrefabFile.h"
#include "World/Serialization/MapData.h"
#include "World/Serialization/MapFile.h"
#include "World/World.h"
#include "World/WorldManager.h"

namespace Opaax::Editor::EditorAutomation
{
    namespace
    {
        World* ActiveWorld(EditorContext& InContext, OpaaxString& OutError)
        {
            World* const lWorld = InContext.Worlds.GetActiveWorld();
            if (lWorld == nullptr)
            {
                OutError = "no active world";
            }
            return lWorld;
        }

        /** The active world's mode after a command, so the answer shows what it did. */
        AutomationResult WorldState(EditorContext& InContext)
        {
            const World* lWorld = InContext.Worlds.GetActiveWorld();
            return AutomationResult::Ok(nlohmann::json{
                { "world",  lWorld != nullptr ? nlohmann::json(lWorld->GetName().CStr()) : nlohmann::json() },
                { "mode",   lWorld != nullptr ? nlohmann::json(ToString(lWorld->GetMode())) : nlohmann::json() },
                { "paused", InContext.Worlds.IsPaused() } });
        }

        /** Runs a command that takes no arguments, as a menu entry or a key would. */
        AutomationResult Dispatch(EditorContext& InContext, const OpaaxTag& InTag)
        {
            if (!InContext.Extensions.Commands().Execute(InTag, InContext))
            {
                return AutomationResult::Fail("the command '" + InTag.ToString()
                                              + "' does not exist or takes arguments (see the log)");
            }
            return WorldState(InContext);
        }

        /**
         * InPath made absolute: an engine path ("/Engine/...") under the engine's assets, an absolute one
         * kept, any other under the project's assets. The mount is tested first: on Linux and macOS
         * "/Engine/..." is an absolute path too.
         */
        OpaaxString ToAbsolute(EditorContext& InContext, const OpaaxString& InPath)
        {
            const bool bEnginePath = InPath.StartsWith(ENGINE_MOUNT);
            return (!bEnginePath && PathString::IsAbsolute(InPath)) ? PathString::Generic(InPath)
                                                                    : InContext.Paths.AssetToAbsolute(InPath);
        }

        /** An absolute path from InParams["path"], made as ToAbsolute does. */
        bool AssetPath(EditorContext& InContext, const nlohmann::json& InParams, OpaaxString& OutPath, OpaaxString& OutError)
        {
            const OpaaxString lPath = InParams.value("path", OpaaxString());
            if (lPath.IsEmpty())
            {
                OutError = "\"path\" names the file: relative to the project's assets, /Engine/... for the engine's, or absolute";
                return false;
            }

            OutPath = ToAbsolute(InContext, lPath);
            return true;
        }

        /**
         * A file a New command may write: in the project's assets, with InExtension, not there yet. False
         * (with OutError, naming InKey) otherwise.
         */
        bool NewFilePath(EditorContext& InContext, const OpaaxString& InPath, const char* InKey, const char* InExtension,
                         OpaaxString& OutError)
        {
            const OpaaxString lAssetRel = InContext.Paths.AbsoluteToAsset(InPath);
            if (lAssetRel.IsEmpty())
            {
                OutError = OpaaxString::Format("\"{}\" is outside the project's assets: '{}'", InKey, InPath);
                return false;
            }
            if (!NewLevelPlan::HasExtension(lAssetRel, InExtension))
            {
                OutError = OpaaxString::Format("\"{}\" names a {} file: '{}'", InKey, InExtension, lAssetRel);
                return false;
            }
            if (InContext.FileSystem.IsPathExist(InPath))
            {
                OutError = OpaaxString::Format("'{}' already exists: open it, or name another \"{}\"", lAssetRel, InKey);
                return false;
            }
            return true;
        }

        /** Fails a request that only makes sense while editing. */
        bool IsEditing(EditorContext& InContext, OpaaxString& OutError)
        {
            const World* const lWorld = InContext.Worlds.GetActiveWorld();
            if (lWorld == nullptr || lWorld->GetMode() != EWorldMode::Edit)
            {
                OutError = "the game is playing: stop it first (editor.stop)";
                return false;
            }
            return true;
        }

        /**
         * Opens the level at InPath, losing unsaved changes when InParams["discard"] is true. False (with
         * OutError) when it did not open: refused, Play running, or a file that is not a level.
         */
        bool OpenLevel(EditorContext& InContext, const OpaaxString& InPath, const nlohmann::json& InParams,
                       OpaaxString& OutError)
        {
            if (!IsEditing(InContext, OutError))
            {
                return false;
            }
            if (!InContext.FileSystem.IsPathExist(InPath))
            {
                OutError = "no file at '" + InPath + "'";
                return false;
            }

            InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_OPEN_LEVEL_AT, InContext,
                                                    LevelPathParams{ InPath, InParams.value("discard", false) });
            if (!(InContext.LevelDocument.AbsPath() == InPath))
            {
                OutError = "the level did not open (see the log)";
                return false;
            }
            return true;
        }

        /** InParams["entity"] in the active world. */
        Entity FindEntity(EditorContext& InContext, const nlohmann::json& InParams, OpaaxString& OutError)
        {
            World* const lWorld = ActiveWorld(InContext, OutError);
            return (lWorld != nullptr) ? EngineAutomation::FindEntity(*lWorld, InParams, OutError) : Entity{};
        }

        /**
         * Changes the component InParams describes. In the edit world it is an undo step, as an
         * Inspector edit; in Play the clone is changed directly.
         */
        bool EditComponent(EditorContext& InContext, Entity InEntity, const nlohmann::json& InParams, OpaaxString& OutError)
        {
            const ComponentRegistry& lTypes = InContext.Engine.GetRegistries().Components();

            if (InEntity.GetWorld()->GetMode() != EWorldMode::Edit)
            {
                return EngineAutomation::PatchComponent(InEntity, lTypes, InParams, OutError);
            }

            EntityComponentsEdit lEdit;
            lEdit.Begin(InContext, InEntity, EUndoWorld::Active);
            if (!EngineAutomation::PatchComponent(InEntity, lTypes, InParams, OutError))
            {
                return false;
            }

            if (lEdit.End(InContext))
            {
                InContext.Undo.Record(Move(lEdit));
            }
            InEntity.GetWorld()->MarkChanged();
            return true;
        }

        nlohmann::json Describe(EditorContext& InContext, Entity InEntity)
        {
            return EngineAutomation::DescribeEntity(InEntity, InContext.Engine.GetRegistries().Components(), true);
        }

        /** The Prefab panel's world when InParams["prefab"] is true, else the level's. */
        EUndoWorld ScopeOf(const nlohmann::json& InParams)
        {
            return InParams.value("prefab", false) ? EUndoWorld::Prefab : EUndoWorld::Active;
        }

        /** Fails a copy request that cannot act in InScope now: the level while playing, the prefab when none is open. */
        bool CanCopyIn(EditorContext& InContext, const EUndoWorld InScope, OpaaxString& OutError)
        {
            if (InScope == EUndoWorld::Active)
            {
                return IsEditing(InContext, OutError);
            }
            if (!InContext.PrefabDocument.IsOpen())
            {
                OutError = "no prefab is open in the Prefab panel: open one first (asset.open)";
                return false;
            }
            return true;
        }

        /**
         * Selects InParams["entities"] (ids or names) in InScope's world when given; otherwise its selection
         * stays.
         */
        bool SelectListed(EditorContext& InContext, const EUndoWorld InScope, const nlohmann::json& InParams,
                          OpaaxString& OutError)
        {
            World* const lWorld = UndoWorld(InContext, InScope);
            if (lWorld == nullptr)
            {
                OutError = "no world to select in";
                return false;
            }

            const auto lList = InParams.find("entities");
            if (lList == InParams.end())
            {
                return true;
            }
            if (!lList->is_array())
            {
                OutError = "\"entities\" is a list of ids or names";
                return false;
            }

            EditorSelection& lSelection = UndoSelection(InContext, InScope);
            lSelection.Clear();
            for (const nlohmann::json& lRef : *lList)
            {
                const Entity lEntity = EngineAutomation::FindEntity(*lWorld, nlohmann::json{ { "entity", lRef } }, OutError);
                if (!lEntity.IsValid())
                {
                    return false;
                }
                lSelection.Add(lEntity);
            }
            return true;
        }

        /** What a copy made: {count} entities in all, and the selected copies ({id, name, parent, map}). */
        AutomationResult DescribeCopies(EditorContext& InContext, const EUndoWorld InScope, const Uint64 InCount)
        {
            World* const   lWorld  = UndoWorld(InContext, InScope);
            nlohmann::json lCopies = nlohmann::json::array();
            for (const EntityID lId : UndoSelection(InContext, InScope).Ids())
            {
                nlohmann::json lEntity = EngineAutomation::DescribeEntity(Entity{ lId, lWorld },
                                                                          InContext.Engine.GetRegistries().Components(),
                                                                          false);
                lEntity.erase("components");
                lCopies.push_back(Move(lEntity));
            }
            return AutomationResult::Ok(nlohmann::json{ { "count", InCount }, { "entities", lCopies } });
        }

        /** What a request does instead of a dialog it met, when its command has nothing better to say. */
        constexpr const char* ANSWER_ELSEWHERE = "use a command that takes the path or the answer (commands.list), "
                                                 "or write the file yourself (Docs/AssetFormats.md)";

        /** What a request that would lose unsaved changes does instead of asking. */
        constexpr const char* UNSAVED_CHANGES = "save them first (level.save), or pass \"discard\": true to lose them";

        /** Keeps the dialogs closed for its lifetime, and forgets what an earlier request left unanswered. */
        class UnattendedScope
        {
        public:
            explicit UnattendedScope(GuardedEditorDialogs& InDialogs) : m_Dialogs(InDialogs)
            {
                m_Dialogs.TakeUnanswered();
                m_Dialogs.SetUnattended(true);
            }

            ~UnattendedScope() { m_Dialogs.SetUnattended(false); }

            UnattendedScope(const UnattendedScope&)            = delete;
            UnattendedScope& operator=(const UnattendedScope&) = delete;

        private:
            GuardedEditorDialogs& m_Dialogs;
        };

        /**
         * Registers the editor's commands. Each runs with the dialogs closed: nobody is there to answer
         * them, and an OS dialog would hold the editor. A request that met one did nothing: it fails with
         * what was asked and what to do instead.
         */
        class Commands
        {
        public:
            Commands(ICommandRegistry& InCommands, GuardedEditorDialogs& InDialogs) : m_Commands(InCommands), m_Dialogs(InDialogs) {}

            /** @param InInstead What to do rather than meet a dialog, for this command */
            void Register(const char* InName, const char* InHelp, AutomationHandler InHandler,
                          const char* InInstead = ANSWER_ELSEWHERE)
            {
                Add(CommandSpec(InName, InHelp), Move(InHandler), InInstead);
            }

            /** Register for a command that changes the game as a player could not (CommandSpec::Cheat). */
            void RegisterCheat(const char* InName, const char* InHelp, AutomationHandler InHandler,
                               const char* InInstead = ANSWER_ELSEWHERE)
            {
                Add(CommandSpec(InName, InHelp).Cheat(), Move(InHandler), InInstead);
            }

        private:
            void Add(CommandSpec InSpec, AutomationHandler InHandler, const char* InInstead)
            {
                m_Commands.Add(Move(InSpec),
                    [&lDialogs = m_Dialogs, lHandler = Move(InHandler), InInstead](const nlohmann::json& InParams)
                    {
                        AutomationResult lResult;
                        {
                            UnattendedScope lScope(lDialogs);
                            lResult = lHandler(InParams);
                        }

                        const TDynArray<OpaaxString> lAsked = lDialogs.TakeUnanswered();
                        if (lAsked.empty())
                        {
                            return lResult;
                        }
                        return AutomationResult::Fail("the editor asked \"" + lAsked.front()
                                                      + "\", which a script cannot answer, so nothing was done: "
                                                      + InInstead);
                    });
            }

        private:
            ICommandRegistry&     m_Commands;
            GuardedEditorDialogs& m_Dialogs;
        };

        // =========================================================================
        // Play In Editor, undo and plain commands
        // =========================================================================
        void RegisterEditor(Commands& InCommands, EditorContext& InContext)
        {
            const auto lCommand = [&InCommands, &InContext](const char* InName, const char* InHelp, const OpaaxTag& InTag)
            {
                InCommands.Register(InName, InHelp, [&InContext, InTag](const nlohmann::json&)
                {
                    return Dispatch(InContext, InTag);
                });
            };

            lCommand("editor.play",  "Plays the edit world in the editor (Play In Editor).", Tags::EDITOR_COMMAND_PLAY);
            lCommand("editor.stop",  "Stops playing and returns to the edit world.",         Tags::EDITOR_COMMAND_STOP);
            lCommand("editor.pause", "Pauses the game, or resumes it.",                      Tags::EDITOR_COMMAND_TOGGLE_PAUSE);
            lCommand("editor.step",  "Runs one frame of a paused game.",                     Tags::EDITOR_COMMAND_STEP);
            lCommand("editor.undo",  "Undoes the last edit.",                                Tags::EDITOR_COMMAND_UNDO);
            lCommand("editor.redo",  "Redoes the last undone edit.",                         Tags::EDITOR_COMMAND_REDO);

            InCommands.Register("editor.panel",
                "Shows the panel named {panel} (its window title: \"Camera Preview\"), or hides it with {visible}: "
                "false. Answers {panel, visible}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    const OpaaxString   lName = InParams.value("panel", OpaaxString());
                    const OpaaxStringID lId(lName.CStr());

                    OpaaxString lKnown;
                    bool        bFound = false;
                    for (const OpaaxStringID lPanel : InContext.Panels.GetIds())
                    {
                        bFound = bFound || lPanel == lId;
                        lKnown += (lKnown.IsEmpty() ? "" : ", ") + OpaaxString(lPanel.CStr());
                    }
                    if (!bFound)
                    {
                        return AutomationResult::Fail("no panel named '" + lName + "'; the panels are: " + lKnown);
                    }

                    InContext.Panels.SetVisible(lId, InParams.value("visible", true));
                    return AutomationResult::Ok(nlohmann::json{ { "panel", lName },
                                                                { "visible", InContext.Panels.IsVisible(lId) } });
                });

            InCommands.Register("editor.command",
                "Runs an editor command that takes no arguments by its {tag} (\"Editor.Command.FocusSelected\"...).",
                [&InContext](const nlohmann::json& InParams)
                {
                    const OpaaxString lTag = InParams.value("tag", OpaaxString());
                    if (!OpaaxTag::IsValidTagText(lTag))
                    {
                        return AutomationResult::Fail("\"tag\" is a command tag, like Editor.Command.Undo");
                    }
                    return Dispatch(InContext, OpaaxTag(lTag));
                });

            InCommands.Register("clipboard.get",
                "The clipboard's {text}, and the {kind} of editor copy it holds (Entities, UIWidget...; null for "
                "other text).",
                [&InContext](const nlohmann::json&)
                {
                    const OpaaxString    lText = InContext.Clipboard.GetText();
                    const nlohmann::json lJson = nlohmann::json::parse(ToJsonString(lText), nullptr, false);

                    nlohmann::json lKind;
                    if (lJson.is_object() && lJson.contains(ClipboardPayload::KEY_KIND))
                    {
                        lKind = lJson.at(ClipboardPayload::KEY_KIND);
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "text", lText }, { "kind", lKind } });
                });

            InCommands.Register("clipboard.set", "Puts {text} on the clipboard, as it is (to paste it next).",
                [&InContext](const nlohmann::json& InParams)
                {
                    const auto lText = InParams.find("text");
                    if (lText == InParams.end() || !lText->is_string())
                    {
                        return AutomationResult::Fail("\"text\" is the text to put on the clipboard");
                    }
                    InContext.Clipboard.SetText(lText->get<OpaaxString>());
                    return AutomationResult::Ok();
                });
        }

        // =========================================================================
        // Levels and maps
        // =========================================================================
        void RegisterFiles(Commands& InCommands, EditorContext& InContext)
        {
            InCommands.Register("project.export",
                "Exports the game into the folder {path}: its release build, content and the engine's, ready to run "
                "elsewhere. Answered when done (it takes minutes), with the output's log.",
                [&InContext](const nlohmann::json& InParams)
                {
                    const OpaaxString lPath = InParams.value("path", OpaaxString());
                    if (lPath.IsEmpty() || !ExportOps::Start(InContext, FileSystem::MakeAbsolute(lPath)))
                    {
                        return AutomationResult::Fail("the export did not start (see the log): a folder is needed, and "
                                                      "one export at a time");
                    }

                    AutomationResult lResult;
                    lResult.WaitUntil = [&InContext]() { return !InContext.Export.IsRunning(); };
                    lResult.Answer    = [&InContext]()
                    {
                        const GameExport& lExport = InContext.Export;
                        if (lExport.GetState() != GameExport::EState::Succeeded)
                        {
                            return AutomationResult::Fail("the export failed at '" + lExport.GetFailedStep()
                                                          + "': see " + lExport.GetLog());
                        }
                        return AutomationResult::Ok(nlohmann::json{ { "path", lExport.GetDestination() },
                                                                    { "log", lExport.GetLog() } });
                    };
                    return lResult;
                });

            InCommands.Register("level.open",
                "Opens the level at {path} (relative to the project's assets). Refused when the open level has "
                "unsaved changes, unless {discard} is true.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError) || !OpenLevel(InContext, lPath, InParams, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return WorldState(InContext);
                },
                UNSAVED_CHANGES);

            // Replaces the engine's: the editor plays a level by opening it, then Play In Editor.
            InCommands.RegisterCheat("level.play",
                "Opens the level at {path} (relative to the project's assets) and plays it in the editor; the next "
                "request runs once it plays. Refused when the open level has unsaved changes, unless {discard} is true.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError) || !OpenLevel(InContext, lPath, InParams, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    AutomationResult lResult = Dispatch(InContext, Tags::EDITOR_COMMAND_PLAY);
                    lResult.WaitFrames       = lResult.bOk ? 2u : 0u;
                    return lResult;
                },
                UNSAVED_CHANGES);

            InCommands.Register("map.open",
                "Opens the map at {path} (relative to the project's assets). A map of no open level replaces the "
                "level: refused when it has unsaved changes, unless {discard} is true.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_OPEN_MAP_AT, InContext,
                                                            MapPathParams{ lPath, InParams.value("discard", false) });
                    return WorldState(InContext);
                },
                UNSAVED_CHANGES);

            InCommands.Register("level.new",
                "Creates a level at {path} with one new, empty map ({map}; default: Maps/<the level's name>.opaaxmap) "
                "and opens it for editing. Refuses files that exist; refused when the open level has unsaved changes, "
                "unless {discard} is true.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lLevel;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lLevel, lError) || !IsEditing(InContext, lError)
                        || !NewFilePath(InContext, lLevel, "path", LevelFile::LEVEL_EXTENSION, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const OpaaxString lMapParam = InParams.value("map", OpaaxString());
                    const OpaaxString lMap      = lMapParam.IsEmpty()
                        ? InContext.Paths.AssetToAbsolute(NewLevelPlan::DefaultMap(InContext.Paths.AbsoluteToAsset(lLevel)))
                        : ToAbsolute(InContext, lMapParam);
                    if (!NewFilePath(InContext, lMap, "map", MapFile::MAP_EXTENSION, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_NEW_LEVEL_AT, InContext,
                                                            NewLevelParams{ lLevel, lMap, InParams.value("discard", false) });
                    if (!(InContext.LevelDocument.AbsPath() == lLevel))
                    {
                        return AutomationResult::Fail("the level was not created (see the log)");
                    }

                    AutomationResult lResult = WorldState(InContext);
                    lResult.Value["level"]   = InContext.Paths.AbsoluteToAsset(lLevel).CStr();
                    lResult.Value["map"]     = InContext.Paths.AbsoluteToAsset(lMap).CStr();
                    return lResult;
                },
                UNSAVED_CHANGES);

            InCommands.Register("map.new",
                "Creates an empty map at {path}, adds it to the open level (whose file is saved at once) and focuses "
                "it: entities created next go there. Refuses a file that exists.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError) || !IsEditing(InContext, lError)
                        || !NewFilePath(InContext, lPath, "path", MapFile::MAP_EXTENSION, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    if (!InContext.LevelDocument.HasLevel())
                    {
                        return AutomationResult::Fail("no level file is open to add the map to: open or create one "
                                                      "first (level.open, level.new)");
                    }

                    InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_NEW_MAP_AT, InContext, MapPathParams{ lPath });
                    if (!(InContext.MapDocument.GetMapId() == MapFile::StemId(lPath)))
                    {
                        return AutomationResult::Fail("the map was not created (see the log)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "map", InContext.Paths.AbsoluteToAsset(lPath).CStr() } });
                });

            InCommands.Register("level.info",
                "The open level: its file ({level}; null for a map opened on its own), its maps ({id, path, "
                "persistent, focused, unsaved}), whether anything is {unsaved}, and whether its edits have a step "
                "to undo or redo ({canUndo}, {canRedo}). Entities created next go to the focused map.",
                [&InContext](const nlohmann::json&)
                {
                    OpaaxString lError;
                    if (!IsEditing(InContext, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    World* const lWorld = InContext.Worlds.GetActiveWorld();
                    Level* const lLevel = MapOps::ActiveLevel(InContext);
                    if (lLevel == nullptr)
                    {
                        return AutomationResult::Fail("no level is open: open or create one (level.open, level.new)");
                    }

                    const ComponentRegistry& lTypes      = InContext.Engine.GetRegistries().Components();
                    const MapId              lPersistent = lLevel->GetPersistentMapId();

                    nlohmann::json lMaps = nlohmann::json::array();
                    for (const Level::MountedMap& lMap : lLevel->GetMountedMaps())
                    {
                        lMaps.push_back(nlohmann::json{
                            { "id", lMap.Id.CStr() },
                            { "path", lMap.AssetRelPath.CStr() },
                            { "persistent", lMap.Id == lPersistent },
                            { "focused", lMap.Id == InContext.MapDocument.GetMapId() },
                            { "unsaved", InContext.LevelDocument.IsMapDirty(lMap.Id, *lWorld, lTypes) } });
                    }

                    const OpaaxString& lFile = InContext.LevelDocument.AbsPath();
                    return AutomationResult::Ok(nlohmann::json{
                        { "level", lFile.IsEmpty() ? nlohmann::json()
                                                   : nlohmann::json(InContext.Paths.AbsoluteToAsset(lFile).CStr()) },
                        { "maps", lMaps },
                        { "unsaved", InContext.LevelDocument.IsDirty(*lWorld, lTypes, *lLevel) },
                        { "canUndo", InContext.Undo.CanUndo() },
                        { "canRedo", InContext.Undo.CanRedo() } });
                });

            InCommands.Register("level.save",
                "Saves the open level's changed maps. With {all}: every map and the level file, rewritten in "
                "the current format (after a format change, or for files written by hand).",
                [&InContext](const nlohmann::json& InParams)
                {
                    return Dispatch(InContext, InParams.value("all", false) ? Tags::EDITOR_COMMAND_RESAVE_LEVEL
                                                                             : Tags::EDITOR_COMMAND_SAVE_LEVEL);
                });

            InCommands.Register("map.save",
                "Saves the focused map. With {path}: writes it to that new file instead, which the level names from "
                "then on (its file is saved at once); the old file stays as it was last saved.",
                [&InContext](const nlohmann::json& InParams)
                {
                    // Without a focused map Save would ask where, and nobody would answer.
                    if (!InContext.MapDocument.HasMap())
                    {
                        return AutomationResult::Fail("no map is focused: open a level or a map first (level.open, "
                                                      "map.open)");
                    }
                    if (!InParams.contains("path"))
                    {
                        return Dispatch(InContext, Tags::EDITOR_COMMAND_SAVE_MAP);
                    }

                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError) || !IsEditing(InContext, lError)
                        || !NewFilePath(InContext, lPath, "path", MapFile::MAP_EXTENSION, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_SAVE_MAP_AS_AT, InContext,
                                                            MapPathParams{ lPath });
                    if (!(InContext.MapDocument.AbsPath() == lPath))
                    {
                        return AutomationResult::Fail("the map was not written there (see the log)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "map", InContext.Paths.AbsoluteToAsset(lPath).CStr() } });
                });

            InCommands.Register("map.add",
                "Adds the existing map {path} to the open level (whose file is saved at once): its entities load. "
                "Answers its {map} and map {id}; map.open focuses it.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError) || !IsEditing(InContext, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    if (!InContext.LevelDocument.HasLevel())
                    {
                        return AutomationResult::Fail("no level file is open to add the map to: open or create one "
                                                      "first (level.open, level.new)");
                    }
                    if (!InContext.FileSystem.IsPathExist(lPath))
                    {
                        return AutomationResult::Fail("no file at '" + lPath + "': map.new creates a map");
                    }

                    const OpaaxString  lAssetRel = InContext.Paths.AbsoluteToAsset(lPath);
                    const Level* const lLevel    = MapOps::ActiveLevel(InContext);
                    if (lAssetRel.IsEmpty())
                    {
                        return AutomationResult::Fail("a level only names maps of the project's assets");
                    }
                    if (lLevel == nullptr)
                    {
                        return AutomationResult::Fail("no level is open (see the log)");
                    }

                    // Each reason a level refuses the map, said before trying.
                    for (const OpaaxString& lListed : lLevel->GetData().Maps)
                    {
                        if (lListed == lAssetRel)
                        {
                            return AutomationResult::Fail("'" + lAssetRel + "' is in the level already");
                        }
                    }
                    MapData lData;
                    if (!MapFile::Load(lPath, lData))
                    {
                        return AutomationResult::Fail("'" + lAssetRel + "' is not a map that can be read (see the log)");
                    }
                    for (const Level::MountedMap& lMounted : lLevel->GetMountedMaps())
                    {
                        if (lMounted.Id == lData.Id)
                        {
                            return AutomationResult::Fail("'" + lAssetRel + "' is map '" + lData.Id.CStr()
                                                          + "', which the level has already (in '"
                                                          + lMounted.AssetRelPath.CStr() + "'): a level holds each map once");
                        }
                    }

                    const Uint64 lBefore = lLevel->GetData().MapCount();
                    InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_ADD_MAP_TO_LEVEL_AT, InContext,
                                                            MapPathParams{ lPath });
                    if (lLevel->GetData().MapCount() == lBefore)
                    {
                        return AutomationResult::Fail("the map was not added (see the log)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "map", lAssetRel },
                                                                { "id", lLevel->GetMountedMaps().back().Id.CStr() } });
                });
        }

        // =========================================================================
        // Entities and components
        // =========================================================================
        void RegisterEntities(Commands& InCommands, EditorContext& InContext)
        {
            InCommands.RegisterCheat("entity.create",
                "Creates an entity in the edit world: {name}, {map} (default: the focused one), {components}: "
                "{type: values}. One undo step; returns the entity. A request that fails creates nothing.",
                [&InContext](const nlohmann::json& InParams)
                {
                    const OpaaxString lName = InParams.value("name", OpaaxString("Entity"));
                    const OpaaxString lMap  = InParams.value("map", OpaaxString());
                    const MapId       lOwner = lMap.IsEmpty() ? InContext.MapDocument.GetMapId() : MapId(lMap);

                    const ComponentRegistry& lTypes      = InContext.Engine.GetRegistries().Components();
                    const nlohmann::json     lComponents = InParams.value("components", nlohmann::json::object());
                    OpaaxString              lError;
                    if (!EngineAutomation::CheckComponents(lTypes, lComponents, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    // A field of the wrong type is only found as it loads: the fill then fails and the entity goes.
                    const Entity lEntity = EntityOps::Create(InContext, lOwner, lName, [&](const Entity InEntity)
                    {
                        return EngineAutomation::PatchComponents(InEntity, lTypes, lComponents, lError);
                    });
                    if (!lEntity.IsValid())
                    {
                        return AutomationResult::Fail(lError.IsEmpty()
                            ? OpaaxString("the entity was not created (Play running, or no map: see the log)")
                            : lError);
                    }

                    return AutomationResult::Ok(Describe(InContext, lEntity));
                });

            InCommands.RegisterCheat("entity.destroy", "Destroys {entity} (id or name), as Delete would. Undoable.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString  lError;
                    const Entity lEntity = FindEntity(InContext, InParams, lError);
                    if (!lEntity.IsValid())
                    {
                        return AutomationResult::Fail(lError);
                    }

                    InContext.Selection.Select(lEntity);
                    EntityOps::DestroySelected(InContext);
                    return AutomationResult::Ok();
                });

            InCommands.RegisterCheat("entity.duplicate",
                "Copies {entities} (ids or names; default: the selection), children included, beside the originals, "
                "as Duplicate does: the copies are named anew and selected. Undoable. With {prefab}: true, in the "
                "Prefab panel's prefab. Answers {count} created and the selected copies ({id, name, parent, map}).",
                [&InContext](const nlohmann::json& InParams)
                {
                    const EUndoWorld lScope = ScopeOf(InParams);
                    OpaaxString      lError;
                    if (!CanCopyIn(InContext, lScope, lError) || !SelectListed(InContext, lScope, InParams, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    if (!UndoSelection(InContext, lScope).HasSelection())
                    {
                        return AutomationResult::Fail("nothing is selected: name the \"entities\" to copy");
                    }

                    const Uint64 lCount = EntityOps::Duplicate(InContext, lScope);
                    if (lCount == 0)
                    {
                        return AutomationResult::Fail("nothing was copied (see the log)");
                    }
                    return DescribeCopies(InContext, lScope, lCount);
                });

            InCommands.Register("entity.copy",
                "Puts {entities} (ids or names; default: the selection), children included, on the clipboard, as "
                "Copy does. Allowed while playing. With {prefab}: true, from the Prefab panel's prefab. Answers the "
                "{count} copied.",
                [&InContext](const nlohmann::json& InParams)
                {
                    const EUndoWorld lScope = ScopeOf(InParams);
                    OpaaxString      lError;
                    if (!SelectListed(InContext, lScope, InParams, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const Uint64 lCount = EntityOps::Copy(InContext, lScope);
                    if (lCount == 0)
                    {
                        return AutomationResult::Fail("nothing is selected: name the \"entities\" to copy");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "count", lCount } });
                });

            InCommands.RegisterCheat("entity.cut",
                "Puts {entities} (ids or names; default: the selection), children included, on the clipboard, then "
                "deletes them, as Cut does. Undoable. With {prefab}: true, in the Prefab panel's prefab. Answers the "
                "{count} copied.",
                [&InContext](const nlohmann::json& InParams)
                {
                    const EUndoWorld lScope = ScopeOf(InParams);
                    OpaaxString      lError;
                    if (!CanCopyIn(InContext, lScope, lError) || !SelectListed(InContext, lScope, InParams, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const Uint64 lCount = EntityOps::Cut(InContext, lScope);
                    if (lCount == 0)
                    {
                        return AutomationResult::Fail("nothing is selected: name the \"entities\" to cut");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "count", lCount } });
                });

            InCommands.RegisterCheat("entity.paste",
                "Makes new entities of the clipboard's copy in {map} (default: the focused one), where they were "
                "copied, as Paste does: the copies are named anew and selected. Undoable. With {prefab}: true, into the "
                "Prefab panel's prefab (refused when the copy places that prefab). Answers {count} created and the "
                "selected copies ({id, name, parent, map}).",
                [&InContext](const nlohmann::json& InParams)
                {
                    const EUndoWorld lScope = ScopeOf(InParams);
                    OpaaxString      lError;
                    if (!CanCopyIn(InContext, lScope, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const OpaaxString lMap   = InParams.value("map", OpaaxString());
                    const MapId       lOwner = lMap.IsEmpty() ? InContext.MapDocument.GetMapId() : MapId(lMap);

                    const Uint64 lCount = EntityOps::Paste(InContext, lScope, lOwner, &lError);
                    if (lCount == 0)
                    {
                        return AutomationResult::Fail("nothing was pasted: " + lError);
                    }
                    return DescribeCopies(InContext, lScope, lCount);
                });

            InCommands.Register("entity.select", "Selects {entities} (ids or names); an empty list clears the selection.",
                [&InContext](const nlohmann::json& InParams)
                {
                    InContext.Selection.Clear();

                    nlohmann::json lSelected = nlohmann::json::array();
                    for (const nlohmann::json& lRef : InParams.value("entities", nlohmann::json::array()))
                    {
                        OpaaxString  lError;
                        const Entity lEntity = FindEntity(InContext, nlohmann::json{ { "entity", lRef } }, lError);
                        if (!lEntity.IsValid())
                        {
                            return AutomationResult::Fail(lError);
                        }
                        InContext.Selection.Add(lEntity);
                        lSelected.push_back(Describe(InContext, lEntity).at("id"));
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "selected", lSelected } });
                });

            InCommands.RegisterCheat("component.add", "Adds the component {type} to {entity}, with its defaults. Undoable.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString  lError;
                    const Entity lEntity = FindEntity(InContext, InParams, lError);
                    if (!lEntity.IsValid())
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const OpaaxString lType = InParams.value("type", OpaaxString());
                    if (!EntityOps::AddComponent(InContext, lEntity, OpaaxStringID(lType)))
                    {
                        return AutomationResult::Fail("'" + lType + "' was not added (unknown, or already there)");
                    }
                    return AutomationResult::Ok(Describe(InContext, lEntity));
                });

            InCommands.Register("component.copy",
                "Puts {entity}'s component {type} on the clipboard (its values), as Copy Component does.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString  lError;
                    const Entity lEntity = FindEntity(InContext, InParams, lError);
                    if (!lEntity.IsValid()
                        || !EntityOps::CopyComponent(InContext, lEntity, OpaaxStringID(InParams.value("type", OpaaxString())),
                                                     &lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return AutomationResult::Ok();
                });

            InCommands.Register("component.paste",
                "Pastes the clipboard's component on {entity}: over its own of that type, or added with the copied "
                "values. Undoable. A value the type refuses changes nothing.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString  lError;
                    const Entity lEntity = FindEntity(InContext, InParams, lError);
                    if (!lEntity.IsValid() || !IsEditing(InContext, lError)
                        || !EntityOps::PasteComponent(InContext, lEntity, &lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return AutomationResult::Ok(Describe(InContext, lEntity));
                });

            InCommands.RegisterCheat("component.remove", "Removes the component {type} from {entity}. Undoable.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString  lError;
                    const Entity lEntity = FindEntity(InContext, InParams, lError);
                    if (!lEntity.IsValid())
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const OpaaxString lType = InParams.value("type", OpaaxString());
                    if (!EntityOps::RemoveComponent(InContext, lEntity, OpaaxStringID(lType)))
                    {
                        return AutomationResult::Fail("'" + lType + "' was not removed (absent, or every entity needs it)");
                    }
                    return AutomationResult::Ok(Describe(InContext, lEntity));
                });

            InCommands.RegisterCheat("entity.parent",
                "Puts {entity} (and its children) under {parent} (id or name; empty or absent detaches it), "
                "keeping where it is in the world. Undoable.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString  lError;
                    const Entity lChild = FindEntity(InContext, InParams, lError);
                    if (!lChild.IsValid())
                    {
                        return AutomationResult::Fail(lError);
                    }

                    EntityID lParent = ENTITY_NONE;
                    if (const OpaaxString lRef = InParams.value("parent", OpaaxString()); !lRef.IsEmpty())
                    {
                        const Entity lFound = FindEntity(InContext, nlohmann::json{ { "entity", lRef } }, lError);
                        if (!lFound.IsValid())
                        {
                            return AutomationResult::Fail(lError);
                        }
                        lParent = lFound.GetHandle();
                    }

                    if (!EntityOps::Reparent(InContext, EUndoWorld::Active, lChild.GetHandle(), lParent))
                    {
                        return AutomationResult::Fail("nothing changed (Play running, already there, or a parent "
                                                      "inside its own children: see the log)");
                    }
                    return AutomationResult::Ok(Describe(InContext, lChild));
                });

            InCommands.Register("entity.rename", "Renames {entity} to {name}. Undoable.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString  lError;
                    const Entity lEntity = FindEntity(InContext, InParams, lError);
                    const OpaaxString lName = InParams.value("name", OpaaxString());
                    if (!lEntity.IsValid() || lName.IsEmpty())
                    {
                        return AutomationResult::Fail(lEntity.IsValid() ? "\"name\" is the new name" : lError);
                    }

                    EntityOps::Rename(InContext, lEntity, lName);
                    return AutomationResult::Ok(Describe(InContext, lEntity));
                });

            // Replaces the engine's: in the edit world, an edit is an undo step.
            InCommands.RegisterCheat("component.set",
                "Changes fields of {entity}'s component {type}: {value} is merged into it (added when missing). "
                "Undoable in the edit world. A field of the wrong type changes nothing.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString  lError;
                    const Entity lEntity = FindEntity(InContext, InParams, lError);
                    if (!lEntity.IsValid() || !EditComponent(InContext, lEntity, InParams, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return AutomationResult::Ok(Describe(InContext, lEntity));
                });
        }

        // =========================================================================
        // Prefabs
        // =========================================================================
        void RegisterPrefabs(Commands& InCommands, EditorContext& InContext)
        {
            InCommands.Register("prefab.create",
                "Writes {entities} (ids or names, with their children) as a prefab at {path}, then replaces them "
                "with an instance of it, as Create Prefab does. The file is written at once, outside undo.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    InContext.Selection.Clear();
                    for (const nlohmann::json& lRef : InParams.value("entities", nlohmann::json::array()))
                    {
                        const Entity lEntity = FindEntity(InContext, nlohmann::json{ { "entity", lRef } }, lError);
                        if (!lEntity.IsValid())
                        {
                            return AutomationResult::Fail(lError);
                        }
                        InContext.Selection.Add(lEntity);
                    }

                    if (InContext.Selection.Count() == 0)
                    {
                        return AutomationResult::Fail("\"entities\" lists what goes in the prefab");
                    }
                    if (!EntityOps::CreatePrefabFromSelection(InContext, lPath))
                    {
                        return AutomationResult::Fail("the prefab was not created (Play running, or a path outside the "
                                                      "assets: see the log)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "path", lPath.CStr() } });
                });

            InCommands.RegisterCheat("prefab.place",
                "Places an instance of the prefab at {path} in the focused map, its first entity at {position} "
                "({x, y}; default: where the prefab has it). Undoable; returns the placed entities.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    Vector2F        lAt     = { 0.f, 0.f };
                    const Vector2F* lAtPtr  = nullptr;
                    if (const auto lPosition = InParams.find("position"); lPosition != InParams.end() && lPosition->is_object())
                    {
                        lAt    = Vector2F{ lPosition->value("x", 0.f), lPosition->value("y", 0.f) };
                        lAtPtr = &lAt;
                    }

                    if (EntityOps::InstantiatePrefab(InContext, lPath, InContext.MapDocument.GetMapId(), lAtPtr) == 0)
                    {
                        return AutomationResult::Fail("nothing was placed (Play running, no map, or the prefab did not "
                                                      "load: see the log)");
                    }

                    // The placed entities are the selection.
                    World* const   lWorld  = InContext.Worlds.GetActiveWorld();
                    nlohmann::json lPlaced = nlohmann::json::array();
                    for (const EntityID lId : InContext.Selection.Ids())
                    {
                        const Entity lEntity{ lId, lWorld };
                        lPlaced.push_back(nlohmann::json{ { "id", Describe(InContext, lEntity).at("id") },
                                                          { "name", lEntity.GetName().CStr() } });
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "entities", lPlaced } });
                });

            InCommands.Register("prefab.variant",
                "Writes a variant of the prefab {prefab} at {path}: it inherits everything from it, except "
                "{components} ({type: values}) changed on its {entity} (name or id). Opens it in the Prefab panel; "
                "refuses a file that exists. A type or value it refuses writes nothing and leaves the base as it was.",
                [&InContext](const nlohmann::json& InParams)
                {
                    const OpaaxString lBaseParam = InParams.value("prefab", OpaaxString());
                    if (lBaseParam.IsEmpty())
                    {
                        return AutomationResult::Fail("\"prefab\" names the prefab the variant is made from");
                    }

                    const OpaaxString lBase = ToAbsolute(InContext, lBaseParam);
                    OpaaxString       lPath;
                    OpaaxString       lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)
                        || !NewFilePath(InContext, lPath, "path", PrefabFile::PREFAB_EXTENSION, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    if (!InContext.FileSystem.IsPathExist(lBase))
                    {
                        return AutomationResult::Fail("no prefab at '" + lBase + "'");
                    }

                    // Checked before the prefab opens: a type or value it refuses leaves the Prefab panel as it was.
                    const ComponentRegistry& lTypes      = InContext.Engine.GetRegistries().Components();
                    const nlohmann::json     lComponents = InParams.value("components", nlohmann::json::object());
                    if (!EngineAutomation::CheckComponents(lTypes, lComponents, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    EditorPrefabDocument& lDocument = InContext.PrefabDocument;
                    InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_OPEN_PREFAB_AT, InContext,
                                                            PrefabPathParams{ lBase });
                    if (!(lDocument.AbsPath() == lBase) || lDocument.GetWorld() == nullptr)
                    {
                        return AutomationResult::Fail("the prefab did not open (see the log)");
                    }

                    // The changes are made in the prefab's own world: saved as a variant, they are its overrides.
                    // All or none, so a field that does not load leaves the open prefab as it was read.
                    if (!lComponents.empty())
                    {
                        const Entity lEntity = EngineAutomation::FindEntity(*lDocument.GetWorld(), InParams, lError);
                        if (!lEntity.IsValid())
                        {
                            return AutomationResult::Fail("\"entity\" names the prefab's entity to change: " + lError);
                        }
                        if (!EngineAutomation::PatchComponents(lEntity, lTypes, lComponents, lError))
                        {
                            return AutomationResult::Fail(lError);
                        }
                    }

                    InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_SAVE_PREFAB_AS_VARIANT_AT, InContext,
                                                            PrefabPathParams{ lPath });
                    if (!(lDocument.AbsPath() == lPath))
                    {
                        return AutomationResult::Fail("the variant was not written (see the log)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lPath).CStr() } });
                });
        }

        // =========================================================================
        // UI canvases
        // =========================================================================
        void RegisterUIModifiers(Commands& InCommands, EditorContext& InContext);

        /** The widget named InName in the open canvas, the file's root included; null if none (or empty). */
        UIWidget* FindUIWidget(EditorUICanvasDocument& InDocument, const OpaaxString& InName)
        {
            UIWidget* const lRoot = InDocument.FileRoot();
            return lRoot != nullptr ? lRoot->FindByName(InName) : nullptr;
        }

        void RegisterUI(Commands& InCommands, EditorContext& InContext)
        {
            InCommands.Register("ui.new",
                "Creates an empty UI canvas at {path} (.opaaxui: a root panel at the project's reference height) "
                "and opens it in the UI panel. Its widgets are written in the file (Docs/AssetFormats.md). Refuses "
                "a file that exists.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)
                        || !NewFilePath(InContext, lPath, "path", UICanvasFile::UI_EXTENSION, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    InContext.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_NEW_UI_AT, InContext,
                                                            UICanvasPathParams{ lPath });
                    if (!InContext.FileSystem.IsPathExist(lPath))
                    {
                        return AutomationResult::Fail("the canvas was not written (see the log)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lPath).CStr() } });
                });

            InCommands.Register("ui.widget.add",
                "Adds a widget of {type} (UIPanel, UIText, UIButton...) to the canvas open in the UI panel, under the "
                "widget named {parent} (default: the file's root; on an empty canvas the widget becomes the root), as "
                "the panel's Add does. Undoable. Answers its {name}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    EditorUICanvasDocument& lDocument = InContext.UICanvasDocument;
                    if (!lDocument.IsOpen())
                    {
                        return AutomationResult::Fail("no canvas is open in the UI panel: ui.new makes one");
                    }

                    UIWidgetPath      lParent;
                    const OpaaxString lParentName = InParams.value("parent", OpaaxString());
                    if (!lParentName.IsEmpty())
                    {
                        const UIWidget* lFound = FindUIWidget(lDocument, lParentName);
                        if (lFound == nullptr)
                        {
                            return AutomationResult::Fail("no widget named '" + lParentName + "' (ui.widget.list)");
                        }
                        lParent = *lDocument.PathOf(*lFound);   // found under the root: it has a path
                    }

                    const TOptional<UIWidgetPath> lPath = UICanvasOps::AddWidget(
                        InContext, OpaaxStringID(InParams.value("type", OpaaxString())), lParent);
                    if (!lPath.has_value())
                    {
                        return AutomationResult::Fail("not added: \"type\" names a registered widget class (UIPanel, "
                                                      "UIText...)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "name", lDocument.Resolve(*lPath)->Name } });
                });

            InCommands.Register("ui.close",
                "Closes the canvas open in the UI panel and hides the panel, so its file is free (to delete, to move). "
                "Unsaved changes are refused unless {discard}: true. Answers {closed}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    EditorUICanvasDocument& lDocument = InContext.UICanvasDocument;
                    if (!lDocument.IsOpen())
                    {
                        return AutomationResult::Fail("no canvas is open in the UI panel");
                    }
                    const bool bDiscard = InParams.value("discard", false);
                    if (lDocument.IsDirty() && !bDiscard)
                    {
                        return AutomationResult::Fail("the canvas has unsaved changes: save it (Editor.Command.SaveUI) "
                                                      "or pass \"discard\": true");
                    }

                    UICanvasOps::Close(InContext, /*bInDiscard*/ true);
                    InContext.Panels.SetVisible(UICanvasPanel::PanelID(), false);
                    return AutomationResult::Ok(nlohmann::json{ { "closed", true } });
                });

            InCommands.Register("ui.widget.select",
                "Selects the widget named {name} in the UI panel's canvas, the file's root included (what its copy, "
                "paste and delete act on); an empty name clears the selection.",
                [&InContext](const nlohmann::json& InParams)
                {
                    EditorUICanvasDocument& lDocument = InContext.UICanvasDocument;
                    if (!lDocument.IsOpen())
                    {
                        return AutomationResult::Fail("no canvas is open in the UI panel: ui.new makes one");
                    }

                    const OpaaxString lName = InParams.value("name", OpaaxString());
                    if (lName.IsEmpty())
                    {
                        lDocument.ClearSelection();
                        return AutomationResult::Ok();
                    }

                    const UIWidget* lFound = FindUIWidget(lDocument, lName);
                    if (lFound == nullptr)
                    {
                        return AutomationResult::Fail("no widget named '" + lName + "' (ui.widget.list)");
                    }
                    lDocument.Select(lDocument.PathOf(*lFound));
                    return AutomationResult::Ok();
                });

            InCommands.Register("ui.widget.list",
                "The widgets of the UI panel's canvas, in tree order from the file's root (first, its parent \"\"): "
                "{widgets: [{name, type, parent, interaction, brush, text}]} (brush: what an image or a button draws "
                "now; text: what a text shows now), and the {selected} one's name.",
                [&InContext](const nlohmann::json&)
                {
                    EditorUICanvasDocument& lDocument = InContext.UICanvasDocument;
                    if (!lDocument.IsOpen())
                    {
                        return AutomationResult::Fail("no canvas is open in the UI panel: ui.new makes one");
                    }

                    nlohmann::json lWidgets = nlohmann::json::array();
                    const TFunction<void(const UIWidget&, const OpaaxString&)> lWalk =
                        [&lWidgets, &lWalk](const UIWidget& InWidget, const OpaaxString& InParent)
                    {
                        nlohmann::json lRow{ { "name", InWidget.Name },
                                             { "type", InWidget.GetClass().GetName().CStr() },
                                             { "parent", InParent },
                                             { "interaction", ToString(InWidget.GetInteractionState()) } };
                        if (const OpaaxString lBrush = InWidget.DescribeBrush(); !lBrush.IsEmpty())
                        {
                            lRow["brush"] = lBrush;
                        }
                        if (const TOptional<OpaaxString> lText = InWidget.DescribeText(); lText.has_value())
                        {
                            lRow["text"] = *lText;
                        }
                        lWidgets.push_back(Move(lRow));

                        for (const TStrongObjectPtr<UIWidget>& lChild : InWidget.GetChildren())
                        {
                            lWalk(*lChild, InWidget.Name);
                        }
                    };
                    if (const UIWidget* const lRoot = lDocument.FileRoot())   // none: an empty canvas
                    {
                        lWalk(*lRoot, OpaaxString());
                    }

                    const UIWidget* lSelected = lDocument.SelectedWidget();
                    return AutomationResult::Ok(nlohmann::json{
                        { "widgets", lWidgets },
                        { "selected", lSelected != nullptr ? nlohmann::json(lSelected->Name) : nlohmann::json() } });
                });

            RegisterUIModifiers(InCommands, InContext);
        }

        /** The selected widget of the UI panel's canvas, or null with OutError saying what to do. */
        UIWidget* SelectedUIWidget(EditorContext& InContext, OpaaxString& OutError)
        {
            EditorUICanvasDocument& lDocument = InContext.UICanvasDocument;
            if (!lDocument.IsOpen())
            {
                OutError = "no canvas is open in the UI panel: ui.new makes one";
                return nullptr;
            }
            if (lDocument.SelectedWidget() == nullptr)
            {
                OutError = "no widget is selected: ui.widget.select names one";
                return nullptr;
            }
            return lDocument.SelectedWidget();
        }

        /** A widget's modifiers, in order: class, name, enabled and their fields. */
        nlohmann::json DescribeModifiers(const UIWidget& InWidget)
        {
            nlohmann::json lList = nlohmann::json::array();
            for (const TStrongObjectPtr<UIModifier>& lModifier : InWidget.GetModifiers())
            {
                lList.push_back(nlohmann::json{ { "class",      lModifier->GetClass().GetName().CStr() },
                                                { "name",       lModifier->Name },
                                                { "enabled",    lModifier->bEnabled },
                                                { "properties", lModifier->GetClass().WriteProperties(*lModifier) } });
            }
            return lList;
        }

        void RegisterUIModifiers(Commands& InCommands, EditorContext& InContext)
        {
            InCommands.Register("ui.modifier.add",
                "Adds a modifier of {type} (UITransformModifier...) at the end of the selected widget's list, as the "
                "inspector's Add Modifier does. Undoable. Answers its {index}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lError;
                    if (SelectedUIWidget(InContext, lError) == nullptr) { return AutomationResult::Fail(lError); }

                    const Int32 lIndex = UICanvasOps::AddModifier(InContext, *InContext.UICanvasDocument.Selection(),
                                                                  OpaaxStringID(InParams.value("type", OpaaxString())));
                    if (lIndex < 0)
                    {
                        return AutomationResult::Fail("not added: \"type\" names a registered modifier class "
                                                      "(UITransformModifier...)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "index", lIndex } });
                });

            InCommands.Register("ui.modifier.list",
                "The selected widget's modifiers, in order: {modifiers: [{class, name, enabled, properties}]}.",
                [&InContext](const nlohmann::json&)
                {
                    OpaaxString     lError;
                    const UIWidget* lWidget = SelectedUIWidget(InContext, lError);
                    if (lWidget == nullptr) { return AutomationResult::Fail(lError); }

                    return AutomationResult::Ok(nlohmann::json{ { "modifiers", DescribeModifiers(*lWidget) } });
                });

            InCommands.Register("ui.widget.set",
                "Merges {values} into the selected widget's own fields (\"Style\" on a button, \"Brush\": {\"Frame\": 2} "
                "on an image keeps the brush's other fields), as one undo step. A value of the wrong type changes "
                "nothing. Answers its {brush} (what it draws now, an image or a button).",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString     lError;
                    const UIWidget* lWidget = SelectedUIWidget(InContext, lError);
                    if (lWidget == nullptr) { return AutomationResult::Fail(lError); }

                    const auto lValues = InParams.find("values");
                    if (lValues == InParams.end() || !lValues->is_object())
                    {
                        return AutomationResult::Fail("\"values\" is an object of the fields to change");
                    }

                    if (!UICanvasOps::SetWidget(InContext, *InContext.UICanvasDocument.Selection(), *lValues, &lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "brush", lWidget->DescribeBrush() } });
                });

            InCommands.Register("ui.modifier.set",
                "Merges {values} into the fields of the selected widget's modifier at {index} (\"Pose\": {\"Rotation\": "
                "30} keeps the pose's other fields), as one undo step. A value of the wrong type changes nothing.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString     lError;
                    const UIWidget* lWidget = SelectedUIWidget(InContext, lError);
                    if (lWidget == nullptr) { return AutomationResult::Fail(lError); }

                    const auto lValues = InParams.find("values");
                    if (lValues == InParams.end() || !lValues->is_object())
                    {
                        return AutomationResult::Fail("\"values\" is an object of the fields to change");
                    }

                    if (!UICanvasOps::SetModifier(InContext, *InContext.UICanvasDocument.Selection(),
                                                  InParams.value("index", 0u), *lValues, &lError))
                    {
                        return AutomationResult::Fail(lError + " (ui.modifier.list)");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "modifiers", DescribeModifiers(*lWidget) } });
                });

            InCommands.Register("ui.modifier.remove",
                "Removes the selected widget's modifier at {index}. Undoable.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lError;
                    if (SelectedUIWidget(InContext, lError) == nullptr) { return AutomationResult::Fail(lError); }

                    if (!UICanvasOps::RemoveModifier(InContext, *InContext.UICanvasDocument.Selection(),
                                                     InParams.value("index", 0u)))
                    {
                        return AutomationResult::Fail("the selected widget has no modifier at that index (ui.modifier.list)");
                    }
                    return AutomationResult::Ok();
                });

            InCommands.Register("ui.preview.play",
                "Plays the UI panel's preview ({on}: true, the default) as the game would: ticked, Show tweens "
                "played, the pointer routed to it; false stops it, everything back at rest. Answers {playing}, "
                "whether the document is {dirty} (a play never makes it so) and the {sounds} files it keeps loaded "
                "(0 once stopped).",
                [&InContext](const nlohmann::json& InParams)
                {
                    EditorUICanvasDocument& lDocument = InContext.UICanvasDocument;
                    if (!lDocument.IsOpen())
                    {
                        return AutomationResult::Fail("no canvas is open in the UI panel: asset.open opens one");
                    }

                    lDocument.SetPreviewPlaying(InParams.value("on", true));
                    return AutomationResult::Ok(nlohmann::json{ { "playing", lDocument.IsPreviewPlaying() },
                                                                { "dirty", lDocument.IsDirty() },
                                                                { "sounds", lDocument.GetHeldSoundCount() } });
                });

            InCommands.Register("ui.preview.hover",
                "Puts the playing preview's pointer over the widget named {widget} (its hit area's centre), as a "
                "mouse over the image would. Answers the {hovered} widget's name and its {interaction} state.",
                [&InContext](const nlohmann::json& InParams)
                {
                    EditorUICanvasDocument& lDocument = InContext.UICanvasDocument;
                    if (!lDocument.IsOpen() || !lDocument.IsPreviewPlaying())
                    {
                        return AutomationResult::Fail("the UI panel's preview is not playing: ui.preview.play starts it");
                    }

                    const OpaaxString lName   = InParams.value("widget", OpaaxString());
                    UIWidget* const   lWidget = lName.IsEmpty() ? nullptr : FindUIWidget(lDocument, lName);
                    if (lWidget == nullptr)
                    {
                        return AutomationResult::Fail("no widget named '" + lName + "' (ui.widget.list)");
                    }

                    UICanvas&      lCanvas = lDocument.GetCanvas();
                    const Vector2F lAt     = lWidget->GetHitTransform().TransformPoint(lWidget->GetBounds().Center);
                    lCanvas.RoutePointer(UIPointerEvent{ EUIPointerEventType::Move, lAt, EUIPointerButton::None });

                    const UIWidget* lHovered = lCanvas.GetHovered();
                    return AutomationResult::Ok(nlohmann::json{
                        { "hovered", lHovered != nullptr ? nlohmann::json(lHovered->Name) : nlohmann::json() },
                        { "interaction", ToString(lWidget->GetInteractionState()) } });
                });

            InCommands.Register("ui.preview.state",
                "Shows the widget named {widget} in {state} (Normal, Hovered, Pressed, Focused, Disabled) whatever the "
                "pointer does, as the UI panel's Preview state; \"Live\" gives it back to the pointer. Runtime only: "
                "nothing saved changes, and stopping the preview clears it. Answers its {interaction} and {brush}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    EditorUICanvasDocument& lDocument = InContext.UICanvasDocument;
                    if (!lDocument.IsOpen())
                    {
                        return AutomationResult::Fail("no canvas is open in the UI panel: asset.open opens one");
                    }

                    const OpaaxString lName   = InParams.value("widget", OpaaxString());
                    UIWidget* const   lWidget = lName.IsEmpty() ? nullptr : FindUIWidget(lDocument, lName);
                    if (lWidget == nullptr)
                    {
                        return AutomationResult::Fail("no widget named '" + lName + "' (ui.widget.list)");
                    }

                    const OpaaxString lStateName = InParams.value("state", OpaaxString("Live"));
                    TOptional<EUIInteractionState> lState;
                    if (lStateName != OpaaxString("Live"))
                    {
                        constexpr EUIInteractionState STATES[] = { EUIInteractionState::Normal, EUIInteractionState::Hovered,
                                                                   EUIInteractionState::Pressed, EUIInteractionState::Focused,
                                                                   EUIInteractionState::Disabled };
                        for (const EUIInteractionState lCandidate : STATES)
                        {
                            if (lStateName == OpaaxString(ToString(lCandidate))) { lState = lCandidate; }
                        }
                        if (!lState.has_value())
                        {
                            return AutomationResult::Fail("state is Live, Normal, Hovered, Pressed, Focused or Disabled, not '"
                                                          + lStateName + "'");
                        }
                    }

                    lWidget->SetPreviewState(lState);
                    return AutomationResult::Ok(nlohmann::json{ { "interaction", ToString(lWidget->GetInteractionState()) },
                                                                { "brush", lWidget->DescribeBrush() } });
                });

            InCommands.Register("ui.preview.device",
                "The device the UI panel's preview shows the prompts for, as its toolbar's choice: {device} "
                "KeyboardMouse, Xbox, PlayStation or Switch; left out, nothing changes. Answers {device}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    EditorInputPrompts& lPrompts = InContext.InputPrompts;

                    const OpaaxString lName = InParams.value("device", OpaaxString(ToString(lPrompts.GetDevice())));
                    for (const EUIPreviewDevice lDevice : TEnumValues<EUIPreviewDevice>::Values)
                    {
                        if (lName == ToString(lDevice))
                        {
                            lPrompts.SetDevice(lDevice);
                            return AutomationResult::Ok(nlohmann::json{ { "device", lName } });
                        }
                    }
                    return AutomationResult::Fail("device is KeyboardMouse, Xbox, PlayStation or Switch, not '" + lName + "'");
                });

            InCommands.Register("ui.modifier.move",
                "Moves the selected widget's modifier at {index} by {delta} places (-1: up; clamped). List order is "
                "the order poses apply in. Undoable.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lError;
                    if (SelectedUIWidget(InContext, lError) == nullptr) { return AutomationResult::Fail(lError); }

                    if (!UICanvasOps::MoveModifier(InContext, *InContext.UICanvasDocument.Selection(),
                                                   InParams.value("index", 0u), InParams.value("delta", 0)))
                    {
                        return AutomationResult::Fail("nothing moved: no modifier at that index, or already at that end");
                    }
                    return AutomationResult::Ok();
                });
        }

        // =========================================================================
        // Assets
        // =========================================================================

        /** What an open asset shows: its file, class, values, and whether they are saved. */
        nlohmann::json DescribeAsset(EditorContext& InContext, const AssetDocument& InDocument)
        {
            const EditorUndo* lHistory = InContext.Assets.FindHistory(InDocument.GetAbsPath());

            return nlohmann::json{
                { "path",           InContext.Paths.AbsoluteToAsset(InDocument.GetAbsPath()).CStr() },
                { "class",          InDocument.GetClassName().CStr() },
                { "open",           true },
                { "known",          InDocument.IsClassKnown() },
                { "fromSourceFile", InDocument.IsFromSourceFile() },
                { "unsaved",        InDocument.IsDirty() },
                { "canUndo",        lHistory != nullptr && lHistory->CanUndo() },
                { "canRedo",        lHistory != nullptr && lHistory->CanRedo() },
                { "properties",     InDocument.GetProperties() } };
        }

        /**
         * What a double-click on the asset at InAbsPath does when its class opens in a document of its own
         * (a prefab); null when it opens in an asset window.
         */
        const FAssetActivate* OwnDocumentOf(EditorContext& InContext, const OpaaxString& InAbsPath, OpaaxStringID& OutClass)
        {
            const ObjectClassRegistry& lClasses = InContext.Engine.GetRegistries().ObjectClasses();
            OutClass = FindAssetClass(InAbsPath, &lClasses);

            const ObjectClass* lClass = OutClass.IsValid() ? lClasses.FindByName(OutClass) : nullptr;
            return lClass != nullptr ? InContext.Extensions.AssetTypes().ActivateOf(*lClass) : nullptr;
        }

        /** InParams["path"] opened in its window. Null (with OutError) when it is not an asset that opens. */
        AssetDocument* OpenAsset(EditorContext& InContext, const nlohmann::json& InParams, OpaaxString& OutError)
        {
            OpaaxString lPath;
            if (!AssetPath(InContext, InParams, lPath, OutError))
            {
                return nullptr;
            }
            if (!InContext.FileSystem.IsPathExist(lPath))
            {
                OutError = "no file at '" + lPath + "'";
                return nullptr;
            }
            if (OpaaxStringID lClass; OwnDocumentOf(InContext, lPath, lClass) != nullptr)
            {
                OutError = "'" + lPath + "' is a " + lClass.CStr() + ", which opens in a document of its own, not in "
                           "an asset window: asset.open opens it there";
                return nullptr;
            }
            if (!InContext.Assets.Open(lPath, &OutError))
            {
                return nullptr;
            }
            return InContext.Assets.Find(lPath);
        }

        void RegisterAssets(Commands& InCommands, EditorContext& InContext)
        {
            InCommands.Register("asset.classes",
                "The asset classes a project can make: {classes: [{name, label, category, properties}]}, each with "
                "its properties at their default values.",
                [&InContext](const nlohmann::json&)
                {
                    const ObjectClassRegistry& lClasses = InContext.Engine.GetRegistries().ObjectClasses();
                    const AssetTypeRegistry&   lTypes   = InContext.Extensions.AssetTypes();

                    nlohmann::json lList = nlohmann::json::array();
                    for (const ObjectClass* lClass : lClasses.GetClassesOf(Asset::StaticClass(), /*bInConcreteOnly*/ true))
                    {
                        // Read from files of its own: made by adding such a file, not by asset.new.
                        if (lClass->IsReadFromSourceFiles())
                        {
                            continue;
                        }

                        lList.push_back(nlohmann::json{
                            { "name",       lClass->GetName().CStr() },
                            { "label",      lTypes.LabelOf(*lClass).CStr() },
                            { "category",   lTypes.CategoryOf(*lClass).CStr() },
                            { "properties", lClass->WriteProperties(*lClass->GetDefaultObject()) } });
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "classes", lList } });
                });

            InCommands.Register("asset.new",
                "Creates an asset of {class} at {path} (.opaaxasset), every field at its default, then sets "
                "{properties} if given, saves and opens it. A class read from files of its own is made as the "
                "Resource Browser's New Asset makes it ({path} in its extension: a UI Canvas's .opaaxui) and answers "
                "{path, class, document: true}. Refuses a file that exists.",
                [&InContext](const nlohmann::json& InParams)
                {
                    const OpaaxString  lClassName = InParams.value("class", OpaaxString());
                    const ObjectClass* lClass =
                        InContext.Engine.GetRegistries().ObjectClasses().FindByName(OpaaxStringID::Find(lClassName));
                    if (lClass == nullptr)
                    {
                        return AutomationResult::Fail("\"class\" names a registered asset class (asset.classes lists them): '"
                                                      + lClassName + "'");
                    }

                    // A class read from files of its own: made by its type's Create, in its extension.
                    const AssetTypeDesc* const lCreate = InContext.Extensions.AssetTypes().CreateOf(*lClass);
                    const OpaaxString lExtension = lCreate != nullptr ? lCreate->CreateExtension
                                                                      : OpaaxString(AssetFile::ASSET_EXTENSION);

                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)
                        || !NewFilePath(InContext, lPath, "path", lExtension.CStr(), lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    if (lCreate != nullptr)
                    {
                        if (!lCreate->Create(InContext, lPath))
                        {
                            return AutomationResult::Fail("the file was not written (see the log)");
                        }
                        return AutomationResult::Ok(nlohmann::json{
                            { "path",     InContext.Paths.AbsoluteToAsset(lPath).CStr() },
                            { "class",    lClass->GetName().CStr() },
                            { "document", true } });
                    }
                    if (lClass->IsReadFromSourceFiles())
                    {
                        return AutomationResult::Fail("'" + lClassName + "' is read from files of its own, and its type "
                                                      "registers no Create");
                    }

                    if (!InContext.Assets.Create(lPath, *lClass, &lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    if (const auto lProperties = InParams.find("properties"); lProperties != InParams.end())
                    {
                        if (!InContext.Assets.Edit(lPath, *lProperties, &lError) || !InContext.Assets.Save(lPath))
                        {
                            return AutomationResult::Fail("created, but its properties were refused: " + lError);
                        }
                    }

                    return AutomationResult::Ok(DescribeAsset(InContext, *InContext.Assets.Find(lPath)));
                });

            InCommands.Register("asset.open",
                "Opens the asset at {path} in a window of its own (or brings its window forward): {path, class, "
                "properties, unsaved, canUndo, canRedo}. A class with a document of its own opens there, as a "
                "double-click does (a prefab in the Prefab panel): {path, class, document: true}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    OpaaxStringID lClass;
                    if (const FAssetActivate* lActivate = InContext.FileSystem.IsPathExist(lPath)
                                                              ? OwnDocumentOf(InContext, lPath, lClass) : nullptr)
                    {
                        if (!(*lActivate)(InContext, lPath))
                        {
                            return AutomationResult::Fail("'" + lPath + "' did not open (see the log)");
                        }

                        return AutomationResult::Ok(nlohmann::json{
                            { "path",     InContext.Paths.AbsoluteToAsset(lPath).CStr() },
                            { "class",    lClass.CStr() },
                            { "document", true } });
                    }

                    const AssetDocument* lDocument = OpenAsset(InContext, InParams, lError);
                    return lDocument != nullptr ? AutomationResult::Ok(DescribeAsset(InContext, *lDocument))
                                                : AutomationResult::Fail(lError);
                });

            InCommands.Register("asset.get",
                "The asset at {path}: its class and values. Those of its window when it is open (unsaved changes "
                "included), else those of its file.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    if (const AssetDocument* lOpen = InContext.Assets.Find(lPath))
                    {
                        return AutomationResult::Ok(DescribeAsset(InContext, *lOpen));
                    }

                    // A file of a class's own format (a .png): its class, from its extension.
                    const OpaaxStringID lExtension = NormalizeExtension(PathString::Extension(lPath));
                    if (lExtension != NormalizeExtension(AssetFile::ASSET_EXTENSION))
                    {
                        const ObjectClass* lClass =
                            InContext.Engine.GetRegistries().ObjectClasses().FindBySourceExtension(lExtension);
                        if (lClass == nullptr || !InContext.FileSystem.IsPathExist(lPath))
                        {
                            return AutomationResult::Fail("no asset file at '" + lPath + "'");
                        }

                        return AutomationResult::Ok(nlohmann::json{
                            { "path",           InContext.Paths.AbsoluteToAsset(lPath).CStr() },
                            { "class",          lClass->GetName().CStr() },
                            { "open",           false },
                            { "fromSourceFile", true },
                            { "properties",     nlohmann::json::object() } });
                    }

                    AssetFile::Contents lContents;
                    if (!AssetFile::Load(lPath, lContents))
                    {
                        return AutomationResult::Fail("no asset file at '" + lPath + "' (see the log)");
                    }

                    return AutomationResult::Ok(nlohmann::json{
                        { "path",           InContext.Paths.AbsoluteToAsset(lPath).CStr() },
                        { "class",          lContents.Class.CStr() },
                        { "open",           false },
                        { "fromSourceFile", false },
                        { "properties",     lContents.Properties } });
                });

            InCommands.Register("asset.preview",
                "What the window of the asset at {path} previews (a material): {width, height} of the preview, "
                "sample {colors, mean, min, max, x, y, width, height} of a part of it (as frame.sample reads a frame: "
                "{x, y, width, height} in pixels from its top-left, a 40 pixel square at its centre by default), "
                "and what the window shows (a material: shader, compiled, error, paramErrors, fields [{field, "
                "label}], previewTexture, worldTimeRuns, lit). {png} also writes the preview to that file. The "
                "window must be open and drawn once (wait a frame after asset.open).",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const IAssetEditor* lEditor = InContext.Assets.FindEditor(lPath);
                    if (lEditor == nullptr)
                    {
                        return AutomationResult::Fail("'" + lPath + "' is not open: asset.open it first");
                    }

                    IFramebuffer* lPreview = lEditor->GetPreview();
                    TDynArray<Uint8> lPixels;
                    if (lPreview == nullptr || !lPreview->ReadPixels(lPixels))
                    {
                        return AutomationResult::Fail("the window of '" + lPath + "' has no preview yet (one that "
                                                      "has one draws it the frame after it is shown: wait a frame)");
                    }

                    const Uint32 lWidth  = lPreview->GetWidth();
                    const Uint32 lHeight = lPreview->GetHeight();

                    ImageSample::Rect lArea;
                    lArea.Width  = InParams.value("width", 40);
                    lArea.Height = InParams.value("height", 40);
                    lArea.X      = InParams.value("x", static_cast<Int32>(lWidth / 2) - lArea.Width / 2);
                    lArea.Y      = InParams.value("y", static_cast<Int32>(lHeight / 2) - lArea.Height / 2);

                    ImageSample::Result lSample;
                    if (!ImageSample::Measure(lPixels.data(), lWidth, lHeight, lArea, lSample, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    if (InParams.contains("png"))
                    {
                        const OpaaxString lPng = InParams.value("png", OpaaxString());
                        if (lPng.IsEmpty() || !PngWriter::Write(lPng, lWidth, lHeight, 4, lPixels.data()))
                        {
                            return AutomationResult::Fail("the preview could not be written to '" + lPng + "'");
                        }
                    }

                    nlohmann::json lAnswer = lEditor->DescribeView();
                    lAnswer["path"]   = InContext.Paths.AbsoluteToAsset(lPath).CStr();
                    lAnswer["width"]  = lWidth;
                    lAnswer["height"] = lHeight;
                    lAnswer["sample"] = nlohmann::json{
                        { "colors", lSample.Colors },
                        { "mean",   { lSample.Mean[0], lSample.Mean[1], lSample.Mean[2], lSample.Mean[3] } },
                        { "min",    { lSample.Min[0], lSample.Min[1], lSample.Min[2], lSample.Min[3] } },
                        { "max",    { lSample.Max[0], lSample.Max[1], lSample.Max[2], lSample.Max[3] } },
                        { "x",      lSample.Area.X },
                        { "y",      lSample.Area.Y },
                        { "width",  lSample.Area.Width },
                        { "height", lSample.Area.Height } };
                    return AutomationResult::Ok(Move(lAnswer));
                });

            InCommands.Register("asset.set",
                "Changes the asset at {path}: {properties} merged into its values (opened first if needed), as one "
                "undo step, not saved (asset.save). A value of the wrong type changes nothing.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString          lError;
                    const AssetDocument* lDocument = OpenAsset(InContext, InParams, lError);
                    if (lDocument == nullptr)
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const auto lProperties = InParams.find("properties");
                    if (lProperties == InParams.end() || !lProperties->is_object())
                    {
                        return AutomationResult::Fail("\"properties\" is an object of the values to change");
                    }

                    if (!InContext.Assets.Edit(lDocument->GetAbsPath(), *lProperties, &lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return AutomationResult::Ok(DescribeAsset(InContext, *lDocument));
                });

            const auto lStep = [&InCommands, &InContext](const char* InName, const char* InHelp, const bool bInUndo)
            {
                InCommands.Register(InName, InHelp, [&InContext, bInUndo](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const AssetDocument* lDocument = InContext.Assets.Find(lPath);
                    if (lDocument == nullptr)
                    {
                        return AutomationResult::Fail("the asset is not open (asset.open)");
                    }

                    if (bInUndo) { InContext.Assets.Undo(lPath); }
                    else         { InContext.Assets.Redo(lPath); }
                    return AutomationResult::Ok(DescribeAsset(InContext, *lDocument));
                });
            };
            lStep("asset.undo", "Undoes the last change to the open asset at {path} (its own history).", true);
            lStep("asset.redo", "Redoes the last undone change to the open asset at {path}.", false);

            InCommands.Register("asset.duplicate",
                "Copies the file at {path}, as saved, beside it under the next free name, as the Resource Browser's "
                "Duplicate does; a map gets its own map id and entity guids. Answers the copy's {path}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const OpaaxString lCopy = FileOps::Duplicate(InContext, lPath, &lError);
                    if (lCopy.IsEmpty())
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lCopy).CStr() } });
                });

            // Files as the Resource Browser handles them, without its questions (a script has nobody to
            // answer): the paths naming a moved file are rewritten, the open documents reloaded.
            InCommands.Register("file.rename",
                "Renames the file or folder at {path} to {name} in its folder (a file keeps its extension), and "
                "rewrites the paths that named it. Answers the new {path} and how many files were {rewritten}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)) { return AutomationResult::Fail(lError); }

                    OpaaxString lName = InParams.value("name", OpaaxString());
                    const bool  bFolder = InContext.FileSystem.IsPathExist(lPath) && FileSystem::IsDirectory(lPath);

                    // "Hud.opaaxui" and "Hud" both name Hud.opaaxui.
                    const OpaaxString lExtension = PathString::Extension(lPath).ToString();
                    if (!bFolder && !lExtension.IsEmpty() && lName.GetLength() > lExtension.GetLength()
                        && FileNameRules::EqualsIgnoreCase(OpaaxStringView(lName).SubString(lName.GetLength() - lExtension.GetLength()),
                                                           OpaaxStringView(lExtension)))
                    {
                        lName = lName.SubString(0, lName.GetLength() - lExtension.GetLength());
                    }

                    const OpaaxString            lNew   = FileOps::RenamedPath(lPath, lName, bFolder);
                    const TDynArray<OpaaxString> lUsers = FileOps::FindReferencers(InContext, lPath);
                    if (!FileOps::MoveNow(InContext, lPath, lNew, &lError)) { return AutomationResult::Fail(lError); }

                    return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lNew).CStr() },
                                                                { "rewritten", lUsers.size() } });
                });

            InCommands.Register("file.move",
                "Moves the file or folder at {path} into the folder {to}, under its name, and rewrites the paths that "
                "named it. Answers the new {path}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)) { return AutomationResult::Fail(lError); }

                    const OpaaxString lTo = InParams.value("to", OpaaxString());
                    if (lTo.IsEmpty()) { return AutomationResult::Fail("\"to\" names the folder it goes into"); }

                    const OpaaxString lNew = PathString::Join(ToAbsolute(InContext, lTo), PathString::FileName(lPath).ToString());
                    if (!FileOps::MoveNow(InContext, lPath, lNew, &lError)) { return AutomationResult::Fail(lError); }

                    return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lNew).CStr() } });
                });

            InCommands.Register("file.copy",
                "Copies the file at {path} into the folder {to} (of the project's assets), under its name or the next "
                "free one, as the Resource Browser's Copy and Paste do. Answers the copy's {path}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)) { return AutomationResult::Fail(lError); }

                    const OpaaxString lTo = InParams.value("to", OpaaxString());
                    if (lTo.IsEmpty()) { return AutomationResult::Fail("\"to\" names the folder the copy goes into"); }

                    const OpaaxString lCopy = FileOps::CopyInto(InContext, lPath, ToAbsolute(InContext, lTo), &lError);
                    if (lCopy.IsEmpty()) { return AutomationResult::Fail(lError); }

                    return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lCopy).CStr() } });
                });

            InCommands.Register("file.delete",
                "Sends the file or folder at {path} to the trash (the Recycle Bin on Windows). Answers how many files "
                "still name it ({references}).",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)) { return AutomationResult::Fail(lError); }

                    const TDynArray<OpaaxString> lUsers = FileOps::FindReferencers(InContext, lPath);
                    if (!FileOps::DeleteNow(InContext, lPath, &lError)) { return AutomationResult::Fail(lError); }

                    return AutomationResult::Ok(nlohmann::json{ { "references", lUsers.size() } });
                });

            InCommands.Register("file.newFolder",
                "Makes a folder in the folder {path} (of the project's assets), named {name} (\"New Folder\" when "
                "left out) or the next free name there. Answers its {path}.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)) { return AutomationResult::Fail(lError); }

                    const OpaaxString lFolder = FileOps::NewFolder(InContext, lPath,
                                                                   InParams.value("name", OpaaxString("New Folder")), &lError);
                    if (lFolder.IsEmpty()) { return AutomationResult::Fail(lError); }

                    return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lFolder).CStr() } });
                });

            InCommands.Register("file.references",
                "The data files that name the file or folder at {path} (levels, maps, prefabs, canvases, assets, "
                "configs, the project file): {files}, by asset path where they have one.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError)) { return AutomationResult::Fail(lError); }

                    nlohmann::json lFiles = nlohmann::json::array();
                    for (const OpaaxString& lFile : FileOps::FindReferencers(InContext, lPath))
                    {
                        const OpaaxString lAsset = InContext.Paths.AbsoluteToAsset(lFile);
                        lFiles.push_back(ToJsonString(lAsset.IsEmpty() ? lFile : lAsset));
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "files", lFiles } });
                });

            InCommands.Register("asset.copy",
                "Puts the values of the asset at {path} (opened first if needed) on the clipboard, with its class.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString          lError;
                    const AssetDocument* lDocument = OpenAsset(InContext, InParams, lError);
                    if (lDocument == nullptr || !InContext.Assets.CopyValues(lDocument->GetAbsPath(), &lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return AutomationResult::Ok();
                });

            InCommands.Register("asset.achievements.copy",
                "Copies what a store's portal asks for from the Achievement Schema at {path}, as its Store pages' "
                "buttons do: with {id}, that stat's API Name or that achievement's {field} (ApiName, DisplayName, "
                "Description, ProgressStat; ApiName by default); without, the whole checklist. {store}: Steam by "
                "default. Answers the {text} copied.",
                [&InContext](const nlohmann::json& InParams)
                {
                    using namespace AchievementStorePage;

                    OpaaxString          lError;
                    const AssetDocument* lDocument = OpenAsset(InContext, InParams, lError);
                    if (lDocument == nullptr)
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const AchievementSchema* lSchema = Cast<AchievementSchema>(lDocument->GetAsset());
                    if (lSchema == nullptr)
                    {
                        return AutomationResult::Fail("'" + lDocument->GetAbsPath() + "' is not an Achievement Schema");
                    }

                    EOnlineBackend lStore = EOnlineBackend::Steam;
                    if (InParams.contains("store"))
                    {
                        const OpaaxString lName   = InParams.value("store", OpaaxString()).ToLower();
                        bool              bKnown  = false;
                        for (const EOnlineBackend lCandidate : TEnumValues<EOnlineBackend>::Values)
                        {
                            if (HasPortal(lCandidate) && lName == OpaaxString(ToString(lCandidate)).ToLower())
                            {
                                lStore = lCandidate;
                                bKnown = true;
                            }
                        }
                        if (!bKnown)
                        {
                            return AutomationResult::Fail("\"store\" is a store with a portal: Steam");
                        }
                    }

                    const OpaaxString lId = InParams.value("id", OpaaxString());
                    OpaaxString       lWhat;
                    OpaaxString       lText;
                    if (lId.IsEmpty())
                    {
                        lWhat = OpaaxString("the checklist");
                        lText = Checklist(lSchema->Stats, lSchema->Achievements, lStore);
                    }
                    else if (const AchievementDefinition* lAchievement = lSchema->FindAchievement(lId))
                    {
                        EAchievementField lField = EAchievementField::ApiName;
                        if (InParams.contains("field") && !ParseAchievementField(InParams.value("field", OpaaxString()), lField))
                        {
                            return AutomationResult::Fail("\"field\" is ApiName, DisplayName, Description or ProgressStat");
                        }
                        lWhat = OpaaxString::Format("{}'s {}", lId.CStr(), ToString(lField));
                        lText = AchievementFieldText(*lAchievement, lSchema->Stats, lStore, lField);
                    }
                    else if (const StatDefinition* lStat = lSchema->FindStat(lId))
                    {
                        lWhat = OpaaxString::Format("stat {}'s API Name", lId.CStr());
                        lText = StatApiName(*lStat, lStore);
                    }
                    else
                    {
                        return AutomationResult::Fail("no stat or achievement '" + lId + "' in the schema");
                    }

                    if (lText.IsEmpty())
                    {
                        return AutomationResult::Fail(lWhat + " is empty: nothing to copy");
                    }

                    AchievementSchemaEditor::Copy(InContext, lWhat, lText);
                    return AutomationResult::Ok(nlohmann::json{ { "text", lText } });
                });

            InCommands.Register("asset.paste",
                "Gives the asset at {path} (opened first if needed) the copied values, as one undo step, not saved. "
                "Only values copied from an asset of the same class are taken.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString          lError;
                    const AssetDocument* lDocument = OpenAsset(InContext, InParams, lError);
                    if (lDocument == nullptr || !InContext.Assets.PasteValues(lDocument->GetAbsPath(), &lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    return AutomationResult::Ok(DescribeAsset(InContext, *lDocument));
                });

            InCommands.Register("asset.save",
                "Writes the open asset at {path} and reloads it, so a playing game reads the new values.",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const AssetDocument* lDocument = InContext.Assets.Find(lPath);
                    if (lDocument == nullptr)
                    {
                        return AutomationResult::Fail("the asset is not open (asset.open, asset.set)");
                    }
                    if (!InContext.Assets.Save(lPath))
                    {
                        return AutomationResult::Fail("the asset was not written (a class no module registered is "
                                                      "read-only; see the log)");
                    }
                    return AutomationResult::Ok(DescribeAsset(InContext, *lDocument));
                });

            InCommands.Register("asset.close",
                "Closes the window of the asset at {path}. Unsaved changes are refused unless \"discard\": true. "
                "With \"asWindow\": true it closes during the next frame, as the window's close button does "
                "(unsaved changes are refused).",
                [&InContext](const nlohmann::json& InParams)
                {
                    OpaaxString lPath;
                    OpaaxString lError;
                    if (!AssetPath(InContext, InParams, lPath, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    if (InParams.value("asWindow", false))
                    {
                        const AssetDocument* lDocument = InContext.Assets.Find(lPath);
                        if (lDocument == nullptr)
                        {
                            return AutomationResult::Fail("the asset is not open: open it first (asset.open)");
                        }
                        if (lDocument->IsDirty())
                        {
                            return AutomationResult::Fail("the asset has unsaved changes: save them first (asset.save)");
                        }

                        InContext.Assets.RequestClose(lPath);
                        return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lPath).CStr() } });
                    }

                    if (!InContext.Assets.Close(lPath, InParams.value("discard", false)))
                    {
                        return AutomationResult::Fail("the asset has unsaved changes: save them first (asset.save), or "
                                                      "pass \"discard\": true to lose them");
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "path", InContext.Paths.AbsoluteToAsset(lPath).CStr() } });
                },
                "save the asset first (asset.save), or pass \"discard\": true to lose its changes");

            InCommands.Register("asset.list",
                "The open assets: {assets: [{path, class, unsaved, ...}]}, in the order they were opened.",
                [&InContext](const nlohmann::json&)
                {
                    nlohmann::json lList = nlohmann::json::array();
                    for (const AssetDocument* lDocument : InContext.Assets.GetOpen())
                    {
                        nlohmann::json lEntry = DescribeAsset(InContext, *lDocument);
                        lEntry.erase("properties");
                        lList.push_back(Move(lEntry));
                    }
                    return AutomationResult::Ok(nlohmann::json{ { "assets", lList } });
                });
        }
    }

    namespace
    {
        // =========================================================================
        // Cameras: the editor's, and the preview
        // =========================================================================
        nlohmann::json ViewToJson(const CameraView& InView)
        {
            return nlohmann::json{ { "x", InView.Position.x }, { "y", InView.Position.y }, { "size", InView.OrthoSize },
                                   { "rotation", InView.Rotation } };
        }

        /** The viewport's size in pixels, or false (with OutError) before the viewport was drawn. */
        bool ViewportSize(EditorContext& InContext, Vector2F& OutSize, OpaaxString& OutError)
        {
            if (!InContext.Viewport.IsValid())
            {
                OutError = "the viewport has not been drawn yet: wait a frame (frames.wait)";
                return false;
            }
            OutSize = InContext.Viewport.GetSizePx();
            return true;
        }

        /** A viewport pixel from {x, y} in InParams, or the viewport's centre. */
        Vector2F ViewportPoint(const nlohmann::json& InParams, const Vector2F& InViewportPx)
        {
            return Vector2F{ InParams.value("x", InViewportPx.x * 0.5f), InParams.value("y", InViewportPx.y * 0.5f) };
        }

        /**
         * The editor camera as commands answer it: its view, the viewport, whether it frames the active
         * world (an Edit world), and with InAnchor the world point under that viewport pixel.
         */
        nlohmann::json EditorCameraToJson(EditorContext& InContext, const Vector2F& InViewportPx,
                                          const TOptional<Vector2F>& InAnchor = NullOpt)
        {
            const EditorCamera& lCamera = InContext.Camera;
            const CameraView    lView{ lCamera.GetPosition(), lCamera.GetOrthoSize() };

            nlohmann::json lAnswer = ViewToJson(lView);
            lAnswer["viewport"] = { { "width", InViewportPx.x }, { "height", InViewportPx.y } };
            lAnswer["framing"]  = InContext.PIE.IsEdit();
            if (InAnchor.has_value())
            {
                const Vector2F lUnder = ScreenToWorld(lView, InViewportPx, *InAnchor);
                lAnswer["under"] = { { "x", lUnder.x }, { "y", lUnder.y } };
            }
            return lAnswer;
        }

        void RegisterCamera(Commands& InCommands, EditorContext& InContext)
        {
            InCommands.Register("editor.camera",
                "The editor's camera, which frames the edit world: {x, y, size, viewport (width, height in pixels), "
                "framing (it frames the active world: not while playing)}; with a viewport pixel {x, y} (from the "
                "top left), also {under}: the world point under it.",
                [&InContext](const nlohmann::json& InParams)
                {
                    Vector2F    lViewport;
                    OpaaxString lError;
                    if (!ViewportSize(InContext, lViewport, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const bool bPoint = InParams.contains("x") || InParams.contains("y");
                    return AutomationResult::Ok(EditorCameraToJson(
                        InContext, lViewport, bPoint ? TOptional<Vector2F>(ViewportPoint(InParams, lViewport)) : NullOpt));
                });

            InCommands.Register("editor.camera.set",
                "Places the editor's camera: {x, y} (world units) and {size} (OrthoSize, clamped to the editor's "
                "range); a value left out is kept. Answers as editor.camera.",
                [&InContext](const nlohmann::json& InParams)
                {
                    Vector2F    lViewport;
                    OpaaxString lError;
                    if (!ViewportSize(InContext, lViewport, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    EditorCamera&  lCamera = InContext.Camera;
                    const Vector2F lAt{ InParams.value("x", lCamera.GetPosition().x), InParams.value("y", lCamera.GetPosition().y) };
                    lCamera.Set(lAt, InParams.value("size", lCamera.GetOrthoSize()));
                    return AutomationResult::Ok(EditorCameraToJson(InContext, lViewport));
                });

            InCommands.Register("editor.camera.pan",
                "Pans the editor's camera as a drag of {dx, dy} viewport pixels would: the content follows the "
                "drag. Answers as editor.camera.",
                [&InContext](const nlohmann::json& InParams)
                {
                    Vector2F    lViewport;
                    OpaaxString lError;
                    if (!ViewportSize(InContext, lViewport, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    InContext.Camera.Pan(Vector2F{ InParams.value("dx", 0.f), InParams.value("dy", 0.f) }, lViewport);
                    return AutomationResult::Ok(EditorCameraToJson(InContext, lViewport));
                });

            InCommands.Register("editor.camera.zoom",
                "Zooms the editor's camera by {wheel} steps (positive zooms in) at the viewport pixel {x, y} (the "
                "centre by default), as the mouse wheel there does: the world point under it stays. Answers as "
                "editor.camera, {under} the point at that pixel and {shift} how far it moved (0).",
                [&InContext](const nlohmann::json& InParams)
                {
                    Vector2F    lViewport;
                    OpaaxString lError;
                    if (!ViewportSize(InContext, lViewport, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    EditorCamera&  lCamera = InContext.Camera;
                    const Vector2F lAnchor = ViewportPoint(InParams, lViewport);
                    const Vector2F lBefore = ScreenToWorld(CameraView{ lCamera.GetPosition(), lCamera.GetOrthoSize() },
                                                           lViewport, lAnchor);

                    lCamera.ZoomAtCursor(InParams.value("wheel", 0.f), lAnchor, lViewport);

                    const Vector2F lAfter = ScreenToWorld(CameraView{ lCamera.GetPosition(), lCamera.GetOrthoSize() },
                                                          lViewport, lAnchor);
                    nlohmann::json lAnswer = EditorCameraToJson(InContext, lViewport, lAnchor);
                    lAnswer["shift"] = Maths::Max(Maths::Abs(lAfter.x - lBefore.x), Maths::Abs(lAfter.y - lBefore.y));
                    return AutomationResult::Ok(lAnswer);
                });

            InCommands.Register("editor.viewport",
                "The level viewport: {width, height} in pixels, the active world's {view} (x, y, size), and "
                "{outline}: the selection outline's box drawn on the last frame (x, y its centre, width, height, "
                "world units; null when nothing is outlined) with {fromView}, its centre from the view's centre "
                "(constant for an entity the camera follows).",
                [&InContext](const nlohmann::json&)
                {
                    Vector2F    lViewport;
                    OpaaxString lError;
                    World* const lWorld = ActiveWorld(InContext, lError);
                    if (lWorld == nullptr || !ViewportSize(InContext, lViewport, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const CameraView&          lView     = lWorld->GetCameraView();
                    const TOptional<Bounds2D>& lOutlined = InContext.Viewport.GetOutlined();

                    nlohmann::json lAnswer{ { "width", lViewport.x }, { "height", lViewport.y }, { "view", ViewToJson(lView) },
                                            { "outline", nullptr }, { "fromView", nullptr } };
                    if (lOutlined.has_value())
                    {
                        lAnswer["outline"]  = { { "x", lOutlined->Center.x }, { "y", lOutlined->Center.y },
                                                { "width", lOutlined->HalfExtent.x * 2.f },
                                                { "height", lOutlined->HalfExtent.y * 2.f } };
                        lAnswer["fromView"] = { { "x", lOutlined->Center.x - lView.Position.x },
                                                { "y", lOutlined->Center.y - lView.Position.y } };
                    }
                    return AutomationResult::Ok(lAnswer);
                });

            InCommands.Register("editor.camera.focus",
                "Frames the selection with the editor's camera, as Focus Selected (F) does. Fails while playing (the "
                "game's camera frames a Play world) or with nothing selected. Answers as editor.camera.",
                [&InContext](const nlohmann::json&)
                {
                    Vector2F    lViewport;
                    OpaaxString lError;
                    if (!ViewportSize(InContext, lViewport, lError))
                    {
                        return AutomationResult::Fail(lError);
                    }
                    if (!InContext.PIE.IsEdit())
                    {
                        return AutomationResult::Fail("a playing world is framed by its own camera: stop first (editor.stop)");
                    }
                    if (!InContext.Selection.HasSelection())
                    {
                        return AutomationResult::Fail("nothing is selected: select what to frame first (entity.select)");
                    }

                    EntityOps::FocusSelected(InContext);
                    return AutomationResult::Ok(EditorCameraToJson(InContext, lViewport));
                });

            InCommands.Register("editor.camera.preview",
                "The camera the Camera Preview panel shows: {camera: {name, id} (null when none), drawn (it was "
                "drawn last frame: the panel is open), view (x, y, size, as drawn), world (the world's view that "
                "frame), live (it frames the playing world), gap (the largest difference between view and world; 0 "
                "when the preview shows the camera framing the world)}. Select a camera to preview it.",
                [&InContext](const nlohmann::json&)
                {
                    OpaaxString  lError;
                    World* const lWorld = ActiveWorld(InContext, lError);
                    if (lWorld == nullptr)
                    {
                        return AutomationResult::Fail(lError);
                    }

                    const CameraPreview& lPreview = InContext.Preview;
                    const Entity         lCamera{ lPreview.GetCamera(), lWorld };
                    if (lPreview.GetCamera() == ENTITY_NONE || !lCamera.IsValid())
                    {
                        return AutomationResult::Ok(nlohmann::json{ { "camera", nullptr }, { "drawn", false } });
                    }

                    // The camera that framed the playing world on the last frame drawn.
                    const CameraManager* lCameras = InContext.Engine.GetCameras();
                    const CameraFrame*   lFrame   = lCameras != nullptr ? &lCameras->GetLastFrame() : nullptr;
                    const bool           bLive    = lWorld->GetMode() == EWorldMode::Play && lFrame != nullptr
                                                    && lFrame->World == lWorld->GetHandle()
                                                    && lFrame->Resolution.Count > 0
                                                    && lFrame->Resolution.Entity == lCamera.GetHandle();

                    const CameraView& lDrawn = lPreview.GetDrawnView();
                    const CameraView& lSeen  = lWorld->GetCameraView();
                    const float       lGap   = Maths::Max(Maths::Max(Maths::Abs(lDrawn.Position.x - lSeen.Position.x),
                                                                     Maths::Abs(lDrawn.Position.y - lSeen.Position.y)),
                                                          Maths::Max(Maths::Abs(lDrawn.OrthoSize - lSeen.OrthoSize),
                                                                     Maths::Abs(lDrawn.Rotation - lSeen.Rotation)));

                    return AutomationResult::Ok(nlohmann::json{
                        { "camera", { { "name", lCamera.GetName() }, { "id", lCamera.GetGuid().ToString() } } },
                        { "drawn",  lPreview.WasSubmitted() },
                        { "view",   ViewToJson(lDrawn) },
                        { "world",  ViewToJson(lSeen) },
                        { "live",   bLive },
                        { "gap",    lGap } });
                });
        }
    }

    void Register(ICommandRegistry& InCommands, EditorContext& InContext, GuardedEditorDialogs& InDialogs)
    {
        Commands lCommands(InCommands, InDialogs);
        RegisterEditor(lCommands, InContext);
        RegisterFiles(lCommands, InContext);
        RegisterEntities(lCommands, InContext);
        RegisterPrefabs(lCommands, InContext);
        RegisterUI(lCommands, InContext);
        RegisterAssets(lCommands, InContext);
        RegisterCamera(lCommands, InContext);
    }
}
