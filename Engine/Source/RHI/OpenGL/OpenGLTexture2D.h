#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "RHI/RHIDeviceLifetime.h"
#include "RHI/Texture.h"

namespace Opaax
{
    /**
     * OpenGL ITexture2D. Uploads decoded pixels (R8, RGB or RGBA). R8 is swizzled into alpha,
     * so the RGBA sprite shader reads (1,1,1,coverage). Does not read files (see Texture2D).
     * A colour texture gets its mipmaps and is read through the device's sampler object (the
     * project's filter); R8, a smooth texture and the white texture are read with their own
     * parameters. A writable one can have its pixels replaced (Update). A paintable one is drawn
     * into (OpenGLTextureTarget): its own blended sampling through mipmaps remade by GenerateMipmaps.
     * One destroyed after its device frees nothing: its GL name is left to the context.
     */
    class OpenGLTexture2D final : public ITexture2D
    {
        // =============================================================================
        // CTOR - DTOR
        // =============================================================================
    public:
        /**
         * Solid white texture (coloured quads multiply it by the tint).
         * @param InDevice Its link to the device making it
         */
        OpenGLTexture2D(Uint32 InWidth, Uint32 InHeight, RHIDeviceLink InDevice);

        /**
         * Uploads raw pixels as InDesc says. Channels: 4 = RGBA8, 3 = RGB8, 1 = R8 (swizzled into
         * alpha). InData is copied.
         * @param InProjectSampler The sampler object colour textures are read through; it outlives the texture
         * @param InDevice Its link to the device making it: counted among its writable textures once uploaded
         */
        OpenGLTexture2D(const TextureDesc& InDesc, const unsigned char* InData, Uint32 InProjectSampler,
                        RHIDeviceLink InDevice);

        ~OpenGLTexture2D();

        // =============================================================================
        // Copy - Move delete
        // =============================================================================
        // Owns a GL name and a place in the device's counts: never two owners.
        OpenGLTexture2D(const OpenGLTexture2D&)            = delete;
        OpenGLTexture2D& operator=(const OpenGLTexture2D&) = delete;
        OpenGLTexture2D(OpenGLTexture2D&&)                 = delete;
        OpenGLTexture2D& operator=(OpenGLTexture2D&&)      = delete;

        // =============================================================================
        // Function
        // =============================================================================
    private:
        void Upload(const unsigned char* InData, Uint32 InWidth, Uint32 InHeight, Int32 InChannels, bool bInSmooth);

        // =============================================================================
        // Override
        // =============================================================================
        //~Begin ITexture2D interface
    public:
        void Bind(Uint32 InSlot = 0) const override;
        void Unbind()                const override;
        bool Update(const TextureRegion& InRegion, const void* InPixels) override;
        void GenerateMipmaps() override;

        //------------------------------------------------------------------------------
        //Get

        FORCEINLINE Uint32 GetWidth()      const noexcept override { return m_Width;      }
        FORCEINLINE Uint32 GetHeight()     const noexcept override { return m_Height;     }
        FORCEINLINE Uint32 GetRendererID() const noexcept override { return m_RendererID; }
        FORCEINLINE bool   IsLoaded()      const noexcept override { return m_bLoaded;    }
        FORCEINLINE bool   IsPaintable()   const noexcept override { return m_bPaintable; }
        //~End ITexture2D interface

        // =============================================================================
        // Operators
        // =============================================================================
    public:
        bool operator==(const OpenGLTexture2D& Other) const noexcept
        {
            return m_RendererID == Other.m_RendererID;
        }

        // =============================================================================
        // Members
        // =============================================================================
    private:
        Uint32 m_RendererID = 0;
        Uint32 m_SamplerID  = 0;   // 0: read with the texture's own parameters
        Uint32 m_Width      = 0;
        Uint32 m_Height     = 0;
        Int32  m_Channels   = 4;
        bool   m_bLoaded    = false;
        bool   m_bPaintable = false;
        bool   m_bWritable  = false;   // made writable or paintable: counted among the device's writable textures

        RHIDeviceLink m_Device;
    };
 
} // namespace Opaax
