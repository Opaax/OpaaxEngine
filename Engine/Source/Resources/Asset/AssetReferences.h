#pragma once

#include "Core/Log/Logger.h"
#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringView.hpp"

namespace Opaax
{
    OPAAX_LOG_CATEGORY(AssetReferences);

    // =============================================================================
    // AssetReferences — the paths that files write to name each other ("Input/Gameplay.opaaxasset",
    //   "/Engine/Fonts/..."), found and rewritten in their text. Every JSON string is a candidate: a
    //   TAssetRef is saved as its path, and a path can also be a key. What the editor runs when a file
    //   or a folder is renamed or moved (Docs/AssetFormats.md, Referencing assets).
    // =============================================================================
    namespace AssetReferences
    {
        /** A file or a folder moved, as files name it (asset-relative or a mount). */
        struct PathMove
        {
            OpaaxString From;
            OpaaxString To;

            /** A folder: every path under From moves with it. */
            bool bFolder = false;
        };

        /** What a rewrite did. */
        struct Report
        {
            /** Every file whose text changed (absolute), sorted. */
            TDynArray<OpaaxString> Rewritten;

            /** How many paths changed across them. */
            Uint32 PathCount = 0;

            /** A file that could not be written, one line each (it keeps its old text). */
            TDynArray<OpaaxString> Errors;
        };

        /**
         * InOutText with every JSON string InRename maps changed to what it returns (empty: unchanged).
         * Escaped quotes are skipped; an unterminated string ends the walk.
         * @return How many strings changed
         */
        Uint32 RewriteStrings(OpaaxString& InOutText, const TFunction<OpaaxString(OpaaxStringView)>& InRename);

        /**
         * True if InPath names InTarget: the same path, or for a folder, a path under it. Case is ignored
         * (paths are written as typed; Windows reads them either way).
         */
        bool Names(OpaaxStringView InPath, OpaaxStringView InTarget, bool bInFolder);

        /** Where InPath goes after the first move that names it; empty when none does. */
        OpaaxString MovedPath(OpaaxStringView InPath, const TDynArray<PathMove>& InMoves);

        /** True for a file whose text may name an asset: a JSON file a project keeps. */
        bool IsReferencingFile(OpaaxStringView InPath);

        /**
         * Every file InPlaces holds that may name an asset, sorted. A place is a folder (searched at any
         * depth) or a file (the .opaaxproj).
         */
        TDynArray<OpaaxString> ReferencingFiles(const TDynArray<OpaaxString>& InPlaces);

        /** The files among InPlaces whose text names InTarget (see Names), sorted. */
        TDynArray<OpaaxString> FindReferencers(const TDynArray<OpaaxString>& InPlaces, OpaaxStringView InTarget,
                                               bool bInFolder);

        /** Rewrites, in every file of InPlaces, each path one of InMoves names. */
        Report RewriteReferences(const TDynArray<OpaaxString>& InPlaces, const TDynArray<PathMove>& InMoves);
    }
}
