// Suite: Core/Crypto against the published test vectors (FIPS 180-4, RFC 4231, RFC 8439), and the
// system's random bytes.
#include <doctest.h>

#include "Core/Crypto/ChaCha20.h"
#include "Core/Crypto/HmacSha256.h"
#include "Core/Crypto/Sha256.h"
#include "Core/Maths/Random.h"
#include "Core/String/OpaaxString.hpp"

using namespace Opaax;

namespace
{
    const Uint8* Bytes(const OpaaxString& InText) { return reinterpret_cast<const Uint8*>(InText.CStr()); }

    OpaaxString Hex(const Uint8* InData, const Uint64 InSize)
    {
        constexpr const char* DIGITS = "0123456789abcdef";

        OpaaxString lText;
        for (Uint64 lIndex = 0; lIndex < InSize; ++lIndex)
        {
            const char lPair[] = { DIGITS[InData[lIndex] >> 4], DIGITS[InData[lIndex] & 0xF], '\0' };
            lText += lPair;
        }
        return lText;
    }

    OpaaxString Hash(const OpaaxString& InText)
    {
        const Crypto::Sha256Digest lDigest = Crypto::Sha256::Hash(Bytes(InText), InText.GetLength());
        return Hex(lDigest.data(), lDigest.size());
    }

    OpaaxString Sign(const TDynArray<Uint8>& InKey, const OpaaxString& InText)
    {
        const Crypto::Sha256Digest lDigest =
            Crypto::HmacSha256::Sign(InKey.data(), InKey.size(), Bytes(InText), InText.GetLength());
        return Hex(lDigest.data(), lDigest.size());
    }
}

TEST_CASE("Crypto: SHA-256 gives the published digests")
{
    CHECK(Hash("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(Hash("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(Hash("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq")
          == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
}

TEST_CASE("Crypto: SHA-256 of a million letters, given in parts of any size")
{
    // Parts that start and end anywhere in a 64-byte block.
    const TDynArray<Uint8> lLetters(1000, static_cast<Uint8>('a'));

    Crypto::Sha256 lHash;
    Uint64 lLeft = 1000000;
    for (Uint64 lPart = 1; lLeft > 0; lPart = lPart % 997 + 1)
    {
        const Uint64 lSize = lPart < lLeft ? lPart : lLeft;
        lHash.Update(lLetters.data(), lSize);
        lLeft -= lSize;
    }

    const Crypto::Sha256Digest lDigest = lHash.Finish();
    CHECK(Hex(lDigest.data(), lDigest.size()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST_CASE("Crypto: HMAC-SHA256 gives RFC 4231's signatures")
{
    CHECK(Sign(TDynArray<Uint8>(20, 0x0b), "Hi There")
          == "b0344c61d8db38535ca8afceaf0bf12b881dc200c9833da726e9376c2e32cff7");
    CHECK(Sign({ 'J', 'e', 'f', 'e' }, "what do ya want for nothing?")
          == "5bdcc146bf60754e6a042426089575c75a003f089d2739839dec58b964ec3843");
    // A key longer than a block.
    CHECK(Sign(TDynArray<Uint8>(131, 0xaa), "Test Using Larger Than Block-Size Key - Hash Key First")
          == "60e431591ee0b67f0d8a26aacbf5b77f8e0bc6213728c5140546040f0ee37f54");
}

TEST_CASE("Crypto: SameDigest sees a difference in any byte")
{
    const Crypto::Sha256Digest lDigest = Crypto::Sha256::Hash(nullptr, 0);
    CHECK(Crypto::SameDigest(lDigest, lDigest));

    for (Uint32 lIndex = 0; lIndex < lDigest.size(); ++lIndex)
    {
        Crypto::Sha256Digest lOther = lDigest;
        lOther[lIndex] ^= 1u;
        CHECK_FALSE(Crypto::SameDigest(lDigest, lOther));
    }
}

TEST_CASE("Crypto: ChaCha20 gives RFC 8439's bytes, and gives the text back")
{
    Crypto::ChaCha20Key lKey{};
    for (Uint32 lIndex = 0; lIndex < lKey.size(); ++lIndex) { lKey[lIndex] = static_cast<Uint8>(lIndex); }
    const Crypto::ChaCha20Nonce lNonce{ 0, 0, 0, 0, 0, 0, 0, 0x4a, 0, 0, 0, 0 };

    const OpaaxString lText("Ladies and Gentlemen of the class of '99: If I could offer you only one tip for the "
                            "future, sunscreen would be it.");
    TDynArray<Uint8> lData(Bytes(lText), Bytes(lText) + lText.GetLength());

    Crypto::ChaCha20(lKey, lNonce, 1, lData.data(), lData.size());
    CHECK(Hex(lData.data(), lData.size())
          == "6e2e359a2568f98041ba0728dd0d6981e97e7aec1d4360c20a27afccfd9fae0b"
             "f91b65c5524733ab8f593dabcd62b3571639d624e65152ab8f530c359f0861d8"
             "07ca0dbf500d6a6156a38e088a22b65e52bc514d16ccf806818ce91ab7793736"
             "5af90bbf74a35be6b40b8eedf2785e42874d");

    Crypto::ChaCha20(lKey, lNonce, 1, lData.data(), lData.size());
    CHECK(OpaaxString(reinterpret_cast<const char*>(lData.data()), static_cast<Uint32>(lData.size())) == lText);
}

TEST_CASE("Random: FillBytes fills every byte, differently each time")
{
    // Sizes that are not a whole number of words. 32 equal bytes by chance: never in practice.
    for (const Uint64 lSize : { Uint64{ 13 }, Uint64{ 32 }, Uint64{ 35 } })
    {
        TDynArray<Uint8> lSeen(lSize, 0);
        TDynArray<Uint8> lFirst(lSize, 0);
        Random::FillBytes(lFirst.data(), lSize);
        for (Uint32 lTry = 0; lTry < 64; ++lTry)
        {
            TDynArray<Uint8> lBytes(lSize, 0);
            Random::FillBytes(lBytes.data(), lSize);
            CHECK(lBytes != lFirst);
            for (Uint64 lIndex = 0; lIndex < lSize; ++lIndex) { lSeen[lIndex] |= lBytes[lIndex]; }
        }
        for (const Uint8 lByte : lSeen) { CHECK(lByte != 0); }
    }
}
