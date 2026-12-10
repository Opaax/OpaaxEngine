#include "Renderer/Renderer2D.h"

#include "RHI/IRHIDevice.h"
#include "RHI/Buffer.h"
#include "RHI/Texture.h"
#include "RHI/Shader.h"
#include "RHI/UniformBuffer.h"
#include "RHI/Pipeline.h"
#include "RHI/BindGroup.h"
#include "RHI/ICommandBuffer.h"
#include "Renderer/Lighting/Lighting2D.h"
#include "Renderer/Renderer2DBatchPlan.h"
#include "Renderer/Renderer2DSortKey.h"
#include "Renderer/RenderView.h"
#include "Renderer/QuadInstance.h"
#include "Renderer/RenderSystemDesc.h"
#include "Core/EngineAPI.h"
#include "Core/Maths/Maths.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace Opaax
{
    // =============================================================================
    // Batch constants. The per-batch limits come from RenderLimits (config).
    // =============================================================================
    static constexpr Uint32 SHADER_TEXTURE_SLOTS = 16;      // length of u_Textures[] in Sprite.glsl
    static constexpr Uint32 CAMERA_UBO_BINDING   = 1;                          // CameraUBO in Sprite.glsl
    static constexpr Uint32 LIGHTS_UBO_BINDING   = 3;                          // LightsUBO in Sprite.glsl
    static constexpr Uint32 SHADOW_MAP_SLOT      = SHADER_TEXTURE_SLOTS - 1;   // SHADOW_SLOT in Sprite.glsl
    static constexpr Uint32 AO_MAP_SLOT          = SHADER_TEXTURE_SLOTS - 2;   // AO_SLOT in Sprite.glsl
    static constexpr Uint32 MAX_BATCH_QUADS      = 65536;   // upper bound (~27 MB of vertices)

    // =============================================================================
    // Vertex layout
    // =============================================================================
    struct QuadVertex
    {
        Vector3F Position;     // world XYZ (Z = 0 in 2D)
        Vector4F Color;        // RGBA tint
        Vector2F TexCoord;     // UV
        float     TexIndex;     // texture slot (float for the shader)

        // Half-extent of the quad's hole, in local 0..1 space. {0,0} = solid (an outline is a value,
        // not a separate pipeline). See MakeOutlineInnerHalf.
        Vector2F InnerHalf;

        // Position of this corner inside the mask rect (0..1). MaskIndex is the mask's sampler slot,
        // or -1 for no mask.
        Vector2F MaskUV;
        float    MaskIndex;

        // Lighting (HDR passes): the normal map's slot or -1, the emissive colour and how the quad
        // takes light (w: 0 unlit, 1 lit, 2 lit and never shadowed), and the quad's rotation
        // (cos, sin) to turn its normals into the world.
        float    NormalIndex;
        Vector4F Emissive;
        Vector2F RotationCS;

        // The sheet frame the quad is drawn from (min u, min v, max u, max v): a blended read
        // stays inside it, so a frame takes nothing from its neighbours. The whole texture for
        // a quad that reads freely.
        Vector4F UVFrame;
    };

    // The MaxQuadsPerBatch tooltip quotes this size (four vertices a quad).
    static_assert(sizeof(QuadVertex) == 104, "QuadVertex changed: update the MaxQuadsPerBatch tooltip");

    /** The camera block of Sprite.glsl (std140). */
    struct CameraBlock
    {
        glm::mat4 ViewProjection = glm::mat4(1.f);
        // x: 1 for a linear-colour (HDR) pass, y: 1 for occlusion, z: 1 when textures are read through their mipmaps,
        // w: the batch's slots holding premultiplied colour, one bit each (MakePremultipliedSlotMask)
        glm::vec4 PassParams     = glm::vec4(0.f);
    };

    // =============================================================================
    // Renderer2DData — the pImpl: every GPU and batch resource of one Renderer2D.
    // =============================================================================
    struct Renderer2DData
    {
        TUniquePtr<IVertexArray>   QuadVAO;
        IVertexBuffer*            QuadVBO      = nullptr;  // owned by the VAO
        TUniquePtr<IShader>        QuadShader;

        // Instanced quads: the corners of the draw, then its instances.
        TUniquePtr<IVertexArray>   InstanceVAO;
        IVertexBuffer*            InstanceCornerVBO = nullptr;   // owned by the VAO
        IVertexBuffer*            InstanceVBO       = nullptr;   // owned by the VAO
        TUniquePtr<IShader>        InstanceShader;                // null: they are not drawn

        TUniquePtr<ITexture2D>     WhiteTexture;
        TUniquePtr<IUniformBuffer> CameraUBO;  // binding 1: CameraBlock (std140)
        TUniquePtr<IUniformBuffer> LightsUBO;  // binding 3: LightsBlock2D (std140)
        TUniquePtr<IUniformBuffer> MaterialUBO;  // binding 8: MaterialBlock (std140), per material batch
        TUniquePtr<IPipeline>      QuadPipeline;     // shader + layout + alpha blend
        TUniquePtr<IBindGroup>     QuadBindGroup;    // camera, lights and material UBOs + 16 samplers
        ICommandBuffer*           Cmd          = nullptr;  // set in Begin, not owned
        IRHIDevice*               Device       = nullptr;  // set in Init, makes the materials' pipelines

        // A pipeline per material shader and blend mode, made the first time a batch needs it.
        struct MaterialPipeline
        {
            const IShader*        Shader = nullptr;
            EBlendMode            Blend  = EBlendMode::Alpha;
            TUniquePtr<IPipeline> Pipeline;
        };
        TDynArray<MaterialPipeline> MaterialPipelines;
        IPipeline*                  BoundPipeline = nullptr;   // the pipeline the pass has bound

        // The engine shader's pipeline for each blend a pass asks for (RenderView::Blend) besides
        // Alpha, made the first time; and the one of the pass open now.
        struct EnginePipeline
        {
            EBlendMode            Blend = EBlendMode::Alpha;
            TUniquePtr<IPipeline> Pipeline;
        };
        TDynArray<EnginePipeline> EnginePipelines;
        IPipeline*                PassPipeline = nullptr;

        // The camera block of the pass open now, re-uploaded when a batch's premultiplied slots change.
        CameraBlock PassCamera;

        QuadBatchLimits Limits;   // from RenderLimits, at Init

        // The whole pass is recorded (4 vertices, a sort key and a texture id per quad) before
        // anything is drawn, so the sort covers the whole pass.
        TDynArray<QuadVertex>  PassVertices;
        TDynArray<Uint64>      PassKeys;
        TDynArray<Uint32>      PassTexIds;
        TDynArray<Uint32>      PassMaskIds;   // 0 = no mask
        TDynArray<Uint32>      PassNormalIds; // 0 = no normal map
        TDynArray<Uint32>      PassMaterialIds; // 0 = the engine's sprite shader
        TDynArray<QuadMaterial> PassMaterials;  // material id -> material; 0 = none
        TDynArray<ITexture2D*> PassTextures;   // texture id -> texture; 0 = white

        // Reused every pass.
        TDynArray<QuadPlacement> Plan;
        TDynArray<QuadVertex>    UploadBuffer;   // one batch of vertices
        TDynArray<ITexture2D*>   SlotTextures;   // this batch's textures

        // The lighting maps of lit passes, in the last two slots. Not owned.
        ITexture2D* ShadowMap           = nullptr;
        ITexture2D* AmbientOcclusionMap = nullptr;

        glm::mat4 ViewProjection = glm::mat4(1.f);

        // Per-frame counters. Reset by RenderSystem::BeginFrame, not per pass.
        Renderer2DStats Stats;

        bool bLoggedSplit = false;   // logged the first multi-batch pass
        bool bMipmaps     = false;   // the project's filter reads the textures' mipmaps
    };

    // =============================================================================
    // CTORS - DTORS
    // =============================================================================
    Renderer2D::Renderer2D()
        : m_Data(MakeUnique<Renderer2DData>())
    {
    }

    Renderer2D::~Renderer2D()
    {
        Shutdown(); // safe to call twice
    }

    // =============================================================================
    // Shared batch setup: vertex layout, index pattern and pipeline desc.
    // =============================================================================
    namespace
    {
        BufferLayout MakeQuadLayout()
        {
            return BufferLayout{
                { EShaderDataType::Float3 },  // Position
                { EShaderDataType::Float4 },  // Color
                { EShaderDataType::Float2 },  // TexCoord
                { EShaderDataType::Float  },  // TexIndex
                { EShaderDataType::Float2 },  // InnerHalf
                { EShaderDataType::Float2 },  // MaskUV
                { EShaderDataType::Float  },  // MaskIndex
                { EShaderDataType::Float  },  // NormalIndex
                { EShaderDataType::Float4 },  // Emissive (w: lit)
                { EShaderDataType::Float2 },  // RotationCS
                { EShaderDataType::Float4 },  // UVFrame
            };
        }

        void FillQuadIndices(TDynArray<Uint32>& OutIndices)
        {
            Uint32 lOffset = 0;
            for (size_t i = 0; i < OutIndices.size(); i += 6)
            {
                // Two triangles per quad: 0 1 2  2 3 0
                OutIndices[i + 0] = lOffset + 0;
                OutIndices[i + 1] = lOffset + 1;
                OutIndices[i + 2] = lOffset + 2;
                OutIndices[i + 3] = lOffset + 2;
                OutIndices[i + 4] = lOffset + 3;
                OutIndices[i + 5] = lOffset + 0;
                lOffset += 4;
            }
        }

        PipelineDesc MakeSpritePipelineDesc(IShader* InShader)
        {
            PipelineDesc lDesc;
            lDesc.Shader       = InShader;
            lDesc.VertexLayout = MakeQuadLayout();
            lDesc.Blend        = EBlendMode::Alpha;
            lDesc.Topology     = EPrimitiveTopology::Triangles;
            lDesc.DebugName    = "Renderer2D::Sprite";
            return lDesc;
        }

        // Clamp the configured limits to what the buffers and shader support (with a warning).
        // At least 2 slots: white plus one texture.
        QuadBatchLimits ResolveLimits(const RenderLimits& InLimits)
        {
            QuadBatchLimits lOut;
            lOut.MaxQuads        = Maths::Clamp(InLimits.MaxQuads, 1u, MAX_BATCH_QUADS);
            lOut.MaxTextureSlots = Maths::Clamp(InLimits.MaxTextureSlots, 2u, SHADER_TEXTURE_SLOTS);

            if (lOut.MaxQuads != InLimits.MaxQuads || lOut.MaxTextureSlots != InLimits.MaxTextureSlots)
            {
                OPAAX_LOG(LogRenderer2D, Warn, "Batch limits clamped: {} quads / {} slots -> {} / {}",
                          InLimits.MaxQuads, InLimits.MaxTextureSlots,
                          lOut.MaxQuads, lOut.MaxTextureSlots);
            }

            return lOut;
        }
    }

    // =============================================================================
    // Init — everything created through the device.
    // =============================================================================
    void Renderer2D::Init(IRHIDevice& InDevice, const RenderLimits& InLimits, const ShaderDesc& InShader,
                          const OpaaxString& InInstancedVertexSrc)
    {
        m_Data->Device = &InDevice;
        m_Data->Limits = ResolveLimits(InLimits);

        OPAAX_LOG(LogRenderer2D, Trace, "Renderer2D::Init(device) — {} quads and {} texture slots per batch",
                  m_Data->Limits.MaxQuads, m_Data->Limits.MaxTextureSlots);

        const Uint32 lMaxVertices = m_Data->Limits.MaxQuads * 4u;
        const Uint32 lMaxIndices  = m_Data->Limits.MaxQuads * 6u;

        m_Data->QuadVAO = InDevice.CreateVertexArray();

        TUniquePtr<IVertexBuffer> lVBO = InDevice.CreateVertexBuffer(lMaxVertices * sizeof(QuadVertex));
        lVBO->SetLayout(MakeQuadLayout());
        m_Data->QuadVBO = lVBO.get();
        m_Data->QuadVAO->AddVertexBuffer(Move(lVBO));

        TDynArray<Uint32> lIndices(lMaxIndices);
        FillQuadIndices(lIndices);
        m_Data->QuadVAO->SetIndexBuffer(InDevice.CreateIndexBuffer(lIndices.data(), lMaxIndices));

        m_Data->WhiteTexture = InDevice.CreateTexture(1u, 1u);

        m_Data->UploadBuffer.resize(lMaxVertices);
        m_Data->SlotTextures.assign(SHADER_TEXTURE_SLOTS, m_Data->WhiteTexture.get());

        m_Data->QuadShader   = CreateEngineShader(InDevice, InShader);

        if (!InInstancedVertexSrc.IsEmpty())
        {
            ShaderDesc lInstanced = InShader;
            lInstanced.VertexSrc  = InInstancedVertexSrc;
            lInstanced.DebugName += " (instanced)";
            m_Data->InstanceShader = CreateEngineShader(InDevice, lInstanced);

            TUniquePtr<IVertexBuffer> lCorners = InDevice.CreateVertexBuffer(4u * sizeof(QuadVertex));
            lCorners->SetLayout(MakeQuadLayout());
            m_Data->InstanceCornerVBO = lCorners.get();

            TUniquePtr<IVertexBuffer> lInstances = InDevice.CreateVertexBuffer(sizeof(QuadInstance));
            lInstances->SetLayout(BufferLayout{
                { EShaderDataType::Float4 },        // Position, Size, Rotation
                { EShaderDataType::Float3 },        // Velocity, Spin
                { EShaderDataType::UByte4Norm },    // Color
                { EShaderDataType::UShort4Norm },   // UV
            });
            m_Data->InstanceVBO = lInstances.get();

            m_Data->InstanceVAO = InDevice.CreateVertexArray();
            m_Data->InstanceVAO->AddVertexBuffer(Move(lCorners));
            m_Data->InstanceVAO->AddVertexBuffer(Move(lInstances), /*bInPerInstance*/ true);
            m_Data->InstanceVAO->SetIndexBuffer(InDevice.CreateIndexBuffer(lIndices.data(), 6u));
        }
        m_Data->CameraUBO    = InDevice.CreateUniformBuffer(static_cast<Uint32>(sizeof(CameraBlock)), CAMERA_UBO_BINDING);

        // No light yet: lit quads see a white ambient, i.e. they are drawn as is.
        m_Data->LightsUBO = InDevice.CreateUniformBuffer(static_cast<Uint32>(sizeof(LightsBlock2D)), LIGHTS_UBO_BINDING);
        SetLighting(LightsBlock2D{});
        m_Data->MaterialUBO  = InDevice.CreateUniformBuffer(static_cast<Uint32>(sizeof(MaterialBlock)), MATERIAL_UBO_BINDING);
        m_Data->QuadPipeline = InDevice.CreatePipeline(MakeSpritePipelineDesc(m_Data->QuadShader.get()));

        // Bind all 16 samplers; unused ones get the white texture.
        m_Data->QuadBindGroup = InDevice.CreateBindGroup(
            BindGroupLayout{ { CAMERA_UBO_BINDING, LIGHTS_UBO_BINDING, MATERIAL_UBO_BINDING }, SHADER_TEXTURE_SLOTS });
        m_Data->QuadBindGroup->SetUniformBuffer(*m_Data->CameraUBO);
        m_Data->QuadBindGroup->SetUniformBuffer(*m_Data->LightsUBO);
        m_Data->QuadBindGroup->SetUniformBuffer(*m_Data->MaterialUBO);
    }

    void Renderer2D::Shutdown()
    {
        if (!m_Data) { return; }

        m_Data->QuadBindGroup.reset();
        m_Data->MaterialPipelines.clear();
        m_Data->EnginePipelines.clear();
        m_Data->BoundPipeline = nullptr;
        m_Data->PassPipeline  = nullptr;
        m_Data->QuadPipeline.reset();   // before its shader
        m_Data->QuadVAO.reset();
        m_Data->InstanceVAO.reset();
        m_Data->InstanceShader.reset();
        m_Data->QuadShader.reset();
        m_Data->WhiteTexture.reset();
        m_Data->CameraUBO.reset();
        m_Data->LightsUBO.reset();
        m_Data->MaterialUBO.reset();
        m_Data->Device = nullptr;
    }

    void Renderer2D::SetLighting(const LightsBlock2D& InLights)
    {
        if (m_Data->LightsUBO != nullptr)
        {
            m_Data->LightsUBO->SetData(&InLights, static_cast<Uint32>(sizeof(LightsBlock2D)));
        }
    }

    void Renderer2D::SetLightingMaps(ITexture2D* InShadowMap, ITexture2D* InAmbientOcclusion) noexcept
    {
        m_Data->ShadowMap           = InShadowMap;
        m_Data->AmbientOcclusionMap = InAmbientOcclusion;
    }

    // =============================================================================
    // Begin / End
    // =============================================================================
    void Renderer2D::BeginPass(const RenderView& InView, ICommandBuffer& InCmd)
    {
        InCmd.SetViewport(InView.Viewport.X, InView.Viewport.Y, InView.Viewport.Width, InView.Viewport.Height);

        m_Data->Cmd            = &InCmd;
        m_Data->ViewProjection = InView.ViewProjection;

        // Bind the sprite pipeline of the view's blend; upload the camera block.
        m_Data->PassPipeline = &GetEnginePipeline(InView.Blend);
        m_Data->Cmd->BindPipeline(*m_Data->PassPipeline);
        m_Data->BoundPipeline = m_Data->PassPipeline;

        CameraBlock& lCamera   = m_Data->PassCamera;
        lCamera.ViewProjection = m_Data->ViewProjection;
        lCamera.PassParams.x   = InView.bLinearColor ? 1.f : 0.f;
        lCamera.PassParams.y   = InView.bOcclusion ? 1.f : 0.f;
        lCamera.PassParams.z   = m_Data->bMipmaps ? 1.f : 0.f;
        lCamera.PassParams.w   = 0.f;
        m_Data->CameraUBO->SetData(&lCamera, static_cast<Uint32>(sizeof(CameraBlock)));
        StartPass();
    }

    void Renderer2D::SetTextureFilter(const ETextureFilter InFilter)
    {
        m_Data->bMipmaps = MakeSamplerDesc(InFilter).bMipmaps;
    }

    void Renderer2D::EndPass()
    {
        EmitPass();
        m_Data->Cmd = nullptr;
    }

    void Renderer2D::StartPass()
    {
        m_Data->PassVertices.clear();
        m_Data->PassKeys.clear();
        m_Data->PassTexIds.clear();
        m_Data->PassMaskIds.clear();
        m_Data->PassNormalIds.clear();
        m_Data->PassMaterialIds.clear();

        // Id 0 is the engine's sprite shader.
        m_Data->PassMaterials.clear();
        m_Data->PassMaterials.emplace_back();

        // Id 0 is the white texture (untextured quads use it, no slot needed).
        m_Data->PassTextures.clear();
        m_Data->PassTextures.emplace_back(m_Data->WhiteTexture.get());
    }

    const Renderer2DStats& Renderer2D::GetStats() const noexcept
    {
        return m_Data->Stats;
    }

    void Renderer2D::ResetStats() noexcept
    {
        m_Data->Stats = Renderer2DStats{};
    }

    // =============================================================================
    // Emit — sort everything recorded, then split it into batches (sorting first keeps the
    //   layer order across batches).
    // =============================================================================
    void Renderer2D::EmitPass()
    {
        if (m_Data->PassKeys.empty()) { return; }

        // The lighting maps keep the last two slots for themselves.
        QuadBatchLimits lLimits = m_Data->Limits;
        if (m_Data->ShadowMap != nullptr || m_Data->AmbientOcclusionMap != nullptr)
        {
            lLimits.MaxTextureSlots = Maths::Min(lLimits.MaxTextureSlots, AO_MAP_SLOT);
        }

        // A material's own textures take the slots above its batch's.
        lLimits.MaxMaterialTextureSlots = MATERIAL_TEXTURE_SLOT_0;

        PlanQuadBatches(m_Data->PassKeys, m_Data->PassTexIds, m_Data->PassMaskIds, m_Data->PassNormalIds,
                        m_Data->PassMaterialIds, lLimits, m_Data->Plan);

        // Every batch starts from white (a slot from the previous pass may be stale).
        m_Data->SlotTextures.assign(SHADER_TEXTURE_SLOTS, m_Data->WhiteTexture.get());

        Uint32 lBatch     = 0;
        Uint32 lQuadCount = 0;
        Uint32 lSlotCount = 1;   // slot 0 = white

        // A batch holds one material: the one of its first quad.
        Uint32 lMaterialId = m_Data->PassMaterialIds[m_Data->Plan.front().QuadIndex];

        for (const QuadPlacement& lPlacement : m_Data->Plan)
        {
            if (lPlacement.Batch != lBatch)
            {
                Flush(lQuadCount, lSlotCount, lMaterialId);

                lBatch      = lPlacement.Batch;
                lMaterialId = m_Data->PassMaterialIds[lPlacement.QuadIndex];
                lQuadCount = 0;
                lSlotCount = 1;
                m_Data->SlotTextures.assign(SHADER_TEXTURE_SLOTS, m_Data->WhiteTexture.get());
            }

            // Slots belong to the batch, so they are written here.
            const QuadVertex* lSrc = &m_Data->PassVertices[lPlacement.QuadIndex * 4u];
            QuadVertex*       lDst = &m_Data->UploadBuffer[lQuadCount * 4u];
            const Uint32 lMaskId   = m_Data->PassMaskIds[lPlacement.QuadIndex];
            const Uint32 lNormalId = m_Data->PassNormalIds[lPlacement.QuadIndex];

            // -1: none; otherwise the slot of the mask or normal map texture.
            const float lMaskIndex   = (lMaskId != 0) ? static_cast<float>(lPlacement.MaskSlot) : -1.f;
            const float lNormalIndex = (lNormalId != 0) ? static_cast<float>(lPlacement.NormalSlot) : -1.f;

            for (Uint32 i = 0; i < 4u; ++i)
            {
                lDst[i]             = lSrc[i];
                lDst[i].TexIndex    = static_cast<float>(lPlacement.Slot);
                lDst[i].MaskIndex   = lMaskIndex;
                lDst[i].NormalIndex = lNormalIndex;
            }

            m_Data->SlotTextures[lPlacement.Slot] = m_Data->PassTextures[m_Data->PassTexIds[lPlacement.QuadIndex]];
            lSlotCount = Maths::Max(lSlotCount, lPlacement.Slot + 1u);

            if (lMaskId != 0)
            {
                m_Data->SlotTextures[lPlacement.MaskSlot] = m_Data->PassTextures[lMaskId];
                lSlotCount = Maths::Max(lSlotCount, lPlacement.MaskSlot + 1u);
            }

            if (lNormalId != 0)
            {
                m_Data->SlotTextures[lPlacement.NormalSlot] = m_Data->PassTextures[lNormalId];
                lSlotCount = Maths::Max(lSlotCount, lPlacement.NormalSlot + 1u);
            }
            ++lQuadCount;
        }

        Flush(lQuadCount, lSlotCount, lMaterialId);

        // Log once, the first time a pass needs more than one draw call.
        if (!m_Data->bLoggedSplit && lBatch > 0)
        {
            OPAAX_LOG(LogRenderer2D, Info, "Pass split into {} batches for {} quads (limit {} quads / {} slots)",
                      lBatch + 1u, static_cast<Uint32>(m_Data->PassKeys.size()),
                      m_Data->Limits.MaxQuads, m_Data->Limits.MaxTextureSlots);
            m_Data->bLoggedSplit = true;
        }
    }

    void Renderer2D::Flush(const Uint32 InQuadCount, const Uint32 InSlotCount, const Uint32 InMaterialId)
    {
        if (InQuadCount == 0) { return; }

        // A material's batch: its shader, its block, its two textures.
        IPipeline*          lPipeline  = m_Data->PassPipeline != nullptr ? m_Data->PassPipeline : m_Data->QuadPipeline.get();
        const QuadInstance* lInstances = m_Data->PassMaterials[InMaterialId].Instances;
        if (InMaterialId != 0)
        {
            const QuadMaterial& lMaterial = m_Data->PassMaterials[InMaterialId];
            lPipeline = &GetMaterialPipeline(lMaterial.IsActive() ? *lMaterial.Shader : *m_Data->InstanceShader, lMaterial.Blend);

            m_Data->MaterialUBO->SetData(&lMaterial.Block, static_cast<Uint32>(sizeof(MaterialBlock)));
            m_Data->SlotTextures[MATERIAL_TEXTURE_SLOT_0] =
                lMaterial.Texture0 != nullptr ? lMaterial.Texture0 : m_Data->WhiteTexture.get();
            m_Data->SlotTextures[MATERIAL_TEXTURE_SLOT_1] =
                lMaterial.Texture1 != nullptr ? lMaterial.Texture1 : m_Data->WhiteTexture.get();
        }

        if (lPipeline != m_Data->BoundPipeline)
        {
            m_Data->Cmd->BindPipeline(*lPipeline);
            m_Data->BoundPipeline = lPipeline;
        }

        // Counted here: the only place a DrawIndexed is issued.
        ++m_Data->Stats.DrawCalls;

        // Peak sampler use of any batch (max, not sum).
        if (InSlotCount > m_Data->Stats.PeakTextureSlots)
        {
            m_Data->Stats.PeakTextureSlots = InSlotCount;
        }

        const Uint32 lDataSize = InQuadCount * 4u * static_cast<Uint32>(sizeof(QuadVertex));
        IVertexBuffer& lVBO    = lInstances != nullptr ? *m_Data->InstanceCornerVBO : *m_Data->QuadVBO;
        lVBO.SetData(m_Data->UploadBuffer.data(), lDataSize);

        if (m_Data->ShadowMap != nullptr)
        {
            m_Data->SlotTextures[SHADOW_MAP_SLOT] = m_Data->ShadowMap;
        }

        if (m_Data->AmbientOcclusionMap != nullptr)
        {
            m_Data->SlotTextures[AO_MAP_SLOT] = m_Data->AmbientOcclusionMap;
        }

        // The slots holding premultiplied colour, which the shader divides back: the camera block is
        // uploaded again only when they change (most passes never have any).
        const float lPremultiplied = static_cast<float>(MakePremultipliedSlotMask(m_Data->SlotTextures));
        if (lPremultiplied != m_Data->PassCamera.PassParams.w)
        {
            m_Data->PassCamera.PassParams.w = lPremultiplied;
            m_Data->CameraUBO->SetData(&m_Data->PassCamera, static_cast<Uint32>(sizeof(CameraBlock)));
        }

        // Unused units point at the white texture.
        for (Uint32 i = 0; i < SHADER_TEXTURE_SLOTS; ++i)
        {
            m_Data->QuadBindGroup->SetTexture(i, *m_Data->SlotTextures[i]);
        }

        m_Data->Cmd->BindBindGroup(*m_Data->QuadBindGroup);
        if (lInstances != nullptr)
        {
            const Uint32 lCount = m_Data->PassMaterials[InMaterialId].InstanceCount;
            m_Data->InstanceVBO->SetData(lInstances, lCount * static_cast<Uint32>(sizeof(QuadInstance)));
            m_Data->Cmd->BindVertexArray(*m_Data->InstanceVAO);
            m_Data->Cmd->DrawIndexedInstanced(6, lCount);
            return;
        }

        m_Data->Cmd->BindVertexArray(*m_Data->QuadVAO);
        m_Data->Cmd->DrawIndexed(InQuadCount * 6);
    }

    // =============================================================================
    // Draw calls
    // =============================================================================
    namespace
    {
        // Rotates an axis-aligned offset (Ox, Oy) by (Cos, Sin), then adds Center.
        FORCEINLINE Vector2F RotateOffset(const Vector2F& InCenter, float InCos, float InSin, float InOx, float InOy)
        {
            return { InCenter.x + (InCos * InOx - InSin * InOy),
                     InCenter.y + (InSin * InOx + InCos * InOy) };
        }
    }

    void Renderer2D::DrawQuad(const Vector2F& InPosition,
                              const Vector2F& InSize,
                              const Vector4F& InColor,
                              float           InRotationRad,
                              ERenderLayer    InLayer,
                              Int16           InOrderInLayer,
                              const QuadMask& InMask,
                              const QuadLighting& InLighting)
    {
        // A coloured quad samples the white texture (id 0), so the tint is kept as is.
        SubmitQuad(InPosition, InSize, InColor, InRotationRad, InLayer, InOrderInLayer,
                   0u, { 0.f, 0.f }, { 1.f, 1.f }, { 0.f, 0.f }, InMask, InLighting);
    }

    void Renderer2D::DrawSprite(const Vector2F& InPosition,
                                const Vector2F& InSize,
                                ITexture2D&     InTexture,
                                const Vector4F& InTint,
                                float           InRotationRad,
                                ERenderLayer    InLayer,
                                Int16           InOrderInLayer,
                                const Vector2F& InUVMin,
                                const Vector2F& InUVMax,
                                const QuadMask& InMask,
                                const QuadLighting& InLighting,
                                const Vector4F& InUVFrame,
                                const QuadMaterial& InMaterial)
    {
        SubmitQuad(InPosition, InSize, InTint, InRotationRad, InLayer, InOrderInLayer,
                   GetTextureId(InTexture), InUVMin, InUVMax, { 0.f, 0.f }, InMask, InLighting, InUVFrame,
                   InMaterial);
    }

    void Renderer2D::DrawSpritePiece(const QuadCorners&  InCorners,
                                     ITexture2D&         InTexture,
                                     const Vector4F&     InTint,
                                     float               InRotationRad,
                                     ERenderLayer        InLayer,
                                     Int16               InOrderInLayer,
                                     const Vector2F&     InUVMin,
                                     const Vector2F&     InUVMax,
                                     const QuadLighting& InLighting,
                                     const Vector4F&     InUVFrame,
                                     const QuadMaterial& InMaterial)
    {
        const Vector2F lRotationCS = (InRotationRad == 0.f)
                                         ? Vector2F{ 1.f, 0.f }
                                         : Vector2F{ Maths::Cos(InRotationRad), Maths::Sin(InRotationRad) };

        SubmitCorners(InCorners, InTint, lRotationCS, InLayer, InOrderInLayer, GetTextureId(InTexture), InUVMin, InUVMax,
                      { 0.f, 0.f }, QuadMask{}, InLighting, InUVFrame, InMaterial);
    }

    namespace
    {
        bool SameBlock(const MaterialBlock& InA, const MaterialBlock& InB) noexcept
        {
            return InA.Time == InB.Time && InA.Params[0] == InB.Params[0] && InA.Params[1] == InB.Params[1]
                && InA.Colors[0] == InB.Colors[0] && InA.Colors[1] == InB.Colors[1];
        }
    }

    void Renderer2D::DrawInstances(const QuadInstances& InInstances, ITexture2D* InTexture, const ERenderLayer InLayer,
                                   const Int16 InOrderInLayer, const QuadLighting& InLighting,
                                   const QuadMaterial& InMaterial)
    {
        if (InInstances.Data == nullptr || InInstances.Count == 0 || m_Data->InstanceShader == nullptr)
        {
            return;
        }

        // One quad of size 1 stands for them all: it is sorted and given its texture slots as any other,
        // and its corners carry what the instances share.
        const float       lHalf = 0.5f * InInstances.Aspect;
        const QuadCorners lCorners{ .BL = { -0.5f, -lHalf }, .BR = { 0.5f, -lHalf },
                                    .TR = { 0.5f, lHalf },   .TL = { -0.5f, lHalf } };
        const Uint32      lTexId = InTexture != nullptr ? GetTextureId(*InTexture) : 0u;

        SubmitCorners(lCorners, { 1.f, 1.f, 1.f, 1.f }, { 1.f, 0.f }, InLayer, InOrderInLayer, lTexId,
                      { 0.f, 0.f }, { 1.f, 1.f }, { 0.f, 0.f }, QuadMask{}, InLighting, WHOLE_TEXTURE_UV, QuadMaterial{});

        for (Uint64 i = m_Data->PassVertices.size() - 4; i < m_Data->PassVertices.size(); ++i)
        {
            m_Data->PassVertices[i].MaskUV = { InInstances.Rewind, 0.f };
        }

        // A material of its own, so that it has a batch of its own.
        QuadMaterial& lMaterial = m_Data->PassMaterials.emplace_back(InMaterial);
        lMaterial.Instances     = InInstances.Data;
        lMaterial.InstanceCount = InInstances.Count;

        const Uint32 lMaterialId       = static_cast<Uint32>(m_Data->PassMaterials.size()) - 1u;
        m_Data->PassMaterialIds.back() = lMaterialId;
        m_Data->PassKeys.back()        = MakeSortKey(InLayer, InOrderInLayer, lTexId, lMaterialId);
        m_Data->Stats.Quads           += InInstances.Count - 1u;
    }

    Uint32 Renderer2D::GetMaterialId(const QuadMaterial& InMaterial)
    {
        // Id 0 is the engine's shader, so the search starts at 1.
        for (Uint32 i = 1; i < static_cast<Uint32>(m_Data->PassMaterials.size()); ++i)
        {
            const QuadMaterial& lKnown = m_Data->PassMaterials[i];
            if (lKnown.Instances == nullptr && lKnown.Shader == InMaterial.Shader && lKnown.Blend == InMaterial.Blend
                && lKnown.Texture0 == InMaterial.Texture0 && lKnown.Texture1 == InMaterial.Texture1
                && SameBlock(lKnown.Block, InMaterial.Block))
            {
                return i;
            }
        }

        m_Data->PassMaterials.emplace_back(InMaterial);
        return static_cast<Uint32>(m_Data->PassMaterials.size()) - 1u;
    }

    IPipeline& Renderer2D::GetMaterialPipeline(IShader& InShader, const EBlendMode InBlend)
    {
        for (const Renderer2DData::MaterialPipeline& lKnown : m_Data->MaterialPipelines)
        {
            if (lKnown.Shader == &InShader && lKnown.Blend == InBlend)
            {
                return *lKnown.Pipeline;
            }
        }

        PipelineDesc lDesc = MakeSpritePipelineDesc(&InShader);
        lDesc.Blend        = InBlend;
        lDesc.DebugName    = "Renderer2D::Material";

        Renderer2DData::MaterialPipeline& lNew = m_Data->MaterialPipelines.emplace_back();
        lNew.Shader   = &InShader;
        lNew.Blend    = InBlend;
        lNew.Pipeline = m_Data->Device->CreatePipeline(lDesc);
        return *lNew.Pipeline;
    }

    IPipeline& Renderer2D::GetEnginePipeline(const EBlendMode InBlend)
    {
        if (InBlend == EBlendMode::Alpha)
        {
            return *m_Data->QuadPipeline;
        }

        for (const Renderer2DData::EnginePipeline& lKnown : m_Data->EnginePipelines)
        {
            if (lKnown.Blend == InBlend)
            {
                return *lKnown.Pipeline;
            }
        }

        PipelineDesc lDesc = MakeSpritePipelineDesc(m_Data->QuadShader.get());
        lDesc.Blend        = InBlend;

        Renderer2DData::EnginePipeline& lNew = m_Data->EnginePipelines.emplace_back();
        lNew.Blend    = InBlend;
        lNew.Pipeline = m_Data->Device->CreatePipeline(lDesc);
        return *lNew.Pipeline;
    }

    Uint32 MakePremultipliedSlotMask(const TDynArray<ITexture2D*>& InSlotTextures) noexcept
    {
        Uint32 lMask = 0;
        for (Uint32 lSlot = 0; lSlot < static_cast<Uint32>(InSlotTextures.size()) && lSlot < 32u; ++lSlot)
        {
            if (InSlotTextures[lSlot] != nullptr && InSlotTextures[lSlot]->IsPremultiplied())
            {
                lMask |= 1u << lSlot;
            }
        }
        return lMask;
    }

    void Renderer2D::ForgetShader(const IShader& InShader)
    {
        TDynArray<Renderer2DData::MaterialPipeline>& lPipelines = m_Data->MaterialPipelines;
        for (size_t i = lPipelines.size(); i-- > 0;)
        {
            if (lPipelines[i].Shader != &InShader) { continue; }

            if (m_Data->BoundPipeline == lPipelines[i].Pipeline.get())
            {
                m_Data->BoundPipeline = nullptr;
            }
            lPipelines.erase(lPipelines.begin() + static_cast<Int64>(i));
        }
    }

    Uint32 Renderer2D::GetMaterialPipelineCount() const noexcept
    {
        return static_cast<Uint32>(m_Data->MaterialPipelines.size());
    }

    Uint32 Renderer2D::GetTextureId(ITexture2D& InTexture)
    {
        // Id 0 is the white texture, so the search starts at 1.
        for (Uint32 i = 1; i < static_cast<Uint32>(m_Data->PassTextures.size()); ++i)
        {
            if (m_Data->PassTextures[i] == &InTexture)
            {
                return i;
            }
        }

        m_Data->PassTextures.emplace_back(&InTexture);

        return static_cast<Uint32>(m_Data->PassTextures.size()) - 1u;
    }

    Vector2F MakeOutlineInnerHalf(const Vector2F& InSize, const float InThickness) noexcept
    {
        // Per axis, the hole's half-extent in local 0..1 space is 0.5 - thickness/size, clamped to
        // [0, 0.5]. Uses the size's magnitude: a negative size (flip) must not make it solid.
        const auto lInnerHalf = [](const float InExtent, const float InBorder) noexcept
        {
            const float lMagnitude = InExtent < 0.f ? -InExtent : InExtent;

            if (lMagnitude <= 0.f) { return 0.f; }

            const float lHalf = 0.5f - InBorder / lMagnitude;

            return lHalf < 0.f ? 0.f : (lHalf > 0.5f ? 0.5f : lHalf);
        };

        return { lInnerHalf(InSize.x, InThickness), lInnerHalf(InSize.y, InThickness) };
    }

    void Renderer2D::DrawQuadOutline(const Vector2F& InPosition,
                                     const Vector2F& InSize,
                                     const Vector4F& InColor,
                                     const float     InThickness,
                                     const float     InRotationRad,
                                     const ERenderLayer InLayer,
                                     const Int16     InOrderInLayer,
                                     const QuadMask& InMask,
                                     const QuadLighting& InLighting)
    {
        // Untextured on purpose: the shader uses the UVs as local position to find the border,
        // which only works when they span 0..1.
        SubmitQuad(InPosition, InSize, InColor, InRotationRad, InLayer, InOrderInLayer,
                   0u, { 0.f, 0.f }, { 1.f, 1.f }, MakeOutlineInnerHalf(InSize, InThickness), InMask, InLighting);
    }

    void Renderer2D::SubmitQuad(const Vector2F& InPosition,
                                const Vector2F& InSize,
                                const Vector4F& InColor,
                                float           InRotationRad,
                                ERenderLayer    InLayer,
                                Int16           InOrderInLayer,
                                Uint32          InTexId,
                                const Vector2F& InUVMin,
                                const Vector2F& InUVMax,
                                const Vector2F& InInnerHalf,
                                const QuadMask& InMask,
                                const QuadLighting& InLighting,
                                const Vector4F& InUVFrame,
                                const QuadMaterial& InMaterial)
    {
        const float lHalfW = InSize.x * 0.5f;
        const float lHalfH = InSize.y * 0.5f;

        // Normals turn with the quad.
        const Vector2F lRotationCS = (InRotationRad == 0.f)
                                         ? Vector2F{ 1.f, 0.f }
                                         : Vector2F{ Maths::Cos(InRotationRad), Maths::Sin(InRotationRad) };

        QuadCorners lCorners;
        if (InRotationRad == 0.f)
        {
            lCorners.BL = { InPosition.x - lHalfW, InPosition.y - lHalfH };
            lCorners.BR = { InPosition.x + lHalfW, InPosition.y - lHalfH };
            lCorners.TR = { InPosition.x + lHalfW, InPosition.y + lHalfH };
            lCorners.TL = { InPosition.x - lHalfW, InPosition.y + lHalfH };
        }
        else
        {
            const float lCos = lRotationCS.x;
            const float lSin = lRotationCS.y;
            lCorners.BL = RotateOffset(InPosition, lCos, lSin, -lHalfW, -lHalfH);
            lCorners.BR = RotateOffset(InPosition, lCos, lSin, +lHalfW, -lHalfH);
            lCorners.TR = RotateOffset(InPosition, lCos, lSin, +lHalfW, +lHalfH);
            lCorners.TL = RotateOffset(InPosition, lCos, lSin, -lHalfW, +lHalfH);
        }

        SubmitCorners(lCorners, InColor, lRotationCS, InLayer, InOrderInLayer, InTexId, InUVMin, InUVMax,
                      InInnerHalf, InMask, InLighting, InUVFrame, InMaterial);
    }

    void Renderer2D::SubmitCorners(const QuadCorners&  InCorners,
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
                                   const QuadMaterial& InMaterial)
    {
        // w: 0 unlit, 1 lit, 2 lit but never shadowed.
        const float    lLitCode = InLighting.bLit ? (InLighting.bReceiveShadows ? 1.f : 2.f) : 0.f;
        const Vector4F lEmissive{ InLighting.Emissive.x, InLighting.Emissive.y, InLighting.Emissive.z, lLitCode };

        // The mask rect in the same space as the corners; outside 0..1 the fragment is discarded.
        const bool     lMasked  = InMask.IsActive();
        const Vector2F lMaskMin = lMasked ? InMask.Rect.Min() : Vector2F{ 0.f, 0.f };
        const Vector2F lMaskSize = lMasked ? InMask.Rect.Size() : Vector2F{ 1.f, 1.f };

        // Winding BL -> BR -> TR -> TL. TexIndex and MaskIndex are set in EmitPass (per batch).
        const auto lPush = [&](const Vector2F& InCorner, const Vector2F& InUV)
        {
            const Vector2F lMaskUV{ (InCorner.x - lMaskMin.x) / lMaskSize.x,
                                    (InCorner.y - lMaskMin.y) / lMaskSize.y };

            m_Data->PassVertices.emplace_back(
                QuadVertex{ { InCorner.x, InCorner.y, 0.f }, InColor, InUV, 0.f, InInnerHalf, lMaskUV, -1.f,
                            -1.f, lEmissive, InRotationCS, InUVFrame });
        };

        lPush(InCorners.BL, { InUVMin.x, InUVMin.y });
        lPush(InCorners.BR, { InUVMax.x, InUVMin.y });
        lPush(InCorners.TR, { InUVMax.x, InUVMax.y });
        lPush(InCorners.TL, { InUVMin.x, InUVMax.y });

        // The material and the texture are part of the sort key, so equal-order quads group by them
        // (fewer draw calls). A shader that did not compile draws with the engine's.
        const Uint32 lMaterialId = InMaterial.IsActive() ? GetMaterialId(InMaterial) : 0u;
        m_Data->PassKeys.emplace_back(MakeSortKey(InLayer, InOrderInLayer, InTexId, lMaterialId));
        m_Data->PassMaterialIds.emplace_back(lMaterialId);
        m_Data->PassTexIds.emplace_back(InTexId);

        // Id 0 means no mask, so a rect-only mask uses another id that resolves to the white texture
        // (all rect-only masks share it).
        m_Data->PassMaskIds.emplace_back(
            lMasked ? GetTextureId(InMask.Texture != nullptr ? *InMask.Texture : *m_Data->WhiteTexture) : 0u);

        m_Data->PassNormalIds.emplace_back(InLighting.NormalMap != nullptr ? GetTextureId(*InLighting.NormalMap) : 0u);

        ++m_Data->Stats.Quads;
    }

} // namespace Opaax
