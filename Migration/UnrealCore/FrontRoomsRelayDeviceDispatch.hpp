#pragma once

#include "FrontRoomsRelayPlacement.hpp"
#include "FrontRoomsRelayPursuit.hpp"

namespace frontrooms::migration::relay {

enum class DeviceRedirect { Queue, NoiseOnly, Walk, Handoff };

struct DeviceRedirectView final {
    PursuitMotion motion = PursuitMotion::Dormant;
    bool caught = false;
    bool lockingOn = false;
    bool fading = false;
    bool atSafeDoor = false;
    bool sweep = false;
    bool sightSearch = false;
    bool giveUp = false;
    bool playerSeesRelay = false;
    int warningStage = 0;
    float warningMetres = Unreachable;

    static constexpr int HandoffCells = 20;
    static constexpr float HandoffMinWarningMetres = 30.f;
};

inline DeviceRedirect RedispatchKind(const DeviceRedirectView& view, GridCoord from, GridCoord device,
    const PlacementQueries& map) {
    using Motion = PursuitMotion;
    const Motion motion = view.motion;
    if (view.caught || motion == Motion::Dormant || motion == Motion::Away || motion == Motion::Arrive)
        return DeviceRedirect::Queue;
    if (motion == Motion::Chase || motion == Motion::BreakDoor || view.lockingOn)
        return DeviceRedirect::NoiseOnly;
    if (motion == Motion::Withdraw || view.fading || view.atSafeDoor)
        return DeviceRedirect::Queue;
    if (motion != Motion::Listen && motion != Motion::Hunt && motion != Motion::Search && motion != Motion::Wander)
        return DeviceRedirect::Queue;
    const bool investigating = !view.sweep && !view.sightSearch &&
        (motion == Motion::Hunt || motion == Motion::Search || (motion == Motion::Listen && !view.giveUp));
    if (investigating && !view.playerSeesRelay && view.warningStage == 0 &&
        view.warningMetres >= DeviceRedirectView::HandoffMinWarningMetres) {
        const auto target = placement_detail::SnapEstimate(map, device);
        const placement_detail::Walk walk(map, from, DeviceRedirectView::HandoffCells + 1);
        const auto* visit = walk.Find(target);
        if (!visit || visit->steps > DeviceRedirectView::HandoffCells) return DeviceRedirect::Handoff;
    }
    return DeviceRedirect::Walk;
}

} // namespace frontrooms::migration::relay
