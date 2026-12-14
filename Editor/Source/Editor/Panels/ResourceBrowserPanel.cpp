#include "Editor/Panels/ResourceBrowserPanel.h"

#include "Editor/EditorContext.h"
#include "Editor/PIE/PlayInEditor.h"
#include "Editor/Application/Services/EditorPaths.h"
#include "Editor/Extensions/EditorExtensionRegistrar.h"
#include "Editor/ImguiLibrary/ImguiDraw.h"
#include "Editor/ImguiLibrary/ImguiWidgets.h"
#include "Editor/Operation/FileNameRules.hpp"
#include "Editor/Operation/FileOperations.h"
#include "Editor/Resources/ResourceDragDrop.h"
#include "Editor/Resources/EditorResourceEvents.h"
#include "Editor/Commands/EditorCommandRegistry.h"
#include "Editor/Commands/EditorNativeCommands.h"
#include "Editor/Commands/EditorNativeCommandsTags.hpp"
#include "Core/Algo/Algo.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/String/OpaaxPathString.h"
#include "Object/ObjectClassRegistry.h"
#include "Resources/Asset/Asset.h"

#include "Application/Services/IEngine.h"
#include "Application/Services/IPaths.h"
#include "Platform/IFileSystem.h"
#include "Engine/Registries/EngineRegistries.h"   // the asset resource format
#include "Resources/ResourceManager.h"
#include "Resources/ResourceTypeID.hpp"
#include "Renderer/Textures/Texture2D.h"
#include "Resources/Asset/AssetFile.h"
#include "Resources/Asset/AssetResource.h"

#include <imgui.h>

#include "Core/String/CString.h"

using namespace Opaax;

namespace
{
    constexpr float k_TileSize      = 84.f;
    constexpr char  k_UnknownGlyph[] = "[ ? ]";
    constexpr char  k_AssetGlyph[]   = "[A]";   // an asset of a class this build does not know

    // A dragged folder: its absolute path's bytes (ImGui caps payload ids at 32 bytes).
    constexpr char  k_FolderPayload[] = "OPAAX_FOLDER";

    // The selection's highlight, the same blue as ImGui's selected rows.
    const ImVec4    k_SelectedText(0.26f, 0.59f, 0.98f, 1.f);

    // The rename field while the name is refused.
    const ImVec4    k_RefusedFrame(0.55f, 0.12f, 0.12f, 1.f);

    // The icon column of a Tree/List row: one line tall.
    float RowIconSize() { return ImGui::GetTextLineHeight(); }

    void SelectedHighlight(ImDrawList* InDrawList, const ImVec2 InMin, const ImVec2 InMax)
    {
        InDrawList->AddRectFilled(InMin, InMax, ImGui::GetColorU32(ImGuiCol_Header), 4.f);
    }
}

namespace Opaax::Editor
{
    ResourceBrowserPanel::ResourceBrowserPanel(EditorContext& InContext)
        : m_Context(InContext)
    {
    }

    ResourceBrowserPanel::~ResourceBrowserPanel() = default;

    // =============================================================================
    // Lifecycle
    // =============================================================================
    void ResourceBrowserPanel::Startup()
    {
        m_Roots.emplace_back(OPAAX_ID("Project"), m_Context.Paths.AssetsDir());

        // The engine's content. Browsable and draggable (referenced through the "/Engine/" mount).
        m_Roots.emplace_back(OPAAX_ID("Engine"), m_Context.Paths.EngineAssetsDir());

        // The editor's per-project space. Absent without an edited project (one root fewer).
        if (m_Context.EditorPathsOrNull != nullptr)
        {
            m_Roots.emplace_back(OPAAX_ID("Editor"), m_Context.EditorPathsOrNull->EditorAssetsDir());
        }

        LoadTypeIcons();
        LoadFolderColors();
        Refresh();

        // A new asset or level written by the editor shows up without a manual Refresh; so does a move.
        m_Context.ResourceEvents.OnResourceSaved.AddMember(this, &ResourceBrowserPanel::HandleResourceSaved);
        m_Context.ResourceEvents.OnResourceMoved.AddMember(this, &ResourceBrowserPanel::HandleResourceMoved);
    }

    void ResourceBrowserPanel::Shutdown()
    {
        m_Context.ResourceEvents.OnResourceSaved.RemoveAll(this);
        m_Context.ResourceEvents.OnResourceMoved.RemoveAll(this);

        // Before the ResourceManager's flush, while the GL context is alive.
        m_AssetChrome.clear();
    }

    void ResourceBrowserPanel::HandleResourceSaved(const ResourceSavedEvent& InEvent)
    {
        if (!IsListed(InEvent.AbsPath))
        {
            Refresh();
        }
    }

    void ResourceBrowserPanel::HandleResourceMoved(const ResourceMovedEvent& InEvent)
    {
        // A moved folder's colour moved with it: the file was rewritten with the project's data.
        LoadFolderColors();

        const auto lFollow = [&InEvent](const OpaaxString& InPath)
        {
            return InEvent.ToAbsPath + InPath.SubString(InEvent.FromAbsPath.GetLength());
        };

        // The folder shown, before the rescan forgets it.
        OpaaxString lShown;
        if (const ResourceRoot* lRoot = ResolveTileRoot())
        {
            lShown = lRoot->AbsPath;
            for (Uint32 i = 1; i < static_cast<Uint32>(m_TilePath.size()); ++i) { lShown = PathString::Join(lShown, m_TilePath[i]); }
        }

        Refresh();

        const bool bSelectionMoved = FileNameRules::IsInside(OpaaxStringView(m_SelectedAbs), OpaaxStringView(InEvent.FromAbsPath));
        if (bSelectionMoved)
        {
            if (InEvent.ToAbsPath.IsEmpty()) { m_SelectedAbs = OpaaxString(); }
            else                             { m_SelectedAbs = lFollow(m_SelectedAbs); }
        }

        // A renamed or moved folder that was shown, or held the one shown: show it where it went.
        if (!lShown.IsEmpty() && FileNameRules::IsInside(OpaaxStringView(lShown), OpaaxStringView(InEvent.FromAbsPath)))
        {
            if (InEvent.ToAbsPath.IsEmpty())
            {
                m_TilePath.resize(m_TilePath.empty() ? 0 : 1);   // gone: back to its root
                return;
            }

            const OpaaxString lNew = lFollow(lShown);
            for (const ResourceRoot& lRoot : m_Roots)
            {
                if (!FileNameRules::IsInside(OpaaxStringView(lNew), OpaaxStringView(lRoot.AbsPath))) { continue; }

                m_TilePath.clear();
                m_TilePath.emplace_back(lRoot.Label.ToString());

                // The segments under the root.
                const OpaaxString lRel = lNew.SubString(lRoot.AbsPath.GetLength());
                Uint32            lAt  = 0;
                for (Uint32 i = 0; i <= lRel.GetLength(); ++i)
                {
                    if (i == lRel.GetLength() || lRel[i] == '/')
                    {
                        if (i > lAt) { m_TilePath.emplace_back(lRel.SubString(lAt, i - lAt)); }
                        lAt = i + 1;
                    }
                }
                break;
            }
        }
    }

    bool ResourceBrowserPanel::IsListed(const OpaaxString& InAbsPath) const
    {
        const auto lSearch = [&InAbsPath](const auto& InSelf, const ResourceFolder& InFolder) -> bool
        {
            for (const ResourceFile& lFile : InFolder.Files)
            {
                if (lFile.AbsPath == InAbsPath) { return true; }
            }

            for (const ResourceFolder& lChild : InFolder.Folders)
            {
                if (InSelf(InSelf, lChild)) { return true; }
            }

            return false;
        };

        for (const ResourceRoot& lRoot : m_Roots)
        {
            if (lSearch(lSearch, lRoot.Tree)) { return true; }
        }

        return false;
    }

    void ResourceBrowserPanel::Refresh()
    {
        for (ResourceRoot& lRoot : m_Roots)
        {
            if (ScanRoot(m_Context.FileSystem, lRoot, &m_Context.Engine.GetRegistries().ObjectClasses()))
            {
                OPAAX_LOG(LogResourceBrowserPanel, Trace, "Resource browser scanned '{}' ({}): {} files in {} folders",
                    lRoot.Label, lRoot.AbsPath.CStr(), lRoot.FileCount, lRoot.FolderCount);
            }
            else
            {
                OPAAX_LOG(LogResourceBrowserPanel, Warn, "Resource browser root '{}' not found: {}",
                    lRoot.Label, lRoot.AbsPath.CStr());
            }
        }
    }

    void ResourceBrowserPanel::DrawContents()
    {
        // The toolbar and breadcrumb stay pinned; only the content area scrolls.
        DrawToolbar();
        if (m_View == EBrowserView::Tiles) { DrawBreadcrumb(); }
        ImGui::Separator();

        ImGui::BeginChild("##ResourceScroll", ImVec2(0.f, 0.f), false);
        switch (m_View)
        {
            case EBrowserView::Tiles: DrawTiles(); break;
            case EBrowserView::Tree:  DrawTree();  break;
            case EBrowserView::List:  DrawList();  break;
        }
        ImGui::EndChild();

        HandleKeys();
        RunPendingAction();
    }

    // =============================================================================
    // Toolbar + breadcrumb
    // =============================================================================
    void ResourceBrowserPanel::DrawToolbar()
    {
        if (ImGui::Button("Refresh"))
        {
            Refresh();
        }

        ImGui::SameLine();
        if (ImguiWidgets::ToggleButton("Tiles", m_View == EBrowserView::Tiles)) { m_View = EBrowserView::Tiles; }
        ImGui::SameLine();
        if (ImguiWidgets::ToggleButton("Tree",  m_View == EBrowserView::Tree))  { m_View = EBrowserView::Tree; }
        ImGui::SameLine();
        if (ImguiWidgets::ToggleButton("List",  m_View == EBrowserView::List))  { m_View = EBrowserView::List; }

        char lBuffer[128];
        CString::Format(lBuffer, "{}", m_Filter);
        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::InputTextWithHint("##ResourceFilter", "Filter by name...", lBuffer, sizeof(lBuffer)))
        {
            m_Filter = OpaaxString(lBuffer);
        }
    }

    void ResourceBrowserPanel::DrawBreadcrumb()
    {
        const bool bHome = ImGui::SmallButton("Home");

        Int32       lNavigateTo = -1;
        OpaaxString lSegmentAbs;
        for (Uint32 i = 0; i < static_cast<Uint32>(m_TilePath.size()); ++i)
        {
            ImGui::SameLine();
            ImGui::TextDisabled(">");
            ImGui::SameLine();

            // The segment's folder: its root, then each name under it.
            if (i == 0)
            {
                const ResourceRoot* lRoot = ResolveTileRoot();
                lSegmentAbs = lRoot != nullptr ? lRoot->AbsPath : OpaaxString();
            }
            else if (!lSegmentAbs.IsEmpty())
            {
                lSegmentAbs = PathString::Join(lSegmentAbs, m_TilePath[i]);
            }

            ImGui::PushID(static_cast<int>(i));
            if (ImGui::SmallButton(m_TilePath[i].CStr())) { lNavigateTo = static_cast<Int32>(i); }

            // A file dropped on a segment goes up there.
            if (!lSegmentAbs.IsEmpty()) { AcceptMoveDrop(lSegmentAbs); }
            ImGui::PopID();
        }

        // Applied after the loop (never resize the path being iterated).
        if (bHome)                 { m_TilePath.clear(); }
        else if (lNavigateTo >= 0) { m_TilePath.resize(static_cast<size_t>(lNavigateTo) + 1); }
    }

    // =============================================================================
    // Tiles
    // =============================================================================
    void ResourceBrowserPanel::DrawTiles()
    {
        const ImGuiStyle& lStyle     = ImGui::GetStyle();
        const float       lAvailable = ImGui::GetContentRegionAvail().x;

        Int32 lColumns = static_cast<Int32>((lAvailable + lStyle.ItemSpacing.x) / (k_TileSize + lStyle.ItemSpacing.x));
        if (lColumns < 1) { lColumns = 1; }

        Int32 lIndex     = 0;
        auto  lAfterTile = [&]()
        {
            ++lIndex;
            if (lIndex % lColumns != 0) { ImGui::SameLine(); }
        };

        // Home: the roots are the tiles.
        if (m_TilePath.empty())
        {
            for (const ResourceRoot& lRoot : m_Roots)
            {
                const OpaaxString lLabel = lRoot.Label.ToString();

                bool bEnter = false;
                DrawFolderTile(lLabel, lRoot.AbsPath, bEnter);
                if (bEnter) { m_TilePath.emplace_back(lLabel); }

                lAfterTile();
            }

            if (lIndex == 0) { ImGui::TextDisabled("No resource roots configured."); }
            return;
        }

        const ResourceRoot*   lRoot   = ResolveTileRoot();
        const ResourceFolder* lFolder = ResolveTileFolder();
        if (lRoot == nullptr || lFolder == nullptr)
        {
            return;   // reset to Home; next frame shows the roots
        }

        if (!lRoot->bExists)
        {
            ImGui::TextDisabled("Folder not found: %s", lRoot->AbsPath.CStr());
            return;
        }

        for (const ResourceFolder& lChild : lFolder->Folders)
        {
            bool bEnter = false;
            DrawFolderTile(lChild.Name, FolderAbsOf(lChild, *lRoot), bEnter);
            if (bEnter) { m_TilePath.emplace_back(lChild.Name); }

            lAfterTile();
        }

        for (const ResourceFile& lFile : lFolder->Files)
        {
            if (!MatchesFilter(lFile)) { continue; }

            DrawFileTile(lFile, *lRoot);
            lAfterTile();
        }

        if (lIndex == 0)
        {
            ImGui::TextDisabled(m_Filter.IsEmpty() ? "Empty folder." : "No resources match the current filter.");
        }

        // Right-click on the folder's background (not on a tile): what goes into the folder shown.
        if (ImGui::BeginPopupContextWindow("##FolderContext",
                                           ImGuiPopupFlags_MouseButtonRight | ImGuiPopupFlags_NoOpenOverItems))
        {
            const OpaaxString lShown = FolderAbsOf(*lFolder, *lRoot);
            DrawNewAssetMenu(lShown);

            if (ImGui::MenuItem("Paste", "Ctrl+V", false, FileOps::IsInProject(m_Context, lShown)))
            {
                m_Pending = PendingFileAction{ EFileAction::Paste, OpaaxString(), lShown };
            }
            ImGui::EndPopup();
        }
    }

    void ResourceBrowserPanel::DrawFolderTile(const OpaaxString& InName, const OpaaxString& InAbsPath, bool& bOutEnter)
    {
        ImGui::PushID(InAbsPath.CStr());
        ImGui::BeginGroup();

        const ImVec2 lPos     = ImGui::GetCursorScreenPos();
        const bool   bClicked = ImGui::InvisibleButton("##folder", ImVec2(k_TileSize, k_TileSize));

        const bool bHovered  = ImGui::IsItemHovered();
        const bool bSelected = m_SelectedAbs == InAbsPath;
        bOutEnter = bHovered && ImGui::IsMouseDoubleClicked(0);

        if (bClicked) { Select(InAbsPath, /*bInFolder*/ true); }

        BeginFolderDrag(InAbsPath, InName);
        AcceptMoveDrop(InAbsPath);

        if (ImGui::BeginPopupContextItem("##FolderTileContext"))
        {
            Select(InAbsPath, /*bInFolder*/ true);
            DrawNewAssetMenu(InAbsPath);
            ImGui::Separator();
            DrawItemMenuEntries(InAbsPath, /*bInFolder*/ true);
            DrawFolderColorMenu(InAbsPath);
            ImGui::EndPopup();
        }

        ImDrawList*  lDrawList = ImGui::GetWindowDrawList();
        const ImVec2 lMax(lPos.x + k_TileSize, lPos.y + k_TileSize);

        if (bSelected)     { SelectedHighlight(lDrawList, lPos, lMax); }
        else if (bHovered) { ImguiDraw::HoverHighlight(lDrawList, lPos, lMax); }
        ImguiDraw::FolderGlyph(lDrawList, lPos, lMax, FolderTintOf(InAbsPath));

        if (IsRenaming(InAbsPath))
        {
            DrawRenameField(InAbsPath, k_TileSize);
        }
        else
        {
            if (bSelected) { ImGui::PushStyleColor(ImGuiCol_Text, k_SelectedText); }
            ImguiWidgets::TextEllipsized(InName.CStr(), k_TileSize, /*bInCentered*/true);
            if (bSelected) { ImGui::PopStyleColor(); }
        }

        ImGui::EndGroup();
        ImGui::PopID();
    }

    void ResourceBrowserPanel::DrawFileTile(const ResourceFile& InFile, const ResourceRoot& InRoot)
    {
        ImGui::PushID(InFile.RelPath.CStr());
        ImGui::BeginGroup();

        const ImVec2 lPos     = ImGui::GetCursorScreenPos();
        const bool   bClicked = ImGui::InvisibleButton("##file", ImVec2(k_TileSize, k_TileSize));
        const bool   bHovered = ImGui::IsItemHovered();

        // Attach behaviour to the button (the last submitted item) before the draw-list calls.
        ApplyFileBehavior(InFile, InRoot, bClicked);

        const FileType lType     = FindType(InFile);
        ImDrawList*    lDrawList = ImGui::GetWindowDrawList();
        const ImVec2   lMax(lPos.x + k_TileSize, lPos.y + k_TileSize);

        const bool bSelected = m_SelectedAbs == InFile.AbsPath;
        if (bSelected)     { SelectedHighlight(lDrawList, lPos, lMax); }
        else if (bHovered) { ImguiDraw::HoverHighlight(lDrawList, lPos, lMax); }
        ImguiDraw::IconBox(lDrawList, TileImageOf(InFile, lType), GlyphOf(lType), lPos, lMax);

        if (IsRenaming(InFile.AbsPath))
        {
            DrawRenameField(InFile.AbsPath, k_TileSize);
        }
        else
        {
            if (bSelected) { ImGui::PushStyleColor(ImGuiCol_Text, k_SelectedText); }
            ImguiWidgets::TextEllipsized(InFile.Name.CStr(), k_TileSize, /*bInCentered*/true);
            if (bSelected) { ImGui::PopStyleColor(); }
        }

        ImGui::EndGroup();
        ImGui::PopID();
    }

    // =============================================================================
    // Tree
    // =============================================================================
    void ResourceBrowserPanel::DrawTree()
    {
        Uint64 lVisibleRoots = 0;

        for (const ResourceRoot& lRoot : m_Roots)
        {
            if (!lRoot.bExists)
            {
                ImGui::TextDisabled("%s — folder not found: %s",
                    lRoot.Label.CStr(), lRoot.AbsPath.CStr());
                continue;
            }

            if (!m_Filter.IsEmpty() && !FolderHasMatch(lRoot.Tree)) { continue; }

            DrawFolderNode(lRoot.Tree, lRoot, /*bIsRoot*/true);
            ++lVisibleRoots;
        }

        if (lVisibleRoots == 0 && !m_Filter.IsEmpty())
        {
            ImGui::TextDisabled("No resources match the current filter.");
        }
    }

    void ResourceBrowserPanel::DrawFolderNode(const ResourceFolder& InFolder, const ResourceRoot& InRoot, bool bIsRoot)
    {
        const bool bFiltering = !m_Filter.IsEmpty();

        // A filtered branch with no match is hidden.
        if (bFiltering && !FolderHasMatch(InFolder)) { return; }

        const OpaaxString lAbs = FolderAbsOf(InFolder, InRoot);

        ImGuiTreeNodeFlags lFlags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_OpenOnDoubleClick
                                  | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (bIsRoot)              { lFlags |= ImGuiTreeNodeFlags_DefaultOpen; }
        if (m_SelectedAbs == lAbs) { lFlags |= ImGuiTreeNodeFlags_Selected; }

        // Filtering opens folders, so a match is never hidden.
        if (bFiltering) { ImGui::SetNextItemOpen(true, ImGuiCond_Always); }

        ImGui::PushID(InFolder.RelPath.IsEmpty() ? InFolder.Name.CStr() : InFolder.RelPath.CStr());

        // A folder being renamed keeps its arrow; the text field takes the label's place.
        const bool   bRenaming = IsRenaming(lAbs);
        const Uint32 lTint     = FolderTintOf(lAbs);
        if (lTint != 0) { ImGui::PushStyleColor(ImGuiCol_Text, lTint); }
        const bool bOpen = ImGui::TreeNodeEx("##folder", lFlags, "%s", bRenaming ? "" : InFolder.Name.CStr());
        if (lTint != 0) { ImGui::PopStyleColor(); }

        if (ImGui::IsItemClicked(ImGuiMouseButton_Left) && !ImGui::IsItemToggledOpen()) { Select(lAbs, /*bInFolder*/ true); }

        BeginFolderDrag(lAbs, InFolder.Name);
        AcceptMoveDrop(lAbs);

        if (ImGui::BeginPopupContextItem("##FolderContext"))
        {
            Select(lAbs, /*bInFolder*/ true);
            DrawNewAssetMenu(lAbs);
            ImGui::Separator();
            DrawItemMenuEntries(lAbs, /*bInFolder*/ true);
            DrawFolderColorMenu(lAbs);
            ImGui::EndPopup();
        }

        if (bRenaming)
        {
            ImGui::SameLine();
            DrawRenameField(lAbs, -1.f);
        }

        if (bOpen)
        {
            for (const ResourceFolder& lChild : InFolder.Folders)
            {
                DrawFolderNode(lChild, InRoot, /*bIsRoot*/false);
            }

            for (const ResourceFile& lFile : InFolder.Files)
            {
                if (!MatchesFilter(lFile)) { continue; }
                DrawFileRow(lFile, InRoot, lFile.Name.CStr());
            }

            ImGui::TreePop();
        }
        ImGui::PopID();
    }

    // =============================================================================
    // List
    // =============================================================================
    void ResourceBrowserPanel::DrawList()
    {
        Uint64 lRowCount = 0;

        for (const ResourceRoot& lRoot : m_Roots)
        {
            if (!lRoot.bExists) { continue; }
            DrawListFolder(lRoot.Tree, lRoot, lRowCount);
        }

        if (lRowCount == 0)
        {
            ImGui::TextDisabled(m_Filter.IsEmpty()
                ? "No files under the configured roots."
                : "No resources match the current filter.");
        }
    }

    void ResourceBrowserPanel::DrawListFolder(const ResourceFolder& InFolder, const ResourceRoot& InRoot, Uint64& InOutRowCount)
    {
        for (const ResourceFile& lFile : InFolder.Files)
        {
            if (!MatchesFilter(lFile)) { continue; }

            // The full path (bare names would be ambiguous in a flat list).
            const OpaaxString lFullPath = FullPathOf(lFile, InRoot);
            DrawFileRow(lFile, InRoot, lFullPath.CStr());
            ++InOutRowCount;
        }

        for (const ResourceFolder& lChild : InFolder.Folders)
        {
            DrawListFolder(lChild, InRoot, InOutRowCount);
        }
    }

    // =============================================================================
    // Shared row + behavior
    // =============================================================================
    void ResourceBrowserPanel::DrawFileRow(const ResourceFile& InFile, const ResourceRoot& InRoot, const char* InDisplayName)
    {
        const FileType lType     = FindType(InFile);
        const float    lIconSize = RowIconSize();
        const bool     bRenaming = IsRenaming(InFile.AbsPath);

        // The icon is painted over the indent, so the Selectable stays the last submitted item
        // (ApplyFileBehavior's hover, click and drag still apply to the whole row).
        char lLabel[512];
        CString::Format(lLabel, "      {}", bRenaming ? "" : InDisplayName);

        ImGui::PushID(InFile.RelPath.CStr());

        const ImVec2 lPos     = ImGui::GetCursorScreenPos();
        const bool   bClicked = ImGui::Selectable(lLabel, m_SelectedAbs == InFile.AbsPath, ImGuiSelectableFlags_AllowOverlap);
        ApplyFileBehavior(InFile, InRoot, bClicked);

        // No inset for a row (the icon is one line tall).
        ImguiDraw::IconBox(ImGui::GetWindowDrawList(), TileImageOf(InFile, lType), GlyphOf(lType),
                           lPos, ImVec2(lPos.x + lIconSize, lPos.y + lIconSize), /*InInset*/0.f);

        if (bRenaming)
        {
            ImGui::SameLine(lIconSize + ImGui::GetStyle().ItemSpacing.x + (lPos.x - ImGui::GetWindowPos().x));
            DrawRenameField(InFile.AbsPath, -1.f);
        }

        ImGui::PopID();
    }

    void ResourceBrowserPanel::ApplyFileBehavior(const ResourceFile& InFile, const ResourceRoot& InRoot, bool bClicked)
    {
        const OpaaxString lFullPath = FullPathOf(InFile, InRoot);
        const FileType    lType     = FindType(InFile);

        if (bClicked)
        {
            Select(InFile.AbsPath, /*bInFolder*/ false);

            // A click (no spam).
            OPAAX_LOG(LogResourceBrowserPanel, Info, "Resource browser selected '{}'", lFullPath.CStr());
        }

        // Drag into a field, or onto a folder to move it there. The type comes from the engine's format
        // table. A file outside every mount has no asset path and carries no payload.
        if (lType.Format != nullptr && ImGui::BeginDragDropSource())
        {
            // An asset also says which class it holds, so a typed field can refuse the others.
            SetResourceDragPayload(lType.Format->TypeId, m_Context.Paths.AbsoluteToAsset(InFile.AbsPath), KindsOf(InFile));

            const float lIconSize = RowIconSize();
            ImguiWidgets::Image(TileImageOf(InFile, lType), ImVec2(lIconSize, lIconSize));
            ImGui::SameLine();
            ImGui::TextUnformatted(InFile.Name.CStr());

            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginPopupContextItem("##FileContext"))
        {
            Select(InFile.AbsPath, /*bInFolder*/ false);
            DrawItemMenuEntries(InFile.AbsPath, /*bInFolder*/ false);
            ImGui::EndPopup();
        }

        if (ImGui::IsItemHovered())
        {
            ImGui::BeginTooltip();
            ImGui::TextDisabled("Name : %s", InFile.Name.CStr());
            ImGui::TextDisabled("Path : %s", lFullPath.CStr());
            ImGui::TextDisabled("Type : %s", LabelOf(lType));
            ImGui::EndTooltip();

            if (ImGui::IsMouseDoubleClicked(0))
            {
                if (lType.Asset != nullptr && lType.Asset->Activate)
                {
                    // An asset class with a document of its own (a prefab) opens it.
                    lType.Asset->Activate(m_Context, InFile.AbsPath);
                }
                else if (lType.Format != nullptr)
                {
                    // Any other asset opens in a window of its own.
                    m_Context.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_OPEN_ASSET, m_Context,
                                                            AssetPathParams{ InFile.AbsPath });
                }
                else
                {
                    OPAAX_LOG(LogResourceBrowserPanel, Info, "'{}' activated — no asset class reads '{}' files",
                        InFile.Name.CStr(),
                        InFile.Extension.IsValid() ? InFile.Extension.CStr() : "(no extension)");
                }
            }
        }
    }

    // =============================================================================
    // Selection and file actions
    // =============================================================================
    void ResourceBrowserPanel::Select(const OpaaxString& InAbsPath, const bool bInFolder)
    {
        // Another item ends a rename in progress (as a click away does).
        if (!m_RenamingAbs.IsEmpty() && m_RenamingAbs != InAbsPath) { m_RenamingAbs = OpaaxString(); }

        m_SelectedAbs     = InAbsPath;
        m_bSelectedFolder = bInFolder;
    }

    bool ResourceBrowserPanel::IsEditable(const OpaaxString& InAbsPath) const
    {
        return FileOps::IsInProject(m_Context, InAbsPath) && InAbsPath != m_Context.Paths.AssetsDir();
    }

    OpaaxString ResourceBrowserPanel::FolderAbsOf(const ResourceFolder& InFolder, const ResourceRoot& InRoot)
    {
        return InFolder.RelPath.IsEmpty() ? InRoot.AbsPath : PathString::Join(InRoot.AbsPath, InFolder.RelPath);
    }

    OpaaxString ResourceBrowserPanel::TargetFolder() const
    {
        // Tiles: the folder shown (at Home, a selected root).
        if (m_View == EBrowserView::Tiles && !m_TilePath.empty())
        {
            const ResourceRoot* lRoot = ResolveTileRoot();
            if (lRoot == nullptr) { return OpaaxString(); }

            OpaaxString lFolder = lRoot->AbsPath;
            for (Uint32 i = 1; i < static_cast<Uint32>(m_TilePath.size()); ++i) { lFolder = PathString::Join(lFolder, m_TilePath[i]); }
            return lFolder;
        }

        if (m_SelectedAbs.IsEmpty()) { return OpaaxString(); }
        return m_bSelectedFolder ? m_SelectedAbs : PathString::Parent(m_SelectedAbs);
    }

    void ResourceBrowserPanel::HandleKeys()
    {
        if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::GetIO().WantTextInput
            || !m_RenamingAbs.IsEmpty())
        {
            return;
        }

        const bool bHasSelection = !m_SelectedAbs.IsEmpty();

        if (bHasSelection && ImGui::IsKeyPressed(ImGuiKey_F2, false)) { BeginRename(); }

        if (bHasSelection && ImGui::IsKeyPressed(ImGuiKey_Delete, false))
        {
            m_Pending = PendingFileAction{ EFileAction::Delete, m_SelectedAbs, OpaaxString() };
        }
        if (bHasSelection && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C))
        {
            m_Pending = PendingFileAction{ EFileAction::Copy, m_SelectedAbs, OpaaxString() };
        }
        if (bHasSelection && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_X))
        {
            m_Pending = PendingFileAction{ EFileAction::Cut, m_SelectedAbs, OpaaxString() };
        }
        if (bHasSelection && !m_bSelectedFolder && ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_D))
        {
            m_Pending = PendingFileAction{ EFileAction::Duplicate, m_SelectedAbs, OpaaxString() };
        }
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_V))
        {
            const OpaaxString lFolder = TargetFolder();
            if (lFolder.IsEmpty()) { OPAAX_LOG(LogResourceBrowserPanel, Info, "Paste: open or select a folder first"); }
            else                   { m_Pending = PendingFileAction{ EFileAction::Paste, OpaaxString(), lFolder }; }
        }
    }

    bool ResourceBrowserPanel::CanChangeFiles(const char* InVerb) const
    {
        if (m_Context.PIE.IsEdit()) { return true; }

        OPAAX_LOG(LogResourceBrowserPanel, Warn, "{} ignored — files do not change while playing: stop first", InVerb);
        return false;
    }

    void ResourceBrowserPanel::BeginRename()
    {
        if (!CanChangeFiles("Rename")) { return; }

        if (!IsEditable(m_SelectedAbs))
        {
            OPAAX_LOG(LogResourceBrowserPanel, Info, "Rename: '{}' is read-only (only the project's assets change)",
                      m_SelectedAbs.CStr());
            return;
        }

        // A file's extension is kept: only the name before it is typed.
        const OpaaxString lName = PathString::FileName(m_SelectedAbs).ToString();
        const OpaaxString lText = m_bSelectedFolder ? lName
                                : lName.SubString(0, lName.GetLength() - PathString::Extension(m_SelectedAbs).GetLength());

        m_RenamingAbs     = m_SelectedAbs;
        m_bRenamingFolder = m_bSelectedFolder;
        m_bRenameFocus    = true;
        m_bRenameActive   = false;
        m_RenameFrames    = 0;
        CString::Format(m_RenameBuffer, "{}", lText);
    }

    void ResourceBrowserPanel::DrawRenameField(const OpaaxString& InAbsPath, const float InWidth)
    {
        // Why the typed name would be refused: the name rules, then another file of that name.
        const OpaaxString lTyped = OpaaxStringView(m_RenameBuffer).Trim().ToString();
        const OpaaxString lNew   = FileOps::RenamedPath(InAbsPath, lTyped, m_bRenamingFolder);

        OpaaxString lWhy = FileNameRules::Check(OpaaxStringView(lTyped));
        if (lWhy.IsEmpty() && lNew != InAbsPath
            && !FileNameRules::EqualsIgnoreCase(OpaaxStringView(lNew), OpaaxStringView(InAbsPath))
            && m_Context.FileSystem.IsPathExist(lNew))
        {
            lWhy = OpaaxString::Format("'{}' is taken", PathString::FileName(lNew).ToString());
        }

        if (m_bRenameFocus)
        {
            ImGui::SetKeyboardFocusHere();
            m_bRenameFocus = false;
        }

        if (!lWhy.IsEmpty()) { ImGui::PushStyleColor(ImGuiCol_FrameBg, k_RefusedFrame); }
        ImGui::SetNextItemWidth(InWidth);
        const bool bEnter = ImGui::InputText("##rename", m_RenameBuffer, sizeof(m_RenameBuffer),
                                             ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
        if (!lWhy.IsEmpty())
        {
            ImGui::PopStyleColor();
            ImGui::SetItemTooltip("%s", lWhy.CStr());
        }

        const bool bActive = ImGui::IsItemActive();
        m_bRenameActive    = m_bRenameActive || bActive;

        bool bCommit = bEnter;
        bool bCancel = false;

        if (!bEnter && m_bRenameActive && !bActive)
        {
            // Left the field: Escape cancels, a click away renames (as in a file explorer).
            if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) { bCancel = true; }
            else                                             { bCommit = true; }
        }
        else if (!m_bRenameActive && ++m_RenameFrames > 2)
        {
            bCancel = true;   // the field never got the keyboard (the window lost focus first)
        }

        if (bCommit)
        {
            if (lNew == InAbsPath)
            {
                // Unchanged: nothing to do.
            }
            else if (!lWhy.IsEmpty())
            {
                OPAAX_LOG(LogResourceBrowserPanel, Warn, "Rename '{}' refused — {}", PathString::FileName(InAbsPath).ToString(), lWhy);
            }
            else
            {
                m_Pending = PendingFileAction{ EFileAction::Move, InAbsPath, lNew };
            }
        }

        if (bCommit || bCancel) { m_RenamingAbs = OpaaxString(); }
    }

    void ResourceBrowserPanel::DrawItemMenuEntries(const OpaaxString& InAbsPath, const bool bInFolder)
    {
        const bool        bEditable = IsEditable(InAbsPath);
        const OpaaxString lInto     = bInFolder ? InAbsPath : PathString::Parent(InAbsPath);

        if (ImGui::MenuItem("Rename", "F2", false, bEditable)) { BeginRename(); }
        if (!bInFolder && ImGui::MenuItem("Duplicate", "Ctrl+D"))
        {
            m_Pending = PendingFileAction{ EFileAction::Duplicate, InAbsPath, OpaaxString() };
        }

        ImGui::Separator();
        if (ImGui::MenuItem("Copy", "Ctrl+C", false, !bInFolder))
        {
            m_Pending = PendingFileAction{ EFileAction::Copy, InAbsPath, OpaaxString() };
        }
        if (ImGui::MenuItem("Cut", "Ctrl+X", false, bEditable))
        {
            m_Pending = PendingFileAction{ EFileAction::Cut, InAbsPath, OpaaxString() };
        }
        if (ImGui::MenuItem("Paste", "Ctrl+V", false, FileOps::IsInProject(m_Context, lInto)))
        {
            m_Pending = PendingFileAction{ EFileAction::Paste, OpaaxString(), lInto };
        }

        ImGui::Separator();
        if (ImGui::MenuItem("Delete", "Del", false, bEditable))
        {
            m_Pending = PendingFileAction{ EFileAction::Delete, InAbsPath, OpaaxString() };
        }

        if (!bEditable)
        {
            ImGui::Separator();
            ImGui::TextDisabled("Read-only: only the project's assets change.");
        }
    }

    void ResourceBrowserPanel::BeginFolderDrag(const OpaaxString& InAbsPath, const OpaaxString& InName)
    {
        // Only a folder that can move is dragged (a root, or the engine's content, is not).
        if (!IsEditable(InAbsPath) || !ImGui::BeginDragDropSource()) { return; }

        ImGui::SetDragDropPayload(k_FolderPayload, InAbsPath.CStr(), InAbsPath.GetLength());
        ImGui::Text("%s", InName.CStr());
        ImGui::EndDragDropSource();
    }

    void ResourceBrowserPanel::AcceptMoveDrop(const OpaaxString& InFolderAbs)
    {
        OpaaxString lDropped;

        // A file: the payload names it by asset path.
        if (OpaaxString lAssetPath; AcceptResourceDragPayload(ResourceTypeID::Get<AssetResource>(), lAssetPath))
        {
            lDropped = m_Context.Paths.AssetToAbsolute(lAssetPath);
        }

        if (ImGui::BeginDragDropTarget())
        {
            if (const ImGuiPayload* lPayload = ImGui::AcceptDragDropPayload(k_FolderPayload); lPayload != nullptr)
            {
                lDropped = OpaaxString(OpaaxStringView(static_cast<const char*>(lPayload->Data),
                                                       static_cast<Uint32>(lPayload->DataSize)));
            }
            ImGui::EndDragDropTarget();
        }

        if (lDropped.IsEmpty() || PathString::Parent(lDropped) == InFolderAbs || lDropped == InFolderAbs) { return; }

        // Read-only content is copied into the project; the project's own moves.
        if (!IsEditable(lDropped)) { m_Pending = PendingFileAction{ EFileAction::CopyInto, lDropped, InFolderAbs }; }
        else                       { m_Pending = PendingFileAction{ EFileAction::Move, lDropped, FileOps::FreePathIn(InFolderAbs, lDropped) }; }
    }

    void ResourceBrowserPanel::RunPendingAction()
    {
        const PendingFileAction lAction = m_Pending;
        m_Pending = PendingFileAction{};

        // Copying to the clipboard changes no file; everything else waits for Stop.
        constexpr const char* k_Verbs[] = { "", "Duplicate", "Move", "Copy", "Delete", "Copy", "Cut", "Paste", "New Folder" };
        if (lAction.Action != EFileAction::None && lAction.Action != EFileAction::Copy
            && !CanChangeFiles(k_Verbs[static_cast<Uint8>(lAction.Action)]))
        {
            return;
        }

        const EditorCommandRegistry& lCommands = m_Context.Extensions.Commands();

        switch (lAction.Action)
        {
            case EFileAction::None: break;
            case EFileAction::Duplicate:
                lCommands.Execute(Tags::EDITOR_COMMAND_DUPLICATE_FILE, m_Context, AssetPathParams{ lAction.AbsPath });
                break;
            case EFileAction::Move:
                lCommands.Execute(Tags::EDITOR_COMMAND_MOVE_FILE, m_Context, FileMoveParams{ lAction.AbsPath, lAction.Target });
                break;
            case EFileAction::CopyInto:
                FileOps::CopyInto(m_Context, lAction.AbsPath, lAction.Target);
                break;
            case EFileAction::Delete:
                lCommands.Execute(Tags::EDITOR_COMMAND_DELETE_FILE, m_Context, AssetPathParams{ lAction.AbsPath });
                break;
            case EFileAction::Copy:
            case EFileAction::Cut:
                lCommands.Execute(Tags::EDITOR_COMMAND_COPY_FILES, m_Context,
                                  FileListParams{ { lAction.AbsPath }, lAction.Action == EFileAction::Cut });
                break;
            case EFileAction::Paste:
                lCommands.Execute(Tags::EDITOR_COMMAND_PASTE_FILES, m_Context, FolderPathParams{ lAction.Target });
                break;
            case EFileAction::NewFolder:
                // Selected with its name ready to type, as in a file explorer.
                if (const OpaaxString lFolder = FileOps::NewFolder(m_Context, lAction.Target); !lFolder.IsEmpty())
                {
                    Select(lFolder, /*bInFolder*/ true);
                    BeginRename();
                }
                break;
        }
    }

    // =============================================================================
    // Folder colours
    // =============================================================================
    OpaaxString ResourceBrowserPanel::FolderColorsFile() const
    {
        return m_Context.EditorPathsOrNull != nullptr
             ? PathString::Join(m_Context.EditorPathsOrNull->EditorConfigsDir(), FolderColors::FILE_NAME)
             : OpaaxString();
    }

    void ResourceBrowserPanel::LoadFolderColors()
    {
        const OpaaxString lFile = FolderColorsFile();
        m_FolderColors = (!lFile.IsEmpty() && FileSystem::IsFile(lFile)) ? FolderColors::FromText(FileIO::ReadAllText(lFile))
                                                                          : TDynArray<FolderColors::Entry>();
    }

    Uint32 ResourceBrowserPanel::FolderTintOf(const OpaaxString& InAbsPath) const
    {
        if (m_FolderColors.empty() || !FileOps::IsInProject(m_Context, InAbsPath)) { return 0; }

        const FolderColors::Entry* lEntry = FolderColors::Find(m_FolderColors, m_Context.Paths.AbsoluteToAsset(InAbsPath));
        if (lEntry == nullptr) { return 0; }

        return IM_COL32((lEntry->Rgb >> 16) & 0xFF, (lEntry->Rgb >> 8) & 0xFF, lEntry->Rgb & 0xFF, 255);
    }

    void ResourceBrowserPanel::SetFolderColor(const OpaaxString& InAbsPath, const Uint32 InRgb, const bool bInClear)
    {
        const OpaaxString lFile  = FolderColorsFile();
        const OpaaxString lAsset = m_Context.Paths.AbsoluteToAsset(InAbsPath);
        if (lFile.IsEmpty() || lAsset.IsEmpty()) { return; }

        FolderColors::Set(m_FolderColors, lAsset, InRgb, bInClear);

        FileSystem::CreateDirectories(PathString::Parent(lFile));
        if (!FileIO::WriteAllText(lFile, FolderColors::ToText(m_FolderColors)))
        {
            OPAAX_LOG(LogResourceBrowserPanel, Warn, "Folder colours could not be written to '{}'", lFile.CStr());
            return;
        }

        OPAAX_LOG(LogResourceBrowserPanel, Info, "Folder '{}' {}", lAsset.CStr(),
                  bInClear ? OpaaxString("has no colour") : OpaaxString("is ") + FolderColors::ToHex(InRgb));
    }

    void ResourceBrowserPanel::DrawFolderColorMenu(const OpaaxString& InAbsPath)
    {
        // Only the project's folders: the file lives with the project.
        if (!IsEditable(InAbsPath) || FolderColorsFile().IsEmpty()) { return; }

        ImGui::Separator();
        if (!ImGui::BeginMenu("Colour")) { return; }

        const float lSwatch = ImGui::GetTextLineHeight();
        for (const FolderColors::Preset& lPreset : FolderColors::PRESETS)
        {
            const ImVec2 lAt = ImGui::GetCursorScreenPos();
            char         lLabel[48];
            CString::Format(lLabel, "      {}", lPreset.Name);   // room for the swatch drawn over the indent

            if (ImGui::MenuItem(lLabel)) { SetFolderColor(InAbsPath, lPreset.Rgb, /*bInClear*/ false); }

            ImGui::GetWindowDrawList()->AddRectFilled(
                lAt, ImVec2(lAt.x + lSwatch, lAt.y + lSwatch),
                IM_COL32((lPreset.Rgb >> 16) & 0xFF, (lPreset.Rgb >> 8) & 0xFF, lPreset.Rgb & 0xFF, 255), 3.f);
        }

        ImGui::Separator();
        if (ImGui::MenuItem("Clear", nullptr, false, FolderTintOf(InAbsPath) != 0))
        {
            SetFolderColor(InAbsPath, 0, /*bInClear*/ true);
        }

        ImGui::EndMenu();
    }

    // =============================================================================
    // Queries
    // =============================================================================
    OpaaxString ResourceBrowserPanel::FullPathOf(const ResourceFile& InFile, const ResourceRoot& InRoot) const
    {
        return InRoot.Label.ToString() + "/" + InFile.RelPath;
    }

    ResourceBrowserPanel::FileType ResourceBrowserPanel::FindType(const ResourceFile& InFile) const
    {
        FileType lType;

        // A file with an asset class is an asset, whatever its extension; any other file is unknown.
        if (InFile.AssetClass.IsValid())
        {
            lType.Format = m_Context.Engine.GetRegistries().Resources().FindByTypeId(ResourceTypeID::Get<AssetResource>());

            const auto lIt = m_AssetChrome.find(InFile.AssetClass.GetId());
            lType.Asset    = (lIt != m_AssetChrome.end()) ? &lIt->second : nullptr;
        }

        return lType;
    }

    TDynArray<Uint32> ResourceBrowserPanel::KindsOf(const ResourceFile& InFile) const
    {
        TDynArray<Uint32> lKinds;

        if (!InFile.AssetClass.IsValid())
        {
            return lKinds;
        }

        // The class, then each parent: a field for a base class accepts its subclasses.
        for (const ObjectClass* lClass = m_Context.Engine.GetRegistries().ObjectClasses().FindByName(InFile.AssetClass);
             lClass != nullptr; lClass = lClass->GetSuper())
        {
            lKinds.emplace_back(lClass->GetName().GetId());
        }

        return lKinds;
    }

    const char* ResourceBrowserPanel::LabelOf(const FileType& InType)
    {
        if (InType.Asset != nullptr)
        {
            return InType.Asset->Label.CStr();
        }

        return (InType.Format != nullptr) ? InType.Format->Format->Label : "Unknown type";
    }

    const char* ResourceBrowserPanel::GlyphOf(const FileType& InType)
    {
        if (InType.Asset != nullptr)
        {
            return InType.Asset->Glyph.CStr();
        }

        return (InType.Format != nullptr) ? k_AssetGlyph : k_UnknownGlyph;
    }

    // =============================================================================
    // Icons
    // =============================================================================
    OpaaxString ResourceBrowserPanel::ResolveIconPath(const OpaaxString& InIconRel) const
    {
        if (m_Context.EditorPathsOrNull == nullptr)
        {
            return OpaaxString();   // no editor space: glyph only
        }

        const OpaaxString lProjectIcon = m_Context.EditorPathsOrNull->EditorAssetToAbsolute(InIconRel);
        if (m_Context.FileSystem.IsPathExist(lProjectIcon))
        {
            return lProjectIcon;
        }

        return m_Context.EditorPathsOrNull->ToolAssetToAbsolute(InIconRel);
    }

    TAssetHandle<Texture2D> ResourceBrowserPanel::LoadIcon(const OpaaxString& InAbsPath) const
    {
        if (InAbsPath.IsEmpty())
        {
            return {};
        }

        return TAssetHandle<Texture2D>(m_Context.Resources.Load<AssetResource>(InAbsPath.CStr()), InAbsPath);
    }

    void ResourceBrowserPanel::LoadTypeIcons()
    {
        // Every class an asset file can hold: its label, glyph and icon, defaults included. Built at
        // startup: the registries are sealed, so the set is known now.
        const AssetTypeRegistry& lAssetTypes = m_Context.Extensions.AssetTypes();

        for (const ObjectClass* lClass :
             m_Context.Engine.GetRegistries().ObjectClasses().GetClassesOf(Asset::StaticClass(), /*bInConcreteOnly*/ true))
        {
            AssetChrome lChrome;
            lChrome.Label = lAssetTypes.LabelOf(*lClass);
            lChrome.Glyph = lAssetTypes.GlyphOf(*lClass);

            if (const FAssetActivate* lActivate = lAssetTypes.ActivateOf(*lClass))
            {
                lChrome.Activate = *lActivate;
            }

            const OpaaxString lIcon = lAssetTypes.IconOf(*lClass);
            lChrome.Icon = LoadIcon(lIcon.IsEmpty() ? OpaaxString() : ResolveIconPath(lIcon));

            m_AssetChrome.emplace(lClass->GetName().GetId(), Move(lChrome));
        }
    }

    void ResourceBrowserPanel::DrawNewAssetMenu(const OpaaxString& InFolderAbsPath)
    {
        // A folder first: what goes into it next.
        if (ImGui::MenuItem("New Folder", nullptr, false, FileOps::IsInProject(m_Context, InFolderAbsPath)))
        {
            m_Pending = PendingFileAction{ EFileAction::NewFolder, OpaaxString(), InFolderAbsPath };
        }

        // A game reads only its project's assets (and the engine's): elsewhere, nothing is offered.
        const bool bInAssets = !m_Context.Paths.AbsoluteToAsset(InFolderAbsPath).IsEmpty();

        if (!ImGui::BeginMenu("New Asset", bInAssets))
        {
            return;
        }

        const AssetTypeRegistry& lAssetTypes = m_Context.Extensions.AssetTypes();

        // A class read from files of its own is offered only when its type says how to make one (a UI canvas).
        TDynArray<const ObjectClass*> lClasses =
            m_Context.Engine.GetRegistries().ObjectClasses().GetClassesOf(Asset::StaticClass(), /*bInConcreteOnly*/ true);
        Algo::RemoveIf(lClasses, [&lAssetTypes](const ObjectClass* InClass)
        {
            return InClass->IsReadFromSourceFiles() && lAssetTypes.CreateOf(*InClass) == nullptr;
        });

        // Categories in the order their first class registered; a class without one sits at the top level.
        TDynArray<OpaaxString> lCategories;
        for (const ObjectClass* lClass : lClasses)
        {
            const OpaaxString lCategory = lAssetTypes.CategoryOf(*lClass);
            if (!lCategory.IsEmpty() && Algo::Find(lCategories, lCategory) == lCategories.end())
            {
                lCategories.emplace_back(lCategory);
            }
        }

        const auto lItem = [this, &InFolderAbsPath, &lAssetTypes](const ObjectClass& InClass)
        {
            if (ImGui::MenuItem(lAssetTypes.LabelOf(InClass).CStr()))
            {
                m_Context.Extensions.Commands().Execute(Tags::EDITOR_COMMAND_NEW_ASSET, m_Context,
                                                        NewAssetParams{ InFolderAbsPath, InClass.GetName() });
            }
        };

        for (const OpaaxString& lCategory : lCategories)
        {
            if (ImGui::BeginMenu(lCategory.CStr()))
            {
                for (const ObjectClass* lClass : lClasses)
                {
                    if (lAssetTypes.CategoryOf(*lClass) == lCategory) { lItem(*lClass); }
                }
                ImGui::EndMenu();
            }
        }

        for (const ObjectClass* lClass : lClasses)
        {
            if (lAssetTypes.CategoryOf(*lClass).IsEmpty()) { lItem(*lClass); }
        }

        if (lClasses.empty())
        {
            ImGui::TextDisabled("No asset class is registered.");
        }

        ImGui::EndMenu();
    }

    EditorImage ResourceBrowserPanel::IconOf(const FileType& InType) const
    {
        if (InType.Asset != nullptr)
        {
            const Texture2D* lAssetIcon = InType.Asset->Icon.Get();
            if (lAssetIcon != nullptr && lAssetIcon->GetTexture() != nullptr)
            {
                return m_Context.UIBackend.GetTextureImage(*lAssetIcon->GetTexture());
            }
        }

        return EditorImage{};
    }

    EditorImage ResourceBrowserPanel::TileImageOf(const ResourceFile& InFile, const FileType& InType) const
    {
        // An image file shows itself once something has loaded it. Find never loads, so scrolling a
        // folder loads nothing. The claim is held only for this frame.
        if (InFile.AssetClass == Texture2D::StaticClass().GetName())
        {
            const ResourceRef<AssetResource> lLoaded  = m_Context.Resources.Find<AssetResource>(InFile.AbsPath.CStr());
            const AssetResource*             lFound   = lLoaded.IsValid() ? lLoaded.Get() : nullptr;
            const Texture2D*                 lTexture = (lFound != nullptr) ? lFound->Get<Texture2D>() : nullptr;

            if (lTexture != nullptr && lTexture->GetTexture() != nullptr)
            {
                return m_Context.UIBackend.GetTextureImage(*lTexture->GetTexture());
            }
        }

        return IconOf(InType);
    }

    bool ResourceBrowserPanel::MatchesFilter(const ResourceFile& InFile) const
    {
        if (m_Filter.IsEmpty()) { return true; }

        return InFile.Name.ToLower().Find(m_Filter.ToLower().CStr()) != -1;
    }

    bool ResourceBrowserPanel::FolderHasMatch(const ResourceFolder& InFolder) const
    {
        for (const ResourceFile& lFile : InFolder.Files)
        {
            if (MatchesFilter(lFile)) { return true; }
        }

        for (const ResourceFolder& lChild : InFolder.Folders)
        {
            if (FolderHasMatch(lChild)) { return true; }
        }

        return false;
    }

    const ResourceRoot* ResourceBrowserPanel::ResolveTileRoot() const
    {
        if (m_TilePath.empty()) { return nullptr; }

        for (const ResourceRoot& lRoot : m_Roots)
        {
            if (lRoot.Label == m_TilePath[0]) { return &lRoot; }
        }

        return nullptr;
    }

    const ResourceFolder* ResourceBrowserPanel::ResolveTileFolder()
    {
        const ResourceRoot* lRoot = ResolveTileRoot();
        if (lRoot == nullptr)
        {
            m_TilePath.clear();   // the root no longer exists
            return nullptr;
        }

        const ResourceFolder* lFolder = &lRoot->Tree;
        Uint32                lValid  = 1;

        for (Uint32 i = 1; i < static_cast<Uint32>(m_TilePath.size()); ++i)
        {
            const ResourceFolder* lChild = nullptr;
            for (const ResourceFolder& lCandidate : lFolder->Folders)
            {
                if (lCandidate.Name == m_TilePath[i]) { lChild = &lCandidate; break; }
            }

            if (lChild == nullptr) { break; }

            lFolder = lChild;
            lValid  = i + 1;
        }

        // Stop at the first segment that no longer exists (a deleted folder).
        if (lValid < static_cast<Uint32>(m_TilePath.size()))
        {
            m_TilePath.resize(lValid);
        }

        return lFolder;
    }
}
