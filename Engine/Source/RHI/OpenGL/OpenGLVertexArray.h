#pragma once

#include "RHI/Buffer.h"

namespace Opaax
{
    class OpenGLVertexArray final : public IVertexArray
    {
        // =============================================================================
        // CTOR - DTOR
        // =============================================================================
    public:
        OpenGLVertexArray();
        ~OpenGLVertexArray() override;

        // =============================================================================
        // Copy - delete
        // =============================================================================
    public:        
        OpenGLVertexArray(const OpenGLVertexArray&)             = delete;
        OpenGLVertexArray& operator=(const OpenGLVertexArray&)  = delete;

        // =============================================================================
        // Move
        // =============================================================================
    public:  
        OpenGLVertexArray(OpenGLVertexArray&&)              = default;
        OpenGLVertexArray& operator=(OpenGLVertexArray&&)   = default;

        // =============================================================================
        // Override
        // =============================================================================
        //~Begin IVertexArray interface
    public:
        void Bind() const override;
        void Unbind() const override;

        void AddVertexBuffer(TUniquePtr<IVertexBuffer> InVBO, bool bInPerInstance = false)    override;
        void SetIndexBuffer(TUniquePtr<IIndexBuffer> InIBO)      override;

        //------------------------------------------------------------------------------
        //Get - Set
        
        const TDynArray<TUniquePtr<IVertexBuffer>>&  GetVertexBuffers()      const override { return m_VertexBuffers; }
        const IIndexBuffer*                         GetIndexBuffer()        const override { return m_IndexBuffer.get(); }
        //~End IVertexArray interface

        // =============================================================================
        // Member
        // =============================================================================
    private:
        Uint32 m_RendererID = 0;
        Uint32 m_VBOIndex   = 0; // attribute index across VBOs

        TDynArray<TUniquePtr<IVertexBuffer>> m_VertexBuffers;
        TUniquePtr<IIndexBuffer>             m_IndexBuffer;
    };
}
