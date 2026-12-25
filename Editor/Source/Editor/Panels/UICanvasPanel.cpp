#include "Editor/Panels/UICanvasPanel.h"

#include "Core/Maths/Maths.h"

#include <imgui.h>

#include "Application/OpaaxApplication.h"
#include "Application/Services/IEngine.h"
#include "Application/Services/IProjectManager.h"   // the reference height the game draws at
#include "Editor/Commands/EditorCommandRegistry.h"
#include "Editor/Commands/EditorNativeCommandsTags.hpp"
#include "Editor/EditorContext.h"
#include "Editor/Extensions/EditorExtensionRegistrar.h"
#include "Editor/ImguiLibrary/ImguiWidgets.h"
#include "Editor/Operation/UICanvasOperations.h"
#include "Editor/Properties/ObjectPropertyDrawer.h"
#include "Editor/UI/EditorInputPrompts.h"
#include "Editor/UI/IEditorGui.h"                 // IsKeyboardOwnedByUI
#include "Editor/UI/IEditorUIBackend.h"

#include "Engine/Registries/EngineRegistries.h"
#include "RHI/Framebuffer.h"
#include "Renderer/RenderTarget.hpp"             // OffscreenRenderTarget
#include "Object/ObjectClassRegistry.h"
#include "Renderer/RenderResources.h"
#include "UI/Modifiers/UITweenModifier.h"
#include "UI/UICanvasFile.h"
#include "UI/UIWidget.h"
#include "UI/Widgets/UIButton.h"
#include "UI/Widgets/UIImage.h"
#include "UI/Widgets/UIPanel.h"
#include "UI/Widgets/UIText.h"

using namespace Opaax;

namespace Opaax::Editor
{
    namespace
    {
        constexpr const char* DRAG_PAYLOAD = "OPAAX_UI_WIDGET";

        /** Distance from the selection's edge that counts as a grip, in image pixels. */
        constexpr float GRIP_PX = 6.f;

        /** The registered classes, the widget classes among them. */
        const ObjectClassRegistry& Classes()
        {
            return OpaaxApplication::GetAppService<IEngine>().GetRegistries().ObjectClasses();
        }

        ImGuiMouseCursor CursorFor(const ERectEdge InEdge) noexcept
        {
            switch (InEdge)
            {
                case ERectEdge::Left:        case ERectEdge::Right:       return ImGuiMouseCursor_ResizeEW;
                case ERectEdge::Top:         case ERectEdge::Bottom:      return ImGuiMouseCursor_ResizeNS;
                case ERectEdge::TopLeft:     case ERectEdge::BottomRight: return ImGuiMouseCursor_ResizeNWSE;
                case ERectEdge::TopRight:    case ERectEdge::BottomLeft:  return ImGuiMouseCursor_ResizeNESW;
                default:                                                  return ImGuiMouseCursor_Arrow;
            }
        }
    }

    UICanvasPanel::UICanvasPanel(EditorContext& InContext)
        : m_Context(InContext)
    {
    }

    UICanvasPanel::~UICanvasPanel() = default;

    // =============================================================================
    // Frame
    // =============================================================================

    void UICanvasPanel::OnPreRender()
    {
        if (!m_Context.UICanvasDocument.IsOpen()) { return; }

        // The panel's close button closes the canvas too, so its file is free; kept open if the user says no.
        if (!m_Context.Panels.IsVisible(PanelID()))
        {
            if (!UICanvasOps::Close(m_Context))
            {
                m_Context.Panels.SetVisible(PanelID(), true);
            }
            return;
        }

        if (m_Framebuffer == nullptr)
        {
            m_Framebuffer = RenderResources::CreateFramebuffer(m_Context.Engine.GetRenderer(),
                                                               FramebufferSpec{ m_Size.x, m_Size.y });
            if (m_Framebuffer == nullptr) { return; }

            m_RenderTarget = MakeUnique<OffscreenRenderTarget>(m_Framebuffer.get());
        }

        // Deferred resize: measured during the draw, applied before the next frame's pass.
        if (m_PendingSize.x > 0 && m_PendingSize.y > 0
            && (m_PendingSize.x != m_Size.x || m_PendingSize.y != m_Size.y))
        {
            m_Size = m_PendingSize;
            m_Framebuffer->Resize(m_Size.x, m_Size.y);
        }

        UICanvas& lCanvas = m_Context.UICanvasDocument.GetCanvas();

        // Playing: animated on the editor's frame time, as the game's UI is on its own.
        if (m_Context.UICanvasDocument.IsPreviewPlaying())
        {
            lCanvas.Tick(Maths::Min(ImGui::GetIO().DeltaTime, 0.1f));
        }

        // The canvas lays out at the chosen aspect (as the game shows it); the view decides what the
        // image shows.
        const Vector2u32 lLayout = PreviewLayoutSize(m_Aspect, m_Size.x, m_Size.y);
        lCanvas.SetTargetSize(lLayout.x, lLayout.y);

        // The view starts at 1:1 once a size exists (and again for each opened document); the gestures
        // measured during the draw are applied here, outside the ImGui pass.
        if (m_ViewedPath != m_Context.UICanvasDocument.AbsPath())
        {
            m_ViewedPath  = m_Context.UICanvasDocument.AbsPath();
            m_bViewSeeded = false;
        }

        if (!m_bViewSeeded && m_Size.x > 1 && m_Size.y > 1)
        {
            ResetView();
            m_bViewSeeded = true;
        }

        if (m_bFitPending)
        {
            FitView();
            m_bFitPending = false;
        }

        m_ViewGesture.Spend(m_View, PreviewPx());

        // Into this panel's own target (the game's canvases stay out of it, and it stays out of the
        // world), with its own view (zoom) so the layout target is not changed.
        const CameraView lView = PreviewView();
        m_Context.Engine.SubmitUICanvas(lCanvas, m_RenderTarget.get(), &lView);
    }

    void UICanvasPanel::DrawContents()
    {
        if (!m_Context.UICanvasDocument.IsOpen())
        {
            ImGui::TextDisabled("No UI canvas open.");
            ImGui::TextDisabled("Double-click a .opaaxui in the Resource Browser, or File > New UI...");
            return;
        }

        DrawHeader();
        HandleShortcuts();
        ImGui::Separator();

        ImGui::BeginChild("UITree", ImVec2(m_TreeWidth, 0.f), ImGuiChildFlags_ResizeX);
        DrawTree();
        ImGui::Separator();
        DrawInspector();
        ImGui::EndChild();

        ImGui::SameLine();

        // NoScrollWithMouse: the wheel zooms.
        ImGui::BeginChild("UIPreview", ImVec2(0.f, 0.f), ImGuiChildFlags_None, ImGuiWindowFlags_NoScrollWithMouse);
        DrawPreview();
        ImGui::EndChild();
    }

    void UICanvasPanel::DrawHeader()
    {
        const OpaaxString lName  = m_Context.UICanvasDocument.FileName();
        const bool        bDirty = m_Context.UICanvasDocument.IsDirty();

        ImGui::Text("%s%s", lName.CStr(), bDirty ? " *" : "");

        const UIWidget* const lRoot = m_Context.UICanvasDocument.FileRoot();
        ImGui::SameLine();
        ImGui::TextDisabled("(%llu widgets)",
                            static_cast<unsigned long long>(lRoot != nullptr ? UICanvasFile::CountWidgets(*lRoot) : 0));

        const float lButtons = ImGui::CalcTextSize("Save").x + ImGui::CalcTextSize("Close").x
                             + ImGui::GetStyle().FramePadding.x * 4.f + ImGui::GetStyle().ItemSpacing.x;
        ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - lButtons);

        ImGui::BeginDisabled(!bDirty);
        if (ImGui::SmallButton("Save"))
        {
            m_Context.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_SAVE_UI, m_Context);
        }
        ImGui::EndDisabled();

        ImGui::SameLine();
        if (ImGui::SmallButton("Close"))
        {
            m_Context.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_CLOSE_UI, m_Context);
        }
        ImGui::SetItemTooltip("Closes the canvas (asks first when it has unsaved changes): its file is free again.");
    }

    void UICanvasPanel::HandleShortcuts()
    {
        // This window's shortcut route: only while this panel is focused, never while typing a name.
        if (m_Context.Gui.IsKeyboardOwnedByUI()) { return; }

        // Ctrl+C / X / V / D are the editor's chords, routed here by this panel's PanelDesc.
        const TOptional<UIWidgetPath> lSelected = m_Context.UICanvasDocument.Selection();
        if (!lSelected.has_value()) { return; }

        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_UpArrow))   { UICanvasOps::MoveWidget(m_Context, *lSelected, -1); }
        if (ImGui::Shortcut(ImGuiMod_Ctrl | ImGuiKey_DownArrow)) { UICanvasOps::MoveWidget(m_Context, *lSelected, +1); }
    }

    // =============================================================================
    // The tree
    // =============================================================================

    void UICanvasPanel::DrawTree()
    {
        DrawAddMenu();

        ImGui::SameLine();

        // Delete takes any widget (the root empties the canvas); the others never the root, which has no siblings.
        const TOptional<UIWidgetPath> lSelected = m_Context.UICanvasDocument.Selection();
        const UIWidgetPath            lTarget   = lSelected.value_or(UIWidgetPath{});
        const bool                    bCanMove  = lSelected.has_value() && UIAuthoredTree::CanMove(lTarget);

        ImGui::BeginDisabled(!lSelected.has_value() || m_Context.UICanvasDocument.SelectedWidget() == nullptr);
        if (ImGui::Button("Delete"))
        {
            UICanvasOps::RemoveWidget(m_Context, lTarget);
        }
        ImGui::EndDisabled();

        ImGui::BeginDisabled(!bCanMove);
        ImGui::SameLine();
        if (ImGui::Button("Duplicate"))
        {
            if (const TOptional<UIWidgetPath> lPath = UICanvasOps::DuplicateWidget(m_Context, lTarget); lPath.has_value())
            {
                m_Context.UICanvasDocument.Select(lPath);
            }
        }

        // Sibling order is draw order, and screen order under a layout container.
        ImGui::SameLine();
        if (ImGui::ArrowButton("MoveUp", ImGuiDir_Up))     { UICanvasOps::MoveWidget(m_Context, lTarget, -1); }
        ImGui::SameLine();
        if (ImGui::ArrowButton("MoveDown", ImGuiDir_Down)) { UICanvasOps::MoveWidget(m_Context, lTarget, +1); }
        ImGui::EndDisabled();

        ImGui::Separator();

        if (ImGui::BeginChild("UITreeNodes", ImVec2(0.f, ImGui::GetContentRegionAvail().y * 0.5f)))
        {
            // The file's root is the top node, a widget like the others (a drop on it moves under it).
            if (UIWidget* const lRoot = m_Context.UICanvasDocument.FileRoot())
            {
                DrawNode(*lRoot, UIWidgetPath{});
            }
            else
            {
                ImGui::TextDisabled("Empty canvas: Add makes its root.");
            }

            // A click on bare space selects nothing: the inspector shows the canvas's own field.
            if (ImGui::IsWindowHovered() && ImGui::IsMouseClicked(ImGuiMouseButton_Left) && !ImGui::IsAnyItemHovered())
            {
                m_Context.UICanvasDocument.ClearSelection();
            }
        }
        ImGui::EndChild();
    }

    void UICanvasPanel::DrawNode(UIWidget& InWidget, const UIWidgetPath& InPath)
    {
        ImGui::PushID(static_cast<int>(reinterpret_cast<UintPtr>(&InWidget)));

        const bool lLeaf     = InWidget.GetChildren().empty();
        const bool lSelected = m_Context.UICanvasDocument.IsSelected(InPath);

        ImGuiTreeNodeFlags lFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_DefaultOpen
                                  | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (lLeaf)     { lFlags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen; }
        if (lSelected) { lFlags |= ImGuiTreeNodeFlags_Selected; }

        const OpaaxStringID lClassName = InWidget.GetClass().GetName();
        const OpaaxString   lLabel     = InWidget.Name.IsEmpty() ? lClassName.ToString() : InWidget.Name;

        const bool lOpen = ImGui::TreeNodeEx(lLabel.CStr(), lFlags, "%s  (%s)", lLabel.CStr(), lClassName.CStr());

        if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
        {
            m_Context.UICanvasDocument.Select(InPath);
        }

        // Drag to reparent (not the root). The path is stored at the source; the payload carries nothing.
        if (UIAuthoredTree::CanMove(InPath) && ImGui::BeginDragDropSource())
        {
            m_DragPath = InPath;
            ImGui::SetDragDropPayload(DRAG_PAYLOAD, nullptr, 0);
            ImGui::TextUnformatted(lLabel.CStr());
            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginDragDropTarget())
        {
            if (ImGui::AcceptDragDropPayload(DRAG_PAYLOAD) != nullptr)
            {
                UICanvasOps::ReparentWidget(m_Context, m_DragPath, InPath);
            }
            ImGui::EndDragDropTarget();
        }

        if (lOpen && !lLeaf)
        {
            for (Uint32 lIndex = 0; lIndex < InWidget.GetChildren().size(); ++lIndex)
            {
                UIWidgetPath lChildPath = InPath;
                lChildPath.emplace_back(lIndex);

                DrawNode(*InWidget.GetChildren()[lIndex], lChildPath);
            }

            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    void UICanvasPanel::DrawAddMenu()
    {
        if (!ImGui::Button("Add")) { /* the popup is opened below */ }

        if (ImGui::IsItemClicked()) { ImGui::OpenPopup("UIAddWidget"); }

        if (ImGui::BeginPopup("UIAddWidget"))
        {
            // Every registered widget class (a game's show up too).
            for (const ObjectClass* lClass : Classes().GetClassesOf(UIWidget::StaticClass(), /*bInConcreteOnly*/true))
            {
                const OpaaxStringID lName = lClass->GetName();
                if (ImGui::Selectable(lName.CStr()))
                {
                    // Under the selection if any, else under the root.
                    const TOptional<UIWidgetPath> lPath = UICanvasOps::AddWidget(
                        m_Context, lName, m_Context.UICanvasDocument.Selection().value_or(UIWidgetPath{}));
                    if (lPath.has_value())
                    {
                        m_Context.UICanvasDocument.Select(lPath);
                    }
                }
            }

            ImGui::EndPopup();
        }
    }

    // =============================================================================
    // The inspector
    // =============================================================================

    void UICanvasPanel::DrawInspector()
    {
        UICanvas&       lCanvas = m_Context.UICanvasDocument.GetCanvas();
        UIWidget* const lWidget = m_Context.UICanvasDocument.SelectedWidget();

        // The undo gesture covers the fields below only. IsAnyItemActive is frame-global, so it is
        // sampled before the fields (a verb button pressed this frame must not open a phantom edit).
        bool lActiveBefore = ImGui::IsAnyItemActive();

        if (lWidget == nullptr)
        {
            // Nothing selected: the canvas's own field, under the same gesture.
            ImGui::TextDisabled("Canvas");

            float lHeight = lCanvas.GetReferenceHeight();
            ImGui::SetNextItemWidth(120.f);
            if (ImGui::DragFloat("Reference height", &lHeight, 1.f, 16.f, 8192.f, "%.0f"))
            {
                lCanvas.SetReferenceHeight(lHeight);
            }

            // The game draws every asset at the project's height; warn here when this one differs.
            const float lProjectHeight = OpaaxApplication::GetAppService<IProjectManager>().UIReferenceHeight();
            ImGui::SameLine();
            ImGui::TextDisabled("(project: %.0f)", lProjectHeight);
            if (lHeight != lProjectHeight)
            {
                ImGui::TextColored(ImVec4(1.f, 0.7f, 0.2f, 1.f),
                                   "Authored at %.0f, the game draws at %.0f - it will not look like this preview.",
                                   lHeight, lProjectHeight);
            }
        }
        else
        {
            ImGui::TextDisabled("%s", lWidget->GetClass().GetName().CStr());

            // The resolved rect, read-only: what the anchors produced.
            const Bounds2D& lBounds = lWidget->GetBounds();
            ImGui::TextDisabled("resolved  min (%.0f, %.0f)  size %.0f x %.0f%s",
                                lBounds.Min().x, lBounds.Min().y, lBounds.Size().x, lBounds.Size().y,
                                lWidget->GetParent() != nullptr && lWidget->GetParent()->ArrangesChildren()
                                    ? "  (placed by parent)" : "");

            // The anchor preset, above the Rect it writes. Not shown under a container (it places the child).
            const bool lArranged = lWidget->GetParent() != nullptr && lWidget->GetParent()->ArrangesChildren();
            ImGui::BeginDisabled(lArranged);
            if (ImGui::Button("Anchors...")) { ImGui::OpenPopup("UIAnchorPresets"); }
            ImGui::EndDisabled();

            if (ImGui::BeginPopup("UIAnchorPresets"))
            {
                DrawAnchorPresets(*lWidget);
                ImGui::EndPopup();
            }

            // The preset has its own undo step; re-sampled so its press does not open the gesture.
            lActiveBefore = ImGui::IsAnyItemActive();

            // Its class's properties: the base fields every widget has (Name, Rect, visibility), then its own.
            DrawObjectProperties(m_Context.Widgets, *lWidget);

            DrawModifiers(*lWidget);
        }

        // One undo step per gesture: opens on the first active frame of these fields, closes when
        // nothing is active. The step carries the whole tree.
        const bool lActive = ImGui::IsAnyItemActive();

        if (lActive && !lActiveBefore && !m_bWasItemActive && !m_bGestureOpen)
        {
            m_GestureBefore = UICanvasOps::Snapshot(m_Context);
            m_bGestureOpen  = true;
        }

        // What the drawer wrote reaches the widget as an edit (its state, its art) while a field is
        // edited, and once more as the gesture ends: a checkbox (bIsEnabled) flips on its release.
        if (lWidget != nullptr && m_bGestureOpen)
        {
            lWidget->PostEditChange();
        }

        if (!lActive && m_bWasItemActive && m_bGestureOpen)
        {
            UICanvasOps::CommitEdit(m_Context, m_GestureBefore, lWidget != nullptr ? "Edit Widget" : "Edit Canvas");
            m_bGestureOpen = false;
        }

        m_bWasItemActive = lActive;

        // The widget may have changed under the drawer: re-layout (its poses too).
        if (lWidget != nullptr)
        {
            lWidget->InvalidateLayout();
        }

        // After the gesture: a verb's step is its own, never folded into a field edit.
        RunPendingModifierVerb();
    }

    void UICanvasPanel::DrawModifiers(UIWidget& InWidget)
    {
        using EKind = PendingModifierVerb::EKind;

        ImGui::Spacing();
        ImGui::SeparatorText("Modifiers");

        const TDynArray<TStrongObjectPtr<UIModifier>>& lModifiers = InWidget.GetModifiers();
        if (lModifiers.empty())
        {
            ImGui::TextDisabled("None. A modifier animates, poses or decorates this widget.");
        }

        for (Uint32 lIndex = 0; lIndex < lModifiers.size(); ++lIndex)
        {
            UIModifier& lModifier = *lModifiers[lIndex];
            ImGui::PushID(static_cast<int>(lIndex));

            // The header: its class, its name when it has one, dimmed when off.
            const OpaaxString lTitle = lModifier.Name.IsValid()
                                           ? OpaaxString::Format("{}  \"{}\"", lModifier.GetClass().GetName().CStr(),
                                                                 lModifier.Name.CStr())
                                           : OpaaxString(lModifier.GetClass().GetName().CStr());

            if (!lModifier.bEnabled) { ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled)); }
            const bool bOpen = ImGui::CollapsingHeader(lTitle.CStr(), ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_AllowOverlap);
            if (!lModifier.bEnabled) { ImGui::PopStyleColor(); }

            // The verbs, at the header's right end.
            const float lButtons = ImGui::GetFrameHeight() * 3.f + ImGui::GetStyle().ItemSpacing.x * 2.f;
            ImGui::SameLine(ImGui::GetContentRegionMax().x - lButtons);
            ImGui::BeginDisabled(lIndex == 0);
            if (ImGui::ArrowButton("##Up", ImGuiDir_Up)) { m_PendingModifierVerb = { EKind::MoveUp, lIndex, {} }; }
            ImGui::EndDisabled();
            ImGui::SameLine();
            ImGui::BeginDisabled(lIndex + 1 >= lModifiers.size());
            if (ImGui::ArrowButton("##Down", ImGuiDir_Down)) { m_PendingModifierVerb = { EKind::MoveDown, lIndex, {} }; }
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ImGui::Button("X", ImVec2(ImGui::GetFrameHeight(), 0.f))) { m_PendingModifierVerb = { EKind::Remove, lIndex, {} }; }
            if (ImGui::IsItemHovered()) { ImGui::SetTooltip("Remove this modifier"); }

            if (bOpen && lModifier.IsA<UITweenModifier>())
            {
                if (ImGui::SmallButton("Play tween")) { m_PendingModifierVerb = { EKind::PlayTween, lIndex, {} }; }
                if (ImGui::IsItemHovered()) { ImGui::SetTooltip("Plays it in the preview (which starts playing)."); }
            }

            if (bOpen)
            {
                ImGui::Indent();
                DrawObjectProperties(m_Context.Widgets, lModifier);
                ImGui::Unindent();
            }

            ImGui::PopID();
        }

        if (ImGui::Button("Add Modifier")) { ImGui::OpenPopup("UIAddModifier"); }

        if (ImGui::BeginPopup("UIAddModifier"))
        {
            // Every registered modifier class (a game's show up too).
            for (const ObjectClass* lClass : Classes().GetClassesOf(UIModifier::StaticClass(), /*bInConcreteOnly*/true))
            {
                if (ImGui::Selectable(lClass->GetName().CStr()))
                {
                    m_PendingModifierVerb = { EKind::Add, 0, lClass->GetName() };
                }
            }
            ImGui::EndPopup();
        }
    }

    void UICanvasPanel::RunPendingModifierVerb()
    {
        using EKind = PendingModifierVerb::EKind;

        const PendingModifierVerb lVerb = m_PendingModifierVerb;
        m_PendingModifierVerb = {};

        if (lVerb.Kind == EKind::None || !m_Context.UICanvasDocument.HasSelection()) { return; }

        const UIWidgetPath lPath = *m_Context.UICanvasDocument.Selection();
        switch (lVerb.Kind)
        {
        case EKind::Add:      UICanvasOps::AddModifier(m_Context, lPath, lVerb.Type);           break;
        case EKind::Remove:   UICanvasOps::RemoveModifier(m_Context, lPath, lVerb.Index);       break;
        case EKind::MoveUp:   UICanvasOps::MoveModifier(m_Context, lPath, lVerb.Index, -1);     break;
        case EKind::MoveDown: UICanvasOps::MoveModifier(m_Context, lPath, lVerb.Index, 1);      break;
        case EKind::PlayTween:
        {
            // Not an edit: no undo step. The preview plays so the tween is ticked.
            UIWidget* const lWidget = m_Context.UICanvasDocument.Resolve(lPath);
            if (lWidget != nullptr && lVerb.Index < lWidget->GetModifiers().size())
            {
                if (auto* lTween = Cast<UITweenModifier>(lWidget->GetModifiers()[lVerb.Index].Get()))
                {
                    m_Context.UICanvasDocument.SetPreviewPlaying(true);
                    lTween->Play();
                }
            }
            break;
        }
        case EKind::None:     break;
        }
    }

    void UICanvasPanel::DrawAnchorPresets(UIWidget& InWidget)
    {
        static constexpr const char* kColumns[4] = { "Left", "Center", "Right", "Stretch" };
        static constexpr const char* kRows[4]    = { "Top", "Middle", "Bottom", "Stretch" };

        const UIAnchorPreset lCurrent = CurrentAnchorPreset(InWidget.Rect);

        ImGui::TextDisabled("The widget stays where it is; only what it does on a resize changes.");

        if (!ImGui::BeginTable("UIAnchorGrid", 5, ImGuiTableFlags_SizingFixedFit))
        {
            return;
        }

        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        for (const char* lColumn : kColumns)
        {
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", lColumn);
        }

        for (Uint8 lY = 0; lY < 4; ++lY)
        {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextDisabled("%s", kRows[lY]);

            for (Uint8 lX = 0; lX < 4; ++lX)
            {
                ImGui::TableNextColumn();
                ImGui::PushID(lY * 4 + lX);

                const bool lIsCurrent = lCurrent.bKnown
                                     && lCurrent.X == static_cast<EUIAnchorX>(lX)
                                     && lCurrent.Y == static_cast<EUIAnchorY>(lY);

                if (ImGui::Button(lIsCurrent ? "[*]" : " . ", ImVec2(36.f, 0.f)))
                {
                    const OpaaxString lBefore = UICanvasOps::Snapshot(m_Context);

                    ApplyAnchorPreset(InWidget.Rect, static_cast<EUIAnchorX>(lX), static_cast<EUIAnchorY>(lY),
                                      InWidget.GetBounds(), InWidget.GetParent()->GetBounds());
                    InWidget.InvalidateLayout();

                    UICanvasOps::CommitEdit(m_Context, lBefore, "Anchor Preset");
                    ImGui::CloseCurrentPopup();
                }

                ImGui::PopID();
            }
        }

        ImGui::EndTable();
    }

    // =============================================================================
    // The preview
    // =============================================================================

    void UICanvasPanel::DrawPreview()
    {
        DrawPreviewToolbar();

        const ImVec2 lAvail = ImGui::GetContentRegionAvail();

        if (lAvail.x < 1.f || lAvail.y < 1.f) { return; }

        // The framebuffer is sized to the region, so the image is drawn 1:1.
        m_PendingSize = { static_cast<Uint32>(lAvail.x), static_cast<Uint32>(lAvail.y) };

        const EditorImage lImage = m_Framebuffer != nullptr
                                       ? m_Context.UIBackend.GetViewportImage(*m_Framebuffer)
                                       : EditorImage{};

        // Drawn at the framebuffer's size (it matches the region from the frame after a resize).
        const Vector2F lSizePx = PreviewPx();
        ImguiWidgets::Image(lImage, ImVec2(lSizePx.x, lSizePx.y));

        // The image is the last item, so its rect and hover can be read here.
        const ImVec2   lItemMin = ImGui::GetItemRectMin();
        const Vector2F lOrigin{ lItemMin.x, lItemMin.y };
        const bool     lHovered = ImGui::IsItemHovered();

        // View gestures (middle-drag, wheel) next to the designer's left button.
        m_ViewGesture.Measure(lHovered, lOrigin, lSizePx);

        // F frames the canvas (this window only, never from a name field).
        if (lHovered && !m_Context.Gui.IsKeyboardOwnedByUI() && ImGui::Shortcut(ImGuiKey_F))
        {
            m_bFitPending = true;
        }

        if (m_Context.UICanvasDocument.IsPreviewPlaying())
        {
            RoutePreviewPointer(lHovered, lOrigin);
            return;   // no selection, drag or outline while it plays
        }

        MeasurePreviewGesture(lHovered, lOrigin);
        DrawPreviewOverlay(lOrigin);
    }

    void UICanvasPanel::RoutePreviewPointer(const bool bInHovered, const Vector2F& InOrigin)
    {
        UICanvas&      lCanvas = m_Context.UICanvasDocument.GetCanvas();
        const ImGuiIO& lIO     = ImGui::GetIO();
        const Vector2F lAt     = PreviewToCanvas({ lIO.MousePos.x - InOrigin.x, lIO.MousePos.y - InOrigin.y });

        const auto lRoute = [&lCanvas, &lAt](const EUIPointerEventType InType, const EUIPointerButton InButton)
        {
            lCanvas.RoutePointer(UIPointerEvent{ InType, lAt, InButton });
        };

        if (bInHovered)
        {
            // Routed when the mouse enters, moves or clicks: a still mouse leaves a scripted hover
            // (ui.preview.hover) where it is, wherever the cursor happens to sit.
            const bool bMoved = !m_bPointerInPreview || lIO.MouseDelta.x != 0.f || lIO.MouseDelta.y != 0.f;
            const bool bClick = ImGui::IsMouseClicked(ImGuiMouseButton_Left);
            if (bMoved || bClick) { lRoute(EUIPointerEventType::Move, EUIPointerButton::None); }
            if (bClick)           { lRoute(EUIPointerEventType::Down, EUIPointerButton::Primary); }
            m_bPointerInPreview = true;
        }

        // A release anywhere ends a press made over the image.
        if (m_bPointerInPreview && ImGui::IsMouseReleased(ImGuiMouseButton_Left))
        {
            lRoute(EUIPointerEventType::Up, EUIPointerButton::Primary);
        }

        if (!bInHovered && m_bPointerInPreview)
        {
            lCanvas.ClearPointer();
            m_bPointerInPreview = false;
        }
    }

    void UICanvasPanel::DrawPreviewDevice()
    {
        EditorInputPrompts& lPrompts = m_Context.InputPrompts;

        ImGui::SetNextItemWidth(120.f);
        if (ImGui::BeginCombo("##UIPreviewDevice", ToString(lPrompts.GetDevice())))
        {
            for (const EUIPreviewDevice lDevice : TEnumValues<EUIPreviewDevice>::Values)
            {
                if (ImGui::Selectable(ToString(lDevice), lDevice == lPrompts.GetDevice()))
                {
                    lPrompts.SetDevice(lDevice);
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip("The device the prompts are for: the keys an input text and an action icon show.\n"
                              "Every mapping context of the project is read. Nothing saved changes.");
        }
    }

    void UICanvasPanel::DrawPreviewToolbar()
    {
        EditorUICanvasDocument& lDoc     = m_Context.UICanvasDocument;
        const bool              bPlaying = lDoc.IsPreviewPlaying();

        if (bPlaying) { ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.5f, 0.25f, 1.f)); }
        if (ImGui::SmallButton(bPlaying ? "Stop" : "Play"))
        {
            lDoc.SetPreviewPlaying(!bPlaying);
            m_bPointerInPreview = false;
        }
        if (bPlaying) { ImGui::PopStyleColor(); }
        if (ImGui::IsItemHovered())
        {
            ImGui::SetTooltip(bPlaying ? "Stop: everything back at rest. Nothing saved changed."
                                       : "Play the canvas as the game would: transitions under the pointer,\n"
                                         "Show tweens, clicks. Selecting and dragging pause meanwhile.");
        }
        ImGui::SameLine();

        ImGui::SetNextItemWidth(80.f);
        if (ImGui::BeginCombo("##UIPreviewAspect", ToString(m_Aspect)))
        {
            for (const EUIPreviewAspect lAspect : kUIPreviewAspects)
            {
                if (ImGui::Selectable(ToString(lAspect), lAspect == m_Aspect))
                {
                    m_Aspect      = lAspect;
                    m_bFitPending = true;   // show the new frame whole
                }
            }
            ImGui::EndCombo();
        }
        if (ImGui::IsItemHovered()) { ImGui::SetTooltip("The aspect the canvas lays out at — what the game's window would be."); }

        ImGui::SameLine();
        DrawPreviewDevice();

        // The selected widget shown in a state of its own, without the pointer. Runtime only: Stop clears it.
        ImGui::SameLine();
        UIWidget* const lSelected = lDoc.SelectedWidget();
        ImGui::BeginDisabled(lSelected == nullptr);
        {
            const TOptional<EUIInteractionState> lForced = lSelected != nullptr ? lSelected->GetPreviewState()
                                                                                 : TOptional<EUIInteractionState>();
            ImGui::SetNextItemWidth(90.f);
            if (ImGui::BeginCombo("##UIPreviewState", lForced.has_value() ? ToString(*lForced) : "Live"))
            {
                if (ImGui::Selectable("Live", !lForced.has_value()) && lSelected != nullptr)
                {
                    lSelected->SetPreviewState(NullOpt);
                }
                constexpr EUIInteractionState STATES[] = { EUIInteractionState::Normal, EUIInteractionState::Hovered,
                                                           EUIInteractionState::Pressed, EUIInteractionState::Focused,
                                                           EUIInteractionState::Disabled };
                for (const EUIInteractionState lState : STATES)
                {
                    const bool bChosen = lForced.has_value() && *lForced == lState;
                    if (ImGui::Selectable(ToString(lState), bChosen) && lSelected != nullptr)
                    {
                        lSelected->SetPreviewState(lState);
                    }
                }
                ImGui::EndCombo();
            }
        }
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        {
            ImGui::SetTooltip("Preview state: the selected widget shows this state without the pointer\n"
                              "(its art; its transitions and state tweens while Play runs).\n"
                              "Live gives it back to the pointer. Nothing saved changes; Stop clears it.");
        }

        ImGui::SameLine();
        if (ImGui::SmallButton("Fit")) { m_bFitPending = true; }
        ImGui::SameLine();
        if (ImGui::SmallButton("1:1")) { ResetView(); }

        // 100% = one canvas unit per image pixel.
        const float lReference = m_Context.UICanvasDocument.GetCanvas().GetReferenceHeight();
        ImGui::SameLine();
        ImGui::TextDisabled("%.0f%%", m_View.GetOrthoSize() > 0.f ? 100.f * (lReference * 0.5f) / m_View.GetOrthoSize() : 0.f);
        ImGui::SameLine();
        ImGui::TextDisabled("(wheel: zoom, middle-drag: pan, F: fit)");
    }

    void UICanvasPanel::MeasurePreviewGesture(const bool bInHovered, const Vector2F& InOrigin)
    {
        EditorUICanvasDocument& lDoc    = m_Context.UICanvasDocument;
        const UICanvas&         lCanvas = lDoc.GetCanvas();
        const ImGuiIO&          lIO     = ImGui::GetIO();

        const Vector2F lLocalPx{ lIO.MousePos.x - InOrigin.x, lIO.MousePos.y - InOrigin.y };

        m_HoverPath = bInHovered ? lDoc.PickAt(PreviewToCanvas(lLocalPx)) : TOptional<UIWidgetPath>{};

        // A grip on the selection wins over whatever is under the pointer. The eight regions come from
        // EditorRectGeometry.
        ERectEdge lEdge = ERectEdge::None;
        if (bInHovered && !m_bPreviewDrag && lDoc.SelectedWidget() != nullptr)
        {
            lEdge = HitTestRect(SelectionRectPx(), lLocalPx.x, lLocalPx.y, GRIP_PX);
        }

        if (const ERectEdge lShown = m_bPreviewDrag ? m_PreviewEdge : lEdge; lShown != ERectEdge::None)
        {
            ImGui::SetMouseCursor(CursorFor(lShown));
        }

        if (bInHovered && ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        {
            if (lEdge != ERectEdge::None)
            {
                m_PressRectPx = SelectionRectPx();   // the resize is measured from here
            }
            else
            {
                lDoc.Select(m_HoverPath);   // outside the file's root: clears
            }

            m_PreviewEdge      = lEdge;
            m_bPreviewDrag     = true;
            m_bPreviewMoved    = false;
            m_PreviewAppliedPx = { 0.f, 0.f };
            m_PreviewBefore    = UICanvasOps::Snapshot(m_Context);
        }

        if (!m_bPreviewDrag)
        {
            // Arrow keys over the preview: 1 unit, Shift for 10.
            if (bInHovered && lDoc.HasSelection())
            {
                const float lStep = lIO.KeyShift ? 10.f : 1.f;
                Vector2F    lDelta{ 0.f, 0.f };

                if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow))  { lDelta.x -= lStep; }
                if (ImGui::IsKeyPressed(ImGuiKey_RightArrow)) { lDelta.x += lStep; }
                if (ImGui::IsKeyPressed(ImGuiKey_DownArrow))  { lDelta.y -= lStep; }
                if (ImGui::IsKeyPressed(ImGuiKey_UpArrow))    { lDelta.y += lStep; }

                if (lDelta.x != 0.f || lDelta.y != 0.f)
                {
                    NudgeSelected(lDelta, "Nudge Widget");
                }
            }
            return;
        }

        if (ImGui::IsMouseDown(ImGuiMouseButton_Left))
        {
            // The total since the press (ImGui's drag threshold keeps a click from nudging).
            UIWidget* const lWidget = lDoc.SelectedWidget();
            if (!ImGui::IsMouseDragging(ImGuiMouseButton_Left) || lWidget == nullptr)
            {
                return;
            }

            const ImVec2 lTotal = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.f);

            if (m_PreviewEdge != ERectEdge::None)
            {
                // Resized in pixel space, then both corners converted to canvas units; FitRect keeps the anchors.
                const TEditorRect<float> lRect = ResizeRect(m_PressRectPx, m_PreviewEdge, lTotal.x, lTotal.y, 1.f, 1.f);

                const Bounds2D lTarget = Bounds2D::FromMinMax(
                    PreviewToCanvas({ lRect.X, lRect.Y }),
                    PreviewToCanvas({ lRect.X + lRect.Width, lRect.Y + lRect.Height }));

                FitRect(lWidget->Rect, lTarget, lWidget->GetParent()->GetBounds());
                lWidget->InvalidateLayout();
                m_bPreviewMoved = true;
                return;
            }

            const Vector2F lStepPx{ lTotal.x - m_PreviewAppliedPx.x, lTotal.y - m_PreviewAppliedPx.y };
            m_PreviewAppliedPx = { lTotal.x, lTotal.y };

            // Under a layout container the position is the container's (only a resize counts).
            const bool lArranged = lWidget->GetParent() != nullptr && lWidget->GetParent()->ArrangesChildren();

            if (!lArranged && (lStepPx.x != 0.f || lStepPx.y != 0.f))
            {
                // Pixels -> canvas units, Y flipped (the canvas is Y-up).
                const float lUnits = UnitsPerPreviewPixel();
                lWidget->Rect.AnchoredPosition += Vector2F{ lStepPx.x * lUnits, -lStepPx.y * lUnits };
                lWidget->InvalidateLayout();
                m_bPreviewMoved = true;
            }
            return;
        }

        // Released: one step for the whole drag, none for a plain click.
        m_bPreviewDrag = false;
        if (m_bPreviewMoved)
        {
            UICanvasOps::CommitEdit(m_Context, m_PreviewBefore,
                                    m_PreviewEdge != ERectEdge::None ? "Resize Widget" : "Move Widget");
        }
        m_PreviewEdge = ERectEdge::None;
    }

    void UICanvasPanel::NudgeSelected(const Vector2F& InDelta, const char* InLabel)
    {
        UIWidget* const lWidget = m_Context.UICanvasDocument.SelectedWidget();
        if (lWidget == nullptr
            || (lWidget->GetParent() != nullptr && lWidget->GetParent()->ArrangesChildren()))
        {
            return;   // nothing, or placed by its container
        }

        const OpaaxString lBefore = UICanvasOps::Snapshot(m_Context);

        lWidget->Rect.AnchoredPosition += InDelta;
        lWidget->InvalidateLayout();

        UICanvasOps::CommitEdit(m_Context, lBefore, InLabel);
    }

    void UICanvasPanel::DrawPreviewOverlay(const Vector2F& InOrigin)
    {
        EditorUICanvasDocument& lDoc    = m_Context.UICanvasDocument;
        const UICanvas&         lCanvas = lDoc.GetCanvas();
        const Vector2F          lSizePx = PreviewPx();

        ImDrawList* const lDraw = ImGui::GetWindowDrawList();
        const ImVec2 lClipMin{ InOrigin.x, InOrigin.y };
        const ImVec2 lClipMax{ InOrigin.x + lSizePx.x, InOrigin.y + lSizePx.y };

        // A widget may be partly off the canvas; its outline stops at the image.
        lDraw->PushClipRect(lClipMin, lClipMax, true);

        const auto lRect = [&](const Bounds2D& InBounds, const ImU32 InColor, const float InThickness)
        {
            // Both corners through the canvas -> pixel rule; Y flips, so min/max are re-sorted.
            const Vector2F lA = CanvasToPreview(InBounds.Min()) + InOrigin;
            const Vector2F lB = CanvasToPreview(InBounds.Max()) + InOrigin;

            lDraw->AddRect(ImVec2(Maths::Min(lA.x, lB.x), Maths::Min(lA.y, lB.y)),
                           ImVec2(Maths::Max(lA.x, lB.x), Maths::Max(lA.y, lB.y)),
                           InColor, 0.f, 0, InThickness);
        };

        const auto lOutline = [&](const TOptional<UIWidgetPath>& InPath, const ImU32 InColor, const float InThickness)
        {
            UIWidget* const lWidget = InPath.has_value() ? lDoc.Resolve(*InPath) : nullptr;
            if (lWidget != nullptr) { lRect(lWidget->GetBounds(), InColor, InThickness); }
        };

        // The screen edge (layout target) under everything: shows where the game's window ends.
        lRect(lCanvas.GetVisibleBounds(), IM_COL32(200, 200, 200, 110), 1.f);

        if (m_HoverPath != lDoc.Selection())
        {
            lOutline(m_HoverPath, IM_COL32(255, 255, 255, 90), 1.f);
        }
        lOutline(lDoc.Selection(), IM_COL32(255, 170, 40, 255), 2.f);

        // Where clicks reach the selection when a pose moves its hit area (bMovesHitArea): its layout
        // rect through that pose, turned if the pose turns it. The orange rect and grips stay the layout.
        if (const UIWidget* const lSelected = lDoc.SelectedWidget())
        {
            const Affine2D lHit = lSelected->GetHitTransform();
            if (!lHit.IsIdentity())
            {
                const Bounds2D& lBounds = lSelected->GetBounds();
                const Vector2F  lCorners[4] = { lBounds.Min(), { lBounds.Max().x, lBounds.Min().y },
                                                lBounds.Max(), { lBounds.Min().x, lBounds.Max().y } };
                ImVec2 lPoints[4];
                for (Uint32 lIndex = 0; lIndex < 4; ++lIndex)
                {
                    const Vector2F lPx = CanvasToPreview(lHit.TransformPoint(lCorners[lIndex])) + InOrigin;
                    lPoints[lIndex] = ImVec2(lPx.x, lPx.y);
                }
                lDraw->AddPolyline(lPoints, 4, IM_COL32(80, 200, 255, 255), ImDrawFlags_Closed, 1.5f);
            }
        }

        // The eight grips, on the rect the hit-test uses.
        if (lDoc.SelectedWidget() != nullptr)
        {
            const TEditorRect<float> lRect = SelectionRectPx();
            const float lXs[3] = { lRect.X, lRect.X + lRect.Width * 0.5f, lRect.X + lRect.Width };
            const float lYs[3] = { lRect.Y, lRect.Y + lRect.Height * 0.5f, lRect.Y + lRect.Height };

            for (const float lX : lXs)
            {
                for (const float lY : lYs)
                {
                    if (lX == lXs[1] && lY == lYs[1]) { continue; }   // the centre is not a grip

                    const ImVec2 lAt{ InOrigin.x + lX, InOrigin.y + lY };
                    lDraw->AddRectFilled({ lAt.x - GRIP_PX * 0.5f, lAt.y - GRIP_PX * 0.5f },
                                         { lAt.x + GRIP_PX * 0.5f, lAt.y + GRIP_PX * 0.5f },
                                         IM_COL32(255, 170, 40, 255));
                }
            }
        }

        lDraw->PopClipRect();
    }

    Vector2F UICanvasPanel::PreviewPx() const
    {
        return { static_cast<float>(m_Size.x), static_cast<float>(m_Size.y) };
    }

    TEditorRect<float> UICanvasPanel::SelectionRectPx() const
    {
        const EditorUICanvasDocument& lDoc    = m_Context.UICanvasDocument;
        const UIWidget* const         lWidget = lDoc.SelectedWidget();

        if (lWidget == nullptr) { return {}; }

        // Both corners through the canvas -> pixel rule; Y flips, so min/max are re-sorted.
        const Vector2F lA = CanvasToPreview(lWidget->GetBounds().Min());
        const Vector2F lB = CanvasToPreview(lWidget->GetBounds().Max());

        return { Maths::Min(lA.x, lB.x), Maths::Min(lA.y, lB.y), Maths::Abs(lB.x - lA.x), Maths::Abs(lB.y - lA.y) };
    }

    // =============================================================================
    // The view
    // =============================================================================

    CameraView UICanvasPanel::PreviewView() const noexcept
    {
        return CameraView{ m_View.GetPosition(), m_View.GetOrthoSize() };
    }

    Vector2F UICanvasPanel::PreviewToCanvas(const Vector2F& InLocalPx) const noexcept
    {
        return ScreenToWorld(PreviewView(), PreviewPx(), InLocalPx);
    }

    Vector2F UICanvasPanel::CanvasToPreview(const Vector2F& InCanvasPoint) const noexcept
    {
        return WorldToScreen(PreviewView(), PreviewPx(), InCanvasPoint);
    }

    float UICanvasPanel::UnitsPerPreviewPixel() const noexcept
    {
        return WorldPerPixel(PreviewView(), PreviewPx().y);
    }

    void UICanvasPanel::FitView()
    {
        m_View.FocusOn(m_Context.UICanvasDocument.GetCanvas().GetVisibleBounds(), PreviewPx());
    }

    void UICanvasPanel::ResetView()
    {
        // Half the reference height is the canvas's own view: one canvas unit per image pixel.
        m_View.Set({ 0.f, 0.f }, m_Context.UICanvasDocument.GetCanvas().GetReferenceHeight() * 0.5f);
    }

    void UICanvasPanel::Shutdown()
    {
        m_RenderTarget.reset();
        m_Framebuffer.reset();
    }
}
