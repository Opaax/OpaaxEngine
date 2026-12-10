#include "Editor/Assets/AssetPreview.h"

#include <imgui.h>

#include "Application/Services/IEngine.h"
#include "Core/Maths/Maths.h"
#include "Editor/EditorContext.h"
#include "Editor/ImguiLibrary/ImguiWidgets.h"
#include "Editor/UI/IEditorUIBackend.h"
#include "Renderer/CameraView.h"
#include "Renderer/RenderResources.h"
#include "Renderer/RenderTarget.hpp"        // OffscreenRenderTarget
#include "RHI/Framebuffer.h"
#include "World/World.h"
#include "World/WorldManager.h"

namespace Opaax::Editor
{
    AssetPreview::AssetPreview(EditorContext& InContext, const OpaaxStringID InWorldName, const Uint32 InHeight,
                               TFunction<void(World&)> InSetup)
        : m_Context(InContext), m_WorldName(InWorldName), m_Setup(Move(InSetup)), m_Height(InHeight)
    {
        m_Context.Worlds.OnWorldDestroyed.AddMember(this, &AssetPreview::HandleWorldDestroyed);
    }

    AssetPreview::~AssetPreview()
    {
        m_Context.Worlds.OnWorldDestroyed.RemoveAll(this);
        if (m_World != nullptr)
        {
            World* const lWorld = m_World;
            m_World = nullptr;
            m_Context.Worlds.DestroyWorld(lWorld);
        }

        m_RenderTarget.reset();
        m_Framebuffer.reset();
    }

    World* AssetPreview::Prepare()
    {
        if (m_WantedWidth == 0)
        {
            return nullptr;
        }

        if (m_World == nullptr)
        {
            m_World = m_Context.Worlds.CreateWorld(m_WorldName, EWorldMode::Edit);
            if (m_World == nullptr) { return nullptr; }

            m_Setup(*m_World);
        }

        if (m_Framebuffer == nullptr)
        {
            m_Framebuffer = RenderResources::CreateFramebuffer(m_Context.Engine.GetRenderer(),
                                                               FramebufferSpec{ m_WantedWidth, m_Height });
            if (m_Framebuffer == nullptr) { return nullptr; }

            m_RenderTarget = MakeUnique<OffscreenRenderTarget>(m_Framebuffer.get());
            m_Width        = m_WantedWidth;
        }
        else if (m_WantedWidth != m_Width)
        {
            m_Width = m_WantedWidth;
            m_Framebuffer->Resize(m_Width, m_Height);
        }

        return m_World;
    }

    void AssetPreview::Submit(const CameraView& InView)
    {
        m_Context.Engine.SubmitRenderView(*m_RenderTarget, InView, /*bInDrawOverlays*/ false, m_World);
    }

    void AssetPreview::DrawImage()
    {
        m_WantedWidth = static_cast<Uint32>(Maths::Max(ImGui::GetContentRegionAvail().x, 1.f));

        // Drawn at the framebuffer's size: it matches the room from the frame after a resize.
        const EditorImage lImage = m_Framebuffer != nullptr ? m_Context.UIBackend.GetViewportImage(*m_Framebuffer)
                                                            : EditorImage{};
        ImguiWidgets::Image(lImage, ImVec2(static_cast<float>(Maths::Max(m_Width, 1u)), static_cast<float>(m_Height)));
    }

    void AssetPreview::HandleWorldDestroyed(World* InWorld)
    {
        if (InWorld != nullptr && InWorld == m_World)
        {
            m_World = nullptr;
        }
    }
}
