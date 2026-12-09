#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/Char.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/String/OpaaxStringView.hpp"

namespace Opaax::Editor
{
    // =============================================================================
    // FileNameRules — what a name typed in the Resource Browser may be, and how paths compare. The
    //   strictest of the platforms a project is shared between (Windows): a name valid here is valid
    //   everywhere. Header-only, so the tests use it without the editor.
    // =============================================================================
    namespace FileNameRules
    {
        /** ASCII case-insensitive equality: Windows and macOS find a file under either case. */
        inline bool EqualsIgnoreCase(const OpaaxStringView InA, const OpaaxStringView InB) noexcept
        {
            if (InA.GetLength() != InB.GetLength()) { return false; }

            for (Uint32 lIndex = 0; lIndex < InA.GetLength(); ++lIndex)
            {
                if (Char::ToLower(InA[lIndex]) != Char::ToLower(InB[lIndex])) { return false; }
            }
            return true;
        }

        /** True when InPath is InFolder itself or under it (case ignored). */
        inline bool IsInside(const OpaaxStringView InPath, const OpaaxStringView InFolder) noexcept
        {
            if (InFolder.IsEmpty() || InPath.GetLength() < InFolder.GetLength()) { return false; }
            if (!EqualsIgnoreCase(InPath.SubString(0, InFolder.GetLength()), InFolder)) { return false; }

            return InPath.GetLength() == InFolder.GetLength() || InPath[InFolder.GetLength()] == '/';
        }

        /**
         * Why InName cannot name a file or a folder.
         * @return Empty when it can
         */
        inline OpaaxString Check(const OpaaxStringView InName)
        {
            if (InName.Trim().IsEmpty())
            {
                return OpaaxString("the name is empty");
            }
            if (InName == OpaaxStringView(".") || InName == OpaaxStringView(".."))
            {
                return OpaaxString("'.' and '..' are not names");
            }

            for (Uint32 lIndex = 0; lIndex < InName.GetLength(); ++lIndex)
            {
                const char lChar = InName[lIndex];
                if (static_cast<unsigned char>(lChar) < 32)
                {
                    return OpaaxString("a name cannot hold a control character");
                }
                for (const char lForbidden : { '\\', '/', ':', '*', '?', '"', '<', '>', '|' })
                {
                    if (lChar == lForbidden)
                    {
                        return OpaaxString::Format("a name cannot hold '{}' (nor any of \\ / : * ? \" < > |)", lChar);
                    }
                }
            }

            const char lLast = InName[InName.GetLength() - 1];
            if (lLast == '.' || lLast == ' ')
            {
                return OpaaxString("a name cannot end with a dot or a space (Windows drops them)");
            }

            // Windows keeps these for devices, whatever the extension ("con.png" included).
            OpaaxStringView lStem = InName;
            for (Uint32 lIndex = 0; lIndex < InName.GetLength(); ++lIndex)
            {
                if (InName[lIndex] == '.') { lStem = InName.SubString(0, lIndex); break; }
            }
            for (const char* lReserved : { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5",
                                           "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4",
                                           "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" })
            {
                if (EqualsIgnoreCase(lStem, OpaaxStringView(lReserved)))
                {
                    return OpaaxString::Format("'{}' is a name Windows keeps for a device", lReserved);
                }
            }

            return OpaaxString();
        }
    }
}
