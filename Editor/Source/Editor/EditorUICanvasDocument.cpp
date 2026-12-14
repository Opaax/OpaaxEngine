#include "Editor/EditorUICanvasDocument.h"

#include "Application/OpaaxApplication.h"
#include "Application/Services/IEngine.h"
#include "Application/Services/IDates.h"
#include "Application/Services/IPaths.h"
#include "Core/String/OpaaxPathString.h"
#include "UI/UICanvasFile.h"
#include "UI/UIWidget.h"
#include "UI/UIWidgetNames.h"
#include "Object/ObjectClassRegistry.h"

namespace Opaax::Editor
{
    bool EditorUICanvasDocument::Open(const OpaaxString& InAbsPath, const ObjectClassRegistry& InClasses)
    {
        UICanvasFile::UICanvasDoc lDoc;

        if (!UICanvasFile::Load(InAbsPath, InClasses, lDoc))
        {
            return false;   // UICanvasFile logged why; the previous document stays open
        }

        SetPreviewPlaying(false);   // the next document opens still

        // The app's dates: a date a test pinned shows in the preview too.
        m_Canvas.SetDates(&OpaaxApplication::GetAppService<IDates>().GetSource());
        m_Canvas.SetReferenceHeight(lDoc.ReferenceHeight);

        // The file's root itself, as the game mounts it: its type, rect and modifiers are the file's.
        UIWidget* const lRoot = UIAuthoredTree::Mount(m_Canvas.Root(), Move(lDoc.Root));

        m_AbsPath = InAbsPath;
        m_Selected.reset();
        m_Baseline = Serialize();

        OPAAX_LOG(LogEditorUICanvasDocument, Info, "Opened '{}'", InAbsPath.CStr());

        // UIWidget::FindByName takes the first match: a shared name hides a widget from game code.
        for (const OpaaxString& lName : lRoot != nullptr ? UIWidgetNames::FindDuplicates(*lRoot) : TDynArray<OpaaxString>{})
        {
            OPAAX_LOG(LogEditorUICanvasDocument, Warn,
                      "'{}' has several widgets named '{}': FindByName finds only the first. Rename them apart.",
                      InAbsPath.CStr(), lName.CStr());
        }
        return true;
    }

    void EditorUICanvasDocument::SetPreviewPlaying(const bool bInPlaying)
    {
        if (bInPlaying == m_bPreviewPlaying)
        {
            return;
        }

        m_bPreviewPlaying = bInPlaying;
        if (bInPlaying)
        {
            // As when the game mounts it: ticked, with sounds, then shown (its Show tweens play).
            IEngine& lEngine = OpaaxApplication::GetAppService<IEngine>();
            m_Audio = MakeUnique<UIAudioPlayer>(lEngine.GetAudio(), lEngine.GetResources(),
                                                OpaaxApplication::GetAppService<IPaths>());
            m_Canvas.SetAudio(&*m_Audio);
            m_Canvas.SetTicked(true);
            m_Canvas.Root().Show();
        }
        else
        {
            m_Canvas.ResetRuntime();
            m_Canvas.SetTicked(false);
            m_Canvas.SetAudio(nullptr);   // the document is silent while it is edited
            m_Audio.reset();              // and holds no clip: the next play loads them again
        }
    }

    void EditorUICanvasDocument::Close()
    {
        SetPreviewPlaying(false);

        UIAuthoredTree::Clear(m_Canvas.Root());

        m_AbsPath.Clear();
        m_Baseline.Clear();
        m_Selected.reset();
    }

    void EditorUICanvasDocument::MarkSaved()
    {
        m_Baseline = Serialize();
    }

    bool EditorUICanvasDocument::RestoreFrom(const OpaaxString& InText, const ObjectClassRegistry& InClasses)
    {
        UICanvasFile::UICanvasDoc lDoc;

        if (!UICanvasFile::Deserialize(InText, InClasses, lDoc))
        {
            return false;
        }

        m_Canvas.SetReferenceHeight(lDoc.ReferenceHeight);
        UIAuthoredTree::Mount(m_Canvas.Root(), Move(lDoc.Root));

        // The tree was replaced; the path may still be valid (Resolve returns null if not).
        return true;
    }

    OpaaxString EditorUICanvasDocument::FileName() const
    {
        return m_AbsPath.IsEmpty() ? OpaaxString() : PathString::FileName(m_AbsPath).ToString();
    }

    OpaaxString EditorUICanvasDocument::Serialize() const
    {
        // The file's root, as loaded and edited; the canvas's own root is not in the file. Empty: no root.
        if (const UIWidget* const lRoot = FileRoot())
        {
            return UICanvasFile::Serialize(*lRoot, m_Canvas.GetReferenceHeight());
        }

        UICanvasFile::UICanvasDoc lEmpty;
        lEmpty.ReferenceHeight = m_Canvas.GetReferenceHeight();
        return UICanvasFile::Serialize(lEmpty);
    }

    UIWidget* EditorUICanvasDocument::SetFileRoot(TStrongObjectPtr<UIWidget> InRoot)
    {
        return UIAuthoredTree::Mount(m_Canvas.Root(), Move(InRoot));
    }

    bool EditorUICanvasDocument::IsDirty() const
    {
        return IsOpen() && Serialize() != m_Baseline;
    }

    UIWidget* EditorUICanvasDocument::SelectedWidget()
    {
        return m_Selected.has_value() ? Resolve(*m_Selected) : nullptr;
    }

    const UIWidget* EditorUICanvasDocument::SelectedWidget() const
    {
        return m_Selected.has_value() ? Resolve(*m_Selected) : nullptr;
    }

    UIWidget* EditorUICanvasDocument::Resolve(const UIWidgetPath& InPath)
    {
        UIWidget* const lRoot = FileRoot();
        return lRoot != nullptr ? UIAuthoredTree::Resolve(*lRoot, InPath) : nullptr;
    }

    const UIWidget* EditorUICanvasDocument::Resolve(const UIWidgetPath& InPath) const
    {
        const UIWidget* const lRoot = FileRoot();
        return lRoot != nullptr ? UIAuthoredTree::Resolve(*lRoot, InPath) : nullptr;
    }

    TOptional<UIWidgetPath> EditorUICanvasDocument::PathOf(const UIWidget& InWidget) const
    {
        const UIWidget* const lRoot = FileRoot();
        return lRoot != nullptr ? UIAuthoredTree::PathOf(*lRoot, InWidget) : TOptional<UIWidgetPath>{};
    }

    TOptional<UIWidgetPath> EditorUICanvasDocument::PickAt(const Vector2F& InCanvasPoint) const
    {
        const UIWidget* const lRoot = FileRoot();
        return lRoot != nullptr ? UIAuthoredTree::PickAt(*lRoot, InCanvasPoint) : TOptional<UIWidgetPath>{};
    }
}
