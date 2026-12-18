#include "Achievements/AchievementSubsystem.h"

#include "Achievements/AchievementRules.h"
#include "Achievements/Config/Config_Achievements.h"
#include "Application/Services/IConfigSystem.h"
#include "Application/Services/ISaveStorage.h"
#include "Core/Time/DateTime.h"
#include "Engine/GameInstance/GameInstanceContext.h"
#include "Resources/ResourceManager.h"
#include "Save/SaveGameFile.h"

namespace Opaax
{
    namespace
    {
        /** The schema the project names, or an empty ref when it names none or gives no configs. */
        TAssetRef<AchievementSchema> ConfiguredSchema(const GameInstanceContext& InContext)
        {
            if (InContext.Configs == nullptr)
            {
                return {};
            }
            return InContext.Configs->Get<Config_Achievements>().GetData().Schema;
        }

        /** InValue's way to InTarget, 0 to 1. A Min stat goes down to its target, from twice it. */
        float ProgressOf(const EStatAggregation InAggregation, const bool bInSet, const Int32 InValue, const Int32 InTarget)
        {
            if (!bInSet)
            {
                return 0.f;
            }
            if (AchievementRules::IsTargetReached(InAggregation, bInSet, InValue, InTarget))
            {
                return 1.f;
            }
            if (InAggregation == EStatAggregation::Min)
            {
                // No start to count from: twice the target reads as none of the way.
                const double lStart = Maths::Max(2.0 * InTarget, static_cast<double>(InTarget) + 1.0);
                return static_cast<float>(Maths::Clamp((lStart - InValue) / (lStart - InTarget), 0.0, 1.0));
            }
            return InTarget > 0 ? static_cast<float>(Maths::Clamp(static_cast<double>(InValue) / InTarget, 0.0, 1.0)) : 0.f;
        }
    }

    // =========================================================================
    // Subsystem
    // =========================================================================
    bool AchievementSubsystem::ShouldCreate(const GameInstanceContext& InContext) const
    {
        return !ConfiguredSchema(InContext).IsEmpty();
    }

    bool AchievementSubsystem::Startup()
    {
        const TAssetRef<AchievementSchema> lRef = ConfiguredSchema(GetContext());
        m_Schema = LoadAsset<AchievementSchema>(GetContext().Resources, GetContext().Paths, lRef);
        if (m_Schema.Get() == nullptr)
        {
            OPAAX_LOG(LogAchievements, Error, "The schema '{}' (Achievements.config) did not load: the game keeps no "
                      "stats or achievements", lRef.Path.CStr());
        }
        else
        {
            for (const OpaaxString& lProblem : m_Schema.Get()->GetProblems())
            {
                OPAAX_LOG(LogAchievements, Warn, "Schema '{}': {}", lRef.Path.CStr(), lProblem.CStr());
            }
        }

        Load();
        RegisterCommands();
        return true;
    }

    void AchievementSubsystem::Update(const double InDeltaTime)
    {
        m_SinceWrite += InDeltaTime;
        if (m_bDirty && (m_bUnlockedSince || m_SinceWrite >= STAT_WRITE_INTERVAL))
        {
            Write();
        }
    }

    void AchievementSubsystem::Shutdown()
    {
        Flush();
        m_Commands.clear();
    }

    // =========================================================================
    // Reporting
    // =========================================================================
    bool AchievementSubsystem::ReportStat(const OpaaxString& InId, const Int32 InValue)
    {
        const AchievementSchema* lSchema   = m_Schema.Get();
        const StatDefinition*    lStatDef  = lSchema != nullptr ? lSchema->FindStat(InId) : nullptr;
        if (lStatDef == nullptr)
        {
            WarnUnknown("stat", InId);
            return false;
        }

        AchievementStatRecord& lStat = FindOrAddStat(InId);
        const Int32 lBefore = lStat.Value;
        const bool  bWasSet = lStat.bSet;
        lStat.Value = AchievementRules::Aggregate(lStatDef->Aggregation, lStat.bSet, lStat.Value, InValue);
        lStat.bSet  = true;

        if (lStat.Value != lBefore || !bWasSet)
        {
            m_bDirty = true;
            m_OnStatChanged.Broadcast(InId, lStat.Value);
        }

        for (const AchievementDefinition& lAchievement : lSchema->Achievements)
        {
            if (lAchievement.Stat == InId && !IsUnlocked(lAchievement.Id)
                && AchievementRules::IsTargetReached(lStatDef->Aggregation, true, lStat.Value, lAchievement.Target))
            {
                UnlockNow(lAchievement);
            }
        }
        return true;
    }

    bool AchievementSubsystem::Unlock(const OpaaxString& InId)
    {
        const AchievementSchema*     lSchema      = m_Schema.Get();
        const AchievementDefinition* lAchievement = lSchema != nullptr ? lSchema->FindAchievement(InId) : nullptr;
        if (lAchievement == nullptr)
        {
            WarnUnknown("achievement", InId);
            return false;
        }

        if (!IsUnlocked(InId))
        {
            UnlockNow(*lAchievement);
        }
        return true;
    }

    void AchievementSubsystem::UnlockNow(const AchievementDefinition& InDefinition)
    {
        AchievementRecord& lRecord = FindOrAddAchievement(InDefinition.Id);
        lRecord.bUnlocked  = true;
        lRecord.UnlockedAt = DateTime::Now().Format("{year}-{MM}-{dd} {hh}:{mm}:{ss}");
        lRecord.bPushed    = false;

        m_bDirty         = true;
        m_bUnlockedSince = true;

        OPAAX_LOG(LogAchievements, Info, "Unlocked '{}'", InDefinition.Id.CStr());
        m_OnUnlocked.Broadcast(InDefinition.Id);
    }

    // =========================================================================
    // Queries
    // =========================================================================
    bool AchievementSubsystem::IsUnlocked(const OpaaxString& InId) const
    {
        const AchievementRecord* lRecord = FindAchievementRecord(InId);
        return lRecord != nullptr && lRecord->bUnlocked;
    }

    Int32 AchievementSubsystem::GetStat(const OpaaxString& InId) const
    {
        const AchievementStatRecord* lRecord = FindStatRecord(InId);
        return lRecord != nullptr ? lRecord->Value : 0;
    }

    TDynArray<AchievementState> AchievementSubsystem::GetAll() const
    {
        TDynArray<AchievementState> lStates;
        const AchievementSchema* lSchema = m_Schema.Get();
        if (lSchema == nullptr)
        {
            return lStates;
        }

        for (const AchievementDefinition& lAchievement : lSchema->Achievements)
        {
            AchievementState lState;
            lState.Definition = &lAchievement;

            if (const AchievementRecord* lRecord = FindAchievementRecord(lAchievement.Id))
            {
                lState.bUnlocked  = lRecord->bUnlocked;
                lState.UnlockedAt = lRecord->UnlockedAt;
            }

            const StatDefinition*        lStatDef = lSchema->FindStat(lAchievement.Stat);
            const AchievementStatRecord* lStat    = FindStatRecord(lAchievement.Stat);
            if (lStatDef != nullptr && lStat != nullptr)
            {
                lState.Value    = lStat->Value;
                lState.Progress = ProgressOf(lStatDef->Aggregation, lStat->bSet, lStat->Value, lAchievement.Target);
            }
            if (lState.bUnlocked)
            {
                lState.Progress = 1.f;
            }

            lStates.push_back(Move(lState));
        }
        return lStates;
    }

    // =========================================================================
    // Development
    // =========================================================================
    bool AchievementSubsystem::Reset(const OpaaxString& InId)
    {
        bool bFound = false;
        for (AchievementRecord& lRecord : m_Save->Achievements)
        {
            if (lRecord.Id == InId)
            {
                lRecord = AchievementRecord{ InId };
                bFound  = true;
            }
        }
        for (AchievementStatRecord& lRecord : m_Save->Stats)
        {
            if (lRecord.Id == InId)
            {
                lRecord = AchievementStatRecord{ InId };
                bFound  = true;
                m_OnStatChanged.Broadcast(InId, 0);
            }
        }

        const AchievementSchema* lSchema = m_Schema.Get();
        bFound = bFound || (lSchema != nullptr && (lSchema->FindAchievement(InId) != nullptr || lSchema->FindStat(InId) != nullptr));
        if (bFound)
        {
            m_bDirty         = true;
            m_bUnlockedSince = true;
        }
        return bFound;
    }

    void AchievementSubsystem::ResetAll()
    {
        for (const AchievementStatRecord& lRecord : m_Save->Stats)
        {
            m_OnStatChanged.Broadcast(lRecord.Id, 0);
        }
        m_Save->Stats.clear();
        m_Save->Achievements.clear();
        m_bDirty         = true;
        m_bUnlockedSince = true;
    }

    void AchievementSubsystem::Flush()
    {
        if (m_bDirty)
        {
            Write();
        }
    }

    // =========================================================================
    // Internal
    // =========================================================================
    void AchievementSubsystem::Load()
    {
        m_Save = NewObject<AchievementSave>();

        OpaaxString       lText;
        const ESaveResult lRead = GetContext().Saves.Read(ISaveStorage::ACHIEVEMENTS_SLOT, lText);
        if (lRead == ESaveResult::Missing)
        {
            return;
        }

        const ObjectClassRegistry* lClasses = GetContext().Resources.GetObjectClasses();
        OpaaxString                lError;
        TStrongObjectPtr<AchievementSave> lLoaded;
        const ESaveResult lMade = lRead != ESaveResult::Ok || lClasses == nullptr
            ? (lRead != ESaveResult::Ok ? lRead : ESaveResult::IoError)
            : SaveGameFile::Read(lText, *lClasses, OPAAX_ID("Achievements"), lLoaded, &lError);

        if (lMade == ESaveResult::Ok && lLoaded.IsValid())
        {
            m_Save = lLoaded;
            return;
        }

        // The player's progress may still be in the file: never write over it this run.
        m_bReadOnly = true;
        OPAAX_LOG(LogAchievements, Error, "The player's achievements did not load ({}{}{}): this run keeps them in "
                  "memory only, and leaves the file as it is", ToString(lMade), lError.IsEmpty() ? "" : ": ",
                  lError.CStr());
    }

    void AchievementSubsystem::Write()
    {
        m_bDirty         = false;
        m_bUnlockedSince = false;
        m_SinceWrite     = 0.0;

        if (m_bReadOnly)
        {
            return;
        }

        const ESaveResult lWritten = GetContext().Saves.Write(ISaveStorage::ACHIEVEMENTS_SLOT, SaveGameFile::Serialize(*m_Save));
        if (lWritten != ESaveResult::Ok)
        {
            OPAAX_LOG(LogAchievements, Error, "The player's achievements were not written ({}): kept for the next try",
                      ToString(lWritten));
            m_bDirty = true;
        }
    }

    AchievementStatRecord& AchievementSubsystem::FindOrAddStat(const OpaaxString& InId)
    {
        for (AchievementStatRecord& lRecord : m_Save->Stats)
        {
            if (lRecord.Id == InId) { return lRecord; }
        }
        m_Save->Stats.push_back(AchievementStatRecord{ InId });
        return m_Save->Stats.back();
    }

    AchievementRecord& AchievementSubsystem::FindOrAddAchievement(const OpaaxString& InId)
    {
        for (AchievementRecord& lRecord : m_Save->Achievements)
        {
            if (lRecord.Id == InId) { return lRecord; }
        }
        m_Save->Achievements.push_back(AchievementRecord{ InId });
        return m_Save->Achievements.back();
    }

    const AchievementStatRecord* AchievementSubsystem::FindStatRecord(const OpaaxString& InId) const
    {
        for (const AchievementStatRecord& lRecord : m_Save->Stats)
        {
            if (lRecord.Id == InId) { return &lRecord; }
        }
        return nullptr;
    }

    const AchievementRecord* AchievementSubsystem::FindAchievementRecord(const OpaaxString& InId) const
    {
        for (const AchievementRecord& lRecord : m_Save->Achievements)
        {
            if (lRecord.Id == InId) { return &lRecord; }
        }
        return nullptr;
    }

    void AchievementSubsystem::WarnUnknown(const char* InWhat, const OpaaxString& InId)
    {
        if (Algo::Contains(m_Warned, InId))
        {
            return;
        }
        m_Warned.push_back(InId);
        OPAAX_LOG(LogAchievements, Warn, "No {} '{}' in the schema: add it there, or fix the name", InWhat, InId.CStr());
    }

    nlohmann::json AchievementSubsystem::Describe() const
    {
        nlohmann::json lStats = nlohmann::json::array();
        if (const AchievementSchema* lSchema = m_Schema.Get())
        {
            for (const StatDefinition& lStatDef : lSchema->Stats)
            {
                const AchievementStatRecord* lRecord = FindStatRecord(lStatDef.Id);
                lStats.push_back(nlohmann::json{
                    { "id",          lStatDef.Id.CStr() },
                    { "aggregation", ToString(lStatDef.Aggregation) },
                    { "value",       lRecord != nullptr ? lRecord->Value : 0 },
                    { "set",         lRecord != nullptr && lRecord->bSet } });
            }
        }

        nlohmann::json lAchievements = nlohmann::json::array();
        for (const AchievementState& lState : GetAll())
        {
            const AchievementRecord* lRecord = FindAchievementRecord(lState.Definition->Id);
            lAchievements.push_back(nlohmann::json{
                { "id",         lState.Definition->Id.CStr() },
                { "unlocked",   lState.bUnlocked },
                { "value",      lState.Value },
                { "target",     lState.Definition->Target },
                { "progress",   lState.Progress },
                { "unlockedAt", lState.UnlockedAt.CStr() },
                { "pushed",     lRecord != nullptr && lRecord->bPushed } });
        }

        return nlohmann::json{ { "schema",       m_Schema.Get() != nullptr },
                               { "readOnly",     m_bReadOnly },
                               { "stats",        Move(lStats) },
                               { "achievements", Move(lAchievements) } };
    }

    void AchievementSubsystem::RegisterCommands()
    {
        ICommandRegistry& lCommands = GetContext().Commands;

        m_Commands.push_back(lCommands.Register(
            CommandSpec("achievements.list",
                "The player's stats {id, aggregation, value, set} and achievements {id, unlocked, value, target, "
                "progress, unlockedAt, pushed}, in the schema's order; {schema}: whether it loaded."),
            [this](const nlohmann::json&) { return CommandResult::Ok(Describe()); }));

        m_Commands.push_back(lCommands.Register(
            CommandSpec("achievements.stat", "Reports {value} to the stat {id}, as game code does. Answers as achievements.list.")
                .Param("id", ECommandParamType::String, "the stat's id")
                .Param("value", ECommandParamType::Int, "the value reported (added for a Sum stat)")
                .Cheat(),
            [this](const nlohmann::json& InParams)
            {
                const OpaaxString lId = InParams.value("id", OpaaxString());
                if (!ReportStat(lId, InParams.value("value", 0)))
                {
                    return CommandResult::Fail("no stat '" + lId + "' in the schema: achievements.list names them");
                }
                return CommandResult::Ok(Describe());
            }));

        m_Commands.push_back(lCommands.Register(
            CommandSpec("achievements.unlock", "Unlocks the achievement {id}. Answers as achievements.list.")
                .Param("id", ECommandParamType::String, "the achievement's id")
                .Cheat(),
            [this](const nlohmann::json& InParams)
            {
                const OpaaxString lId = InParams.value("id", OpaaxString());
                if (!Unlock(lId))
                {
                    return CommandResult::Fail("no achievement '" + lId + "' in the schema: achievements.list names them");
                }
                return CommandResult::Ok(Describe());
            }));

        m_Commands.push_back(lCommands.Register(
            CommandSpec("achievements.reset", "Locks the achievement or clears the stat {id}; every one without it. "
                        "Written at once. Answers as achievements.list.")
                .Param("id", ECommandParamType::String, "an achievement's or a stat's id").Optional()
                .DevOnly(),
            [this](const nlohmann::json& InParams)
            {
                const OpaaxString lId = InParams.value("id", OpaaxString());
                if (lId.IsEmpty())
                {
                    ResetAll();
                }
                else if (!Reset(lId))
                {
                    return CommandResult::Fail("no stat or achievement '" + lId + "' in the schema");
                }
                Flush();
                return CommandResult::Ok(Describe());
            }));
    }
}
