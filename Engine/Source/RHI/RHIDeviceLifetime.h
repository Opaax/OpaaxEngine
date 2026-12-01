#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"

namespace Opaax
{
    /** What a device and the resources it made share: whether it lives, and what it counts. */
    struct RHIDeviceState
    {
        bool   bAlive           = true;
        Uint32 LiveResources    = 0;
        Uint32 WritableTextures = 0;
    };

    // =============================================================================
    // RHIDeviceLink — a resource's hold on the device that made it. While the device lives, the
    //   resource is counted among its live resources (and its writable textures once CountWritable is
    //   called). A resource that outlives its device sees it gone: it frees nothing on the GPU (the
    //   device's context may not be current any more) and counts nothing. Move-only, main thread.
    // =============================================================================
    class RHIDeviceLink
    {
        // =============================================================================
        // CTORS - DTORS
        // =============================================================================
    public:
        /** A link to no device: never alive, counts nothing. */
        RHIDeviceLink() = default;

        explicit RHIDeviceLink(TSharedPtr<RHIDeviceState> InState);

        /** Leaves the device's counts, while the device lives. */
        ~RHIDeviceLink();

        // =============================================================================
        // Copy - Move
        // =============================================================================
        // One count per resource: never two holders.
        RHIDeviceLink(const RHIDeviceLink&)            = delete;
        RHIDeviceLink& operator=(const RHIDeviceLink&) = delete;
        RHIDeviceLink(RHIDeviceLink&& InOther) noexcept;
        RHIDeviceLink& operator=(RHIDeviceLink&& InOther) noexcept;

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        /** Counts the resource among the device's writable textures until it goes. Once; no-op after. */
        void CountWritable() noexcept;

        /** True while the device that made the resource lives. */
        bool IsDeviceAlive() const noexcept { return m_State != nullptr && m_State->bAlive; }

        /** True once CountWritable was called. */
        bool IsWritable() const noexcept { return m_bWritable; }

    private:
        /** Lowers the device's counts (when it lives) and lets go of it. */
        void Leave() noexcept;

        // =============================================================================
        // Members
        // =============================================================================
    private:
        TSharedPtr<RHIDeviceState> m_State;
        bool                       m_bWritable = false;
    };

    // =============================================================================
    // RHIDeviceLifetime — held by a device: makes the links of the resources it creates, counts them,
    //   and tells them when it ends, so one destroyed after the device neither writes into it nor
    //   calls the graphics API.
    // =============================================================================
    class RHIDeviceLifetime
    {
        // =============================================================================
        // CTORS - DTORS
        // =============================================================================
    public:
        RHIDeviceLifetime();

        /** Ends the device, if End was not called. */
        ~RHIDeviceLifetime();

        RHIDeviceLifetime(const RHIDeviceLifetime&)            = delete;
        RHIDeviceLifetime& operator=(const RHIDeviceLifetime&) = delete;
        RHIDeviceLifetime(RHIDeviceLifetime&&)                 = delete;
        RHIDeviceLifetime& operator=(RHIDeviceLifetime&&)      = delete;

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        /** The link of a resource made now: counted among the live ones until it goes. */
        RHIDeviceLink MakeLink();

        /** The device ends: its links see it gone from now on, and its counts stay as they are. */
        void End() noexcept;

        bool IsAlive() const noexcept { return m_State->bAlive; }

        /** Resources made by the device and not destroyed yet (counted until the device ends). */
        Uint32 GetLiveCount() const noexcept { return m_State->LiveResources; }

        /** Writable textures made by the device and not destroyed yet (counted until the device ends). */
        Uint32 GetWritableCount() const noexcept { return m_State->WritableTextures; }

        // =============================================================================
        // Members
        // =============================================================================
    private:
        TSharedPtr<RHIDeviceState> m_State;
    };
}
