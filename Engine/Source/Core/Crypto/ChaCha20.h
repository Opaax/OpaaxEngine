#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"

// =============================================================================
// ChaCha20 — a fast cipher (RFC 8439): bytes unreadable without the key. It hides and does not
//   protect: a changed byte decrypts to another one without a word, so sign what is encrypted
//   (HmacSha256) and check that first.
// =============================================================================
namespace Opaax::Crypto
{
    using ChaCha20Key = TFixedArray<Uint8, 32>;

    /** Given with the encrypted bytes, not secret. Never used twice with one key. */
    using ChaCha20Nonce = TFixedArray<Uint8, 12>;

    /**
     * Encrypts InOutData in place, or decrypts it: the same operation does both.
     * @param InCounter The first block's number; 64 bytes a block
     */
    void ChaCha20(const ChaCha20Key& InKey, const ChaCha20Nonce& InNonce, Uint32 InCounter, Uint8* InOutData,
                  Uint64 InSize) noexcept;
}
