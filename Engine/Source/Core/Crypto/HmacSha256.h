#pragma once

#include "Core/Crypto/Sha256.h"

namespace Opaax::Crypto
{
    // =============================================================================
    // HmacSha256 — a signature of bytes made with a secret key (RFC 2104 over SHA-256): only who has
    //   the key can make it, or check it. The bytes may be given in several parts.
    // =============================================================================
    class HmacSha256
    {
    public:
        HmacSha256(const Uint8* InKey, Uint64 InKeySize) noexcept;

        /** Adds InSize bytes to what is signed. */
        void Update(const Uint8* InData, Uint64 InSize) noexcept { m_Inner.Update(InData, InSize); }

        /** The signature of everything added. The object is done. */
        Sha256Digest Finish() noexcept;

        /** The signature of InSize bytes. */
        static Sha256Digest Sign(const Uint8* InKey, Uint64 InKeySize, const Uint8* InData, Uint64 InSize) noexcept;

    private:
        Sha256 m_Inner;
        Sha256 m_Outer;
    };

    /**
     * Whether two digests are the same, in a time that does not depend on where they differ: a
     * signature is compared with this, never with ==.
     */
    bool SameDigest(const Sha256Digest& InA, const Sha256Digest& InB) noexcept;
}
