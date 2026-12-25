#pragma once

#include "Core/OpaaxTypes.h"
#include "World/Systems/WorldSubsystem.h"

namespace Opaax
{
    class World;
    class UIWidget;
    class UIButton;
    struct InputActionValue;
}

namespace Sandbox
{
    /**
     * The pause menu: a "Menu" button on the HUD (GameAndUI: the game keeps its keys) and a dimmed modal
     * with Resume (UIOnly: the mapping is muted). The world keeps running underneath. The modal's content
     * is UI/PauseMenu.opaaxui; its buttons are found by name. The mouse, the arrows and a gamepad play it:
     * the asset's Navigation says which button is focused first and which one Back clicks.
     */
    class PauseMenuSubsystem final : public Opaax::WorldSubsystem
    {
        OPAAX_OBJECT(PauseMenuSubsystem, Opaax::WorldSubsystem)

    public:
        bool         ShouldCreate(const Opaax::World& InWorld) const override;
        Opaax::Int32 GetTickOrder() const override { return Opaax::WorldSubsystemOrder::Presentation; }

        bool Startup() override;

        /** The fade: Opacity moves toward 1 while open and 0 while closing; the panel hides at 0. */
        void Update(double InDeltaTime) override;

        void Shutdown() override;

        void Open();
        void Close();
        bool IsOpen() const noexcept { return m_bOpen; }

    private:
        void OnMenuToggle(const Opaax::InputActionValue& InValue);

        /** Main <-> PhysicsTest through a deferred level request. */
        void NextLevel();

    private:
        Opaax::UIButton* m_MenuButton = nullptr;   // owned by the canvas until Shutdown
        Opaax::UIWidget* m_Menu       = nullptr;   // the modal, hidden while closed
        Opaax::UIWidget* m_Screen     = nullptr;   // its content: what takes the focus; null if it did not load
        bool             m_bOpen      = false;
        Opaax::Uint32    m_Opens      = 0;
    };
}
