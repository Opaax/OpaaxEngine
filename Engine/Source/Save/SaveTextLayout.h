#pragma once

#include "Core/OpaaxTypes.h"

namespace Opaax
{
    // =============================================================================
    // ESaveTextLayout — how a save's JSON is laid out. The storage that writes a slot says which
    //   (ISaveStorage::GetTextLayout); reading takes either.
    // =============================================================================
    enum class ESaveTextLayout : Uint8
    {
        /** Indented by 4, keys sorted: a person can read and edit it. */
        Readable,

        /** No whitespace, keys sorted: for a file only the game reads (an encrypted save). */
        Compact
    };
}
