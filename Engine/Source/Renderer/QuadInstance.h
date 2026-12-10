#pragma once

#include "Core/Maths/MathTypes.h"
#include "Core/OpaaxTypes.h"

namespace Opaax
{
    // =============================================================================
    // QuadInstance — one quad of an instanced draw (a particle), as the GPU reads it.
    // =============================================================================
    struct QuadInstance
    {
        Vector2F Position = { 0.f, 0.f };
        float    Size     = 1.f;
        float    Rotation = 0.f;            // radians, counter-clockwise

        // What it moves and turns by in a second: the shader draws it between two steps.
        Vector2F Velocity = { 0.f, 0.f };
        float    Spin     = 0.f;

        Uint8    Color[4] = { 255, 255, 255, 255 };
        Uint16   UV[4]    = { 0, 0, 65535, 65535 };   // min u, min v, max u, max v
    };

    static_assert(sizeof(QuadInstance) == 40, "QuadInstance is read by the GPU: no padding");
}
