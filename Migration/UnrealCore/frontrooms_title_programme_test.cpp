#include "FrontRoomsTitleProgramme.hpp"
#include "FrontRoomsTitleStream.hpp"

#include <fstream>
#include <iostream>
#include <string_view>

using namespace frontrooms::migration;

namespace {

struct Checks {
    int row = -1, sequence = -1, count = 0, failures = 0;
    template<class A, class B> void Equal(std::string_view field, A a, B b) {
        ++count;
        if (a != b && failures++ < 24)
            std::cerr << row << ' ' << sequence << ' ' << field << " actual " << a << " expected " << b << '\n';
    }
};

template<class T> T Read(std::istream& stream) {
    T result{};
    stream.read(reinterpret_cast<char*>(&result), sizeof(result));
    return result;
}
bool Bool(std::istream& in) { return Read<std::uint8_t>(in) != 0; }

void Boundary(Checks& test) {
    TitleProgrammeOptions opts;
    const auto full = static_cast<TitleFamilyMask>(0x1fbfu);
    const TitleProgrammeSchedule tour(opts, full);
    test.Equal("default programme", int(tour.ActiveProgramme()), int(TitleProgramme::Tour));
    test.Equal("opening remains Level 0", int(tour.Desired(1)), int(TitleFamily::Level0));
    test.Equal("Office first", int(tour.Desired(2)), int(TitleFamily::Office));
    test.Equal("pool is slot nine", int(tour.Desired(9)), int(TitleFamily::Pool));
    test.Equal("pool exit gives next room no strike", tour.PoolDoorReveal(TitleFamily::Level0, TitleDoorZone::Pool), true);
    test.Equal("waiting strike capped", tour.StrikeCapped(TitleFamily::Waiting), true);
    test.Equal("Run needs the sealed tail attached", int(tour.Attached(4, TitleBit(TitleFamily::RunTail), false, false)), int(TitleFamily::Level0));
    test.Equal("reserved tail works after real seam", int(tour.Attached(5, TitleBit(TitleFamily::RunTail), true, true)), int(TitleFamily::RunTail));
    test.Equal("isolated tail falls back", int(tour.Attached(5, 0, false, false)), int(TitleFamily::Level0));
    const TitleProgrammeSlot airlock[] = {
        {0, TitleFamily::Level0, TitleDoorZone::Level0, true, true},
        {1, TitleFamily::Level0, TitleDoorZone::Office, true},
        {2, TitleFamily::Office, TitleDoorZone::Office},
        {3, TitleFamily::Level0}
    };
    const auto chosen = tour.Terminal(airlock, 0);
    test.Equal("family preview advances terminal one slot", chosen ? chosen->sequence : -1, 2);
    test.Equal("sealed family terminal converts unseen", chosen && chosen->turnIntoLevel0 && chosen->replaceWithLevel0Door, true);
    opts.programme = TitleProgramme::Today;
    const TitleProgrammeSchedule today(opts, full);
    test.Equal("Today preserves first stationary closed door", today.Terminal(airlock, 0)->sequence, 1);
    opts.programme = TitleProgramme::Descent;
    const TitleProgrammeSchedule sparse(opts, TitleBit(TitleFamily::Office));
    test.Equal("sparse Descent still waits five slots before repeating", sparse.Wake(6), true);
    test.Equal("level floor for every slot", TitleProgrammeSchedule::FloorY, 0.f);
    test.Equal("title camera height", TitleProgrammeSchedule::EyeHeight, 1.62f);
}

bool Replay(const char* path, Checks& test) {
    std::ifstream in(path, std::ios::binary);
    if (Read<std::uint32_t>(in) != 0x46525431u) return false;
    test.Equal("pinned source mode", Read<int>(in), int(TitleProgramme::Tour));
    test.Equal("pinned pools enabled", Bool(in), true);
    test.Equal("pinned random launch", Read<int>(in), 0);
    test.Equal("pinned zone doors", Bool(in), false);
    test.Equal("pinned live pool doors", Bool(in), true);
    const auto available = static_cast<TitleFamilyMask>(Read<std::int32_t>(in));
    test.Equal("source Club absent", bool(available & TitleBit(TitleFamily::Club)), false);
    test.Equal("width", Read<float>(in), TitleStream::Width);
    test.Equal("height", Read<float>(in), TitleStream::Height);
    test.Equal("length", Read<float>(in), TitleStream::Length);
    test.Equal("eye", Read<float>(in), TitleProgrammeSchedule::EyeHeight);
    const int rows = Read<std::int32_t>(in), sequences = Read<std::int32_t>(in);
    if (rows != 14 || sequences != 1038) return false;
    for (test.row = 0; test.row < rows; ++test.row) {
        TitleProgrammeOptions options;
        options.programme = static_cast<TitleProgramme>(Read<int>(in));
        options.poolStopsReady = Bool(in);
        options.todayDoors = Bool(in);
        options.poolDoorsLive = Bool(in);
        options.driftSeed = Read<std::int32_t>(in);
        const int seed = Read<std::int32_t>(in);
        const auto built = static_cast<TitleFamilyMask>(Read<std::int32_t>(in));
        const auto wanted = TitleProgrammeSchedule::Wanted(options, available);
        const TitleProgrammeSchedule schedule(options, built);
        test.Equal("fixed seed", schedule.ActiveDriftSeed(), seed);
        const int n = Read<std::int32_t>(in);
        if (n < 0 || n > 13) return false;
        test.Equal("wanted length", static_cast<int>(wanted.size()), n);
        for (int i = 0; i < n; ++i) {
            const int source = Read<int>(in);
            if (i < static_cast<int>(wanted.size())) test.Equal("wanted family", int(wanted[i]), source);
        }
        for (test.sequence = 0; test.sequence < sequences; ++test.sequence) {
            const auto desired = schedule.Desired(test.sequence);
            const auto door = schedule.Door(test.sequence, desired);
            test.Equal("desired family", int(desired), Read<int>(in));
            test.Equal("WAKE", schedule.Wake(test.sequence), Bool(in));
            test.Equal("door look", int(door.zone), Read<int>(in));
            test.Equal("door side", door.side, Read<int>(in));
        }
        test.Equal("after play family", int(schedule.Desired(6, true)), Read<int>(in));
        test.Equal("after play WAKE", schedule.Wake(6, true), Bool(in));
    }
    const int physical = Read<std::int32_t>(in);
    if (physical != 4) return false;
    int snapshots = 0, airlocks = 0;
    for (int p = 0; p < physical; ++p) {
        TitleProgrammeOptions options;
        options.programme = static_cast<TitleProgramme>(Read<int>(in));
        const auto vignetteCount = Read<std::int32_t>(in);
        const int count = Read<std::int32_t>(in);
        if (count < 1 || count > 30 || (vignetteCount == 0 && options.programme != TitleProgramme::Today)) return false;
        const TitleProgrammeSchedule schedule(options, available);
        int final = -1;
        bool finalConvert = false;
        for (int frame = 0; frame < count; ++frame) {
            test.sequence = Read<int>(in);
            const int current = Read<int>(in);
            final = Read<int>(in);
            test.Equal("physical camera elevation", Read<float>(in), TitleProgrammeSchedule::EyeHeight);
            const int n = Read<int>(in);
            if (n != 5) return false;
            std::array<TitleProgrammeSlot, 5> slots;
            for (auto& slot : slots) {
                slot.sequence = Read<int>(in);
                slot.family = static_cast<TitleFamily>(Read<int>(in));
                slot.farDoor = static_cast<TitleDoorZone>(Read<int>(in));
                slot.connected = Bool(in);
                slot.opening = Bool(in);
                slot.opened = Bool(in);
                slot.broken = Bool(in);
                slot.doorProgress = Read<float>(in);
                test.Equal("physical room elevation", Read<float>(in), TitleProgrammeSchedule::FloorY);
            }
            const auto selected = schedule.Terminal(slots, current);
            test.Equal("actual source handoff", selected ? selected->sequence : -1, final);
            finalConvert = selected && selected->turnIntoLevel0;
            airlocks += selected && selected->firstClosed != selected->sequence;
            ++snapshots;
        }
        test.Equal("physical terminal after EndStreamAt", Read<int>(in), final);
        const auto terminalFamily = Read<int>(in);
        if (finalConvert) test.Equal("terminal actually became Level0", terminalFamily, int(TitleFamily::Level0));
        test.Equal("handoff preserves camera elevation", Read<float>(in), TitleProgrammeSchedule::EyeHeight);
    }
    std::cout << rows << " Unity schedule cases, " << rows * sequences << " programme slots, "
              << snapshots << " physical door checks, " << airlocks << " airlocks\n";
    return in.peek() == EOF && airlocks > 0;
}

} // namespace

int main(int argc, char** argv) {
    Checks test;
    Boundary(test);
    if (argc > 2 || (argc == 2 && !Replay(argv[1], test))) { std::cerr << "Incomplete Unity title fixture or missing airlock coverage.\n"; return 2; }
    std::cout << test.count << " comparisons, " << test.failures << " mismatches\n";
    return test.failures == 0 ? 0 : 1;
}
