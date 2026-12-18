#include "Core/Pak/PakFormat.h"

#include "Core/Crypto/HmacSha256.h"
#include "Core/String/Char.h"

namespace Opaax::Pak
{
    namespace
    {
        Crypto::Sha256Digest DeriveKey(const GameKey& InGameKey, const OpaaxStringView InLabel) noexcept
        {
            return Crypto::HmacSha256::Sign(InGameKey.data(), InGameKey.size(),
                                            reinterpret_cast<const Uint8*>(InLabel.Data()), InLabel.GetLength());
        }
    }

    Keys DeriveKeys(const TOptional<GameKey>& InGameKey) noexcept
    {
        // Labels of their own: a pak's keys say nothing about the saves' (SaveProtection).
        const GameKey lGameKey = InGameKey.has_value() ? *InGameKey : GameKey{};

        Keys lKeys;
        lKeys.Encrypt   = DeriveKey(lGameKey, "opaax.pak.encrypt");
        lKeys.Sign      = DeriveKey(lGameKey, "opaax.pak.sign");
        lKeys.Nonce     = DeriveKey(lGameKey, "opaax.pak.nonce");
        lKeys.bEncrypts = InGameKey.has_value();
        return lKeys;
    }

    bool IsValidPath(const OpaaxStringView InPath) noexcept
    {
        if (InPath.IsEmpty() || InPath.GetLength() > TNumericLimits<Uint16>::max())
        {
            return false;
        }

        Uint32 lStart = 0;
        for (Uint32 lAt = 0; lAt <= InPath.GetLength(); ++lAt)
        {
            if (lAt < InPath.GetLength())
            {
                const char lChar = InPath[lAt];
                if (lChar == '\\' || lChar == ':' || lChar == '\0') { return false; }
                if (lChar != '/') { continue; }
            }

            const OpaaxStringView lName = InPath.SubString(lStart, lAt - lStart);
            if (lName.IsEmpty() || lName == "." || lName == "..") { return false; }
            lStart = lAt + 1;
        }
        return true;
    }

    OpaaxString LookupKey(const OpaaxStringView InPath)
    {
        OpaaxString lKey;
        lKey.Reserve(InPath.GetLength());
        for (const char lChar : InPath)
        {
            lKey.Append(Char::ToLower(lChar));
        }
        return lKey;
    }
}
