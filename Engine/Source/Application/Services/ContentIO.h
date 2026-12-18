#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

// =============================================================================
// ContentIO — reads a file the game ships, through the app's IContentFiles: what a resource's
//   LoadSource, a config and a level read with. Same calls as FileIO, which is for the player's files
//   and for tools: a shipped game's content is not loose files FileIO could open. Any thread.
//   CTest's ContentReads lists what reads content past it (CMake/CheckContentReads.cmake).
// =============================================================================
namespace Opaax::ContentIO
{
    /** IContentFiles::ReadAllBytes. */
    bool ReadAllBytes(const OpaaxString& InAbsPath, TDynArray<Uint8>& OutBytes);

    /** IContentFiles::ReadAllText. */
    OpaaxString ReadAllText(const OpaaxString& InAbsPath);

    /** IContentFiles::IsFile. */
    bool IsFile(const OpaaxString& InAbsPath);
}
