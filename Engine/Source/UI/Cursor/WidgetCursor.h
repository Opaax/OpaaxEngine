#pragma once

namespace Opaax
{
    class  UIWidget;
    struct CursorChoice;

    /**
     * The cursor a canvas asks for, as CSS's cursor: the pressed widget's (a drag keeps its cursor),
     * else the hovered one's, each read from the widget up to the nearest parent that sets one.
     * @return null when none of them sets one (the game's cursor shows)
     */
    const CursorChoice* ResolveWidgetCursor(const UIWidget* InPressed, const UIWidget* InHovered);
}
