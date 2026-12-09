#include "Systems/HudSubsystem.h"

#include "Config/Config_Sandbox.h"

#include "Engine/Registries/AutoRegistration.h"

#include "Core/Maths/Maths.h"

#include <glm/geometric.hpp>   // glm::length

#include "Core/Log/Logger.h"
#include "Input/Mapping/InputMappingSubsystem.h"
#include "Input/Mapping/InputTypes.h"
#include "UI/UISubsystem.h"
#include "UI/UIBinding.h"
#include "UI/UICanvas.h"
#include "Movement/MoverComponent.h"
#include "World/Systems/WorldContext.h"
#include "World/World.h"

using namespace Opaax;

namespace Sandbox
{
    namespace
    {
        constexpr LogCategory LogHud{"Hud"};

        const OpaaxStringID kJumpAction = OPAAX_ID("Jump");

        /** The source name the authored tree's bindings read from. */
        const OpaaxStringID   kHudSource = OPAAX_ID("Hud");

        /** GroundMoveMode's default MaxSpeed: the bar is full at it. */
        constexpr float kFullSpeed = 400.f;
    }

    bool HudSubsystem::ShouldCreate(const World& InWorld) const
    {
        return InWorld.GetMode() == EWorldMode::Play;
    }

    bool HudSubsystem::Startup()
    {
        if (GetContext().UI == nullptr)
        {
            OPAAX_LOG(LogHud, Error, "HUD started with NO UI subsystem — this world has no game instance, nothing is drawn.");
            return true;
        }

        // Loads the tree, checks its height against the canvas, and adds it.
        const TAssetRef<UICanvasAsset>& lHud = GetSandboxConfig().HudCanvas;
        m_Root = GetContext().UI->MountAsset(lHud);
        if (m_Root == nullptr)
        {
            OPAAX_LOG(LogHud, Error, "HUD asset '{}' did not mount — no HUD is drawn (Configs/Sandbox.config, HudCanvas).",
                      lHud.Path.CStr());
            return true;
        }

        // The model is the one thing this owns that the tree reads (the asset decides which widget shows
        // which field). Removed by handle in Shutdown: during a level swap the next world's HUD has
        // already registered "Hud", so removing by name would remove its source.
        UICanvas& lCanvas = GetContext().UI->GetCanvas();
        m_Source = lCanvas.Bindings().Add(kHudSource, MakeBindingReader(m_Model));

        if (GetContext().Actions != nullptr)
        {
            GetContext().Actions->Bind(kJumpAction, EInputTrigger::Started, this, &HudSubsystem::OnJump);
        }

        OPAAX_LOG(LogHud, Info, "HUD up — source '{}' registered ({} sources on the canvas)",
                  kHudSource, lCanvas.Bindings().Count());
        return true;
    }

    void HudSubsystem::Update(double)
    {
        float lFastest = 0.f;
        GetContext().OwningWorld.Each<MoverComponent>([&lFastest](EntityID, const MoverComponent& InMover)
        {
            lFastest = Maths::Max(lFastest, glm::length(InMover.Velocity));
        });

        m_Model.Speed = Maths::Clamp(lFastest / kFullSpeed, 0.f, 1.f);
    }

    void HudSubsystem::Shutdown()
    {
        if (GetContext().Actions != nullptr)
        {
            GetContext().Actions->UnbindAll(this);
        }

        // The canvas outlives this world; the HUD and its source do not.
        if (GetContext().UI != nullptr)
        {
            GetContext().UI->GetCanvas().Bindings().Remove(m_Source);

            if (m_Root != nullptr)
            {
                GetContext().UI->GetCanvas().Root().RemoveChild(*m_Root);
            }
        }

        m_Root   = nullptr;
        m_Source = {};
    }

    void HudSubsystem::OnJump(const InputActionValue& /*InValue*/)
    {
        // Bindings outlive worlds: the outgoing world's HUD hears this too.
        if (!GetContext().OwningWorld.IsActive())
        {
            return;
        }

        ++m_Model.Jumps;
    }

    // The HUD: a jump counter and a speed bar under the GameInstance's canvas.
    OPAAX_REGISTER_OBJECT(HudSubsystem);
}
