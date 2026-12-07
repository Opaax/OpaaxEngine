#include "UI/Cursor/WidgetCursor.h"

#include "UI/UIWidget.h"

namespace Opaax
{
    namespace
    {
        const CursorChoice* FirstSetUpward(const UIWidget* InWidget)
        {
            for (const UIWidget* lNode = InWidget; lNode != nullptr; lNode = lNode->GetParent())
            {
                if (lNode->Cursor.IsSet())
                {
                    return &lNode->Cursor;
                }
            }
            return nullptr;
        }
    }

    const CursorChoice* ResolveWidgetCursor(const UIWidget* InPressed, const UIWidget* InHovered)
    {
        if (InPressed != nullptr)
        {
            return FirstSetUpward(InPressed);
        }
        return FirstSetUpward(InHovered);
    }
}
