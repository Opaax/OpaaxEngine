#pragma once

#include "Core/Pak/PakFormat.h"

namespace Opaax::Pak
{
    /** A file to put in a pak. */
    struct SourceFile
    {
        OpaaxString      Path;    // its path in the pak (IsValidPath)
        TDynArray<Uint8> Bytes;
    };

    /**
     * The bytes of a pak holding InFiles, in any order. The same files and keys give the same bytes.
     * @param OutError Why it failed: a path a pak cannot hold, or two that differ only by case
     */
    bool Build(TDynArray<SourceFile> InFiles, const Keys& InKeys, TDynArray<Uint8>& OutPak, OpaaxString& OutError);
}
