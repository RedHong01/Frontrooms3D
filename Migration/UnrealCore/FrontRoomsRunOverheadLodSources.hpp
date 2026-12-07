#pragma once

#include "FrontRoomsOfficeLodPlan.hpp"
#include "FrontRoomsRunOverhead.hpp"
#include <array>

namespace frontrooms::migration::run_overhead
{
    struct LodProfile
    {
        PartKind kind;
        AlarmPoint anchor;
        float size;
        std::size_t count;
        std::array<float, 3> heights;
    };

    // Original Unity 6000.6.3f1 imported LODGroup data, pin 58356626.
    inline constexpr LodProfile LodProfiles[] = {
        {PartKind::SprinklerMain, {-1.4889999628067017f, 0.0f, 0.0f}, 3.0220000743865967f, 3, {0.64466392993927f, 0.21488797664642334f, 0.0f}},
        {PartKind::SprinklerHead, {0.0f, 0.025049999356269836f, 0.0f}, 0.05810000002384186f, 2, {0.010049271397292614f, 0.0024788202717900276f, 0.0f}},
        {PartKind::PipeHanger, {0.0f, 0.16699999570846558f, 0.0f}, 0.4390000104904175f, 2, {0.03696673735976219f, 0.0f, 0.0f}},
        {PartKind::CableTray, {-1.5f, 0.03999999910593033f, 0.0f}, 3.0f, 3, {0.42664721608161926f, 0.21332360804080963f, 0.0f}},
        {PartKind::Conduit, {0.0f, 0.5f, 0.011500000022351742f}, 1.0f, 3, {0.21332360804080963f, 0.07999634742736816f, 0.026665451005101204f}},
        {PartKind::ConduitStrap, {-0.00430000014603138f, 0.0f, 0.011099999770522118f}, 0.030000001192092896f, 2, {0.009599562734365463f, 0.0f, 0.0f}},
        {PartKind::JunctionBox, {0.0f, 0.02265000343322754f, 0.026149999350309372f}, 0.14790000021457672f, 3, {0.04732584208250046f, 0.015775280073285103f, 0.004732584115117788f}},
        {PartKind::Duct, {0.0f, 0.0f, 1.5f}, 3.0f, 3, {0.31998538970947266f, 0.10666180402040482f, 0.031998541206121445f}},
        {PartKind::DuctHanger, {0.0f, 0.07359999418258667f, 0.0f}, 0.7120000123977661f, 3, {0.11391480267047882f, 0.03797160089015961f, 0.011391480453312397f}},
        {PartKind::DuctAngles, {0.0f, 0.0f, 0.01899999938905239f}, 0.6855999827384949f, 3, {0.10969099402427673f, 0.03656366467475891f, 0.010969099588692188f}},
        {PartKind::DuctStub, {0.0f, 0.0f, 0.25f}, 0.6159999966621399f, 3, {0.06570366770029068f, 0.021901223808526993f, 0.0065703666768968105f}},
    };

    // A rig-local eye and part use the same source axes and metres as Build.
    inline std::size_t SelectLod(const LodProfile& profile, const Part& part, AlarmPoint eye,
        float verticalTanHalfFov, float lodBias)
    {
        const auto& f = part.forward;
        const auto& u = part.up;
        const AlarmPoint r{u.y*f.z-u.z*f.y,u.z*f.x-u.x*f.z,u.x*f.y-u.y*f.x};
        const auto& p = part.position;
        const float a = profile.anchor.x * part.scale.x;
        const float b = profile.anchor.y * part.scale.y;
        const float c = profile.anchor.z * part.scale.z;
        const float dx = eye.x - (p.x + r.x*a + u.x*b + f.x*c);
        const float dy = eye.y - (p.y + r.y*a + u.y*b + f.y*c);
        const float dz = eye.z - (p.z + r.z*a + u.z*b + f.z*c);
        const float scale = std::max({std::abs(part.scale.x),std::abs(part.scale.y),std::abs(part.scale.z)});
        return office_lod::Select({profile.heights.data(),profile.count},profile.size,
            std::sqrt(dx*dx+dy*dy+dz*dz),verticalTanHalfFov,lodBias,scale);
    }
}
