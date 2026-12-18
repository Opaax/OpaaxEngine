#pragma once

#include "Core/OpaaxTypes.h"
#include "Save/SaveProtection.h"

// =============================================================================
// SaveKey — the key of the game this program is, which its saves are protected with. opaax_add_game
//   reads it from <Game>/Save.key and compiles it into the game's module, in two halves: the key is
//   not in the program as it is in the file. A program with no game (the engine's tests) and a game
//   with no Save.key have none.
// =============================================================================
namespace Opaax::SaveKey
{
    /** Hands the key over while the program starts. Made by the file opaax_add_game writes, nowhere else. */
    struct Registration
    {
        /** The key is InFirst xor InSecond. Both outlive the program's use of the key. */
        Registration(const SaveProtection::GameKey& InFirst, const SaveProtection::GameKey& InSecond) noexcept;
    };

    /** The game's key, or nothing when it has none: its saves are then plain text. */
    TOptional<SaveProtection::GameKey> Get() noexcept;

    /**
     * The key in the text of a Save.key: 64 hex digits on one line; lines starting with # are comments.
     * For a tool given the file: a game has its key compiled in.
     */
    TOptional<SaveProtection::GameKey> Parse(OpaaxStringView InText) noexcept;
}
