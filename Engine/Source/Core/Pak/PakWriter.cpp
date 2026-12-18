#include "Core/Pak/PakWriter.h"

#include "Core/Algo/Algo.h"
#include "Core/Memory/Memory.h"
#include "Core/Pak/PakBytes.h"

namespace Opaax::Pak
{
    namespace
    {
        /**
         * The nonce of InBytes at InPath: made from them, so it is the same for the same file, and two
         * different files never share one.
         */
        Crypto::ChaCha20Nonce MakeNonce(const OpaaxStringView InPath, const TDynArray<Uint8>& InBytes,
                                        const Keys& InKeys) noexcept
        {
            Uint8 lPathSize[sizeof(Uint32)];
            WriteNumber<Uint32>(lPathSize, InPath.GetLength());

            Crypto::HmacSha256 lHmac(InKeys.Nonce.data(), InKeys.Nonce.size());
            lHmac.Update(lPathSize, sizeof(lPathSize));
            lHmac.Update(reinterpret_cast<const Uint8*>(InPath.Data()), InPath.GetLength());
            lHmac.Update(InBytes.data(), InBytes.size());
            const Crypto::Sha256Digest lDigest = lHmac.Finish();

            Crypto::ChaCha20Nonce lNonce{};
            Memory::Copy(lNonce.data(), lDigest.data(), lNonce.size());
            return lNonce;
        }

        void Encrypt(TDynArray<Uint8>& InOutBytes, const Crypto::ChaCha20Nonce& InNonce, const Keys& InKeys) noexcept
        {
            if (InKeys.bEncrypts && !InOutBytes.empty())
            {
                Crypto::ChaCha20(InKeys.Encrypt, InNonce, 0, InOutBytes.data(), InOutBytes.size());
            }
        }

        template<typename T>
        void AppendNumber(TDynArray<Uint8>& OutBytes, const T InValue)
        {
            Uint8 lBytes[sizeof(T)];
            WriteNumber<T>(lBytes, InValue);
            OutBytes.insert(OutBytes.end(), lBytes, lBytes + sizeof(T));
        }

        void AppendEntry(TDynArray<Uint8>& OutIndex, const Entry& InEntry)
        {
            const Uint8* lPath = reinterpret_cast<const Uint8*>(InEntry.Path.CStr());

            AppendNumber<Uint16>(OutIndex, static_cast<Uint16>(InEntry.Path.GetLength()));
            OutIndex.insert(OutIndex.end(), lPath, lPath + InEntry.Path.GetLength());
            AppendNumber<Uint64>(OutIndex, InEntry.Offset);
            AppendNumber<Uint64>(OutIndex, InEntry.StoredSize);
            AppendNumber<Uint64>(OutIndex, InEntry.Size);
            OutIndex.push_back(static_cast<Uint8>(InEntry.Codec));
            OutIndex.insert(OutIndex.end(), InEntry.Nonce.begin(), InEntry.Nonce.end());
            OutIndex.insert(OutIndex.end(), InEntry.Hash.begin(), InEntry.Hash.end());
        }
    }

    bool Build(TDynArray<SourceFile> InFiles, const Keys& InKeys, TDynArray<Uint8>& OutPak, OpaaxString& OutError)
    {
        // Sorted as they are looked up, so the order does not depend on the disk's.
        Algo::Sort(InFiles, [](const SourceFile& InA, const SourceFile& InB)
        {
            return LookupKey(InA.Path) < LookupKey(InB.Path);
        });

        Uint64 lTotal = HEADER_SIZE;
        for (size_t lIndex = 0; lIndex < InFiles.size(); ++lIndex)
        {
            const SourceFile& lFile = InFiles[lIndex];
            if (!IsValidPath(lFile.Path))
            {
                OutError = "'" + lFile.Path + "' is not a path a pak can hold";
                return false;
            }
            if (lIndex > 0 && LookupKey(InFiles[lIndex - 1].Path) == LookupKey(lFile.Path))
            {
                OutError = "'" + InFiles[lIndex - 1].Path + "' and '" + lFile.Path + "' are the same file but for "
                           "upper and lower case: rename one";
                return false;
            }
            lTotal += lFile.Bytes.size() + ENTRY_FIXED_SIZE + lFile.Path.GetLength();
        }

        TDynArray<Uint8> lPak;
        lPak.reserve(static_cast<size_t>(lTotal));
        lPak.resize(HEADER_SIZE, 0);

        TDynArray<Uint8> lIndex;
        for (SourceFile& lFile : InFiles)
        {
            Entry lEntry;
            lEntry.Path   = lFile.Path;
            lEntry.Offset = lPak.size();
            lEntry.Size   = lFile.Bytes.size();
            lEntry.Nonce  = MakeNonce(lFile.Path, lFile.Bytes, InKeys);

            Encrypt(lFile.Bytes, lEntry.Nonce, InKeys);
            lEntry.StoredSize = lFile.Bytes.size();
            lEntry.Hash       = Crypto::Sha256::Hash(lFile.Bytes.data(), lFile.Bytes.size());

            lPak.insert(lPak.end(), lFile.Bytes.begin(), lFile.Bytes.end());
            AppendEntry(lIndex, lEntry);

            // One file at a time in memory twice, not all of them.
            TDynArray<Uint8>().swap(lFile.Bytes);
        }

        // The index has no path of its own: an empty one, which no file has.
        const Crypto::ChaCha20Nonce lIndexNonce = MakeNonce(OpaaxStringView(), lIndex, InKeys);
        Encrypt(lIndex, lIndexNonce, InKeys);

        Uint8* lHeader = lPak.data();
        Memory::Copy(lHeader, MAGIC.Data(), MAGIC.GetLength());
        WriteNumber<Uint16>(lHeader + VERSION_OFFSET, FORMAT_VERSION);
        WriteNumber<Uint16>(lHeader + FLAGS_OFFSET, InKeys.bEncrypts ? FLAG_ENCRYPTED : Uint16{0});
        WriteNumber<Uint64>(lHeader + INDEX_OFFSET_OFFSET, lPak.size());
        WriteNumber<Uint64>(lHeader + INDEX_SIZE_OFFSET, lIndex.size());
        WriteNumber<Uint32>(lHeader + COUNT_OFFSET, static_cast<Uint32>(InFiles.size()));
        Memory::Copy(lHeader + INDEX_NONCE_OFFSET, lIndexNonce.data(), lIndexNonce.size());

        const Crypto::Sha256Digest lSignature = SignPak(lHeader, lIndex.data(), lIndex.size(), InKeys);
        Memory::Copy(lHeader + SIGNATURE_OFFSET, lSignature.data(), lSignature.size());

        lPak.insert(lPak.end(), lIndex.begin(), lIndex.end());
        OutPak = Move(lPak);
        return true;
    }
}
