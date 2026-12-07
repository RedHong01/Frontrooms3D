#pragma once

#include "FrontRoomsStructuresSP4FullPlate.hpp"

namespace frontrooms::structures::sp4
{
inline constexpr float PlayerEye=1.62f, PlayerBody=1.75f, RelayBody=2.05f, BodyRadius=.30f;
inline constexpr float TeleportClearance=.02f, FallRecovery=PitFloor-3.f;
inline constexpr float VerticalFieldOfView=76.f, SourceNearPlane=.06f, SourceFarPlane=80.f;
inline constexpr float RadToDeg=57.29577951308232f;

struct Observation
{
    V floor, feet, eye;
    float yaw, pitch;
};

inline Observation Observe(const OfficeStop& stop)
{
    // FrontRoomsStructuresStop.Facing works in source WORLD float coordinates.
    const V floor=Site+stop.pose.feet, target=Site+stop.pose.target;
    const V delta=target-(floor+Up*PlayerEye);
    const float flat2=delta.x*delta.x+delta.z*delta.z;
    const float flat=std::sqrt(flat2);
    const float yaw=flat2>1.e-6f?std::atan2(delta.x,delta.z)*RadToDeg:0.f;
    const float pitch=flat>1.e-3f
        ? std::clamp(-std::atan2(delta.y,flat)*RadToDeg,-stop.pose.pitchLimit,stop.pose.pitchLimit)
        : 0.f;
    const V feet=floor+Up*TeleportClearance;
    return {floor,feet,feet+Up*PlayerEye,yaw,pitch};
}

inline int WrapStop(int index)
{
    constexpr int count=static_cast<int>(OfficeStops.size());
    return ((index%count)+count)%count;
}
}
