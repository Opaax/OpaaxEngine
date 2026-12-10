#include "Editor/Assets/Editors/ParticleSystemEditor.h"

#include <imgui.h>

#include "Application/Services/IEngine.h"
#include "Application/Services/IPaths.h"
#include "Core/Maths/Maths.h"
#include "Editor/Assets/AssetDocument.hpp"
#include "Editor/Assets/PropertyAssetEditor.h"
#include "Editor/EditorContext.h"
#include "Editor/UI/IEditorWidgets.h"
#include "Engine/FrameClock.h"
#include "Engine/Registries/EngineRegistries.h"
#include "Particles/ParticleSubsystem.h"
#include "Renderer/CameraView.h"
#include "World/World.h"

namespace Opaax::Editor
{
    ParticleSystemEditor::ParticleSystemEditor(EditorContext& InContext)
        : m_Context(InContext)
        , m_Preview(InContext, OPAAX_ID("Particle Preview"), PREVIEW_HEIGHT, [this](World&) { m_Playing = 0; })
    {
    }

    ParticleSystemEditor::~ParticleSystemEditor()
    {
        m_LiveEdit.Release(m_bUnsaved);
    }

    void ParticleSystemEditor::DrawContents(AssetDocument& InDocument)
    {
        const ParticleSystem* lSystem = Cast<ParticleSystem>(InDocument.GetAsset());
        if (lSystem == nullptr)
        {
            PropertyAssetEditor::DrawProperties(m_Context, InDocument);
            return;
        }

        if (!m_LiveEdit.IsBound())
        {
            m_AssetPath = m_Context.Paths.AbsoluteToAsset(InDocument.GetAbsPath());
            m_LiveEdit.Bind(m_Context.Resources, InDocument.GetAbsPath(), m_Context.Engine.GetRegistries().ObjectClasses());
        }

        DrawPreview(*lSystem);

        // The stack scrolls on its own: the effect stays in sight of the module being tuned.
        if (ImGui::BeginChild("Stack"))
        {
            PropertyAssetEditor::DrawProperties(m_Context, InDocument);
        }
        ImGui::EndChild();

        m_LiveEdit.Push(*lSystem);
        m_bUnsaved = InDocument.IsDirty();
    }

    void ParticleSystemEditor::DrawPreview(const ParticleSystem& InSystem)
    {
        IEditorWidgets& lWidgets = m_Context.Widgets;

        m_Preview.DrawImage();
        if (lWidgets.Button("Restart", 0.f, "Plays the effect from its start."))
        {
            m_bRestart = true;
        }
        lWidgets.SameLine();
        lWidgets.Checkbox("Paused", m_bPaused);
        lWidgets.SameLine();
        lWidgets.TextDisabled(OpaaxString::Format("{} particles", m_Count).CStr());
        lWidgets.DragFloat("View height", &m_ViewSize, 1, 2.f, 20.f, 10000.f);

        // A slider a parameter, from its default: what gameplay would give, tried here.
        TDynArray<TPair<OpaaxStringID, float>> lValues;
        for (const ParticleParameter& lParameter : InSystem.Parameters)
        {
            if (!lParameter.Name.IsValid()) { continue; }

            float lValue = lParameter.Default;
            for (const TPair<OpaaxStringID, float>& lKept : m_Parameters)
            {
                if (lKept.first == lParameter.Name) { lValue = lKept.second; }
            }

            const OpaaxString lLabel = OpaaxString::Format("{} (preview)", lParameter.Name.CStr());
            if (lWidgets.DragFloat(lLabel.CStr(), &lValue, 1, 0.02f, 0.f, 0.f) || lValue != lParameter.Default)
            {
                lValues.emplace_back(lParameter.Name, lValue);
            }
        }
        m_Parameters = Move(lValues);
        lWidgets.Separator();
    }

    void ParticleSystemEditor::OnPreRender()
    {
        World* const lWorld = m_AssetPath.IsEmpty() ? nullptr : m_Preview.Prepare();
        if (lWorld == nullptr)
        {
            return;
        }

        if (ParticleSubsystem* const lParticles = lWorld->GetSubsystems().GetSubsystem<ParticleSubsystem>())
        {
            if (m_bRestart)
            {
                lParticles->Clear();
                m_bRestart = false;
            }

            if (lParticles->GetPlaying().empty())
            {
                TAssetRef<ParticleSystem> lSystem;
                lSystem.Path = m_AssetPath;
                m_Playing    = lParticles->Spawn(lSystem, { 0.f, 0.f });
            }

            // Only this window steps its world, by the frame's time: a long frame does not make a leap.
            if (!m_bPaused)
            {
                for (const auto& [lName, lValue] : m_Parameters) { lParticles->SetParameter(m_Playing, lName, lValue); }

                const double lDelta = Maths::Min(m_Context.Engine.GetFrameClock().GetDelta(), 0.1);
                lWorld->AddStep(lDelta);
                lParticles->FixedUpdate(lDelta);
            }
            m_Count = lParticles->GetCount();
        }

        CameraView lView;
        lView.OrthoSize = 0.5f * m_ViewSize;
        m_Preview.Submit(lView);
    }

    nlohmann::json ParticleSystemEditor::DescribeView() const
    {
        return { { "particles", m_Count }, { "paused", m_bPaused }, { "viewHeight", m_ViewSize } };
    }
}
