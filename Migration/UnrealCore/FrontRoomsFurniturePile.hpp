#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <vector>

// The source solver branches on float thresholds that change under fast-math reassociation.
#if defined(_MSC_VER) && !defined(__clang__)
#pragma float_control(precise, on, push)
#endif

namespace frontrooms::migration {

enum class PileRest : std::uint8_t { Upright, Back, Front, Side, Inverted, EdgeLean };
enum class PileTableau : std::uint8_t { CentreSculpture, CopyPasteRow, CeilingStuck, OfficeCluster, ZeroPile };
enum class PileClass : std::uint8_t { Seat, Table, Case, Soft, Tall, Screen, Crate, Small, Other };

struct PileVector {
    float x = 0, y = 0, z = 0;
    constexpr PileVector operator+(PileVector v) const { return {x + v.x, y + v.y, z + v.z}; }
    constexpr PileVector operator-(PileVector v) const { return {x - v.x, y - v.y, z - v.z}; }
    constexpr PileVector operator-() const { return {-x, -y, -z}; }
    constexpr PileVector operator*(float n) const { return {x * n, y * n, z * n}; }
    PileVector Scale(PileVector v) const { return {x * v.x, y * v.y, z * v.z}; }
    float Dot(PileVector v) const { return x * v.x + y * v.y + z * v.z; }
    PileVector Cross(PileVector v) const { return {y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x}; }
    float Length() const { return std::sqrt(x * x + y * y + z * z); }
    PileVector Normalized() const {
        const float length = Length();
        return length > .00001f ? PileVector{x / length, y / length, z / length} : PileVector{};
    }
};

struct PileRotation {
    float x = 0, y = 0, z = 0, w = 1;
    PileRotation operator*(PileRotation r) const {
        return {w * r.x + x * r.w + y * r.z - z * r.y, w * r.y + y * r.w + z * r.x - x * r.z,
            w * r.z + z * r.w + x * r.y - y * r.x, w * r.w - x * r.x - y * r.y - z * r.z};
    }
    PileVector operator*(PileVector p) const {
        // Unity's expanded Quaternion * Vector3 operation.
        const float xx2 = x * 2.f, yy2 = y * 2.f, zz2 = z * 2.f;
        const float xx = x * xx2, yy = y * yy2, zz = z * zz2;
        const float xy = x * yy2, xz = x * zz2, yz = y * zz2;
        const float wx = w * xx2, wy = w * yy2, wz = w * zz2;
        return {(1.f - (yy + zz)) * p.x + (xy - wz) * p.y + (xz + wy) * p.z,
            (xy + wz) * p.x + (1.f - (xx + zz)) * p.y + (yz - wx) * p.z,
            (xz - wy) * p.x + (yz + wx) * p.y + (1.f - (xx + yy)) * p.z};
    }
    PileRotation Inverse() const {
        const float squared = x * x + y * y + z * z + w * w;
        const float inv = squared > 0.f ? 1.f / squared : 0.f;
        return {-x * inv, -y * inv, -z * inv, w * inv};
    }
};

struct PileSupport {
    PileVector center;
    float width = 0, depth = 0;
};
struct PileKit {
    std::string name, sourceModel;
    PileClass category = PileClass::Other;
    PileVector minimum, maximum;
    std::vector<PileRest> states;
    std::vector<PileSupport> supports;
    float tolerance = .25f;
    int mass = 0;
    bool officePalette = false, officeOnly = false, topper = false, walkthrough = false;
    bool Allows(PileRest state) const { return std::find(states.begin(), states.end(), state) != states.end(); }
};
struct PilePlacement {
    std::size_t kit = 0;
    PileRest rest = PileRest::Upright;
    PileVector localPosition;
    PileRotation rotation;
    int copyGroup = -1;
    bool blocks = false;
};
struct FurniturePilePlan {
    PileTableau tableau = PileTableau::CentreSculpture;
    float heightLimit = 0;
    std::vector<PilePlacement> placements;
};

namespace pile_detail {

inline constexpr float Pi = 3.14159274f, DegToRad = Pi * 2.f / 360.f, RadToDeg = 1.f / DegToRad;
inline constexpr float CeilingClearance = .06f, OverlapBudget = .22f, TopMargin = .05f, OverlapMargin = .01f;
inline constexpr PileVector Right{1, 0, 0}, Up{0, 1, 0}, Forward{0, 0, 1};
inline constexpr std::array QuarterYaws{0.f, 90.f, 180.f, 270.f};
inline constexpr std::array RowYawSteps{0.f, 3.f, 7.f};
inline constexpr std::array RunYawSteps{3.f, 7.f, 15.f, 90.f};
inline constexpr std::array RunAxes{Right, Forward};

inline PileRotation Rotation(float degrees, PileVector axis) {
    const float angle = (degrees * DegToRad) * .5f;
    const auto v = axis * std::sin(angle);
    return {v.x, v.y, v.z, std::cos(angle)};
}
inline PileRotation Euler(float x, float y, float z) { return Rotation(y, Up) * Rotation(x, Right) * Rotation(z, Forward); }
inline PileRotation RestRotation(PileRest rest) {
    static const std::array rotations{PileRotation{}, Euler(-90, 0, 0), Euler(90, 0, 0),
        Euler(0, 0, 90), Euler(180, 0, 0), PileRotation{}};
    return rotations[static_cast<std::size_t>(rest)];
}
inline float Lerp(float a, float b, float t) { return a + (b - a) * t; }
inline int Round(float value) {
    const auto low = static_cast<int>(std::floor(value));
    const float fraction = value - static_cast<float>(low);
    return fraction > .5f || (fraction == .5f && low % 2 != 0) ? low + 1 : low;
}

class Rng {
public:
    explicit Rng(std::int32_t seed) : state_(static_cast<std::uint32_t>(seed) * 747796405u + 2891336453u) {
        if (!state_) state_ = 1;
    }
    float Next() {
        state_ ^= state_ << 13;
        state_ ^= state_ >> 17;
        state_ ^= state_ << 5;
        return static_cast<float>(state_ & 0xffffffu) / 16777216.f;
    }
    float Range(float a, float b) { return a + (b - a) * Next(); }
    int Range(int a, int b) { return a + std::min(b - a - 1, static_cast<int>(Next() * static_cast<float>(b - a))); }
    bool Chance(float p) { return Next() < p; }
    template<class List>
    const auto& Pick(const List& list) { return list[static_cast<std::size_t>(Range(0, static_cast<int>(list.size())))]; }

private:
    std::uint32_t state_;
};

struct Piece {
    const PileKit* kit;
    std::size_t index;
    PileVector size, center, half;
    float volume, halfMagnitude;

    explicit Piece(const PileKit& item, std::size_t i) : kit(&item), index(i), size(item.maximum - item.minimum),
        center((item.minimum + item.maximum) * .5f), half(size * .5f),
        volume(std::max(1e-4f, size.x * size.y * size.z)), halfMagnitude(half.Length()) {}
};

using Pieces = std::vector<const Piece*>;
template<class Predicate>
Pieces Filter(const Pieces& input, Predicate keep) {
    Pieces output;
    for (const Piece* p : input)
        if (keep(*p)) output.push_back(p);
    return output;
}
inline bool Category(const Piece& p, PileClass category) { return p.kit->category == category; }

struct Placed {
    const Piece* piece;
    PileRest rest;
    PileRotation rotation, inverse;
    PileVector position, center, extent;
    std::array<PileVector, 3> axes;
    std::array<PileVector, 8> corners;
    float top = 0;
    int copyGroup = -1;

    Placed(const Piece& item, PileRest state, PileRotation rot, PileVector at, int group = -1) :
        piece(&item), rest(state), rotation(rot), inverse(rot.Inverse()), position(at),
        axes{rot * Right, rot * Up, rot * Forward}, copyGroup(group) {
        const auto a = axes[0], b = axes[1], c = axes[2], h = piece->half;
        extent = {std::abs(a.x) * h.x + std::abs(b.x) * h.y + std::abs(c.x) * h.z,
            std::abs(a.y) * h.x + std::abs(b.y) * h.y + std::abs(c.y) * h.z,
            std::abs(a.z) * h.x + std::abs(b.z) * h.y + std::abs(c.z) * h.z};
        UpdatePosition();
    }
    void UpdatePosition() {
        center = position + rotation * piece->center;
        top = std::numeric_limits<float>::lowest();
        int i = 0;
        for (const float x : {-1.f, 1.f})
            for (const float y : {-1.f, 1.f})
                for (const float z : {-1.f, 1.f}) {
                    auto& corner = corners[i++];
                    corner = center + rotation * piece->half.Scale({x, y, z});
                    top = std::max(top, corner.y);
                }
    }
    void Ground(float y) {
        float minimum = std::numeric_limits<float>::max();
        for (const auto corner : corners) minimum = std::min(minimum, corner.y);
        position = position + Up * (y - minimum);
        UpdatePosition();
    }
    bool Contains(PileVector p, float pad = 0.f) const {
        const auto local = inverse * (p - center), h = piece->half;
        return std::abs(local.x) <= h.x + pad && std::abs(local.y) <= h.y + pad && std::abs(local.z) <= h.z + pad;
    }
    float Extent(PileVector direction) const {
        const auto h = piece->half;
        return std::abs(axes[0].Dot(direction)) * h.x + std::abs(axes[1].Dot(direction)) * h.y +
            std::abs(axes[2].Dot(direction)) * h.z;
    }
};

struct Plan {
    float radius, ceiling, heightLimit;
    std::vector<Placed> placements;
    float totalVolume = 0.f, overlap = 0.f;
    int nextCopyGroup = 0;
    Plan(float r, float c, float maxHeight) : radius(r), ceiling(c), heightLimit(maxHeight) {}
    const Placed& Highest() const {
        const Placed* best = &placements.front();
        for (const auto& p : placements)
            if (p.rest != PileRest::EdgeLean && p.top > best->top) best = &p;
        return *best;
    }
    float TopAt(PileVector horizontal) const;
    bool Commit(const Placed& p, bool sameGroupAllowed = false, bool interlocked = false);
};

inline float Plan::TopAt(PileVector xz) const {
    float y = 0.f;
    for (const auto& p : placements) {
        if (p.rest == PileRest::EdgeLean || std::abs(xz.x - p.center.x) > p.extent.x + TopMargin ||
            std::abs(xz.z - p.center.z) > p.extent.z + TopMargin ||
            !p.Contains({xz.x, p.center.y, xz.z}, .02f)) continue;
        const auto& supports = p.piece->kit->supports;
        if (p.rest == PileRest::Upright && !supports.empty()) {
            const auto local = p.inverse * (PileVector{xz.x, 0, xz.z} - PileVector{p.position.x, 0, p.position.z});
            for (const auto& support : supports)
                if (std::abs(local.x - support.center.x) <= support.width * .5f + .02f &&
                    std::abs(local.z - support.center.z) <= support.depth * .5f + .02f)
                    y = std::max(y, p.position.y + support.center.y);
        } else y = std::max(y, p.top);
    }
    return y;
}

inline std::array<PileVector, 9> BottomSamples(const Placed& p) {
    const float largest = std::numeric_limits<float>::max();
    float minY = largest;
    for (const auto c : p.corners) minY = std::min(minY, c.y);
    const auto low = std::count_if(p.corners.begin(), p.corners.end(), [=](auto c) { return c.y < minY + .05f; });
    float x0 = largest, x1 = -largest, z0 = largest, z1 = -largest;
    for (const auto c : p.corners) {
        if (low >= 3 && !(c.y < minY + .05f)) continue;
        x0 = std::min(x0, c.x); x1 = std::max(x1, c.x);
        z0 = std::min(z0, c.z); z1 = std::max(z1, c.z);
    }
    std::array<PileVector, 9> result;
    int index = 0;
    for (int a = 0; a < 3; ++a)
        for (int b = 0; b < 3; ++b)
            result[index++] = {Lerp(x0, x1, .15f + .35f * static_cast<float>(a)), minY,
                Lerp(z0, z1, .15f + .35f * static_cast<float>(b))};
    return result;
}

inline float Overlap(const Placed& a, const Placed& b) {
    const auto d = a.center - b.center, x = a.extent, y = b.extent;
    if (std::abs(d.x) > x.x + y.x + OverlapMargin || std::abs(d.y) > x.y + y.y + OverlapMargin ||
        std::abs(d.z) > x.z + y.z + OverlapMargin || d.Length() > a.piece->halfMagnitude + b.piece->halfMagnitude) return 0.f;
    int inside = 0;
    for (const float i : {-.75f, -.25f, .25f, .75f})
        for (const float j : {-.75f, -.25f, .25f, .75f})
            for (const float k : {-.75f, -.25f, .25f, .75f})
                if (b.Contains(a.center + a.rotation * a.piece->half.Scale({i, j, k}))) ++inside;
    return static_cast<float>(inside) / 64.f;
}

inline bool AlmostCoplanar(const Placed& a, const Placed& b) {
    const auto h = a.piece->half, k = b.piece->half;
    const std::array ha{h.x, h.y, h.z}, hb{k.x, k.y, k.z};
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 3; ++j) {
            const auto n = a.axes[i];
            if (std::abs(n.Dot(b.axes[j])) < .9994f) continue;
            const auto ca = a.center.Dot(n), cb = b.center.Dot(n);
            for (const float sa : {-1.f, 1.f})
                for (const float sb : {-1.f, 1.f})
                    if (std::abs((ca + sa * ha[i]) - (cb + sb * hb[j])) < .003f) return true;
        }
    return false;
}

inline bool Plan::Commit(const Placed& p, bool sameGroupAllowed, bool interlocked) {
    if (p.rest != PileRest::EdgeLean && !interlocked) {
        const auto samples = BottomSamples(p);
        const auto supported = std::count_if(samples.begin(), samples.end(), [&](auto pt) {
            return pt.y < .03f || std::abs(TopAt(pt) - pt.y) < .03f;
        });
        const float need = p.rest == PileRest::Inverted && Category(*p.piece, PileClass::Seat) ? .33f : .5f;
        if (static_cast<float>(supported) / 9.f < need) return false;
    }
    for (const auto c : p.corners)
        if (std::sqrt(c.x * c.x + c.z * c.z) > radius || c.y > heightLimit || c.y < -.02f) return false;
    float own = 0.f, added = 0.f;
    for (const auto& other : placements) {
        const float amount = Overlap(p, other);
        if (amount <= 0.f) continue;
        if (amount > .8f) return false;
        if (sameGroupAllowed && p.copyGroup >= 0 && p.copyGroup == other.copyGroup) {
            if (amount > .45f) return false;
            continue;
        }
        if (AlmostCoplanar(p, other)) return false;
        own += amount;
        added += amount * p.piece->volume;
    }
    const float total = totalVolume + p.piece->volume;
    if (own > p.piece->kit->tolerance || overlap + added > OverlapBudget * total) return false;
    placements.push_back(p);
    totalVolume = total;
    overlap += added;
    return true;
}

inline Placed Make(const Piece& piece, PileRest rest, PileRotation yaw, PileVector position, float floorY) {
    Placed p(piece, rest, yaw * RestRotation(rest), position);
    p.Ground(floorY);
    return p;
}
inline Placed Resting(const Plan& plan, const Piece& piece, PileRest rest, PileRotation yaw, PileVector position) {
    auto p = Make(piece, rest, yaw, position, 0.f);
    float top = 0.f;
    for (const auto sample : BottomSamples(p)) top = std::max(top, plan.TopAt(sample));
    p.Ground(top);
    return p;
}
inline PileRest PickRest(const Piece& piece, Rng& rng) {
    std::vector<PileRest> options;
    for (auto state : piece.kit->states)
        if (state != PileRest::EdgeLean) options.push_back(state);
    if (options.empty()) return PileRest::Upright;
    return rng.Chance(.4f) && piece.kit->Allows(PileRest::Upright) ? PileRest::Upright : rng.Pick(options);
}
inline PileVector Radial(float radius, float theta) { return {std::cos(theta) * radius, 0.f, std::sin(theta) * radius}; }

inline bool TryBase(Plan& plan, const Pieces& pool, Rng& rng, float minRadius = 0.f) {
    if (pool.empty()) return false;
    for (int attempt = 0; attempt < 10; ++attempt) {
        const auto& piece = *rng.Pick(pool);
        const auto rest = piece.kit->Allows(PileRest::Back) && rng.Chance(.3f) ? PileRest::Back : PileRest::Upright;
        const auto radius = Lerp(minRadius, .55f, rng.Next()) * plan.radius;
        const auto theta = rng.Range(0.f, Pi * 2.f);
        const auto quadrant = rng.Pick(QuarterYaws);
        const auto yaw = quadrant + rng.Range(-12.f, 12.f);
        if (plan.Commit(Make(piece, rest, Rotation(yaw, Up), Radial(radius, theta), 0.f))) return true;
    }
    return false;
}

inline bool TryLean(Plan& plan, const Pieces& pool, Rng& rng) {
    if (pool.empty() || plan.placements.empty()) return false;
    for (int attempt = 0; attempt < 12; ++attempt) {
        const auto& piece = *rng.Pick(pool);
        const auto& target = rng.Pick(plan.placements);
        if (target.rest == PileRest::EdgeLean) continue;
        const auto dir = Radial(1.f, rng.Range(0.f, Pi * 2.f));
        const auto yaw = std::atan2(dir.x, dir.z) * RadToDeg + (rng.Chance(.5f) ? 0.f : 180.f);
        const auto depth = piece.half.z;
        const auto center = PileVector{target.center.x, 0.f, target.center.z};
        const auto position = center + dir * (target.Extent(dir) + depth + .03f);
        const auto stand = Make(piece, PileRest::Upright, Rotation(yaw, Up), position, 0.f);
        auto pivot = stand.center - dir * depth;
        pivot.y = 0.f;
        const auto axis = Up.Cross(-dir).Normalized();
        float contact = -1.f;
        for (float deg = 6.f; deg <= 58.f; deg += 2.f) {
            const auto q = Rotation(deg, axis);
            const Placed trial(piece, PileRest::EdgeLean, q * stand.rotation, pivot + q * (stand.position - pivot));
            if (Overlap(trial, target) > .004f) { contact = deg; break; }
        }
        if (contact < 0.f) continue;
        const auto angle = contact + rng.Range(2.f, 6.f);
        if (angle < 30.f || angle > 52.f) continue;
        const auto q = Rotation(angle, axis);
        Placed lean(piece, PileRest::EdgeLean, q * stand.rotation, pivot + q * (stand.position - pivot));
        lean.Ground(0.f);
        if (plan.Commit(lean)) return true;
    }
    return false;
}

inline bool TryStack(Plan& plan, const Pieces& pool, Rng& rng, std::optional<PileRest> prefer, bool highest) {
    if (pool.empty()) return false;
    for (int attempt = 0; attempt < 22; ++attempt) {
        const auto& piece = *rng.Pick(pool);
        const auto rest = prefer && piece.kit->Allows(*prefer) ? *prefer : PickRest(piece, rng);
        const auto quadrant = rng.Pick(QuarterYaws);
        const auto yaw = quadrant + rng.Range(-20.f, 20.f);
        const Placed* support = plan.placements.empty() ? nullptr : &(highest ? plan.Highest() : rng.Pick(plan.placements));
        if (support && (support->rest == PileRest::EdgeLean || (support->rest == PileRest::Inverted &&
            (Category(*support->piece, PileClass::Seat) || Category(*support->piece, PileClass::Table))))) support = nullptr;
        PileVector position;
        if (support) {
            const auto c = support->center;
            const auto spread = std::min(support->Extent(Right), support->Extent(Forward)) * .3f;
            position = {c.x + rng.Range(-spread, spread), 0.f, c.z + rng.Range(-spread, spread)};
        } else {
            const auto radius = rng.Range(0.f, .55f) * plan.radius;
            position = Radial(radius, rng.Range(0.f, Pi * 2.f));
        }
        if (plan.Commit(Resting(plan, piece, rest, Rotation(yaw, Up), position))) return true;
    }
    return false;
}

inline void CopyRun(Plan& plan, const Pieces& pool, Rng& rng, int copies) {
    if (pool.empty()) return;
    auto it = std::find_if(plan.placements.rbegin(), plan.placements.rend(), [&](const auto& p) {
        return p.rest != PileRest::EdgeLean && std::find(pool.begin(), pool.end(), p.piece) != pool.end();
    });
    if (it == plan.placements.rend()) {
        if (!TryStack(plan, pool, rng, {}, false)) return;
        it = plan.placements.rbegin();
    }
    if (it->copyGroup < 0) it->copyGroup = plan.nextCopyGroup++;
    Placed previous = *it;
    const auto axis = rng.Pick(RunAxes);
    const auto step = previous.piece->size.Scale(axis).Length() * rng.Range(.15f, .45f);
    const auto yaw = Rotation(rng.Pick(RunYawSteps), Up);
    for (int i = 0; i < copies; ++i) {
        auto direction = previous.rotation * axis;
        direction.y = 0.f;
        const auto position = previous.position + direction.Normalized() * step;
        Placed copy(*previous.piece, previous.rest, yaw * previous.rotation, position, previous.copyGroup);
        copy.Ground(previous.position.y < .01f ? 0.f : plan.TopAt(position));
        if (!plan.Commit(copy, true)) break;
        previous = copy;
    }
}

inline void Spike(Plan& plan, const Pieces& pool, Rng& rng) {
    if (pool.empty() || plan.placements.empty()) return;
    for (int attempt = 0; attempt < 8; ++attempt) {
        const auto& piece = *rng.Pick(pool);
        const auto c = plan.Highest().center;
        const PileVector p{c.x + rng.Range(-.15f, .15f), 0.f, c.z + rng.Range(-.15f, .15f)};
        const float pitch = rng.Range(-8.f, 8.f), yaw = rng.Range(0.f, 360.f), roll = rng.Range(-8.f, 8.f);
        if (plan.Commit(Resting(plan, piece, PileRest::Upright, Euler(pitch, yaw, roll), p))) return;
    }
}

inline void Satellite(Plan& plan, const Pieces& pool, Rng& rng) {
    if (pool.empty()) return;
    for (int attempt = 0; attempt < 6; ++attempt) {
        const auto& piece = *rng.Pick(pool);
        const auto radius = rng.Range(.7f, .95f) * plan.radius;
        const auto theta = rng.Range(0.f, Pi * 2.f);
        const auto rest = piece.kit->Allows(PileRest::Side) && rng.Chance(.3f) ? PileRest::Side : PileRest::Upright;
        if (plan.Commit(Make(piece, rest, Rotation(rng.Range(0.f, 360.f), Up), Radial(radius, theta), 0.f))) return;
    }
}

inline void Centre(Plan& plan, const Pieces& lib, Rng& rng) {
    const auto bases = Filter(lib, [](const Piece& p) { return p.kit->mass >= 2; });
    const auto mids = Filter(lib, [](const Piece& p) { return !Category(p, PileClass::Small) && !Category(p, PileClass::Tall); });
    const auto seats = Filter(lib, [](const Piece& p) { return Category(p, PileClass::Seat) || Category(p, PileClass::Table); });
    const auto leans = Filter(lib, [](const Piece& p) { return p.kit->Allows(PileRest::EdgeLean); });
    const auto tall = Filter(lib, [](const Piece& p) { return Category(p, PileClass::Tall); });
    const auto tops = Filter(lib, [](const Piece& p) { return p.kit->topper; });
    const auto small = Filter(lib, [](const Piece& p) { return Category(p, PileClass::Small); });
    const float r = plan.radius;
    for (int i = 0, n = std::clamp(Round(r * 1.3f), 2, 5); i < n; ++i) TryBase(plan, bases.empty() ? mids : bases, rng);
    for (int i = 0, n = std::clamp(Round(r * .8f), 1, 3); i < n; ++i) TryLean(plan, leans, rng);
    for (int i = 0, n = std::clamp(Round(r * 3.2f), 4, 12); i < n; ++i) TryStack(plan, mids, rng, {}, rng.Chance(.45f));
    for (int i = 0, n = rng.Range(2, 5); i < n; ++i) TryStack(plan, seats, rng, PileRest::Inverted, rng.Chance(.3f));
    if (!seats.empty()) CopyRun(plan, seats, rng, rng.Range(3, 6));
    for (int i = 0, n = std::clamp(Round(r * 1.5f), 2, 5); i < n; ++i) TryStack(plan, mids, rng, {}, true);
    if (!tall.empty()) Spike(plan, tall, rng);
    if (!tops.empty()) TryStack(plan, tops, rng, {}, true);
    if (!small.empty())
        for (int i = 0, n = rng.Range(4, 8); i < n; ++i) Satellite(plan, small, rng);
}

inline void Row(Plan& plan, const Pieces& lib, Rng& rng) {
    auto pool = Filter(lib, [](const Piece& p) {
        return Category(p, PileClass::Seat) || Category(p, PileClass::Soft) || Category(p, PileClass::Table);
    });
    if (pool.empty()) pool = Filter(lib, [](const Piece& p) { return !Category(p, PileClass::Small); });
    if (pool.empty()) return;
    const auto& piece = *rng.Pick(pool);
    const auto yaw = rng.Pick(QuarterYaws);
    const int count = std::clamp(Round(plan.radius * 2.f / std::max(.25f, piece.size.x * .55f)), 5, 14);
    const auto step = piece.size.x * rng.Range(.3f, .5f);
    const auto yawStep = rng.Pick(RowYawSteps);
    const auto start = -step * static_cast<float>(count - 1) * .5f;
    const auto axis = Rotation(yaw, Up) * Right;
    const int group = plan.nextCopyGroup++;
    for (int i = 0; i < count; ++i) {
        auto p = Make(piece, PileRest::Upright, Rotation(yaw + yawStep * static_cast<float>(i), Up),
            axis * (start + step * static_cast<float>(i)), 0.f);
        p.copyGroup = group;
        plan.Commit(p, true);
    }
    if (piece.kit->Allows(PileRest::Inverted) && rng.Chance(.5f))
        for (int i = 0; i < count; i += 2) {
            const auto pos = axis * (start + step * static_cast<float>(i));
            auto p = Make(piece, PileRest::Inverted, Rotation(yaw + yawStep * static_cast<float>(i) + 180.f, Up),
                pos, plan.TopAt(pos));
            p.copyGroup = group;
            plan.Commit(p, true);
        }
}

inline void Ceiling(Plan& plan, const Pieces& lib, Rng& rng) {
    const auto limit = plan.ceiling * .45f;
    auto pool = Filter(lib, [=](const Piece& p) {
        return Category(p, PileClass::Seat) && p.kit->mass == 0 && p.kit->maximum.y < limit;
    });
    if (pool.empty())
        pool = Filter(lib, [=](const Piece& p) {
            return (Category(p, PileClass::Seat) || Category(p, PileClass::Crate) || Category(p, PileClass::Table)) &&
                p.kit->maximum.y < limit;
        });
    if (pool.empty()) { Centre(plan, lib, rng); return; }
    const auto& piece = *rng.Pick(pool);
    const auto before = plan.placements.size();
    const auto group = plan.nextCopyGroup++;
    float bottom = 0.f;
    const float yaw = rng.Range(0.f, 360.f);
    for (int i = 0; i < 12; ++i) {
        const auto rest = i % 2 == 0 || !piece.kit->Allows(PileRest::Inverted) ? PileRest::Upright : PileRest::Inverted;
        const auto rotation = Rotation(yaw + rng.Range(-9.f, 9.f), Up);
        const PileVector at{rng.Range(-.06f, .06f), 0.f, rng.Range(-.06f, .06f)};
        auto p = Make(piece, rest, rotation, at, bottom);
        p.copyGroup = group;
        if (p.top > plan.ceiling + .12f) break;
        plan.heightLimit = plan.ceiling + .12f;
        if (!plan.Commit(p, true, i > 0)) break;
        bottom = p.top - (p.top - bottom) * .12f;
    }
    if (plan.placements.size() - before < 3) {
        plan.placements.erase(plan.placements.begin() + static_cast<std::ptrdiff_t>(before), plan.placements.end());
        plan.heightLimit = std::min(plan.ceiling - CeilingClearance, .9f * plan.ceiling);
        // Unity leaves the attempted column's accumulated volumes and group counter in the plan.
        Centre(plan, lib, rng);
        return;
    }
    const auto bases = Filter(lib, [](const Piece& p) { return p.kit->mass >= 2; });
    if (!bases.empty())
        for (int i = 0; i < 3; ++i) TryBase(plan, bases, rng, .45f);
    const auto seats = Filter(lib, [](const Piece& p) { return Category(p, PileClass::Seat); });
    if (!seats.empty()) CopyRun(plan, seats, rng, rng.Range(2, 4));
}

inline void Office(Plan& plan, const Pieces& lib, Rng& rng) {
    const auto pool = Filter(lib, [](const Piece& p) { return p.kit->officePalette && !Category(p, PileClass::Small); });
    if (pool.empty()) { Centre(plan, lib, rng); return; }
    const auto bases = Filter(pool, [](const Piece& p) { return p.kit->mass >= 1; });
    const auto leans = Filter(pool, [](const Piece& p) { return p.kit->Allows(PileRest::EdgeLean); });
    for (int i = 0; i < 2; ++i) TryBase(plan, bases, rng);
    for (int i = 0; i < 2; ++i) TryLean(plan, leans, rng);
    for (int i = 0; i < 3; ++i) TryStack(plan, pool, rng, rng.Chance(.5f) ? std::optional{PileRest::Side} : std::nullopt, false);
    CopyRun(plan, pool, rng, rng.Range(2, 4));
}

inline void Zero(Plan& plan, const Pieces& lib, Rng& rng) {
    auto pool = Filter(lib, [](const Piece& p) { return Category(p, PileClass::Seat); });
    if (pool.empty()) pool = Filter(lib, [](const Piece& p) { return !Category(p, PileClass::Small); });
    if (!pool.empty()) plan.Commit(Make(*rng.Pick(pool), PileRest::Upright, {}, {}, 0.f));
}

inline PileTableau Choose(Rng& rng, const Pieces& lib, float ceiling) {
    const auto heavy = std::count_if(lib.begin(), lib.end(), [](const auto* p) { return p->kit->mass >= 2; });
    const bool seats = std::any_of(lib.begin(), lib.end(), [](const auto* p) { return Category(*p, PileClass::Seat); });
    const float roll = rng.Next();
    if (ceiling > 4.5f && roll < .10f) return PileTableau::ZeroPile;
    if (heavy >= 2 && lib.size() >= 6 && roll < .72f) return PileTableau::CentreSculpture;
    if (seats && roll < .88f) return PileTableau::CopyPasteRow;
    if (ceiling < 3.2f && seats) return PileTableau::CeilingStuck;
    return heavy >= 1 ? PileTableau::CentreSculpture : PileTableau::CopyPasteRow;
}
inline float HeightRatio(PileTableau tableau, Rng& rng) {
    switch (tableau) {
    case PileTableau::CentreSculpture: return rng.Range(.82f, .95f);
    case PileTableau::CeilingStuck: return 1.f;
    case PileTableau::CopyPasteRow: return rng.Range(.45f, .8f);
    case PileTableau::OfficeCluster: return .72f;
    default: return .6f;
    }
}

} // namespace pile_detail

// Ordered, exact Unity kit metadata. Coordinates and quaternions remain in Unity
// pile-local metres until the renderer applies the engine basis.
inline FurniturePilePlan SolveFurniturePile(std::span<const PileKit> kits, float radius, float ceiling,
        std::int32_t seed, std::optional<PileTableau> force = {}) {
    using namespace pile_detail;
    FurniturePilePlan result;
    if (kits.empty() || !std::isfinite(radius) || !std::isfinite(ceiling) || radius < .6f || ceiling < 1.8f) return result;
    std::vector<Piece> boxes;
    boxes.reserve(kits.size());
    for (std::size_t index = 0; index < kits.size(); ++index) boxes.emplace_back(kits[index], index);
    Pieces lib;
    lib.reserve(boxes.size());
    for (const auto& piece : boxes) lib.push_back(&piece);
    Rng rng(seed);
    result.tableau = force ? *force : Choose(rng, lib, ceiling);
    if (result.tableau != PileTableau::OfficeCluster)
        lib = Filter(lib, [](const Piece& p) { return !p.kit->officeOnly; });
    Plan plan(radius, ceiling, std::min(ceiling - CeilingClearance, HeightRatio(result.tableau, rng) * ceiling));
    switch (result.tableau) {
    case PileTableau::CentreSculpture: Centre(plan, lib, rng); break;
    case PileTableau::CopyPasteRow: Row(plan, lib, rng); break;
    case PileTableau::CeilingStuck: Ceiling(plan, lib, rng); break;
    case PileTableau::OfficeCluster: Office(plan, lib, rng); break;
    case PileTableau::ZeroPile: Zero(plan, lib, rng); break;
    }
    result.heightLimit = plan.heightLimit;
    result.placements.reserve(plan.placements.size());
    for (const auto& p : plan.placements)
        result.placements.push_back({p.piece->index, p.rest, p.position, p.rotation, p.copyGroup,
            !Category(*p.piece, PileClass::Small) && p.piece->size.Length() > .5f && !p.piece->kit->walkthrough});
    return result;
}

} // namespace frontrooms::migration

#if defined(_MSC_VER) && !defined(__clang__)
#pragma float_control(pop)
#endif
