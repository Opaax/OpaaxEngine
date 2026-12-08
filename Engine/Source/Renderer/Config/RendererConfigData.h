#pragma once

#include <nlohmann/json.hpp>

#include "Core/Color/LinearColor.h"
#include "Core/Color/LinearColorJson.h"
#include "Core/EngineAPI.h"
#include "Core/OpaaxTypes.h"
#include "Core/Reflection/OpaaxEnumJson.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Renderer/Post/SceneTargetPlan.h"
#include "RHI/RHIBackend.h"
#include "RHI/TextureSampling.h"

namespace Opaax
{
    // =============================================================================
    // RendererConfigData — <ProjectRoot>/Configs/Renderer.config.
    //   The backend and the batch limits (quads and textures per draw call: they only change the draw
    //   call count, never the picture) need a restart. The others apply live. Backend, bVSync and
    //   bInterpolation were in Engine.config: ConfigKeyMoves moves them here.
    // =============================================================================
    struct RendererConfigData
    {
        /** Requested backend. Unsupported backends (e.g. Vulkan without SDK) fall back, with a warning. */
        EBackend Backend = EBackend::OpenGL;

        /** Waits for the screen's refresh before showing a frame: no tearing, one frame a refresh. */
        bool bVSync = true;

        /** Interpolate fixed-step poses for display, so motion is smooth on fast screens. */
        bool bInterpolation = true;

        /**
         * Windows: shows the frames through a DXGI swapchain, as Direct3D games do, so screen captures
         * and overlays see them in full screen. Off: the OpenGL driver shows them itself.
         */
        bool bDxgiPresent = true;

        LinearColor ClearColor{0.0f, 0.0f, 0.0f, 1.0f};

        /** How the project's colour textures are read at other sizes than their own. Fonts are not concerned. */
        ETextureFilter TextureFilter = ETextureFilter::Pixel;

        /** Samples per pixel of the world's target: smooth edges on quads, tiles and shapes. */
        EMultisampling Multisampling = EMultisampling::Off;

        /** Smooths every edge of the finished world picture (FXAA), before the overlays and the UI. */
        bool bFXAA = false;

        /** The world's target against its view: 0.5 draws a quarter of the pixels, 2 four times as many. */
        float RenderScale = 1.f;

        Uint32 MaxQuadsPerBatch = 10000;
        Uint32 MaxTextureSlots  = 16;   // sampler array length in the sprite shader; 2 = white + one

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(RendererConfigData, Backend, bVSync, bInterpolation, bDxgiPresent,
                                                    ClearColor,
                                                    TextureFilter, Multisampling,
                                                    bFXAA, RenderScale, MaxQuadsPerBatch, MaxTextureSlots)

        OPAAX_PROPERTIES(RendererConfigData,
                         OPAAX_PROP(Backend).SetFlags(EPropertyFlags::NeedRestart),
                         OPAAX_PROP(bVSync).SetTooltip("Wait for the screen's refresh: no tearing.\n"
                                                       "Off in a run paced by --frame-pacing."),
                         OPAAX_PROP(bInterpolation)
                             .SetTooltip("Smooth motion between fixed steps.\n"
                                         "Display only — gameplay always reads the raw pose.\n"
                                         "Subtle at 60Hz with vsync, pronounced above it."),
                         OPAAX_PROP(bDxgiPresent)
                             .SetFlags(EPropertyFlags::NeedRestart)
                             .SetTooltip("Windows: shows the frames through a DXGI swapchain, as Direct3D games "
                                         "do. Screen captures (Win+Shift+S) then see the current frame and "
                                         "overlays (OBS) keep the cursor in borderless and full screen.\n"
                                         "Off: the OpenGL driver shows them, and on NVIDIA a window that covers "
                                         "the screen may skip the compositor. Falls back by itself when the "
                                         "driver cannot share its frames with Direct3D 11."),
                         OPAAX_PROP(ClearColor),
                         OPAAX_PROP(TextureFilter)
                             .SetTooltip("How sprites and UI images are read when drawn at another size than "
                                         "their pixels. Applies at once, to every texture.\n"
                                         "Nearest: hard pixels at any size. Sharp, but shimmers when drawn "
                                         "smaller or moved slowly.\n"
                                         "Pixel: hard pixels when enlarged, blended when reduced. For pixel "
                                         "art.\n"
                                         "Smooth: blended when enlarged, and reduced through smaller copies "
                                         "of the texture (mipmaps), so small art keeps its thin strokes and "
                                         "does not shimmer. For drawn or painted art. A sheet frame drawn "
                                         "much smaller can take colour from its neighbour unless frames sit "
                                         "on a grid of 8 or 16 texels, or have empty texels between them.\n"
                                         "Costs nothing per frame; the smaller copies take a third more "
                                         "video memory, whatever the choice. Text is not concerned."),
                         OPAAX_PROP(Multisampling)
                             .SetTooltip("Smooths the stair steps on the edges of shapes: a turned quad, a tile, "
                                         "a line, a solid sprite. Applies at once, to the world (not the UI).\n"
                                         "It does not smooth what is cut inside a texture: the edge of a sprite "
                                         "with a transparent border, a hollow quad, a mask. Nor an edge brighter "
                                         "than white in a lit world.\n"
                                         "Costs memory and fill: the world's target holds that many samples per "
                                         "pixel (X4: four times the pixels drawn into). A driver that gives fewer "
                                         "uses its most; renderer.info says how many are used."),
                         OPAAX_PROP(bFXAA)
                             .SetTooltip("Smooths the stair steps of every edge in the finished world picture "
                                         "(FXAA): also those multisampling cannot see, inside a texture, on a "
                                         "cut-out or a hollow quad, on an edge brighter than white. Applies at "
                                         "once, to the world: the editor's overlays and the UI are drawn after "
                                         "it and stay sharp.\n"
                                         "It blurs a little: fine lines and small text drawn in the world soften. "
                                         "Costs one full-screen pass and one more target of the view's size. "
                                         "Can be used with multisampling."),
                         OPAAX_PROP(RenderScale)
                             .SetRange(0.5f, 2.f)
                             .SetTooltip("Draws the world at this scale of the view, then fits it to the view. "
                                         "Applies at once, to the world: the overlays and the UI keep the "
                                         "view's own pixels.\n"
                                         "Below 1: fewer pixels, for a slow GPU; the world looks softer. At 0.5 "
                                         "the world, its shadows and its ambient occlusion cost a quarter.\n"
                                         "Above 1: smooths every edge, at a price: 2 draws four times the "
                                         "pixels. renderer.info answers the scene target's size."),
                         OPAAX_PROP(MaxQuadsPerBatch)
                             .SetRange(1.f, 65536.f)
                             .SetFlags(EPropertyFlags::NeedRestart)
                             .SetTooltip("How many quads fit in ONE draw call.\n"
                                         "Sizes a GPU buffer reserved at startup (416 bytes a quad), so this "
                                         "is reserved memory against draw calls: too small and the frame "
                                         "splits constantly, too large and a small scene reserves what it "
                                         "never draws.\n"
                                         "Splitting costs draw calls only — a pass is sorted whole before "
                                         "it is cut, so the picture never changes."),
                         OPAAX_PROP(MaxTextureSlots)
                             .SetRange(2.f, 16.f)
                             .SetFlags(EPropertyFlags::NeedRestart)
                             .SetTooltip("How many DISTINCT textures one draw call may sample.\n"
                                         "Not a free choice: the sprite shader declares sampler2D "
                                         "u_Textures[16] and 16 is OpenGL's guaranteed minimum, so this "
                                         "cannot go higher. The floor of 2 is the white texture plus one.\n"
                                         "Sprites sharing an atlas share a slot, which is what keeps a "
                                         "crowded frame in one draw call."))
    };
}
