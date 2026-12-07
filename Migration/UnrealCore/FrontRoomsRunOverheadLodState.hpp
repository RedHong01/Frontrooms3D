#pragma once

#include "FrontRoomsOfficeLodPlan.hpp"
#include <array>
#include <cstdint>

namespace frontrooms::migration::run_overhead
{
    enum class LodDrawMode : std::uint8_t { Opaque, KeepBelow, KeepAbove };

    struct LodDraw
    {
        int tier = 0;
        float split = 1.f;
        LodDrawMode mode = LodDrawMode::Opaque;
    };

    struct LodDraws
    {
        std::array<LodDraw,2> items{};
        int count = 0;
    };

    // One state per authored instance. An adapter reconciles its output with opaque and fading ISM buckets.
    class LodVisibility
    {
    public:
        LodDraws Advance(int desired, int tiers, float seconds, bool hasFadeMaterials)
        {
            if (!seen_ || !hasFadeMaterials)
            {
                fade_.from = fade_.to = desired;
                fade_.progress = 1.f;
                seen_ = true;
            }
            else
            {
                fade_.Target(desired);
                fade_.Advance(seconds);
            }

            LodDraws result;
            const auto append = [&](int tier, float split, LodDrawMode mode)
            {
                if (tier >= 0 && tier < tiers)
                    result.items[result.count++] = {tier,split,mode};
            };
            if (fade_.progress >= 1.f)
            {
                append(fade_.to,1.f,LodDrawMode::Opaque);
                return result;
            }

            const auto in = fade_.incomingBelowThreshold ? LodDrawMode::KeepBelow : LodDrawMode::KeepAbove;
            const auto out = fade_.incomingBelowThreshold ? LodDrawMode::KeepAbove : LodDrawMode::KeepBelow;
            const float split = fade_.incomingBelowThreshold ? fade_.progress : 1.f-fade_.progress;
            append(fade_.from,split,out);
            append(fade_.to,split,in);
            return result;
        }

    private:
        office_lod::Transition fade_;
        bool seen_ = false;
    };
}
