#pragma once

#include "Core/String/OpaaxString.hpp"

namespace Opaax::Editor
{
    // =============================================================================
    // DialogText — text an OS dialog shows as written. tinyfiledialogs refuses a title or a message
    //   holding a straight quote (it shows "INVALID MESSAGE WITH QUOTES" instead), so they become
    //   typographic quotes, which read the same. Header-only, so the tests use it without the editor.
    // =============================================================================
    namespace DialogText
    {
        /** InText with ' as a right single quote and " as a right double quote (UTF-8). */
        inline OpaaxString WithoutStraightQuotes(const OpaaxString& InText)
        {
            OpaaxString lText;
            for (Uint32 lIndex = 0; lIndex < InText.GetLength(); ++lIndex)
            {
                const char lChar = InText[lIndex];
                if (lChar == '\'')     { lText += "\xE2\x80\x99"; }
                else if (lChar == '"') { lText += "\xE2\x80\x9D"; }
                else                   { lText += lChar; }
            }
            return lText;
        }
    }
}
