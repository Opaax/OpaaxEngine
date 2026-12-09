#include "UI/SplashSequence.h"

#include "Engine/Config/EngineConfigData.h"
#include "Platform/CommandLine.h"

namespace Opaax
{
    TDynArray<SplashScreenEntry> MakeSplashEntries(const TDynArray<SplashScreenSettings>& InScreens,
                                                   TDynArray<OpaaxString>& OutProblems)
    {
        TDynArray<SplashScreenEntry> lEntries;
        for (Uint64 i = 0; i < InScreens.size(); ++i)
        {
            const SplashScreenSettings& lScreen = InScreens[i];
            if (lScreen.Screen.IsEmpty())
            {
                OutProblems.push_back(OpaaxString::Format("Splash.Screens[{}] names no screen: left out", i));
                continue;
            }
            if (!(lScreen.Seconds > 0.f))
            {
                OutProblems.push_back(OpaaxString::Format("Splash.Screens[{}] ('{}') needs Seconds above 0: left out", i,
                                                          lScreen.Screen.Path.CStr()));
                continue;
            }

            SplashScreenEntry lEntry;
            lEntry.Screen     = lScreen.Screen.Path;
            lEntry.Seconds    = lScreen.Seconds;
            lEntry.bSkippable = lScreen.bSkippable;
            lEntries.push_back(Move(lEntry));
        }
        return lEntries;
    }

    OpaaxString ChooseSplashSkipReason(const CommandLine& InLine, const bool bInHasScreens, const bool bInScripted,
                                       const bool bInSkipSetting)
    {
        if (!bInHasScreens)
        {
            return OpaaxString("no screens in Engine.config Splash.Screens");
        }
        for (const char* lFlag : { "--nosplash", "--novid", "-novid" })
        {
            if (InLine.HasFlag(lFlag))
            {
                return OpaaxString(lFlag);
            }
        }
        if (bInScripted)
        {
            return OpaaxString("automation");
        }
        if (bInSkipSetting)
        {
            return OpaaxString("Splash.bSkip");
        }
        return OpaaxString();
    }

    bool SplashSequence::Start(TDynArray<SplashScreenEntry> InEntries)
    {
        m_Entries        = Move(InEntries);
        m_Index          = 0;
        m_TotalElapsed   = 0.f;
        m_ScreenElapsed  = 0.f;
        m_HideElapsed    = 0.f;
        m_bSkipRequested = false;
        m_Phase          = m_Entries.empty() ? ESplashPhase::Done : ESplashPhase::Showing;
        return m_Phase == ESplashPhase::Showing;
    }

    const SplashScreenEntry* SplashSequence::GetCurrent() const noexcept
    {
        return IsUp() ? &m_Entries[m_Index] : nullptr;
    }

    ESplashAction SplashSequence::Tick(const float InDeltaSeconds, const bool bInPressed, const bool bInHideEnded)
    {
        if (!IsUp())
        {
            return ESplashAction::None;
        }

        m_TotalElapsed  += InDeltaSeconds;
        m_ScreenElapsed += InDeltaSeconds;

        // A press asks to skip the rest; the screen up hides now unless it is not skippable.
        if (bInPressed && m_TotalElapsed >= SKIP_GRACE_SECONDS)
        {
            m_bSkipRequested = true;
        }

        if (m_Phase == ESplashPhase::Showing)
        {
            const SplashScreenEntry& lCurrent = m_Entries[m_Index];
            if ((m_bSkipRequested && lCurrent.bSkippable) || m_ScreenElapsed >= lCurrent.Seconds)
            {
                return BeginHide();
            }
            return ESplashAction::None;
        }

        // Hiding.
        m_HideElapsed += InDeltaSeconds;
        if (bInHideEnded || m_HideElapsed >= HIDE_CAP_SECONDS)
        {
            return Advance();
        }
        return ESplashAction::None;
    }

    ESplashAction SplashSequence::BeginHide()
    {
        m_Phase       = ESplashPhase::Hiding;
        m_HideElapsed = 0.f;
        return ESplashAction::HideScreen;
    }

    ESplashAction SplashSequence::Advance()
    {
        if (m_bSkipRequested || m_Index + 1 >= m_Entries.size())
        {
            m_Phase = ESplashPhase::Done;
            return ESplashAction::Finished;
        }

        ++m_Index;
        m_Phase         = ESplashPhase::Showing;
        m_ScreenElapsed = 0.f;
        m_HideElapsed   = 0.f;
        return ESplashAction::ShowScreen;
    }
}
