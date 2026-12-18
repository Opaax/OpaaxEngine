#pragma once

#include "Core/Crypto/ChaCha20.h"
#include "Core/Crypto/Sha256.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringView.hpp"

// =============================================================================
// Pak — many files in one, as Godot's .pck (Docs/Packaging.md):
//
//   offset 0   "OPAK"
//          4   format version (2 bytes), flags (2 bytes; bit 0: encrypted)
//          8   index offset (8 bytes), index size (8 bytes), number of files (4 bytes)
//          28  index nonce (12 bytes)
//          40  HMAC-SHA256 of the 40 bytes above and the index as stored (32 bytes)
//          72  the files' bytes, one after the other, sorted by path; then the index
//
//   index, per file: path length (2 bytes), path, offset (8), stored size (8), size (8), codec (1),
//   nonce (12), SHA-256 of the stored bytes (32).
//
//   Numbers are little endian. The same files and key always give the same bytes: an unchanged build
//   changes nothing, and a store's update stays small.
// =============================================================================
namespace Opaax::Pak
{
    /** The format this engine writes. A pak from a newer one is refused. */
    inline constexpr Uint16 FORMAT_VERSION = 1;

    /** The bytes before the first file. */
    inline constexpr Uint32 HEADER_SIZE = 72;

    /** The bytes of an index entry besides its path. */
    inline constexpr Uint32 ENTRY_FIXED_SIZE = 2 + 8 + 8 + 8 + 1 + 12 + 32;

    inline constexpr Uint16 FLAG_ENCRYPTED = 1u << 0;

    /** A game's secret: its Save.key (SaveKey). */
    using GameKey = TFixedArray<Uint8, 32>;

    /** How a file's bytes are stored. */
    enum class ECodec : Uint8
    {
        Stored = 0
    };

    /** The keys of a pak, made from a game's. */
    struct Keys
    {
        Crypto::ChaCha20Key  Encrypt{};
        Crypto::Sha256Digest Sign{};
        Crypto::Sha256Digest Nonce{};
        bool                 bEncrypts = false;
    };

    /**
     * The keys for InGameKey's paks. None of them gives the game's key back.
     * Without a key the pak is readable by anyone, and its signature only finds damage.
     */
    Keys DeriveKeys(const TOptional<GameKey>& InGameKey) noexcept;

    /** A file in a pak. */
    struct Entry
    {
        OpaaxString           Path;             // "Project/Assets/Maps/Main.opaaxmap"
        Uint64                Offset     = 0;   // from the pak's start
        Uint64                StoredSize = 0;
        Uint64                Size       = 0;
        ECodec                Codec      = ECodec::Stored;
        Crypto::ChaCha20Nonce Nonce{};
        Crypto::Sha256Digest  Hash{};           // of the bytes as stored
    };

    /** A path a pak can hold: names separated by '/', none of them empty, "." or "..", no '\' and no ':'. */
    bool IsValidPath(OpaaxStringView InPath) noexcept;

    /** InPath as a pak looks it up: ASCII letters in lower case, as a file name on Windows ignores it. */
    OpaaxString LookupKey(OpaaxStringView InPath);
}
