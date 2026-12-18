#include "Editor/Assets/Editors/AchievementSchemaEditor.h"

#include <imgui.h>

#include "Achievements/AchievementStorePage.h"
#include "Achievements/Assets/AchievementSchema.h"
#include "Editor/Assets/AssetDocument.hpp"
#include "Editor/Assets/AssetEditors.h"
#include "Editor/Assets/PropertyAssetEditor.h"
#include "Editor/Clipboard/EditorClipboard.h"
#include "Editor/EditorContext.h"
#include "Editor/UI/IEditorWidgets.h"

namespace Opaax::Editor
{
    using namespace AchievementStorePage;

    void AchievementSchemaEditor::Copy(EditorContext& InContext, const OpaaxString& InWhat, const OpaaxString& InText)
    {
        InContext.Clipboard.SetText(InText);
        OPAAX_LOG(LogAssetEditors, Info, "Copied {} for a store page", InWhat.CStr());
    }

    void AchievementSchemaEditor::DrawContents(AssetDocument& InDocument)
    {
        const AchievementSchema* lSchema = Cast<AchievementSchema>(InDocument.GetAsset());
        if (lSchema == nullptr)
        {
            PropertyAssetEditor::DrawProperties(m_Context, InDocument);
            return;
        }

        // The problems stay in sight on both tabs: a name a store refuses matters on either.
        DrawProblems(*lSchema);

        if (ImGui::BeginTabBar("Schema"))
        {
            if (ImGui::BeginTabItem("Fields"))
            {
                m_bStorePagesShown = false;
                if (ImGui::BeginChild("Fields"))
                {
                    PropertyAssetEditor::DrawProperties(m_Context, InDocument);
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }

            if (ImGui::BeginTabItem("Store pages"))
            {
                m_bStorePagesShown = true;
                if (ImGui::BeginChild("Store pages"))
                {
                    DrawStorePages(*lSchema);
                }
                ImGui::EndChild();
                ImGui::EndTabItem();
            }
            ImGui::EndTabBar();
        }
    }

    void AchievementSchemaEditor::DrawProblems(const AchievementSchema& InSchema)
    {
        const TDynArray<OpaaxString> lProblems = InSchema.GetProblems();
        if (lProblems.empty())
        {
            m_Context.Widgets.TextDisabled("No problem: every name is one the stores take.");
            return;
        }

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.7f, 0.25f, 1.f));
        for (const OpaaxString& lProblem : lProblems)
        {
            ImGui::TextWrapped("%s", lProblem.CStr());
        }
        ImGui::PopStyleColor();
    }

    void AchievementSchemaEditor::DrawField(const char* InLabel, const OpaaxString& InValue, const OpaaxString& InWhat)
    {
        ImGui::TableNextRow();
        ImGui::TableNextColumn();
        ImGui::TextDisabled("%s", InLabel);
        ImGui::TableNextColumn();
        ImGui::TextWrapped("%s", InValue.IsEmpty() ? "-" : InValue.CStr());
        ImGui::TableNextColumn();

        if (InValue.IsEmpty())
        {
            return;
        }

        ImGui::PushID(InLabel);
        if (ImGui::SmallButton("Copy"))
        {
            Copy(m_Context, InWhat, InValue);
            m_LastCopied = InWhat;
        }
        ImGui::PopID();
    }

    void AchievementSchemaEditor::DrawStorePages(const AchievementSchema& InSchema)
    {
        IEditorWidgets& lWidgets = m_Context.Widgets;

        // The stores with a portal to fill; each new store's backend adds its own.
        if (lWidgets.BeginCombo("Store", ToString(m_Store)))
        {
            for (const EOnlineBackend lStore : TEnumValues<EOnlineBackend>::Values)
            {
                if (HasPortal(lStore) && lWidgets.Selectable(ToString(lStore), lStore == m_Store))
                {
                    m_Store = lStore;
                }
            }
            lWidgets.EndCombo();
        }

        if (lWidgets.Button("Copy all as a checklist", 0.f,
                            "Every stat and achievement as tables, in the order of the store's forms.\n"
                            "Keep it beside the browser to check each page."))
        {
            Copy(m_Context, OpaaxString("the checklist"), Checklist(InSchema.Stats, InSchema.Achievements, m_Store));
            m_LastCopied = OpaaxString("the checklist");
        }
        lWidgets.TextDisabled(m_LastCopied.IsEmpty() ? "Nothing copied yet."
                                                     : OpaaxString::Format("Copied {}.", m_LastCopied.CStr()).CStr());

        constexpr ImGuiTableFlags TABLE_FLAGS = ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_RowBg;

        // Stats first: an achievement's progress stat must exist on the page before it is named there.
        ImGui::SeparatorText("Stats (\"New Stat\")");
        for (const StatDefinition& lStat : InSchema.Stats)
        {
            ImGui::PushID(lStat.Id.CStr());
            if (ImGui::BeginTable("Stat", 3, TABLE_FLAGS))
            {
                const OpaaxString lName = StatApiName(lStat, m_Store);
                DrawField("API Name", lName, OpaaxString::Format("stat {}'s API Name", lStat.Id.CStr()));
                ImGui::EndTable();
            }
            ImGui::TextDisabled("Type INT, Set By Client, Increment Only %s, Default 0.",
                                IsIncrementOnly(lStat.Aggregation) ? "ticked" : "not ticked");
            ImGui::PopID();
        }

        ImGui::SeparatorText("Achievements (\"New Achievement\")");
        for (const AchievementDefinition& lAchievement : InSchema.Achievements)
        {
            ImGui::PushID(lAchievement.Id.CStr());
            ImGui::TextUnformatted(lAchievement.Id.IsEmpty() ? "(no id)" : lAchievement.Id.CStr());

            const auto lField = [&](const EAchievementField InField)
            {
                return AchievementFieldText(lAchievement, InSchema.Stats, m_Store, InField);
            };
            const auto lWhat = [&](const char* InField)
            {
                return OpaaxString::Format("{}'s {}", lAchievement.Id.CStr(), InField);
            };

            if (ImGui::BeginTable("Achievement", 3, TABLE_FLAGS))
            {
                DrawField("API Name",      lField(EAchievementField::ApiName),      lWhat("API Name"));
                DrawField("Display Name",  lField(EAchievementField::DisplayName),  lWhat("Display Name"));
                DrawField("Description",   lField(EAchievementField::Description),  lWhat("Description"));
                DrawField("Progress Stat", lField(EAchievementField::ProgressStat), lWhat("Progress Stat"));
                ImGui::EndTable();
            }

            // What the page asks for that is not text: ticked or picked by hand.
            const bool bProgress = !lField(EAchievementField::ProgressStat).IsEmpty();
            ImGui::TextDisabled("Hidden %s, Set By Client%s.", lAchievement.bHidden ? "ticked" : "not ticked",
                                bProgress ? OpaaxString::Format(", progress from 0 to {}", lAchievement.Target).CStr() : "");
            ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
            ImGui::TextWrapped("Icons: upload the achieved one (256x256 PNG), then Generate the grey one.");
            ImGui::PopStyleColor();
            ImGui::Spacing();
            ImGui::PopID();
        }
    }

    nlohmann::json AchievementSchemaEditor::DescribeView() const
    {
        return nlohmann::json{ { "tab", m_bStorePagesShown ? "Store pages" : "Fields" },
                               { "store", ToString(m_Store) },
                               { "lastCopied", m_LastCopied.CStr() } };
    }
}
