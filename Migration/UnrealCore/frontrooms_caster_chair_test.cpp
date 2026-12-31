#include "FrontRoomsCasterChair.hpp"

#include <cassert>
#include <iostream>
#include <random>
#include <vector>

using namespace frontrooms::migration::caster_chair;

namespace {

struct Block final {
    Pose pose;
    Flat half;
    Hit kind = Hit::Wall;
    int chair = -1;
};

/// A plan of turned boxes the chair is swept against.
class Room final : public Scene {
public:
    explicit Room(const Chair& chair) : chair_(chair) {}

    std::vector<Block> blocks;
    int pushes = 0, bumps = 0;
    Push why = Push::Other;
    Hit what = Hit::Other;
    Flat handed;
    int sentOff = 0;

    static Block Of(const Pose& pose, const Box& box, float less) {
        return {{pose.Point(box.centre), pose.yaw}, {box.half.x - less, box.half.z - less}};
    }

    /// The overlap of two turned boxes, 0 apart, and the shortest way for a out of b.
    static float Depth(const Block& a, const Block& b, Flat& way) {
        float depth = 1e9f;
        const Flat apart = a.pose.at - b.pose.at;
        for (const Flat axis : {a.pose.Right(), a.pose.Ahead(), b.pose.Right(), b.pose.Ahead()}) {
            const float over = Reach(a, axis) + Reach(b, axis) - std::abs(apart.Dot(axis));
            if (over <= 0.f) return 0.f;
            if (over < depth) {
                depth = over;
                way = apart.Dot(axis) >= 0.f ? axis : -axis;
            }
        }
        return depth;
    }

    float Sweep(const Pose& pose, Flat way, float far, bool, Met& met) override {
        const Block mine = Of(pose, chair_.Shape(), Chair::SkinGap);
        float best = far;
        for (const Block& block : blocks) {
            Flat out;
            if (Depth(mine, block, out) > 0.f) {
                if (out.Dot(way) >= -1e-4f) continue;
                met = {true, out, pose.at, block.kind, block.chair};
                return 0.f;
            }
            float enter = -1e9f, leave = 1e9f;
            Flat normal;
            bool apart = false;
            const Flat between = block.pose.at - mine.pose.at;
            for (const Flat axis : {mine.pose.Right(), mine.pose.Ahead(), block.pose.Right(), block.pose.Ahead()}) {
                const float reach = Reach(mine, axis) + Reach(block, axis), at = between.Dot(axis), speed = way.Dot(axis);
                if (std::abs(speed) < 1e-7f) {
                    apart |= std::abs(at) >= reach;
                    continue;
                }
                const float in = (at - (speed > 0.f ? reach : -reach)) / speed, out2 = (at + (speed > 0.f ? reach : -reach)) / speed;
                if (in > enter) {
                    enter = in;
                    normal = speed > 0.f ? -axis : axis;
                }
                leave = std::min(leave, out2);
            }
            if (apart || enter > leave || enter < 0.f || enter > far + Chair::SkinGap) continue;
            const float free = std::max(0.f, enter - Chair::SkinGap);
            if (free < best) {
                best = free;
                met = {true, normal, pose.at + way * enter, block.kind, block.chair};
            }
        }
        return best;
    }

    bool Clear(const Pose& pose, bool) override {
        const Block mine = Of(pose, chair_.Shape(), Chair::SkinGap);
        Flat way;
        for (const Block& block : blocks)
            if (Depth(mine, block, way) > 0.f) return false;
        return true;
    }

    void Pushed(Push cause, Flat) override { ++pushes; why = cause; }
    void Bumped(Hit hit, Flat, float) override { ++bumps; what = hit; }
    void HandOn(int, Flat velocity, Flat) override { handed = velocity; }
    void SendOff(int, Flat, Flat) override { ++sentOff; }

private:
    static float Reach(const Block& block, Flat axis) {
        return std::abs(block.pose.Right().Dot(axis)) * block.half.x + std::abs(block.pose.Ahead().Dot(axis)) * block.half.z;
    }

    const Chair& chair_;
};

float Gap(const Chair& chair, Flat at, float radius) {
    const Pose& pose = chair.Where();
    const Flat local = pose.In(at - pose.at) - chair.Shape().centre;
    const float x = std::max(0.f, std::abs(local.x) - chair.Shape().half.x), z = std::max(0.f, std::abs(local.z) - chair.Shape().half.z);
    return std::sqrt(x * x + z * z) - radius;
}

void Directions() {
    // Yaw runs clockwise from above, as in both engines.
    const Pose quarter{{}, 90.f};
    assert(std::abs(quarter.Ahead().x - 1.f) < 1e-5f && std::abs(quarter.Right().z + 1.f) < 1e-5f);
    assert(Turn({0.f, 1.f}, {1.f, 0.f}) > 0.f);
    const Flat back = quarter.In(quarter.Out({.3f, -.7f}));
    assert(std::abs(back.x - .3f) < 1e-5f && std::abs(back.z + .7f) < 1e-5f);
}

void Rolls() {
    // Let go at 1 m/s it stops after .3 m and .6 s, at any frame rate, and says once that it was pushed.
    for (const int rate : {30, 60, 120}) {
        Chair chair;
        Room room(chair);
        chair.Shove({1.f, 0.f}, 90.f, Push::Hand, {}, room);
        float seconds = 0.f;
        while (!chair.Settled() || seconds == 0.f) {
            chair.Step({1.f / rate}, room);
            seconds += 1.f / rate;
            assert(seconds < 2.f);
        }
        assert(std::abs(chair.Where().at.x - .3125f) < .02f && std::abs(chair.Where().at.z) < 1e-4f);
        assert(seconds > .7f && seconds < .85f); // .625 s of rolling and .15 s to settle
        assert(room.pushes == 1 && room.bumps == 0);
        assert(chair.Where().yaw > 12.f && chair.Where().yaw < 16.f);
        assert(chair.Rests());
    }
}

void PlayerPushes() {
    for (const int rate : {30, 60, 120})
        for (const float speed : {1.4f, 4.8f}) {
            Chair chair;
            Room room(chair);
            Body player{{-1.f, .05f}, .33f, {speed, 0.f}};
            const float dt = 1.f / rate;
            float deepest = 0.f;
            for (float seconds = 0.f; player.at.x < 1.f; seconds += dt) {
                player.at += player.velocity * dt;
                Frame frame{dt, &player, true};
                chair.Step(frame, room);
                assert(chair.PlayerPasses());
                deepest = std::min(deepest, Gap(chair, player.at, player.radius));
            }
            // Out of the body in the same frame, in one contact, and faster than the walker by a little.
            assert(deepest > -.012f);
            assert(room.pushes == 1 && room.why == Push::Body);
            assert(chair.Where().at.x > 1.f && chair.Roll().x <= Chair::MaxSpeed);
            assert(chair.Roll().Length() > 0.f);
        }
}

void Stuck() {
    // Pushed to a wall it stops there, holds the player up for .6 s, then lets them through. At a desk it stays solid.
    for (const Hit kind : {Hit::Wall, Hit::Desk}) {
        Chair chair;
        Room room(chair);
        room.blocks.push_back({{{1.5f, 0.f}, 0.f}, {.5f, 2.f}, kind});
        Body player{{-1.f, chair.Shape().centre.z}, .33f, {1.4f, 0.f}}; // off its middle it would turn and slide aside
        constexpr float dt = 1.f / 60.f;
        float solid = 0.f;
        bool passed = false;
        for (int frame = 0; frame < 600; ++frame) {
            const Flat before = player.at;
            player.at += player.velocity * dt;
            chair.Step({dt, &player, true}, room);
            Flat way;
            assert(Room::Depth(Room::Of(chair.Where(), chair.Shape(), Chair::SkinGap), room.blocks[0], way) <= 1e-4f);
            if (!chair.PlayerPasses()) {
                solid += dt;
                if (Gap(chair, player.at, .30f) < 0.f) player.at = before; // the controller stops at it
            }
            else passed |= solid > 0.f;
        }
        assert(solid > .5f);
        assert(passed == (kind == Hit::Wall));
        if (kind == Hit::Desk) assert(solid > 5.f);
        else assert(solid < 1.6f);
        assert(room.pushes == 1);
    }
}

void Bumps() {
    // It gives another chair most of its speed and says once that it met it.
    Chair chair;
    Room room(chair);
    Block other = Room::Of({{1.f, 0.f}, 0.f}, chair.Shape(), 0.f);
    other.kind = Hit::Chair;
    other.chair = 7;
    room.blocks.push_back(other);
    chair.Shove({1.6f, 0.f}, 0.f, Push::Body, {}, room);
    for (int frame = 0; frame < 90; ++frame) chair.Step({1.f / 60.f}, room);
    assert(room.bumps == 1 && room.what == Hit::Chair);
    assert(room.handed.x > .5f && room.handed.x < 1.6f * Chair::HitShare);
    assert(chair.Settled() && chair.Where().at.x < 1.f - 2.f * .3085f);

    // At rest against it and pressed on, it neither bumps nor hands anything on.
    room.bumps = 0;
    room.handed = {};
    Body player{{chair.Where().at.x - .3085f - .32f, -.03f}, .33f, {.4f, 0.f}};
    for (int frame = 0; frame < 30; ++frame) chair.Step({1.f / 60.f, &player, true}, room);
    assert(room.bumps == 0 && room.handed.Length() == 0.f);
}

void Doors() {
    // A leaf that is shut on a chair anywhere in its sweep or its opening: the chair goes out of its way, through nothing, and
    // the leaf shuts or, where the chair cannot leave, waits on it.
    std::mt19937 random(20261220);
    const auto In = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(random); };
    const Doorway door{{0.f, 0.f}, {1.f, 0.f}, {0.f, 1.f}};
    int places = 0, shut = 0, held = 0;
    float deepest = 0.f, inWall = 0.f;
    while (places < 1500) {
        Chair chair;
        Room room(chair);
        // The wall on both sides of the opening, 16 cm thick.
        room.blocks.push_back({{{-1.f, 0.f}, 0.f}, {1.f, .08f}});
        room.blocks.push_back({{{2.f, 0.f}, 0.f}, {1.f, .08f}});
        const Pose start{{In(-.3f, 1.4f), In(-.6f, 1.3f)}, In(0.f, 360.f)};
        chair.Place(start);
        Flat way;
        const float open = 90.f;
        if (!room.Clear(start, false) || chair.LeafDepth(door, open, start, .005f, way) > 0.f) continue;
        ++places;
        float angle = open, waited = 0.f;
        constexpr float dt = 1.f / 60.f;
        const Neighbour one[]{{&chair, &room}};
        for (int frame = 0; frame < 240 && angle > 0.f && waited < .5f; ++frame) {
            const float next = std::max(0.f, angle - 180.f * dt);
            const float got = LimitLeaf(door, angle, next, angle > 2.f, dt, one);
            waited = std::abs(got - angle) < .05f ? waited + dt : 0.f;
            angle = got;
            deepest = std::max(deepest, chair.LeafDepth(door, angle, chair.Where(), 0.f, way));
            chair.Step({dt, nullptr, true}, room);
            for (const Block& wall : room.blocks)
                inWall = std::max(inWall, Room::Depth(Room::Of(chair.Where(), chair.Shape(), Chair::SkinGap), wall, way));
        }
        shut += angle <= 0.f;
        held += angle > 0.f;
    }
    std::cout << "a leaf shut on a chair in " << places << " places: shuts " << shut << ", waits on it " << held << ", at most "
              << deepest * 100.f << " cm of leaf and " << inWall * 100.f << " cm of wall in it\n";
    assert(deepest <= .0105f && inWall < .002f);
    assert(held * 50 <= places);

    // An opening leaf never waits, and pushes the chair out ahead of it.
    Chair chair;
    Room room(chair);
    chair.Place({{.5f, .6f}, 20.f});
    float angle = 0.f;
    const Neighbour one[]{{&chair, &room}};
    Flat way;
    for (int frame = 0; frame < 30; ++frame) {
        const float next = std::min(90.f, angle + 3.f);
        angle = LimitLeaf(door, angle, next, false, 1.f / 60.f, one);
        assert(std::abs(angle - next) < 1e-4f);
        assert(chair.LeafDepth(door, angle, chair.Where(), 0.f, way) < .005f);
        chair.Step({1.f / 60.f, nullptr, true}, room);
    }
    assert(room.pushes == 1 && room.why == Push::Other);
}

} // namespace

int main() {
    Directions();
    Rolls();
    PlayerPushes();
    Stuck();
    Bumps();
    Doors();
    std::cout << "caster chair ok\n";
}
