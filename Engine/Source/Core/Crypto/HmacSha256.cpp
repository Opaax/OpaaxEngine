#include "Core/Crypto/HmacSha256.h"

#include "Core/Memory/Memory.h"

namespace Opaax::Crypto
{
    HmacSha256::HmacSha256(const Uint8* InKey, const Uint64 InKeySize) noexcept
    {
        // A key longer than a block is replaced by its hash; a shorter one is followed by zeros.
        TFixedArray<Uint8, Sha256::BLOCK_SIZE> lKey{};
        if (InKeySize > lKey.size())
        {
            const Sha256Digest lHashed = Sha256::Hash(InKey, InKeySize);
            Memory::Copy(lKey.data(), lHashed.data(), lHashed.size());
        }
        else if (InKeySize > 0)
        {
            Memory::Copy(lKey.data(), InKey, InKeySize);
        }

        TFixedArray<Uint8, Sha256::BLOCK_SIZE> lInner{};
        TFixedArray<Uint8, Sha256::BLOCK_SIZE> lOuter{};
        for (Uint32 lIndex = 0; lIndex < lKey.size(); ++lIndex)
        {
            lInner[lIndex] = static_cast<Uint8>(lKey[lIndex] ^ 0x36u);
            lOuter[lIndex] = static_cast<Uint8>(lKey[lIndex] ^ 0x5cu);
        }

        m_Inner.Update(lInner.data(), lInner.size());
        m_Outer.Update(lOuter.data(), lOuter.size());
    }

    Sha256Digest HmacSha256::Finish() noexcept
    {
        const Sha256Digest lInner = m_Inner.Finish();
        m_Outer.Update(lInner.data(), lInner.size());
        return m_Outer.Finish();
    }

    Sha256Digest HmacSha256::Sign(const Uint8* InKey, const Uint64 InKeySize, const Uint8* InData,
                                  const Uint64 InSize) noexcept
    {
        HmacSha256 lHmac(InKey, InKeySize);
        lHmac.Update(InData, InSize);
        return lHmac.Finish();
    }

    bool SameDigest(const Sha256Digest& InA, const Sha256Digest& InB) noexcept
    {
        Uint32 lDifferences = 0;
        for (Uint32 lIndex = 0; lIndex < InA.size(); ++lIndex)
        {
            lDifferences |= static_cast<Uint32>(InA[lIndex] ^ InB[lIndex]);
        }
        return lDifferences == 0;
    }
}
