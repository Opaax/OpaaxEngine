#include "RHI/OpenGL/OpenGLVertexArray.h"
#include "Core/Log/Logger.h"

#include <glad/glad.h>

namespace Opaax
{

    OpenGLVertexArray::OpenGLVertexArray()
    {
        glGenVertexArrays(1, &m_RendererID);
    }

    OpenGLVertexArray::~OpenGLVertexArray()
    {
        glDeleteVertexArrays(1, &m_RendererID);
    }

    void OpenGLVertexArray::Bind() const
    {
        glBindVertexArray(m_RendererID);
    }
    
    void OpenGLVertexArray::Unbind() const
    {
        glBindVertexArray(0);
    }
    
    void OpenGLVertexArray::AddVertexBuffer(TUniquePtr<IVertexBuffer> InVBO, const bool bInPerInstance)
    {
        OPAAX_CORE_ASSERT(!InVBO->GetLayout().GetElements().empty())
 
        glBindVertexArray(m_RendererID);
        InVBO->Bind();
 
        const auto&  lLayout = InVBO->GetLayout();
        const Uint32 lFirst  = m_VBOIndex;
        for (const auto& lElement : lLayout.GetElements())
        {
            switch (lElement.Type)
            {
            case EShaderDataType::Float:
            case EShaderDataType::Float2:
            case EShaderDataType::Float3:
            case EShaderDataType::Float4:
                {
                    glEnableVertexAttribArray(m_VBOIndex);
                    glVertexAttribPointer(
                        m_VBOIndex,
                        static_cast<GLint>(lElement.GetComponentCount()),
                        GL_FLOAT,
                        lElement.bNormalized ? GL_TRUE : GL_FALSE,
                        static_cast<GLsizei>(lLayout.GetStride()),
                        reinterpret_cast<const void*>(static_cast<uintptr_t>(lElement.Offset)));
                    ++m_VBOIndex;
                    break;
                }
            case EShaderDataType::Int:
            case EShaderDataType::Int2:
            case EShaderDataType::Int3:
            case EShaderDataType::Int4:
            case EShaderDataType::Bool:
                {
                    glEnableVertexAttribArray(m_VBOIndex);
                    glVertexAttribIPointer(
                        m_VBOIndex,
                        static_cast<GLint>(lElement.GetComponentCount()),
                        GL_INT,
                        static_cast<GLsizei>(lLayout.GetStride()),
                        reinterpret_cast<const void*>(static_cast<uintptr_t>(lElement.Offset)));
                    ++m_VBOIndex;
                    break;
                }
            case EShaderDataType::UByte4Norm:
            case EShaderDataType::UShort4Norm:
                {
                    glEnableVertexAttribArray(m_VBOIndex);
                    glVertexAttribPointer(
                        m_VBOIndex,
                        static_cast<GLint>(lElement.GetComponentCount()),
                        lElement.Type == EShaderDataType::UByte4Norm ? GL_UNSIGNED_BYTE : GL_UNSIGNED_SHORT,
                        GL_TRUE,
                        static_cast<GLsizei>(lLayout.GetStride()),
                        reinterpret_cast<const void*>(static_cast<uintptr_t>(lElement.Offset)));
                    ++m_VBOIndex;
                    break;
                }
            default:
                OPAAX_CORE_ASSERT(false) // unhandled shader data type
                break;
            }
        }
 
        if (bInPerInstance)
        {
            for (Uint32 lIndex = lFirst; lIndex < m_VBOIndex; ++lIndex) { glVertexAttribDivisor(lIndex, 1); }
        }

        m_VertexBuffers.emplace_back(Move(InVBO));
    }
    
    void OpenGLVertexArray::SetIndexBuffer(TUniquePtr<IIndexBuffer> InIBO)
    {
        glBindVertexArray(m_RendererID);
        InIBO->Bind();
        m_IndexBuffer = Move(InIBO);
    }
}

