#include "RHI/RHIDeviceLifetime.h"

namespace Opaax
{
    // =========================================================================
    // RHIDeviceLink
    // =========================================================================
    RHIDeviceLink::RHIDeviceLink(TSharedPtr<RHIDeviceState> InState)
        : m_State(Move(InState))
    {
        if (IsDeviceAlive())
        {
            ++m_State->LiveResources;
        }
    }

    RHIDeviceLink::~RHIDeviceLink()
    {
        Leave();
    }

    RHIDeviceLink::RHIDeviceLink(RHIDeviceLink&& InOther) noexcept
        : m_State(Move(InOther.m_State))
        , m_bWritable(InOther.m_bWritable)
    {
        InOther.m_State     = nullptr;
        InOther.m_bWritable = false;
    }

    RHIDeviceLink& RHIDeviceLink::operator=(RHIDeviceLink&& InOther) noexcept
    {
        if (this == &InOther)
        {
            return *this;
        }

        Leave();

        m_State             = Move(InOther.m_State);
        m_bWritable         = InOther.m_bWritable;
        InOther.m_State     = nullptr;
        InOther.m_bWritable = false;
        return *this;
    }

    void RHIDeviceLink::CountWritable() noexcept
    {
        if (m_bWritable || !IsDeviceAlive())
        {
            return;
        }

        m_bWritable = true;
        ++m_State->WritableTextures;
    }

    void RHIDeviceLink::Leave() noexcept
    {
        // An ended device keeps its counts as they were: nothing is written after its end.
        if (IsDeviceAlive())
        {
            --m_State->LiveResources;
            if (m_bWritable)
            {
                --m_State->WritableTextures;
            }
        }

        m_State     = nullptr;
        m_bWritable = false;
    }

    // =========================================================================
    // RHIDeviceLifetime
    // =========================================================================
    RHIDeviceLifetime::RHIDeviceLifetime()
        : m_State(MakeShared<RHIDeviceState>())
    {
    }

    RHIDeviceLifetime::~RHIDeviceLifetime()
    {
        End();
    }

    RHIDeviceLink RHIDeviceLifetime::MakeLink()
    {
        // A resource made after the end is not counted, and sees the device gone.
        return RHIDeviceLink(m_State);
    }

    void RHIDeviceLifetime::End() noexcept
    {
        m_State->bAlive = false;
    }
}
