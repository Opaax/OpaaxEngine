#pragma once

#include "Achievements/AchievementSubsystem.h"
#include "Engine/GameInstance/GameInstanceContext.h"
#include "Online/OnlineSubsystem.h"
#include "Renderer/Text/FontFace.h"
#include "UI/UICanvasAsset.h"
#include "UI/UISubsystem.h"
#include "UI/Widgets/UIImage.h"
#include "UI/Widgets/UIText.h"
#include "World/Behaviour/Behaviour.h"
#include "World/Systems/WorldContext.h"

namespace TestWorld
{
    // =============================================================================
    // AchievementsDemo — the achievements of TestWorld's schema on screen, as a game's achievements
    //   screen and toast would show them, and keys that report each kind of stat:
    //   1 one more win, 2 ten more, 3 a thousand feet, 4 a longer jump each press (Max), 5 a faster run
    //   each press (Min), 6 the hidden one-off, R everything reset. What the screen shows is also in
    //   its fields, where a test reads it.
    // =============================================================================
    class AchievementsDemo : public Opaax::Behaviour
    {
        OPAAX_OBJECT(AchievementsDemo, Opaax::Behaviour)

    public:
        Opaax::TAssetRef<Opaax::UICanvasAsset> Canvas;
        Opaax::TAssetRef<Opaax::FontFace>      Font;

        /** The subsystem was there (Achievements.config names a schema). */
        bool bAchievements = false;

        /** One line per achievement, "Winner: unlocked | Champion: 10/100", as drawn. */
        Opaax::OpaaxString Shown;

        /** The last toast's text, and the unlocks heard since the level started. */
        Opaax::OpaaxString Toast;
        Opaax::Int32       Unlocks = 0;

        OPAAX_PROPERTIES(AchievementsDemo, OPAAX_PROP(Canvas), OPAAX_PROP(Font), OPAAX_PROP(bAchievements), OPAAX_PROP(Shown),
                         OPAAX_PROP(Toast), OPAAX_PROP(Unlocks))

        /** Seconds a toast stays up. */
        static constexpr float TOAST_SECONDS = 3.f;

        void OnStart() override
        {
            m_Achievements = GetGameSubsystem<Opaax::AchievementSubsystem>();
            bAchievements  = m_Achievements != nullptr;

            Opaax::UISubsystem* const lUI = GetContext().UI;
            m_Tree = lUI != nullptr ? lUI->MountAsset(Canvas) : nullptr;
            if (m_Tree == nullptr)
            {
                return;
            }

            AddText(OpaaxStr("Achievements demo"), { 60.f, -30.f }, { 1700.f, 60.f }, 44.f, White());
            AddText(OpaaxStr("1: a win   2: ten wins   3: a thousand feet   4: a longer jump   5: a faster run   "
                             "6: the secret   R: reset"),
                    { 60.f, -90.f }, { 1800.f, 40.f }, 26.f, Grey());

            if (m_Achievements == nullptr)
            {
                AddText(OpaaxStr("No achievements: Configs/Achievements.config names no schema."),
                        { 60.f, -160.f }, { 1700.f, 40.f }, 30.f, White());
                return;
            }

            const Opaax::TDynArray<Opaax::AchievementState> lStates = m_Achievements->GetAll();
            for (Opaax::Uint64 lIndex = 0; lIndex < lStates.size(); ++lIndex)
            {
                AddRow(*lStates[lIndex].Definition, -160.f - static_cast<float>(lIndex) * 120.f);
            }

            m_Store = AddText({}, { 60.f, -900.f }, { 1800.f, 40.f }, 28.f, Grey());
            m_Toast = AddText({}, { 60.f, -1000.f }, { 1800.f, 50.f }, 34.f, Gold());

            m_Unlocked = m_Achievements->OnUnlocked().Add([this](const Opaax::OpaaxString& InId)
            {
                ++Unlocks;
                const Opaax::AchievementDefinition* lDefinition = m_Achievements->GetSchema() != nullptr
                    ? m_Achievements->GetSchema()->FindAchievement(InId) : nullptr;
                Toast = Opaax::OpaaxString::Format("Achievement unlocked: {}",
                                                   lDefinition != nullptr && !lDefinition->Name.IsEmpty()
                                                       ? lDefinition->Name.CStr() : InId.CStr());
                m_ToastLeft = TOAST_SECONDS;
            });
            Refresh();
        }

        void OnUpdate(const float InDeltaTime) override
        {
            if (m_Achievements == nullptr)
            {
                return;
            }

            using Opaax::EKeyCode;
            if (WasKeyPressed(EKeyCode::One))   { m_Achievements->ReportStat(OpaaxStr("NumWins"), 1); }
            if (WasKeyPressed(EKeyCode::Two))   { m_Achievements->ReportStat(OpaaxStr("NumWins"), 10); }
            if (WasKeyPressed(EKeyCode::Three)) { m_Achievements->ReportStat(OpaaxStr("Feet"), 1000); }
            if (WasKeyPressed(EKeyCode::Four))  { m_Achievements->ReportStat(OpaaxStr("BestFeet"), 150 * ++m_Jumps); }
            if (WasKeyPressed(EKeyCode::Five))  { m_Achievements->ReportStat(OpaaxStr("BestTime"), 60 - 8 * ++m_Runs); }
            if (WasKeyPressed(EKeyCode::Six))   { m_Achievements->Unlock(OpaaxStr("DEMO_SECRET")); }
            if (WasKeyPressed(EKeyCode::R))
            {
                m_Achievements->ResetAll();
                m_Jumps = 0;
                m_Runs  = 0;
            }

            m_ToastLeft = Opaax::Maths::Max(m_ToastLeft - InDeltaTime, 0.f);
            Refresh();
        }

        void OnDestroy() override
        {
            if (m_Achievements != nullptr)
            {
                m_Achievements->OnUnlocked().Remove(m_Unlocked);
            }

            Opaax::UISubsystem* const lUI = GetContext().UI;
            if (lUI != nullptr && m_Tree != nullptr)
            {
                lUI->GetCanvas().Root().RemoveChild(*m_Tree);
            }
            m_Tree = nullptr;
            m_Rows.clear();
        }

    private:
        struct Row
        {
            Opaax::OpaaxString Id;
            Opaax::UIImage*    Icon  = nullptr;
            Opaax::UIText*     Name  = nullptr;
            Opaax::UIText*     Text  = nullptr;
            Opaax::UIImage*    Fill  = nullptr;
            Opaax::UIText*     State = nullptr;
        };

        static constexpr float BAR_WIDTH = 320.f;

        static Opaax::OpaaxString OpaaxStr(const char* InText) { return Opaax::OpaaxString(InText); }
        static Opaax::LinearColor White() { return { 1.f, 1.f, 1.f, 1.f }; }
        static Opaax::LinearColor Grey()  { return { 0.6f, 0.6f, 0.6f, 1.f }; }
        static Opaax::LinearColor Gold()  { return { 1.f, 0.8f, 0.3f, 1.f }; }

        /** A widget anchored to the screen's top-left, at InPosition (y down is negative), InSize big. */
        template<typename T>
        T* Add(const Opaax::Vector2F InPosition, const Opaax::Vector2F InSize)
        {
            Opaax::TStrongObjectPtr<T> lWidget = Opaax::NewObject<T>();
            Opaax::UIRect lRect;
            lRect.AnchorMin        = { 0.f, 1.f };
            lRect.AnchorMax        = { 0.f, 1.f };
            lRect.Pivot            = { 0.f, 1.f };
            lRect.AnchoredPosition = InPosition;
            lRect.SizeDelta        = InSize;
            lWidget->SetRect(lRect);
            return static_cast<T*>(m_Tree->AddChild(Opaax::Move(lWidget)));
        }

        Opaax::UIText* AddText(const Opaax::OpaaxString& InText, const Opaax::Vector2F InPosition,
                               const Opaax::Vector2F InSize, const float InFontSize, const Opaax::LinearColor& InColor)
        {
            Opaax::UIText* lText = Add<Opaax::UIText>(InPosition, InSize);
            lText->bWrap = false;
            lText->SetFont(Font);
            lText->SetSize(InFontSize);
            lText->SetColor(InColor);
            lText->SetAlign(Opaax::ETextAlign::Left, Opaax::EUIVAlign::Middle);
            lText->SetText(InText);
            return lText;
        }

        void AddRow(const Opaax::AchievementDefinition& InDefinition, const float InY)
        {
            Row lRow;
            lRow.Id   = InDefinition.Id;
            lRow.Icon = Add<Opaax::UIImage>({ 60.f, InY }, { 96.f, 96.f });
            lRow.Name = AddText({}, { 180.f, InY }, { 900.f, 44.f }, 34.f, White());
            lRow.Text = AddText({}, { 180.f, InY - 50.f }, { 900.f, 36.f }, 26.f, Grey());

            Opaax::UIImage* lBack = Add<Opaax::UIImage>({ 1120.f, InY - 30.f }, { BAR_WIDTH, 20.f });
            lBack->SetColor({ 0.2f, 0.2f, 0.2f, 1.f });
            lRow.Fill    = Add<Opaax::UIImage>({ 1120.f, InY - 30.f }, { 0.f, 20.f });
            lRow.Fill->SetColor(Gold());

            lRow.State = AddText({}, { 1480.f, InY - 20.f }, { 400.f, 40.f }, 28.f, White());
            m_Rows.push_back(lRow);
        }

        void Refresh()
        {
            Shown = {};
            const Opaax::TDynArray<Opaax::AchievementState> lStates = m_Achievements->GetAll();
            for (const Row& lRow : m_Rows)
            {
                const auto lFound = Opaax::Algo::FindIf(lStates, [&lRow](const Opaax::AchievementState& InState)
                {
                    return InState.Definition->Id == lRow.Id;
                });
                if (lFound == lStates.end())
                {
                    continue;
                }
                const Opaax::AchievementState&       lState = *lFound;
                const Opaax::AchievementDefinition& lDef   = *lState.Definition;
                const bool bSecret = lDef.bHidden && !lState.bUnlocked;

                // Locked: the locked icon when it has one, else its icon greyed.
                const bool bLockedIcon = !lState.bUnlocked && !lDef.LockedIcon.IsEmpty();
                lRow.Icon->SetTexturePath(bLockedIcon ? lDef.LockedIcon : lDef.Icon);
                lRow.Icon->SetColor(lState.bUnlocked || bLockedIcon ? White() : Opaax::LinearColor(0.35f, 0.35f, 0.35f, 1.f));

                lRow.Name->SetText(bSecret ? OpaaxStr("???") : lDef.Name);
                lRow.Text->SetText(bSecret ? OpaaxStr("A hidden achievement.") : lDef.Description);
                Opaax::UIRect lFill = lRow.Fill->Rect;
                lFill.SizeDelta.x   = BAR_WIDTH * lState.Progress;
                lRow.Fill->SetRect(lFill);

                const Opaax::OpaaxString lStatus = lState.bUnlocked ? OpaaxStr(lState.bPushed ? "unlocked, sent" : "unlocked, not sent")
                    : lDef.Stat.IsEmpty() ? OpaaxStr("locked")
                    : Opaax::OpaaxString::Format("{}/{}", lState.Value, lDef.Target);
                lRow.State->SetText(lStatus);
                lRow.State->SetColor(lState.bUnlocked ? Gold() : White());

                Shown += Shown.IsEmpty() ? "" : " | ";
                Shown += Opaax::OpaaxString::Format("{}: {}", lDef.Id.CStr(), lStatus.CStr());
            }

            if (m_Store != nullptr)
            {
                // Where the unlocks go: none offline, where they wait to be sent.
                const Opaax::OnlineSubsystem* lOnline = GetGameSubsystem<Opaax::OnlineSubsystem>();
                const bool bStore = lOnline != nullptr && lOnline->IsAvailable() && lOnline->GetCapabilities().bAchievements;
                m_Store->SetText(bStore ? Opaax::OpaaxString::Format("Store: {}. Unlocks are sent to it.",
                                                                     Opaax::ToString(lOnline->GetContext().Online.GetBackend()))
                                        : OpaaxStr("No store: unlocks wait in the save, and are sent when one runs."));
            }

            if (m_Toast != nullptr)
            {
                m_Toast->SetText(m_ToastLeft > 0.f ? Toast : Opaax::OpaaxString());
            }
        }

        Opaax::AchievementSubsystem* m_Achievements = nullptr;   // the game's, alive longer than this level
        Opaax::UIWidget*             m_Tree         = nullptr;   // owned by the game's canvas
        Opaax::UIText*               m_Toast        = nullptr;
        Opaax::UIText*               m_Store        = nullptr;
        Opaax::TDynArray<Row>        m_Rows;
        Opaax::DelegateHandle        m_Unlocked;
        float                        m_ToastLeft    = 0.f;
        Opaax::Int32                 m_Jumps        = 0;
        Opaax::Int32                 m_Runs         = 0;
    };
}
