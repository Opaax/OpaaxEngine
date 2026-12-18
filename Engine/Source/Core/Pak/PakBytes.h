#pragma once

#include "Core/Crypto/HmacSha256.h"
#include "Core/Pak/PakFormat.h"

// =============================================================================
// PakBytes — what the writer and the reader of a pak share: where the header's fields are, numbers in
//   little endian, the signature.
// =============================================================================
namespace Opaax::Pak
{
    inline constexpr OpaaxStringView MAGIC("OPAK");

    inline constexpr Uint32 VERSION_OFFSET      = 4;
    inline constexpr Uint32 FLAGS_OFFSET        = 6;
    inline constexpr Uint32 INDEX_OFFSET_OFFSET = 8;
    inline constexpr Uint32 INDEX_SIZE_OFFSET   = 16;
    inline constexpr Uint32 COUNT_OFFSET        = 24;
    inline constexpr Uint32 INDEX_NONCE_OFFSET  = 28;
    inline constexpr Uint32 SIGNATURE_OFFSET    = 40;

    static_assert(INDEX_NONCE_OFFSET + sizeof(Crypto::ChaCha20Nonce) == SIGNATURE_OFFSET);
    static_assert(SIGNATURE_OFFSET + sizeof(Crypto::Sha256Digest) == HEADER_SIZE);

    template<typename T>
    void WriteNumber(Uint8* OutBytes, const T InValue) noexcept
    {
        for (Uint32 lByte = 0; lByte < sizeof(T); ++lByte)
        {
            OutBytes[lByte] = static_cast<Uint8>(static_cast<Uint64>(InValue) >> (8u * lByte));
        }
    }

    template<typename T>
    T ReadNumber(const Uint8* InBytes) noexcept
    {
        Uint64 lValue = 0;
        for (Uint32 lByte = 0; lByte < sizeof(T); ++lByte)
        {
            lValue |= static_cast<Uint64>(InBytes[lByte]) << (8u * lByte);
        }
        return static_cast<T>(lValue);
    }

    /** The signature of a pak: its header before the signature, then its index as stored. */
    inline Crypto::Sha256Digest SignPak(const Uint8* InHeader, const Uint8* InIndex, const Uint64 InIndexSize,
                                        const Keys& InKeys) noexcept
    {
        Crypto::HmacSha256 lHmac(InKeys.Sign.data(), InKeys.Sign.size());
        lHmac.Update(InHeader, SIGNATURE_OFFSET);
        lHmac.Update(InIndex, InIndexSize);
        return lHmac.Finish();
    }
}
