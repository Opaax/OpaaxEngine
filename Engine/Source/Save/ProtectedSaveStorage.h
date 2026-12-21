#pragma once

#include "Application/Services/ISaveStorage.h"
#include "Core/OpaaxTypes.h"
#include "Save/SaveProtection.h"

namespace Opaax
{
    class CommandLine;

    // =============================================================================
    // ProtectedSaveStorage — another storage's slots, encrypted and signed (SaveProtection): the
    //   callers give and get text as from any storage. A file that was changed, or never signed, is
    //   Corrupt and stays as it is. A slot the player may edit (IsPlayerEditable) is plain text.
    //   A slot it encrypts asks for compact text (GetTextLayout): no one reads its indentation.
    // =============================================================================
    class ProtectedSaveStorage final : public ISaveStorage
    {
        // =============================================================================
        // Types
        // =============================================================================
    public:
        struct Settings
        {
            SaveProtection::Keys Keys;

            /** False writes plain text, for a developer to read. */
            bool bWriteProtected = true;

            /** True also reads plain text. Never in a ship build: anyone can write some. */
            bool bReadPlain = false;
        };

        /**
         * The settings of a run: a ship build writes protected saves and reads nothing else; a dev build
         * writes plain text (protected with --protect-saves) and reads both. A run driven by a script
         * (--exec, --automation) has keys of its own.
         */
        static Settings MakeSettings(const SaveProtection::GameKey& InGameKey, bool bInDevBuild,
                                     const CommandLine& InCommandLine);

        // =============================================================================
        // CTOR
        // =============================================================================
    public:
        ProtectedSaveStorage(TUniquePtr<ISaveStorage> InFiles, const Settings& InSettings);

        // =============================================================================
        // Override
        // =============================================================================
        //~Begin ISaveStorage interface
    public:
        OpaaxString            GetSaveDirectory() const override { return m_Files->GetSaveDirectory(); }
        ESaveResult            Read(OpaaxStringView InSlot, OpaaxString& OutText) const override;
        ESaveResult            Write(OpaaxStringView InSlot, const OpaaxString& InText) override;
        ESaveTextLayout        GetTextLayout(OpaaxStringView InSlot) const override;
        bool                   Exists(OpaaxStringView InSlot) const override { return m_Files->Exists(InSlot); }
        ESaveResult            Delete(OpaaxStringView InSlot) override { return m_Files->Delete(InSlot); }
        TDynArray<OpaaxString> ListSlots() const override { return m_Files->ListSlots(); }
        //~End ISaveStorage interface

        // =============================================================================
        // Internal
        // =============================================================================
    private:
        /** True when what is written to InSlot is encrypted and signed. */
        bool ShouldProtect(OpaaxStringView InSlot) const;

        // =============================================================================
        // Members
        // =============================================================================
    private:
        TUniquePtr<ISaveStorage> m_Files;
        Settings                 m_Settings;
    };
}
