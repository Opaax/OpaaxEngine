#pragma once

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxStringID.hpp"

namespace Opaax
{
    class IFramebuffer;
    class OffscreenRenderTarget;
    class World;
    struct CameraView;
}

namespace Opaax::Editor
{
    struct EditorContext;

    // =============================================================================
    // AssetPreview — the picture an asset's window shows: a world of its own (Edit mode), drawn into a
    //   framebuffer before the frame, as wide as the window. Nothing steps that world but its window.
    // =============================================================================
    class AssetPreview
    {
    public:
        /** @param InSetup Fills the world each time one is made (again, if it was destroyed elsewhere) */
        AssetPreview(EditorContext& InContext, OpaaxStringID InWorldName, Uint32 InHeight, TFunction<void(World&)> InSetup);
        ~AssetPreview();

        AssetPreview(const AssetPreview&)            = delete;
        AssetPreview& operator=(const AssetPreview&) = delete;

        /**
         * From OnPreRender: the world to change and Submit, made the first time.
         * @return Null while the window has not been drawn yet, or when it cannot be made
         */
        World* Prepare();

        /** Draws the world as InView sees it, this frame. After a Prepare that gave it. */
        void Submit(const CameraView& InView);

        /** From DrawContents: the picture, across the window. */
        void DrawImage();

        World*        GetWorld() const noexcept       { return m_World; }
        IFramebuffer* GetFramebuffer() const noexcept { return m_Framebuffer.get(); }

    private:
        /** The world is going (the editor is closing, or it was destroyed elsewhere). */
        void HandleWorldDestroyed(World* InWorld);

        EditorContext&                    m_Context;
        OpaaxStringID                     m_WorldName;
        TFunction<void(World&)>           m_Setup;
        World*                            m_World = nullptr;
        TUniquePtr<IFramebuffer>          m_Framebuffer;
        TUniquePtr<OffscreenRenderTarget> m_RenderTarget;
        Uint32                            m_Height      = 0;
        Uint32                            m_Width       = 0;   // the framebuffer's
        Uint32                            m_WantedWidth = 0;   // measured while drawing, applied before the next frame
    };
}
