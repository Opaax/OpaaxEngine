#pragma once

#include <nlohmann/json.hpp>

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringJson.h"

namespace Opaax::Editor
{
    // =============================================================================
    // FileClipboard — the data of a Files copy (EClipboardKind::Files): the content files copied or cut
    //   in the Resource Browser, by absolute path, {"paths": [...], "cut": true}. A cut moves the files
    //   when pasted; a copy copies them. Header-only, so the tests use it without the editor.
    // =============================================================================
    namespace FileClipboard
    {
        inline constexpr const char* KEY_PATHS = "paths";
        inline constexpr const char* KEY_CUT   = "cut";

        inline nlohmann::json Make(const TDynArray<OpaaxString>& InAbsPaths, const bool bInCut)
        {
            nlohmann::json lPaths = nlohmann::json::array();
            for (const OpaaxString& lPath : InAbsPaths) { lPaths.push_back(ToJsonString(lPath)); }

            return nlohmann::json{ { KEY_PATHS, lPaths }, { KEY_CUT, bInCut } };
        }

        /**
         * The paths and whether they were cut. Never throws.
         * @return False when InData holds no path
         */
        inline bool Read(const nlohmann::json& InData, TDynArray<OpaaxString>& OutAbsPaths, bool& bOutCut)
        {
            OutAbsPaths.clear();
            bOutCut = false;

            if (!InData.is_object()) { return false; }

            const auto lPaths = InData.find(KEY_PATHS);
            if (lPaths == InData.end() || !lPaths->is_array()) { return false; }

            for (const nlohmann::json& lPath : *lPaths)
            {
                if (lPath.is_string() && !lPath.get_ref<const nlohmann::json::string_t&>().empty())
                {
                    OutAbsPaths.emplace_back(FromJsonString(lPath.get_ref<const nlohmann::json::string_t&>()));
                }
            }

            const auto lCut = InData.find(KEY_CUT);
            bOutCut = lCut != InData.end() && lCut->is_boolean() && lCut->get<bool>();

            return !OutAbsPaths.empty();
        }
    }
}
