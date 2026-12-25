#include "Core/String/OpaaxTokenText.h"

namespace Opaax
{
    OpaaxString ExpandTokens(const OpaaxStringView InPattern, const FWriteToken& InWrite, OpaaxString* OutUnknown)
    {
        if (OutUnknown != nullptr)
        {
            OutUnknown->Clear();
        }

        constexpr Uint32 ROOM_FOR_TOKENS = 16;

        OpaaxString lResult;
        lResult.Reserve(InPattern.GetLength() + ROOM_FOR_TOKENS);

        const Uint32 lLength = InPattern.GetLength();
        Uint32       lAt     = 0;
        while (lAt < lLength)
        {
            const char lChar    = InPattern[lAt];
            const bool bDoubled = lAt + 1 < lLength && InPattern[lAt + 1] == lChar;

            if (lChar == '}')
            {
                lResult += '}';
                lAt += bDoubled ? 2 : 1;   // }} is one brace; a lone one stays
                continue;
            }
            if (lChar != '{')
            {
                lResult += lChar;
                ++lAt;
                continue;
            }
            if (bDoubled)
            {
                lResult += '{';
                lAt += 2;
                continue;
            }

            // A token: up to the next }, or the brace stays as written when another { comes first.
            const Int32 lClose = InPattern.FindFirstOf("{}", lAt + 1);
            if (lClose < 0 || InPattern[static_cast<Uint32>(lClose)] == '{')
            {
                lResult += '{';
                ++lAt;
                continue;
            }

            const Uint32          lEnd  = static_cast<Uint32>(lClose);
            const OpaaxStringView lName = InPattern.SubString(lAt + 1, lEnd - lAt - 1);
            if (!InWrite(lName, lResult))
            {
                const OpaaxStringView lWritten = InPattern.SubString(lAt, lEnd - lAt + 1);
                lResult += lWritten;
                if (OutUnknown != nullptr && OutUnknown->IsEmpty())
                {
                    *OutUnknown = OpaaxString(lWritten);
                }
            }
            lAt = lEnd + 1;
        }
        return lResult;
    }
}
