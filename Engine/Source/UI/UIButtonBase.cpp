#include "UIButtonBase.h"

#include "Renderer/Text/FontStyle.h"
#include "UI/UICanvas.h"

void Opaax::UIButtonBase::SetEnabled(bool bInEnabled)
{
    if (bIsEnabled == bInEnabled)
    {
        return;
    }

    bIsEnabled = bInEnabled;

    // A press held while disabled ends here, and the canvas lets go of it: its release does not click.
    const bool lEndsPress = !bIsEnabled && bIsPressed;
    if (lEndsPress)
    {
        bIsPressed = false;
        if (UICanvas* lCanvas = GetCanvas())
        {
            lCanvas->ReleaseCapture(*this);
        }
    }

    InvalidateContent();
    NotifyStateChanged();

    if (lEndsPress)
    {
        OnPressedStop.Broadcast();
    }

    // A disabled button is never hovered: under the pointer, its hover ends with it and starts again
    // when it is enabled, so the hover events stay paired.
    const bool lUnderPointer = IsUnderPointer();
    if (bIsEnabled)
    {
        OnEnabled.Broadcast();
        if (lUnderPointer)
        {
            OnHoveredStart.Broadcast();
        }
    }
    else
    {
        if (lUnderPointer)
        {
            OnHoveredStop.Broadcast();
        }
        OnDisabled.Broadcast();
    }
}

void Opaax::UIButtonBase::StartPress()
{
    bIsPressed = true;
    OnPressedStart.Broadcast();
}

void Opaax::UIButtonBase::StopPress(const bool bInClick)
{
    if (!bIsPressed)
    {
        return;
    }

    bIsPressed = false;
    OnPressedStop.Broadcast();

    if (bInClick)
    {
        NotifyActivated();   // before OnClick: a click handler may close the canvas
        OnClick.Broadcast();
    }
}

Opaax::EUIReply Opaax::UIButtonBase::OnNavEvent(const UINavEvent& InEvent)
{
    if (!bIsEnabled || InEvent.Action != EUINavAction::Accept)
    {
        return EUIReply::Unhandled;
    }

    switch (InEvent.Phase)
    {
    case EUINavPhase::Pressed:   StartPress();     break;
    case EUINavPhase::Released:  StopPress(true);  break;
    case EUINavPhase::Cancelled: StopPress(false); break;
    case EUINavPhase::Repeated:  break;
    }
    return EUIReply::Handled;
}

Opaax::EUIReply Opaax::UIButtonBase::OnPointerEvent(const UIPointerEvent& InEvent)
{
    // A disabled button does not take clicks (they fall through).
    if (!bIsEnabled)
    {
        return EUIReply::Unhandled;
    }

    switch (InEvent.Type)
    {
    case EUIPointerEventType::Enter:
        OnHoveredStart.Broadcast();
        return EUIReply::Unhandled;   // hover is never consumed

    case EUIPointerEventType::Leave:
        // Leaving cancels the press: it ends here, and the release, wherever it is, does not click.
        StopPress(false);

        OnHoveredStop.Broadcast();
        
        return EUIReply::Unhandled;

    case EUIPointerEventType::Down:
        if (InEvent.Button != EUIPointerButton::Primary)
        {
            return EUIReply::Unhandled;
        }
        
        StartPress();
        return EUIReply::Handled;

    case EUIPointerEventType::Up:
        if (InEvent.Button != EUIPointerButton::Primary)
        {
            return EUIReply::Unhandled;
        }

        // A press ends at its release; it clicks only inside. The Up is consumed either way (we captured it).
        StopPress(GetBounds().Contains(InEvent.Position));
        return EUIReply::Handled;

    default:
        return UIWidget::OnPointerEvent(InEvent);
    }
}
