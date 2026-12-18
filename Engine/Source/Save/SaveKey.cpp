#include "Save/SaveKey.h"

#include "Core/String/Char.h"

namespace Opaax::SaveKey
{
    namespace
    {
        // Set before main, from another file: plain pointers, ready whatever the order of the files.
        const SaveProtection::GameKey* s_First  = nullptr;
        const SaveProtection::GameKey* s_Second = nullptr;

        /** The value of a hex digit, or -1. */
        constexpr Int32 HexValue(const char InChar) noexcept
        {
            const char lChar = Char::ToLower(InChar);
            if (Char::IsDigit(lChar)) { return lChar - '0'; }
            return (lChar >= 'a' && lChar <= 'f') ? lChar - 'a' + 10 : -1;
        }
    }

    Registration::Registration(const SaveProtection::GameKey& InFirst, const SaveProtection::GameKey& InSecond) noexcept
    {
        s_First  = &InFirst;
        s_Second = &InSecond;
    }

    TOptional<SaveProtection::GameKey> Get() noexcept
    {
        if (s_First == nullptr || s_Second == nullptr)
        {
            return NullOpt;
        }

        SaveProtection::GameKey lKey{};
        for (Uint32 lIndex = 0; lIndex < lKey.size(); ++lIndex)
        {
            lKey[lIndex] = static_cast<Uint8>((*s_First)[lIndex] ^ (*s_Second)[lIndex]);
        }
        return lKey;
    }

    TOptional<SaveProtection::GameKey> Parse(const OpaaxStringView InText) noexcept
    {
        SaveProtection::GameKey lKey{};
        Uint32                  lDigits    = 0;
        bool                    bLineStart = true;
        bool                    bComment   = false;

        for (const char lChar : InText)
        {
            if (lChar == '\n')
            {
                bLineStart = true;
                bComment   = false;
                continue;
            }
            if (bLineStart) { bComment = lChar == '#'; }
            bLineStart = false;
            if (bComment || Char::IsSpace(lChar)) { continue; }

            const Int32 lValue = HexValue(lChar);
            if (lValue < 0 || lDigits == lKey.size() * 2)
            {
                return NullOpt;
            }
            lKey[lDigits / 2] = static_cast<Uint8>(lKey[lDigits / 2] << 4 | lValue);
            ++lDigits;
        }

        if (lDigits != lKey.size() * 2)
        {
            return NullOpt;
        }
        return lKey;
    }
}
