#include "RHI/OpenGL/OpenGLFramebuffer.h"

#include <glad/glad.h>

#include "Core/Log/Logger.h"
#include "Core/Memory/Memory.h"

namespace Opaax
{

    // =============================================================================
    // CTOR - DTOR
    // =============================================================================
    OpenGLFramebuffer::OpenGLFramebuffer(const FramebufferSpec& InSpec, const Uint32 InWindowFramebuffer,
                                         Uint64* InAllocations)
        : m_WindowFramebuffer(InWindowFramebuffer)
        , m_Width(InSpec.Width  ? InSpec.Width  : 1u)   // avoid a zero size
        , m_Height(InSpec.Height ? InSpec.Height : 1u)
        , m_DepthStencil(InSpec.DepthStencil)
        , m_Format(InSpec.ColorFormat)
        , m_bLinearFilter(InSpec.bLinearFilter)
        , m_Allocations(InAllocations)
    {
        // Within what the driver allows; 1 asks for none.
        GLint lMaxSamples = 1;
        glGetIntegerv(GL_MAX_SAMPLES, &lMaxSamples);
        const Uint32 lMost = lMaxSamples > 1 ? static_cast<Uint32>(lMaxSamples) : 1u;
        m_Samples = InSpec.Samples < 1 ? 1u : (InSpec.Samples < lMost ? InSpec.Samples : lMost);

        Invalidate();
    }

    OpenGLFramebuffer::~OpenGLFramebuffer()
    {
        Release();
    }

    // =============================================================================
    // Function
    // =============================================================================
    void OpenGLFramebuffer::Release()
    {
        if (m_ColorTexture) { glDeleteTextures(1, &m_ColorTexture);  m_ColorTexture = 0; }
        if (m_DepthRBO)     { glDeleteRenderbuffers(1, &m_DepthRBO); m_DepthRBO     = 0; }
        if (m_FBO)          { glDeleteFramebuffers(1, &m_FBO);       m_FBO          = 0; }

        if (m_MultisampleColor) { glDeleteRenderbuffers(1, &m_MultisampleColor); m_MultisampleColor = 0; }
        if (m_MultisampleFBO)   { glDeleteFramebuffers(1, &m_MultisampleFBO);    m_MultisampleFBO   = 0; }
    }

    void OpenGLFramebuffer::Invalidate()
    {
        if (m_Allocations != nullptr)
        {
            ++*m_Allocations;
        }

        GLint  lInternal = GL_RGBA8;
        GLenum lFormat   = GL_RGBA;
        GLenum lType     = GL_UNSIGNED_BYTE;
        switch (m_Format)
        {
            case ETextureFormat::RGBA8:   lInternal = GL_RGBA8;   lFormat = GL_RGBA; lType = GL_UNSIGNED_BYTE; break;
            case ETextureFormat::RGBA16F: lInternal = GL_RGBA16F; lFormat = GL_RGBA; lType = GL_HALF_FLOAT;    break;
            case ETextureFormat::R8:      lInternal = GL_R8;      lFormat = GL_RED;  lType = GL_UNSIGNED_BYTE; break;
            case ETextureFormat::R16F:    lInternal = GL_R16F;    lFormat = GL_RED;  lType = GL_HALF_FLOAT;    break;
        }

        const GLint lFilter = m_bLinearFilter ? GL_LINEAR : GL_NEAREST;

        glGenTextures(1, &m_ColorTexture);
        glBindTexture(GL_TEXTURE_2D, m_ColorTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, lInternal,
            static_cast<GLsizei>(m_Width),
            static_cast<GLsizei>(m_Height),
            0, lFormat, lType, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, lFilter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, lFilter);

        // Sampled by post-process passes: reads past the edge repeat the edge, never wrap around.
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D, 0);

        const bool    bMultisampled = m_Samples > 1;
        const GLsizei lSamples      = static_cast<GLsizei>(m_Samples);

        // The depth-stencil goes with what is drawn into: the multisampled framebuffer when there is one.
        if (m_DepthStencil)
        {
            glGenRenderbuffers(1, &m_DepthRBO);
            glBindRenderbuffer(GL_RENDERBUFFER, m_DepthRBO);
            if (bMultisampled)
            {
                glRenderbufferStorageMultisample(GL_RENDERBUFFER, lSamples, GL_DEPTH24_STENCIL8,
                    static_cast<GLsizei>(m_Width), static_cast<GLsizei>(m_Height));
            }
            else
            {
                glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8,
                    static_cast<GLsizei>(m_Width), static_cast<GLsizei>(m_Height));
            }
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
        }

        glGenFramebuffers(1, &m_FBO);
        glBindFramebuffer(GL_FRAMEBUFFER, m_FBO);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
            GL_TEXTURE_2D, m_ColorTexture, 0);
        if (m_DepthStencil && !bMultisampled)
        {
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                GL_RENDERBUFFER, m_DepthRBO);
        }

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            OPAAX_LOG(LogOpenGLFramebuffer, Error, "FBO incomplete at {}x{}!", m_Width, m_Height);
        }

        if (bMultisampled)
        {
            glGenRenderbuffers(1, &m_MultisampleColor);
            glBindRenderbuffer(GL_RENDERBUFFER, m_MultisampleColor);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, lSamples, static_cast<GLenum>(lInternal),
                static_cast<GLsizei>(m_Width), static_cast<GLsizei>(m_Height));
            glBindRenderbuffer(GL_RENDERBUFFER, 0);

            glGenFramebuffers(1, &m_MultisampleFBO);
            glBindFramebuffer(GL_FRAMEBUFFER, m_MultisampleFBO);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, m_MultisampleColor);
            if (m_DepthStencil)
            {
                glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, m_DepthRBO);
            }

            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            {
                OPAAX_LOG(LogOpenGLFramebuffer, Error, "Multisampled FBO incomplete at {}x{}, {} samples!",
                          m_Width, m_Height, m_Samples);
            }
        }

        glBindFramebuffer(GL_FRAMEBUFFER, m_WindowFramebuffer);
    }

    void OpenGLFramebuffer::Bind()
    {
        m_bBound = true;
        glBindFramebuffer(GL_FRAMEBUFFER, m_MultisampleFBO != 0 ? m_MultisampleFBO : m_FBO);
        // The viewport must match the framebuffer size, not the window.
        glViewport(0, 0,
            static_cast<GLsizei>(m_Width),
            static_cast<GLsizei>(m_Height));
    }

    void OpenGLFramebuffer::Unbind()
    {
        // The samples of each pixel averaged into the colour texture, which is what is sampled.
        if (m_MultisampleFBO != 0 && m_bBound)
        {
            const GLint lWidth  = static_cast<GLint>(m_Width);
            const GLint lHeight = static_cast<GLint>(m_Height);

            glBindFramebuffer(GL_READ_FRAMEBUFFER, m_MultisampleFBO);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_FBO);
            glBlitFramebuffer(0, 0, lWidth, lHeight, 0, 0, lWidth, lHeight, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        }

        m_bBound = false;
        glBindFramebuffer(GL_FRAMEBUFFER, m_WindowFramebuffer);
    }

    bool ReadFramebufferPixels(const Uint32 InFBO, const Uint32 InWidth, const Uint32 InHeight, TDynArray<Uint8>& OutRGBA)
    {
        if (InFBO == 0 || InWidth == 0 || InHeight == 0)
        {
            return false;
        }

        // Errors from earlier calls must not be taken for this one's.
        while (glGetError() != GL_NO_ERROR) {}

        const size_t     lRowBytes = static_cast<size_t>(InWidth) * 4;
        TDynArray<Uint8> lBottomUp(lRowBytes * InHeight);

        // The read binding is given back: the window's framebuffer may not be 0 (IGLSurface::GetFramebuffer).
        GLint lPreviousRead = 0;
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &lPreviousRead);

        glBindFramebuffer(GL_READ_FRAMEBUFFER, InFBO);
        glReadBuffer(GL_COLOR_ATTACHMENT0);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, static_cast<GLsizei>(InWidth), static_cast<GLsizei>(InHeight), GL_RGBA, GL_UNSIGNED_BYTE,
                     lBottomUp.data());
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(lPreviousRead));

        if (glGetError() != GL_NO_ERROR)
        {
            OPAAX_LOG(LogOpenGLFramebuffer, Error, "A framebuffer could not be read ({}x{})", InWidth, InHeight);
            return false;
        }

        // GL reads from the bottom row up.
        OutRGBA.resize(lBottomUp.size());
        for (Uint32 lRow = 0; lRow < InHeight; ++lRow)
        {
            Memory::Copy(OutRGBA.data() + lRow * lRowBytes, lBottomUp.data() + (InHeight - 1 - lRow) * lRowBytes,
                         lRowBytes);
        }
        return true;
    }

    bool OpenGLFramebuffer::ReadPixels(TDynArray<Uint8>& OutRGBA) const
    {
        // m_FBO holds the picture: drawn into directly, or the resolve of a multisampled one.
        return m_Format == ETextureFormat::RGBA8 && ReadFramebufferPixels(m_FBO, m_Width, m_Height, OutRGBA);
    }

    void OpenGLFramebuffer::BindColorTexture(const Uint32 InSlot) const
    {
        glActiveTexture(GL_TEXTURE0 + InSlot);
        glBindTexture(GL_TEXTURE_2D, m_ColorTexture);

        // Read with its own parameters, not with the sampler a sprite texture left on the unit.
        glBindSampler(InSlot, 0);
    }

    void OpenGLFramebuffer::Resize(Uint32 InWidth, Uint32 InHeight)
    {
        if (InWidth == 0 || InHeight == 0)                  { return; } // ignore zero sizes
        if (InWidth == m_Width && InHeight == m_Height && m_FBO) { return; } // unchanged

        m_Width  = InWidth;
        m_Height = InHeight;

        Release();
        Invalidate();
    }
}
