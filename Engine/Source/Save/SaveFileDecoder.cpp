#include "Save/SaveFileDecoder.h"

#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/String/OpaaxStringJson.h"

namespace Opaax::SaveFileDecoder
{
    namespace
    {
        /** InText indented as a plain save is, when it holds JSON; as it is otherwise. */
        OpaaxString Readable(OpaaxString InText)
        {
            const nlohmann::json lJson = nlohmann::json::parse(InText.CStr(), nullptr, false);
            return lJson.is_discarded() ? InText : ToJsonText(lJson, 4);
        }
    }

    bool Decode(const OpaaxString& InPath, const TOptional<SaveProtection::GameKey>& InGameKey, OpaaxString& OutText,
                OpaaxString& OutError)
    {
        TDynArray<Uint8> lBytes;
        if (!FileIO::ReadAllBytes(InPath, lBytes))
        {
            OutError = "'" + InPath + "' cannot be read";
            return false;
        }

        const OpaaxString lFile = lBytes.empty() ? OpaaxString()
            : OpaaxString(reinterpret_cast<const char*>(lBytes.data()), static_cast<Uint32>(lBytes.size()));
        if (!SaveProtection::IsProtected(lFile))
        {
            OutText = lFile;
            return true;
        }

        if (!InGameKey.has_value())
        {
            OutError = "'" + InPath + "' is protected, and this game has no Save.key";
            return false;
        }

        OpaaxString lError;
        for (const SaveProtection::EWriter lWriter : { SaveProtection::EWriter::Player, SaveProtection::EWriter::Script })
        {
            OpaaxString lText;
            if (SaveProtection::Unprotect(lFile, SaveProtection::DeriveKeys(*InGameKey, lWriter), lText, &lError)
                == ESaveResult::Ok)
            {
                OutText = Readable(Move(lText));
                return true;
            }
        }

        OutError = "'" + InPath + "' is refused: " + lError;
        return false;
    }

    bool DecodeToFile(const OpaaxString& InPath, const OpaaxString& InOutPath,
                      const TOptional<SaveProtection::GameKey>& InGameKey, OpaaxString& OutError)
    {
        if (FileSystem::MakeCanonical(InPath) == FileSystem::MakeCanonical(InOutPath))
        {
            OutError = "the text would replace the save itself ('" + InPath + "')";
            return false;
        }

        OpaaxString lText;
        if (!Decode(InPath, InGameKey, lText, OutError))
        {
            return false;
        }

        if (!FileIO::WriteAllText(InOutPath, lText))
        {
            OutError = "'" + InOutPath + "' cannot be written";
            return false;
        }
        return true;
    }
}
