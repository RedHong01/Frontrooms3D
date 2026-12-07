#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <optional>
#include <vector>

namespace frontrooms::migration::sp1_slide {

// District-local Unity metres; X east, Y up, Z north.
struct Vec2 { float x{}, y{}; };

struct Vec3 {
    float x{}, y{}, z{};
    constexpr Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
    constexpr Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
    constexpr Vec3 operator-() const { return {-x, -y, -z}; }
    constexpr Vec3 operator*(float n) const { return {x * n, y * n, z * n}; }
    constexpr Vec3 operator/(float n) const { return {x / n, y / n, z / n}; }
};

constexpr float Deg2Rad = 3.14159265358979323846f / 180.f;
constexpr float Rad2Deg = 1.f / Deg2Rad;
constexpr float Course = .15f;
constexpr float StandingEye = 1.62f;
constexpr float RideEye = .75f;
constexpr float TeleportLift = .02f;
constexpr float TubX0 = -5.7f, TubX1 = -4.5f, TubZ0 = 2.1f, TubZ1 = 3.9f, TubSeat = 9.3f;
constexpr float Upper = 9.f, UpperLid = 12.f;
constexpr Vec3 TowerCentre{-7.5f, 0.f, 3.f};
constexpr Vec3 RideEnd{1.5f, -.95f, 15.f};

constexpr float Dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
constexpr Vec3 Cross(Vec3 a, Vec3 b)
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float Magnitude(Vec3 a) { return std::sqrt(Dot(a, a)); }
inline Vec3 Normalize(Vec3 a)
{
    const float len = Magnitude(a);
    return len > 1e-5f ? a / len : Vec3{};
}
inline float Lerp(float a, float b, float t) { return a + (b - a) * std::clamp(t, 0.f, 1.f); }
inline Vec3 Lerp(Vec3 a, Vec3 b, float t)
{
    return a + (b - a) * std::clamp(t, 0.f, 1.f);
}

enum class Style { Tub = -1, SLA, SLB, SLC };
enum class Zone { Hall, CrossingRoom, ServiceVoid };

struct Piece {
    Vec3 a, b, centre;
    float a0{}, a1{}, length{}, riseStart{}, riseEnd{}, floor{};
    int courses{}, first{}, last{};
    Style style{};
    Zone zone{};
    bool arc{};
    float Grade() const { return length > 1e-3f ? courses * Course / length : 0.f; }
    bool Near() const { return zone == Zone::Hall && (riseStart - floor < 2.6f || riseStart > Upper - 1.2f); }
};

struct Frame {
    Vec3 point, tangent, right, up;
    float metres{};
    int piece{};
};

class Path {
public:
    Path()
    {
        // FrontRoomsStructuresSlide.BuildPath, table 70 section 3.
        using enum Style;
        using enum Zone;
        Straight(TubX0 + .6f, 3.f, TubX1, 3.f, 0, Tub, Upper, Hall);
        Straight(-4.5f, 3.f, -1.5f, 3.f, 5, SLB, 0.f, Hall);
        Straight(-1.5f, 3.f, 1.5f, 3.f, 5, SLB, 0.f, Hall);
        Straight(1.5f, 3.f, 4.5f, 3.f, 3, SLB, 0.f, Hall);
        Bend(4.5f, 6.f, -90.f, 90.f, 4, 2, SLA, 0.f, Hall);
        Straight(4.5f, 9.f, 1.5f, 9.f, 2, SLA, 0.f, Hall);
        Straight(1.5f, 9.f, -1.5f, 9.f, 2, SLA, 0.f, Hall);
        Straight(-1.5f, 9.f, -4.5f, 9.f, 2, SLA, 0.f, Hall);
        Straight(-4.5f, 9.f, -7.5f, 9.f, 2, SLA, 0.f, Hall);
        Straight(-7.5f, 9.f, -10.5f, 9.f, 2, SLC, 0.f, Hall);
        Straight(-10.5f, 9.f, -13.5f, 9.f, 2, SLC, -.15f, CrossingRoom);
        Bend(-13.5f, 12.f, -90.f, -180.f, 2, 2, SLA, -.15f, CrossingRoom);
        Straight(-16.5f, 12.f, -16.5f, 15.f, 2, SLA, -.15f, CrossingRoom);
        Straight(-16.5f, 15.f, -16.5f, 18.f, 2, SLA, -.15f, CrossingRoom);
        Straight(-16.5f, 18.f, -16.5f, 21.f, 2, SLC, -.15f, CrossingRoom);
        Straight(-16.5f, 21.f, -16.5f, 24.f, 2, SLC, 0.f, ServiceVoid);
        Bend(-13.5f, 24.f, 180.f, 90.f, 2, 2, SLC, 0.f, ServiceVoid);
        Straight(-13.5f, 27.f, -10.5f, 27.f, 2, SLC, 0.f, ServiceVoid);
        Bend(-10.5f, 24.f, 90.f, 0.f, 2, 2, SLC, 0.f, ServiceVoid);
        Straight(-7.5f, 24.f, -7.5f, 21.f, 1, SLC, 0.f, ServiceVoid);
        Straight(-7.5f, 21.f, -7.5f, 18.f, 2, SLC, 0.f, Hall);
        Bend(-4.5f, 18.f, 180.f, 270.f, 2, 2, SLB, 0.f, Hall);
        Straight(-4.5f, 15.f, -1.5f, 15.f, 0, SLB, 0.f, Hall);
        MakeFrames();
    }

    const std::vector<Piece>& Pieces() const { return pieces; }
    const std::vector<Frame>& Frames() const { return frames; }
    float Length() const { return frames.back().metres; }

    int SampleAt(float metres) const
    {
        int lo = 0;
        int hi = static_cast<int>(frames.size()) - 1;
        while (hi - lo > 1)
        {
            const int mid = (lo + hi) / 2;
            if (frames[mid].metres <= metres) lo = mid;
            else hi = mid;
        }
        return lo;
    }

    float Heading(int sample) const
    {
        const Vec3 t = frames[std::clamp(sample, 0, static_cast<int>(frames.size()) - 1)].tangent;
        return std::atan2(t.x, t.z) * Rad2Deg;
    }

private:
    void Straight(float x0, float z0, float x1, float z1, int courses, Style style, float floor, Zone zone)
    {
        Piece p{};
        p.a = {x0, 0.f, z0};
        p.b = {x1, 0.f, z1};
        p.length = Magnitude(p.b - p.a);
        p.courses = courses;
        p.style = style;
        p.floor = floor;
        p.zone = zone;
        Add(p);
    }

    void Bend(float cx, float cz, float from, float to, int bays, int courses, Style style, float floor, Zone zone)
    {
        const float step = (to - from) / bays;
        for (int k = 0; k < bays; ++k)
        {
            Piece p{};
            p.arc = true;
            p.centre = {cx, 0.f, cz};
            p.a0 = from + step * k;
            p.a1 = from + step * (k + 1);
            p.courses = courses;
            p.style = style;
            p.floor = floor;
            p.zone = zone;
            p.a = Plan(p, 0.f);
            p.b = Plan(p, 1.f);
            p.length = 3.f * std::abs(p.a1 - p.a0) * Deg2Rad;
            Add(p);
        }
    }

    static Vec3 Plan(const Piece& p, float t)
    {
        if (!p.arc) return Lerp(p.a, p.b, t);
        const float angle = Lerp(p.a0, p.a1, t) * Deg2Rad;
        return p.centre + Vec3{std::cos(angle) * 3.f, 0.f, std::sin(angle) * 3.f};
    }

    void Add(Piece p)
    {
        p.riseStart = level;
        level -= p.courses * Course;
        p.riseEnd = level;
        const int segments = std::max(2, static_cast<int>(std::ceil(p.length / .1f)));
        p.first = frames.empty() ? 0 : static_cast<int>(frames.size()) - 1;
        for (int k = frames.empty() ? 0 : 1; k <= segments; ++k)
        {
            const float t = k / static_cast<float>(segments);
            Frame frame{};
            frame.point = Plan(p, t);
            frame.point.y = Lerp(p.riseStart, p.riseEnd, t);
            frame.piece = static_cast<int>(pieces.size());
            frames.push_back(frame);
        }
        p.last = static_cast<int>(frames.size()) - 1;
        pieces.push_back(p);
    }

    void MakeFrames()
    {
        for (int i = 0, count = static_cast<int>(frames.size()); i < count; ++i)
        {
            Frame& f = frames[i];
            const Vec3 a = frames[std::max(0, i - 1)].point;
            const Vec3 b = frames[std::min(count - 1, i + 1)].point;
            f.tangent = Normalize(b - a);
            f.right = Normalize({f.tangent.z, 0.f, -f.tangent.x});
            f.up = Normalize(Cross(f.tangent, f.right));
            if (i > 0) f.metres = frames[i - 1].metres + Magnitude(f.point - a);
        }
    }

    float level = TubSeat;
    std::vector<Piece> pieces;
    std::vector<Frame> frames;
};

struct Stop {
    Vec3 floor;
    float yaw{}, pitch{};
};

inline Stop Face(Vec3 floor, Vec3 lookAt)
{
    const Vec3 delta = lookAt - (floor + Vec3{0.f, StandingEye, 0.f});
    const float flat2 = delta.x * delta.x + delta.z * delta.z;
    const float flat = std::sqrt(flat2);
    const float yaw = flat2 > 1e-6f ? std::atan2(delta.x, delta.z) * Rad2Deg : 0.f;
    const float pitch = flat > 1e-3f ? std::clamp(-std::atan2(delta.y, flat) * Rad2Deg, -30.f, 30.f) : 0.f;
    return {floor, yaw, pitch};
}

inline std::array<Stop, 5> Stops()
{
    return {
        Face({-9.f, 0.f, 13.5f}, {6.f, 1.62f, 9.f}),
        Face({(TubX0 + TubX1) * .5f, TubSeat, 3.f}, {4.5f, 7.6f, 3.f}),
        Face({3.f, 0.f, 10.4f}, {-2.5f, .8f, 15.5f}),
        Face({9.2f, 2.4f, 20.2f}, {-1.f, 1.4f, 13.f}),
        Face({-4.6f, 0.f, 6.4f}, {-7.5f, 2.f, 3.f})
    };
}

inline float SpeedFor(float grade)
{
    constexpr std::array<float, 6> grades{0.f, .05f, .10f, .127f, .15f, .25f};
    constexpr std::array<float, 6> speeds{3.f, 4.f, 5.3f, 5.8f, 6.3f, 7.f};
    if (grade <= grades.front()) return speeds.front();
    if (grade >= grades.back()) return speeds.back();
    for (size_t k = 0; k + 1 < grades.size(); ++k)
        if (grade <= grades[k + 1])
            return Lerp(speeds[k], speeds[k + 1], (grade - grades[k]) / (grades[k + 1] - grades[k]));
    return speeds.back();
}

inline bool InTub(Vec3 feet)
{
    return feet.x > TubX0 - .05f && feet.x < TubX1 + .05f
        && feet.z > TubZ0 - .05f && feet.z < TubZ1 + .05f
        && feet.y > TubSeat - .2f && feet.y < TubSeat + .6f;
}

enum class StartResult { Unavailable, RelayDenied, Started };

struct Pose {
    Vec3 feet;
    float yaw{}, pitch{};
    bool standing{};
    bool returnedToTubStop{};
};

class Ride {
public:
    bool IsRiding() const { return riding; }
    bool IsRed() const { return red; }
    bool ShowPrompt(Vec3 feet) const { return !riding && InTub(feet); }
    float Yaw() const { return heading + yawOffset; }
    float Pitch() const { return pitch; }
    float Distance() const { return distance; }
    float Speed() const { return speed; }
    float Splash() const { return splash; }

    StartResult Begin(const Path& path, Vec3 localFeet, bool relay, float currentPitch)
    {
        if (!ShowPrompt(localFeet)) return StartResult::Unavailable;
        if (relay) return StartResult::RelayDenied;
        riding = true;
        distance = 0.f;
        speed = 0.f;
        splash = -1.f;
        redUntil = std::numeric_limits<float>::max();
        heading = path.Heading(0);
        yawOffset = 0.f;
        pitch = std::clamp(currentPitch, -70.f, 70.f);
        return StartResult::Started;
    }

    void Aim(float mouseX, float mouseY)
    {
        if (!riding) return;
        yawOffset = std::clamp(yawOffset + mouseX, -70.f, 70.f);
        pitch = std::clamp(pitch - mouseY, -70.f, 70.f);
    }

    std::optional<Pose> Advance(const Path& path, float dt, float now)
    {
        if (!riding) return {};
        const auto& frames = path.Frames();
        constexpr Vec3 eyeOffset{0.f, RideEye - StandingEye, 0.f};
        if (splash < 0.f)
        {
            const Frame& frame = frames[path.SampleAt(distance)];
            const Piece& p = path.Pieces()[frame.piece];
            const float target = p.style == Style::Tub ? 1.5f : SpeedFor(p.Grade());
            speed += (target - speed) * (1.f - std::exp(-dt / 1.f));
            distance += speed * dt;
            if (distance >= path.Length()) splash = 0.f;
            else
            {
                const auto j = path.SampleAt(distance);
                const auto& a = frames[j];
                const auto& b = frames[j + 1];
                const float t = b.metres > a.metres ? (distance - a.metres) / (b.metres - a.metres) : 0.f;
                return OnPath(Lerp(a.point, b.point, t) + eyeOffset, path.Heading(j));
            }
        }
        splash += dt / .6f;
        const float t = std::clamp(splash, 0.f, 1.f);
        const float eased = -2.f * t * t * t + 3.f * t * t;
        if (splash < 1.f) return OnPath(Lerp(frames.back().point + eyeOffset, RideEnd, eased), 90.f);
        redUntil = now + 4.f;
        return Stand(RideEnd, 90.f, true);
    }

    // Observe the actual walker feet after Advance, as in FrontRoomsStructuresSlide.Tick.
    void ObserveFeet(Vec3 feet, float now)
    {
        const float x = feet.x - TowerCentre.x;
        const float z = feet.z - TowerCentre.z;
        if (!enteredStart && feet.y > Upper - .3f && feet.y < UpperLid
            && feet.x > -10.5f && feet.x < 4.5f && feet.z > 0.f && feet.z < 6.f
            && std::sqrt(x * x + z * z) > 1.9f)
        {
            enteredStart = true;
            clickAt = now + 1.2f;
        }
        red = riding || now < redUntil;
        if (!clicked)
        {
            red = true;
            if (clickAt > 0.f && now >= clickAt)
            {
                clicked = true;
                redUntil = 0.f;
                red = false;
            }
        }
    }

    std::optional<Pose> Arrive(const Stop& stop, float now)
    {
        if (!riding) return {};
        redUntil = now + 4.f;
        return Stand(stop.floor, stop.yaw);
    }

    std::optional<Pose> Leave(Vec3 localFeet, float currentYaw)
    {
        if (!riding) return {};
        return Stand(localFeet, currentYaw);
    }

private:
    Pose OnPath(Vec3 feet, float newHeading)
    {
        heading = newHeading;
        return {feet, Yaw(), pitch, false, false};
    }

    Pose Stand(Vec3 floor, float yaw, bool returnedToTubStop = false)
    {
        riding = false;
        heading = yaw;
        yawOffset = 0.f;
        pitch = 0.f;
        return {floor + Vec3{0.f, TeleportLift, 0.f}, yaw, pitch, true, returnedToTubStop};
    }

    float distance{}, speed{}, splash = -1.f;
    float heading{}, yawOffset{}, pitch{};
    float redUntil = std::numeric_limits<float>::max();
    float clickAt = -1.f;
    bool riding{}, enteredStart{}, clicked{}, red = true;
};

// LowCollider is a separate solid oriented prism. The swept flume mesh has no collider.
struct LowBlock {
    Vec3 from, to;
    float floor{}, top{}, thickness{};
    int piece{};
};

inline std::vector<LowBlock> LowColliders(const Path& path)
{
    std::vector<LowBlock> result;
    const auto& pieces = path.Pieces();
    for (int k = 1; k < static_cast<int>(pieces.size()); ++k)
    {
        const Piece& p = pieces[k];
        if (p.riseStart - p.floor < .6f + 1e-3f || (p.riseEnd - p.floor < 2.4f && p.zone == Zone::Hall))
            result.push_back({p.a, p.b, p.floor, std::max(p.riseStart, p.riseEnd) + .72f, 1.1f, k});
    }
    return result;
}

} // namespace frontrooms::migration::sp1_slide
