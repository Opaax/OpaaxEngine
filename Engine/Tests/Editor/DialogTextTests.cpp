// Suite: text for OS dialogs (Editor/UI/DialogText.hpp).
//
// tinyfiledialogs refuses a straight quote in a message, so quotes become typographic ones; the rest
// of the text, accents included, is kept.
#include <doctest.h>

#include "Editor/UI/DialogText.hpp"

using namespace Opaax;
using namespace Opaax::Editor;

TEST_CASE("DialogText: straight quotes become typographic, the rest is kept")
{
    CHECK(DialogText::WithoutStraightQuotes(OpaaxString("Rename 'A' to \"B\"?"))
          == OpaaxString("Rename \xE2\x80\x99" "A\xE2\x80\x99 to \xE2\x80\x9D" "B\xE2\x80\x9D?"));

    CHECK(DialogText::WithoutStraightQuotes(OpaaxString("caf\xC3\xA9 / Levels")) == OpaaxString("caf\xC3\xA9 / Levels"));
    CHECK(DialogText::WithoutStraightQuotes(OpaaxString()).IsEmpty());

    // Nothing tinyfiledialogs refuses is left.
    CHECK(DialogText::WithoutStraightQuotes(OpaaxString("'\"'")).Find("'") < 0);
    CHECK(DialogText::WithoutStraightQuotes(OpaaxString("'\"'")).Find("\"") < 0);
}
