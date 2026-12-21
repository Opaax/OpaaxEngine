#include "Automation/SaveAutomationCommands.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IEngine.h"
#include "Application/Services/ISaveStorage.h"
#include "Core/IO/FileIO.h"
#include "Core/String/OpaaxStringJson.h"
#include "Engine/GameInstance/GameInstance.h"
#include "Engine/GameInstance/GameInstanceManager.h"
#include "Engine/Registries/EngineRegistries.h"
#include "Object/ObjectClassRegistry.h"
#include "Save/SaveFileDecoder.h"
#include "Save/SaveGame.h"
#include "Save/SaveGameFile.h"
#include "Save/SaveGameSubsystem.h"
#include "Save/SaveKey.h"
#include "Save/SaveProtection.h"

namespace Opaax::SaveAutomation
{
    namespace
    {
        /** The slot InParams names, or empty with OutError saying what to give. */
        OpaaxString SlotOf(const nlohmann::json& InParams, OpaaxString& OutError)
        {
            const OpaaxString lSlot = InParams.value("slot", OpaaxString());
            if (!ISaveStorage::IsValidSlotName(lSlot))
            {
                OutError = lSlot.IsEmpty()
                               ? OpaaxString("give the {slot} (save.list lists them)")
                               : "'" + lSlot + "' is not a slot name: 1 to 64 letters, digits, '_' or '-'";
                return OpaaxString();
            }
            return lSlot;
        }

        /** InNames as "A, B, C". */
        OpaaxString JoinNames(const TDynArray<const char*>& InNames)
        {
            OpaaxString lJoined;
            for (const char* lName : InNames)
            {
                if (!lJoined.IsEmpty()) { lJoined += ", "; }
                lJoined += lName;
            }
            return lJoined;
        }

        /** Whether the file at InPath is encrypted and signed, as it is on the disk. */
        bool IsFileProtected(const OpaaxString& InPath)
        {
            TDynArray<Uint8> lBytes;
            return FileIO::ReadAllBytes(InPath, lBytes) && !lBytes.empty()
                && SaveProtection::IsProtected(OpaaxStringView(reinterpret_cast<const char*>(lBytes.data()),
                                                               static_cast<Uint32>(lBytes.size())));
        }

        /** Waits for the running game's background saves, so the files hold everything it asked for. */
        void FlushGameSaves(IEngine& InEngine)
        {
            if (GameInstance* const lGame = InEngine.GetGameInstances().GetGameInstance())
            {
                if (SaveGameSubsystem* const lSaves = lGame->GetSubsystems().GetSubsystem<SaveGameSubsystem>())
                {
                    lSaves->Flush();
                }
            }
        }
    }

    void Register(ICommandRegistry& InCommands, IEngine& InEngine)
    {
        InCommands.Add("save.list", "The player's save slots: {folder, slots}.",
            [&InEngine](const nlohmann::json&)
            {
                FlushGameSaves(InEngine);
                return List(OpaaxApplication::GetAppService<ISaveStorage>());
            });

        InCommands.Add(CommandSpec("save.get",
            "A slot's save: {slot} answers {slot, path, class, classVersion, protected, properties}.")
                .Param("slot", ECommandParamType::String, "the slot"),
            [&InEngine](const nlohmann::json& InParams)
            {
                FlushGameSaves(InEngine);
                return Get(OpaaxApplication::GetAppService<ISaveStorage>(), InParams);
            });

        InCommands.Add(CommandSpec("save.set",
            "Writes a slot: {slot, class, properties} as the game writes a save of that class (its defaults, "
            "properties merged), or {slot, text} written as given. Answers {slot, path}.")
                .Param("slot", ECommandParamType::String, "the slot")
                .Param("class", ECommandParamType::String, "the save's class").Optional()
                .Param("properties", ECommandParamType::Any, "a JSON object merged over the class defaults").Optional()
                .Param("text", ECommandParamType::String, "the file's text, written as given").Optional().Cheat(),
            [&InEngine](const nlohmann::json& InParams)
            {
                FlushGameSaves(InEngine);
                return Set(OpaaxApplication::GetAppService<ISaveStorage>(), InEngine.GetRegistries().ObjectClasses(),
                           InParams);
            });

        InCommands.Add(CommandSpec("save.clear", "Deletes a slot's save, {slot}, or every one, {all: true}. Answers {deleted}.")
                .Param("slot", ECommandParamType::String, "the slot").Optional()
                .Param("all", ECommandParamType::Bool, "true deletes every slot").Optional().Cheat(),
            [&InEngine](const nlohmann::json& InParams)
            {
                FlushGameSaves(InEngine);
                return Clear(OpaaxApplication::GetAppService<ISaveStorage>(), InParams);
            });

        InCommands.Add(CommandSpec("save.decode",
            "Any save file of this game as JSON, a player's protected one too: {path} answers {path, save}; with "
            "{out}, writes the JSON there and answers {path, out}.")
                .Param("path", ECommandParamType::String, "the .opaaxsave file")
                .Param("out", ECommandParamType::String, "the file to write").Optional().DevOnly(),
            [](const nlohmann::json& InParams) { return Decode(SaveKey::Get(), InParams); });
    }

    AutomationResult List(const ISaveStorage& InStorage)
    {
        nlohmann::json lSlots = nlohmann::json::array();
        for (const OpaaxString& lSlot : InStorage.ListSlots())
        {
            lSlots.push_back(lSlot);
        }

        return AutomationResult::Ok(nlohmann::json{ { "folder", InStorage.GetSaveDirectory() }, { "slots", lSlots } });
    }

    AutomationResult Get(const ISaveStorage& InStorage, const nlohmann::json& InParams)
    {
        OpaaxString       lError;
        const OpaaxString lSlot = SlotOf(InParams, lError);
        if (lSlot.IsEmpty())
        {
            return AutomationResult::Fail(lError);
        }

        const OpaaxString lPath = InStorage.GetSlotPath(lSlot);

        OpaaxString       lText;
        const ESaveResult lRead = InStorage.Read(lSlot, lText);
        if (lRead == ESaveResult::Missing)
        {
            return AutomationResult::Fail("slot '" + lSlot + "' has no save (save.list lists the slots)");
        }
        if (lRead != ESaveResult::Ok)
        {
            return AutomationResult::Fail("slot '" + lSlot + "' could not be read (" + ToString(lRead) + ", '" + lPath
                                          + "')");
        }

        SaveGameFile::Contents lContents;
        if (SaveGameFile::Parse(lText, lContents, &lError) != ESaveResult::Ok)
        {
            return AutomationResult::Fail("slot '" + lSlot + "' does not hold a save this engine reads: " + lError
                                          + " ('" + lPath + "')");
        }

        return AutomationResult::Ok(nlohmann::json{
            { "slot",         lSlot },
            { "path",         lPath },
            { "class",        lContents.Class.CStr() },
            { "classVersion", lContents.ClassVersion },
            { "protected",    IsFileProtected(lPath) },
            { "properties",   lContents.Properties } });
    }

    AutomationResult Set(ISaveStorage& InStorage, const ObjectClassRegistry& InClasses, const nlohmann::json& InParams)
    {
        OpaaxString       lError;
        const OpaaxString lSlot = SlotOf(InParams, lError);
        if (lSlot.IsEmpty())
        {
            return AutomationResult::Fail(lError);
        }

        OpaaxString lText;

        // Written as given: how a test hands the game an old or broken file.
        if (const auto lRaw = InParams.find("text"); lRaw != InParams.end())
        {
            if (!lRaw->is_string())
            {
                return AutomationResult::Fail("{text} is the file's text, a string");
            }
            lText = lRaw->get<OpaaxString>();
        }
        else
        {
            const OpaaxString  lClassName = InParams.value("class", OpaaxString());
            const ObjectClass* lClass     = lClassName.IsEmpty() ? nullptr : InClasses.FindByName(OpaaxStringID(lClassName));
            if (lClass == nullptr || lClass->IsAbstract() || !lClass->IsChildOf(SaveGame::StaticClass()))
            {
                return AutomationResult::Fail("give the {class} of the save, a SaveGame class the game registers, "
                                              "or the file's {text}");
            }

            const nlohmann::json lProperties = InParams.value("properties", nlohmann::json::object());
            if (!lProperties.is_object())
            {
                return AutomationResult::Fail("{properties} is an object: {\"Name\": value}");
            }

            // A misspelt name would be dropped without a word: refused instead.
            const TDynArray<const char*> lNames = lClass->GetPropertyNames();
            for (const auto& [lKey, lValue] : lProperties.items())
            {
                bool bKnown = false;
                for (const char* lName : lNames)
                {
                    bKnown = bKnown || lKey == lName;
                }

                if (!bKnown)
                {
                    return AutomationResult::Fail("'" + lClassName + "' has no property '" + FromJsonString(lKey)
                                                  + "' (it has: " + JoinNames(lNames) + ")");
                }
            }

            const TStrongObjectPtr<SaveGame> lSave = Cast<SaveGame>(lClass->CreateInstance(OpaaxStringID(lSlot)));

            TDynArray<OpaaxString> lBadFields;
            lClass->ReadProperties(*lSave, lProperties, &lBadFields);
            if (!lBadFields.empty())
            {
                OpaaxString lFields;
                for (const OpaaxString& lField : lBadFields)
                {
                    if (!lFields.IsEmpty()) { lFields += ", "; }
                    lFields += lField;
                }
                return AutomationResult::Fail("wrong value type for " + lFields + ": nothing written");
            }

            lText = SaveGameFile::Serialize(*lSave, InStorage.GetTextLayout(lSlot));
        }

        const ESaveResult lWritten = InStorage.Write(lSlot, lText);
        if (lWritten != ESaveResult::Ok)
        {
            return AutomationResult::Fail("slot '" + lSlot + "' could not be written (" + ToString(lWritten) + ")");
        }

        return AutomationResult::Ok(nlohmann::json{ { "slot", lSlot }, { "path", InStorage.GetSlotPath(lSlot) } });
    }

    AutomationResult Clear(ISaveStorage& InStorage, const nlohmann::json& InParams)
    {
        TDynArray<OpaaxString> lSlots;

        if (InParams.value("all", false))
        {
            lSlots = InStorage.ListSlots();
        }
        else
        {
            OpaaxString       lError;
            const OpaaxString lSlot = SlotOf(InParams, lError);
            if (lSlot.IsEmpty())
            {
                return AutomationResult::Fail("give the {slot} to delete, or {all: true}");
            }
            lSlots.push_back(lSlot);
        }

        nlohmann::json lDeleted = nlohmann::json::array();
        for (const OpaaxString& lSlot : lSlots)
        {
            const ESaveResult lResult = InStorage.Delete(lSlot);
            if (lResult == ESaveResult::Ok)
            {
                lDeleted.push_back(lSlot);
            }
            else if (lResult != ESaveResult::Missing)
            {
                return AutomationResult::Fail("slot '" + lSlot + "' could not be deleted (" + ToString(lResult) + ")");
            }
        }

        return AutomationResult::Ok(nlohmann::json{ { "deleted", lDeleted } });
    }

    AutomationResult Decode(const TOptional<SaveProtection::GameKey>& InGameKey, const nlohmann::json& InParams)
    {
        const OpaaxString lPath = InParams.value("path", OpaaxString());
        if (lPath.IsEmpty())
        {
            return AutomationResult::Fail("give the {path} of the save file");
        }

        const OpaaxString lOut = InParams.value("out", OpaaxString());
        OpaaxString       lError;
        if (!lOut.IsEmpty())
        {
            return SaveFileDecoder::DecodeToFile(lPath, lOut, InGameKey, lError)
                       ? AutomationResult::Ok(nlohmann::json{ { "path", lPath }, { "out", lOut } })
                       : AutomationResult::Fail(lError);
        }

        OpaaxString lText;
        if (!SaveFileDecoder::Decode(lPath, InGameKey, lText, lError))
        {
            return AutomationResult::Fail(lError);
        }

        nlohmann::json lSave = nlohmann::json::parse(lText.CStr(), nullptr, false);
        if (lSave.is_discarded())
        {
            return AutomationResult::Fail("'" + lPath + "' does not hold JSON ({out} writes its text as it is)");
        }
        return AutomationResult::Ok(nlohmann::json{ { "path", lPath }, { "save", Move(lSave) } });
    }
}
