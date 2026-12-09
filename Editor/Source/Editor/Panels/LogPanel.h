#pragma once

#include "Core/Log/LogHistory.h"
#include "Editor/Panels/IEditorPanel.h"
#include "Editor/Panels/LogFilter.h"
#include "Editor/Panels/LogSelection.h"

#include "Core/OpaaxTypes.h"
#include "Core/String/OpaaxString.hpp"

struct ImGuiInputTextCallbackData;

namespace Opaax
{
    class DevConsole;
}

namespace Opaax::Editor
{
    struct EditorContext;

    // =============================================================================
    // LogPanel — the log inside the editor. Reads Logger::CopyHistorySince, so it shows the same
    //   lines as the console and the file, boot lines included.
    //   Keeps its own copy (Clear only empties it). Filtering is incremental: new lines are tested
    //   once; only a filter change re-tests every line. m_Entries is contiguous in sequence.
    //   Under the lines, a command line: the dev console's (DevConsole), in Edit and in Play. What
    //   it prints goes to the log; its history is kept in <UserDir>/Console/EditorHistory.txt.
    //   Lines can be selected (click, Shift, Ctrl) and copied as text (Ctrl+C, or the right-click menu).
    // =============================================================================
    class LogPanel final : public IEditorPanel
    {
        // =============================================================================
        // Statics
        // =============================================================================
    public:
        OPAAX_EDITOR_PANEL_NAME(Log);

        /** Maximum lines shown (also what the editor asks the Logger to keep). */
        static constexpr Uint32 MAX_LINES = 4096;

        /** The command line's history, under the user's folder. */
        static constexpr const char* HISTORY_FILE = "Console/EditorHistory.txt";

        // =============================================================================
        // Ctor - Dtor
        // =============================================================================
    public:
        explicit LogPanel(EditorContext& InContext);
        ~LogPanel() override;

        // =============================================================================
        // Copy delete
        // =============================================================================
        LogPanel(const LogPanel&)            = delete;
        LogPanel& operator=(const LogPanel&) = delete;

        // =============================================================================
        // Functions
        // =============================================================================
    private:
        /** Appends the lines logged since last frame, dropping the oldest past MAX_LINES. */
        void PullNewLines();

        /** Clear, level buttons, categories, search. Refilters when one of them changed. */
        void DrawToolbar();

        /** The Categories dropdown: All / None, then one checkbox per category. @return True if changed */
        bool DrawCategoryFilter();

        /** Adds InCategory to m_Categories (sorted by name) the first time it is seen. */
        void NoteCategory(OpaaxStringID InCategory);

        /** One level's button, "Warn 3". @return True if clicked */
        bool DrawLevelToggle(ELogLevelFilter InLevel);

        /** Time | Level | Category | Message, clipped to the visible rows, following the bottom when there. */
        void DrawLines();

        /** Rebuilds m_Shown from every line (the filter changed). */
        void Refilter();

        /** Empties the panel's copy (never the Logger's). */
        void ClearLines();

        /** The command line under the lines: Enter runs it, Tab completes, Up and Down walk the history. */
        void DrawCommandLine();

        /** Made on first draw, once the app's command registry is there. */
        void EnsureConsole();

        /** Tab, Up and Down inside the command line's text field. */
        static int OnCommandLineEdit(ImGuiInputTextCallbackData* InData);

        const LogEntry& EntryAt(Uint64 InSequence) const;

        /** The lines InSequences name, one per line, on the clipboard. */
        void CopyLines(const TDynArray<Uint64>& InSequences);

        /** Ctrl+C and Ctrl+A while the panel has focus and no text field has the keyboard. */
        void HandleSelectionKeys();

        /** A line's right-click menu: Copy, Copy All Shown, Select All. */
        void DrawLineContextMenu(Uint64 InSequence);

        // =============================================================================
        // Override
        // =============================================================================
    public:
        //~Begin IEditorPanel interface
        void Startup()     override {}
        void OnPreRender() override {}
        void DrawContents() override;
        void Shutdown()    override;

        PanelWindowStyle GetWindowStyle() const override { return { { 720.f, 260.f } }; }
        //~End IEditorPanel interface

        // =============================================================================
        // Members
        // =============================================================================
    private:
        static constexpr size_t LEVEL_COUNT = static_cast<size_t>(ELogLevelFilter::Count);

        EditorContext& m_Context;

        /** The selected lines, copied by Ctrl+C. */
        LogSelection   m_Selection;

        /** Contiguous in sequence. */
        TDeque<LogEntry> m_Entries;

        /** Sequences of the lines that pass m_Filter, oldest first. */
        TDeque<Uint64>   m_Shown;

        /** Lines per level button (all of them, whatever the filter). */
        TFixedArray<Uint32, LEVEL_COUNT> m_LevelCounts{};

        LogFilter            m_Filter;

        /**
         * Every category seen, sorted by name (the dropdown's rows). Kept by Clear.
         */
        TDynArray<OpaaxStringID> m_Categories;

        /** ImGui edits this; m_Filter.Search is its copy. */
        char                 m_SearchBuffer[128] = {};

        /** Reused every frame, so copying from the Logger allocates nothing when idle. */
        TDynArray<LogEntry>  m_Incoming;

        Uint64               m_LastSequence = 0;

        TUniquePtr<DevConsole> m_Console;
        OpaaxString            m_HistoryPath;
        char                   m_CommandBuffer[1024] = {};
        bool                   m_bRefocusLine = false;
    };
}
