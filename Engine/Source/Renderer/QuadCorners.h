#pragma once

#include "Core/Maths/MathTypes.h"

namespace Opaax
{
    /** A quad's four corners in world space, counter-clockwise from the bottom left. */
    struct QuadCorners
    {
        Vector2F BL, BR, TR, TL;
    };
}
