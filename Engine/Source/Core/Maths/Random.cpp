#include "Core/Maths/Random.h"

#include <random>

namespace Opaax::Random
{
    Uint64 NextUint64() noexcept
    {
        static thread_local std::mt19937_64 s_Engine{ std::random_device{}() };
        std::uniform_int_distribution<Uint64> lDistribution;
        return lDistribution(s_Engine);
    }

    void FillBytes(Uint8* OutBytes, const Uint64 InSize)
    {
        std::random_device lSystem;
        for (Uint64 lIndex = 0; lIndex < InSize; lIndex += 4)
        {
            const Uint32 lWord = static_cast<Uint32>(lSystem());
            for (Uint64 lByte = 0; lByte < 4 && lIndex + lByte < InSize; ++lByte)
            {
                OutBytes[lIndex + lByte] = static_cast<Uint8>(lWord >> (8u * lByte));
            }
        }
    }
}
