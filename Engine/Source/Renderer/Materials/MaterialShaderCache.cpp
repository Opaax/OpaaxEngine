#include "Renderer/Materials/MaterialShaderCache.h"

#include "Renderer/Materials/SpriteShader.h"

namespace Opaax
{
    IShader* MaterialShaderCache::Resolve(const OpaaxString& InPath, const SpriteShader* InAsset,
                                          const OpaaxString* InInstancedVertexSrc)
    {
        for (const Slot& lSlot : m_Slots)
        {
            if (lSlot.Path == InPath && lSlot.bInstanced == (InInstancedVertexSrc != nullptr))
            {
                return lSlot.Shader.get();
            }
        }

        Slot& lSlot = m_Slots.emplace_back();
        lSlot.Path  = InPath;
        lSlot.bInstanced = InInstancedVertexSrc != nullptr;

        if (InAsset == nullptr)
        {
            lSlot.Error = OpaaxString("the file did not load (see the log)");
            OPAAX_LOG(LogMaterialShader, Error, "shader '{}' did not load: its sprites use the engine's sprite shader",
                      InPath.CStr());
            return nullptr;
        }

        if (!InAsset->HasStages())
        {
            lSlot.Error = OpaaxString("the file has no '#type vertex' and '#type fragment' sections");
            OPAAX_LOG(LogMaterialShader, Error,
                      "shader '{}' has no '#type vertex' and '#type fragment' sections: its sprites use the "
                      "engine's sprite shader", InPath.CStr());
            return nullptr;
        }

        ShaderDesc lDesc = InAsset->GetDesc();
        if (InInstancedVertexSrc != nullptr)
        {
            lDesc.VertexSrc = *InInstancedVertexSrc;
        }

        TUniquePtr<IShader> lShader = m_Create ? m_Create(lDesc) : TUniquePtr<IShader>();
        if (lShader == nullptr || !lShader->IsValid())
        {
            lSlot.Error = (lShader != nullptr && !lShader->GetLog().IsEmpty()) ? lShader->GetLog()
                                                                              : OpaaxString("it does not compile");
            OPAAX_LOG(LogMaterialShader, Error, "shader '{}' does not compile: its sprites use the engine's sprite shader",
                      InPath.CStr());
            return nullptr;
        }

        lSlot.Shader = Move(lShader);
        return lSlot.Shader.get();
    }

    TDynArray<MaterialShaderCache::Entry> MaterialShaderCache::GetEntries() const
    {
        TDynArray<Entry> lEntries;
        lEntries.reserve(m_Slots.size());
        for (const Slot& lSlot : m_Slots)
        {
            if (!lSlot.bInstanced) { lEntries.emplace_back(Entry{ lSlot.Path, lSlot.Shader != nullptr, lSlot.Error }); }
        }
        return lEntries;
    }

    void MaterialShaderCache::Clear(const TFunction<void(const IShader&)>& InBeforeDestroy)
    {
        for (const Slot& lSlot : m_Slots)
        {
            if (lSlot.Shader != nullptr && InBeforeDestroy)
            {
                InBeforeDestroy(*lSlot.Shader);
            }
        }
        m_Slots.clear();
    }
}
