#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringView.hpp"

namespace Opaax
{
    /** Appends what the token InName (without its braces) shows to InOutText. @return False when it is not a known one */
    using FWriteToken = TFunction<bool(OpaaxStringView InName, OpaaxString& InOutText)>;

    /**
     * InPattern with each {Name} replaced by what InWrite gives for it. {{ and }} write a brace; an
     * unknown token, and a brace without its pair, stay as written.
     * @param OutUnknown When given, the first unknown token with its braces, or empty
     */
    OpaaxString ExpandTokens(OpaaxStringView InPattern, const FWriteToken& InWrite, OpaaxString* OutUnknown = nullptr);
}
