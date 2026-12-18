#pragma once

#include "Editor/Assets/IAssetEditor.h"
#include "Online/OnlineTypes.h"

namespace Opaax
{
    class AchievementSchema;
}

namespace Opaax::Editor
{
    struct EditorContext;

    // =============================================================================
    // AchievementSchemaEditor — an AchievementSchema's window: its problems, then two tabs. Fields: the
    //   lists. Store pages: each field a store's portal asks for (Steam's "New Stat" and "New Achievement"
    //   forms), with a button that copies it, so what is typed there is the game's own name.
    // =============================================================================
    class AchievementSchemaEditor final : public IAssetEditor
    {
    public:
        explicit AchievementSchemaEditor(EditorContext& InContext) : m_Context(InContext) {}

        //~Begin IAssetEditor interface
        void DrawContents(AssetDocument& InDocument) override;
        nlohmann::json DescribeView() const override;
        Vector2F GetDefaultSize() const override { return { 560.f, 680.f }; }
        //~End IAssetEditor interface

        /** Puts InText on the clipboard and logs what was copied: the window's buttons and automation. */
        static void Copy(EditorContext& InContext, const OpaaxString& InWhat, const OpaaxString& InText);

    private:
        void DrawProblems(const AchievementSchema& InSchema);
        void DrawStorePages(const AchievementSchema& InSchema);

        /** One line: the field's name, its value, and a Copy button. */
        void DrawField(const char* InLabel, const OpaaxString& InValue, const OpaaxString& InWhat);

        EditorContext& m_Context;
        EOnlineBackend m_Store            = EOnlineBackend::Steam;
        OpaaxString    m_LastCopied;               // shown under the buttons, and in DescribeView
        bool           m_bStorePagesShown = false; // the tab drawn last frame
    };
}
