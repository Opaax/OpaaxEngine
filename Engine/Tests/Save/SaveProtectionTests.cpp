// Suite: the protected save format — a text comes back from its file, and any other file is refused:
// changed, cut, signed with another key, from a newer engine, or plain.
#include <doctest.h>

#include "Save/SaveKey.h"
#include "Save/SaveProtection.h"

using namespace Opaax;

namespace
{
    SaveProtection::GameKey TestKey(const Uint8 InFirst = 1)
    {
        SaveProtection::GameKey lKey{};
        for (Uint32 lIndex = 0; lIndex < lKey.size(); ++lIndex) { lKey[lIndex] = static_cast<Uint8>(InFirst + lIndex); }
        return lKey;
    }

    const SaveProtection::Keys PLAYER_KEYS = SaveProtection::DeriveKeys(TestKey(), SaveProtection::EWriter::Player);

    constexpr Crypto::ChaCha20Nonce NONCE{ 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };

    const char* const SAVE_TEXT = "{ \"Class\": \"RunSave\", \"Properties\": { \"BestTime\": 41.5 } }";

    /** InFile with the byte at InAt replaced. */
    OpaaxString WithByte(const OpaaxString& InFile, const Uint32 InAt, const char InByte)
    {
        TDynArray<char> lBytes(InFile.CStr(), InFile.CStr() + InFile.GetLength());
        lBytes[InAt] = InByte;
        return OpaaxString(lBytes.data(), static_cast<Uint32>(lBytes.size()));
    }
}

TEST_CASE("SaveProtection: a text comes back whole, whatever it holds")
{
    OpaaxString lLong;
    while (lLong.GetLength() < 1024 * 1024) { lLong += SAVE_TEXT; }

    const OpaaxString lTexts[] = { OpaaxString(), OpaaxString(SAVE_TEXT), OpaaxString("Zo\xC3\xA9 \xE2\x9C\x93"),
                                   OpaaxString("a\0b", 3), lLong };
    for (const OpaaxString& lText : lTexts)
    {
        const OpaaxString lFile = SaveProtection::Protect(lText, PLAYER_KEYS, SaveProtection::NewNonce());
        CHECK(lFile.GetLength() == SaveProtection::HEADER_SIZE + lText.GetLength());
        CHECK(SaveProtection::IsProtected(lFile));

        OpaaxString lRead("before");
        CHECK(SaveProtection::Unprotect(lFile, PLAYER_KEYS, lRead) == ESaveResult::Ok);
        // As views: a string compares up to its first null.
        CHECK(lRead.View() == lText.View());
        CHECK(lRead.GetLength() == lText.GetLength());
    }
}

TEST_CASE("SaveProtection: compact and indented text are kept byte for byte, flags left at 0")
{
    const char* const lCompact  = "{\"Class\":\"RunSave\",\"Properties\":{\"BestTime\":41.5}}";
    const char* const lIndented = "{\n    \"Class\": \"RunSave\",\n    \"Properties\": {\n        \"BestTime\": 41.5\n    }\n}";

    for (const char* lText : { lCompact, lIndented })
    {
        const OpaaxString lFile = SaveProtection::Protect(lText, PLAYER_KEYS, NONCE);
        CHECK(lFile.GetLength() == SaveProtection::HEADER_SIZE + OpaaxString(lText).GetLength());

        // Bytes 6 and 7: free for a later format (a compressed payload).
        CHECK(lFile.CStr()[6] == 0);
        CHECK(lFile.CStr()[7] == 0);

        OpaaxString lRead;
        REQUIRE(SaveProtection::Unprotect(lFile, PLAYER_KEYS, lRead) == ESaveResult::Ok);
        CHECK(lRead == lText);
    }
}

TEST_CASE("SaveProtection: the file shows nothing of the text, and two writes of it differ")
{
    const OpaaxString lFirst  = SaveProtection::Protect(SAVE_TEXT, PLAYER_KEYS, SaveProtection::NewNonce());
    const OpaaxString lSecond = SaveProtection::Protect(SAVE_TEXT, PLAYER_KEYS, SaveProtection::NewNonce());

    CHECK_FALSE(lFirst.View().Contains("BestTime"));
    CHECK_FALSE(lFirst.View() == lSecond.View());
}

TEST_CASE("SaveProtection: a change to any byte is refused, and the text is left as it was")
{
    const OpaaxString lFile = SaveProtection::Protect(SAVE_TEXT, PLAYER_KEYS, NONCE);

    for (Uint32 lAt = 0; lAt < lFile.GetLength(); ++lAt)
    {
        const OpaaxString lChanged = WithByte(lFile, lAt, static_cast<char>(lFile.CStr()[lAt] ^ 1));

        OpaaxString       lRead("before");
        const ESaveResult lResult = SaveProtection::Unprotect(lChanged, PLAYER_KEYS, lRead);
        CAPTURE(lAt);
        // The version's own bytes may make it a newer file: refused all the same.
        CHECK(lResult != ESaveResult::Ok);
        CHECK((lResult == ESaveResult::Corrupt || lAt == 4 || lAt == 5));
        CHECK(lRead == "before");
    }
}

TEST_CASE("SaveProtection: a file cut anywhere, or with bytes added, is Corrupt")
{
    const OpaaxString lFile = SaveProtection::Protect(SAVE_TEXT, PLAYER_KEYS, NONCE);

    OpaaxString lRead;
    for (Uint32 lSize = 0; lSize < lFile.GetLength(); ++lSize)
    {
        CAPTURE(lSize);
        CHECK(SaveProtection::Unprotect(lFile.View().SubString(0, lSize), PLAYER_KEYS, lRead) == ESaveResult::Corrupt);
    }
    CHECK(SaveProtection::Unprotect(lFile + "x", PLAYER_KEYS, lRead) == ESaveResult::Corrupt);
}

TEST_CASE("SaveProtection: another game's key, and a script's, do not read the player's save")
{
    const OpaaxString lFile = SaveProtection::Protect(SAVE_TEXT, PLAYER_KEYS, NONCE);

    const SaveProtection::Keys lOther  = SaveProtection::DeriveKeys(TestKey(2), SaveProtection::EWriter::Player);
    const SaveProtection::Keys lScript = SaveProtection::DeriveKeys(TestKey(), SaveProtection::EWriter::Script);

    OpaaxString lRead;
    CHECK(SaveProtection::Unprotect(lFile, lOther, lRead) == ESaveResult::Corrupt);
    CHECK(SaveProtection::Unprotect(lFile, lScript, lRead) == ESaveResult::Corrupt);

    const OpaaxString lScripted = SaveProtection::Protect(SAVE_TEXT, lScript, NONCE);
    CHECK(SaveProtection::Unprotect(lScripted, PLAYER_KEYS, lRead) == ESaveResult::Corrupt);
    CHECK(SaveProtection::Unprotect(lScripted, lScript, lRead) == ESaveResult::Ok);
}

TEST_CASE("SaveProtection: a newer format is NewerVersion, a plain save Corrupt and not signed")
{
    const OpaaxString lFile  = SaveProtection::Protect(SAVE_TEXT, PLAYER_KEYS, NONCE);
    const OpaaxString lNewer = WithByte(lFile, 4, static_cast<char>(SaveProtection::FORMAT_VERSION + 1));

    OpaaxString lRead;
    OpaaxString lError;
    CHECK(SaveProtection::Unprotect(lNewer, PLAYER_KEYS, lRead, &lError) == ESaveResult::NewerVersion);

    CHECK_FALSE(SaveProtection::IsProtected(SAVE_TEXT));
    CHECK(SaveProtection::Unprotect(SAVE_TEXT, PLAYER_KEYS, lRead, &lError) == ESaveResult::Corrupt);
    CHECK(lError == "it is not signed");
}

TEST_CASE("SaveKey: the key is read from the text of a Save.key, or nothing when it is not one")
{
    const OpaaxString lDigits = "000102030405060708090a0b0c0d0e0f101112131415161718191A1B1C1D1E1F";

    // As MakeSaveKey writes it, with any line ends.
    const OpaaxString lFiles[] = { lDigits, "# The key.\n# 2 lines: keep it\n" + lDigits + "\n",
                                   "# The key.\r\n" + lDigits + "\r\n" };
    for (const OpaaxString& lFile : lFiles)
    {
        const TOptional<SaveProtection::GameKey> lKey = SaveKey::Parse(lFile);
        REQUIRE(lKey.has_value());
        for (Uint32 lIndex = 0; lIndex < lKey->size(); ++lIndex) { CHECK((*lKey)[lIndex] == lIndex); }
    }

    CHECK_FALSE(SaveKey::Parse("").has_value());
    CHECK_FALSE(SaveKey::Parse("# only a comment").has_value());
    CHECK_FALSE(SaveKey::Parse(lDigits.SubString(1)).has_value());     // one digit short
    CHECK_FALSE(SaveKey::Parse(lDigits + "0").has_value());            // one too many
    CHECK_FALSE(SaveKey::Parse("g" + lDigits.SubString(1)).has_value());
}
