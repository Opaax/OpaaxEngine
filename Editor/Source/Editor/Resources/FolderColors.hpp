#pragma once

#include <nlohmann/json.hpp>

#include "Core/OpaaxTypes.h"
#include "Core/String/Char.h"
#include "Core/String/CString.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringJson.h"

namespace Opaax::Editor
{
    // =============================================================================
    // FolderColors — the colours given to the project's folders in the Resource Browser, saved in
    //   <Project>/Editor/Configs/FolderColors.json as { "Levels/Waves": "#D9822B" }: by asset path, so a
    //   renamed or moved folder keeps its colour (the file is rewritten with the project's data), and
    //   readable by hand. Header-only, so the tests use it without the editor.
    // =============================================================================
    namespace FolderColors
    {
        inline constexpr const char* FILE_NAME = "FolderColors.json";

        /** A named colour of the menu, 0xRRGGBB. */
        struct Preset
        {
            const char* Name;
            Uint32      Rgb;
        };

        inline constexpr Preset PRESETS[] = {
            { "Red",    0xD9534F }, { "Orange", 0xE8913A }, { "Yellow", 0xE6C84A }, { "Green",  0x5CB85C },
            { "Teal",   0x3FB6A8 }, { "Blue",   0x4A90D9 }, { "Purple", 0x9B6FD3 }, { "Pink",   0xD96FA8 }
        };

        /** One folder's colour, by asset path. */
        struct Entry
        {
            OpaaxString AssetPath;
            Uint32      Rgb = 0;
        };

        /** "#RRGGBB". */
        inline OpaaxString ToHex(const Uint32 InRgb)
        {
            char lText[8];
            CString::Format(lText, "#{:06X}", InRgb & 0xFFFFFF);
            return OpaaxString(lText);
        }

        /** "#RRGGBB" (either case) to 0xRRGGBB. @return False for anything else */
        inline bool FromHex(const OpaaxStringView InText, Uint32& OutRgb)
        {
            if (InText.GetLength() != 7 || InText[0u] != '#') { return false; }

            Uint32 lRgb = 0;
            for (Uint32 lIndex = 1; lIndex < 7; ++lIndex)
            {
                const char lChar = Char::ToLower(InText[lIndex]);
                Uint32     lDigit;
                if (lChar >= '0' && lChar <= '9')      { lDigit = static_cast<Uint32>(lChar - '0'); }
                else if (lChar >= 'a' && lChar <= 'f') { lDigit = static_cast<Uint32>(lChar - 'a' + 10); }
                else                                   { return false; }
                lRgb = (lRgb << 4) | lDigit;
            }

            OutRgb = lRgb;
            return true;
        }

        /** The entry of InAssetPath, or null. */
        inline const Entry* Find(const TDynArray<Entry>& InEntries, const OpaaxString& InAssetPath)
        {
            for (const Entry& lEntry : InEntries)
            {
                if (lEntry.AssetPath == InAssetPath) { return &lEntry; }
            }
            return nullptr;
        }

        /** Gives InAssetPath the colour InRgb, or takes its colour away when bInClear. */
        inline void Set(TDynArray<Entry>& InOutEntries, const OpaaxString& InAssetPath, const Uint32 InRgb, const bool bInClear)
        {
            for (size_t lIndex = 0; lIndex < InOutEntries.size(); ++lIndex)
            {
                if (InOutEntries[lIndex].AssetPath != InAssetPath) { continue; }

                if (bInClear) { InOutEntries.erase(InOutEntries.begin() + static_cast<Int64>(lIndex)); }
                else          { InOutEntries[lIndex].Rgb = InRgb; }
                return;
            }

            if (!bInClear) { InOutEntries.emplace_back(Entry{ InAssetPath, InRgb }); }
        }

        /** The file's text: one key per folder, sorted (nlohmann sorts keys), indented. */
        inline OpaaxString ToText(const TDynArray<Entry>& InEntries)
        {
            nlohmann::json lJson = nlohmann::json::object();
            for (const Entry& lEntry : InEntries)
            {
                lJson[ToJsonString(lEntry.AssetPath)] = ToJsonString(ToHex(lEntry.Rgb));
            }
            return ToJsonText(lJson, 4);
        }

        /** The entries of a file's text; a key with a value that is not a colour is skipped. Never throws. */
        inline TDynArray<Entry> FromText(const OpaaxString& InText)
        {
            TDynArray<Entry>     lEntries;
            const nlohmann::json lJson = nlohmann::json::parse(ToJsonString(InText), nullptr, false);
            if (!lJson.is_object()) { return lEntries; }

            for (auto lIt = lJson.begin(); lIt != lJson.end(); ++lIt)
            {
                Uint32 lRgb = 0;
                if (lIt.value().is_string()
                    && FromHex(OpaaxStringView(FromJsonString(lIt.value().get_ref<const nlohmann::json::string_t&>())), lRgb))
                {
                    lEntries.emplace_back(Entry{ FromJsonString(lIt.key()), lRgb });
                }
            }
            return lEntries;
        }
    }
}
