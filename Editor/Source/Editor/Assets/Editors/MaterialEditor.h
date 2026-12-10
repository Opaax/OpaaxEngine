#pragma once

#include "Core/Maths/MathTypes.h"   // Vector2F
#include "Core/String/OpaaxString.hpp"
#include "Editor/Assets/AssetLiveEdit.h"
#include "Editor/Assets/AssetPreview.h"
#include "Editor/Assets/IAssetEditor.h"
#include "Renderer/Materials/SpriteShader.h"
#include "Resources/Asset/AssetHandle.h"
#include "World/Entity/Entity.h"

namespace Opaax
{
    class Material2D;
}

namespace Opaax::Editor
{
    struct EditorContext;

    // =============================================================================
    // MaterialEditor — a Material2D's window: a preview of the material on a square, then its
    //   properties, the shader's values shown under the names its `// @param` lines give them (the
    //   others hidden), the shader's refused lines, and the defaults a newly picked shader asks for
    //   (MaterialEditing). The edited values reach what is drawn as they change (AssetLiveEdit).
    //   The preview is a world of its own (Edit mode), drawn into a framebuffer before the frame.
    // =============================================================================
    class MaterialEditor final : public IAssetEditor
    {
    public:
        explicit MaterialEditor(EditorContext& InContext);

        /** Closing with unsaved values gives the loaded copy the file's back; the preview goes. */
        ~MaterialEditor() override;

        //~Begin IAssetEditor interface
        void DrawContents(AssetDocument& InDocument) override;
        void OnPreRender() override;
        IFramebuffer* GetPreview() const override { return m_Preview.GetFramebuffer(); }
        nlohmann::json DescribeView() const override;
        Vector2F GetDefaultSize() const override { return { 480.f, 600.f }; }
        //~End IAssetEditor interface

        // =============================================================================
        // Preview
        // =============================================================================
    public:
        /** The preview's height in pixels; it takes the window's width. */
        static constexpr Uint32 PREVIEW_HEIGHT = 200;

        /** The texture the preview square shows, until another is dropped on it. */
        static constexpr const char* DEFAULT_PREVIEW_TEXTURE = "/Engine/Textures/T_Square_256_White.png";

    private:
        /** The material's shader, loaded when its path changes; null when it names none or did not load. */
        const SpriteShader* ResolveShader(const Material2D& InMaterial);

        /** One line on the shader: none, not loaded, what it declares; then its refused lines. */
        void DrawShaderSummary(const Material2D& InMaterial, const SpriteShader* InShader);

        /** The preview image and its settings (texture, world time, lit). */
        void DrawPreview();

        EditorContext&                    m_Context;
        AssetPreview                      m_Preview;
        AssetLiveEdit                     m_LiveEdit;           // the edited values reach what is drawn
        bool                              m_bUnsaved = false;   // as of the last frame drawn

        TAssetHandle<SpriteShader>        m_Shader;
        OpaaxString                       m_ShaderPath;       // the path m_Shader was loaded from
        OpaaxString                       m_LastShaderPath;   // the Shader field last frame
        bool                              m_bSeenShaderField = false;

        /** The fields drawn last frame: {field, label}, in order (DescribeView). */
        TDynArray<TPair<OpaaxString, OpaaxString>> m_Shown;

        OpaaxString                       m_AssetPath;        // the material, as a sprite names it
        Entity                            m_PreviewSquare;
        Entity                            m_PreviewEnvironment;
        OpaaxString                       m_PreviewTexture{ DEFAULT_PREVIEW_TEXTURE };
        bool                              m_bWorldTimeRuns = true;
        bool                              m_bLit           = false;
    };
}
