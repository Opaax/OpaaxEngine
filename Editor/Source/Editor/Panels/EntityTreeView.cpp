#include "Editor/Panels/EntityTreeView.h"

#include "Editor/Operation/EditorSelection.hpp"
#include "Editor/Panels/EntityDragPayload.h"
#include "Editor/Resources/ResourceDragDrop.h"   // prefab drops on rows and headers

#include "World/Prefab/PrefabAsset.h"
#include "World/Components/PrefabInstanceComponent.h"   // linked rows are blue
#include "World/Entity/Entity.h"
#include "World/Entity/EntityHierarchy.h"
#include "World/Entity/EntityMeta.h"
#include "World/World.h"

#include "Core/String/CString.h"

#include <imgui.h>

using namespace Opaax;

namespace Opaax::Editor
{
    namespace
    {
        Uint32 Bits(const EntityID InId) noexcept { return static_cast<Uint32>(InId); }
    }

    void EntityTreeView::Rebuild(World& InWorld)
    {
        m_World = &InWorld;
        m_Children.clear();
        m_Roots.clear();

        InWorld.Each<EntityMeta>([&](EntityID InId, const EntityMeta&)
        {
            const Entity lParent = EntityHierarchy::GetParent(Entity{ InId, &InWorld });

            if (lParent.IsValid()) { m_Children[Bits(lParent.GetHandle())].emplace_back(InId); }
            else                   { m_Roots.emplace_back(InId); }
        });
    }

    const TDynArray<EntityID>* EntityTreeView::ChildrenOf(const EntityID InEntity) const
    {
        const auto lIt = m_Children.find(Bits(InEntity));
        return lIt != m_Children.end() ? &lIt->second : nullptr;
    }

    void EntityTreeView::DrawNode(World& InWorld, const EntityID InEntity, EditorSelection& InSelection,
                                  const ContextMenuFn& InContextMenu)
    {
        Entity            lEntity{ InEntity, &InWorld };
        const EntityMeta* lMeta = lEntity.IsValid() ? lEntity.TryGet<EntityMeta>() : nullptr;
        if (lMeta == nullptr) { return; }

        const TDynArray<EntityID>* lChildren    = ChildrenOf(InEntity);
        const bool                 lHasChildren = lChildren != nullptr && !lChildren->empty();

        ImGuiTreeNodeFlags lFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick
                                  | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (!lHasChildren)                 { lFlags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen; }
        if (InSelection.Contains(lEntity)) { lFlags |= ImGuiTreeNodeFlags_Selected; }

        // Names can repeat; the handle makes each row's ImGui ID unique.
        ImGui::PushID(static_cast<int>(Bits(InEntity)));

        // A prefab instance is shown in blue (like Unity), so it can be told apart from plain entities.
        const PrefabInstanceComponent* lMarker = lEntity.TryGet<PrefabInstanceComponent>();
        const bool lLinked = lMarker != nullptr && lMarker->IsLinked();
        if (lLinked) { ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.55f, 0.75f, 1.f, 1.f)); }

        // A row being renamed keeps its arrow and indent; the text field takes the label's place.
        const bool bRenaming = m_bRenaming && m_RenameEntity == InEntity;
        const bool lOpen     = ImGui::TreeNodeEx("node", lFlags, "%s", bRenaming ? "" : lMeta->Name.CStr());

        if (lLinked)
        {
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("Instance of %s", lMarker->Prefab.Path.CStr());
        }

        // The arrow toggles, the rest selects. The selection changes on release, and not after a drag: a row
        // dragged to the Inspector's entity slot keeps the Inspector on the entity that owns the slot.
        if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen())
        {
            m_PressedRow = InEntity;
            m_bHasPress  = true;
        }

        if (ImGui::IsItemDeactivated() && m_bHasPress && m_PressedRow == InEntity)
        {
            m_bHasPress = false;

            const ImGuiIO& lIO      = ImGui::GetIO();
            const bool     lDragged = lIO.MouseDragMaxDistanceSqr[ImGuiMouseButton_Left]
                                    >= lIO.MouseDragThreshold * lIO.MouseDragThreshold;
            if (!lDragged)
            {
                // Ctrl toggles, a plain click replaces. Asked of ImGui (with an Edit world the engine never sees Ctrl).
                if (lIO.KeyCtrl) { InSelection.Toggle(lEntity); }
                else             { InSelection.Select(lEntity); }

                // A click (no spam). The count shows a multi-selection.
                OPAAX_LOG(LogEntityTreeView, Info, "Hierarchy selected '{}' ({} selected)",
                          lMeta->Name.CStr(), InSelection.Count());
            }
        }

        if (ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceAllowNullID))
        {
            // The world and the guid go with the handle: an entity slot keeps the guid.
            const EntityDragPayload lPayload{ InEntity, &InWorld, lMeta->Id };
            ImGui::SetDragDropPayload(ENTITY_DRAG_PAYLOAD, &lPayload, sizeof(EntityDragPayload));
            ImGui::Text("%s", lMeta->Name.CStr());
            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginDragDropTarget())
        {
            // A row of another document's tree (the level's, a prefab's) is refused: its handle means nothing here.
            if (const ImGuiPayload* lPayload = ImGui::AcceptDragDropPayload(ENTITY_DRAG_PAYLOAD);
                lPayload != nullptr && static_cast<const EntityDragPayload*>(lPayload->Data)->Source == &InWorld)
            {
                m_Drop     = EntityTreeDrop{ static_cast<const EntityDragPayload*>(lPayload->Data)->Handle, InEntity, MapId{} };
                m_bHasDrop = true;
            }
            ImGui::EndDragDropTarget();
        }

        // A prefab dropped on a row: an instance as this entity's child.
        if (OpaaxString lPrefab; AcceptAssetDragPayload<PrefabAsset>(lPrefab))
        {
            m_PrefabDrop     = EntityTreePrefabDrop{ Move(lPrefab), InEntity, MapId{} };
            m_bHasPrefabDrop = true;
        }

        InContextMenu(lEntity);

        if (bRenaming) { DrawRenameField(); }

        if (lOpen && lHasChildren)
        {
            for (const EntityID lChild : *lChildren)
            {
                DrawNode(InWorld, lChild, InSelection, InContextMenu);
            }
            ImGui::TreePop();
        }

        ImGui::PopID();
    }

    void EntityTreeView::AcceptRootDrop(const MapId InMap)
    {
        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* lPayload = ImGui::AcceptDragDropPayload(ENTITY_DRAG_PAYLOAD);
                lPayload != nullptr && static_cast<const EntityDragPayload*>(lPayload->Data)->Source == m_World)
            {
                m_Drop     = EntityTreeDrop{ static_cast<const EntityDragPayload*>(lPayload->Data)->Handle, ENTITY_NONE, InMap };
                m_bHasDrop = true;
            }
            ImGui::EndDragDropTarget();
        }

        // A prefab dropped on a map header: an instance in that map, at its authored position.
        if (OpaaxString lPrefab; AcceptAssetDragPayload<PrefabAsset>(lPrefab))
        {
            m_PrefabDrop     = EntityTreePrefabDrop{ Move(lPrefab), ENTITY_NONE, InMap };
            m_bHasPrefabDrop = true;
        }
    }

    void EntityTreeView::DrawUnparentStrip(const MapId InMap)
    {
        // Only while one of our payloads is dragged (a dragged texture shows nothing).
        const ImGuiPayload* lInFlight = ImGui::GetDragDropPayload();
        if (lInFlight == nullptr || !lInFlight->IsDataType(ENTITY_DRAG_PAYLOAD)) { return; }

        ImGui::Selectable("Drop here to unparent", false, ImGuiSelectableFlags_None, ImVec2(0.f, 0.f));
        AcceptRootDrop(InMap);
    }

    bool EntityTreeView::TakeDrop(EntityTreeDrop& OutDrop)
    {
        if (!m_bHasDrop) { return false; }

        OutDrop    = m_Drop;
        m_Drop     = EntityTreeDrop{};
        m_bHasDrop = false;
        return true;
    }

    void EntityTreeView::BeginRename(const EntityID InEntity, const OpaaxString& InName)
    {
        m_RenameEntity  = InEntity;
        m_bRenaming     = true;
        m_bRenameFocus  = true;
        m_bRenameActive = false;
        m_RenameFrames  = 0;
        CString::Format(m_RenameBuffer, "{}", InName);
    }

    void EntityTreeView::DrawRenameField()
    {
        ImGui::SameLine();
        if (m_bRenameFocus)
        {
            ImGui::SetKeyboardFocusHere();
            m_bRenameFocus = false;
        }

        ImGui::SetNextItemWidth(-1.f);
        const bool bEnter = ImGui::InputText("##rename", m_RenameBuffer, sizeof(m_RenameBuffer),
                                             ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);

        const bool bActive = ImGui::IsItemActive();
        m_bRenameActive    = m_bRenameActive || bActive;

        bool bCommit = bEnter;
        bool bCancel = false;

        if (!bEnter && m_bRenameActive && !bActive)
        {
            // Left the field: Escape cancels, a click away commits (as in a file explorer).
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) { bCancel = true; }
            else                                             { bCommit = true; }
        }
        else if (!m_bRenameActive && ++m_RenameFrames > 2)
        {
            bCancel = true;   // the field never got the keyboard (the window lost focus first)
        }

        if (bCommit)
        {
            m_RenamedEntity = m_RenameEntity;
            m_RenamedName   = OpaaxStringView(m_RenameBuffer).Trim().ToString();
            m_bHasRename    = true;
        }

        if (bCommit || bCancel) { m_bRenaming = false; }
    }

    bool EntityTreeView::TakeRename(EntityID& OutEntity, OpaaxString& OutName)
    {
        if (!m_bHasRename) { return false; }

        OutEntity    = m_RenamedEntity;
        OutName      = Move(m_RenamedName);
        m_bHasRename = false;
        return true;
    }

    bool EntityTreeView::TakePrefabDrop(EntityTreePrefabDrop& OutDrop)
    {
        if (!m_bHasPrefabDrop) { return false; }

        OutDrop          = Move(m_PrefabDrop);
        m_PrefabDrop     = EntityTreePrefabDrop{};
        m_bHasPrefabDrop = false;
        return true;
    }
}
