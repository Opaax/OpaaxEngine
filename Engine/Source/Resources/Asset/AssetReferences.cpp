#include "Resources/Asset/AssetReferences.h"

#include "Core/Algo/Algo.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/String/Char.h"
#include "Core/String/OpaaxPathString.h"

namespace Opaax
{
    namespace
    {
        /**
         * The files whose text may name an asset: every JSON file a project keeps, the old per-type asset
         * formats included (one not converted yet can name one that was).
         */
        constexpr const char* k_JsonExtensions[] = {
            ".opaaxlevel", ".opaaxmap", ".opaaxprefab", ".opaaxui", ".opaaxasset", ".opaaxproj", ".config",
            ".json", ".opaaxdata", ".opaaxmovemode", ".opaaxmover", ".opaaxaction", ".opaaxinputmap",
            ".opaaxclip", ".opaaxanim", ".opaaxsheet", ".opaaxfont"
        };

        bool EqualsIgnoreCase(const OpaaxStringView InA, const OpaaxStringView InB)
        {
            if (InA.GetLength() != InB.GetLength())
            {
                return false;
            }

            for (Uint32 lIndex = 0; lIndex < InA.GetLength(); ++lIndex)
            {
                if (Char::ToLower(InA[lIndex]) != Char::ToLower(InB[lIndex])) { return false; }
            }

            return true;
        }

        void ListFiles(const OpaaxString& InDir, TDynArray<OpaaxString>& OutFiles)
        {
            TDynArray<FileSystem::Entry> lEntries;
            if (!FileSystem::ListDirectory(InDir, lEntries))
            {
                return;
            }

            for (const FileSystem::Entry& lEntry : lEntries)
            {
                if (lEntry.bIsDirectory) { ListFiles(lEntry.AbsPath, OutFiles); }
                else                     { OutFiles.emplace_back(lEntry.AbsPath); }
            }
        }
    }

    Uint32 AssetReferences::RewriteStrings(OpaaxString& InOutText, const TFunction<OpaaxString(OpaaxStringView)>& InRename)
    {
        const OpaaxStringView lText(InOutText);
        const Uint32          lLength = lText.GetLength();

        OpaaxString lResult;
        Uint32      lCopiedTo = 0;
        Uint32      lChanged  = 0;

        for (Uint32 lIndex = 0; lIndex < lLength; ++lIndex)
        {
            if (lText[lIndex] != '"')
            {
                continue;
            }

            // A string: up to the next quote that is not escaped.
            Uint32 lEnd     = lIndex + 1;
            bool   bEscaped = false;
            while (lEnd < lLength && (lText[lEnd] != '"' || bEscaped))
            {
                bEscaped = !bEscaped && lText[lEnd] == '\\';
                ++lEnd;
            }

            if (lEnd >= lLength)
            {
                break;   // unterminated: leave the rest as it is
            }

            const OpaaxStringView lValue = lText.SubString(lIndex + 1, lEnd - lIndex - 1);
            const OpaaxString     lNew   = InRename(lValue);

            if (!lNew.IsEmpty() && OpaaxStringView(lNew) != lValue)
            {
                lResult.Append(lText.SubString(lCopiedTo, lIndex + 1 - lCopiedTo));
                lResult.Append(lNew);
                lCopiedTo = lEnd;   // the closing quote goes with what follows
                ++lChanged;
            }

            lIndex = lEnd;
        }

        if (lChanged > 0)
        {
            lResult.Append(lText.SubString(lCopiedTo));
            InOutText = Move(lResult);
        }

        return lChanged;
    }

    bool AssetReferences::Names(const OpaaxStringView InPath, const OpaaxStringView InTarget, const bool bInFolder)
    {
        if (InTarget.IsEmpty())
        {
            return false;
        }

        if (EqualsIgnoreCase(InPath, InTarget))
        {
            return true;
        }

        // Under the folder: its path, a slash, then at least one character.
        return bInFolder && InPath.GetLength() > InTarget.GetLength() + 1
            && InPath[InTarget.GetLength()] == '/'
            && EqualsIgnoreCase(InPath.SubString(0, InTarget.GetLength()), InTarget);
    }

    OpaaxString AssetReferences::MovedPath(const OpaaxStringView InPath, const TDynArray<PathMove>& InMoves)
    {
        for (const PathMove& lMove : InMoves)
        {
            const OpaaxStringView lFrom(lMove.From);
            if (!Names(InPath, lFrom, lMove.bFolder))
            {
                continue;
            }

            // What follows the folder is kept as written.
            OpaaxString lMoved = lMove.To;
            lMoved.Append(InPath.SubString(lFrom.GetLength()));
            return lMoved;
        }

        return OpaaxString();
    }

    bool AssetReferences::IsReferencingFile(const OpaaxStringView InPath)
    {
        const OpaaxStringView lExtension = PathString::Extension(InPath);

        for (const char* lJson : k_JsonExtensions)
        {
            if (EqualsIgnoreCase(lExtension, OpaaxStringView(lJson))) { return true; }
        }

        return false;
    }

    TDynArray<OpaaxString> AssetReferences::ReferencingFiles(const TDynArray<OpaaxString>& InPlaces)
    {
        TDynArray<OpaaxString> lFiles;

        for (const OpaaxString& lPlace : InPlaces)
        {
            if (FileSystem::IsDirectory(lPlace)) { ListFiles(lPlace, lFiles); }
            else if (FileSystem::IsFile(lPlace)) { lFiles.emplace_back(lPlace); }
        }

        Algo::RemoveIf(lFiles, [](const OpaaxString& InFile) { return !IsReferencingFile(OpaaxStringView(InFile)); });
        Algo::Sort(lFiles, [](const OpaaxString& InA, const OpaaxString& InB) { return InA < InB; });

        // A file both listed and inside a listed folder counts once.
        TDynArray<OpaaxString> lUnique;
        for (OpaaxString& lFile : lFiles)
        {
            if (lUnique.empty() || lUnique.back() != lFile) { lUnique.emplace_back(Move(lFile)); }
        }
        return lUnique;
    }

    TDynArray<OpaaxString> AssetReferences::FindReferencers(const TDynArray<OpaaxString>& InPlaces,
                                                            const OpaaxStringView InTarget, const bool bInFolder)
    {
        TDynArray<OpaaxString> lReferencers;

        for (const OpaaxString& lFile : ReferencingFiles(InPlaces))
        {
            // Read only: the rename callback finds a match and changes nothing.
            OpaaxString lText   = FileIO::ReadAllText(lFile);
            bool        bNames  = false;
            RewriteStrings(lText, [&bNames, InTarget, bInFolder](const OpaaxStringView InValue)
            {
                bNames = bNames || Names(InValue, InTarget, bInFolder);
                return OpaaxString();
            });

            if (bNames) { lReferencers.emplace_back(lFile); }
        }

        return lReferencers;
    }

    AssetReferences::Report AssetReferences::RewriteReferences(const TDynArray<OpaaxString>& InPlaces,
                                                               const TDynArray<PathMove>& InMoves)
    {
        Report lReport;
        if (InMoves.empty())
        {
            return lReport;
        }

        for (const OpaaxString& lFile : ReferencingFiles(InPlaces))
        {
            OpaaxString  lText    = FileIO::ReadAllText(lFile);
            const Uint32 lChanged = RewriteStrings(lText, [&InMoves](const OpaaxStringView InValue)
            {
                return MovedPath(InValue, InMoves);
            });

            if (lChanged == 0)
            {
                continue;
            }

            if (!FileIO::WriteAllTextAtomic(lFile, lText))
            {
                lReport.Errors.emplace_back(OpaaxString::Format("'{}' names a moved file but cannot be written", lFile));
                OPAAX_LOG(LogAssetReferences, Error, "'{}' names a moved file but cannot be written", lFile.CStr());
                continue;
            }

            lReport.Rewritten.emplace_back(lFile);
            lReport.PathCount += lChanged;
            OPAAX_LOG(LogAssetReferences, Info, "Rewrote {} path(s) in '{}'", lChanged, lFile.CStr());
        }

        return lReport;
    }
}
