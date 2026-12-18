#pragma once

#include "Core/Crypto/ChaCha20.h"
#include "Core/Crypto/HmacSha256.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Save/SaveResult.h"

// =============================================================================
// SaveProtection — a save's text made unreadable and signed, so an edited file is refused:
//
//   offset 0   "OPXS"
//          4   format version (2 bytes), flags (2 bytes, 0)
//          8   nonce (12 bytes), new for each write
//          20  payload size (4 bytes)
//          24  HMAC-SHA256 of the 24 bytes above and the payload (32 bytes)
//          56  payload: the text, encrypted with ChaCha20
//
//   Numbers are little endian. Bytes only, no disk: ProtectedSaveStorage puts it over the files.
//   The key ships in the game, so this stops editing a save, not someone who takes the game apart.
// =============================================================================
namespace Opaax::SaveProtection
{
    /** The format this engine writes. A file from a newer one is refused. */
    inline constexpr Uint16 FORMAT_VERSION = 1;

    /** The bytes before the payload. */
    inline constexpr Uint32 HEADER_SIZE = 56;

    /** A game's secret (SaveKey). */
    using GameKey = TFixedArray<Uint8, 32>;

    /**
     * Who writes the saves. A run driven by a script (--exec, --automation) can write any save, in a
     * ship build too: it signs with keys of its own, so the player's game refuses what it wrote.
     */
    enum class EWriter : Uint8
    {
        Player,
        Script
    };

    /** The two keys made from a game's: the one that encrypts never signs. */
    struct Keys
    {
        Crypto::ChaCha20Key  Encrypt{};
        Crypto::Sha256Digest Sign{};
    };

    /** InGameKey's keys for what InWriter writes. */
    Keys DeriveKeys(const GameKey& InGameKey, EWriter InWriter) noexcept;

    /** A nonce from the system's random bytes. */
    Crypto::ChaCha20Nonce NewNonce();

    /** True for bytes that start as a protected save does, whole or not. */
    bool IsProtected(OpaaxStringView InFile) noexcept;

    /** The file holding InText. InNonce is never used twice with the same keys (NewNonce). */
    OpaaxString Protect(OpaaxStringView InText, const Keys& InKeys, const Crypto::ChaCha20Nonce& InNonce);

    /**
     * The text InFile holds. The signature is checked before anything is decrypted.
     * @param OutText Receives the text. Untouched on failure.
     * @param OutError Why it failed (optional)
     * @return Corrupt for a file that is not protected, is cut, was changed, or was signed with other
     *   keys; NewerVersion when its format is above FORMAT_VERSION
     */
    ESaveResult Unprotect(OpaaxStringView InFile, const Keys& InKeys, OpaaxString& OutText,
                          OpaaxString* OutError = nullptr);
}
