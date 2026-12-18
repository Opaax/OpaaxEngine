#pragma once

#include "Core/Hash/OpaaxHash.h"
#include "Core/Pak/PakFormat.h"

namespace Opaax::Pak
{
    // =============================================================================
    // PakFile — an open pak: its index, checked and kept in memory, and its files read one at a time.
    //   It never changes once open, and each read opens the file again as Godot does, so any thread
    //   reads without a lock and the pak can be replaced on the disk in between.
    // =============================================================================
    class PakFile
    {
    public:
        /**
         * Opens the pak at InAbsPath: its signature is checked before its index is read.
         * @param OutError Why it failed: not a pak, cut or changed, another game's, a newer format
         * @return The pak, or null
         */
        static TUniquePtr<PakFile> Open(const OpaaxString& InAbsPath, const Keys& InKeys, OpaaxString& OutError);

        /** The file at InPath ("Project/Configs/Engine.config"), in any case, or null. */
        const Entry* Find(OpaaxStringView InPath) const;

        /**
         * Reads a file of this pak, checked against its hash before it is decrypted.
         * @param OutBytes Receives the contents. Untouched on failure.
         * @param OutError Why it failed (optional)
         */
        bool Read(const Entry& InEntry, TDynArray<Uint8>& OutBytes, OpaaxString* OutError = nullptr) const;

        /** Every file, sorted by path. */
        const TDynArray<Entry>& GetEntries() const noexcept { return m_Entries; }

        const OpaaxString& GetPath() const noexcept { return m_Path; }
        bool               IsEncrypted() const noexcept { return m_Keys.bEncrypts; }

    private:
        PakFile() = default;

        /** Reads InIndex, decrypted, into the entries. */
        bool ReadIndex(const TDynArray<Uint8>& InIndex, Uint32 InCount, Uint64 InFilesEnd, OpaaxString& OutError);

    private:
        OpaaxString                        m_Path;
        Keys                               m_Keys;
        TDynArray<Entry>                   m_Entries;
        TUnorderedMap<OpaaxString, Uint32> m_ByKey;    // LookupKey -> its place in m_Entries
    };
}
