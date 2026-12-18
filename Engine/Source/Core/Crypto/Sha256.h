#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"

namespace Opaax::Crypto
{
    /** The 32 bytes SHA-256 gives. */
    using Sha256Digest = TFixedArray<Uint8, 32>;

    // =============================================================================
    // Sha256 — the SHA-256 hash (FIPS 180-4) of bytes given in one or several parts. Two different
    //   inputs never share a digest in practice, unlike OpaaxHash's, which are for tables.
    // =============================================================================
    class Sha256
    {
    public:
        static constexpr Uint32 BLOCK_SIZE = 64;

        /** Adds InSize bytes to what is hashed. */
        void Update(const Uint8* InData, Uint64 InSize) noexcept;

        /** The digest of everything added. The object is done: hash something else with a new one. */
        Sha256Digest Finish() noexcept;

        /** The digest of InSize bytes. */
        static Sha256Digest Hash(const Uint8* InData, Uint64 InSize) noexcept;

    private:
        void ProcessBlock(const Uint8* InBlock) noexcept;

        TFixedArray<Uint32, 8> m_State{ 0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
                                        0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u };
        TFixedArray<Uint8, BLOCK_SIZE> m_Block{};
        Uint64 m_Total     = 0;   // bytes added
        Uint32 m_BlockSize = 0;   // bytes waiting in m_Block
    };
}
