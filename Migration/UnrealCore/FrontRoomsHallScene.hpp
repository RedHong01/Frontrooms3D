#pragma once

#include "FrontRoomsMapArch.hpp"
#include "FrontRoomsRelayDirector.hpp"
#include "FrontRoomsStartGroup.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

// The scene behind floor 1's glass, once a run: when the stair key has been taken the Relay comes in by the far arch of the hall, walks
// toward the reception and stands; a player it can see through the pane it runs at, and stops at the sealed glass; then the desk phone at
// the far end rings, and it goes to the phone and leaves. It is the Relay's body alone: the hunt, its director and its lessons never hear
// of it, and the run's first visit waits until it is over. Places are metres on the map's floor.
namespace frontrooms::migration::hall_scene {

using relay::Point;

inline constexpr float WalkSpeed = 1.45f, ReturnSpeed = 1.6f, LeaveSpeed = 1.45f;
inline constexpr float StandSeconds = 2.6f, CallSeconds = 12.f;          // It stands longer for a visitor who has signed in and could call.
inline constexpr float GlassSeconds = 1.5f, ListenSeconds = 1.2f, RingSeconds = .3f, TurnSeconds = .8f, AnswerSeconds = 1.6f;
inline constexpr float TurnSpeed = 220.f;
inline constexpr float StandMetres = 13.5f, StopMetres = .8f;            // From the glass.
inline constexpr float DeskGap = .04f, DeskDepth = .762f, DeskClear = .6f, AnswerStandoff = .45f;
inline constexpr float ArchStandoff = .75f, ArchOutside = 1.6f;
inline constexpr float GlassMiddle = 1.175f, GlassWidth = 1.37f, GlassHeight = 1.62f;
inline constexpr float WarnMetres = 30.f;                                // The real warning's first band.
inline constexpr float ArmedSeconds = 90.f, AfterSeconds = 10.f;         // The first visit waits this long at most for the start, and after the end.
inline constexpr float ViewDegrees = 50.f, ViewMetres = 16.f, RingSeenMetres = 40.f;

// The order is part of the rules: what plays, what warns and what the lobby door waits for are ranges of it.
enum class Stage { Off, Armed, Walk, Stand, Charge, AtGlass, Ring, Turn, ToPhone, Answer, Leave, Done, Skipped };

inline constexpr bool Plays(Stage stage) { return stage >= Stage::Walk && stage <= Stage::Leave; }

// Where everything of it stands on this floor.
struct Places final {
    float glassX = 0.f, rowZ = 0.f, farWall = 0.f;
    int side = -1;
    Point outside, inside, line, gone;      // The way in by the arch's real opening: before it, behind it, on the hall's middle; and out of sight.

    Places() = default;
    Places(const StartGroupLayout& layout, std::int32_t seed) {
        constexpr float Cell = MapConstants::CellSizeMeters;
        side = layout.gallerySide;
        glassX = side < 0 ? layout.station.x * Cell : (layout.station.x + layout.station.w) * Cell;
        rowZ = (layout.station.y + layout.galleryRow + .5f) * Cell;
        farWall = layout.galleryLength * Cell;
        const auto in = layout.GalleryArchIn(), out = layout.GalleryArchOut();
        const auto edge = in.y < out.y ? in : out;
        const float x = edge.x * Cell + MapArchOpening(seed, edge, {edge.x, edge.y + 1}).center;
        const float wall = (edge.y + 1) * Cell;
        const auto outward = static_cast<float>(layout.galleryArchSide);
        outside = {x, 0.f, wall + outward * ArchStandoff};
        inside = {x, 0.f, wall - outward * ArchStandoff};
        gone = {x, 0.f, wall + outward * ArchOutside};
        line = On(std::min(std::abs(x - glassX), farWall - DeskGap - DeskDepth - DeskClear));
    }

    // On the hall's middle line, so far from the glass.
    Point On(float metres) const { return {glassX + side * metres, 0.f, rowZ}; }
    Point Pane() const { return {glassX, GlassMiddle, rowZ}; }
    Point Phone() const { return On(farWall - DeskGap - DeskDepth - AnswerStandoff); }
};

// What the host knows in a frame of play.
struct Input final {
    float seconds = 0.f;
    bool keyTaken = false;
    bool hunterCame = false;         // The run's first visit has begun without it, or the Relay is out.
    bool signedIn = false;
    bool seen = false;               // The player is in the reception, and nothing but the glass is between its eye and theirs.
    bool phoneStands = true;         // The far desk is built.
    bool paneInView = false;
    bool phoneInView = false;
    Point player;
    float chaseSpeed = 4.2f;
};

class Scene final {
public:
    // What happened in the step, for the host to show and hear.
    struct News final {
        bool started = false, rang = false, silenced = false, charged = false, left = false;
        bool learned = false;        // The player watched it go to the phone that was ringing.
        bool gone = false, skipped = false;
    };

    Scene() = default;
    explicit Scene(const Places& places) : places_(places), stage_(Stage::Armed) {}

    Stage Now() const { return stage_; }
    int Leg() const { return leg_; }
    bool Playing() const { return Plays(stage_); }
    const Places& Where() const { return places_; }
    Point Feet() const { return feet_; }
    float Yaw() const { return yaw_; }                                   // Degrees, 0 north, 90 east.
    bool Moving() const { return moving_; }
    bool Running() const { return stage_ == Stage::Charge; }
    bool Staring() const { return stage_ == Stage::Stand || stage_ == Stage::AtGlass; }
    bool Listening() const { return Staring() || stage_ == Stage::Ring || stage_ == Stage::Answer; }
    // What it listens to: the pane while it stares, else the phone.
    Point ListensTo() const { return Staring() ? places_.Pane() : Point{places_.On(places_.farWall).x, .8f, places_.rowZ}; }
    bool Charged() const { return charged_; }
    bool Ringing() const { return ringing_; }
    bool HasRung() const { return rang_; }
    bool LineRings() const { return lineRings_; }
    bool Near() const { return near_; }
    bool WasSeen() const { return paneSeen_; }
    bool WasSeenToPhone() const { return sawToPhone_; }
    float Clock() const { return clock_; }

    // The reception's lamps and the black and white round it: from its coming near until it reaches the phone.
    bool Warns() const { return near_ && stage_ >= Stage::Walk && stage_ <= Stage::ToPhone; }

    // The run's first visit waits for it.
    bool HoldsFirstVisit() const {
        return (stage_ == Stage::Armed && armedAt_ >= 0.f && clock_ - armedAt_ < ArmedSeconds) || Playing()
            || (stage_ == Stage::Done && clock_ - endedAt_ < AfterSeconds);
    }

    // The clock goes on for the whole of the run: the waits after the end are measured on it.
    void SetClock(float seconds) { clock_ = seconds; }

    News Step(const Input& in) {
        clock_ += in.seconds;
        news_ = {};
        if (stage_ == Stage::Off || stage_ >= Stage::Done) return news_;
        if (in.hunterCame) {
            Skip();
            return news_;
        }
        if (stage_ == Stage::Armed) {
            if (armedAt_ < 0.f && in.keyTaken) armedAt_ = clock_;
            if (armedAt_ >= 0.f) Start();
            return news_;
        }
        Advance(in);
        Notice(in);
        return news_;
    }

    // The floor was left, or the Relay came after all.
    void Skip() {
        if (stage_ == Stage::Off || stage_ >= Stage::Done) return;
        if (ringing_) news_.silenced = true;
        ringing_ = false;
        stage_ = Stage::Skipped;
        endedAt_ = clock_;
        news_.skipped = true;
    }

    // The visitor calls the desk down the hall from the terminal. While it walks the hall or stands there, the phone rings; at any other
    // time nobody answers, and nothing rings: a phone that rings always has it coming. The answer is what the page says.
    bool Call(const Input& in) {
        news_ = {};
        const bool charging = stage_ == Stage::Charge || stage_ == Stage::AtGlass;
        const bool takes = stage_ == Stage::Stand || charging || (stage_ == Stage::Walk && leg_ >= 2);
        if (!takes && stage_ != Stage::Walk) return lineRings_ = ringing_ && in.phoneStands;
        perceived_ = lineRings_ = true;
        if (stage_ == Stage::Stand) EndStand(in, true);
        else if (charging) RingOnce();
        else if (takes) ToRing();
        else callPending_ = true;
        return true;
    }
    News TakeNews() { return std::exchange(news_, News{}); }

private:
    Places places_;
    Stage stage_ = Stage::Off;
    int leg_ = 0;
    Point feet_;
    float yaw_ = 0.f, clock_ = 0.f, stageAt_ = 0.f, armedAt_ = -1.f, endedAt_ = -1.f, ringAt_ = -1.f;
    bool moving_ = false, near_ = false, stood_ = false, charged_ = false, rang_ = false, ringing_ = false;
    bool callPending_ = false, lineRings_ = false, paneSeen_ = false, sawToPhone_ = false, perceived_ = false;
    News news_;

    static constexpr float Degrees = 180.f / std::numbers::pi_v<float>;

    void To(Stage stage) {
        stage_ = stage;
        stageAt_ = clock_;
        leg_ = 0;
    }

    void Start() {
        feet_ = places_.gone;
        const auto toward = places_.On(StandMetres);
        yaw_ = std::atan2(toward.x - feet_.x, toward.z - feet_.z) * Degrees;
        To(Stage::Walk);
        news_.started = true;
    }

    // A step toward a place, turning to it; true once it is there.
    bool Walk(Point target, float speed, float seconds) {
        const float dx = target.x - feet_.x, dz = target.z - feet_.z;
        const float distance = std::sqrt(dx * dx + dz * dz);
        if (distance <= .02f) {
            feet_.x = target.x;
            feet_.z = target.z;
            return true;
        }
        const float step = std::min(distance, speed * seconds);
        feet_.x += dx / distance * step;
        feet_.z += dz / distance * step;
        moving_ = step > 0.f;
        Face(target, seconds);
        return distance - step <= .02f;
    }

    void Face(Point target, float seconds) {
        const float dx = target.x - feet_.x, dz = target.z - feet_.z;
        if (dx * dx + dz * dz < 1e-4f) return;
        const float want = std::atan2(dx, dz) * Degrees;
        float turn = std::remainder(want - yaw_, 360.f);
        // Unity calls two directions equal when they are this near, and a body that has to turn right round does it by the south.
        if (std::abs(turn) < .162f) {
            yaw_ = want;
            return;
        }
        if (std::abs(turn) > 179.9f) turn = std::copysign(180.f, yaw_);
        const float most = TurnSpeed * seconds;
        yaw_ = std::remainder(yaw_ + std::clamp(turn, -most, most), 360.f);
    }

    void RingOnce() {
        if (rang_) return;
        rang_ = ringing_ = news_.rang = true;
    }

    void ToRing() {
        To(Stage::Ring);
        ringAt_ = -1.f;
        RingOnce();
    }

    void EndStand(const Input& in, bool called) {
        if (!in.seen) {
            ToRing();
            return;
        }
        if (called) RingOnce();
        charged_ = news_.charged = news_.left = true;
        To(Stage::Charge);
    }

    void Advance(const Input& in) {
        const float since = clock_ - stageAt_, dt = in.seconds;
        moving_ = false;
        if (stage_ >= Stage::Charge && stage_ <= Stage::ToPhone && ringing_ && in.phoneStands && in.phoneInView) perceived_ = true;
        switch (stage_) {
        case Stage::Walk: {
            if (callPending_ && leg_ >= 2) {
                callPending_ = false;
                ToRing();
                break;
            }
            const auto target = leg_ == 0 ? places_.outside : leg_ == 1 ? places_.inside : leg_ == 2 ? places_.line : places_.On(StandMetres);
            if (!Walk(target, WalkSpeed, dt)) break;
            if (leg_ < 3) ++leg_;
            else {
                stood_ = true;
                To(Stage::Stand);
            }
            break;
        }
        case Stage::Stand:
            Face(places_.Pane(), dt);
            if (since >= (in.signedIn ? CallSeconds : StandSeconds)) EndStand(in, false);
            break;
        case Stage::Charge:
            if (Walk(places_.On(StopMetres), std::max(WalkSpeed, in.chaseSpeed), dt)) To(Stage::AtGlass);
            break;
        case Stage::AtGlass:
            Face(places_.Pane(), dt);
            if (since >= GlassSeconds) ToRing();
            break;
        case Stage::Ring:
            // It turns a moment after the first ring; where no phone stands it listens for a while instead.
            if (ringAt_ < 0.f && in.phoneStands) ringAt_ = clock_;
            if (ringAt_ >= 0.f ? clock_ - ringAt_ >= RingSeconds : since >= ListenSeconds) To(Stage::Turn);
            break;
        case Stage::Turn:
            Face(places_.Phone(), dt);
            if (since >= TurnSeconds) {
                if (charged_ || stood_) news_.left = true;
                To(Stage::ToPhone);
            }
            break;
        case Stage::ToPhone:
            if (in.paneInView) sawToPhone_ = true;
            if (Walk(places_.Phone(), ReturnSpeed, dt)) {
                if (ringing_) news_.silenced = true;
                ringing_ = false;
                news_.learned = sawToPhone_ && perceived_;
                To(Stage::Answer);
            }
            break;
        case Stage::Answer:
            Face(places_.On(places_.farWall + 1.f), dt);
            if (since >= AnswerSeconds) To(Stage::Leave);
            break;
        case Stage::Leave: {
            const auto target = leg_ == 0 ? places_.line : leg_ == 1 ? places_.inside : leg_ == 2 ? places_.outside : places_.gone;
            if (!Walk(target, LeaveSpeed, dt)) break;
            if (leg_ < 3) ++leg_;
            else {
                endedAt_ = clock_;
                To(Stage::Done);
                news_.gone = true;
            }
            break;
        }
        default: break;
        }
    }

    void Notice(const Input& in) {
        if (!Playing()) return;
        if (in.paneInView) paneSeen_ = true;
        const float dx = in.player.x - feet_.x, dz = in.player.z - feet_.z;
        if (std::sqrt(dx * dx + dz * dz) <= WarnMetres) near_ = true;
    }
};

} // namespace frontrooms::migration::hall_scene
