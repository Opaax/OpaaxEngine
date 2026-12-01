#include "Resources/ResourceManager.h"

namespace Opaax
{
    // =========================================================================
    // Lifecycle — Startup does no IO and no GPU work (pools are created on demand).
    // =========================================================================
    ResourceManager::~ResourceManager()
    {
        // Unload while the pools and the manager are still alive.
        FlushAll();
    }

    bool ResourceManager::Startup()
    {
        return true;
    }

    void ResourceManager::Shutdown()
    {
        FlushAll();
    }

    // =========================================================================
    // Update — destroys the slots released since the last Update. Deferring this is what
    //   keeps pointers returned by Resolve() valid until the next Update().
    // =========================================================================
    void ResourceManager::Update(double /*InDeltaTime*/)
    {
        {
            TLockGuard<RecursiveMutex> lLock(m_Mutex);
            ++m_PumpEpoch; // before collecting: last frame's views are now stale
            for (TUniquePtr<IResourcePool>& lPool : m_Pools)
            {
                if (lPool)
                {
                    lPool->CollectGarbage(); // may release children (re-locks)
                }
            }
        }
        FirePendingCallbacks(); // LoadAsync callbacks, outside the lock
    }

    Uint32 ResourceManager::CollectReleased()
    {
        TLockGuard<RecursiveMutex> lLock(m_Mutex);
        ++m_PumpEpoch; // pointers resolved before are stale, as after an Update

        // Each pass destroys what was released before it; children released on the way are next.
        // Ends: every pass that goes on destroyed at least one of a finite number of slots.
        Uint32 lDestroyed = 0;
        for (;;)
        {
            Uint32 lPass = 0;
            for (TUniquePtr<IResourcePool>& lPool : m_Pools)
            {
                if (lPool)
                {
                    lPass += lPool->CollectGarbage(); // may release children (re-locks)
                }
            }

            if (lPass == 0)
            {
                return lDestroyed;
            }
            lDestroyed += lPass;
        }
    }

    // Poll pending completions outside the lock (callbacks may call LoadAsync).
    // Keep the ones still loading, plus any registered during firing.
    void ResourceManager::FirePendingCallbacks()
    {
        TDynArray<TFunction<bool()>> lBatch;
        {
            TLockGuard<RecursiveMutex> lLock(m_Mutex);
            if (m_PendingCallbacks.empty()) { return; }
            lBatch.swap(m_PendingCallbacks);
        }

        TDynArray<TFunction<bool()>> lStillPending;
        for (TFunction<bool()>& lPoll : lBatch)
        {
            if (!lPoll()) { lStillPending.emplace_back(Move(lPoll)); } // still loading
        }

        TLockGuard<RecursiveMutex> lLock(m_Mutex);
        for (TFunction<bool()>& lNew : m_PendingCallbacks) { lStillPending.emplace_back(Move(lNew)); }
        m_PendingCallbacks.swap(lStillPending);
    }

    void ResourceManager::FlushAll()
    {
        // Pools are flushed in creation order; each reports what is still referenced.
        TLockGuard<RecursiveMutex> lLock(m_Mutex);
        // Drop pending completions first (each holds a claim), so async loads do not report leaks.
        m_PendingCallbacks.clear();
        Uint32 lLeaked = 0;
        for (TUniquePtr<IResourcePool>& lPool : m_Pools)
        {
            if (lPool)
            {
                lLeaked += lPool->UnloadAll();
            }
        }
        m_Deps.Clear();

        if (lLeaked > 0)
        {
            OPAAX_LOG(LogResourcePool, Error, "Leak at flush: {} resource(s) still held, listed above", lLeaked);
        }
    }

    void ResourceManager::AddDependencyEdge(Uint32 InParentId, Uint32 InChildId)
    {
        TLockGuard<RecursiveMutex> lLock(m_Mutex);
        m_Deps.AddEdge(InParentId, InChildId);
    }
}
