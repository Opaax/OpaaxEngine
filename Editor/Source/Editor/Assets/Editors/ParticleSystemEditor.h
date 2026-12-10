#pragma once

#include "Core/String/OpaaxStringID.hpp"
#include "Editor/Assets/AssetLiveEdit.h"
#include "Editor/Assets/AssetPreview.h"
#include "Editor/Assets/IAssetEditor.h"

namespace Opaax
{
    class ParticleSystem;
}

namespace Opaax::Editor
{
    struct EditorContext;

    // =============================================================================
    // ParticleSystemEditor — a ParticleSystem's window: the effect playing, with a slider for each of its
    //   parameters, then its emitters and their stacks of modules. Edits show as they are made, here, in
    //   the viewport and in a game played in the editor (AssetLiveEdit). An effect that ends plays again.
    // =============================================================================
    class ParticleSystemEditor final : public IAssetEditor
    {
    public:
        explicit ParticleSystemEditor(EditorContext& InContext);

        /** Closing with unsaved values gives the loaded copy the file's back. */
        ~ParticleSystemEditor() override;

        //~Begin IAssetEditor interface
        void DrawContents(AssetDocument& InDocument) override;
        void OnPreRender() override;
        IFramebuffer* GetPreview() const override { return m_Preview.GetFramebuffer(); }
        nlohmann::json DescribeView() const override;
        Vector2F GetDefaultSize() const override { return { 520.f, 620.f }; }
        //~End IAssetEditor interface

        /** The preview's height in pixels; it takes the window's width. */
        static constexpr Uint32 PREVIEW_HEIGHT = 200;

    private:
        /** The preview, its buttons and the parameters' sliders. */
        void DrawPreview(const ParticleSystem& InSystem);

        EditorContext& m_Context;
        AssetPreview   m_Preview;
        AssetLiveEdit  m_LiveEdit;
        bool           m_bUnsaved = false;   // as of the last frame drawn

        OpaaxString    m_AssetPath;          // the system, as a component names it

        /** What the sliders say: for the preview only, never saved. */
        TDynArray<TPair<OpaaxStringID, float>> m_Parameters;

        Uint32 m_Playing  = 0;       // the effect in the preview world
        Uint32 m_Count    = 0;       // its particles, last frame
        float  m_ViewSize = 400.f;   // world units, top to bottom
        bool   m_bPaused  = false;
        bool   m_bRestart = false;
    };
}
