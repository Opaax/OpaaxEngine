#include "RHI/OpenGL/OpenGLCommandBuffer.h"

#include "RHI/OpenGL/OpenGLPipeline.h"
#include "RHI/OpenGL/OpenGLBindGroup.h"
#include "RHI/Buffer.h"
#include "Renderer/RenderTarget.hpp"

#include <glad/glad.h>

namespace Opaax
{
    void OpenGLCommandBuffer::BeginRenderPass(IRenderTarget& InTarget, ELoadOp InLoadOp, const Vector4F& InClearColor)
    {
        m_CurrentTarget = &InTarget;
        InTarget.Bind();

        // Viewport = the target's full size (needed for the backbuffer).
        glViewport(0, 0, static_cast<GLsizei>(InTarget.GetWidth()), static_cast<GLsizei>(InTarget.GetHeight()));

        if (InLoadOp == ELoadOp::Clear)
        {
            glClearColor(InClearColor.r, InClearColor.g, InClearColor.b, InClearColor.a);
            // Colour only: nothing tests depth or stencil.
            glClear(GL_COLOR_BUFFER_BIT);
        }
    }

    void OpenGLCommandBuffer::EndRenderPass()
    {
        if (m_CurrentTarget)
        {
            m_CurrentTarget->Unbind();
            m_CurrentTarget = nullptr;
        }
    }

    void OpenGLCommandBuffer::ClearRect(const TextureRegion& InRegion, const Vector4F& InColor)
    {
        // The scissor limits the clear; nothing else uses it, so it goes off again.
        glEnable(GL_SCISSOR_TEST);
        glScissor(static_cast<GLint>(InRegion.X), static_cast<GLint>(InRegion.Y),
                  static_cast<GLsizei>(InRegion.Width), static_cast<GLsizei>(InRegion.Height));
        glClearColor(InColor.r, InColor.g, InColor.b, InColor.a);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_SCISSOR_TEST);
    }

    void OpenGLCommandBuffer::SetViewport(Uint32 X, Uint32 Y, Uint32 Width, Uint32 Height)
    {
        glViewport(static_cast<GLint>(X), static_cast<GLint>(Y),
                   static_cast<GLsizei>(Width), static_cast<GLsizei>(Height));
    }

    void OpenGLCommandBuffer::BindPipeline(IPipeline& InPipeline)
    {
        // Only OpenGLPipeline exists on this backend.
        static_cast<OpenGLPipeline&>(InPipeline).Apply();
    }

    void OpenGLCommandBuffer::BindBindGroup(IBindGroup& InBindGroup)
    {
        static_cast<OpenGLBindGroup&>(InBindGroup).Bind();
    }

    void OpenGLCommandBuffer::BindVertexArray(IVertexArray& InVertexArray)
    {
        InVertexArray.Bind();
    }

    void OpenGLCommandBuffer::DrawIndexed(Uint32 InIndexCount)
    {
        glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(InIndexCount), GL_UNSIGNED_INT, nullptr);
    }

    void OpenGLCommandBuffer::DrawIndexedInstanced(Uint32 InIndexCount, Uint32 InInstanceCount)
    {
        glDrawElementsInstanced(GL_TRIANGLES, static_cast<GLsizei>(InIndexCount), GL_UNSIGNED_INT, nullptr,
                                static_cast<GLsizei>(InInstanceCount));
    }

    OpenGLCommandBuffer::~OpenGLCommandBuffer()
    {
        if (m_EmptyVertexArray != 0)
        {
            glDeleteVertexArrays(1, &m_EmptyVertexArray);
        }
    }

    void OpenGLCommandBuffer::DrawFullscreen()
    {
        if (m_EmptyVertexArray == 0)
        {
            glGenVertexArrays(1, &m_EmptyVertexArray);
        }

        glBindVertexArray(m_EmptyVertexArray);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
}
