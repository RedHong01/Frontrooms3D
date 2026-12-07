#include "FrontRoomsTitleLightGate.hpp"
#include "FrontRoomsTitleWarmup.hpp"

#include <fstream>
#include <iostream>
#include <string_view>

using namespace frontrooms::migration;

namespace {

struct Checks {
    int frame = -1, count = 0, failures = 0;
    template<class A, class B> void Near(std::string_view field, A native, B unity, double tolerance = .00001) {
        ++count;
        if (std::abs(static_cast<double>(native) - static_cast<double>(unity)) <= tolerance) return;
        if (++failures <= 20)
            std::cerr << frame << ' ' << field << " native " << native << " Unity " << unity << '\n';
    }
};

template<class T> T Read(std::istream& stream) {
    T result{};
    stream.read(reinterpret_cast<char*>(&result), sizeof(result));
    return result;
}
bool Bool(std::istream& in) { return Read<std::uint8_t>(in) != 0; }
using Vector = std::array<float, 4>;
Vector Vec(std::istream& in) { return Read<Vector>(in); }

bool Replay(const char* path, Checks& test) {
    std::ifstream in(path, std::ios::binary);
    if (Read<std::uint32_t>(in) != 0x46524c31u) return false;
    test.Near("curtain seconds", TitleWarmup::CurtainSeconds, Read<float>(in));
    test.Near("render cap", TitleWarmup::RenderCap, Read<float>(in));
    test.Near("warm slot offset", TitleWarmup::SlotEastMetres, Read<float>(in));
    test.Near("warm slot door", TitleWarmup::SlotDoorMetres, Read<float>(in));
    const int programmes = Read<int>(in);
    if (programmes != 4) return false;
    int gaps = 0, seams = 0, dark = 0, gone = 0;
    for (int p = 0; p < programmes; ++p) {
        const int programme = Read<int>(in);
        const int frames = Read<int>(in);
        if (programme < 0 || programme > 3 || frames != 17) return false;
        for (int k = 0; k < frames; ++k) {
            test.frame = Read<int>(in);
            TitleGateFrame input;
            input.center = Read<float>(in);
            input.terminal = Read<int>(in);
            input.frozen = Bool(in);
            input.terminalLocked = Bool(in);
            input.initialized = true;
            const int slots = Read<int>(in);
            if (slots != 5) return false;
            std::array<TitleGateRoomInput, 5> pool;
            for (auto& room : pool) {
                room.sequence = Read<int>(in);
                room.start = Read<float>(in);
                room.end = Read<float>(in);
                room.family = static_cast<TitleFamily>(Read<std::uint8_t>(in));
                room.farDoor = static_cast<TitleGateDoor>(Read<std::uint8_t>(in));
                room.live = Read<float>(in);
                room.steady = Read<float>(in);
                room.liveObjects = Read<int>(in);
                room.standing = Bool(in);
                room.builtVignette = Bool(in);
            }

            const auto gate = TitleLightGate::Build(input, pool);
            test.Near("rooms", gate.count, Read<int>(in));
            test.Near("alive lamps", gate.liveObjects, Read<int>(in));
            const auto runBreak = Read<int>(in);
            test.Near("run break", gate.breakAfter == runBreak, true);
            test.Near("lights gone", gate.lightsGone, Bool(in));
            gone += gate.lightsGone;
            test.Near("allow terminal outside", gate.outsideAtTerminal, Read<float>(in));
            test.Near("tone floor", gate.toneFloor, Read<float>(in));
            const auto box = Vec(in), heights = Vec(in), widths = Vec(in);
            test.Near("east center", gate.center, box[0]);
            test.Near("rear line", gate.lines[0], box[1]);
            test.Near("room length", TitleLightGate::Length, box[2]);
            test.Near("initialized switch", gate.count > 0, box[3]);
            test.Near("box bottom", TitleLightGate::Bottom, heights[0]);
            test.Near("box top", TitleLightGate::Top, heights[1]);
            test.Near("aperture width", TitleLightGate::ApertureHalf, heights[2]);
            test.Near("aperture head", TitleLightGate::ApertureTop, heights[3]);
            test.Near("stream half-width", TitleLightGate::HalfWidth, widths[0]);
            test.Near("room count packed", gate.count, widths[1]);
            test.Near("sill", TitleLightGate::Sill, widths[2]);
            for (int i = 0; i < 6; ++i) {
                const auto door = Vec(in);
                test.Near("door line", gate.lines[i], door[0]);
                test.Near("door state", static_cast<int>(gate.doors[i]), door[1]);
                seams += gate.doors[i] == TitleGateDoor::Seam;
            }
            for (const auto& room : gate.rooms) {
                const auto gap = Vec(in);
                test.Near("side gap center", room.sideGapCenter, gap[0]);
                test.Near("side gap half-span", room.sideGapHalf, gap[1]);
                test.Near("side gap bottom", room.sideGapBottom, gap[2]);
                test.Near("side gap top", room.sideGapTop, gap[3]);
                gaps += room.sideGapHalf > 0.f;
            }
            for (const auto& room : gate.rooms) {
                const auto tone = Vec(in);
                test.Near("fill", room.fill, tone[0]);
                test.Near("tone red", room.tint.x, tone[1]);
                test.Near("tone green", room.tint.y, tone[2]);
                test.Near("tone blue", room.tint.z, tone[3]);
                dark += room.fill == 0.f;
            }
            const auto unusedTone = Vec(in);
            test.Near("unused tone remains white", unusedTone == Vector{0.f, 1.f, 1.f, 1.f}, true);
            if (!in) return false;
        }
    }
    std::cout << "Unity physical frames=68 seam lines=" << seams << " Dock gaps=" << gaps << " dark rooms=" << dark
              << " destroyed terminal lighting=" << gone << '\n';
    return in.peek() == EOF && seams > 0 && gaps > 0 && dark > 0 && gone == 4;
}

void TestGates(Checks& test) {
    test.frame = -1;
    TitleGateFrame input;
    input.initialized = true;
    input.terminal = 3;
    const TitleGateRoomInput pool[] = {
        {3, 36, 48, TitleFamily::Office, TitleGateDoor::Open, 30, 30, 3, true, true},
        {1, 12, 24, TitleFamily::RunTail, TitleGateDoor::Open, 0, 0, 0, true, true},
        {0, 0, 12, TitleFamily::Run, TitleGateDoor::Seam, 15, 30, 3, true, true},
        {2, 24, 36, TitleFamily::Dock, TitleGateDoor::Shut, 15, 30, 3, true, true},
        {5, 60, 72, TitleFamily::Level0, TitleGateDoor::Shut, 0, 0, 0, true, false}
    };
    auto gate = TitleLightGate::Build(input, pool);
    test.Near("contiguous sequence", gate.count, 4);
    test.Near("break after room", gate.breakAfter, 3);
    const TitleGatePoint zero{};
    test.Near("same room", gate.Visibility({2, 2, 2}, {4, 1, 6}, zero), 1);
    test.Near("open seam reaches whole room width", gate.Visibility({4, 2, 11}, {4, 1, 13}, zero), 1);
    test.Near("open door reaches neighboring center", gate.Visibility({0, 2, 23}, {0, 1, 25}, zero), 1);
    test.Near("open door catches side wall", gate.Visibility({2, 2, 23}, {2, 1, 25}, zero), 0);
    test.Near("door feather", gate.Visibility({1.219f, 1, 23}, {1.219f, 1, 25}, zero), .5f);
    test.Near("door normal nudge", gate.Visibility({1.219f, 1, 23}, {1.219f, 1, 25}, {1, 0, 0}), 0);
    test.Near("shut door", gate.Visibility({0, 2, 35}, {0, 1, 37}, zero), 0);
    test.Near("two-line seam and aperture", gate.Visibility({0, 2, 9}, {0, 1, 25}, zero), 1);
    test.Near("third line stops", gate.Visibility({0, 2, 9}, {0, 1, 37}, zero), 0);
    test.Near("dock door gap", gate.Visibility({6.9f, -.6f, 30}, {4, -.6f, 30}, zero), 1);
    test.Near("dock gap reversed", gate.Visibility({4, -.6f, 30}, {6.9f, -.6f, 30}, zero), 1);
    test.Near("dock gap blocks above bar", gate.Visibility({6.9f, .1f, 30}, {4, .1f, 30}, zero), 0);
    test.Near("dock gap only east", gate.Visibility({-6.9f, -.6f, 30}, {-4, -.6f, 30}, zero), 0);
    test.Near("rear seal", gate.Visibility({0, 1, 1}, {0, 1, -1}, zero), 0);
    test.Near("ceiling seal", gate.Visibility({0, 2, 1}, {0, 3, 1}, zero), 0);
    test.Near("floor seal", gate.Visibility({0, .2f, 1}, {0, -2, 1}, zero), 0);
    test.Near("normal aims into room", gate.Tone({0, 2.9f, 4}, {0, -1, 0}).has_value(), true);
    test.Near("same tone across run seam", gate.Tone({0, 1, 6}, zero)->x, gate.Tone({0, 1, 18}, zero)->x);
    test.Near("seam shared tone gain", gate.Tone({0, 1, 18}, zero)->x, .65f);
    test.Near("office tint is cool", gate.Tone({0, 1, 42}, zero)->x, .92f);
    test.Near("directional bypass", gate.Visibility({0, 1, 1}, {0, 1, -1}, zero, true), 1);
    test.Near("external bypass", gate.Visibility({0, 1, -2}, {0, 1, -1}, zero), 1);
    test.Near("no terminal until freeze", gate.Visibility({0, 1, 47}, {0, 1, 49}, zero), 0);
    input.frozen = true;
    gate = TitleLightGate::Build(input, pool);
    test.Near("frozen open terminal", gate.Visibility({0, 1, 47}, {0, 1, 49}, zero), 1);
    test.Near("frozen outside after terminal jamb", gate.Visibility({2, 1, 47}, {2, 1, 49}, zero), 0);
}

void TestWarmup(Checks& test) {
    TitleWarmup warm;
    TitleWarmOptions opts;
    opts.profileRunSeed = 20261001;
    warm.Begin(opts, 2554);
    auto tick = [&](float dt, bool title = false, bool built = false, bool render = false, bool space = false) {
        return warm.Tick(dt, title, built, built, render, space);
    };
    test.Near("initial curtain black", warm.CurtainAlpha(), 1);
    test.Near("fixed seed kept", warm.RunSeed(), 20261001);
    test.Near("title stays still", warm.TitleRunning(), false);
    test.Near("players wait", tick(.1f, true, false, false, true).start, false);
    test.Near("second title frame", tick(.1f, true).prebuild, false);
    test.Near("third title frame", tick(.1f, true).prebuild, true);
    test.Near("prebuild wait", tick(.03f).beginRender, false);
    test.Near("render after prebuild", tick(.03f, false, true).beginRender, true);
    test.Near("render ends beneath curtain", tick(.03f, false, true, true).discardPrebuilt, true);
    test.Near("mid-fade", (tick(.3f), warm.CurtainAlpha()), .5f);
    test.Near("settle before launch", tick(.31f).becameReady, false);
    test.Near("curtain settle", tick(.05f).becameReady, true);
    test.Near("prompt at ready plus one", (tick(.97f), warm.ShowPrompt()), false);
    test.Near("prompt visible", (tick(.04f), warm.ShowPrompt()), true);
    test.Near("start after curtain", tick(0, false, false, false, true).start, true);

    warm.Begin(opts, 2554);
    tick(.1f, true);
    tick(.1f, true);
    tick(.1f, true);
    tick(.1f, false, true);
    test.Near("players render up to cap", tick(60).timedOut, false);
    test.Near("players then time out", tick(.01f).timedOut, true);

    opts.editor = true;
    warm.Begin(opts, 2554);
    tick(.1f, true);
    tick(.1f, true);
    tick(.1f, true);
    tick(.1f, false, true);
    test.Near("editor has no cap", tick(100).timedOut, false);
    const auto skip = tick(0, false, false, false, true);
    test.Near("editor starts before ready", skip.start, true);
    test.Near("editor releases temporary map", skip.discardPrebuilt, true);

    opts.editor = false;
    opts.behindTitle = true;
    warm.Begin(opts, 2554);
    tick(.1f, true);
    tick(.1f, false);
    tick(.1f, true);
    tick(.1f, true);
    test.Near("interrupted shader frames leave the title covered", warm.CurtainAlpha(), 1);
    test.Near("three quiet title frames reveal before prebuild", tick(.1f, true).prebuild, false);
    test.Near("background fade does not move the title", warm.TitleRunning(), false);
    test.Near("curtain half fade before the slot", (tick(.3f), warm.CurtainAlpha()), .5f);
    test.Near("slot starts only once the curtain settles", tick(.36f).prebuild, true);
    test.Near("the title moves while the slot builds", warm.TitleRunning(), true);
    test.Near("the curtain stays off during the build", warm.CurtainAlpha(), 0);
    test.Near("the prompt waits during the build", warm.ShowPrompt(), false);
    test.Near("players cannot start while the slot builds", tick(0, false, false, false, true).start, false);
    const auto built = tick(0, false, true);
    test.Near("background completion opens the prompt gate", built.becameReady, true);
    test.Near("background default skips capture under the curtain", built.beginRender, false);
    test.Near("background completion retains the slot", built.discardPrebuilt, false);
    test.Near("prompt delay starts once the slot is ready", (tick(.9f), warm.ShowPrompt()), false);
    test.Near("player can start after background preparation", tick(.2f, false, true, false, true).start, true);

    opts.retry = true;
    opts.profileRunSeed = 0;
    warm.Begin(opts, 2554);
    test.Near("retry has no curtain", warm.CurtainAlpha(), 0);
    test.Near("random seed retained", warm.RunSeed(), 2554);
    test.Near("retry ready immediately", warm.TitleRunning(), true);
    opts.explicitRunSeed = true;
    warm.Begin(opts, 2554);
    test.Near("explicit seed zero", warm.RunSeed(), 0);
}

} // namespace

int main(int argc, char** argv) {
    Checks test;
    TestGates(test);
    TestWarmup(test);
    if (argc != 2 || !Replay(argv[1], test)) {
        std::cerr << "Missing or incomplete latest-main Unity title light trace.\n";
        return 1;
    }
    std::cout << test.count << " comparisons, " << test.failures << " mismatches.\n";
    return test.failures == 0 ? 0 : 1;
}
