#include "Core/Crypto/ChaCha20.h"

namespace Opaax::Crypto
{
    namespace
    {
        using State = TFixedArray<Uint32, 16>;

        constexpr Uint32 BLOCK_SIZE = 64;

        constexpr Uint32 RotateLeft(const Uint32 InValue, const Uint32 InBits) noexcept
        {
            return (InValue << InBits) | (InValue >> (32u - InBits));
        }

        Uint32 ReadLittleEndian(const Uint8* InBytes) noexcept
        {
            return static_cast<Uint32>(InBytes[0])         | (static_cast<Uint32>(InBytes[1]) << 8)
                 | (static_cast<Uint32>(InBytes[2]) << 16) | (static_cast<Uint32>(InBytes[3]) << 24);
        }

        void QuarterRound(State& InOutState, const Uint32 InA, const Uint32 InB, const Uint32 InC,
                          const Uint32 InD) noexcept
        {
            InOutState[InA] += InOutState[InB];
            InOutState[InD]  = RotateLeft(InOutState[InD] ^ InOutState[InA], 16);
            InOutState[InC] += InOutState[InD];
            InOutState[InB]  = RotateLeft(InOutState[InB] ^ InOutState[InC], 12);
            InOutState[InA] += InOutState[InB];
            InOutState[InD]  = RotateLeft(InOutState[InD] ^ InOutState[InA], 8);
            InOutState[InC] += InOutState[InD];
            InOutState[InB]  = RotateLeft(InOutState[InB] ^ InOutState[InC], 7);
        }
    }

    void ChaCha20(const ChaCha20Key& InKey, const ChaCha20Nonce& InNonce, const Uint32 InCounter, Uint8* InOutData,
                  const Uint64 InSize) noexcept
    {
        // "expand 32-byte k", the key, the block's number, the nonce.
        State lStart{ 0x61707865u, 0x3320646eu, 0x79622d32u, 0x6b206574u };
        for (Uint32 lWord = 0; lWord < 8; ++lWord)
        {
            lStart[4 + lWord] = ReadLittleEndian(InKey.data() + lWord * 4);
        }
        lStart[12] = InCounter;
        for (Uint32 lWord = 0; lWord < 3; ++lWord)
        {
            lStart[13 + lWord] = ReadLittleEndian(InNonce.data() + lWord * 4);
        }

        for (Uint64 lOffset = 0; lOffset < InSize; lOffset += BLOCK_SIZE, ++lStart[12])
        {
            State lState = lStart;
            for (Uint32 lRound = 0; lRound < 10; ++lRound)
            {
                QuarterRound(lState, 0, 4, 8,  12);
                QuarterRound(lState, 1, 5, 9,  13);
                QuarterRound(lState, 2, 6, 10, 14);
                QuarterRound(lState, 3, 7, 11, 15);
                QuarterRound(lState, 0, 5, 10, 15);
                QuarterRound(lState, 1, 6, 11, 12);
                QuarterRound(lState, 2, 7, 8,  13);
                QuarterRound(lState, 3, 4, 9,  14);
            }

            const Uint64 lLeft = InSize - lOffset;
            const Uint32 lSize = lLeft < BLOCK_SIZE ? static_cast<Uint32>(lLeft) : BLOCK_SIZE;
            for (Uint32 lByte = 0; lByte < lSize; ++lByte)
            {
                const Uint32 lWord = lState[lByte / 4] + lStart[lByte / 4];
                InOutData[lOffset + lByte] ^= static_cast<Uint8>(lWord >> (8u * (lByte % 4)));
            }
        }
    }
}
