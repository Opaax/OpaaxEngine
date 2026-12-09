// Suite: the Log panel's line selection and copied text (Editor/Panels/LogSelection.h).
//
// A click selects one line, Ctrl+click toggles one, Shift+click takes the shown lines from the last
// clicked one (Ctrl+Shift adds them). A filter change drops what is no longer shown. A copied line
// reads "HH:MM:SS level Category Message".
#include <doctest.h>

#include "Editor/Panels/LogSelection.h"

using namespace Opaax;
using namespace Opaax::Editor;

namespace
{
    TDeque<Uint64> Shown(const TInitArray<Uint64> InSequences)
    {
        return TDeque<Uint64>(InSequences);
    }

    TDynArray<Uint64> Seq(const TInitArray<Uint64> InSequences)
    {
        return TDynArray<Uint64>(InSequences);
    }
}

TEST_CASE("LogSelection: a click selects one line, another click replaces it")
{
    const TDeque<Uint64> lShown = Shown({ 1, 2, 3, 4 });
    LogSelection         lSelection;

    lSelection.Click(2, false, false, lShown);
    CHECK(lSelection.InOrder(lShown) == Seq({ 2 }));

    lSelection.Click(4, false, false, lShown);
    CHECK(lSelection.InOrder(lShown) == Seq({ 4 }));
}

TEST_CASE("LogSelection: Ctrl+click toggles a line")
{
    const TDeque<Uint64> lShown = Shown({ 1, 2, 3, 4 });
    LogSelection         lSelection;

    lSelection.Click(1, false, false, lShown);
    lSelection.Click(3, true, false, lShown);
    CHECK(lSelection.InOrder(lShown) == Seq({ 1, 3 }));

    lSelection.Click(1, true, false, lShown);
    CHECK(lSelection.InOrder(lShown) == Seq({ 3 }));
}

TEST_CASE("LogSelection: Shift+click takes the shown range, either direction, and keeps its anchor")
{
    // Sequences skip numbers: the range follows what is shown, not the sequence numbers.
    const TDeque<Uint64> lShown = Shown({ 10, 12, 15, 20, 21 });
    LogSelection         lSelection;

    lSelection.Click(12, false, false, lShown);
    lSelection.Click(20, false, true, lShown);
    CHECK(lSelection.InOrder(lShown) == Seq({ 12, 15, 20 }));

    // Same anchor, the other way.
    lSelection.Click(10, false, true, lShown);
    CHECK(lSelection.InOrder(lShown) == Seq({ 10, 12 }));
}

TEST_CASE("LogSelection: Ctrl+Shift adds a range to the selection")
{
    const TDeque<Uint64> lShown = Shown({ 1, 2, 3, 4, 5, 6 });
    LogSelection         lSelection;

    lSelection.Click(1, false, false, lShown);
    lSelection.Click(4, true, false, lShown);   // anchor 4
    lSelection.Click(6, true, true, lShown);
    CHECK(lSelection.InOrder(lShown) == Seq({ 1, 4, 5, 6 }));
}

TEST_CASE("LogSelection: Shift with no anchor is a plain click")
{
    const TDeque<Uint64> lShown = Shown({ 1, 2, 3 });
    LogSelection         lSelection;

    lSelection.Click(2, false, true, lShown);
    CHECK(lSelection.InOrder(lShown) == Seq({ 2 }));
}

TEST_CASE("LogSelection: Retain drops hidden lines; SelectAll and Clear")
{
    LogSelection lSelection;
    lSelection.SelectAll(Shown({ 1, 2, 3, 4 }));
    CHECK(lSelection.Count() == 4);

    const TDeque<Uint64> lFiltered = Shown({ 2, 4 });
    lSelection.Retain(lFiltered);
    CHECK(lSelection.Count() == 2);
    CHECK(lSelection.InOrder(Shown({ 1, 2, 3, 4 })) == Seq({ 2, 4 }));

    lSelection.Clear();
    CHECK(lSelection.Count() == 0);
}

TEST_CASE("LogSelection: a copied line has its time, level, category and message")
{
    LogEntry lEntry;
    lEntry.Time.Hour   = 9;
    lEntry.Time.Minute = 5;
    lEntry.Time.Second = 3;
    lEntry.Level       = ELogLevel::Warn;
    lEntry.Category    = OPAAX_ID("EntityOps");
    lEntry.Message     = OpaaxString("Rename: 'Grunt' is taken");

    CHECK(LogLineText(lEntry) == OpaaxString("09:05:03 warn EntityOps Rename: 'Grunt' is taken"));
}
