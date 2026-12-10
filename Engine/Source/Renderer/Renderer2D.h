#pragma once

#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Core/Maths/MathTypes.h"
#include "Core/String/OpaaxString.hpp"
#include "Core/Log/Logger.h"

#include "Core/Maths/Bounds2D.h"
#include "Renderer/Materials/MaterialBlock.h"
#include "Renderer/QuadCorners.h"
#include "Renderer/RenderLayer.h"
#include "Renderer/UVBounds.h"
#include "RHI/Pipeline.h"   // EBlendMode
#include "RHI/Shader.h"
#include "RHI/TextureSampling.h"

namespace Opaax
{
    class ITexture2D;
    struct QuadInstance;
    class ICommandBuffer;
    class IRHIDevice;
    struct LightsBlock2D;
    struct Renderer2DData;
    struct RenderView;
    struct RenderLimits;
    struct ShaderDesc;

    inline constexpr LogCategory LogRenderer2D{"Renderer2D"};

    /**
     * Half-extent of an outlined quad's hole, in local 0..1 space. {0,0} is a solid quad.
     * Bad input (zero size, negative or too thick border) gives solid.
     */
    Vector2F MakeOutlineInnerHalf(const Vector2F& InSize, float InThickness) noexcept;

    /**
     * Masks a quad: a rect in the quad's space and a texture sampled across it.
     * White shows, black hides (alpha *= mask.r * mask.a). A default QuadMask masks nothing.
     * A null Texture with a real Rect clips to the rect.
     */
    struct QuadMask
    {
        Bounds2D    Rect;
        ITexture2D* Texture = nullptr;   // borrowed for the batch

        /** A zero-size rect means no mask. */
        bool IsActive() const noexcept { return Rect.HalfExtent.x > 0.f && Rect.HalfExtent.y > 0.f; }
    };

    /**
     * How a quad takes light. Only HDR passes are lit (a world with an EnvironmentComponent); other
     * passes draw every quad as is. The default: lit, flat, no glow.
     */
    struct QuadLighting
    {
        ITexture2D* NormalMap = nullptr;          // borrowed for the batch; tangent space, Y up
        Vector3F    Emissive  = { 0.f, 0.f, 0.f };   // linear, times the quad's own colour, added after lighting
        bool        bLit      = true;

        /** Off for a shadow caster that must not be darkened by its own silhouette (shadows, occlusion). */
        bool        bReceiveShadows = true;
    };

    /**
     * Draws a quad with a game's shader (a Material2D's) instead of the engine's sprite shader. The
     * default draws with the engine's. Quads with the same material share batches; a batch holds one.
     */
    struct QuadMaterial
    {
        IShader*      Shader   = nullptr;   // borrowed for the pass; null or invalid: the engine's shader
        MaterialBlock Block;                // MaterialUBO for its batches
        ITexture2D*   Texture0 = nullptr;   // borrowed for the pass, at MATERIAL_TEXTURE_SLOT_0; null: white
        ITexture2D*   Texture1 = nullptr;   // at MATERIAL_TEXTURE_SLOT_1; null: white
        EBlendMode    Blend    = EBlendMode::Alpha;

        /** Set by DrawInstances: the batch draws these in place of its quad. Borrowed for the pass. */
        const QuadInstance* Instances     = nullptr;
        Uint32              InstanceCount = 0;

        /** True when the quad is drawn with Shader. */
        bool IsActive() const noexcept { return Shader != nullptr && Shader->IsValid(); }
    };

    /** Quads drawn in one call (DrawInstances), borrowed until the pass ends. */
    struct QuadInstances
    {
        const QuadInstance* Data   = nullptr;
        Uint32              Count  = 0;

        /** A quad's height for a width of 1. */
        float               Aspect = 1.f;

        /** Draws them where they were this many seconds before, along their velocity and spin. */
        float               Rewind = 0.f;
    };

    /**
     * The sampler slots of a batch that hold premultiplied colour (a paintable texture), one bit per
     * slot: the sprite shader divides their colour back (u_PassParams.w).
     */
    Uint32 MakePremultipliedSlotMask(const TDynArray<ITexture2D*>& InSlotTextures) noexcept;

    /**
     * One frame's batching counters (all passes). DrawCalls above 1 means the frame was split:
     * Quads past the limit = buffer full; PeakTextureSlots at the limit = samplers full.
     */
    struct Renderer2DStats
    {
        Uint32 Quads            = 0;
        Uint32 DrawCalls        = 0;
        Uint32 PeakTextureSlots = 0;
    };

    /**
     * 2D batch renderer (owned by RenderSystem). A pass is recorded whole, sorted, then split into
     * batches at EndPass, so draw order never depends on batching. One draw call per batch.
     *
     * Usage:
     *          renderer.BeginPass(view, cmd);
     *          renderer.DrawQuad({0,0}, {100,100}, {1,0,0,1});     // red quad
     *          renderer.DrawSprite({0,0}, {100,100}, texture);     // textured quad
     *          renderer.EndPass();
     *
     * Init()/Shutdown() create/release the GPU resources; never call them mid-frame.
     */
    class Renderer2D
    {
        // =============================================================================
        // CTORS - DTORS
        // =============================================================================
    public:
        // Out-of-line: Renderer2DData is forward-declared.
        Renderer2D();
        ~Renderer2D();

        // =============================================================================
        // Copy - Move Delete (owns GPU handles)
        // =============================================================================
        Renderer2D(const Renderer2D&)            = delete;
        Renderer2D& operator=(const Renderer2D&) = delete;
        Renderer2D(Renderer2D&&)                 = delete;
        Renderer2D& operator=(Renderer2D&&)      = delete;

        // =============================================================================
        // Lifecycle
        // =============================================================================
    public:
        /**
         * Creates the batch GPU resources through InDevice.
         * InLimits sizes the batch (MaxQuads, MaxTextureSlots), clamped to what the shader and buffers
         * support (with a warning).
         */
        void Init(IRHIDevice& InDevice, const RenderLimits& InLimits, const ShaderDesc& InShader,
                  const OpaaxString& InInstancedVertexSrc);

        void Shutdown();

        // =============================================================================
        // Begin / End
        // =============================================================================
    public:
        /**
         * Opens a pass: sets the viewport, uploads the view-projection, starts recording into InCmd.
         * Quads drawn with the engine's shader blend as InView.Blend says.
         */
        void BeginPass(const RenderView& InView, ICommandBuffer& InCmd);

        // Closes the pass: sorts what was recorded, splits it into batches, draws them.
        void EndPass();

        /** The project's filter: tells the shader whether textures are read through their mipmaps. From the next pass. */
        void SetTextureFilter(ETextureFilter InFilter);

        // =============================================================================
        // Stats
        // =============================================================================
    public:
        /** This frame's batching counters (complete after the last pass). */
        const Renderer2DStats& GetStats() const noexcept;

        /** Resets the counters. Called by RenderSystem::BeginFrame. */
        void ResetStats() noexcept;

        // =============================================================================
        // Draw calls
        // =============================================================================
    public:
        /**
         * Draws a solid-colour quad.
         * @param InPosition Centre (Y-up world space)
         * @param InSize Full width and height
         * @param InColor RGBA [0,1]
         * @param InRotationRad Rotation around the centre, radians, counter-clockwise
         * @param InLayer Draw layer
         * @param InOrderInLayer Order within the layer, lower = behind
         */
        void DrawQuad(const Vector2F& InPosition,
                      const Vector2F& InSize,
                      const Vector4F& InColor,
                      float           InRotationRad  = 0.f,
                      ERenderLayer    InLayer        = ERenderLayer::Default,
                      Int16           InOrderInLayer = 0,
                      const QuadMask& InMask         = {},
                      const QuadLighting& InLighting = {});

        /**
         * Draws a textured quad.
         * @param InPosition Centre (Y-up world space)
         * @param InSize Full width and height
         * @param InTexture Borrowed until the batch is drawn
         * @param InTint Multiplied with the texture; white keeps it unchanged
         * @param InRotationRad Rotation around the centre, radians, counter-clockwise
         * @param InLayer Draw layer
         * @param InOrderInLayer Order within the layer, lower = behind
         * @param InUVMin / @param InUVMax Region to sample (default: whole texture)
         * @param InUVFrame The sheet frame the region is part of (MakeUVBounds): blended reads stay
         *   inside it. The whole texture by default: reads are free (text, a texture drawn whole).
         * @param InMaterial A game's shader and its values; the engine's sprite shader by default
         */
        void DrawSprite(const Vector2F& InPosition,
                        const Vector2F& InSize,
                        ITexture2D&     InTexture,
                        const Vector4F& InTint         = { 1.f, 1.f, 1.f, 1.f },
                        float           InRotationRad  = 0.f,
                        ERenderLayer    InLayer        = ERenderLayer::Default,
                        Int16           InOrderInLayer = 0,
                        const Vector2F& InUVMin        = { 0.f, 0.f },
                        const Vector2F& InUVMax        = { 1.f, 1.f },
                        const QuadMask& InMask         = {},
                        const QuadLighting& InLighting = {},
                        const Vector4F& InUVFrame      = WHOLE_TEXTURE_UV,
                        const QuadMaterial& InMaterial = {});

        /**
         * Draws a textured quad from its four world corners: a piece of a sliced or tiled sprite.
         * Pieces that share corners share their edges exactly, at any rotation.
         * @param InRotationRad The sprite's rotation, which its normals turn by
         * Other parameters as DrawSprite.
         */
        void DrawSpritePiece(const QuadCorners&  InCorners,
                             ITexture2D&         InTexture,
                             const Vector4F&     InTint,
                             float               InRotationRad,
                             ERenderLayer        InLayer,
                             Int16               InOrderInLayer,
                             const Vector2F&     InUVMin,
                             const Vector2F&     InUVMax,
                             const QuadLighting& InLighting = {},
                             const Vector4F&     InUVFrame  = WHOLE_TEXTURE_UV,
                             const QuadMaterial& InMaterial = {});

        /**
         * Draws many quads of one texture and material in a draw call of their own, sorted with the pass's
         * other quads as one: over the sprites of the same layer and order.
         * @param InTexture Null: plain colour
         * @param InMaterial Its Blend, and its Shader when it has one: made with the instanced vertex stage
         */
        void DrawInstances(const QuadInstances& InInstances,
                           ITexture2D*          InTexture,
                           ERenderLayer         InLayer,
                           Int16                InOrderInLayer,
                           const QuadLighting&  InLighting = {},
                           const QuadMaterial&  InMaterial = {});

        /**
         * Draws a hollow quad: a border of InThickness, empty inside. Untextured.
         * @param InPosition Centre (Y-up world space)
         * @param InSize Full width and height, border included
         * @param InColor RGBA [0,1]
         * @param InThickness Border width in world units (thick enough fills it)
         * @param InRotationRad Rotation around the centre, radians, counter-clockwise
         * @param InLayer Draw layer
         * @param InOrderInLayer Order within the layer, lower = behind
         */
        void DrawQuadOutline(const Vector2F& InPosition,
                             const Vector2F& InSize,
                             const Vector4F& InColor,
                             float           InThickness,
                             float           InRotationRad  = 0.f,
                             ERenderLayer    InLayer        = ERenderLayer::Debug,
                             Int16           InOrderInLayer = 0,
                             const QuadMask& InMask         = {},
                             const QuadLighting& InLighting = {});

        // =============================================================================
        // Lighting
        // =============================================================================
    public:
        /** The lights of the next passes (only HDR passes are lit). Lit quads see the ambient alone by default. */
        void SetLighting(const LightsBlock2D& InLights);

        /**
         * The lighting maps of the next passes (each may be null). While either is set, they take
         * the last two sampler slots (Sprite.glsl reads them there) and batches keep two fewer.
         */
        void SetLightingMaps(ITexture2D* InShadowMap, ITexture2D* InAmbientOcclusion) noexcept;

        // =============================================================================
        // Materials
        // =============================================================================
    public:
        /** Drops the pipelines made for InShader: call it before InShader is destroyed. */
        void ForgetShader(const IShader& InShader);

        /** How many pipelines were made for materials' shaders and are kept. */
        Uint32 GetMaterialPipelineCount() const noexcept;

        // =============================================================================
        // Internal
        // =============================================================================
    private:
        /** Clears the recording and sets the white texture as id 0. */
        void   StartPass();

        /** Plans the recorded quads, then draws them one batch at a time. */
        void   EmitPass();

        /** Uploads a batch, binds its pipeline and samplers, issues one DrawIndexed. InMaterialId 0: the engine's shader. */
        void   Flush(Uint32 InQuadCount, Uint32 InSlotCount, Uint32 InMaterialId);

        /** InMaterial's id for this pass (existing or new, from 1). */
        Uint32 GetMaterialId(const QuadMaterial& InMaterial);

        /** The pipeline drawing with InShader and InBlend, made the first time it is asked for. */
        IPipeline& GetMaterialPipeline(IShader& InShader, EBlendMode InBlend);

        /** The engine shader's pipeline drawing with InBlend (Alpha: the one made at Init; others the first time). */
        IPipeline& GetEnginePipeline(EBlendMode InBlend);

        /**
         * Writes a quad's four vertices and sort key. Used by every draw call.
         */
        void   SubmitQuad(const Vector2F& InPosition,
                          const Vector2F& InSize,
                          const Vector4F& InColor,
                          float           InRotationRad,
                          ERenderLayer    InLayer,
                          Int16           InOrderInLayer,
                          Uint32          InTexId,
                          const Vector2F& InUVMin,
                          const Vector2F& InUVMax,
                          const Vector2F& InInnerHalf = { 0.f, 0.f },
                          const QuadMask& InMask      = {},
                          const QuadLighting& InLighting = {},
                          const Vector4F& InUVFrame   = WHOLE_TEXTURE_UV,
                          const QuadMaterial& InMaterial = {});

        /** Writes a quad's four vertices from its corners, and its sort key. InRotationCS turns its normals. */
        void   SubmitCorners(const QuadCorners&  InCorners,
                             const Vector4F&     InColor,
                             const Vector2F&     InRotationCS,
                             ERenderLayer        InLayer,
                             Int16               InOrderInLayer,
                             Uint32              InTexId,
                             const Vector2F&     InUVMin,
                             const Vector2F&     InUVMax,
                             const Vector2F&     InInnerHalf,
                             const QuadMask&     InMask,
                             const QuadLighting& InLighting,
                             const Vector4F&     InUVFrame,
                             const QuadMaterial& InMaterial);

        /**
         * InTexture's id for this pass (existing or new).
         */
        Uint32 GetTextureId(ITexture2D& InTexture);

        // =============================================================================
        // Members
        // =============================================================================
    private:
        TUniquePtr<Renderer2DData> m_Data; // GPU and batch state (defined in the .cpp)
    };

} // namespace Opaax
