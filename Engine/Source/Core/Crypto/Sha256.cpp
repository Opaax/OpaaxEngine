#include "Core/Crypto/Sha256.h"

#include "Core/Memory/Memory.h"

namespace Opaax::Crypto
{
    namespace
    {
        constexpr TFixedArray<Uint32, 64> ROUND_CONSTANTS{
            0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
            0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
            0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
            0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
            0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
            0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
            0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
            0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
        };

        constexpr Uint32 RotateRight(const Uint32 InValue, const Uint32 InBits) noexcept
        {
            return (InValue >> InBits) | (InValue << (32u - InBits));
        }
    }

    void Sha256::Update(const Uint8* InData, Uint64 InSize) noexcept
    {
        m_Total += InSize;

        while (InSize > 0)
        {
            // Whole blocks are read where they are.
            if (m_BlockSize == 0 && InSize >= BLOCK_SIZE)
            {
                ProcessBlock(InData);
                InData += BLOCK_SIZE;
                InSize -= BLOCK_SIZE;
                continue;
            }

            const Uint64 lRoom = BLOCK_SIZE - m_BlockSize;
            const Uint64 lTake = InSize < lRoom ? InSize : lRoom;
            Memory::Copy(m_Block.data() + m_BlockSize, InData, lTake);
            m_BlockSize += static_cast<Uint32>(lTake);
            InData      += lTake;
            InSize      -= lTake;

            if (m_BlockSize == BLOCK_SIZE)
            {
                ProcessBlock(m_Block.data());
                m_BlockSize = 0;
            }
        }
    }

    Sha256Digest Sha256::Finish() noexcept
    {
        // The end of the message: a 1 bit, zeros, then its length in bits over the last 8 bytes of a block.
        constexpr Uint32 LENGTH_OFFSET = BLOCK_SIZE - 8;
        const Uint64     lBits         = m_Total * 8;

        m_Block[m_BlockSize++] = 0x80;
        if (m_BlockSize > LENGTH_OFFSET)
        {
            Memory::Zero(m_Block.data() + m_BlockSize, BLOCK_SIZE - m_BlockSize);
            ProcessBlock(m_Block.data());
            m_BlockSize = 0;
        }

        Memory::Zero(m_Block.data() + m_BlockSize, LENGTH_OFFSET - m_BlockSize);
        for (Uint32 lByte = 0; lByte < 8; ++lByte)
        {
            m_Block[LENGTH_OFFSET + lByte] = static_cast<Uint8>(lBits >> (56u - 8u * lByte));
        }
        ProcessBlock(m_Block.data());

        Sha256Digest lDigest{};
        for (Uint32 lIndex = 0; lIndex < lDigest.size(); ++lIndex)
        {
            lDigest[lIndex] = static_cast<Uint8>(m_State[lIndex / 4] >> (24u - 8u * (lIndex % 4)));
        }
        return lDigest;
    }

    Sha256Digest Sha256::Hash(const Uint8* InData, const Uint64 InSize) noexcept
    {
        Sha256 lHash;
        lHash.Update(InData, InSize);
        return lHash.Finish();
    }

    void Sha256::ProcessBlock(const Uint8* InBlock) noexcept
    {
        TFixedArray<Uint32, 64> lWords{};
        for (Uint32 lIndex = 0; lIndex < 16; ++lIndex)
        {
            const Uint8* lBytes = InBlock + lIndex * 4;
            lWords[lIndex] = (static_cast<Uint32>(lBytes[0]) << 24) | (static_cast<Uint32>(lBytes[1]) << 16)
                           | (static_cast<Uint32>(lBytes[2]) << 8)  |  static_cast<Uint32>(lBytes[3]);
        }
        for (Uint32 lIndex = 16; lIndex < 64; ++lIndex)
        {
            const Uint32 lA = lWords[lIndex - 15];
            const Uint32 lB = lWords[lIndex - 2];
            lWords[lIndex] = lWords[lIndex - 16] + (RotateRight(lA, 7) ^ RotateRight(lA, 18) ^ (lA >> 3))
                           + lWords[lIndex - 7]  + (RotateRight(lB, 17) ^ RotateRight(lB, 19) ^ (lB >> 10));
        }

        TFixedArray<Uint32, 8> lState = m_State;
        for (Uint32 lIndex = 0; lIndex < 64; ++lIndex)
        {
            const Uint32 lA = lState[0];
            const Uint32 lE = lState[4];

            const Uint32 lFirst = lState[7] + (RotateRight(lE, 6) ^ RotateRight(lE, 11) ^ RotateRight(lE, 25))
                                + ((lE & lState[5]) ^ (~lE & lState[6])) + ROUND_CONSTANTS[lIndex] + lWords[lIndex];
            const Uint32 lSecond = (RotateRight(lA, 2) ^ RotateRight(lA, 13) ^ RotateRight(lA, 22))
                                 + ((lA & lState[1]) ^ (lA & lState[2]) ^ (lState[1] & lState[2]));

            lState[7] = lState[6];
            lState[6] = lState[5];
            lState[5] = lE;
            lState[4] = lState[3] + lFirst;
            lState[3] = lState[2];
            lState[2] = lState[1];
            lState[1] = lA;
            lState[0] = lFirst + lSecond;
        }

        for (Uint32 lIndex = 0; lIndex < 8; ++lIndex)
        {
            m_State[lIndex] += lState[lIndex];
        }
    }
}
