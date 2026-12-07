#pragma once

#include "../../../UnrealCore/FrontRoomsRunOverheadLodState.hpp"

#include <array>
#include <span>

namespace frontrooms::migration::door_break_lod
{
    using run_overhead::LodDraw;
    using run_overhead::LodDrawMode;
    using run_overhead::LodDraws;

    inline constexpr int Tiers = 3;
    inline constexpr int Absent = -1;

    struct Group
    {
        float sizeMetres = 0.f;
        std::array<float, Tiers> heights{};
    };

    // FrontRoomsDoorBreakVisual.BuildLods and BuildFrame's copied intact
    // screen thresholds, including the source repair for a two-tier group.
    inline Group BuildGroup(float groupSize, std::span<const float> intact)
    {
        Group result{groupSize, {.25f, .08f, .02f}};
        if (!intact.empty())
        {
            result.heights[0] = intact.front();
            result.heights[2] = intact.back();
        }
        if (intact.size() > 1) result.heights[1] = intact[1];
        if (result.heights[1] <= result.heights[2])
            result.heights[1] = std::max(result.heights[2] * 1.5f, result.heights[0] * .33f);
        return result;
    }

    struct View
    {
        float distanceMetres = 0.f;
        float verticalTan = office_lod::ReferenceTanHalfFov;
        float lodBias = 1.f;
        float maximumScale = 1.f;
    };

    inline int Select(const Group& group, const View& view)
    {
        return static_cast<int>(office_lod::Select(group.heights, group.sizeMetres,
            view.distanceMetres, view.verticalTan, view.lodBias, view.maximumScale));
    }

    enum class LeafPart : std::uint8_t { Body, Cassette, StageArmor, WindowArmor, Leak, Count };

    // The source lists these renderers from both import payloads, then
    // enables the named stage. L1 may also occupy Phone's first render tier.
    inline int MeshTier(LeafPart part, int tier, bool handheld, bool ward)
    {
        if (tier < 0 || tier >= Tiers) return Absent;
        const int mesh = handheld && tier == 0 ? 1 : tier;
        switch (part)
        {
        case LeafPart::Body:
        case LeafPart::Cassette:
            return mesh;
        case LeafPart::StageArmor:
            return ward ? mesh : Absent;
        case LeafPart::WindowArmor:
            return ward && mesh == 2 ? 2 : Absent;
        case LeafPart::Leak:
            return tier < 2 ? 0 : Absent;
        default:
            return Absent;
        }
    }

    // Unity draws a renderer registered in both active levels once at full
    // coverage. This includes leak cards and the two uses of mobile L1.
    inline LodDraws PartDraws(LodDraws logical, LeafPart part, bool handheld, bool ward,
                              unsigned authoredTiers = 7)
    {
        LodDraws result;
        for (int i = 0; i < logical.count; ++i)
        {
            auto draw = logical.items[i];
            draw.tier = MeshTier(part, draw.tier, handheld, ward);
            if (draw.tier != Absent && (authoredTiers & (1u << draw.tier)))
                result.items[result.count++] = draw;
        }
        if (result.count == 2 && result.items[0].tier == result.items[1].tier)
        {
            result.items[0] = {result.items[0].tier, 1.f, LodDrawMode::Opaque};
            result.count = 1;
        }
        return result;
    }

    class Leaf
    {
    public:
        LodDraws Update(const Group& group, const View& view, float gameDt, bool hasMaskMaterials)
        {
            return state_.Advance(Select(group, view), Tiers, gameDt, hasMaskMaterials);
        }

        void Reset() { state_ = {}; }

    private:
        run_overhead::LodVisibility state_;
    };

}
