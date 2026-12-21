#include "Save/ProtectedSaveStorage.h"

#include "Platform/CommandLine.h"

namespace Opaax
{
    ProtectedSaveStorage::Settings ProtectedSaveStorage::MakeSettings(const SaveProtection::GameKey& InGameKey,
                                                                      const bool bInDevBuild,
                                                                      const CommandLine& InCommandLine)
    {
        const bool bScripted = InCommandLine.HasFlag("--exec") || InCommandLine.HasFlag("--automation");

        Settings lSettings;
        lSettings.Keys = SaveProtection::DeriveKeys(InGameKey, bScripted ? SaveProtection::EWriter::Script
                                                                         : SaveProtection::EWriter::Player);
        lSettings.bWriteProtected = !bInDevBuild || InCommandLine.HasFlag("--protect-saves");
        lSettings.bReadPlain      = bInDevBuild;
        return lSettings;
    }

    ProtectedSaveStorage::ProtectedSaveStorage(TUniquePtr<ISaveStorage> InFiles, const Settings& InSettings)
        : m_Files(Move(InFiles))
        , m_Settings(InSettings)
    {
    }

    ESaveResult ProtectedSaveStorage::Read(const OpaaxStringView InSlot, OpaaxString& OutText) const
    {
        OpaaxString       lFile;
        const ESaveResult lRead = m_Files->Read(InSlot, lFile);
        if (lRead != ESaveResult::Ok)
        {
            return lRead;
        }

        const bool bPlainAllowed = m_Settings.bReadPlain || IsPlayerEditable(InSlot);
        if (bPlainAllowed && !SaveProtection::IsProtected(lFile))
        {
            OutText = Move(lFile);
            return ESaveResult::Ok;
        }

        OpaaxString       lError;
        const ESaveResult lResult = SaveProtection::Unprotect(lFile, m_Settings.Keys, OutText, &lError);
        if (lResult != ESaveResult::Ok)
        {
            OPAAX_LOG(LogSaveStorage, Error, "Save slot '{}' is refused ({}): {} ('{}')", InSlot, ToString(lResult),
                      lError.CStr(), GetSlotPath(InSlot).CStr());
        }
        return lResult;
    }

    ESaveResult ProtectedSaveStorage::Write(const OpaaxStringView InSlot, const OpaaxString& InText)
    {
        if (!ShouldProtect(InSlot))
        {
            return m_Files->Write(InSlot, InText);
        }

        return m_Files->Write(InSlot, SaveProtection::Protect(InText, m_Settings.Keys, SaveProtection::NewNonce()));
    }

    ESaveTextLayout ProtectedSaveStorage::GetTextLayout(const OpaaxStringView InSlot) const
    {
        return ShouldProtect(InSlot) ? ESaveTextLayout::Compact : m_Files->GetTextLayout(InSlot);
    }

    bool ProtectedSaveStorage::ShouldProtect(const OpaaxStringView InSlot) const
    {
        return m_Settings.bWriteProtected && !IsPlayerEditable(InSlot);
    }
}
