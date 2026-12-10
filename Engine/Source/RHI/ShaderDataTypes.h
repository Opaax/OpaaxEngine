#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"

namespace Opaax
{
    /**
     * Type of one vertex attribute.
     */
    enum class EShaderDataType : Uint8
    {
        None = 0,
        Float, Float2, Float3, Float4,
        Int,   Int2,   Int3,   Int4,
        Bool,
        Mat3, Mat4,

        // Packed, read as floats from 0 to 1.
        UByte4Norm, UShort4Norm,
    };
 
    static Uint32 ShaderDataTypeSize(EShaderDataType Type)
    {
        switch (Type)
        {
        case EShaderDataType::Float:  return 4;
        case EShaderDataType::Float2: return 4 * 2;
        case EShaderDataType::Float3: return 4 * 3;
        case EShaderDataType::Float4: return 4 * 4;
        case EShaderDataType::Int:    return 4;
        case EShaderDataType::Int2:   return 4 * 2;
        case EShaderDataType::Int3:   return 4 * 3;
        case EShaderDataType::Int4:   return 4 * 4;
        case EShaderDataType::Bool:   return 1;
        case EShaderDataType::Mat3:   return 4 * 3 * 3;
        case EShaderDataType::Mat4:   return 4 * 4 * 4;
        case EShaderDataType::UByte4Norm:  return 4;
        case EShaderDataType::UShort4Norm: return 2 * 4;
        case EShaderDataType::None:
        default: return 0;
        }
    }
    
    /**
     * One attribute in a BufferLayout.
     */
    struct BufferElement
    {
        // =============================================================================
        // CTOR
        // =============================================================================
    public:
        BufferElement(EShaderDataType InType, bool InNormalized = false)
            : Type(InType)
            , Size(ShaderDataTypeSize(InType))
            , bNormalized(InNormalized)
        {}
 
        Uint32 GetComponentCount() const noexcept
        {
            switch (Type)
            {
            case EShaderDataType::Float:  return 1;
            case EShaderDataType::Float2: return 2;
            case EShaderDataType::Float3: return 3;
            case EShaderDataType::Float4: return 4;
            case EShaderDataType::Int:    return 1;
            case EShaderDataType::Int2:   return 2;
            case EShaderDataType::Int3:   return 3;
            case EShaderDataType::Int4:   return 4;
            case EShaderDataType::Bool:   return 1;
            case EShaderDataType::Mat3:   return 3;
            case EShaderDataType::Mat4:   return 4;
            case EShaderDataType::UByte4Norm:
            case EShaderDataType::UShort4Norm: return 4;
            case EShaderDataType::None:
            default: return 0;
            }
        }

        // =============================================================================
        // Members
        // =============================================================================
    public:
        EShaderDataType Type;
        Uint32          Size;
        Uint32          Offset      = 0;
        bool            bNormalized = false;
    };
}
