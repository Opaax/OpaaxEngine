#include "Save/SaveProtection.h"

#include "Core/Maths/Random.h"
#include "Core/Memory/Memory.h"

namespace Opaax::SaveProtection
{
    namespace
    {
        constexpr OpaaxStringView MAGIC("OPXS");

        constexpr Uint32 VERSION_OFFSET   = 4;
        constexpr Uint32 NONCE_OFFSET     = 8;
        constexpr Uint32 SIZE_OFFSET      = 20;
        constexpr Uint32 SIGNATURE_OFFSET = 24;

        static_assert(NONCE_OFFSET + sizeof(Crypto::ChaCha20Nonce) == SIZE_OFFSET);
        static_assert(SIGNATURE_OFFSET + sizeof(Crypto::Sha256Digest) == HEADER_SIZE);

        template<typename T>
        void WriteNumber(Uint8* OutBytes, const T InValue) noexcept
        {
            for (Uint32 lByte = 0; lByte < sizeof(T); ++lByte)
            {
                OutBytes[lByte] = static_cast<Uint8>(InValue >> (8u * lByte));
            }
        }

        template<typename T>
        T ReadNumber(const Uint8* InBytes) noexcept
        {
            Uint32 lValue = 0;
            for (Uint32 lByte = 0; lByte < sizeof(T); ++lByte)
            {
                lValue |= static_cast<Uint32>(InBytes[lByte]) << (8u * lByte);
            }
            return static_cast<T>(lValue);
        }

        /** The signature of a whole file, its own 32 bytes left out. */
        Crypto::Sha256Digest SignFile(const Uint8* InFile, const Uint32 InSize, const Keys& InKeys) noexcept
        {
            Crypto::HmacSha256 lHmac(InKeys.Sign.data(), InKeys.Sign.size());
            lHmac.Update(InFile, SIGNATURE_OFFSET);
            lHmac.Update(InFile + HEADER_SIZE, InSize - HEADER_SIZE);
            return lHmac.Finish();
        }

        Crypto::Sha256Digest DeriveKey(const GameKey& InGameKey, const OpaaxStringView InLabel) noexcept
        {
            return Crypto::HmacSha256::Sign(InGameKey.data(), InGameKey.size(),
                                            reinterpret_cast<const Uint8*>(InLabel.Data()), InLabel.GetLength());
        }
    }

    Keys DeriveKeys(const GameKey& InGameKey, const EWriter InWriter) noexcept
    {
        // The labels are part of the format: another text makes every save unreadable.
        const bool bScript = InWriter == EWriter::Script;

        Keys lKeys;
        lKeys.Encrypt = DeriveKey(InGameKey, bScript ? "opaax.save.script.encrypt" : "opaax.save.encrypt");
        lKeys.Sign    = DeriveKey(InGameKey, bScript ? "opaax.save.script.sign" : "opaax.save.sign");
        return lKeys;
    }

    Crypto::ChaCha20Nonce NewNonce()
    {
        Crypto::ChaCha20Nonce lNonce{};
        Random::FillBytes(lNonce.data(), lNonce.size());
        return lNonce;
    }

    bool IsProtected(const OpaaxStringView InFile) noexcept
    {
        return InFile.StartsWith(MAGIC);
    }

    OpaaxString Protect(const OpaaxStringView InText, const Keys& InKeys, const Crypto::ChaCha20Nonce& InNonce)
    {
        const Uint32     lTextSize = InText.GetLength();
        TDynArray<Uint8> lFile(static_cast<size_t>(HEADER_SIZE) + lTextSize, 0);

        Memory::Copy(lFile.data(), MAGIC.Data(), MAGIC.GetLength());
        WriteNumber<Uint16>(lFile.data() + VERSION_OFFSET, FORMAT_VERSION);
        Memory::Copy(lFile.data() + NONCE_OFFSET, InNonce.data(), InNonce.size());
        WriteNumber<Uint32>(lFile.data() + SIZE_OFFSET, lTextSize);

        if (lTextSize > 0)
        {
            Memory::Copy(lFile.data() + HEADER_SIZE, InText.Data(), lTextSize);
            Crypto::ChaCha20(InKeys.Encrypt, InNonce, 0, lFile.data() + HEADER_SIZE, lTextSize);
        }

        const Uint32               lFileSize  = static_cast<Uint32>(lFile.size());
        const Crypto::Sha256Digest lSignature = SignFile(lFile.data(), lFileSize, InKeys);
        Memory::Copy(lFile.data() + SIGNATURE_OFFSET, lSignature.data(), lSignature.size());

        return OpaaxString(reinterpret_cast<const char*>(lFile.data()), lFileSize);
    }

    ESaveResult Unprotect(const OpaaxStringView InFile, const Keys& InKeys, OpaaxString& OutText, OpaaxString* OutError)
    {
        const auto lFail = [OutError](const ESaveResult InResult, const char* InWhy)
        {
            if (OutError != nullptr) { *OutError = OpaaxString(InWhy); }
            return InResult;
        };

        if (!IsProtected(InFile))
        {
            return lFail(ESaveResult::Corrupt, "it is not signed");
        }

        const Uint8* lFile = reinterpret_cast<const Uint8*>(InFile.Data());

        // Before the size: a newer format may have another header.
        if (InFile.GetLength() >= VERSION_OFFSET + sizeof(Uint16)
            && ReadNumber<Uint16>(lFile + VERSION_OFFSET) > FORMAT_VERSION)
        {
            return lFail(ESaveResult::NewerVersion, "written by a newer engine (its protection format)");
        }

        if (InFile.GetLength() < HEADER_SIZE
            || ReadNumber<Uint32>(lFile + SIZE_OFFSET) != InFile.GetLength() - HEADER_SIZE)
        {
            return lFail(ESaveResult::Corrupt, "it is cut short, or longer than it says");
        }

        Crypto::Sha256Digest lSignature{};
        Memory::Copy(lSignature.data(), lFile + SIGNATURE_OFFSET, lSignature.size());
        if (!Crypto::SameDigest(lSignature, SignFile(lFile, InFile.GetLength(), InKeys)))
        {
            return lFail(ESaveResult::Corrupt, "its signature is wrong: it was changed, or written with another key");
        }

        Crypto::ChaCha20Nonce lNonce{};
        Memory::Copy(lNonce.data(), lFile + NONCE_OFFSET, lNonce.size());

        TDynArray<Uint8> lText(lFile + HEADER_SIZE, lFile + InFile.GetLength());
        Crypto::ChaCha20(InKeys.Encrypt, lNonce, 0, lText.data(), lText.size());

        OutText = lText.empty() ? OpaaxString()
                                : OpaaxString(reinterpret_cast<const char*>(lText.data()), static_cast<Uint32>(lText.size()));
        return ESaveResult::Ok;
    }
}
