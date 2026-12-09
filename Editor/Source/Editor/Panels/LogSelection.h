#pragma once

#include "Core/Log/Logger.h"       // ELogLevel, LogEntry
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

namespace Opaax::Editor
{
    /** A level's word in the Log panel and in copied lines. */
    inline const char* LogLevelLabel(const ELogLevel InLevel) noexcept
    {
        switch (InLevel)
        {
        case ELogLevel::Trace:    return "trace";
        case ELogLevel::Info:     return "info";
        case ELogLevel::Warn:     return "warn";
        case ELogLevel::Error:    return "error";
        case ELogLevel::Critical: return "critical";
        }
        return "?";
    }

    /** One line as copied: "HH:MM:SS level Category Message". */
    inline OpaaxString LogLineText(const LogEntry& InEntry)
    {
        return OpaaxString::Format("{:02}:{:02}:{:02} {} {} {}", InEntry.Time.Hour, InEntry.Time.Minute,
                                   InEntry.Time.Second, LogLevelLabel(InEntry.Level), InEntry.Category.CStr(),
                                   InEntry.Message);
    }

    // =============================================================================
    // LogSelection — the Log panel's selected lines, by sequence. A click selects one line, Ctrl+click
    //   toggles one, Shift+click selects the shown lines from the last clicked one (Ctrl+Shift adds
    //   them). Lines are told apart by sequence, so a filter change keeps what is still shown.
    //   Header-only, so the tests use it without ImGui.
    // =============================================================================
    class LogSelection
    {
    public:
        /**
         * A click on the shown line InSequence.
         * @param InShown The shown lines' sequences, in display order (the Shift range is taken from it)
         */
        void Click(const Uint64 InSequence, const bool bInCtrl, const bool bInShift, const TDeque<Uint64>& InShown)
        {
            if (bInShift && m_bHasAnchor)
            {
                const Int64 lFrom = IndexOf(InShown, m_Anchor);
                const Int64 lTo   = IndexOf(InShown, InSequence);

                if (lFrom >= 0 && lTo >= 0)
                {
                    if (!bInCtrl) { m_Selected.clear(); }

                    const Int64 lLow  = lFrom < lTo ? lFrom : lTo;
                    const Int64 lHigh = lFrom < lTo ? lTo : lFrom;
                    for (Int64 lIndex = lLow; lIndex <= lHigh; ++lIndex)
                    {
                        m_Selected.insert(InShown[static_cast<size_t>(lIndex)]);
                    }
                    return;   // the anchor stays, so the range can be changed again
                }
            }

            if (bInCtrl)
            {
                if (m_Selected.erase(InSequence) == 0) { m_Selected.insert(InSequence); }
            }
            else
            {
                m_Selected.clear();
                m_Selected.insert(InSequence);
            }

            m_Anchor     = InSequence;
            m_bHasAnchor = true;
        }

        /** Every shown line. */
        void SelectAll(const TDeque<Uint64>& InShown)
        {
            m_Selected.clear();
            for (const Uint64 lSequence : InShown) { m_Selected.insert(lSequence); }
        }

        void Clear()
        {
            m_Selected.clear();
            m_bHasAnchor = false;
        }

        /** Drops the lines no longer shown (a filter change, old lines dropped). */
        void Retain(const TDeque<Uint64>& InShown)
        {
            TUnorderedSet<Uint64> lKept;
            for (const Uint64 lSequence : InShown)
            {
                if (m_Selected.contains(lSequence)) { lKept.insert(lSequence); }
            }
            m_Selected = Move(lKept);
        }

        bool   Contains(const Uint64 InSequence) const { return m_Selected.contains(InSequence); }
        Uint64 Count() const noexcept                  { return static_cast<Uint64>(m_Selected.size()); }

        /** The selected lines among InShown, in display order. */
        TDynArray<Uint64> InOrder(const TDeque<Uint64>& InShown) const
        {
            TDynArray<Uint64> lOrdered;
            for (const Uint64 lSequence : InShown)
            {
                if (m_Selected.contains(lSequence)) { lOrdered.emplace_back(lSequence); }
            }
            return lOrdered;
        }

    private:
        static Int64 IndexOf(const TDeque<Uint64>& InShown, const Uint64 InSequence)
        {
            for (size_t lIndex = 0; lIndex < InShown.size(); ++lIndex)
            {
                if (InShown[lIndex] == InSequence) { return static_cast<Int64>(lIndex); }
            }
            return -1;
        }

        TUnorderedSet<Uint64> m_Selected;
        Uint64                m_Anchor     = 0;
        bool                  m_bHasAnchor = false;
    };
}
