#include "Engine/FrameTiming.h"

#include "Core/Log/Logger.h"
#include "Core/Maths/Maths.h"
#include "Core/Profiling/Profiler.h"
#include "Engine/Config/EngineConfigData.h"
#include "Platform/IPlatform.h"
#include "Renderer/RendererManager.h"

namespace Opaax
{
    void FrameTiming::Bind(IPlatform* InPlatform, RendererManager* InRenderer) noexcept
    {
        m_Platform = InPlatform;
        m_Renderer = InRenderer;
    }

    void FrameTiming::ApplySettings(const TimeSettings& InTime, const Uint32 InMaxFrameRate)
    {
        const float  lRate  = Maths::Clamp(InTime.FixedRate, TimeSettings::MIN_FIXED_RATE, TimeSettings::MAX_FIXED_RATE);
        const double lDelta = 1.0 / static_cast<double>(lRate);
        if (lDelta != m_Clock.GetFixedDelta())
        {
            m_Clock.SetFixedDelta(lDelta);
            OPAAX_ENGINE_LOG(Info, "Fixed steps: {} a second", lRate);
        }

        m_Clock.SetMaxStepsPerFrame(InTime.MaxStepsPerFrame);
        m_bSnapToRefresh = InTime.bSnapToRefresh;

        const Uint32 lCap = Maths::Min(InMaxFrameRate, WindowSettings::MAX_FRAME_RATE);
        if (lCap != m_MaxFrameRate)
        {
            m_MaxFrameRate = lCap;
            if (lCap > 0)
            {
                OPAAX_ENGINE_LOG(Info, "Frame cap: {} a second, while a game runs", lCap);
            }
            else
            {
                OPAAX_ENGINE_LOG(Info, "Frame cap: none");
            }
        }

        ApplyRefresh();
    }

    void FrameTiming::SetPacing(const FramePacing& InPacing)
    {
        m_Pacer     = FramePacer(InPacing);
        m_PacedTime = 0.0;

        // The next frame counts from now, on the clock now in use.
        m_Clock.Restart(Now());
        m_Limiter.Restart();

        // Before the refresh: the renderer's vsync is off while paced.
        if (m_Renderer != nullptr)
        {
            m_Renderer->SetFramesPaced(InPacing.IsActive());
        }

        OPAAX_ENGINE_LOG(Info, "Frame pacing: {}", InPacing.ToString().CStr());
        ApplyRefresh();
    }

    void FrameTiming::ApplyRefresh()
    {
        const FramePacing& lPacing = m_Pacer.GetPacing();
        double             lHertz  = 0.0;
        bool               bStated = false;

        // The screen's stated rate, whole hertz: what the swap interval counts in (the frame cap).
        m_ScreenHertz = m_Renderer != nullptr ? m_Renderer->GetScreenRefreshRate() : 0;

        // A pacing is its own screen, at its exact rate; else the screen's, which only vsync keeps to.
        if (m_bSnapToRefresh)
        {
            if (lPacing.IsActive())
            {
                lHertz = lPacing.Deltas.empty() ? lPacing.Rate : 0.0;
            }
            else if (m_Renderer != nullptr && m_Renderer->IsVSyncOn())
            {
                lHertz  = static_cast<double>(m_ScreenHertz);
                bStated = true;
            }
        }

        const double lInterval = lHertz > 0.0 ? 1.0 / lHertz : 0.0;
        if (lInterval == m_SnappedInterval)
        {
            return;
        }

        m_SnappedInterval = lInterval;
        m_Clock.SetRefreshInterval(lInterval, bStated);

        if (lInterval > 0.0)
        {
            OPAAX_ENGINE_LOG(Info, "Frame deltas snapped to a {} Hz refresh{}", lHertz,
                             bStated ? " (the screen's stated rate: the real one is measured)" : "");
        }
        else
        {
            OPAAX_ENGINE_LOG(Info, "Frame deltas as measured");
        }
    }

    void FrameTiming::Restart() noexcept
    {
        m_Clock.Restart(Now());
    }

    double FrameTiming::BeginFrame(const double InTimeScale)
    {
        // A paced run makes its own frames' time; any other follows the platform's clock.
        if (m_Pacer.GetPacing().IsActive())
        {
            m_PacedTime += m_Pacer.Next();
        }

        // The world's time scale owes the fixed steps from this frame on.
        m_Clock.SetTimeScale(InTimeScale);
        return m_Clock.BeginFrame(Now());
    }

    void FrameTiming::HoldFrame(const bool bInCapped)
    {
        // A paced run goes as fast as it can.
        const bool bCapped = bInCapped && m_Platform != nullptr && !m_Pacer.GetPacing().IsActive();

        m_Limiter.SetMaxFrameRate(bCapped ? m_MaxFrameRate : 0);
        m_Limiter.SetRefreshInterval(GetVSyncInterval());

        if (m_Limiter.IsRefreshUnheld() && !m_bLoggedUnheld)
        {
            OPAAX_ENGINE_LOG(Info, "Frame cap: the screen shows frames at every refresh whatever the swap interval "
                                   "(the driver, or a variable-refresh screen): the cap waits for its frames instead");
        }
        m_bLoggedUnheld = m_Limiter.IsRefreshUnheld();

        if (m_Renderer != nullptr)
        {
            m_Renderer->SetHeldRefreshes(m_Limiter.GetHeldRefreshes());
        }

        if (!bCapped)
        {
            return;
        }

        const double lWait = m_Limiter.WaitBeforePresent(m_Platform->GetTimeSeconds());
        if (lWait > 0.0)
        {
            OPAAX_STAT_SCOPE("FrameCap");
            m_Platform->SleepPrecise(lWait);
        }
    }

    void FrameTiming::OnPresented()
    {
        if (m_Platform != nullptr)
        {
            m_Limiter.OnPresented(m_Platform->GetTimeSeconds());
        }
    }

    double FrameTiming::Now() const
    {
        if (m_Pacer.GetPacing().IsActive())
        {
            return m_PacedTime;
        }
        return m_Platform != nullptr ? m_Platform->GetTimeSeconds() : 0.0;
    }

    double FrameTiming::GetVSyncInterval() const
    {
        // The renderer's rule: off while paced or with Renderer.config bVSync off.
        if (m_Renderer == nullptr || !m_Renderer->IsVSyncOn())
        {
            return 0.0;
        }

        // The stated rate, not the clock's measured one: the swap interval counts the screen's own
        // refreshes, and a measure that drifts near a whole number would flip the cap between the
        // swap interval and the beat.
        return m_ScreenHertz > 0 ? 1.0 / static_cast<double>(m_ScreenHertz) : 0.0;
    }
}
