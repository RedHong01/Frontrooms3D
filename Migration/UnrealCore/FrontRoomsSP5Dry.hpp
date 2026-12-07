#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>
#include <vector>

namespace frontrooms::migration::sp5_dry {

// Unity district metres: east +X, up +Y, along the descent +Z.
struct Vec3 {
    float x{}, y{}, z{};
    constexpr Vec3 operator+(Vec3 q) const { return {x + q.x, y + q.y, z + q.z}; }
    constexpr Vec3 operator-(Vec3 q) const { return {x - q.x, y - q.y, z - q.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator*(float k) const { return {x * k, y * k, z * k}; }
    constexpr Vec3 operator/(float k) const { return {x / k, y / k, z / k}; }
};
constexpr float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 Cross(Vec3 a, Vec3 b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Length(Vec3 v) { return std::sqrt(Dot(v, v)); }
inline Vec3 Unit(Vec3 v)
{
    const float length = Length(v);
    return length > 1e-5f ? v / length : Vec3{};
}
constexpr Vec3 Up{0.f, 1.f, 0.f}, Ahead{0.f, 0.f, 1.f}, East{1.f, 0.f, 0.f};
constexpr Vec3 Site{769.5f, 0.f, -768.f};
constexpr float Clear = 2.9f, Dock = -3.f, Bay = -4.2f, DockCeil = 1.2f;
constexpr float Course = .15f, Step = .3f, GuardHeight = 1.07f, Wall = .16f;
constexpr float StandingEye = 1.62f, UseReach = 2.4f;
constexpr float Deg2Rad = 3.14159265358979323846f / 180.f;
constexpr float Rad2Deg = 1.f / Deg2Rad;

// Routing/service-height description. Use Boxes for physical queries across the STEP ramps.
constexpr float FloorAt(float z)
{
    if (z <= 3.f) return 0.f;
    if (z <= 7.8f) return -(z - 3.f) / 8.f;
    if (z <= 9.3f) return -.6f;
    if (z <= 9.6f) return -.75f;
    if (z <= 16.8f) return -.9f - (z - 9.6f) / 8.f;
    if (z <= 18.3f) return -1.8f;
    if (z <= 18.6f) return -1.95f;
    if (z <= 25.8f) return -2.1f - (z - 18.6f) / 8.f;
    return -3.f;
}

struct RelayWitnessPose { Vec3 feet, facing; };

inline constexpr RelayWitnessPose RelayWitnesses[] = {
    {{2.6f, 0.f, 1.f}, {0.f, 0.f, 1.5f}},
    {{-.8f, FloorAt(11.4f), 11.4f}, {-.8f, FloorAt(11.4f), 20.f}},
};

struct Stop { Vec3 floor; float yaw{}, pitch{}; };

inline Stop Facing(Vec3 floor, Vec3 aim)
{
    // The gallery source computes its look direction after adding the shared site.
    const Vec3 worldFloor = Site + floor;
    const Vec3 delta = (Site + aim) - (worldFloor + Up * StandingEye);
    const float flat2 = delta.x * delta.x + delta.z * delta.z;
    const float flat = std::sqrt(flat2);
    return {worldFloor - Site, flat2 > 1e-6f ? std::atan2(delta.x, delta.z) * Rad2Deg : 0.f,
        flat > 1e-3f ? std::clamp(-std::atan2(delta.y, flat) * Rad2Deg, -30.f, 30.f) : 0.f};
}

inline std::array<Stop, 6> Stops()
{
    return {
        Facing({0.f, 0.f, 1.5f}, {0.f, 1.62f, 27.f}),
        Facing({0.f, FloorAt(12.2f), 12.2f}, {0.f, 3.5f, 13.5f}),
        Facing({0.f, FloorAt(24.f), 24.f}, {0.f, .8f, 6.f}),
        Facing({1.5f, Dock, 29.f}, {4.5f, Bay + 1.2f, 39.f}),
        Facing({3.5f, Bay, 36.5f}, {4.5f, Bay + 1.f, 44.f}),
        Facing({.2f, 0.f, .9f}, {3.f, 1.2f, 1.6f})
    };
}

enum class Section { Spine, CompartmentWalls, Shaft, Head, Goal, DockRoom, Outside };

struct Box {
    Section section{};
    Vec3 centre, size;
    Vec3 right = East, up = Up, forward = Ahead;

    std::optional<float> Ray(Vec3 origin, Vec3 v, float maxDistance) const
    {
        const Vec3 offset = origin - centre;
        const std::array<Vec3, 3> axes{right, up, forward};
        const std::array<float, 3> extents{size.x * .5f, size.y * .5f, size.z * .5f};
        float enter = 0.f, leave = maxDistance;
        for (size_t i = 0; i < axes.size(); ++i)
        {
            const float f = Dot(offset, axes[i]), d = Dot(v, axes[i]), h = extents[i];
            if (std::abs(d) < 1e-6f)
            {
                if (std::abs(f) > h) return {};
                continue;
            }
            float a = (-h - f) / d, b = (h - f) / d;
            if (a > b) std::swap(a, b);
            enter = std::max(enter, a);
            leave = std::min(leave, b);
            if (enter > leave) return {};
        }
        return enter;
    }
};

inline Box Oriented(Section section, Vec3 centre, Vec3 size, Vec3 forward = Ahead, Vec3 up = Up)
{
    const Vec3 f = Unit(forward);
    const Vec3 r = Unit(Cross(up, f));
    return {section, centre, size, r, Cross(f, r), f};
}

struct KitPlacement {
    Section section;
    std::string_view asset;
    Vec3 root;
    float yaw{};
    bool useSidecarCollision{};
};

// Goal collider stays today's under the NEW authored leaf. Its section is the only
// collider that the SP5 district Describe/Use methods recognize for a normal E press.
constexpr Vec3 GoalHinge{-.5f, Dock, 27.f};
constexpr Vec3 GoalCentreInHinge{.5f, 1.05f, 0.f};
constexpr Vec3 GoalSize{.98f, 2.08f, .045f};
constexpr Vec3 GoalLiteInHinge{.34f, 1.3843f, 0.f};
constexpr Vec3 GoalLiteSize{.381f, .381f, .012f};
constexpr Vec3 GoalBarInHinge{.92f, 1.f, -.025f};
constexpr std::string_view GoalLeafKit = "Kit_DoorLeaf_SteelRun_DA";
constexpr std::string_view GoalBarKit = "Kit_ExitDevice_Crossbar";
constexpr float GoalLeafYaw = 90.f, GoalBarYaw = 180.f;
constexpr float SwingOpen = -95.f;

inline Vec3 RotateYaw(Vec3 v, float degrees)
{
    const float a = degrees * Deg2Rad;
    const float c = std::cos(a), s = std::sin(a);
    return {v.x * c + v.z * s, v.y, -v.x * s + v.z * c};
}

enum class GoalPrompt { None, OpenFromBar, Close };

struct State {
    bool DoorOpen() const { return open; }
    bool Tripped() const { return tripped; }
    bool DockStripWanted() const { return dockLit; }
    bool DockStripPowered() const { return dockLit && !tripped; }
    float DoorYaw() const { return open ? SwingOpen : 0.f; }

    Box GoalCollider() const
    {
        const float angle = DoorYaw();
        return Oriented(Section::Goal, GoalHinge + RotateYaw(GoalCentreInHinge, angle), GoalSize, RotateYaw(Ahead, angle));
    }

    GoalPrompt Describe(bool nearestHitIsGoal) const
    {
        if (!nearestHitIsGoal) return GoalPrompt::None;
        return open ? GoalPrompt::Close : GoalPrompt::OpenFromBar;
    }

    bool Use(bool nearestHitIsGoal, bool goalExists = true)
    {
        if (!nearestHitIsGoal || !goalExists) return false;
        open = !open;
        return true;
    }

    void Tick(float feetZ, bool isCurrent)
    {
        if (isCurrent) dockLit = open || feetZ > 26.9f;
    }

    void TogglePower() { tripped = !tripped; } // source T and L
    void Leave() { tripped = false; }        // the hinge remains as left

private:
    bool open{}, tripped{}, dockLit = true;
};

struct Layout {
    std::vector<Box> boxes;
    std::vector<KitPlacement> kits;
};

namespace detail {

struct Hole { float first{}, last{}, floor{}, head{}; };

class Builder {
public:
    Layout result;
    Section section = Section::Spine;

    void CastBox(Vec3 centre, Vec3 size, Vec3 forward = Ahead, Vec3 up = Up)
    {
        result.boxes.push_back(Oriented(section, centre, size, forward, up));
    }

    void Span(float x0, float y0, float z0, float x1, float y1, float z1)
    {
        const Vec3 a{x0, y0, z0}, b{x1, y1, z1};
        CastBox((a + b) * .5f, b - a);
    }

    void Prism(Vec3 a, Vec3 b, float y0, float y1, float width)
    {
        a.y = b.y = 0.f;
        if (y1 - y0 < 1e-4f) return;
        const Vec3 delta = b - a;
        CastBox((a + b) * .5f + Up * ((y0 + y1) * .5f), {width, y1 - y0, Length(delta)}, delta);
    }

    void WallRun(Vec3 a, Vec3 b, float y0, float y1, float width, std::optional<Hole> hole)
    {
        if (!hole)
        {
            Prism(a, b, y0, y1, width);
            return;
        }
        const float length = Length(b - a);
        const Vec3 t = (b - a) / length;
        const Vec3 first = a + t * hole->first;
        const Vec3 last = a + t * hole->last;
        Prism(a, first, y0, y1, width);
        Prism(first, last, y0, hole->floor, width);
        Prism(first, last, hole->head, y1, width);
        Prism(last, b, y0, y1, width);
    }

    void WallX(float z, float x0, float x1, float y0, float y1, std::optional<Hole> opening = {}, float width = Wall)
    {
        if (opening) { opening->first -= x0; opening->last -= x0; }
        WallRun({x0, 0.f, z}, {x1, 0.f, z}, y0, y1, width, opening);
    }

    void WallZ(float x, float z0, float z1, float y0, float y1, std::optional<Hole> opening = {}, float width = Wall)
    {
        if (opening) { opening->first -= z0; opening->last -= z0; }
        WallRun({x, 0.f, z0}, {x, 0.f, z1}, y0, y1, width, opening);
    }

    void RampBetween(Vec3 low, Vec3 high, Vec3 dir, float width, float thick)
    {
        const Vec3 side{dir.z, 0.f, -dir.x};
        const Vec3 delta = high - low;
        const Vec3 slope = Unit(delta);
        Vec3 normal = Cross(slope, side);
        if (normal.y < 0.f) normal = -normal;
        CastBox((low + high) * .5f - normal * (thick * .5f), {width, thick, Length(delta)}, slope, normal);
    }

    void StepRun(Vec3 edge, Vec3 dir, float width, float lowY, float highY)
    {
        // These four authored rises round to two or eight 15 cm risers.
        const int n = std::max(1, static_cast<int>(std::round((highY - lowY) / Course)));
        const float riser = (highY - lowY) / n;
        Vec3 foot = edge - dir * ((n - 1) * Step);
        foot.y = lowY;
        const Vec3 start = foot - dir * Step;
        Vec3 end = foot + dir * ((n - 1) * Step);
        end.y = foot.y + n * riser;
        RampBetween(start, end, dir, width, .3f);
    }

    void SpineWalls(float z0, float z1, float f0, float f1, float s0, float s1)
    {
        const float lo = std::min(f0, f1), hi = std::max(s0, s1);
        for (float x : {-1.5f, 1.5f}) CastBox({x, (lo + hi) * .5f, (z0 + z1) * .5f}, {.16f, hi - lo, z1 - z0});
    }

    void Kit(std::string_view name, Vec3 position, float yaw = 0.f, bool sidecarCollision = false)
    {
        result.kits.push_back({section, name, position, yaw, sidecarCollision});
    }

    void SlopedGuard(Vec3 a, Vec3 b)
    {
        const auto delta = b - a;
        CastBox((a + b) * .5f + Up * (GuardHeight * .5f), {.05f, GuardHeight, Length(delta)}, delta);
    }
};

} // namespace detail

// Original collision-bearing architecture and ordered relevant authored kit requests.
// Geometry inside the sidecars remains owned by the existing asset pipeline.
inline Layout Build()
{
    using detail::Hole;
    detail::Builder b;
    for (const auto span : std::array<std::array<float, 2>, 7>{{
        {0.f, 3.f}, {3.f, 7.8f}, {7.8f, 9.3f}, {9.6f, 16.8f}, {16.8f, 18.3f}, {18.6f, 25.8f}, {25.8f, 27.f}
    }})
    {
        const float z0 = span[0], z1 = span[1];
        const float f0 = FloorAt(z0 + 1e-3f), f1 = FloorAt(z1 - 1e-3f);
        if (std::abs(f0 - f1) < 1e-3f) b.Span(-1.5f, f0 - .25f, z0, 1.5f, f0, z1);
        else b.RampBetween({0.f, f1, z1}, Vec3{0.f, f1, z1} - Ahead * (z1 - z0) + Up * (f0 - f1), -Ahead, 3.f, .25f);
        if (z0 > 3.f - 1e-3f) b.SpineWalls(z0, z1, f0, f1, f0 + Clear, f1 + Clear);
    }
    b.StepRun({0.f, 0.f, 9.3f}, -Ahead, 2.84f, -.9f, -.6f);
    b.SpineWalls(9.3f, 9.6f, -.9f, -.9f, 2.f, 2.f);
    b.StepRun({0.f, 0.f, 18.3f}, -Ahead, 2.84f, -2.1f, -1.8f);
    b.SpineWalls(18.3f, 18.6f, -2.1f, -2.1f, .8f, .8f);

    b.section = Section::CompartmentWalls;
    for (float z : {9.f, 18.f})
    {
        const float f = FloorAt(z - .05f);
        b.WallX(z, -1.5f, 1.5f, f - .25f, f + Clear + .2f, Hole{-1.f, 1.f, f, f + 2.1f});
        b.Kit("Kit_RunCompartmentFrame", {0.f, f, z}, 180.f);
        for (float x : {-.975f, .975f}) b.CastBox({x, f + 1.04f, z - .54f}, {.05f, 2.08f, .96f});
        for (float x : {-.975f, .975f}) b.Kit("Kit_DoorLeaf_SteelRun_DA", {x, f, z - .055f}, 180.f);
    }

    b.section = Section::Shaft;
    const float cut0 = FloorAt(12.f) + Clear, cut1 = FloorAt(15.f) + Clear;
    constexpr float shaftTop = 6.6f;
    b.WallX(12.f, -1.58f, 1.58f, cut0, shaftTop);
    b.WallX(15.f, -1.58f, 1.58f, cut1, shaftTop);
    b.WallZ(-1.5f, 12.f, 15.f, std::min(cut0, cut1), shaftTop);
    b.WallZ(1.5f, 12.f, 15.f, std::min(cut0, cut1), shaftTop);
    b.Span(-1.5f, shaftTop, 12.f, 1.5f, shaftTop + .16f, 15.f);

    b.section = Section::Head;
    b.WallZ(-1.5f, 0.f, 3.f, 0.f, Clear, Hole{1.4f, 2.4f, 0.f, 2.1f});
    b.WallX(0.f, -1.58f, 1.58f, 0.f, Clear, Hole{-.7f, .7f, 0.f, 2.2f});
    b.Span(-1.5f, -.25f, -3.f, 1.5f, 0.f, 0.f);
    b.WallZ(-1.5f, -3.f, 0.f, 0.f, Clear);
    b.WallZ(1.5f, -3.f, 0.f, 0.f, Clear);
    b.WallX(-3.f, -1.58f, 1.58f, 0.f, Clear);
    b.Span(-1.5f, Clear, -3.f, 1.5f, Clear + .16f, 0.f);
    b.Span(-4.5f, -.25f, 0.f, -1.5f, 0.f, 3.f);
    b.WallZ(-4.5f, -.08f, 3.08f, 0.f, 2.4f);
    b.WallX(0.f, -4.5f, -1.5f, 0.f, 2.4f);
    b.WallX(3.f, -4.5f, -1.5f, 0.f, 2.4f);
    b.Span(-4.5f, 2.4f, 0.f, -1.5f, 2.4f + .16f, 3.f);
    b.Span(-2.45f, 0.f, 2.38f, -1.58f, 2.08f, 2.42f);
    b.Kit("Kit_DoorWedge", {-2.4f, 0.f, 2.3f});
    b.Kit("Kit_JanitorCart", {-3.6f, 0.f, 1.2f}, 90.f, true);
    b.Kit("Kit_MopSink", {-4.42f, 0.f, 2.61f}, 90.f, true);
    b.Kit("Kit_MopRack", {-4.42f, 0.f, 2.46f}, 90.f);
    b.Kit("Kit_FloorMachine", {-4.14f, 0.f, .4f}, 90.f, true);
    b.Span(1.5f, -.25f, 0.f, 4.5f, 0.f, 3.f);
    b.WallZ(4.5f, -.08f, 3.08f, 0.f, Clear);
    b.WallX(0.f, 1.5f, 4.5f, 0.f, Clear);
    b.WallX(3.f, 1.5f, 4.5f, 0.f, Clear);
    b.Span(1.5f, Clear, 0.f, 4.5f, Clear + .16f, 3.f);
    b.CastBox({1.5f, (Clear - .02f) * .5f, 1.5f}, {.05f, Clear - .02f, 3.f});
    for (float z : {.105f, 1.375f, 2.895f}) b.Kit("Kit_WireCagePartition_Post", {1.5f, 0.f, z}, -90.f);
    b.Kit("Kit_WireCagePartition_Door", {1.5f, 0.f, .74f}, -90.f);
    b.Kit("Kit_WireCagePartition_Panel1520", {1.5f, 0.f, 2.135f}, -90.f);
    b.Kit("Kit_PlyCabinet", {3.9f, 0.f, 2.6f}, 180.f, true);
    b.Kit("Kit_Crate", {3.6f, 0.f, .6f}, 10.f, true);
    b.Kit("Kit_Crate", {4.f, 0.f, 1.2f}, -6.f, true);
    b.Kit("Kit_ChairDolly8", {2.6f, 0.f, 2.2f}, 30.f, true);
    b.Kit("Kit_PullStation", {-1.42f, 1.2f, .6f}, 90.f);
    b.Kit("Kit_FireBell", {-1.42f, 2.3f, .6f}, 90.f);

    b.section = Section::Goal;
    b.WallX(27.f, -1.58f, 7.58f, Dock - .25f, DockCeil + .16f, Hole{-.5f, .5f, Dock, Dock + 2.1f});
    b.Kit("Kit_DoorFrame_Steel", GoalHinge, 90.f);

    b.section = Section::DockRoom;
    b.Span(-1.5f, Bay - .25f, 27.f, 7.5f, Dock, 33.f);
    b.Span(-1.5f, Bay - .25f, 33.f, 7.5f, Bay, 39.f);
    b.WallZ(-1.5f, 27.f, 39.08f, Bay, DockCeil + .16f);
    b.WallZ(7.5f, 27.f, 39.08f, Bay, DockCeil + .16f);
    b.Span(-1.5f, DockCeil, 27.f, 7.5f, DockCeil + .16f, 39.f);
    b.WallX(39.f, -1.58f, 7.58f, Bay, DockCeil + .16f, Hole{2.67f, 6.33f, Bay, Bay + 4.27f});

    const auto Bollard = [&](float x, float z)
    {
        b.Kit("Kit_Bollard", {x, Bay, z});
        b.CastBox({x, Bay + .55f, z}, {.17f, 1.1f, .17f});
    };
    b.Kit("Kit_OverheadCoilingDoor", {4.5f, Bay, 38.92f}, 180.f);
    b.CastBox({4.5f, (Bay + 1.2f + Bay + 4.27f) * .5f, 39.f}, {3.66f, 3.07f, .06f});
    Bollard(2.45f, 38.7f);
    Bollard(6.55f, 38.7f);
    b.Kit("Kit_DockLeveler", {4.5f, Dock, 33.02f});
    for (float x : {3.3f, 5.7f})
    {
        b.Kit("Kit_DockBumper", {x, Dock - .70f, 33.02f});
        b.CastBox({x, Dock - .45f, 33.1f}, {.25f, .5f, .2f});
    }
    b.Kit("Kit_DockLightPost", {3.f, Dock, 32.8f});
    b.CastBox({3.f, Dock + .9f, 32.8f}, {.08f, 1.8f, .08f});
    for (float x : {-.3f, 1.1f, 2.5f, 3.9f, 5.1f, 6.2f}) b.Kit("Kit_DockEdgeGuard_Stanchion", {x, Dock, 32.9f});
    for (float x : {.4f, 1.8f, 3.2f}) b.Kit("Kit_DockEdgeGuard_Chain_1400", {x, Dock + 1.f, 32.9f});
    b.Kit("Kit_DockEdgeGuard_Chain_1100", {5.65f, Dock + 1.f, 32.9f});
    b.Kit("Kit_DockEdgeGuard_Gate", {3.90f, Dock, 32.9f});
    b.CastBox({(-.22f + 3.9f) * .5f, Dock + .53f, 32.9f}, {3.9f + .22f, 1.07f, .06f});
    b.CastBox({(5.1f + 6.22f) * .5f, Dock + .53f, 32.9f}, {6.22f - 5.1f, 1.07f, .06f});
    b.CastBox({4.5f, Dock + .53f, 32.9f}, {1.2f, 1.07f, .06f});

    b.StepRun({6.82f, 0.f, 33.f}, -Ahead, 1.2f, Bay, Dock);
    b.SlopedGuard({6.18f, Dock, 33.f}, {6.18f, Bay + .15f, 35.1f});
    Bollard(5.9f, 35.7f);
    b.Span(-1.42f, Bay, 33.f, -.22f, Dock, 34.2f);
    b.StepRun({-.22f, 0.f, 33.6f}, -East, 1.2f, Bay, Dock);
    b.Prism({-1.42f, 0.f, 34.16f}, {-.22f, 0.f, 34.16f}, Dock, Dock + GuardHeight, .05f);
    b.SlopedGuard({-.22f, Dock, 34.24f}, {1.88f, Bay + .15f, 34.24f});
    b.Kit("Kit_PlatformTruck", {2.f, Bay, 36.5f});
    b.CastBox({2.f, Bay + .2f, 36.5f}, {.75f, .4f, 1.5f});
    b.Kit("Kit_DumpsterFrontLoad", {-.62f, Bay, 37.2f}, 90.f);
    b.CastBox({-.6f, Bay + .65f, 37.2f}, {1.6f, 1.3f, 1.9f});
    b.Kit("Kit_SteelShelving", {6.6f, Dock, 27.33f}, 0.f, true);
    b.Kit("Kit_PalletLoad_Wrapped_High", {-.75f, Dock, 29.f}, 90.f, true);
    b.Kit("Kit_PalletLoad_Wrapped", {-.75f, Dock, 30.35f}, 90.f, true);
    b.Kit("Kit_ReceivingDesk", {-1.12f, Dock, 31.4f}, 90.f, true);
    b.Kit("Kit_PalletJack", {2.6f, Dock, 27.9f}, 90.f, true);
    b.Kit("Kit_CCTVCamera", {7.05f, Bay + 3.35f, 38.92f}, 180.f);
    for (float x : {2.6f, 6.4f}) b.Kit("Kit_WheelChock_Hung", {x, Dock - .25f, 33.02f});
    b.Kit("Kit_Bollard", {2.35f, Bay, 34.55f}, 0.f, true);
    b.Kit("Kit_HandTruck_Cartons", {5.6f, Dock, 28.f}, 200.f, true);

    b.section = Section::Outside;
    const Vec3 low{4.5f, Bay, 39.f};
    b.RampBetween(low, low + Ahead * 6.f + Up * .75f, Ahead, 6.f, .3f);
    b.WallZ(1.5f, 39.f, 45.f, Bay - .3f, 1.2f, {}, .3f);
    b.WallZ(7.5f, 39.f, 45.f, Bay - .3f, 1.2f, {}, .3f);
    b.WallX(45.f, 1.35f, 7.65f, -3.75f, 1.2f, {}, .3f);
    return b.result;
}

} // namespace frontrooms::migration::sp5_dry
