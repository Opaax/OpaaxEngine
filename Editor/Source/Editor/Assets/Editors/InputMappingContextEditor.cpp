#include "Editor/Assets/Editors/InputMappingContextEditor.h"

#include <imgui.h>

#include "Application/Services/IEngine.h"
#include "Core/Algo/Algo.h"
#include "Core/String/CString.h"
#include "Core/String/OpaaxPathString.h"
#include "Editor/Assets/AssetDocument.hpp"
#include "Editor/Assets/Editors/InputMappingComposite.h"
#include "Editor/EditorContext.h"
#include "Editor/Properties/PropertyDrawers.h"
#include "Editor/UI/IEditorUIBackend.h"
#include "Editor/UI/IEditorWidgets.h"
#include "Input/Assets/InputMappingContextAsset.h"
#include "Input/InputKeyNames.h"

namespace Opaax::Editor
{
    namespace
    {
        constexpr const char* LISTEN_POPUP = "Press a key";

        const char* DeviceLabel(const EInputDevice InDevice) noexcept
        {
            return InDevice == EInputDevice::Gamepad ? "Gamepad" : "Keyboard & Mouse";
        }

        /** "Input/Jump.opaaxasset" -> "Jump". */
        OpaaxString ActionLabel(const OpaaxString& InPath)
        {
            return InPath.IsEmpty() ? OpaaxString("(no action)") : PathString::Stem(InPath).ToString();
        }

        /** "Negate, Swizzle"; empty without modifiers. */
        OpaaxString ModifiersText(const InputMappingEntry& InEntry)
        {
            OpaaxString lText;
            for (const InputModifierData& lModifier : InEntry.Modifiers)
            {
                lText += (lText.IsEmpty() ? "" : ", ") + OpaaxString(ToString(lModifier.Type));
            }
            return lText;
        }

        InputMappingEntry EntryOf(const OpaaxString& InAction, const EKeyCode InKey)
        {
            InputMappingEntry lEntry;
            lEntry.Action.Path = InAction;
            lEntry.Key         = InKey;
            return lEntry;
        }
    }

    void InputMappingContextEditor::DrawContents(AssetDocument& InDocument)
    {
        InputMappingContextAsset* lAsset = Cast<InputMappingContextAsset>(InDocument.GetAsset());
        if (lAsset == nullptr)
        {
            return;
        }

        // An undo can shorten the list under the selection.
        if (m_Selected >= static_cast<Int32>(lAsset->EntryCount()))
        {
            m_Selected = -1;
        }

        DrawHeader(*lAsset);
        ImGui::Separator();

        DrawMappingList(*lAsset);
        ImGui::Separator();

        DrawSelectedMapping(*lAsset);
        DrawListen(*lAsset);

        if (!m_ToAdd.empty())
        {
            // Consumed or not, as the action's first mapping is.
            const auto lFirst = Algo::FindIf(lAsset->Mappings, [this](const InputMappingEntry& InEntry)
            {
                return InEntry.Action.Path == m_ToAdd[0].Action.Path;
            });
            for (InputMappingEntry& lNew : m_ToAdd)
            {
                lNew.bConsume = lFirst == lAsset->Mappings.end() || lFirst->bConsume;
            }
            m_Selected = static_cast<Int32>(InsertMappings(lAsset->Mappings, m_ToAdd));
            m_ToAdd.clear();
        }
    }

    void InputMappingContextEditor::DrawHeader(InputMappingContextAsset& InAsset)
    {
        TupleApply([this, &InAsset](const auto&... lProperties)
                   {
                       ([&]
                        {
                            if (!CString::Equals(lProperties.Name, "Mappings"))
                            {
                                DrawProperty(m_Context.Widgets, lProperties, InAsset);
                            }
                        }(), ...);
                   },
                   InputMappingContextAsset::GetProperties());
    }

    void InputMappingContextEditor::DrawMappingList(InputMappingContextAsset& InAsset)
    {
        TDynArray<InputMappingEntry>& lMappings = InAsset.Mappings;

        if (ImGui::Button("Add"))
        {
            lMappings.emplace_back();
            m_Selected = static_cast<Int32>(lMappings.size()) - 1;
        }
        ImGui::SetItemTooltip("A mapping with no action yet: pick one below. To give an action another key, use its +.");

        ImGui::SameLine();
        ImGui::BeginDisabled(m_Selected < 0);

        if (ImGui::Button("Remove") && m_Selected >= 0)
        {
            lMappings.erase(lMappings.begin() + m_Selected);
            m_Selected = -1;
        }

        ImGui::SameLine();
        if (ImGui::Button("Up") && m_Selected >= 0)
        {
            m_Selected = static_cast<Int32>(MoveInGroup(lMappings, static_cast<Uint32>(m_Selected), true));
        }

        ImGui::SameLine();
        if (ImGui::Button("Down") && m_Selected >= 0)
        {
            m_Selected = static_cast<Int32>(MoveInGroup(lMappings, static_cast<Uint32>(m_Selected), false));
        }

        ImGui::EndDisabled();

        if (lMappings.empty())
        {
            ImGui::TextDisabled("No mappings yet: add one, then pick its action and key.");
            return;
        }

        for (const InputMappingGroup& lGroup : GroupMappings(lMappings))
        {
            ImGui::PushID(lGroup.Action.CStr());

            const bool bOpen = ImGui::CollapsingHeader(ActionLabel(lGroup.Action).CStr(), ImGuiTreeNodeFlags_DefaultOpen);
            if (!lGroup.Action.IsEmpty())
            {
                ImGui::SetItemTooltip("%s", lGroup.Action.CStr());
            }
            if (bOpen)
            {
                DrawDeviceKeys(InAsset, lGroup, EInputDevice::KeyboardMouse);
                DrawDeviceKeys(InAsset, lGroup, EInputDevice::Gamepad);
            }

            ImGui::PopID();
        }
    }

    void InputMappingContextEditor::DrawDeviceKeys(InputMappingContextAsset& InAsset, const InputMappingGroup& InGroup,
                                                   const EInputDevice InDevice)
    {
        ImGui::PushID(DeviceLabel(InDevice));
        ImGui::Indent();

        ImGui::AlignTextToFramePadding();
        ImGui::TextDisabled("%s", DeviceLabel(InDevice));

        // A key needs an action to drive: the mappings without one are completed below.
        if (!InGroup.Action.IsEmpty())
        {
            ImGui::SameLine();
            if (ImGui::SmallButton("+"))
            {
                ImGui::OpenPopup("##add");
            }
            ImGui::SetItemTooltip("Another key for this action.");
            DrawAddMenu(InGroup, InDevice);
        }

        ImGui::Indent();
        for (const Uint32 lIndex : InGroup.On(InDevice))
        {
            const InputMappingEntry& lEntry = InAsset.Mappings[lIndex];

            ImGui::PushID(static_cast<int>(lIndex));
            if (ImGui::Selectable(ToString(lEntry.Key), m_Selected == static_cast<Int32>(lIndex)))
            {
                m_Selected = static_cast<Int32>(lIndex);
            }

            const OpaaxString lModifiers = ModifiersText(lEntry);
            if (!lModifiers.IsEmpty())
            {
                ImGui::SameLine(ImGui::CalcTextSize("Gamepad_RightStick_Right").x + ImGui::GetCursorPosX());
                ImGui::TextDisabled("%s", lModifiers.CStr());
            }
            ImGui::PopID();
        }
        ImGui::Unindent();

        ImGui::Unindent();
        ImGui::PopID();
    }

    void InputMappingContextEditor::DrawAddMenu(const InputMappingGroup& InGroup, const EInputDevice InDevice)
    {
        ImGui::SetNextWindowSizeConstraints({ 0.f, 0.f }, { 1000.f, 360.f });
        if (!ImGui::BeginPopup("##add"))
        {
            return;
        }

        const bool bGamepad = InDevice == EInputDevice::Gamepad;
        if (ImGui::MenuItem("Listen..."))
        {
            BeginListen(bGamepad ? EKeyCode::Gamepad_FaceButton_Bottom : EKeyCode::Space, InGroup.Action, true);
        }
        ImGui::SetItemTooltip("Press the key or the button to add.");
        ImGui::Separator();

        // Four mappings with Negate and Swizzle make a direction: one click instead of four rows by hand.
        const auto lComposite = [this, &InGroup](const char* InLabel, const EKeyCode InUp, const EKeyCode InDown,
                                                 const EKeyCode InLeft, const EKeyCode InRight)
        {
            if (ImGui::MenuItem(InLabel))
            {
                m_ToAdd = MakeComposite2D(EntryOf(InGroup.Action, EKeyCode::None), InUp, InDown, InLeft, InRight);
            }
            ImGui::SetItemTooltip("Four mappings, one a direction, for an Axis2D action.");
        };
        if (bGamepad)
        {
            for (const EKeyCode lStick : { EKeyCode::Gamepad_Left2D, EKeyCode::Gamepad_Right2D })
            {
                if (ImGui::MenuItem(lStick == EKeyCode::Gamepad_Left2D ? "Left stick" : "Right stick"))
                {
                    m_ToAdd = { EntryOf(InGroup.Action, lStick) };
                }
                ImGui::SetItemTooltip("The whole stick in one mapping, for an Axis2D action.");
            }
            lComposite("D-pad", EKeyCode::Gamepad_DPad_Up, EKeyCode::Gamepad_DPad_Down, EKeyCode::Gamepad_DPad_Left,
                       EKeyCode::Gamepad_DPad_Right);
        }
        else
        {
            lComposite("WASD", EKeyCode::W, EKeyCode::S, EKeyCode::A, EKeyCode::D);
            lComposite("Arrows", EKeyCode::Up, EKeyCode::Down, EKeyCode::Left, EKeyCode::Right);
        }
        ImGui::Separator();

        for (const EKeyCode lKey : TEnumValues<EKeyCode>::Values)
        {
            if (IsKeyCodeBindable(lKey) && DeviceOf(lKey) == InDevice && ImGui::MenuItem(ToString(lKey)))
            {
                m_ToAdd = { EntryOf(InGroup.Action, lKey) };
            }
        }

        ImGui::EndPopup();
    }

    void InputMappingContextEditor::DrawSelectedMapping(InputMappingContextAsset& InAsset)
    {
        if (m_Selected < 0)
        {
            ImGui::TextDisabled("Select a mapping to edit it.");
            return;
        }

        InputMappingEntry& lEntry = InAsset.Mappings[static_cast<Uint32>(m_Selected)];

        ImGui::PushID(m_Selected);

        // The generic drawers, but the key's: its combo leaves out what AddContext would refuse.
        TupleApply([this, &lEntry](const auto&... lProperties)
                   {
                       ([&]
                        {
                            if (CString::Equals(lProperties.Name, "Key"))
                            {
                                DrawKeyCombo(lEntry.Key);
                                DrawPropertyNote(m_Context.Widgets, lProperties.Meta);
                            }
                            else
                            {
                                DrawProperty(m_Context.Widgets, lProperties, lEntry);
                            }
                        }(), ...);
                   },
                   InputMappingEntry::GetProperties());

        ImGui::PopID();
    }

    void InputMappingContextEditor::DrawKeyCombo(EKeyCode& InOutKey)
    {
        IEditorWidgets& lWidgets = m_Context.Widgets;

        if (lWidgets.BeginCombo("Key", ToString(InOutKey)))
        {
            for (const EKeyCode lCandidate : TEnumValues<EKeyCode>::Values)
            {
                // None and AnyKey: no key to bind. A mapping without a key takes one of any device.
                if (!IsKeyCodeBindable(lCandidate)
                    || (InOutKey != EKeyCode::None && DeviceOf(lCandidate) != DeviceOf(InOutKey)))
                {
                    continue;
                }

                const bool bSelected = lCandidate == InOutKey;
                if (lWidgets.Selectable(ToString(lCandidate), bSelected))
                {
                    InOutKey = lCandidate;
                }

                if (bSelected)
                {
                    lWidgets.SetDefaultFocus();
                }
            }

            lWidgets.EndCombo();
        }

        if (ImGui::Button("Listen..."))
        {
            BeginListen(InOutKey != EKeyCode::None ? TOptional<EKeyCode>(InOutKey) : TOptional<EKeyCode>(), {}, false);
        }
        ImGui::SetItemTooltip("Press the key to give this mapping: of the same device, and a stick for a stick.\n"
                              "Escape cancels, so it is picked from the list.");
    }

    // =============================================================================
    // Listening
    // =============================================================================
    void InputMappingContextEditor::BeginListen(const TOptional<EKeyCode> InLike, const OpaaxString& InAction,
                                                const bool bInNew)
    {
        // As the game reads the gamepad; what is held now (the click) is not the key.
        m_ListenInput.SetGamepadSettings(m_Context.Engine.GetInput().GetGamepadSettings());
        m_ListenInput.ResetState();
        m_Context.UIBackend.FeedInput(m_ListenInput);
        m_Capture.Begin(m_ListenInput, InLike);

        m_ListenAction = InAction;
        m_bListenNew   = bInNew;
        m_bOpenListen  = true;
    }

    void InputMappingContextEditor::DrawListen(InputMappingContextAsset& InAsset)
    {
        if (m_bOpenListen)
        {
            m_bOpenListen = false;
            ImGui::OpenPopup(LISTEN_POPUP);
        }

        // A modal: the key pressed reaches no other widget, and no shortcut of the editor.
        ImGui::SetNextWindowPos(ImGui::GetWindowViewport()->GetCenter(), ImGuiCond_Appearing, { 0.5f, 0.5f });
        if (!ImGui::BeginPopupModal(LISTEN_POPUP, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings))
        {
            m_Capture.Cancel();
            return;
        }

        const bool bRow = !m_bListenNew && m_Selected >= 0;
        const OpaaxString& lAction = bRow ? InAsset.Mappings[static_cast<Uint32>(m_Selected)].Action.Path : m_ListenAction;
        ImGui::Text("Press the key, or the button, for %s.", ActionLabel(lAction).CStr());
        ImGui::TextDisabled("Escape, or the gamepad's View / Share / -, cancels.");

        m_ListenInput.EndFrame();
        m_Context.UIBackend.FeedInput(m_ListenInput);

        const TOptional<EKeyCode> lTaken = m_Capture.Update(m_ListenInput);
        if (lTaken.has_value() || !m_Capture.IsWaiting())
        {
            const EKeyCode lKey = lTaken.has_value() ? *lTaken : EKeyCode::None;
            if (lKey != EKeyCode::None && m_bListenNew)
            {
                m_ToAdd = { EntryOf(m_ListenAction, lKey) };
            }
            else if (lKey != EKeyCode::None && bRow)
            {
                InAsset.Mappings[static_cast<Uint32>(m_Selected)].Key = lKey;
            }
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}
