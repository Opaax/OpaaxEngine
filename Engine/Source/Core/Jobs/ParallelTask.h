#pragma once

#include "Core/EngineAPI.h"
#include "Core/Maths/Maths.h"
#include "Core/OpaaxTypes.h"

namespace Opaax
{
    // =============================================================================
    // ParallelTask — a loop over [0, count) shared between worker threads and the thread that finishes
    //   it. Every thread takes the next chunk until none is left, so Finish never waits for a worker
    //   that has not started (one busy loading an asset): it runs those chunks itself. That also makes
    //   a loop started from inside another one safe. Made by IJobSystem::StartParallelFor.
    // =============================================================================
    class ParallelTask
    {
        // =============================================================================
        // Shared state
        // =============================================================================
    public:
        /** Owned by the task and by the workers' jobs: one that starts late finds no chunk left. */
        struct State
        {
            TFunction<void(Uint32)> Body;
            Uint32                  Count      = 0;
            Uint32                  GrainSize  = 1;
            Uint32                  ChunkCount = 0;

            TAtomic<Uint32> NextChunk{0};
            TAtomic<Uint32> DoneChunks{0};

            /** Takes chunks and runs them until none is left. */
            void RunChunks()
            {
                for (Uint32 lChunk = NextChunk.fetch_add(1, EMemoryOrder::Relaxed); lChunk < ChunkCount;
                     lChunk = NextChunk.fetch_add(1, EMemoryOrder::Relaxed))
                {
                    const Uint32 lStart = lChunk * GrainSize;
                    const Uint32 lEnd   = lStart + Maths::Min(GrainSize, Count - lStart);
                    for (Uint32 lIndex = lStart; lIndex < lEnd; ++lIndex) { Body(lIndex); }

                    DoneChunks.fetch_add(1, EMemoryOrder::Release);
                }
            }
        };

        // =============================================================================
        // CTORs
        // =============================================================================
    public:
        ParallelTask() = default;
        explicit ParallelTask(TSharedPtr<State> InState) : m_State(Move(InState)) {}

        // =============================================================================
        // Functions
        // =============================================================================
    public:
        /**
         * Runs the chunks nobody took, then waits for the ones under way. Call it before anything the
         * body uses goes away. Nothing to do for an empty or a finished task.
         */
        void Finish()
        {
            if (!m_State) { return; }

            m_State->RunChunks();
            while (m_State->DoneChunks.load(EMemoryOrder::Acquire) < m_State->ChunkCount)
            {
                ThisThread::YieldNow();
            }
            m_State.reset();
        }

        /** True while a started loop has not been finished with Finish. */
        bool IsPending() const noexcept { return static_cast<bool>(m_State); }

        // =============================================================================
        // Members
        // =============================================================================
    private:
        TSharedPtr<State> m_State;
    };
}
