#pragma once

#include "FrontRoomsMapData.hpp"
#include "FrontRoomsMapHash.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>
#include <vector>

// Mirrors FrontRoomsWallFixtures rules v2. Geometry is chunk-local, in Unity metres (Y up).
namespace frontrooms::wallfixture {
using migration::CellRect;
using migration::ChunkSnapshot;
using migration::EdgeKind;
using migration::GridCoord;
using migration::MapConstants;
using migration::MapHash;
using migration::ZoneHeight;
using migration::ZoneTheme;
using migration::LocalIndex;

struct Point {
    float x = 0, y = 0, z = 0;
    Point operator+(Point p) const { return {x+p.x, y+p.y, z+p.z}; }
    Point operator-(Point p) const { return {x-p.x, y-p.y, z-p.z}; }
    Point operator*(float k) const { return {x*k, y*k, z*k}; }
    Point& operator+=(Point p) { return *this = *this + p; }
};
inline constexpr Point Up{0,1,0}, Right{1,0,0}, Forward{0,0,1}, Left{-1,0,0}, Back{0,0,-1};

enum class FixtureKit : std::uint8_t {
    None, Duplex, DuplexSteel, Duplex20, DuplexCracked, DuplexJumbo, DuplexScorched, Bare, Blank,
    Toggle1, Toggle2, JackPhone, JackData, JackBNC, JackPhone4, HandyBox, FloorBox, FloorBox2
};
enum class Finish : std::uint8_t { Ivory, IvoryAged, Almond, White, Brown, Grey, Stainless, Orange, WallMatch };
namespace FixtureFlags {
inline constexpr std::uint8_t None=0, NoScrew=1, GroundUp=2, Horizontal=4, OffHeight=8, Companion=16, Moved=32, Forced=64;
}
enum class FixtureClass : std::uint8_t {
    Level0Corridor, Level0Room, OfficeCorridor, OfficeRoom, Tall, Column, Floor,
    StreamLobby, StreamShift, StreamOffice, StreamRun, StreamExit
};
struct WallFace {
    Point start, direction;
    float length = 3;
    Point normal;
    EdgeKind kind = EdgeKind::Wall;
    float openFrom = 0, openTo = 0, openBottom = 0, openTop = 0;
    std::int64_t edgeId = 0;
    std::uint8_t side = 0;
    GridCoord cell;
    bool foreign = false;
    int room = -1;
    GridCoord zone;
    ZoneTheme theme = ZoneTheme::Level0;
    ZoneHeight height = ZoneHeight::Standard;
    float ceiling = 2.9f;
    bool zoneBorder = false;
    float baseTop = 0;
};
struct Fixture {
    FixtureKit kit{};
    Point position, normal;
    float roll = 0, tilt = 0, screwRoll = 0;
    Finish plate{}, device{};
    std::uint8_t flags = 0;
    int face = -1;
    FixtureClass cls{};
    float along = 0;
};
struct KeepOut { float minX, minZ, maxX, maxZ, y0, y1; };
using Faces = std::span<const WallFace>;
using KeepOuts = std::span<const KeepOut>;
using Fixtures = std::vector<Fixture>;

inline constexpr float Step=.15f, EndMargin=.30f, ArchClear=.20f, BackToBack=.61f, SameFaceGap=.30f, CompanionOffset=.30f;
inline constexpr float PlateHalfW=.0349f, PlateHalfH=.05715f, JumboHalfH=.0667f, HandyProud=.055f;
inline constexpr float FourProngShare=.25f, BaseClear=.03f, SwitchFromOpening=.20f, GroundUpLine=.15f, GroundUpSingle=.025f, RoomSideMin=4.5f;
inline constexpr int ChunkCap=160, SaltBase=409;
enum class Field {Face, Line, Wear, Device, Companion, Switch, Column, Floor, Chunk, Forced, Move};
inline float SwitchY(const WallFace& f) { return f.theme == ZoneTheme::Office ? 1.22f : 1.12f; }
struct ClassRule {
    float spacing=0, h=0, hAlt=0, pAlt=0;
    int jitter=0;
    float pOff=0, pPhone=0, pData=0, pArchSwitch=0, p20=0, pIG=0, pSteel=0;
    int cap=0;
    bool wear=false, office=false, fixedFinish=false;
    Finish finish{};
};
inline constexpr auto Rules = [] {
    std::array<ClassRule, 12> rules{};
    rules[int(FixtureClass::Level0Corridor)] = {.spacing = 10.5f, .h = .31f, .hAlt = .41f, .pAlt = .20f, .jitter = 1, .pOff = .04f, .cap = 99, .wear = true};
    rules[int(FixtureClass::Level0Room)] = {.spacing = 4.0f, .h = .31f, .hAlt = .41f, .pAlt = .25f, .jitter = 0, .pOff = .04f, .pPhone = .04f, .pArchSwitch = .15f, .cap = 10, .wear = true};
    rules[int(FixtureClass::OfficeCorridor)] = {.spacing = 9.0f, .h = .41f, .hAlt = .46f, .pAlt = .25f, .jitter = 1, .p20 = .20f, .pSteel = .25f, .cap = 99, .wear = true, .office = true};
    rules[int(FixtureClass::OfficeRoom)] = {.spacing = 3.3f, .h = .41f, .hAlt = .46f, .pAlt = .25f, .jitter = 1, .pPhone = .50f, .pData = .33f, .pArchSwitch = .50f, .p20 = .45f, .pIG = .33f, .cap = 24, .wear = true, .office = true};
    rules[int(FixtureClass::Tall)] = {.spacing = 7.5f, .h = .31f, .hAlt = .46f, .pAlt = .40f, .jitter = 1, .pSteel = .30f, .cap = 99, .wear = true};
    rules[int(FixtureClass::StreamLobby)] = {.spacing = 6.0f, .h = .38f, .hAlt = .38f, .jitter = 0, .pPhone = .25f, .pSteel = 1.f, .cap = 99};
    rules[int(FixtureClass::StreamShift)] = {.spacing = 4.0f, .h = .38f, .hAlt = .38f, .jitter = 0, .cap = 99, .wear = true};
    rules[int(FixtureClass::StreamOffice)] = {.spacing = 3.3f, .h = .41f, .hAlt = .46f, .pAlt = .25f, .jitter = 1, .pPhone = .5f, .pData = .33f, .p20 = .45f, .pIG = .33f, .cap = 99, .wear = true, .office = true};
    rules[int(FixtureClass::StreamRun)] = {.spacing = 6.0f, .h = .46f, .hAlt = .46f, .jitter = 0, .cap = 99, .fixedFinish = true, .finish = Finish::White};
    rules[int(FixtureClass::StreamExit)] = {.spacing = 12.f, .h = .38f, .hAlt = .38f, .jitter = 0, .pSteel = 1.f, .cap = 99};
    return rules;
}();
struct Gaps {
    float a0=0, a1=0, b0=0, b1=0;
    int n=0;
    float Total() const { return (n > 0 ? a1-a0 : 0.f) + (n > 1 ? b1-b0 : 0.f); }
    bool Inside(float u) const { return (n>0 && u>=a0-1e-4f && u<=a1+1e-4f) || (n>1 && u>=b0-1e-4f && u<=b1+1e-4f); }
};
struct SideRecord { std::int64_t key=0; float solid=0, bestGap=0; int best=-1; bool has=false; };
inline std::uint32_t FaceHash(int seed, const WallFace& f, Field field) { return MapHash::Hash(seed, static_cast<std::int32_t>(f.edgeId), static_cast<std::int32_t>(f.edgeId >> 32), SaltBase + 16 * (int)field + f.side); }

inline std::uint32_t LineHash(int seed, const WallFace& f)
{
    auto alongX = f.direction.x > .5f;
    auto line = alongX ? (f.side == 0 ? f.cell.y + 1 : f.cell.y) : (f.side == 0 ? f.cell.x + 1 : f.cell.x);
    auto segment = (alongX ? f.cell.x : f.cell.y) >> 3;
    return MapHash::Hash(seed, line * 2 + (alongX ? 1 : 0), segment, SaltBase + 16 * (int)Field::Line + f.side);
}

inline std::int64_t LineKey(const WallFace& f)
{
    auto alongX = f.direction.x > .5f;
    auto line = alongX ? (f.side == 0 ? f.cell.y + 1 : f.cell.y) : (f.side == 0 ? f.cell.x + 1 : f.cell.x);
    auto segment = (alongX ? f.cell.x : f.cell.y) >> 3;
    return ((std::int64_t)(line + (1 << 20)) << 24) ^ ((std::int64_t)(segment + (1 << 10)) << 2) ^ ((alongX ? 1L : 0L) << 1) ^ f.side;
}

inline std::uint32_t Sub(std::uint32_t h, int k) { return MapHash::Hash(static_cast<std::int32_t>(h), k, 0, 1); }
inline float U(std::uint32_t h) { return MapHash::Unit(h); }
inline float U(std::uint32_t h, int k) { return MapHash::Unit(Sub(h, k)); }

inline FixtureClass Classify(const WallFace& f)
{
    if (f.height == ZoneHeight::Tall) return FixtureClass::Tall;
    auto room = f.room >= 0 && !f.foreign;
    if (f.theme == ZoneTheme::Office) return room ? FixtureClass::OfficeRoom : FixtureClass::OfficeCorridor;
    return room ? FixtureClass::Level0Room : FixtureClass::Level0Corridor;
}

inline Gaps PlateGaps(const WallFace& f)
{
    auto g = Gaps{};
    float lo = EndMargin, hi = f.length - EndMargin;
    if (hi < lo) return g;
    if (f.kind == EdgeKind::Wall) { g.a0 = lo; g.a1 = hi; g.n = 1; return g; }
    float x1 = std::min(hi, f.openFrom - ArchClear), y0 = std::max(lo, f.openTo + ArchClear);
    if (x1 >= lo) { g.a0 = lo; g.a1 = x1; g.n = 1; }
    if (hi >= y0)
    {
        if (g.n == 0) { g.a0 = y0; g.a1 = hi; } else { g.b0 = y0; g.b1 = hi; }
        g.n++;
    }
    return g;
}

inline float SolidLength(const WallFace& f) { return f.kind == EdgeKind::Wall ? f.length : std::max(0.f, f.length - (f.openTo - f.openFrom)); }

inline Finish DeviceFor(Finish plate)
{
    switch (plate)
    {
        case Finish::White: return Finish::White;
        case Finish::Brown: return Finish::Brown;
        case Finish::Grey: return Finish::Grey;
        default: return Finish::Ivory;
    }
}

inline Finish PlateFinish(int seed, const WallFace& f, const ClassRule& rule)
{
    if (rule.fixedFinish) return rule.finish;
    auto hL = LineHash(seed, f);
    auto pSteel = rule.pSteel * (f.zoneBorder && rule.office ? 2.f : 1.f);
    if (pSteel > 0.f && U(hL, 5) < pSteel) return Finish::Stainless;
    auto c = U(hL, 6);
    if (f.height == ZoneHeight::Tall) return c < .40f ? Finish::Ivory : c < .70f ? Finish::Grey : Finish::Almond;
    if (rule.office) return c < .55f ? Finish::Ivory : c < .90f ? Finish::Almond : Finish::White;
    return c < .70f ? Finish::Ivory : c < .80f ? Finish::Almond : c < .90f ? Finish::White : Finish::Brown;
}

inline bool GroundUp(int seed, const WallFace& f, std::uint32_t plateHash) { return (U(LineHash(seed, f), 7) < GroundUpLine) != (U(plateHash, 7) < GroundUpSingle); }

inline bool IsDuplex(FixtureKit k) { return k == FixtureKit::Duplex || k == FixtureKit::Duplex20 || k == FixtureKit::DuplexSteel || k == FixtureKit::DuplexCracked
    || k == FixtureKit::DuplexJumbo || k == FixtureKit::DuplexScorched || k == FixtureKit::Bare; }

inline void Wear(int seed, const WallFace& f, const ClassRule& rule, Fixture& x)
{
    auto h = FaceHash(seed, f, Field::Wear);
    auto o = rule.office;
    if (U(h, 1) < (o ? .08f : .10f)) x.roll += (U(h, 2) < .5f ? -1.f : 1.f) * (2.f + 4.f * U(h, 3));             // crooked 2-6 deg
    if (U(h, 4) < (o ? .05f : .08f)) x.tilt = .5f + 1.0f * U(h, 5);                                          // not flush: top edge 1-3 mm out
    if (U(h, 6) < (o ? .04f : .06f)) { x.flags |= FixtureFlags::NoScrew; x.tilt = std::max(x.tilt, .4f); }  // missing screw
    if (IsDuplex(x.kit) && GroundUp(seed, f, h)) { x.roll += 180.f; x.flags |= FixtureFlags::GroundUp; }      // another electrician (the whole line)
    if (x.plate == Finish::Ivory && U(h, 8) < (o ? .15f : .30f)) x.plate = Finish::IvoryAged;                  // grime / yellowing
    if (x.plate != Finish::Stainless && U(h, 9) < (o ? .08f : .03f)) x.plate = Finish::WallMatch;              // papered or painted over
    if (U(h, 10) < .05f) x.device = x.device == Finish::White ? Finish::Ivory : Finish::White;                 // mismatched device
    if (x.kit == FixtureKit::HandyBox)
    {
        // A surface box hangs on its conduit: square and plumb, its cover screws baked in, no plate-only variants.
        x.roll = 0.f;
        x.tilt = 0.f;
        x.flags &= ~FixtureFlags::NoScrew;
        return;
    }
    auto thermoset = x.plate != Finish::Stainless;
    auto g = U(h, 12);
    // Geometry variants, one at most, in this order of precedence.
    if (g < (o ? .01f : .03f)) x.kit = FixtureKit::Bare;
    else if ((g -= (o ? .01f : .03f)) < (o ? .04f : .03f) && thermoset) x.kit = FixtureKit::Blank;   // the blank kit is the domed thermoset plate
    else if ((g -= (o ? .04f : .03f)) < .02f && thermoset) x.kit = FixtureKit::DuplexScorched;
    else if ((g -= .02f) < (o ? .03f : .05f) && thermoset && x.kit == FixtureKit::Duplex) x.kit = FixtureKit::DuplexJumbo;
    else if ((g -= (o ? .03f : .05f)) < (o ? .03f : .05f) && thermoset && x.kit == FixtureKit::Duplex) x.kit = FixtureKit::DuplexCracked;
    if (x.kit == FixtureKit::Bare) x.flags |= FixtureFlags::NoScrew;
}

inline void WearSwitch(const ClassRule& rule, Fixture& x, std::uint32_t h)
{
    auto o = rule.office;
    if (U(h, 1) < (o ? .08f : .10f)) x.roll += (U(h, 2) < .5f ? -1.f : 1.f) * (2.f + 4.f * U(h, 3));
    if (U(h, 4) < (o ? .05f : .08f)) x.tilt = .5f + 1.0f * U(h, 5);
    if (U(h, 6) < (o ? .04f : .06f)) { x.flags |= FixtureFlags::NoScrew; x.tilt = std::max(x.tilt, .4f); }
    if (x.plate == Finish::Ivory && U(h, 8) < (o ? .25f : .45f)) x.plate = Finish::IvoryAged;          // hands: grimier than receptacles
    if (x.plate != Finish::Stainless && U(h, 9) < (o ? .12f : .05f)) x.plate = Finish::WallMatch;      // papered or painted over
    if (U(h, 10) < .05f) x.device = x.device == Finish::White ? Finish::Ivory : Finish::White;         // a replaced bat
}

inline bool InFront(const KeepOut& k, Point p, Point n) {
    return ((k.minX+k.maxX)*.5f-p.x)*n.x + ((k.minZ+k.maxZ)*.5f-p.z)*n.z > -.05f;
}
inline bool BlockedBox(Point centre, Point across, Point normal, float halfAcross, float proud,
                       float y0, float y1, KeepOuts keepOut, bool wallMounted=true) {
    Point a=centre-across*halfAcross, b=centre+across*halfAcross+normal*proud;
    for (const auto& k : keepOut) {
        if (k.minX < std::max(a.x,b.x) && k.maxX > std::min(a.x,b.x) &&
            k.minZ < std::max(a.z,b.z) && k.maxZ > std::min(a.z,b.z) &&
            y1>k.y0 && y0<k.y1 && (!wallMounted || InFront(k,centre,normal))) return true;
    }
    return false;
}
struct PlateSize { float x,y; };
inline PlateSize PlateHalf(FixtureKit kit) {
    if (kit == FixtureKit::Toggle2) return {.05795f, PlateHalfH};
    if (kit == FixtureKit::DuplexJumbo) return {.04445f, JumboHalfH};
    return {PlateHalfW, PlateHalfH};
}
inline bool Blocked(const Fixture& x, const WallFace& f, KeepOuts keepOut)
{
    if (keepOut.empty()) return false;
    // A handy box stands further out, and its conduit runs up to the ceiling.
    auto handy = x.kit == FixtureKit::HandyBox;
    auto half = PlateHalf(x.kit);
    if ((x.flags & FixtureFlags::Horizontal) != 0) std::swap(half.x,half.y);
    auto top = handy ? std::max(f.ceiling, x.position.y + half.y) : x.position.y + half.y;
    return BlockedBox(x.position, f.direction, f.normal, half.x + .02f, handy ? HandyProud : .012f, x.position.y - half.y, top, keepOut);
}

inline bool FarFromSameFace(Fixtures& into, int face, float u)
{
    for (auto k = int(into.size()) - 1; k >= 0; k--)
        if (into[k].face == face && std::abs(into[k].along - u) < SameFaceGap - 1e-4f) return false;
    return true;
}

inline bool TwinClear(Fixtures& into, int twin, float u)
{
    for (auto m = 0; m < int(into.size()); m++)
        if (into[m].face == twin && std::abs(into[m].along - u) < BackToBack - 1e-4f) return false;
    return true;
}

inline bool BackToBackOk(Fixtures& into, int face, int self, int twin, float u)
{
    if (!TwinClear(into, twin, u)) return false;
    for (auto m = 0; m < int(into.size()); m++) if (m != self && into[m].face == face && std::abs(into[m].along - u) < SameFaceGap - 1e-4f) return false;
    return true;
}

inline bool SnapSameFace(const Gaps& g, float u, float maxShift, Fixtures& into, int face, float& result)
{
    auto k0 = (int)std::nearbyint(u / Step);
    auto steps = (int)std::floor(maxShift / Step + 1e-4f);
    for (auto d = 0; d <= steps; d++)
    for (auto s = -1; s <= 1; s += 2)
    {
        if (d == 0 && s > 0) continue;
        auto c = (k0 + s * d) * Step;
        if (std::abs(c - u) > maxShift + 1e-4f || !g.Inside(c) || !FarFromSameFace(into, face, c)) continue;
        result = c;
        return true;
    }
    result = u;
    return false;
}

inline bool SnapBackToBack(const WallFace& f, const Gaps& g, float u, float maxShift, Fixtures& into, int face, int self, int twin,
    KeepOuts keepOut, float& result)
{
    auto k0 = (int)std::nearbyint(u / Step);
    auto steps = (int)std::floor(maxShift / Step + 1e-4f);
    for (auto d = 0; d <= steps; d++)
    for (auto s = -1; s <= 1; s += 2)
    {
        if (d == 0 && s > 0) continue;
        auto c = (k0 + s * d) * Step;
        if (std::abs(c - u) > maxShift + 1e-4f || !g.Inside(c) || !BackToBackOk(into, face, self, twin, c)) continue;
        if (!keepOut.empty())
        {
            // The moved plate keeps every stage-1 rule, keep-outs included.
            auto moved = into[self];
            moved.position += f.direction * (c - moved.along);
            if (Blocked(moved, f, keepOut)) continue;
        }
        result = c;
        return true;
    }
    result = u;
    return false;
}

inline bool ClearAtHeight(Fixtures& into, int face, float u, float y)
{
    for (auto k = int(into.size()) - 1; k >= 0; k--)
    {
        auto o = into[k];
        if (o.face != face || std::abs(o.position.y - y) >= SameFaceGap) continue;
        if (std::abs(o.along - u) < SameFaceGap - 1e-4f) return false;
    }
    return true;
}

inline Fixture Make(const WallFace& f, int index, FixtureClass cls, FixtureKit kit, float u, float y, Finish plate, std::uint32_t h) {
    Fixture x;
    x.kit=kit;
    x.position=f.start + f.direction*u + Up*y;
    x.normal=f.normal;
    x.screwRoll=180.f*U(h,11);
    x.plate=plate;
    x.device=DeviceFor(plate);
    x.face=index;
    x.cls=cls;
    x.along=u;
    return x;
}
inline bool AddCompanion(const WallFace& f, int index, FixtureClass cls, FixtureKit kit, float from, float dir, float y, Finish plate, std::uint32_t h,
    Fixtures& into, KeepOuts keepOut)
{
    auto gaps = PlateGaps(f);
    for (auto t = 0; t < 2; t++)
    {
        auto d = t == 0 ? dir : -dir;
        auto u = from + d * CompanionOffset;
        if (!gaps.Inside(u) || !FarFromSameFace(into, index, u)) continue;
        // Level 0 keeps old stock: a quarter of its phone jacks are the brown 4-prong block (a relic of the 1960s-70s).
        if (kit == FixtureKit::JackPhone && (cls == FixtureClass::Level0Room || cls == FixtureClass::Level0Corridor) && U(h, 5) < FourProngShare) kit = FixtureKit::JackPhone4;
        // Telecom fitted its own plates: a stainless receptacle line gets ivory jack plates (the jack kits are the domed
        // thermoset plate); otherwise the jack plate and insert follow the line's colour, like its receptacles.
        auto x = Make(f, index, cls, kit, u, y, plate == Finish::Stainless || plate == Finish::WallMatch ? Finish::Ivory : plate, h);
        x.device = DeviceFor(x.plate);
        x.flags |= FixtureFlags::Companion;
        if (Blocked(x, f, keepOut)) continue;
        into.push_back(x);
        return true;
    }
    return false;
}

inline void AddReceptacle(int seed, const WallFace& f, int index, FixtureClass cls, const ClassRule& rule, const Gaps& gaps, Fixtures& into,
    bool countRoom, std::vector<int>& roomCount, KeepOuts keepOut, std::uint8_t extra)
{
    auto hF = FaceHash(seed, f, Field::Face);
    auto hL = LineHash(seed, f);
    auto anchorLow = (hL & 1u) == 0;
    auto u0 = EndMargin + Step * (Sub(hL, 1) % 3u);
    auto j = rule.jitter > 0 ? (int)(Sub(hF, 1) % (std::uint32_t)(2 * rule.jitter + 1)) - rule.jitter : 0;
    auto u = anchorLow ? u0 + j * Step : f.length - (u0 + j * Step);
    auto start = int(into.size());
    if (!SnapSameFace(gaps, u, .60f, into, index, u)) return;
    auto y = U(hL, 2) < rule.pAlt ? rule.hAlt : rule.h;
    auto flags = extra;
    if (rule.pOff > 0.f && U(hF, 3) < rule.pOff)
    {
        flags |= FixtureFlags::OffHeight;
        if (U(hF, 4) < .6f) y = .46f;
        else { y = 1.07f; flags |= FixtureFlags::Horizontal; }
    }
    auto plate = PlateFinish(seed, f, rule);
    auto hD = FaceHash(seed, f, Field::Device);
    auto kit = plate == Finish::Stainless ? FixtureKit::DuplexSteel : (U(hD) < rule.p20 ? FixtureKit::Duplex20 : FixtureKit::Duplex);
    auto device = rule.fixedFinish ? rule.finish : DeviceFor(plate);
    if (rule.pIG > 0.f && U(hD, 1) < rule.pIG) { kit = plate == Finish::Stainless ? FixtureKit::DuplexSteel : FixtureKit::Duplex20; device = Finish::Orange; }
    // Tall halls: a stainless line is a surface handy box on EMT conduit (P2; the renderer runs the conduit to the ceiling).
    if (cls == FixtureClass::Tall && kit == FixtureKit::DuplexSteel && (flags & FixtureFlags::OffHeight) == 0) kit = FixtureKit::HandyBox;
    auto x = Make(f, index, cls, kit, u, y, plate, hF);
    x.device = device;
    x.flags |= flags;
    if ((flags & FixtureFlags::Horizontal) != 0) x.roll += 90.f;
    if (rule.wear) Wear(seed, f, rule, x);
    else if (GroundUp(seed, f, hF) && IsDuplex(x.kit)) { x.roll += 180.f; x.flags |= FixtureFlags::GroundUp; }
    x.position.y = std::max(x.position.y, f.baseTop + BaseClear + (x.kit == FixtureKit::DuplexJumbo ? JumboHalfH : PlateHalfH));
    if (Blocked(x, f, keepOut)) { return; }
    into.push_back(x);
    // Companions: a phone plate beside about half the Office desk receptacles, a data plate beside a third of those.
    // Only while the room stays within its cap (the receptacle counts; a forced one may sit on the cap).
    auto hC = FaceHash(seed, f, Field::Companion);
    auto roomLeft = countRoom ? rule.cap - roomCount[f.room] - (int(into.size()) - start) : std::numeric_limits<int>::max();
    if (roomLeft > 0 && (flags & FixtureFlags::OffHeight) == 0 && rule.pPhone > 0.f && U(hC) < rule.pPhone)
    {
        auto dir = u < f.length * .5f ? 1.f : -1.f;
        if (AddCompanion(f, index, cls, FixtureKit::JackPhone, u, dir, x.position.y, plate, hC, into, keepOut) && roomLeft > 1 && rule.pData > 0.f && U(hC, 1) < rule.pData)
        {
            auto zoneNet = (MapHash::Hash(seed, f.zone.x, f.zone.y, SaltBase + 16 * (int)Field::Companion + 7) & 1u) == 0 ? FixtureKit::JackData : FixtureKit::JackBNC;
            AddCompanion(f, index, cls, zoneNet, into[int(into.size()) - 1].along, dir, x.position.y, plate, Sub(hC, 2), into, keepOut);
        }
    }
    if (countRoom) roomCount[f.room] += int(into.size()) - start;
}

inline void PlanFace(int seed, Faces faces, int index, FixtureClass cls, Fixtures& into, std::vector<int>& roomCount, int rooms, KeepOuts keepOut)
{
    auto f = faces[index];
    if (f.kind != EdgeKind::Wall && f.kind != EdgeKind::Arch) return;   // never on Door or Window faces (binding)
    auto rule = Rules[(int)cls];
    auto gaps = PlateGaps(f);
    if (gaps.n == 0) return;
    auto hF = FaceHash(seed, f, Field::Face);
    auto roomed = f.room >= 0 && !f.foreign && f.room < rooms;
    auto p = std::min(1.f, SolidLength(f) / rule.spacing);
    if (U(hF) < p && (!roomed || roomCount[f.room] < rule.cap))
        AddReceptacle(seed, f, index, cls, rule, gaps, into, roomed, roomCount, keepOut, FixtureFlags::None);
    if (rule.pArchSwitch > 0.f && f.kind == EdgeKind::Arch && roomed && U(FaceHash(seed, f, Field::Switch)) < rule.pArchSwitch && roomCount[f.room] < rule.cap)
    {
        auto hS = FaceHash(seed, f, Field::Switch);
        auto first = (Sub(hS, 1) & 1) == 0;
        for (auto t = 0; t < 2; t++)
        {
            auto left = first == (t == 0);
            auto u = left ? f.openFrom - SwitchFromOpening : f.openTo + SwitchFromOpening;
            auto sy = SwitchY(f);
            if (u < EndMargin || u > f.length - EndMargin || !ClearAtHeight(into, index, u, sy)) continue;
            auto kit = rule.office && U(hS, 2) < .3f ? FixtureKit::Toggle2 : FixtureKit::Toggle1;
            // A stainless receptacle line still gets an ivory switch: the toggle kits are the domed thermoset plate.
            auto finish = PlateFinish(seed, f, rule);
            auto x = Make(f, index, cls, kit, u, sy, finish == Finish::Stainless ? Finish::Ivory : finish, hS);
            if (rule.wear) WearSwitch(rule, x, Sub(hS, 20));
            if (Blocked(x, f, keepOut)) continue;
            into.push_back(x);
            roomCount[f.room]++;
            break;
        }
    }
}

inline void OneHandyBoxPerLine(int seed, Faces faces, Fixtures& into)
{
    for (auto k = 0; k < int(into.size()); k++)
    {
        auto x = into[k];
        if (x.kit != FixtureKit::HandyBox || x.face < 0) continue;
        auto line = LineHash(seed, faces[x.face]);
        auto mine = FaceHash(seed, faces[x.face], Field::Line);
        for (auto m = 0; m < int(into.size()); m++)
        {
            if (m == k || into[m].kit != FixtureKit::HandyBox || into[m].face < 0) continue;
            auto g = faces[into[m].face];
            if (LineHash(seed, g) != line) continue;
            auto other = FaceHash(seed, g, Field::Line);
            if (other < mine || (other == mine && m < k)) { x.kit = FixtureKit::DuplexSteel; into[k] = x; break; }
        }
    }
}

inline int DirIndex(Point n) { return n.x > .5f ? 0 : n.z > .5f ? 1 : n.x < -.5f ? 2 : 3; }

inline std::int64_t SideKey(const WallFace& f)
{
    auto alongX = f.direction.x > .5f;
    auto line = alongX ? (f.side == 0 ? f.cell.y + 1 : f.cell.y) : (f.side == 0 ? f.cell.x + 1 : f.cell.x);
    return ((std::int64_t)f.room << 40) ^ ((std::int64_t)DirIndex(f.normal) << 36) ^ (std::uint32_t)(line + (1 << 20));
}

inline bool IsReceptacle(FixtureKit k) { return IsDuplex(k) || k == FixtureKit::Blank || k == FixtureKit::HandyBox; }

inline int FindSide(const std::vector<SideRecord>& sides, std::int64_t key)
{
    for (auto k = 0; k < int(sides.size()); k++) if (sides[k].key == key) return k;
    return -1;
}

inline void ForceRoomSides(int seed, Faces faces, Fixtures& into, std::vector<int>& roomCount, int rooms, KeepOuts keepOut)
{
    // A room side = own faces of one room with the same normal on the same cell line.
    std::vector<SideRecord> sides;

    for (auto i = 0; i < int(faces.size()); i++)
    {
        auto f = faces[i];
        if (f.foreign || f.room < 0 || (f.kind != EdgeKind::Wall && f.kind != EdgeKind::Arch)) continue;
        auto key = SideKey(f);
        auto k = FindSide(sides, key);
        if (k < 0) { sides.push_back(SideRecord{key}); k = int(sides.size()) - 1; }
        auto s = sides[k];
        s.solid += SolidLength(f);
        auto gap = PlateGaps(f).Total();
        if (gap > s.bestGap + 1e-4f) { s.bestGap = gap; s.best = i; }
        sides[k] = s;
    }
    for (auto m = 0; m < int(into.size()); m++)
    {
        auto x = into[m];
        if (x.face < 0 || (x.flags & FixtureFlags::Companion) != 0 || !IsReceptacle(x.kit)) continue;
        auto f = faces[x.face];
        if (f.foreign || f.room < 0) continue;
        auto k = FindSide(sides, SideKey(f));
        if (k < 0) continue;
        auto s = sides[k];
        s.has = true;
        sides[k] = s;
    }
    std::sort(sides.begin(), sides.end(), [](const auto& left, const auto& right) { return left.key < right.key; });
    for (auto k = 0; k < int(sides.size()); k++)
    {
        auto s = sides[k];
        if (s.has || s.solid < RoomSideMin || s.best < 0 || int(into.size()) >= ChunkCap) continue;
        auto f = faces[s.best];
        auto cls = Classify(f);

        AddReceptacle(seed, f, s.best, cls, Rules[(int)cls], PlateGaps(f), into, f.room < rooms, roomCount, keepOut, FixtureFlags::Forced);

    }
}

inline void ResolveBackToBack(Faces faces, Fixtures& into, KeepOuts keepOut)
{
    // The twin of a side-0 face is the side-1 face of the same edge (the map lists the two faces next to each other).
    std::vector<int> twinOf(faces.size(), -1);
    for (auto i = 0; i < int(faces.size()); i++)
    {
        twinOf[i] = -1;
        if (faces[i].side != 0) continue;
        auto id = faces[i].edgeId;
        if (i + 1 < int(faces.size()) && faces[i + 1].side == 1 && faces[i + 1].edgeId == id) { twinOf[i] = i + 1; continue; }
        for (auto k = int(faces.size()) - 1; k >= 0; k--)
            if (faces[k].side == 1 && faces[k].edgeId == id) { twinOf[i] = k; break; }
    }
    for (auto k = 0; k < int(into.size()); k++)
    {
        auto x = into[k];
        if (x.face < 0 || faces[x.face].side != 0) continue;
        auto twin = twinOf[x.face];
        if (twin < 0 || TwinClear(into, twin, x.along)) continue;
        auto f = faces[x.face];
        float moved = x.along;
        if (SnapBackToBack(f, PlateGaps(f), x.along, .90f, into, x.face, k, twin, f.foreign ? KeepOuts{} : keepOut, moved))
        {
            x.position += f.direction * (moved - x.along);
            x.along = moved;
            x.flags |= FixtureFlags::Moved;
            into[k] = x;

        }
        else
        {
            into.erase(into.begin() + k);
            k--;

        }
    }
}

inline void PlanLoneSwitch(int seed, Faces faces, const ChunkSnapshot& data, Fixtures& into, KeepOuts keepOut)
{
    auto h = MapHash::Hash(seed, data.coord.x, data.coord.y, SaltBase + 16 * (int)Field::Chunk);
    if (U(h) >= .25f || int(into.size()) >= ChunkCap) return;
    int best = -1;
    std::uint32_t bestKey = std::numeric_limits<std::uint32_t>::max();
    for (auto i = 0; i < int(faces.size()); i++)
    {
        auto f = faces[i];
        if (f.foreign || f.kind != EdgeKind::Wall || Classify(f) != FixtureClass::Level0Corridor) continue;
        auto key = FaceHash(seed, f, Field::Switch);
        if (key < bestKey) { bestKey = key; best = i; }
    }
    if (best < 0) return;
    auto g = faces[best];
    auto k0 = (int)(Sub(h, 1) % 3u);
    auto sy = SwitchY(g);
    for (auto t = 0; t < 3; t++)
    {
        auto u = g.length * .5f + Step * 3 * ((k0 + t) % 3 - 1);
        if (!ClearAtHeight(into, best, u, sy)) continue;
        auto x = Make(g, best, FixtureClass::Level0Corridor, FixtureKit::Toggle1, u, sy, Finish::Ivory, h);
        WearSwitch(Rules[(int)FixtureClass::Level0Corridor], x, Sub(h, 20));
        if (Blocked(x, g, keepOut)) continue;
        into.push_back(x);
        return;
    }
}

inline int RoomOf(const ChunkSnapshot& data, int i, int j)
{
    for (auto r = int(data.rooms.size()) - 1; r >= 0; r--) if (data.rooms[r].Contains(i, j)) return r;
    return -1;
}

inline bool InRect(CellRect r, int x, int y, int size) {
    return r.w>0 && r.h>0 && r.Overlaps({x,y,size,size});
}
inline constexpr float FloorBoxHalf=.085f;
inline void PlanColumns(int seed, const ChunkSnapshot& data, CellRect startArea, std::span<const ZoneTheme> cellTheme, Fixtures& into, KeepOuts keepOut)
{
    const int n = MapConstants::ChunkCells;
    auto o = GridCoord{data.coord.x * MapConstants::ChunkCells, data.coord.y * MapConstants::ChunkCells};
    for (auto j = 0; j < n && int(into.size()) < ChunkCap; j++)
    for (auto i = 0; i < n && int(into.size()) < ChunkCap; i++)
    {
        if (!data.pillar[i + j * (n + 1)]) continue;
        if (InRect(startArea, o.x + i - 1, o.y + j - 1, 2)) continue;
        auto k = LocalIndex(i, j);
        auto theme = !cellTheme.empty() && int(cellTheme.size()) > k ? cellTheme[k] : ZoneTheme::Level0;
        auto tall = data.height[k] == ZoneHeight::Tall;
        auto h = MapHash::Hash(seed, o.x + i, o.y + j, SaltBase + 16 * (int)Field::Column);
        auto p = tall || theme == ZoneTheme::Office ? .33f : .12f;
        if (U(h) >= p) continue;
        auto w = (data.pillarStyle[i + j * (n + 1)] & ChunkSnapshot::ColumnLarge) != 0 ? .9f : .6f;
        auto dir = (int)(Sub(h, 1) % 4u);
        auto normal = dir == 0 ? Right : dir == 1 ? Forward : dir == 2 ? Left : Back;
        auto y = tall ? .46f : theme == ZoneTheme::Office ? .41f : .31f;
        auto plate = tall ? (U(h, 2) < .5f ? Finish::Stainless : Finish::Grey) : theme == ZoneTheme::Office ? Finish::Almond : Finish::Ivory;
        auto position = Point(i * MapConstants::CellSizeMeters, y, j * MapConstants::CellSizeMeters) + normal * (w * .5f);
        if (BlockedBox(position, Point(std::abs(normal.z), 0.f, std::abs(normal.x)), normal, PlateHalfW + .02f, .012f, y - PlateHalfH, y + PlateHalfH, keepOut))
        {

            continue;
        }
        Fixture fixture{};
        fixture.kit = plate == Finish::Stainless ? FixtureKit::DuplexSteel : FixtureKit::Duplex;
        fixture.position = position;
        fixture.normal = normal;
        fixture.screwRoll = 180.f * U(h, 3);
        fixture.plate = plate;
        fixture.device = DeviceFor(plate);
        fixture.face = -1;
        fixture.cls = FixtureClass::Column;
        into.push_back(fixture);
    }
}

inline void PlanFloorBoxes(int seed, const ChunkSnapshot& data, CellRect startArea, std::span<const ZoneTheme> cellTheme, std::span<const std::uint8_t> roomDressed, Fixtures& into,
    KeepOuts keepOut)
{
    const int n = MapConstants::ChunkCells;
    auto o = GridCoord{data.coord.x * MapConstants::ChunkCells, data.coord.y * MapConstants::ChunkCells};
    for (auto j = 1; j < n && int(into.size()) < ChunkCap; j++)
    for (auto i = 1; i < n && int(into.size()) < ChunkCap; i++)
    {
        // Bay centres of the 6 m column grid (odd world corners), in open floor of 2 x 2 cells that no kit
        // will furnish (corridor cells, or a room the dress step skips): "the desks have gone".
        if (((o.x + i) & 1) == 0 || ((o.y + j) & 1) == 0) continue;
        if (InRect(startArea, o.x + i - 1, o.y + j - 1, 2)) continue;
        if (data.east[LocalIndex(i - 1, j - 1)] != EdgeKind::Open || data.east[LocalIndex(i - 1, j)] != EdgeKind::Open
            || data.north[LocalIndex(i - 1, j - 1)] != EdgeKind::Open || data.north[LocalIndex(i, j - 1)] != EdgeKind::Open) continue;
        auto k = LocalIndex(i, j);
        auto theme = !cellTheme.empty() && int(cellTheme.size()) > k ? cellTheme[k] : ZoneTheme::Level0;
        auto height = data.height[k];
        auto ok = true;
        for (auto dj = -1; dj <= 0 && ok; dj++)
        for (auto di = -1; di <= 0 && ok; di++)
        {
            auto c = LocalIndex(i + di, j + dj);
            auto room = RoomOf(data, i + di, j + dj);
            auto furnished = room >= 0 && (roomDressed.empty() || room >= int(roomDressed.size()) || roomDressed[room]);
            if (furnished || data.height[c] != height || (!cellTheme.empty() && cellTheme[c] != theme)) ok = false;
        }
        if (!ok) continue;
        auto h = MapHash::Hash(seed, o.x + i, o.y + j, SaltBase + 16 * (int)Field::Floor);
        auto p = theme == ZoneTheme::Office ? .30f : height == ZoneHeight::Tall ? .10f : .04f;
        if (U(h) >= p) continue;
        auto dx = ((int)(Sub(h, 1) % 3u) - 1) * .6f;
        auto dz = ((int)(Sub(h, 2) % 3u) - 1) * .6f;
        auto yaw = 90.f * (Sub(h, 3) % 4u);
        auto floorAt = Point(i * MapConstants::CellSizeMeters + dx, 0.f, j * MapConstants::CellSizeMeters + dz);
        // A fill-None module room (never dressed) can hold authored props: the box keeps clear of them (0.15 m square, 0.09 m tall).
        if (BlockedBox(floorAt - Forward * FloorBoxHalf, Right, Forward, FloorBoxHalf, 2.f * FloorBoxHalf, 0.f, .09f, keepOut, false))
        {

            continue;
        }
        Fixture fixture{};
        fixture.kit = U(h, 4) < .2f ? FixtureKit::FloorBox2 : FixtureKit::FloorBox;
        fixture.position = floorAt;
        fixture.normal = std::array<Point,4>{Forward,Right,Back,Left}[int(yaw / 90.f)];
        fixture.plate = Finish::Stainless;
        fixture.device = Finish::Ivory;
        fixture.screwRoll = 180.f * U(h, 5);
        fixture.face = -1;
        fixture.cls = FixtureClass::Floor;
        into.push_back(fixture);
    }
}

inline Fixtures Plan(int seed, Faces faces, const ChunkSnapshot& data, CellRect startArea,
                     std::span<const ZoneTheme> themes, std::span<const std::uint8_t> roomDressed, KeepOuts keepOut) {
    Fixtures fixtures;
    std::vector<int> counts(data.rooms.size());
    const int rooms = int(counts.size());
    // Shared border faces must depend only on the seed, even if the local revision changes.
    for (int i=0; i<int(faces.size()); ++i) if (faces[i].foreign)
        PlanFace(seed,faces,i,Classify(faces[i]),fixtures,counts,rooms,{});
    for (int i=0; i<int(faces.size()) && int(fixtures.size())<ChunkCap; ++i) if (!faces[i].foreign)
        PlanFace(seed,faces,i,Classify(faces[i]),fixtures,counts,rooms,keepOut);
    ForceRoomSides(seed,faces,fixtures,counts,rooms,keepOut);
    OneHandyBoxPerLine(seed,faces,fixtures);
    PlanLoneSwitch(seed,faces,data,fixtures,keepOut);
    ResolveBackToBack(faces,fixtures,keepOut);
    PlanColumns(seed,data,startArea,themes,fixtures,keepOut);
    PlanFloorBoxes(seed,data,startArea,themes,roomDressed,fixtures,keepOut);
    return fixtures;
}
inline Fixtures PlanLocal(int seed, Faces faces, FixtureClass cls) {
    Fixtures fixtures;
    std::vector<int> counts;
    for (int i=0; i<int(faces.size()) && int(fixtures.size())<ChunkCap; ++i)
        PlanFace(seed,faces,i,cls,fixtures,counts,0,{});
    OneHandyBoxPerLine(seed,faces,fixtures);
    ResolveBackToBack(faces,fixtures,{});
    return fixtures;
}
inline bool ThroughWall(Faces faces, Point a, Point b)
{
    float ax = a.x, az = a.z, dx = b.x - a.x, dz = b.z - a.z;
    for (auto i = 0; i < int(faces.size()); i++)
    {
        auto g = faces[i];
        if (g.side != 0 && i > 0 && faces[i - 1].edgeId == g.edgeId) continue;   // one test per edge
        auto w0 = g.start - g.normal * .08f;
        float ex = g.direction.x * g.length, ez = g.direction.z * g.length;
        auto den = dx * ez - dz * ex;
        if (std::abs(den) < 1e-6f) continue;   // parallel
        float qx = w0.x - ax, qz = w0.z - az;
        auto s = (qx * ez - qz * ex) / den;      // along a -> b
        auto t = (qx * dz - qz * dx) / den;      // along the wall, 0..1
        if (s <= 1e-4f || s >= 1.f - 1e-4f || t < 0.f || t > 1.f) continue;
        auto u = t * g.length;
        if (g.kind == EdgeKind::Arch && u > g.openFrom && u < g.openTo) continue;   // through the opening
        return true;
    }
    return false;
}

inline int TwinOf(Faces faces, int fi)
{
    auto f = faces[fi];
    for (auto k = 0; k < int(faces.size()); k++)
        if (k != fi && faces[k].edgeId == f.edgeId && faces[k].side != f.side) return k;
    return -1;
}

inline Fixture Stage2Receptacle(int seed, const WallFace& f, int fi, float u)
{
    auto cls = Classify(f);
    auto rule = Rules[(int)cls];
    auto hL = LineHash(seed, f);
    auto y = U(hL, 2) < rule.pAlt ? rule.hAlt : rule.h;
    auto plate = PlateFinish(seed, f, rule);
    auto hD = FaceHash(seed, f, Field::Forced);
    auto kit = plate == Finish::Stainless ? FixtureKit::DuplexSteel : (U(hD) < rule.p20 ? FixtureKit::Duplex20 : FixtureKit::Duplex);
    auto device = rule.fixedFinish ? rule.finish : DeviceFor(plate);
    if (rule.pIG > 0.f && U(hD, 1) < rule.pIG) { kit = plate == Finish::Stainless ? FixtureKit::DuplexSteel : FixtureKit::Duplex20; device = Finish::Orange; }
    auto x = Make(f, fi, cls, kit, u, y, plate, hD);
    x.device = device;
    x.flags |= FixtureFlags::Forced;
    x.position.y = std::max(x.position.y, f.baseTop + BaseClear + PlateHalfH);
    return x;
}

inline Point PowerPoint(const Fixture& x) { return x.face>=0 ? x.position+x.normal*.05f : x.position; }
inline bool PowersPoint(const Fixture& x) {
    return (IsReceptacle(x.kit) && x.kit!=FixtureKit::Blank) || x.kit==FixtureKit::FloorBox || x.kit==FixtureKit::FloorBox2;
}
inline float Dot(Point a,Point b) { return a.x*b.x+a.y*b.y+a.z*b.z; }

template<class Occluded>
bool EnsureReceptacleNear(int seed, Faces faces, Fixtures& fixtures, KeepOuts keepOut, Point p, const Occluded& isOccluded) {
    constexpr float StationReach=2.f;
    constexpr float reach2=StationReach*StationReach;
    for (auto i = 0; i < int(fixtures.size()); i++)
    {
        auto x = fixtures[i];
        if (!PowersPoint(x)) continue;
        float dx = x.position.x - p.x, dz = x.position.z - p.z;
        if (dx * dx + dz * dz > reach2 || isOccluded(x)) continue;
        // Only a source on the desk's side of every wall powers it (fix pass: the far face of a wall never counts).
        if (ThroughWall(faces, p, PowerPoint(x))) continue;
        return true;
    }
    
    int bestFace = -1;
    float bestU = 0.f, bestD2 = std::numeric_limits<float>::max();
    for (auto fi = 0; fi < int(faces.size()); fi++)
    {
        auto f = faces[fi];
        if (f.foreign || (f.kind != EdgeKind::Wall && f.kind != EdgeKind::Arch)) continue;
        auto off = Dot(p - f.start, f.normal);
        if (off < 0.f || off > StationReach) continue;   // the desk stands in front of the face it would use
        auto gaps = PlateGaps(f);
        if (gaps.n == 0) continue;
        auto uStar = Dot(p - f.start, f.direction);
        auto k0 = (int)std::nearbyint(uStar / Step);
        auto steps = int(std::ceil(StationReach / Step));
        auto twin = TwinOf(faces, fi);
        for (auto d = 0; d <= steps; d++)
        for (auto s = -1; s <= 1; s += 2)
        {
            if (d == 0 && s > 0) continue;
            auto u = (k0 + s * d) * Step;
            if (!gaps.Inside(u)) continue;
            auto q = f.start + f.direction * u;
            float dx = q.x - p.x, dz = q.z - p.z;
            auto d2 = dx * dx + dz * dz;
            if (d2 > reach2 || d2 >= bestD2 - 1e-6f) continue;
            if (!FarFromSameFace(fixtures, fi, u) || (twin >= 0 && !TwinClear(fixtures, twin, u))) continue;
            if (ThroughWall(faces, p, q + f.normal * .05f)) continue;   // same room only: never through a wall
            auto x = Stage2Receptacle(seed, f, fi, u);
            if (Blocked(x, f, keepOut) || isOccluded(x)) continue;
            bestFace = fi; bestU = u; bestD2 = d2;
        }
    }
    if (bestFace < 0) return false;
    fixtures.push_back(Stage2Receptacle(seed, faces[bestFace], bestFace, bestU));

    return true;
}

} // namespace frontrooms::wallfixture
