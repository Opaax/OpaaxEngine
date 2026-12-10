// Suite: the pass batch plan (Renderer/Renderer2DBatchPlan.h). Sorting happens before batching,
// so a later batch never draws over an earlier layer. Tests the emit order, no GL needed.
#include <doctest.h>

#include "Core/Maths/Maths.h"
#include "Renderer/Renderer2DBatchPlan.h"
#include "Renderer/Renderer2DSortKey.h"

using namespace Opaax;

namespace
{
    TDynArray<Uint64> Keys(TInitArray<ERenderLayer> InLayers)
    {
        TDynArray<Uint64> lKeys;
        for (const ERenderLayer lLayer : InLayers) { lKeys.emplace_back(MakeSortKey(lLayer, 0, 0u)); }
        return lKeys;
    }

    /**
     * The unmasked call: nothing is masked.
     *
     * Every case below this line was written before masks existed and is UNTOUCHED — which is the
     * point. An unmasked pass must plan exactly as it always did.
     */
    void PlanQuadBatches(const TDynArray<Uint64>& InKeys, const TDynArray<Uint32>& InTextureIds,
                         const QuadBatchLimits& InLimits, TDynArray<QuadPlacement>& OutPlan)
    {
        Opaax::PlanQuadBatches(InKeys, InTextureIds, {}, InLimits, OutPlan);
    }

    // The layer each emitted quad came from, in emit order.
    TDynArray<Uint32> EmittedIndices(const TDynArray<QuadPlacement>& InPlan)
    {
        TDynArray<Uint32> lOut;
        for (const QuadPlacement& lPlacement : InPlan) { lOut.emplace_back(lPlacement.QuadIndex); }
        return lOut;
    }
}

TEST_CASE("PlanQuadBatches: no quads, no plan")
{
    TDynArray<QuadPlacement> lPlan;
    PlanQuadBatches({}, {}, QuadBatchLimits{}, lPlan);

    CHECK(lPlan.empty());
}

TEST_CASE("PlanQuadBatches: one batch emits in layer order, not submission order")
{
    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::UI, ERenderLayer::Background,
                                           ERenderLayer::UI, ERenderLayer::Background });
    const TDynArray<Uint32> lTex(4, 0u);

    TDynArray<QuadPlacement> lPlan;
    PlanQuadBatches(lKeys, lTex, QuadBatchLimits{}, lPlan);

    CHECK(EmittedIndices(lPlan) == TDynArray<Uint32>{ 1u, 3u, 0u, 2u });
    for (const QuadPlacement& lPlacement : lPlan) { CHECK(lPlacement.Batch == 0u); }
}

TEST_CASE("PlanQuadBatches: the sort survives the batch cut")
{
    // THE REGRESSION CASE. Same input as above with room for two quads per flush: both
    // Background quads must land in batch 0 and both UI quads in batch 1, so the later flush
    // still draws on top. Sorting inside the flush cannot produce this — it would cut the pass
    // as [UI, Background] then [UI, Background] and paint background over UI.
    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::UI, ERenderLayer::Background,
                                           ERenderLayer::UI, ERenderLayer::Background });
    const TDynArray<Uint32> lTex(4, 0u);

    TDynArray<QuadPlacement> lPlan;
    PlanQuadBatches(lKeys, lTex, QuadBatchLimits{ 2u, 16u }, lPlan);

    REQUIRE(lPlan.size() == 4u);
    CHECK(EmittedIndices(lPlan) == TDynArray<Uint32>{ 1u, 3u, 0u, 2u });
    CHECK(lPlan[0].Batch == 0u);
    CHECK(lPlan[1].Batch == 0u);
    CHECK(lPlan[2].Batch == 1u);
    CHECK(lPlan[3].Batch == 1u);
}

TEST_CASE("PlanQuadBatches: equal keys keep submission order")
{
    const TDynArray<Uint64> lKeys(5, MakeSortKey(ERenderLayer::Default, 0, 0u));
    const TDynArray<Uint32> lTex(5, 0u);

    TDynArray<QuadPlacement> lPlan;
    PlanQuadBatches(lKeys, lTex, QuadBatchLimits{}, lPlan);

    CHECK(EmittedIndices(lPlan) == TDynArray<Uint32>{ 0u, 1u, 2u, 3u, 4u });
}

TEST_CASE("PlanQuadBatches: a batch closes when the samplers run out")
{
    // Two slots = white + exactly one texture, so three distinct textures need three flushes.
    const TDynArray<Uint64> lKeys(3, MakeSortKey(ERenderLayer::Default, 0, 0u));
    const TDynArray<Uint32> lTex{ 7u, 8u, 9u };

    TDynArray<QuadPlacement> lPlan;
    PlanQuadBatches(lKeys, lTex, QuadBatchLimits{ 1000u, 2u }, lPlan);

    REQUIRE(lPlan.size() == 3u);
    for (Uint32 i = 0; i < 3u; ++i)
    {
        CHECK(lPlan[i].Batch == i);
        CHECK(lPlan[i].Slot  == 1u);   // slot 0 stays the white texture in every batch
    }
}

TEST_CASE("PlanQuadBatches: a repeated texture reuses its slot")
{
    const TDynArray<Uint64> lKeys(4, MakeSortKey(ERenderLayer::Default, 0, 0u));
    const TDynArray<Uint32> lTex{ 7u, 8u, 7u, 0u };

    TDynArray<QuadPlacement> lPlan;
    PlanQuadBatches(lKeys, lTex, QuadBatchLimits{}, lPlan);

    REQUIRE(lPlan.size() == 4u);
    for (const QuadPlacement& lPlacement : lPlan) { CHECK(lPlacement.Batch == 0u); }

    CHECK(lPlan[0].Slot == 1u);
    CHECK(lPlan[1].Slot == 2u);
    CHECK(lPlan[2].Slot == 1u);   // texture 7 again — no second slot
    CHECK(lPlan[3].Slot == 0u);   // untextured — the white slot, and it costs nothing
}

TEST_CASE("PlanQuadBatches: the default limits hold 15 textures per batch")
{
    // 16 sampler slots, slot 0 permanently white — the count the shader's u_Textures[16] allows.
    TDynArray<Uint64> lKeys;
    TDynArray<Uint32> lTex;
    for (Uint32 i = 0; i < 16u; ++i)
    {
        lKeys.emplace_back(MakeSortKey(ERenderLayer::Default, 0, 0u));
        lTex.emplace_back(i + 1u);
    }

    TDynArray<QuadPlacement> lPlan;
    PlanQuadBatches(lKeys, lTex, QuadBatchLimits{}, lPlan);

    REQUIRE(lPlan.size() == 16u);
    CHECK(lPlan[14].Batch == 0u);
    CHECK(lPlan[14].Slot  == 15u);
    CHECK(lPlan[15].Batch == 1u);
    CHECK(lPlan[15].Slot  == 1u);
}

TEST_CASE("PlanQuadBatches: degenerate limits terminate")
{
    // Zeroes are read as "one quad, white plus one texture" — a batch nothing fits in would loop.
    const TDynArray<Uint64> lKeys(3, MakeSortKey(ERenderLayer::Default, 0, 0u));
    const TDynArray<Uint32> lTex{ 1u, 2u, 3u };

    TDynArray<QuadPlacement> lPlan;
    PlanQuadBatches(lKeys, lTex, QuadBatchLimits{ 0u, 0u }, lPlan);

    REQUIRE(lPlan.size() == 3u);
    CHECK(lPlan[0].Batch == 0u);
    CHECK(lPlan[1].Batch == 1u);
    CHECK(lPlan[2].Batch == 2u);
}

// =============================================================================
// A masked quad needs its mask bound too, so it may cost a second slot.
// =============================================================================

TEST_CASE("PlanQuadBatches: a masked quad gets a slot for its mask, and 0 means no mask")
{
    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::UI, ERenderLayer::UI });
    const TDynArray<Uint32> lTex  { 7u, 7u };
    const TDynArray<Uint32> lMask { 0u, 9u };   // the first is unmasked, the second is masked

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, lMask, QuadBatchLimits{}, lPlan);

    REQUIRE(lPlan.size() == 2u);
    for (const QuadPlacement& lPlacement : lPlan) { CHECK(lPlacement.Batch == 0u); }

    // Both share texture 7's slot; only the masked one names a mask slot, and it is a DIFFERENT one.
    CHECK(lPlan[0].Slot == lPlan[1].Slot);
    CHECK(lPlan[0].MaskSlot == 0u);
    CHECK(lPlan[1].MaskSlot != 0u);
    CHECK(lPlan[1].MaskSlot != lPlan[1].Slot);
}

TEST_CASE("PlanQuadBatches: a mask that IS the quad's own texture shares one slot")
{
    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::UI });
    const TDynArray<Uint32> lTex  { 5u };
    const TDynArray<Uint32> lMask { 5u };

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, lMask, QuadBatchLimits{}, lPlan);

    REQUIRE(lPlan.size() == 1u);
    CHECK(lPlan[0].MaskSlot == lPlan[0].Slot);   // one texture, one slot, used for both jobs
}

TEST_CASE("PlanQuadBatches: two DISTINCT masks over distinct textures cut the batch sooner")
{
    // Four slots: white + three. Each quad here wants two NEW ones, so only one fits per batch.
    QuadBatchLimits lLimits;
    lLimits.MaxTextureSlots = 4u;

    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::UI, ERenderLayer::UI });
    const TDynArray<Uint32> lTex  { 1u, 2u };
    const TDynArray<Uint32> lMask { 10u, 20u };

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, lMask, QuadBatchLimits{ lLimits }, lPlan);

    REQUIRE(lPlan.size() == 2u);
    CHECK(lPlan[0].Batch != lPlan[1].Batch);   // the pair did not fit together

    // The SAME pass without masks fits in one batch — the mask is what cost the split.
    TDynArray<QuadPlacement> lUnmasked;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, lLimits, lUnmasked);
    CHECK(lUnmasked[0].Batch == lUnmasked[1].Batch);
}

TEST_CASE("PlanQuadBatches: an EMPTY mask list plans exactly like the pre-mask call")
{
    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::UI, ERenderLayer::Background });
    const TDynArray<Uint32> lTex  { 3u, 4u };

    TDynArray<QuadPlacement> lWithout;
    TDynArray<QuadPlacement> lZeroes;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, QuadBatchLimits{}, lWithout);
    Opaax::PlanQuadBatches(lKeys, lTex, TDynArray<Uint32>{ 0u, 0u }, QuadBatchLimits{}, lZeroes);

    REQUIRE(lWithout.size() == lZeroes.size());
    for (Uint64 lIndex = 0; lIndex < lWithout.size(); ++lIndex)
    {
        CHECK(lWithout[lIndex].QuadIndex == lZeroes[lIndex].QuadIndex);
        CHECK(lWithout[lIndex].Batch     == lZeroes[lIndex].Batch);
        CHECK(lWithout[lIndex].Slot      == lZeroes[lIndex].Slot);
        CHECK(lWithout[lIndex].MaskSlot  == 0u);
        CHECK(lZeroes[lIndex].MaskSlot   == 0u);
    }
}

// =============================================================================
// A lit quad with a normal map needs it bound too: up to three slots per quad.
// =============================================================================

TEST_CASE("PlanQuadBatches: a quad's normal map gets its own slot, and 0 means none")
{
    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::Default, ERenderLayer::Default });
    const TDynArray<Uint32> lTex    { 7u, 7u };
    const TDynArray<Uint32> lNormal { 0u, 8u };

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, lNormal, QuadBatchLimits{}, lPlan);

    REQUIRE(lPlan.size() == 2u);
    CHECK(lPlan[0].Batch == lPlan[1].Batch);
    CHECK(lPlan[0].NormalSlot == 0u);
    CHECK(lPlan[1].NormalSlot != 0u);
    CHECK(lPlan[1].NormalSlot != lPlan[1].Slot);
}

TEST_CASE("PlanQuadBatches: quads sharing a normal map share its slot")
{
    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::Default, ERenderLayer::Default, ERenderLayer::Default });
    const TDynArray<Uint32> lTex    { 1u, 2u, 3u };
    const TDynArray<Uint32> lNormal { 9u, 9u, 9u };

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, lNormal, QuadBatchLimits{}, lPlan);

    REQUIRE(lPlan.size() == 3u);
    CHECK(lPlan[0].NormalSlot == lPlan[1].NormalSlot);
    CHECK(lPlan[1].NormalSlot == lPlan[2].NormalSlot);
}

TEST_CASE("PlanQuadBatches: texture, mask and normal map together cut the batch sooner")
{
    // Four slots: white + three. The first quad takes all three, so the second cannot fit.
    QuadBatchLimits lLimits;
    lLimits.MaxTextureSlots = 4u;

    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::Default, ERenderLayer::Default });
    const TDynArray<Uint32> lTex    { 1u, 2u };
    const TDynArray<Uint32> lMask   { 10u, 0u };
    const TDynArray<Uint32> lNormal { 20u, 0u };

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, lMask, lNormal, lLimits, lPlan);

    REQUIRE(lPlan.size() == 2u);
    CHECK(lPlan[0].Batch != lPlan[1].Batch);
    CHECK(lPlan[0].MaskSlot != 0u);
    CHECK(lPlan[0].NormalSlot != 0u);
    CHECK(lPlan[0].NormalSlot != lPlan[0].MaskSlot);
}

// =============================================================================
// A material with its own shader: one batch per material, the draw order kept across shaders.
// =============================================================================

TEST_CASE("PlanQuadBatches: no material list plans exactly like the call without one")
{
    const TDynArray<Uint64> lKeys = Keys({ ERenderLayer::Default, ERenderLayer::Background, ERenderLayer::Foreground });
    const TDynArray<Uint32> lTex { 1u, 2u, 3u };

    TDynArray<QuadPlacement> lWithout;
    TDynArray<QuadPlacement> lZeroes;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, {}, QuadBatchLimits{}, lWithout);
    Opaax::PlanQuadBatches(lKeys, lTex, {}, {}, TDynArray<Uint32>{ 0u, 0u, 0u }, QuadBatchLimits{}, lZeroes);

    REQUIRE(lWithout.size() == lZeroes.size());
    for (size_t i = 0; i < lWithout.size(); ++i)
    {
        CHECK(lWithout[i].QuadIndex == lZeroes[i].QuadIndex);
        CHECK(lWithout[i].Batch == lZeroes[i].Batch);
        CHECK(lWithout[i].Slot == lZeroes[i].Slot);
    }
}

TEST_CASE("PlanQuadBatches: materials interleaved by order keep the order, one batch per change")
{
    // Orders 0..4 submitted out of order; the material alternates with the order.
    TDynArray<Uint64> lKeys;
    TDynArray<Uint32> lMaterials;
    for (const Int16 lOrder : { Int16(3), Int16(0), Int16(4), Int16(1), Int16(2) })
    {
        const Uint32 lMaterial = (lOrder % 2 == 1) ? 1u : 0u;
        lKeys.emplace_back(MakeSortKey(ERenderLayer::Default, lOrder, 0u, lMaterial));
        lMaterials.emplace_back(lMaterial);
    }
    const TDynArray<Uint32> lTex(5u, 0u);

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, {}, lMaterials, QuadBatchLimits{}, lPlan);

    // Drawn by order: 0, 1, 2, 3, 4 (submitted as indices 1, 3, 4, 0, 2).
    CHECK(EmittedIndices(lPlan) == TDynArray<Uint32>{ 1u, 3u, 4u, 0u, 2u });

    // Each change of shader starts a batch: five batches, in order.
    for (Uint32 i = 0; i < 5u; ++i) { CHECK(lPlan[i].Batch == i); }
}

TEST_CASE("PlanQuadBatches: sprites of one material in one order share a batch, apart from the engine's")
{
    // Submitted engine, material, engine, material: the sort key puts each shader's quads together.
    const TDynArray<Uint32> lMaterials { 0u, 7u, 0u, 7u };
    TDynArray<Uint64> lKeys;
    for (const Uint32 lMaterial : lMaterials) { lKeys.emplace_back(MakeSortKey(ERenderLayer::Default, 0, 0u, lMaterial)); }
    const TDynArray<Uint32> lTex(4u, 0u);

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, {}, lMaterials, QuadBatchLimits{}, lPlan);

    CHECK(EmittedIndices(lPlan) == TDynArray<Uint32>{ 0u, 2u, 1u, 3u });
    CHECK(lPlan[0].Batch == 0u);
    CHECK(lPlan[1].Batch == 0u);
    CHECK(lPlan[2].Batch == 1u);
    CHECK(lPlan[3].Batch == 1u);
}

TEST_CASE("PlanQuadBatches: a material's batch leaves the slots above its limit free")
{
    // Twenty distinct textures in one material: no slot at or above 12, white + 11 per batch.
    TDynArray<Uint64> lKeys;
    TDynArray<Uint32> lTex;
    for (Uint32 i = 1; i <= 20u; ++i)
    {
        lKeys.emplace_back(MakeSortKey(ERenderLayer::Default, 0, i, 3u));
        lTex.emplace_back(i);
    }
    const TDynArray<Uint32> lMaterials(20u, 3u);

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, {}, lMaterials, QuadBatchLimits{}, lPlan);

    Uint32 lMaxSlot = 0;
    for (const QuadPlacement& lPlacement : lPlan) { lMaxSlot = Maths::Max(lMaxSlot, lPlacement.Slot); }
    CHECK(lMaxSlot == 11u);
    CHECK(lPlan[10].Batch == 0u);
    CHECK(lPlan[11].Batch == 1u);

    // The same textures with the engine's shader fill 15 slots.
    TDynArray<QuadPlacement> lEngine;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, {}, TDynArray<Uint32>(20u, 0u), QuadBatchLimits{}, lEngine);
    CHECK(lEngine[14].Batch == 0u);
    CHECK(lEngine[15].Batch == 1u);
}

TEST_CASE("PlanQuadBatches: an instanced draw has its own batch, between the sprites behind and in front")
{
    // Recorded as DrawInstances does: one quad with a material of its own, here submitted first.
    const TDynArray<Uint32> lMaterials{ 1u, 0u, 0u, 0u, 2u };
    const TDynArray<Uint64> lKeys{ MakeSortKey(ERenderLayer::Default, 1, 1u, 1u),
                                   MakeSortKey(ERenderLayer::Default, 2, 1u, 0u),
                                   MakeSortKey(ERenderLayer::Default, 0, 1u, 0u),
                                   MakeSortKey(ERenderLayer::Default, 1, 1u, 0u),
                                   MakeSortKey(ERenderLayer::Default, 1, 1u, 2u) };
    const TDynArray<Uint32> lTex(5u, 1u);

    TDynArray<QuadPlacement> lPlan;
    Opaax::PlanQuadBatches(lKeys, lTex, {}, {}, lMaterials, QuadBatchLimits{}, lPlan);

    // Over the sprite of its own order; two of them never share a batch.
    CHECK(EmittedIndices(lPlan) == TDynArray<Uint32>{ 2u, 3u, 0u, 4u, 1u });
    CHECK(lPlan[1].Batch == 0u);
    CHECK(lPlan[2].Batch == 1u);
    CHECK(lPlan[3].Batch == 2u);
    CHECK(lPlan[4].Batch == 3u);
}
