// Suite: ExpandTokens (Core/String/OpaaxTokenText.h) — the {Name} tokens of a pattern, written by the
// caller; doubled braces, unknown tokens and braces without their pair.
#include <doctest.h>

#include "Core/String/OpaaxTokenText.h"

using namespace Opaax;

namespace
{
    /** Knows {name}, written "Ana", and {none}, written as nothing. */
    bool WriteKnown(const OpaaxStringView InName, OpaaxString& InOutText)
    {
        if (InName == "name") { InOutText += "Ana"; return true; }
        return InName == "none";
    }

    OpaaxString Expand(const char* InPattern, OpaaxString* OutUnknown = nullptr)
    {
        return ExpandTokens(OpaaxStringView(InPattern), WriteKnown, OutUnknown);
    }
}

TEST_CASE("ExpandTokens: each known token is replaced, the rest of the text is kept")
{
    CHECK(Expand("") == "");
    CHECK(Expand("no token") == "no token");
    CHECK(Expand("{name}") == "Ana");
    CHECK(Expand("Hello {name}, bye {name}!") == "Hello Ana, bye Ana!");
    CHECK(Expand("[{none}]") == "[]");
    CHECK(Expand("\xC3\xA9 {name} \xC3\xA9") == "\xC3\xA9 Ana \xC3\xA9");
}

TEST_CASE("ExpandTokens: a doubled brace is one brace, and a brace without its pair stays")
{
    CHECK(Expand("{{name}}") == "{name}");
    CHECK(Expand("{{{name}}}") == "{Ana}");
    CHECK(Expand("a } b") == "a } b");
    CHECK(Expand("a { b") == "a { b");
    CHECK(Expand("{") == "{");
    CHECK(Expand("{ {name}") == "{ Ana");
}

TEST_CASE("ExpandTokens: an unknown token stays as written, and the first one is told")
{
    OpaaxString lUnknown("left from before");
    CHECK(Expand("{name}", &lUnknown) == "Ana");
    CHECK(lUnknown.IsEmpty());

    CHECK(Expand("{who} and {what} and {name}", &lUnknown) == "{who} and {what} and Ana");
    CHECK(lUnknown == "{who}");

    CHECK(Expand("{}", &lUnknown) == "{}");
    CHECK(lUnknown == "{}");
}
