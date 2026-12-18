#include "Core/Pak/PakFile.h"

#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/Memory/Memory.h"
#include "Core/Pak/PakBytes.h"

namespace Opaax::Pak
{
    TUniquePtr<PakFile> PakFile::Open(const OpaaxString& InAbsPath, const Keys& InKeys, OpaaxString& OutError)
    {
        const auto lFail = [&OutError](const char* InWhy)
        {
            OutError = OpaaxString(InWhy);
            return TUniquePtr<PakFile>();
        };

        const TOptional<Uint64> lFileSize = FileSystem::FileSize(InAbsPath);
        if (!lFileSize.has_value())
        {
            return lFail("it cannot be read");
        }

        TDynArray<Uint8> lHeader;
        if (*lFileSize < HEADER_SIZE || !FileIO::ReadBytesAt(InAbsPath, 0, HEADER_SIZE, lHeader)
            || Memory::Compare(lHeader.data(), MAGIC.Data(), MAGIC.GetLength()) != 0)
        {
            return lFail("it is not a pak");
        }

        // Before the rest: a newer format may have another header.
        if (ReadNumber<Uint16>(lHeader.data() + VERSION_OFFSET) > FORMAT_VERSION)
        {
            return lFail("it was made by a newer engine (its format)");
        }

        const bool bEncrypted = (ReadNumber<Uint16>(lHeader.data() + FLAGS_OFFSET) & FLAG_ENCRYPTED) != 0;
        if (bEncrypted != InKeys.bEncrypts)
        {
            return lFail(bEncrypted ? "it is encrypted: it needs its game's Save.key"
                                    : "it is not encrypted, and a key was given: it is another game's");
        }

        // The index is the end of the file, to the byte.
        const Uint64 lIndexOffset = ReadNumber<Uint64>(lHeader.data() + INDEX_OFFSET_OFFSET);
        const Uint64 lIndexSize   = ReadNumber<Uint64>(lHeader.data() + INDEX_SIZE_OFFSET);
        if (lIndexOffset < HEADER_SIZE || lIndexOffset > *lFileSize || lIndexSize != *lFileSize - lIndexOffset)
        {
            return lFail("it is cut short, or longer than it says");
        }

        TDynArray<Uint8> lIndex;
        if (!FileIO::ReadBytesAt(InAbsPath, lIndexOffset, lIndexSize, lIndex))
        {
            return lFail("it cannot be read");
        }

        Crypto::Sha256Digest lSignature{};
        Memory::Copy(lSignature.data(), lHeader.data() + SIGNATURE_OFFSET, lSignature.size());
        if (!Crypto::SameDigest(lSignature, SignPak(lHeader.data(), lIndex.data(), lIndex.size(), InKeys)))
        {
            return lFail("its signature is wrong: it was changed or damaged, or made with another key");
        }

        if (bEncrypted && !lIndex.empty())
        {
            Crypto::ChaCha20Nonce lNonce{};
            Memory::Copy(lNonce.data(), lHeader.data() + INDEX_NONCE_OFFSET, lNonce.size());
            Crypto::ChaCha20(InKeys.Encrypt, lNonce, 0, lIndex.data(), lIndex.size());
        }

        TUniquePtr<PakFile> lPak(new PakFile());
        lPak->m_Path = InAbsPath;
        lPak->m_Keys = InKeys;
        if (!lPak->ReadIndex(lIndex, ReadNumber<Uint32>(lHeader.data() + COUNT_OFFSET), lIndexOffset, OutError))
        {
            return nullptr;
        }
        return lPak;
    }

    bool PakFile::ReadIndex(const TDynArray<Uint8>& InIndex, const Uint32 InCount, const Uint64 InFilesEnd,
                            OpaaxString& OutError)
    {
        const auto lFail = [&OutError](OpaaxString InWhy)
        {
            OutError = Move(InWhy);
            return false;
        };

        // Signed or not, nothing it says is trusted: a game with no key has a pak anyone can make.
        Uint64 lAt = 0;
        for (Uint32 lFile = 0; lFile < InCount; ++lFile)
        {
            if (InIndex.size() - lAt < ENTRY_FIXED_SIZE)
            {
                return lFail("its index is cut short");
            }

            const Uint8* lBytes    = InIndex.data() + lAt;
            const Uint16 lPathSize = ReadNumber<Uint16>(lBytes);
            if (InIndex.size() - lAt - ENTRY_FIXED_SIZE < lPathSize)
            {
                return lFail("its index is cut short");
            }

            Entry lEntry;
            lEntry.Path = OpaaxString(reinterpret_cast<const char*>(lBytes + 2), lPathSize);
            lBytes += 2 + lPathSize;

            lEntry.Offset     = ReadNumber<Uint64>(lBytes);
            lEntry.StoredSize = ReadNumber<Uint64>(lBytes + 8);
            lEntry.Size       = ReadNumber<Uint64>(lBytes + 16);
            lEntry.Codec      = static_cast<ECodec>(lBytes[24]);
            Memory::Copy(lEntry.Nonce.data(), lBytes + 25, lEntry.Nonce.size());
            Memory::Copy(lEntry.Hash.data(), lBytes + 25 + lEntry.Nonce.size(), lEntry.Hash.size());
            lAt += ENTRY_FIXED_SIZE + lPathSize;

            if (!IsValidPath(lEntry.Path))
            {
                return lFail("its index holds a path that is not one");
            }
            if (lEntry.Codec != ECodec::Stored || lEntry.Size != lEntry.StoredSize)
            {
                return lFail("'" + lEntry.Path + "' is stored in a way this engine does not read");
            }
            if (lEntry.Offset < HEADER_SIZE || lEntry.Offset > InFilesEnd || lEntry.StoredSize > InFilesEnd - lEntry.Offset)
            {
                return lFail("'" + lEntry.Path + "' is outside the pak");
            }
            if (!m_ByKey.emplace(LookupKey(lEntry.Path), lFile).second)
            {
                return lFail("'" + lEntry.Path + "' is there twice");
            }
            m_Entries.push_back(Move(lEntry));
        }

        return lAt == InIndex.size() || lFail("its index is longer than it says");
    }

    const Entry* PakFile::Find(const OpaaxStringView InPath) const
    {
        const auto lIt = m_ByKey.find(LookupKey(InPath));
        return lIt != m_ByKey.end() ? &m_Entries[lIt->second] : nullptr;
    }

    bool PakFile::Read(const Entry& InEntry, TDynArray<Uint8>& OutBytes, OpaaxString* OutError) const
    {
        const auto lFail = [OutError](const char* InWhy)
        {
            if (OutError != nullptr) { *OutError = OpaaxString(InWhy); }
            return false;
        };

        TDynArray<Uint8> lBytes;
        if (!FileIO::ReadBytesAt(m_Path, InEntry.Offset, InEntry.StoredSize, lBytes))
        {
            return lFail("the pak cannot be read");
        }

        if (!Crypto::SameDigest(Crypto::Sha256::Hash(lBytes.data(), lBytes.size()), InEntry.Hash))
        {
            return lFail("its bytes are damaged in the pak");
        }

        if (m_Keys.bEncrypts && !lBytes.empty())
        {
            Crypto::ChaCha20(m_Keys.Encrypt, InEntry.Nonce, 0, lBytes.data(), lBytes.size());
        }

        OutBytes = Move(lBytes);
        return true;
    }
}
