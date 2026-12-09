#include "Editor/Panels/LogPanel.h"

#include "Core/Log/Logger.h"

#include <imgui.h>

#include "Application/OpaaxApplication.h"
#include "Application/Services/ICommandRegistry.h"
#include "Application/Services/IPaths.h"
#include "Core/Algo/Algo.h"
#include "Core/IO/FileIO.h"
#include "Core/IO/FileSystem.h"
#include "Core/String/CString.h"
#include "DevConsole/DevConsole.h"
#include "Editor/Clipboard/EditorClipboard.h"
#include "Editor/EditorContext.h"

using namespace Opaax;
using namespace Opaax::Editor;

namespace
{
    /** The console's colours, so a line looks the same in both. Info keeps the theme's text colour. */
    ImVec4 LevelColour(const ELogLevel InLevel)
    {
        switch (InLevel)
        {
        case ELogLevel::Trace:    return ImVec4(0.55f, 0.55f, 0.55f, 1.f);
        case ELogLevel::Warn:     return ImVec4(1.f, 0.8f, 0.3f, 1.f);
        case ELogLevel::Error:    return ImVec4(1.f, 0.4f, 0.4f, 1.f);
        case ELogLevel::Critical: return ImVec4(1.f, 0.25f, 0.25f, 1.f);
        default:                  return ImGui::GetStyleColorVec4(ImGuiCol_Text);
        }
    }

    /** A level button's colour (its lines' colour). */
    ImVec4 LevelColour(const ELogLevelFilter InLevel)
    {
        switch (InLevel)
        {
        case ELogLevelFilter::Trace: return LevelColour(ELogLevel::Trace);
        case ELogLevelFilter::Warn:  return LevelColour(ELogLevel::Warn);
        case ELogLevelFilter::Error: return LevelColour(ELogLevel::Error);
        default:                     return LevelColour(ELogLevel::Info);
        }
    }

    size_t LevelIndex(const ELogLevel InLevel)
    {
        return static_cast<size_t>(ToLevelFilter(InLevel));
    }

    /** HH:MM:SS. */
    void FormatTime(const DateTime& InTime, char (&OutText)[16])
    {
        CString::Format(OutText, "{:02}:{:02}:{:02}", InTime.Hour, InTime.Minute, InTime.Second);
    }
}

namespace Opaax::Editor
{
    LogPanel::LogPanel(EditorContext& InContext)
        : m_Context(InContext)
    {
    }

    LogPanel::~LogPanel() = default;

    void LogPanel::DrawContents()
    {
        EnsureConsole();
        m_Console->Tick();

        PullNewLines();
        DrawToolbar();
        DrawLines();
        DrawCommandLine();
        HandleSelectionKeys();
    }

    void LogPanel::Shutdown()
    {
        m_Console.reset();
    }

    void LogPanel::EnsureConsole()
    {
        if (m_Console != nullptr)
        {
            return;
        }

        // Only the history and the runner are used: the panel takes the text, and no key opens it.
        ConsoleSettings lSettings;
        lSettings.ToggleKey = EKeyCode::None;
        m_Console = MakeUnique<DevConsole>(OpaaxApplication::GetAppService<ICommandRegistry>(), lSettings);
        // A line of the log each: the table's rows are one line tall.
        m_Console->SetEcho([](const EDevConsoleRow InKind, const OpaaxString& InText)
        {
            Uint32 lStart = 0;
            for (Uint32 lAt = 0; lAt <= InText.GetLength(); ++lAt)
            {
                if (lAt == InText.GetLength() || InText[lAt] == '\n')
                {
                    Logger::Get().Log(ToLogLevel(InKind), LogDevConsole, InText.SubString(lStart, lAt - lStart).View());
                    lStart = lAt + 1;
                }
            }
        });

        m_HistoryPath = OpaaxApplication::GetAppService<IPaths>().UserDir() + "/" + HISTORY_FILE;
        if (FileSystem::IsFile(m_HistoryPath))
        {
            m_Console->GetHistory().FromText(FileIO::ReadAllText(m_HistoryPath));
        }
    }

    void LogPanel::DrawCommandLine()
    {
        constexpr ImGuiInputTextFlags lFlags = ImGuiInputTextFlags_EnterReturnsTrue
                                             | ImGuiInputTextFlags_CallbackCompletion
                                             | ImGuiInputTextFlags_CallbackHistory;

        if (m_bRefocusLine)
        {
            ImGui::SetKeyboardFocusHere();
            m_bRefocusLine = false;
        }

        ImGui::SetNextItemWidth(-1.f);
        if (ImGui::InputTextWithHint("##command", "Command (help lists them, Tab completes, Up for the last ones)",
                                     m_CommandBuffer, sizeof(m_CommandBuffer), lFlags, &LogPanel::OnCommandLineEdit, this))
        {
            const OpaaxString lLine(m_CommandBuffer);
            m_CommandBuffer[0] = '\0';
            m_Console->Submit(lLine);
            m_bRefocusLine = true;   // Enter leaves the field: the next line goes in at once

            if (m_Console->ConsumeHistoryChanged()
                && !FileIO::WriteAllTextAtomic(m_HistoryPath, m_Console->GetHistory().ToText()))
            {
                OPAAX_LOG(LogDevConsole, Warn, "The command line's history could not be saved to '{}'", m_HistoryPath.CStr());
            }
        }
    }

    int LogPanel::OnCommandLineEdit(ImGuiInputTextCallbackData* InData)
    {
        LogPanel&           lPanel = *static_cast<LogPanel*>(InData->UserData);
        DevConsoleLineEdit& lLine  = lPanel.m_Console->GetLine();

        // The field's text, its caret in characters.
        const OpaaxString lText(InData->Buf);
        lLine.SetText(OpaaxString(lText.SubString(0, static_cast<Uint32>(InData->CursorPos))));
        const Uint32 lCaret = lLine.GetCaret();
        lLine.SetText(lText);
        lLine.SetCaret(lCaret);

        if (InData->EventFlag == ImGuiInputTextFlags_CallbackCompletion)
        {
            lPanel.m_Console->Complete();
        }
        else if (InData->EventFlag == ImGuiInputTextFlags_CallbackHistory)
        {
            OpaaxString lWalked;
            const bool  bWalked = InData->EventKey == ImGuiKey_UpArrow
                                ? lPanel.m_Console->GetHistory().Up(lText, lWalked)
                                : lPanel.m_Console->GetHistory().Down(lWalked);
            if (!bWalked)
            {
                return 0;
            }
            lLine.SetText(lWalked);
        }

        const OpaaxString lNew = lLine.GetText();
        InData->DeleteChars(0, InData->BufTextLen);
        InData->InsertChars(0, lNew.CStr());
        InData->CursorPos = static_cast<int>(lLine.GetTextBeforeCaret().GetLength());
        return 0;
    }

    void LogPanel::PullNewLines()
    {
        m_Incoming.clear();
        m_LastSequence = Logger::Get().CopyHistorySince(m_LastSequence, m_Incoming);

        if (m_Incoming.empty()) { return; }

        // The Logger dropped lines this panel never saw: start over from the new lines (m_Entries must
        // stay contiguous for EntryAt).
        if (!m_Entries.empty() && m_Incoming.front().Sequence != m_Entries.back().Sequence + 1)
        {
            ClearLines();
        }

        for (LogEntry& lEntry : m_Incoming)
        {
            ++m_LevelCounts[LevelIndex(lEntry.Level)];
            NoteCategory(lEntry.Category);

            if (m_Filter.Passes(lEntry))
            {
                m_Shown.push_back(lEntry.Sequence);
            }

            m_Entries.push_back(Move(lEntry));
        }

        while (m_Entries.size() > MAX_LINES)
        {
            const LogEntry& lOldest = m_Entries.front();

            --m_LevelCounts[LevelIndex(lOldest.Level)];

            if (!m_Shown.empty() && m_Shown.front() == lOldest.Sequence)
            {
                m_Shown.pop_front();
            }

            m_Entries.pop_front();
        }
    }

    void LogPanel::DrawToolbar()
    {
        if (ImGui::Button("Clear"))
        {
            ClearLines();
        }

        bool bFilterChanged = false;

        for (size_t lLevel = 0; lLevel < LEVEL_COUNT; ++lLevel)
        {
            ImGui::SameLine();
            bFilterChanged |= DrawLevelToggle(static_cast<ELogLevelFilter>(lLevel));
        }

        ImGui::SameLine();
        bFilterChanged |= DrawCategoryFilter();

        ImGui::SameLine();
        ImGui::SetNextItemWidth(220.f);
        if (ImGui::InputTextWithHint("##search", "Search messages", m_SearchBuffer, sizeof(m_SearchBuffer)))
        {
            m_Filter.Search = m_SearchBuffer;
            bFilterChanged  = true;
        }

        ImGui::SameLine();
        ImGui::TextDisabled("%u / %u lines", static_cast<Uint32>(m_Shown.size()), static_cast<Uint32>(m_Entries.size()));

        if (bFilterChanged)
        {
            Refilter();
        }
    }

    bool LogPanel::DrawCategoryFilter()
    {
        const size_t lHidden = m_Filter.HiddenCategories.size();

        char lPreview[48];
        if (lHidden == 0) { CString::Format(lPreview, "All categories"); }
        else              { CString::Format(lPreview, "Categories ({} hidden)", lHidden); }

        ImGui::SetNextItemWidth(180.f);
        if (!ImGui::BeginCombo("##categories", lPreview, ImGuiComboFlags_HeightLarge))
        {
            return false;
        }

        bool bChanged = false;

        if (ImGui::SmallButton("All"))
        {
            m_Filter.HiddenCategories.clear();
            bChanged = true;
        }
        ImGui::SameLine();
        if (ImGui::SmallButton("None"))
        {
            m_Filter.HiddenCategories.insert(m_Categories.begin(), m_Categories.end());
            bChanged = true;
        }
        ImGui::Separator();

        // Checkboxes, not Selectables: a click toggles and keeps the dropdown open.
        for (const OpaaxStringID lCategory : m_Categories)
        {
            bool bShown = m_Filter.IsShown(lCategory);
            if (ImGui::Checkbox(lCategory.CStr(), &bShown))
            {
                if (bShown) { m_Filter.HiddenCategories.erase(lCategory); }
                else        { m_Filter.HiddenCategories.insert(lCategory); }
                bChanged = true;
            }
        }

        ImGui::EndCombo();
        return bChanged;
    }

    void LogPanel::NoteCategory(const OpaaxStringID InCategory)
    {
        const auto lByName = [](const OpaaxStringID InA, const OpaaxStringID InB)
        {
            return CString::Compare(InA.CStr(), InB.CStr()) < 0;
        };

        const auto lAt = Algo::LowerBound(m_Categories, InCategory, lByName);
        if (lAt == m_Categories.end() || *lAt != InCategory)
        {
            m_Categories.insert(lAt, InCategory);
        }
    }

    bool LogPanel::DrawLevelToggle(const ELogLevelFilter InLevel)
    {
        const size_t lIndex = static_cast<size_t>(InLevel);
        bool&        bShown = m_Filter.ShowLevel[lIndex];

        // Off looks off: dimmed text. The "###" id keeps the button the same widget while its count changes.
        ImGui::PushStyleColor(ImGuiCol_Text, bShown ? LevelColour(InLevel) : ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
        if (!bShown)
        {
            ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_FrameBg));
        }

        char lLabel[48];
        CString::Format(lLabel, "{} {}###level{}", ToString(InLevel), m_LevelCounts[lIndex], lIndex);
        const bool bClicked = ImGui::Button(lLabel);

        ImGui::PopStyleColor(bShown ? 1 : 2);

        if (bClicked)
        {
            bShown = !bShown;
        }
        return bClicked;
    }

    void LogPanel::DrawLines()
    {
        constexpr ImGuiTableFlags lFlags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg
                                         | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable;

        // The command line goes under the table.
        if (!ImGui::BeginTable("##lines", 4, lFlags, ImVec2(0.f, -ImGui::GetFrameHeightWithSpacing())))
        {
            return;
        }

        ImGui::TableSetupScrollFreeze(0, 1);
        ImGui::TableSetupColumn("Time",    ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("00:00:00").x);
        ImGui::TableSetupColumn("Level",    ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("critical").x);
        ImGui::TableSetupColumn("Category", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize("OpaaxApplication").x);
        ImGui::TableSetupColumn("Message",  ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();

        // Read before this frame's rows are added: at the bottom last frame = follow new lines.
        const bool bFollow = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();

        ImGuiListClipper lClipper;
        lClipper.Begin(static_cast<int>(m_Shown.size()));
        while (lClipper.Step())
        {
            for (int lRow = lClipper.DisplayStart; lRow < lClipper.DisplayEnd; ++lRow)
            {
                const LogEntry& lEntry = EntryAt(m_Shown[static_cast<size_t>(lRow)]);

                char lTime[16];
                FormatTime(lEntry.Time, lTime);

                ImGui::TableNextRow();
                ImGui::PushStyleColor(ImGuiCol_Text, LevelColour(lEntry.Level));

                // The time cell is the row's selectable, spanning every column.
                ImGui::TableSetColumnIndex(0);
                ImGui::PushID(static_cast<int>(lEntry.Sequence));
                if (ImGui::Selectable(lTime, m_Selection.Contains(lEntry.Sequence),
                                      ImGuiSelectableFlags_SpanAllColumns | ImGuiSelectableFlags_AllowOverlap))
                {
                    const ImGuiIO& lIO = ImGui::GetIO();
                    m_Selection.Click(lEntry.Sequence, lIO.KeyCtrl, lIO.KeyShift, m_Shown);
                }
                DrawLineContextMenu(lEntry.Sequence);
                ImGui::PopID();

                ImGui::TableSetColumnIndex(1);
                ImGui::TextUnformatted(LogLevelLabel(lEntry.Level));
                ImGui::TableSetColumnIndex(2);
                ImGui::TextUnformatted(lEntry.Category.CStr());
                ImGui::TableSetColumnIndex(3);
                ImGui::TextUnformatted(lEntry.Message.CStr());

                ImGui::PopStyleColor();
            }
        }

        if (bFollow)
        {
            ImGui::SetScrollHereY(1.f);
        }

        ImGui::EndTable();
    }

    void LogPanel::Refilter()
    {
        m_Shown.clear();

        for (const LogEntry& lEntry : m_Entries)
        {
            if (m_Filter.Passes(lEntry))
            {
                m_Shown.push_back(lEntry.Sequence);
            }
        }

        // What the filter now hides is no longer selected (a copy takes only what can be seen).
        m_Selection.Retain(m_Shown);
    }

    void LogPanel::ClearLines()
    {
        m_Selection.Clear();
        m_Entries.clear();
        m_Shown.clear();
        m_LevelCounts.fill(0);
    }

    void LogPanel::CopyLines(const TDynArray<Uint64>& InSequences)
    {
        if (InSequences.empty()) { return; }

        OpaaxString lText;
        for (const Uint64 lSequence : InSequences)
        {
            lText += LogLineText(EntryAt(lSequence));
            lText += "\n";
        }

        m_Context.Clipboard.SetText(lText);
    }

    void LogPanel::HandleSelectionKeys()
    {
        // The command line copies its own text: only act when no text field has the keyboard.
        if (!ImGui::IsWindowFocused(ImGuiFocusedFlags_RootAndChildWindows) || ImGui::GetIO().WantTextInput)
        {
            return;
        }

        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_C)) { CopyLines(m_Selection.InOrder(m_Shown)); }
        if (ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey_A)) { m_Selection.SelectAll(m_Shown); }
    }

    void LogPanel::DrawLineContextMenu(const Uint64 InSequence)
    {
        if (!ImGui::BeginPopupContextItem("##line")) { return; }

        // A right-click outside the selection selects that line, as in a file explorer.
        if (!m_Selection.Contains(InSequence)) { m_Selection.Click(InSequence, false, false, m_Shown); }

        if (ImGui::MenuItem("Copy", "Ctrl+C", false, m_Selection.Count() > 0))
        {
            CopyLines(m_Selection.InOrder(m_Shown));
        }
        if (ImGui::MenuItem("Copy All Shown"))
        {
            CopyLines(TDynArray<Uint64>(m_Shown.begin(), m_Shown.end()));
        }
        ImGui::Separator();
        if (ImGui::MenuItem("Select All", "Ctrl+A")) { m_Selection.SelectAll(m_Shown); }

        ImGui::EndPopup();
    }

    const LogEntry& LogPanel::EntryAt(const Uint64 InSequence) const
    {
        return m_Entries[static_cast<size_t>(InSequence - m_Entries.front().Sequence)];
    }
}
