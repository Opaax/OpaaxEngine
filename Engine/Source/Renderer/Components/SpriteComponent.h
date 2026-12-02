#pragma once

#include <nlohmann/json.hpp>

#include "Core/Color/LinearColor.h"
#include "Core/Color/LinearColorJson.h"
#include "Core/Maths/Margin.h"
#include "Core/Maths/MathTypes.h"
#include "Core/Maths/MathsJson.hpp"
#include "Core/Reflection/OpaaxEnum.h"
#include "Core/Reflection/OpaaxEnumJson.h"
#include "Core/Reflection/OpaaxProperty.h"
#include "Renderer/Components/SpriteDrawMode.h"
#include "Renderer/Materials/Material2D.h"
#include "Renderer/RenderLayer.h"
#include "Resources/Asset/AssetRef.h"

namespace Opaax
{
    // Forward-declared: an asset reference only needs the name.
    class Texture2D;
    class SpriteSheet;

    // =============================================================================
    // SpriteComponent — an image drawn in the world, at the entity's Transform.
    //   A Sheet wins when set, otherwise the Texture, otherwise nothing is drawn.
    // =============================================================================
    struct SpriteComponent
    {
        /** Asset-relative ("Textures/Hero.png"). Empty draws nothing. */
        TAssetRef<Texture2D> Texture;

        /** Asset-relative ("Sheets/Hero.opaaxasset"). Wins over Texture. */
        TAssetRef<SpriteSheet> Sheet;

        /** Sheet frame. Negative = the sheet's DefaultFrame. Ignored without a sheet. */
        Int32        Frame        = -1;

        Vector2F     Size         = { 100.f, 100.f };

        /** Multiplied with the texture. White keeps it unchanged. */
        LinearColor  Color        = { 1.f, 1.f, 1.f, 1.f };

        bool         bVisible     = true;

        /** Layer, then order within it (lower = behind). See RenderLayer.h. */
        ERenderLayer Layer        = ERenderLayer::Default;
        Int16        OrderInLayer = 0;

        /** How it takes light (a Material2D asset). Empty: lit, flat, no glow. Needs an Environment in the level. */
        TAssetRef<Material2D> Material;

        /** How the image fills Size: whole, sliced (corners kept) or tiled. */
        ESpriteDrawMode DrawMode  = ESpriteDrawMode::Simple;

        /** World units a border pixel takes: sizes the corners, edges and tiles, not what they show. */
        float        BorderScale  = 1.f;

        /** Slice border in texture pixels. All zero: the sheet frame's own, if it has one. */
        Margin       Border;

        // _WITH_DEFAULT: a missing key keeps its default, so maps saved before a new field still load.
        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(SpriteComponent,
                                                    Texture, Sheet, Frame, Size, Color, bVisible, Layer, OrderInLayer,
                                                    Material, DrawMode, BorderScale, Border)

        // Editable in the Inspector (each field type has its own drawer).
        OPAAX_PROPERTIES(SpriteComponent,
                         OPAAX_PROP(Texture).SetTooltip("The whole image. Ignored while a Sheet is set."),
                         OPAAX_PROP(Sheet).SetTooltip("A sliced image. Set, it WINS over Texture."),
                         OPAAX_PROP(Frame).SetRange(-1.f, 4096.f)
                                          .SetTooltip("Which of the sheet's frames to draw.\n"
                                                      "-1 means the sheet's own default frame."),
                         OPAAX_PROP(Size).SetRange(1.f, 4096.f)
                                         .SetTooltip("World size. The frame decides WHAT is drawn,\n"
                                                     "this decides how big — they are separate."),
                         OPAAX_PROP(Color),
                         OPAAX_PROP(bVisible),
                         OPAAX_PROP(Layer),
                         OPAAX_PROP(OrderInLayer),
                         OPAAX_PROP(Material).SetTooltip("How it takes light: normal map, glow, lit or not.\n"
                                                         "Empty: lit and flat. Lighting needs an Environment."),
                         OPAAX_PROP(DrawMode).SetTooltip("Simple: the whole image stretched over Size.\n"
                                                         "Sliced: corners kept, edges and centre stretched.\n"
                                                         "Tiled: corners kept, edges and centre repeated.\n"
                                                         "TileFit: repeated a whole number of times, stretched to fit.\n"
                                                         "A sheet frame's SliceMode is for UI images only."),
                         OPAAX_PROP(BorderScale).SetRange(0.01f, 16.f).SetDragStep(0.01f)
                             .SetTooltip("World units a border pixel takes: sizes the corners and tiles.\n"
                                         "Not used by Simple. Resize a sliced sprite with Size, not Scale."),
                         OPAAX_PROP(Border).SetRange(0.f, 4096.f).SetDragStep(1.f)
                             .SetTooltip("Slice border in texture pixels. All zero: the sheet frame's own.\n"
                                         "Not used by Simple."))
    };
}
