#include "Save/SaveKey.h"

namespace Opaax::SaveKey
{
    namespace
    {
        // Set before main, from another file: plain pointers, ready whatever the order of the files.
        const SaveProtection::GameKey* s_First  = nullptr;
        const SaveProtection::GameKey* s_Second = nullptr;
    }

    Registration::Registration(const SaveProtection::GameKey& InFirst, const SaveProtection::GameKey& InSecond) noexcept
    {
        s_First  = &InFirst;
        s_Second = &InSecond;
    }

    TOptional<SaveProtection::GameKey> Get() noexcept
    {
        if (s_First == nullptr || s_Second == nullptr)
        {
            return NullOpt;
        }

        SaveProtection::GameKey lKey{};
        for (Uint32 lIndex = 0; lIndex < lKey.size(); ++lIndex)
        {
            lKey[lIndex] = static_cast<Uint8>((*s_First)[lIndex] ^ (*s_Second)[lIndex]);
        }
        return lKey;
    }
}
