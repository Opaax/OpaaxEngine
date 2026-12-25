// Suite: OpaaxString SSO/heap behaviour, copy/move, CStr stability, counted Append,
// SubString clamping and the numeric factories.
// OpaaxString is fully header-inline, so this suite compiles it directly.
#include <doctest.h>

#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringJson.h"
#include "Core/Hash/OpaaxHash.h"   // THash<OpaaxString>

#include "Core/OpaaxTypes.h"
#include "Core/String/CString.h"

using namespace Opaax;

TEST_CASE("OpaaxString: default-constructed is an empty SSO string")
{
    OpaaxString lStr;
    CHECK(lStr.IsEmpty());
    CHECK(lStr.GetLength() == 0u);
    CHECK_FALSE(lStr.IsUsingHeap());
    CHECK(lStr == "");
    CHECK(lStr.CStr()[0] == '\0');
}

TEST_CASE("OpaaxString: short string stays in SSO")
{
    OpaaxString lStr("hello"); // 5 <= 15
    CHECK(lStr.GetLength() == 5u);
    CHECK_FALSE(lStr.IsUsingHeap());
    CHECK(lStr == "hello");
    CHECK(CString::Equals(lStr.CStr(), "hello"));
}

TEST_CASE("OpaaxString: SSO capacity boundary is 15 chars")
{
    OpaaxString l15("123456789012345"); // exactly 15 -> SSO
    CHECK(l15.GetLength() == 15u);
    CHECK_FALSE(l15.IsUsingHeap());

    OpaaxString l16("1234567890123456"); // 16 -> heap
    CHECK(l16.GetLength() == 16u);
    CHECK(l16.IsUsingHeap());
    CHECK(l16 == "1234567890123456");
}

TEST_CASE("OpaaxString: copy is an independent, equal value")
{
    OpaaxString lA("a heap-allocated string well over fifteen chars");
    REQUIRE(lA.IsUsingHeap());

    OpaaxString lB(lA);
    CHECK(lB == lA);
    CHECK(lB.GetLength() == lA.GetLength());
    CHECK(lB.CStr() != lA.CStr()); // distinct buffers, not a shared pointer
}

TEST_CASE("OpaaxString: move transfers ownership and empties the source")
{
    OpaaxString lA("another heap string definitely beyond SSO capacity");
    REQUIRE(lA.IsUsingHeap());
    const Uint32 lLen = lA.GetLength();

    OpaaxString lB(Move(lA));
    CHECK(lB.GetLength() == lLen);
    CHECK(lB.IsUsingHeap());
    CHECK(lA.IsEmpty());            // moved-from -> valid empty SSO state
    CHECK_FALSE(lA.IsUsingHeap());
}

TEST_CASE("OpaaxString: append transitions SSO -> heap and preserves content")
{
    OpaaxString lStr("short");
    CHECK_FALSE(lStr.IsUsingHeap());

    lStr.Append("-now this is much longer than fifteen characters");
    CHECK(lStr.IsUsingHeap());
    CHECK(lStr == "short-now this is much longer than fifteen characters");
    CHECK(lStr.GetLength() == static_cast<Uint32>(CString::Length(lStr.CStr())));
}

TEST_CASE("OpaaxString: CStr stays valid + null-terminated across copy assignment")
{
    OpaaxString lA("first value that lives on the heap for sure");
    OpaaxString lB("tiny");
    lB = lA;
    CHECK(CString::Length(lB.CStr()) == lB.GetLength());
    CHECK(lB == lA);
}

// =============================================================================
// Counted Append — the primitive the other overloads forward to
// =============================================================================
TEST_CASE("OpaaxString: counted Append copies exactly Count bytes and stops there")
{
    // Not null-terminated at the cut: anything past Count must never be read.
    const char* lSource = "abcdefghij";

    OpaaxString lStr;
    lStr.Append(lSource, 3);
    CHECK(lStr == "abc");
    CHECK(lStr.GetLength() == 3u);
    CHECK(CString::Length(lStr.CStr()) == 3u);   // terminator written at Count

    lStr.Append(lSource + 3, 2);
    CHECK(lStr == "abcde");
}

TEST_CASE("OpaaxString: counted Append crosses the SSO boundary correctly")
{
    const char* lLong = "0123456789abcdefghijklmnopqrstuvwxyz";   // 36 chars

    OpaaxString lStr("short");
    REQUIRE_FALSE(lStr.IsUsingHeap());

    lStr.Append(lLong, 30);
    CHECK(lStr.IsUsingHeap());
    CHECK(lStr.GetLength() == 35u);
    CHECK(CString::Length(lStr.CStr()) == 35u);
}

TEST_CASE("OpaaxString: Append(nullptr) and zero-count are no-ops")
{
    OpaaxString lStr("keep");
    lStr.Append(nullptr, 4);
    lStr.Append("ignored", 0);
    lStr.Append(nullptr);
    CHECK(lStr == "keep");
}

TEST_CASE("OpaaxString: appending a string TO ITSELF does not read freed memory")
{
    // GrowHeap frees the buffer the source points into. Both cases matter: SSO -> heap moves the
    // bytes, heap -> heap frees the block.

    SUBCASE("SSO source, growth into the heap")
    {
        OpaaxString lStr("0123456789");         // 10 -> SSO; 20 does not fit
        REQUIRE_FALSE(lStr.IsUsingHeap());

        lStr += lStr;

        CHECK(lStr.IsUsingHeap());
        CHECK(lStr == "01234567890123456789");
        CHECK(lStr.GetLength() == 20u);
    }

    SUBCASE("heap source, reallocation frees the source block")
    {
        OpaaxString lStr("a heap string comfortably past the SSO boundary");
        REQUIRE(lStr.IsUsingHeap());
        const Uint32 lLen = lStr.GetLength();

        lStr.Append(lStr);

        CHECK(lStr.GetLength() == lLen * 2u);
        CHECK(CString::Length(lStr.CStr()) == lLen * 2u);
        CHECK(lStr.SubString(0, lLen) == lStr.SubString(lLen, lLen));
    }

    SUBCASE("a SLICE of our own buffer is just as aliased")
    {
        OpaaxString lStr("0123456789abcdef");   // 16 -> heap
        REQUIRE(lStr.IsUsingHeap());

        lStr.Append(lStr.CStr() + 4, 6);        // "456789", pointing into lStr

        CHECK(lStr == "0123456789abcdef456789");
    }
}

// =============================================================================
// Find bounds
// =============================================================================
TEST_CASE("OpaaxString: Find past the end returns -1 instead of reading on")
{
    const OpaaxString lStr("hello");

    CHECK(lStr.Find("llo")    == 2);
    CHECK(lStr.Find("l", 3)   == 3);
    CHECK(lStr.Find("", 5)    == 5);    // StartPos == Length is legal: the empty tail
    CHECK(lStr.Find("x", 6)   == -1);   // past the terminator — strstr would have walked on
    CHECK(lStr.Find("x", 999) == -1);
    CHECK(lStr.Find(nullptr)  == -1);
}

// =============================================================================
// Counted / view construction
// =============================================================================
TEST_CASE("OpaaxString: the counted ctor stops at Count and never needs a terminator")
{
    const char* lSource = "abcdefghij";

    CHECK(OpaaxString(lSource, 3) == "abc");
    CHECK(OpaaxString(lSource, 3).GetLength() == 3u);
    CHECK(CString::Length(OpaaxString(lSource, 3).CStr()) == 3u);
    CHECK(OpaaxString(lSource, 0).IsEmpty());
    CHECK(OpaaxString(nullptr, 4).IsEmpty());

    // Past SSO, so the heap path is covered too.
    const OpaaxString lLong("0123456789abcdefghijklmnop", 26);
    CHECK(lLong.IsUsingHeap());
    CHECK(lLong.GetLength() == 26u);
}

// =============================================================================
// Hashing — TUnorderedMap<OpaaxString, T> with the DEFAULT hasher
// =============================================================================
TEST_CASE("OpaaxString: THash makes it a key without naming OpaaxHash at the call site")
{
    TUnorderedMap<OpaaxString, int> lMap;
    lMap[OpaaxString("alpha")] = 1;
    lMap[OpaaxString("a key long enough to live on the heap")] = 2;

    CHECK(lMap.at(OpaaxString("alpha")) == 1);
    CHECK(lMap.at(OpaaxString("a key long enough to live on the heap")) == 2);
    CHECK(lMap.size() == 2u);

    // Equal values hash equally whichever storage they use — the map would lose entries otherwise.
    lMap[OpaaxString("alpha")] = 3;
    CHECK(lMap.size() == 2u);
    CHECK(THash<OpaaxString>{}(OpaaxString("alpha")) == THash<OpaaxString>{}(OpaaxString("alpha")));
}

// =============================================================================
// SubString
// =============================================================================
TEST_CASE("OpaaxString: SubString takes a middle slice without over-copying")
{
    const OpaaxString lStr("hello brave new world");

    CHECK(lStr.SubString(6, 5)  == "brave");
    CHECK(lStr.SubString(0, 5)  == "hello");
    CHECK(lStr.SubString(16)    == "world");   // default length = to the end
    CHECK(lStr.SubString(6, 5).GetLength() == 5u);
}

TEST_CASE("OpaaxString: SubString clamps a too-long length instead of overflowing")
{
    const OpaaxString lStr("hello brave new world");   // 21 chars

    // Start + InLength overflows Uint32 here. The old clamp compared that wrapped sum and
    // produced a copy far past the end; clamping against the remainder cannot wrap.
    CHECK(lStr.SubString(6, UINT32_MAX - 2) == "brave new world");
    CHECK(lStr.SubString(6, 999)            == "brave new world");
    CHECK(lStr.SubString(21)   .IsEmpty());   // start == length
    CHECK(lStr.SubString(1000) .IsEmpty());   // start past the end
}

// =============================================================================
// Numeric conversion
// =============================================================================
TEST_CASE("OpaaxString: FromInt / FromUInt cover the range ends")
{
    CHECK(OpaaxString::FromInt(0)     == "0");
    CHECK(OpaaxString::FromInt(42)    == "42");
    CHECK(OpaaxString::FromInt(-42)   == "-42");
    CHECK(OpaaxString::FromUInt(0u)   == "0");
    CHECK(OpaaxString::FromUInt(4242) == "4242");

    // The widest values are what size the stack buffer — 20 digits, plus a sign.
    CHECK(OpaaxString::FromInt(INT64_MIN)   == "-9223372036854775808");
    CHECK(OpaaxString::FromInt(INT64_MAX)   == "9223372036854775807");
    CHECK(OpaaxString::FromUInt(UINT64_MAX) == "18446744073709551615");

    // Past SSO (15), so these must be correct on the heap path too.
    CHECK(OpaaxString::FromUInt(UINT64_MAX).GetLength() == 20u);
    CHECK(OpaaxString::FromUInt(UINT64_MAX).IsUsingHeap());
}

TEST_CASE("OpaaxString: FromUInt composes with operator+ the way call sites use it")
{
    const OpaaxString lName = OpaaxString("SpawnedQuad_") + OpaaxString::FromUInt(7);
    CHECK(lName == "SpawnedQuad_7");
}

// =============================================================================
// Building and searching
// =============================================================================
TEST_CASE("OpaaxString: Append and + take a string, a view, a literal or a character, on either side")
{
    OpaaxString lText("ab");
    lText.Append(OpaaxStringView("cdef").SubString(0, 2));
    lText.Append('e');
    lText += 'f';
    lText += OpaaxStringView("gh");
    CHECK(lText == "abcdefgh");

    const OpaaxString lName("Ann");
    CHECK("'" + lName + "'" == "'Ann'");
    CHECK(OpaaxStringView("Hello ") + lName == "Hello Ann");
    CHECK(lName + '!' == "Ann!");
    CHECK(lName + OpaaxStringView("ie") == "Annie");

    // Past the inline buffer, a character at a time.
    OpaaxString lLong;
    for (Int32 lIndex = 0; lIndex < 40; ++lIndex) { lLong += 'x'; }
    CHECK(lLong.GetLength() == 40u);
    CHECK(lLong.IsUsingHeap());
}

TEST_CASE("OpaaxString: the view searches, Back, PopBack and range-for")
{
    const OpaaxString lPath("Maps/Arena.opaaxmap");

    CHECK(lPath.View() == "Maps/Arena.opaaxmap");
    CHECK(lPath.StartsWith("Maps/"));
    CHECK(lPath.EndsWith(".opaaxmap"));
    CHECK(lPath.Contains("Arena"));
    CHECK_FALSE(lPath.Contains("arena"));
    CHECK(lPath.Find('/') == 4);
    CHECK(lPath.Find('a', 6) == 9);
    CHECK(lPath.FindLast('a') == 17);
    CHECK(lPath.FindLast("a") == 17);
    CHECK(lPath.FindFirstOf("./") == 4);
    CHECK(lPath.FindLastOf("./") == 10);

    OpaaxString lText("abc");
    CHECK(lText.Back() == 'c');
    lText.PopBack();
    CHECK(lText == "ab");
    lText.PopBack();
    lText.PopBack();
    lText.PopBack();   // empty: nothing happens
    CHECK(lText.IsEmpty());
    CHECK(lText.Back() == '\0');

    Uint32 lDots = 0;
    for (const char lChar : lPath) { if (lChar == '.') { ++lDots; } }
    CHECK(lDots == 1u);
}

TEST_CASE("OpaaxString: Replace makes a copy, ReplaceCharInline changes in place")
{
    const OpaaxString lText("a.b.c");
    CHECK(lText.Replace(".", "::") == "a::b::c");
    CHECK(lText.Replace("x", "y") == "a.b.c");
    CHECK(lText.Replace("", "y") == "a.b.c");
    CHECK(lText.Replace("a.b.c", "") == "");
    CHECK(OpaaxString("aaa").Replace("aa", "b") == "ba");   // left to right, no overlap
    CHECK(lText == "a.b.c");                                // the original is untouched

    OpaaxString lLines("one\ntwo\nthree");
    lLines.ReplaceCharInline('\n', ' ');
    CHECK(lLines == "one two three");
}

TEST_CASE("OpaaxString: operator< is byte order, so strings sort")
{
    CHECK(OpaaxString("a") < OpaaxString("b"));
    CHECK(OpaaxString("B") < OpaaxString("a"));
    CHECK(OpaaxString("ab") < OpaaxString("abc"));
    CHECK_FALSE(OpaaxString("abc") < OpaaxString("abc"));
    CHECK(OpaaxString("") < OpaaxString("a"));

    // A byte above 127 sorts after ASCII, as unsigned.
    CHECK(OpaaxString("z") < OpaaxString("\xC3\xA9"));
}

// =============================================================================
// JSON — the string, a key, and dumped text
// =============================================================================
TEST_CASE("OpaaxString json: values and keys come across whole, an embedded NUL included")
{
    const nlohmann::json lValue = OpaaxString("Hero");
    CHECK(lValue.is_string());
    CHECK(lValue.get<OpaaxString>() == "Hero");

    const char     lRaw[] = { 'k', '\0', 'y' };
    nlohmann::json lObject = nlohmann::json::object();
    lObject[ToJsonString(OpaaxStringView(lRaw, 3))] = 1;
    REQUIRE(lObject.size() == 1u);
    CHECK(FromJsonString(lObject.begin().key()).GetLength() == 3u);

    CHECK(ToJsonText(nlohmann::json{ { "a", 1 } }) == R"({"a":1})");
    CHECK(ToJsonText(nlohmann::json{ { "a", 1 } }, 2).Contains(R"(  "a": 1)"));
}

TEST_CASE("ToJsonText: a float is written as typed, not as the double it widens to")
{
    // 0.4f widens to 0.4000000059604645; the file shows 0.4 and reads back the same float.
    const nlohmann::json lValues = { { "Scale", 0.4f }, { "Colour", { 0.95f, 0.85f, 0.35f } }, { "Whole", 3.f } };
    const OpaaxString    lText   = ToJsonText(lValues);
    CHECK(lText == R"({"Colour":[0.95,0.85,0.35],"Scale":0.4,"Whole":3.0})");

    const nlohmann::json lBack = nlohmann::json::parse(ToJsonString(lText));
    CHECK(lBack["Scale"].get<float>() == 0.4f);
    CHECK(lBack["Colour"][2].get<float>() == 0.35f);

    // What is not exactly a float stays as it is: a double, an integer, a value past a float's range.
    CHECK(ShortestFloatValue(0.1) == 0.1);
    CHECK(ShortestFloatValue(1e300) == 1e300);
    CHECK(ShortestFloatValue(static_cast<double>(1e-7f)) == 1e-7);
    CHECK(ToJsonText(nlohmann::json{ { "n", 7 }, { "d", 0.1 } }) == R"({"d":0.1,"n":7})");

    // The value given is left alone.
    CHECK(lValues["Scale"].get<double>() == static_cast<double>(0.4f));
}

TEST_CASE("OpaaxString: Reserve keeps the text, and its end")
{
    // A new buffer holds whatever was there before: without its end, the text would run on into it.
    for (int lTry = 0; lTry < 8; ++lTry)
    {
        { OpaaxString lJunk; for (int i = 0; i < 100; ++i) { lJunk += 'x'; } }

        OpaaxString lEmpty;
        lEmpty.Reserve(100);
        CHECK(CString::Length(lEmpty.CStr()) == 0);
        CHECK(lEmpty == "");

        OpaaxString lText("abc");
        lText.Reserve(100);
        CHECK(CString::Length(lText.CStr()) == 3);
        CHECK(lText == "abc");
        lText.Reserve(400);   // from one heap buffer to another
        CHECK(lText == "abc");
    }
}
