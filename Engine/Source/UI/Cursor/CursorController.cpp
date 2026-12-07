#include "UI/Cursor/CursorController.h"

#include "Platform/Window/Window.h"
#include "UI/Cursor/CursorImageBuild.h"

namespace Opaax
{
    void CursorController::Attach(Window* InWindow, const bool bInApply)
    {
        m_Window = InWindow;
        m_bApply = bInApply;
    }

    void CursorController::BuildPicture(const CursorWish& InWish, const float InReferenceHeight)
    {
        const Uint32 lHeight = m_Window->GetHeight();
        const bool   bSame   = m_Built.IsValid() && m_BuiltId == InWish.PictureId && m_BuiltHeight == lHeight
                            && m_BuiltSize == InWish.Size && m_BuiltHotSpot.x == InWish.HotSpot.x
                            && m_BuiltHotSpot.y == InWish.HotSpot.y;
        if (bSame)
        {
            return;
        }

        m_Built        = BuildCursorImage(*InWish.Pixels, InWish.HotSpot, InWish.Size, lHeight, InReferenceHeight,
                                          InWish.PictureId);
        m_BuiltId      = InWish.PictureId;
        m_BuiltHeight  = lHeight;
        m_BuiltSize    = InWish.Size;
        m_BuiltHotSpot = InWish.HotSpot;
    }

    void CursorController::Apply(const CursorWish& InWish, const float InReferenceHeight)
    {
        if (!IsApplying())
        {
            return;
        }

        bool bPicture = false;
        if (InWish.Pixels != nullptr)
        {
            BuildPicture(InWish, InReferenceHeight);
            bPicture = m_Built.IsValid();
        }

        if (bPicture)
        {
            if (!m_bSentImage || m_SentImageKey != m_Built.Key)
            {
                m_Window->SetCursor(m_Built);
                m_bSentImage   = true;
                m_SentImageKey = m_Built.Key;
            }
        }
        else if (m_bSentImage || m_SentShape != InWish.Shape)
        {
            // A picture that did not build shows the shape (None: the OS's cursor).
            if (InWish.Shape == ECursorShape::None)
            {
                m_Window->ResetCursor();
            }
            else
            {
                m_Window->SetStandardCursor(InWish.Shape);
            }
            m_bSentImage = false;
            m_SentShape  = InWish.Shape;
        }

        if (m_bSentVisible != InWish.bVisible)
        {
            m_Window->SetCursorVisible(InWish.bVisible);
            m_bSentVisible = InWish.bVisible;
        }

        if (m_bSentConfined != InWish.bConfined)
        {
            m_Window->SetCursorConfined(InWish.bConfined);
            m_bSentConfined = InWish.bConfined;
        }
    }

    void CursorController::Release()
    {
        // Back to the window's own state: no picture, shown, free.
        Apply(CursorWish{}, 0.f);
        m_Built = CursorImage{};
    }
}
