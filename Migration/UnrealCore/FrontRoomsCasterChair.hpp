#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <span>

/// A task chair on casters (FrontRoomsCasterChair): no physics body. What stands in its footprint pushes it out, it rolls on
/// with the carpet's friction, and every move is swept, so it stops at walls, desks, doors and other chairs. Metres and
/// degrees on the floor plane: x to the right, z forward, yaw clockwise seen from above.
namespace frontrooms::migration::caster_chair {

struct Flat final {
    float x = 0.f, z = 0.f;

    Flat operator+(Flat b) const { return {x + b.x, z + b.z}; }
    Flat operator-(Flat b) const { return {x - b.x, z - b.z}; }
    Flat operator-() const { return {-x, -z}; }
    Flat operator*(float k) const { return {x * k, z * k}; }
    Flat& operator+=(Flat b) { return *this = *this + b; }
    Flat& operator-=(Flat b) { return *this = *this - b; }
    float Dot(Flat b) const { return x * b.x + z * b.z; }
    float Squared() const { return Dot(*this); }
    float Length() const { return std::sqrt(Squared()); }
    Flat Unit() const {
        const float length = Length();
        return length > 1e-8f ? *this * (1.f / length) : Flat{};
    }
};

/// How far a turns to come to b, clockwise positive.
inline float Turn(Flat a, Flat b) { return a.z * b.x - a.x * b.z; }

inline constexpr float Degree = .01745329252f;

struct Pose final {
    Flat at;
    float yaw = 0.f;

    Flat Right() const { return {std::cos(yaw * Degree), -std::sin(yaw * Degree)}; }
    Flat Ahead() const { return {std::sin(yaw * Degree), std::cos(yaw * Degree)}; }
    Flat Out(Flat local) const { return Right() * local.x + Ahead() * local.z; }
    Flat In(Flat world) const { return {world.Dot(Right()), world.Dot(Ahead())}; }
    Flat Point(Flat local) const { return at + Out(local); }
};

/// The chair's own box round its pivot, the middle of the star base.
struct Box final {
    Flat centre{-.003f, -.030f};
    Flat half{.3085f, .327f};
    float bottom = 0.f, top = .933f;
};

/// What set a chair moving, and what it knocked: the sound line's words.
enum class Push : unsigned char { Body, Hand, RelayLeg, RelayShove, Chair, Other };
enum class Hit : unsigned char { Desk, Wall, Chair, Player, Relay, Other };

struct Met final {
    bool any = false;
    Flat normal;
    Flat point;
    Hit kind = Hit::Other;
    int chair = -1;
};

/// A round body on the floor: the player, or a slice of the pursuer's leg.
struct Body final {
    Flat at;
    float radius = 0.f;
    Flat velocity;
};

/// A room door, flat: the hinge, the way the wall runs from it to the latch jamb and the side the leaf stands open to, the
/// opening's width, half the wall, the leaf's length from the hinge and half its thickness.
struct Doorway final {
    Flat hinge, along, side;
    float width = 1.f, wallHalf = .09f, leafLength = .98f, leafHalf = .025f;
};

/// A leaf that has moved since the last frame.
struct Leaf final {
    Doorway door;
    float degrees = 0.f;
};

/// What the chair asks the world, and what it tells it.
class Scene {
public:
    virtual ~Scene() = default;
    /// How far its box gets from a pose along a flat unit direction, at most `far`, keeping SkinGap off what it meets. What it
    /// stands in already only stops a move into it.
    virtual float Sweep(const Pose& pose, Flat way, float far, bool passesPlayer, Met& met) = 0;
    virtual bool Clear(const Pose& pose, bool passesPlayer) = 0;
    virtual void Pushed(Push why, Flat at) = 0;
    virtual void Bumped(Hit what, Flat at, float closing) = 0;
    /// The roll it hands to a chair it has run into, and the press of a leaf handed on through it.
    virtual void HandOn(int chair, Flat velocity, Flat at) = 0;
    virtual void SendOff(int chair, Flat way, Flat at) = 0;
};

struct Frame final {
    float seconds = 0.f;
    /// The player's body if it is near and can push, and whether anybody is near enough to keep the chair awake.
    const Body* player = nullptr;
    bool awake = false;
    std::span<const Body> legs;
    std::span<const Leaf> leaves;
};

class Chair final {
public:
    /// Carpet friction (a chair let go at 1 m/s stops after .3 m), turn friction, the fastest it rolls, and its bounce.
    static constexpr float Friction = 1.6f, SpinFriction = 300.f, MaxSpeed = 2.4f, Bounce = .2f;
    static constexpr float SettleSpeed = .03f, SettleSpin = 5.f, SettleSeconds = .15f;
    /// A chair that is hit takes this share of the closing speed.
    static constexpr float HitShare = .7f;
    static constexpr float SkinGap = .005f, FloorLift = .05f, WakeRadius = 2.5f;
    /// What a body gives a chair on top of its own speed along the push: it runs on a little.
    static constexpr float PushCarry = 1.08f, PushSpin = 160.f;
    static constexpr float BumpSpeed = .10f, BumpGap = .10f;
    /// A contact ends this far off the footprint. By distance: a body that pushes a chair along catches up every few frames.
    static constexpr float ContactRelease = .15f;

    explicit Chair(Box box = {}) : box_(box) {}

    void Place(Pose pose) {
        pose_ = pose;
        velocity_ = {};
        measured_ = {};
        spin_ = yawRate_ = 0.f;
        settled_ = true;
        last_ = pose;
    }

    const Pose& Where() const { return pose_; }
    const Box& Shape() const { return box_; }
    /// Measured from its own moves, metres and degrees a second.
    Flat Velocity() const { return measured_; }
    float YawRate() const { return yawRate_; }
    /// The roll it is set on, before the next sweep.
    Flat Roll() const { return velocity_; }
    bool Settled() const { return settled_; }
    Push LastPush() const { return lastPush_; }
    int Bumps() const { return bumps_; }
    float Travelled() const { return travelled_; }
    /// The player walks into a chair that gives way. A stuck one stops them, as every chair did.
    bool PlayerPasses() const { return playerPasses_; }

    /// Sets it rolling, as a hand, a boot or another chair does.
    void Shove(Flat velocity, float spin, Push why, Flat at, Scene& scene) {
        const float speed = velocity.Length();
        velocity_ = speed > MaxSpeed ? velocity * (MaxSpeed / speed) : velocity;
        spin_ = spin;
        lastPush_ = why;
        pushedNow_ = true;
        scene.Pushed(why, at);
    }

    /// A chair that a leaf presses has met this one. The push is told once, as the contact begins; while it lasts the press
    /// goes on without a word, and only into room to roll.
    void SentOff(Flat way, Flat at, Scene& scene) {
        if (velocity_.Dot(way) < LeafSpeed * .5f) {
            Met met;
            if (sentFor_ <= 0.f) Shove(way * LeafSpeed, 0.f, Push::Chair, at, scene);
            else if (scene.Sweep(pose_, way, .05f, false, met) > .02f) {
                velocity_ = way * LeafSpeed;
                pushedNow_ = true;
            }
        }
        sentFor_ = .2f;
    }

    /// A leaf met it and stopped on it: heard once. A body that goes on pressing makes the door try again and again.
    bool Knock(Flat at, float closing, Scene& scene) {
        if (knockQuiet_ <= 0.f && !Bump(Hit::Other, at, closing, scene)) return false;
        knockQuiet_ = KnockQuiet;
        return true;
    }

    /// True while anything is left to do without anybody near.
    bool Rests() const { return settled_ && !carried_ && velocity_.Squared() < 1e-8f && std::abs(spin_) < .01f; }

    void Step(const Frame& frame, Scene& scene) {
        const float dt = frame.seconds;
        if (dt <= 0.f) return;
        knockQuiet_ = std::max(0.f, knockQuiet_ - dt);
        sentFor_ = std::max(0.f, sentFor_ - dt);
        pressedFor_ = std::max(0.f, pressedFor_ - dt);
        const bool byLeaf = carried_;
        carried_ = false;
        if (!wasAsked_) waySide_ = 0;
        wasAsked_ = false;
        const Body* player = frame.player;
        if (!player) {
            stuck_ = through_ = false;
            held_ = 0.f;
        }
        playerPasses_ = player != nullptr;
        if (!frame.awake && !byLeaf && Rests()) {
            last_ = pose_;
            measured_ = {};
            yawRate_ = 0.f;
            return;
        }

        // What stands in the footprint pushes the chair out, its own speed carried on.
        Pushes pushes;
        const Flat rolled = velocity_; // how fast it comes at what it meets, before this frame's push
        bool byPlayer = false, byRelay = false;
        float playerGap = 9.f, relayGap = 9.f;
        Flat touched = pose_.at;
        // One sent off by a hand passes their legs.
        const bool byHand = lastPush_ == Push::Hand && velocity_.Squared() > .01f;
        if (player && !byHand) {
            playerGap = Gap(*player);
            if (playerGap > .05f) through_ = false;
            if (!through_ && Press(*player, pushes)) {
                byPlayer = true;
                touched = player->at;
            }
        }
        for (const Body& leg : frame.legs) {
            relayGap = std::min(relayGap, Gap(leg));
            if (!Press(leg, pushes)) continue;
            byRelay = true;
            touched = leg.at;
        }
        if (byPlayer || byRelay) {
            // It takes the pusher's speed along the push and is never slowed by it.
            const Flat along = pushes.out.Squared() > 1e-10f ? pushes.out.Unit() : pushes.velocity.Unit();
            const float want = std::max(0.f, pushes.velocity.Dot(along)) * PushCarry;
            const float now = velocity_.Dot(along);
            if (want > now) velocity_ += along * (want - now);
            // A press off the middle turns it at that speed for as long as it lasts.
            if (std::abs(pushes.spin) > std::abs(spin_) || pushes.spin * spin_ < 0.f) spin_ = pushes.spin;
            lastPush_ = byPlayer ? Push::Body : Push::RelayLeg;
        }
        // A leaf that has swung into it: out of its way at once, and on a little.
        for (const Leaf& leaf : frame.leaves) {
            Flat way;
            const float depth = LeafDepth(leaf.door, leaf.degrees, pose_, 0.f, way);
            if (depth < LeafIn) continue;
            const Flat out = way * (depth + SkinGap);
            if (out.Squared() <= pushes.out.Squared()) continue;
            pushes.out = out;
            const float go = std::min(depth / std::max(dt, 1e-3f), LeafSpeed);
            const float now = velocity_.Dot(way);
            if (go > now) velocity_ += way * (go - now);
            lastPush_ = Push::Other;
        }
        // A contact is told once as it begins, never every frame.
        if (byPlayer && !playerTouching_) {
            pushedNow_ = true;
            scene.Pushed(Push::Body, touched);
        }
        if (byRelay && !relayTouching_) {
            pushedNow_ = true;
            scene.Pushed(Push::RelayLeg, touched);
        }
        playerTouching_ = byPlayer || (playerTouching_ && playerGap < ContactRelease);
        relayTouching_ = byRelay || (relayTouching_ && relayGap < ContactRelease);

        const bool passes = byPlayer || byHand;
        Move(pushes.out, rolled, byPlayer, byLeaf, passes, dt, scene);
        if (std::abs(spin_) > .01f) {
            const Pose turned{pose_.at, pose_.yaw + spin_ * dt};
            if (scene.Clear(turned, passes)) pose_ = turned;
            else spin_ = 0.f;
        }
        const float speed = velocity_.Length();
        if (speed > 0.f) velocity_ = velocity_ * (std::clamp(speed - Friction * dt, 0.f, MaxSpeed) / speed);
        spin_ = spin_ > 0.f ? std::max(0.f, spin_ - SpinFriction * dt) : std::min(0.f, spin_ + SpinFriction * dt);

        // A stuck chair stays solid until a push from where the player stands now would move it. Asked before they reach it:
        // a run's step at 30 frames a second is .18 m.
        bool atWall = false;
        stuck_ = player && (stuck_ || playerGap < SolidFrom) && !GivesWay(*player, dt, scene, atWall);
        // One held by a wall, a door or another chair (a doorway it fills) holds them up for HeldUp, then lets them through.
        // At a desk there is room to walk round: it stays solid.
        held_ = stuck_ && atWall && playerGap < .03f ? held_ + dt : std::max(0.f, held_ - dt * .5f);
        if (held_ >= HeldUp) {
            through_ = true;
            held_ = 0.f;
        }
        playerPasses_ = player && (byHand || !stuck_ || through_);

        measured_ = (pose_.at - last_.at) * (1.f / dt);
        yawRate_ = Wrap(pose_.yaw - last_.yaw) / dt;
        const bool resting = measured_.Length() < SettleSpeed && std::abs(yawRate_) < SettleSpin;
        if (settled_ && !resting) {
            settled_ = false;
            settleHeld_ = 0.f;
            // A start from rest that no push has told.
            if (!pushedNow_) scene.Pushed(Push::Other, pose_.at);
        }
        else if (!settled_) {
            settleHeld_ = resting ? settleHeld_ + dt : 0.f;
            settled_ = settleHeld_ >= SettleSeconds;
        }
        pushedNow_ = false;
        bumpWait_ = std::max(0.f, bumpWait_ - dt);
        last_ = pose_;
    }

    /// A room door's leaf is about to stand at this angle (0 in its frame): the chair gets out of its way first. It is pushed
    /// ahead of the leaf, its nearest face turning along it. Under a leaf that shuts it also slides along, clear of the latch
    /// jamb, so that it goes out through the opening. False: something is in the chair's way and it has not moved. Waiting:
    /// the leaf stays at that angle for this frame and the chair goes on turning and sliding beside it.
    bool MakeWay(const Doorway& door, float degrees, bool shutting, bool waiting, float dt, Scene& scene) {
        Flat way;
        if (!waiting && LeafDepth(door, degrees, pose_, SkinGap * .5f, way) <= 0.f) return true;
        wasAsked_ = true;
        const Flat tip = Tip(door, degrees);
        const float slide = shutting ? std::clamp(PastJamb(door, degrees, tip, pose_), -WaySlide * dt, WaySlide * dt) : 0.f;
        float turn = std::fmod(std::atan2(Turn(pose_.Right(), tip), pose_.Right().Dot(tip)) / Degree + 360.f, 90.f);
        if (turn > 45.f) turn -= 90.f;
        turn = std::abs(turn) < .1f ? 0.f : std::clamp(turn, -WayTurn * dt, WayTurn * dt);
        Met stop;
        Flat stopWay;
        struct Try final { int slide, turn; };
        for (const Try each : {Try{1, 1}, {1, 0}, {0, 1}, {0, 0}, {1, -1}, {0, -1}}) {
            if ((each.slide != 0 && slide == 0.f) || (each.turn != 0 && turn == 0.f)) continue;
            if (waiting && each.slide == 0 && each.turn == 0) continue;
            Pose next = pose_;
            Flat along;
            float want = 0.f;
            if (each.slide != 0) {
                // Along the leaf, round what it meets there.
                want = std::abs(slide);
                along = slide > 0.f ? tip : -tip;
                Met met;
                const float got = scene.Sweep(next, along, want, false, met);
                next.at += along * got;
                if (got < want - 1e-4f && met.normal.Squared() > 1e-8f) next.at += Slide(next, along * (want - got), met.normal.Unit(), false, scene);
            }
            next.yaw += turn * each.turn;
            if (each.turn != 0 && !scene.Clear(next, false)) continue;
            Met met;
            if (OutOfLeaf(door, degrees, next, met, way, scene) > (waiting ? WayPinch : WayIn)) {
                if (met.any) {
                    stop = met;
                    stopWay = way;
                }
                continue;
            }
            // Round the jamb, and pushed back by the leaf: that way is shut.
            if (waiting && (next.at - pose_.at).Dot(along) < want * .25f) continue;
            const Flat moved = next.at - pose_.at;
            const float far = moved.Length();
            pose_ = next;
            carried_ = true;
            travelled_ += far;
            lastPush_ = Push::Other;
            // Shuffled along beside a leaf that waits, it is not sent rolling.
            if (far > 1e-5f && !waiting) {
                const Flat direction = moved * (1.f / far);
                const float now = velocity_.Dot(direction);
                const float go = std::min(far / std::max(dt, 1e-3f), LeafSpeed);
                if (go > now) velocity_ += direction * (go - now);
            }
            return true;
        }
        if (waiting) {
            waySide_ = -waySide_; // that way is shut: the other from the next frame on
            return false;
        }
        // Another chair behind it is sent off, and this one follows.
        if (stop.any && stop.chair >= 0) scene.SendOff(stop.chair, stopWay, pose_.at + stopWay * box_.half.x);
        return false;
    }

    static Flat Tip(const Doorway& door, float degrees) {
        return door.along * std::cos(degrees * Degree) + door.side * std::sin(degrees * Degree);
    }

    /// How deep the leaf at this angle stands in the footprint at a pose, 0 clear of it, and the shortest way out of it.
    float LeafDepth(const Doorway& door, float degrees, const Pose& pose, float grow, Flat& way) const {
        const Flat tip = Tip(door, degrees);
        const Flat face = door.along * std::sin(degrees * Degree) - door.side * std::cos(degrees * Degree);
        const Flat right = pose.Right(), ahead = pose.Ahead();
        const Flat apart = pose.Point(box_.centre) - (door.hinge + tip * (door.leafLength * .5f));
        float depth = std::numeric_limits<float>::max();
        for (const Flat axis : {tip, face, right, ahead}) {
            const float off = apart.Dot(axis);
            const float over = std::abs(tip.Dot(axis)) * (door.leafLength * .5f + grow) + std::abs(face.Dot(axis)) * (door.leafHalf + grow)
                + std::abs(right.Dot(axis)) * box_.half.x + std::abs(ahead.Dot(axis)) * box_.half.z - std::abs(off);
            if (over <= 0.f) return 0.f;
            if (over >= depth) continue;
            depth = over;
            way = off >= 0.f ? axis : -axis;
        }
        return depth;
    }

private:
    static constexpr float SolidFrom = .3f, HeldUp = .6f, RunSpeed = 5.5f;
    /// How deep a leaf has to stand in it, and how fast it drives the chair on at most.
    static constexpr float LeafIn = .012f, LeafSpeed = .8f;
    /// How fast a leaf on its way works the chair round and along, and how much of it may stay in the box.
    static constexpr float WayTurn = 420.f, WaySlide = 2.4f, WayIn = .004f, WayPinch = .01f;
    static constexpr float KnockQuiet = 1.2f;

    struct Pushes final {
        Flat out, velocity;
        float spin = 0.f;
    };

    static float Wrap(float degrees) {
        degrees = std::fmod(degrees, 360.f);
        return degrees > 180.f ? degrees - 360.f : degrees < -180.f ? degrees + 360.f : degrees;
    }

    bool Bump(Hit what, Flat at, float closing, Scene& scene) {
        if (closing < BumpSpeed || bumpWait_ > 0.f) return false;
        bumpWait_ = BumpGap;
        ++bumps_;
        scene.Bumped(what, at, closing);
        return true;
    }

    /// The gap from a round body to the footprint, negative while they overlap.
    float Gap(const Body& body) const {
        const Flat local = pose_.In(body.at - pose_.at) - box_.centre;
        const float dx = std::max(0.f, std::abs(local.x) - box_.half.x), dz = std::max(0.f, std::abs(local.z) - box_.half.z);
        return std::sqrt(dx * dx + dz * dz) - body.radius;
    }

    /// A round body in the footprint pushes the chair out of it: the deepest one says which way, the fastest how fast, and
    /// the press farthest off the middle how it turns.
    bool Press(const Body& body, Pushes& pushes) const {
        const Flat local = pose_.In(body.at - pose_.at) - box_.centre;
        const Flat nearest{std::clamp(local.x, -box_.half.x, box_.half.x), std::clamp(local.z, -box_.half.z, box_.half.z)};
        const Flat off = local - nearest;
        const float squared = off.Squared();
        Flat out;
        float depth;
        if (squared > 1e-10f) {
            const float distance = std::sqrt(squared);
            if (distance >= body.radius) return false;
            depth = body.radius - distance;
            out = off * (-1.f / distance);
        }
        else {
            // Its middle is inside: out through the nearest side.
            const float x = box_.half.x - std::abs(local.x), z = box_.half.z - std::abs(local.z);
            if (x < z) {
                depth = x + body.radius;
                out = {local.x >= 0.f ? -1.f : 1.f, 0.f};
            }
            else {
                depth = z + body.radius;
                out = {0.f, local.z >= 0.f ? -1.f : 1.f};
            }
        }
        const Flat outward = pose_.Out(out);
        const Flat push = outward * (depth + SkinGap);
        if (push.Squared() > pushes.out.Squared()) pushes.out = push;
        if (body.velocity.Squared() > pushes.velocity.Squared()) pushes.velocity = body.velocity;
        const float spin = std::clamp(Turn(pose_.Out(nearest), outward) * PushSpin * std::min(1.f, body.velocity.Length()), -PushSpin, PushSpin);
        if (std::abs(spin) > std::abs(pushes.spin)) pushes.spin = spin;
        return true;
    }

    /// Out of the pusher at once, then the roll, both swept.
    void Move(Flat push, Flat rolled, bool byPlayer, bool byLeaf, bool passes, float dt, Scene& scene) {
        const Flat move = push + velocity_ * dt;
        if (move.Squared() <= 1e-10f) return;
        const float far = move.Length();
        const Flat way = move * (1.f / far);
        const Flat before = pose_.at;
        Met met;
        const float got = scene.Sweep(pose_, way, far, passes, met);
        pose_.at += way * got;
        if (got < far - 1e-4f) {
            if (met.normal.Squared() > 1e-8f) {
                // No more along its normal, a small bounce, and the rest of the move along it. The closing speed is the roll it
                // came with: a chair that rests at a desk and is pressed into it neither bumps nor hands anything on.
                const Flat normal = met.normal.Unit();
                const float closing = -rolled.Dot(normal), into = velocity_.Dot(normal);
                if (into < 0.f) {
                    if (closing >= BumpSpeed) {
                        // Pressed on by a leaf it meets the same thing frame after frame: one contact.
                        if (!byLeaf || pressedFor_ <= 0.f) Bump(met.kind, met.point, closing, scene);
                        if (byLeaf) pressedFor_ = .2f;
                        if (met.kind == Hit::Chair && met.chair >= 0) {
                            if (byLeaf) scene.SendOff(met.chair, -normal, met.point);
                            else scene.HandOn(met.chair, -normal * (closing * HitShare), met.point);
                        }
                        velocity_ -= normal * ((1.f + Bounce) * into);
                    }
                    else velocity_ -= normal * into;
                }
                pose_.at += Slide(pose_, way * (far - got), normal, passes, scene);
            }
            else velocity_ = {};
            // It did not get out of the player's way.
            if (byPlayer && push.Squared() > 1e-10f && (pose_.at - before).Dot(push.Unit()) < push.Length() - .006f) stuck_ = true;
        }
        travelled_ += (pose_.at - before).Length();
    }

    /// The rest of a move that met something, along it.
    static Flat Slide(const Pose& pose, Flat rest, Flat normal, bool passesPlayer, Scene& scene) {
        rest -= normal * rest.Dot(normal);
        const float length = rest.Length();
        if (length < 1e-5f) return {};
        const Flat along = rest * (1.f / length);
        Met met;
        return along * scene.Sweep(pose, along, length, passesPlayer, met);
    }

    /// Whether the player would move it from where they stand: pushed out through the side nearest them by a run's step, it
    /// gets at least two thirds of that out of their way.
    bool GivesWay(const Body& player, float dt, Scene& scene, bool& atWall) const {
        atWall = false;
        const Flat local = pose_.In(player.at - pose_.at) - box_.centre;
        Flat off{local.x - std::clamp(local.x, -box_.half.x, box_.half.x), local.z - std::clamp(local.z, -box_.half.z, box_.half.z)};
        if (off.Squared() < 1e-10f) off = local;
        const Flat way = pose_.Out(-off).Unit();
        if (way.Squared() < .5f) return true;
        const float look = std::clamp(RunSpeed * dt, .03f, .18f);
        Met met;
        const float got = scene.Sweep(pose_, way, look, true, met);
        Flat gone = way * got;
        if (got < look - .001f && met.normal.Squared() > 1e-8f)
            gone += Slide({pose_.at + gone, pose_.yaw}, way * (look - got), met.normal.Unit(), true, scene);
        if (gone.Dot(way) >= look * .667f) return true;
        atWall = met.kind == Hit::Wall || met.kind == Hit::Chair;
        return false;
    }

    /// Out of the leaf at this angle the shortest way, sliding along what it meets: how much of the leaf is still in it where
    /// that ends, and what stopped it.
    float OutOfLeaf(const Doorway& door, float degrees, Pose& pose, Met& stop, Flat& way, Scene& scene) const {
        for (int pass = 0; pass < 2; ++pass) {
            Flat out;
            const float depth = LeafDepth(door, degrees, pose, 0.f, out);
            if (depth < WayIn * .5f) return depth;
            const float far = depth + SkinGap;
            Met met;
            const float got = scene.Sweep(pose, out, far, false, met);
            pose.at += out * got;
            if (got >= far - 1e-4f) continue;
            stop = met;
            way = out;
            if (met.normal.Squared() > 1e-8f) pose.at += Slide(pose, out * (far - got), met.normal.Unit(), false, scene);
        }
        Flat out;
        return LeafDepth(door, degrees, pose, 0.f, out);
    }

    /// How far along a shutting leaf, toward its tip positive, the chair must go to be clear of the latch jamb's corner by the
    /// time the leaf has come to 45 degrees: in through the opening, or out past the tip where that is much shorter.
    float PastJamb(const Doorway& door, float degrees, Flat tip, const Pose& pose) {
        const float middle = (pose.Point(box_.centre) - door.hinge).Dot(tip);
        const float half = std::abs(pose.Right().Dot(tip)) * box_.half.x + std::abs(pose.Ahead().Dot(tip)) * box_.half.z;
        const float angle = std::min(degrees, 45.f) * Degree;
        const float corner = door.width * std::cos(angle) + door.wallHalf * std::sin(angle);
        const float inward = corner - .02f - (middle + half), outward = corner + .02f - (middle - half);
        if (inward >= 0.f || outward <= 0.f) {
            waySide_ = 0;
            return 0.f;
        }
        if (waySide_ == 0) waySide_ = middle - half + inward >= .02f && -inward <= outward * 1.5f ? -1 : 1;
        return waySide_ < 0 ? inward : outward;
    }

    Box box_;
    Pose pose_, last_;
    Flat velocity_, measured_;
    float spin_ = 0.f, yawRate_ = 0.f;
    float settleHeld_ = 0.f, bumpWait_ = 0.f, held_ = 0.f, travelled_ = 0.f;
    float knockQuiet_ = 0.f, sentFor_ = 0.f, pressedFor_ = 0.f;
    int bumps_ = 0, waySide_ = 0;
    Push lastPush_ = Push::Other;
    bool settled_ = true, pushedNow_ = false, stuck_ = false, through_ = false, playerPasses_ = false;
    bool playerTouching_ = false, relayTouching_ = false, carried_ = false, wasAsked_ = false;
};

/// A chair beside a door and the world it asks.
struct Neighbour final {
    Chair* chair = nullptr;
    Scene* scene = nullptr;
};

/// How far a leaf gets this frame from one angle toward another: every chair in its way gets out of it first. Only a leaf that
/// waits, one being shut, ever falls short; everything else goes on, through a chair that is caught on a jamb.
inline float LimitLeaf(const Doorway& door, float from, float to, bool waits, float seconds, std::span<const Neighbour> chairs) {
    if (std::abs(to - from) < 1e-4f || chairs.empty()) return to;
    // A fast leaf's step at a low frame rate is asked for in parts, so that it never jumps past a chair's middle.
    constexpr float StepDegrees = 8.f;
    const bool shutting = to < from;
    const int parts = std::max(1, static_cast<int>(std::ceil(std::abs(to - from) / StepDegrees)));
    const float dt = seconds / parts;
    const auto Past = [&](const Neighbour& each, float at, float want) {
        if (each.chair->MakeWay(door, want, shutting, false, dt, *each.scene) || !waits) return want;
        for (float share = .5f; share > .1f; share *= .5f) {
            const float part = at + (want - at) * share;
            if (each.chair->MakeWay(door, part, shutting, false, dt, *each.scene)) return part;
        }
        each.chair->MakeWay(door, at, shutting, true, dt, *each.scene);
        return at;
    };
    float at = from;
    for (int part = 1; part <= parts; ++part) {
        const float want = part == parts ? to : from + (to - from) * part / parts;
        float got = want;
        for (const Neighbour& each : chairs) got = Past(each, at, got);
        at = got;
        if (std::abs(got - want) > 1e-4f) break;
    }
    return at;
}

} // namespace frontrooms::migration::caster_chair
