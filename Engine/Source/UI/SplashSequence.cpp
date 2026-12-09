#include "UI/SplashSequence.h"

#include "Platform/CommandLine.h"

namespace Opaax
{
    OpaaxString ChooseSplashSkipReason(const CommandLine& InLine, const bool bInHasScreens, const bool bInScripted,
                                       const bool bInSkipSetting)
    {
        if (!bInHasScreens)
        {
            return OpaaxString("no splashScreens in the project");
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
