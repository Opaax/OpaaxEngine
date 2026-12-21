#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Save/SaveProtection.h"

// =============================================================================
// SaveFileDecoder — any save file as the text it holds, for a developer: one a player sent with a bug
//   report, or a ship build's own. Wherever the file is, and whoever wrote it: the player's game or a
//   script's run.
// =============================================================================
namespace Opaax::SaveFileDecoder
{
    /**
     * Reads the save file at InPath. A file that is not protected is given as it is. A protected one is
     * written compact (ESaveTextLayout): its JSON is given indented, as a plain save is.
     * @param InGameKey The game's key (SaveKey::Get): a protected file needs it
     * @param OutText Receives the text. Untouched on failure.
     * @param OutError Why it failed
     */
    bool Decode(const OpaaxString& InPath, const TOptional<SaveProtection::GameKey>& InGameKey, OpaaxString& OutText,
                OpaaxString& OutError);

    /** Decode, then writes the text to InOutPath, replacing the file there. Never over the save itself. */
    bool DecodeToFile(const OpaaxString& InPath, const OpaaxString& InOutPath,
                      const TOptional<SaveProtection::GameKey>& InGameKey, OpaaxString& OutError);
}
