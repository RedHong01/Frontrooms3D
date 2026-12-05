#include "FrontRoomsFurniturePile.hpp"

#include <fstream>
#include <iostream>
#include <string_view>

using namespace frontrooms::migration;

namespace {

template<class T> T Read(std::istream& in) {
    T result{};
    in.read(reinterpret_cast<char*>(&result), sizeof(T));
    return result;
}

std::string String(std::istream& in) {
    const int length = Read<int>(in);
    if (length < 0 || length > 2048) { in.setstate(std::ios::failbit); return {}; }
    std::string result(static_cast<std::size_t>(length), '\0');
    in.read(result.data(), length);
    return result;
}

PileVector Vector(std::istream& in) { return {Read<float>(in), Read<float>(in), Read<float>(in)}; }
bool Bool(std::istream& in) { return Read<std::uint8_t>(in) != 0; }

PileClass Category(std::string_view text) {
    for (const auto pair : {std::pair<std::string_view, PileClass>{"Seat", PileClass::Seat},
        {"Table", PileClass::Table}, {"Case", PileClass::Case}, {"Soft", PileClass::Soft}, {"Tall", PileClass::Tall},
        {"Screen", PileClass::Screen}, {"Crate", PileClass::Crate}, {"Small", PileClass::Small}})
        if (pair.first == text) return pair.second;
    return PileClass::Other;
}

struct Fixture {
    std::vector<PileKit> kits;
    std::vector<bool> blocks;
};

Fixture ReadKits(std::istream& in) {
    const int count = Read<int>(in);
    Fixture result;
    if (count <= 0 || count > 1024) { in.setstate(std::ios::failbit); return result; }
    result.kits.reserve(static_cast<std::size_t>(count));
    for (int i = 0; i < count; ++i) {
        PileKit kit;
        kit.name = String(in);
        kit.sourceModel = String(in);
        kit.category = Category(String(in));
        kit.officePalette = String(in) == "office90s";
        kit.minimum = Vector(in);
        kit.maximum = Vector(in);
        kit.mass = Read<int>(in);
        kit.tolerance = Read<float>(in);
        kit.topper = Bool(in);
        kit.walkthrough = Bool(in);
        kit.officeOnly = Bool(in);
        result.blocks.push_back(Bool(in));
        const int states = Read<int>(in);
        if (states < 0 || states > 24) { in.setstate(std::ios::failbit); return {}; }
        for (int j = 0; j < states; ++j) kit.states.push_back(static_cast<PileRest>(Read<int>(in)));
        const int supports = Read<int>(in);
        if (supports < 0 || supports > 128) { in.setstate(std::ios::failbit); return {}; }
        for (int j = 0; j < supports; ++j) kit.supports.push_back({Vector(in), Read<float>(in), Read<float>(in)});
        if (kit.name.empty() || (!result.kits.empty() && result.kits.back().name >= kit.name)) {
            in.setstate(std::ios::failbit);
            return {};
        }
        result.kits.push_back(std::move(kit));
    }
    return result;
}

struct Checks {
    int failed = 0, compared = 0, row = 0, piece = -1;
    bool detailed = true;
    template<class A, class B>
    void Equal(std::string_view key, A native, B source) {
        ++compared;
        if (native == source) return;
        ++failed;
        if (detailed && failed < 40)
            std::cerr << "row=" << row << " piece=" << piece << ' ' << key << " native=" << native << " Unity=" << source << '\n';
    }
    void Near(std::string_view key, float native, float source) {
        ++compared;
        if (std::isfinite(native) && std::abs(native - source) <= .000015f) return;
        ++failed;
        if (detailed && failed < 40)
            std::cerr << "row=" << row << " piece=" << piece << ' ' << key << " native=" << native << " Unity=" << source << '\n';
    }
};

bool Compare(std::istream& in, Checks& checks) {
    if (Read<std::uint32_t>(in) != 0x46525031u) return false;
    const auto data = ReadKits(in);
    if (data.kits.empty()) return false;
    const int rows = Read<int>(in);
    if (rows < 1 || rows > 1000) return false;
    std::array<int, 5> cases{};
    std::array<int, 6> restCases{};
    for (int i = 0; i < rows; ++i) {
        checks.row = i;
        checks.piece = -1;
        const auto seed = Read<std::int32_t>(in);
        const auto radius = Read<float>(in), ceiling = Read<float>(in);
        const int force = Read<int>(in), sourceTableau = Read<int>(in);
        const auto hMax = Read<float>(in);
        const auto count = Read<int>(in);
        if (count < 0 || count > 200 || sourceTableau < 0 || sourceTableau >= 5) return false;
        ++cases[sourceTableau];
        const auto plan = SolveFurniturePile(data.kits, radius, ceiling, seed, force < 0 ? std::nullopt :
            std::optional{static_cast<PileTableau>(force)});
        const int before = checks.failed;
        checks.Equal("tableau", static_cast<int>(plan.tableau), sourceTableau);
        checks.Near("max height", plan.heightLimit, hMax);
        checks.Equal("pieces", plan.placements.size(), static_cast<std::size_t>(count));
        for (int j = 0; j < count; ++j) {
            checks.piece = j;
            const auto kit = Read<int>(in), rest = Read<int>(in), group = Read<int>(in);
            const auto pos = Vector(in);
            auto rot = PileRotation{Read<float>(in), Read<float>(in), Read<float>(in), Read<float>(in)};
            if (kit < 0 || static_cast<std::size_t>(kit) >= data.kits.size() || rest < 0 || rest >= 6) return false;
            ++restCases[rest];
            if (static_cast<std::size_t>(j) >= plan.placements.size()) continue;
            const auto& p = plan.placements[static_cast<std::size_t>(j)];
            checks.Equal("kit", p.kit, static_cast<std::size_t>(kit));
            checks.Equal("rest", static_cast<int>(p.rest), rest);
            checks.Equal("copy run", p.copyGroup, group);
            checks.Equal("collision", p.blocks, data.blocks[static_cast<std::size_t>(kit)]);
            checks.Near("x", p.localPosition.x, pos.x);
            checks.Near("y", p.localPosition.y, pos.y);
            checks.Near("z", p.localPosition.z, pos.z);
            if (p.rotation.x * rot.x + p.rotation.y * rot.y + p.rotation.z * rot.z + p.rotation.w * rot.w < 0.f)
                rot = {-rot.x, -rot.y, -rot.z, -rot.w};
            checks.Near("qx", p.rotation.x, rot.x);
            checks.Near("qy", p.rotation.y, rot.y);
            checks.Near("qz", p.rotation.z, rot.z);
            checks.Near("qw", p.rotation.w, rot.w);
            checks.detailed = checks.failed == before;
        }
        if (checks.failed != before)
            std::cerr << "case " << i << " seed=" << seed << " radius=" << radius << " ceiling=" << ceiling << " force=" << force
                << " tableau=" << sourceTableau << " row discrepancies=" << checks.failed - before << '\n';
        checks.detailed = true;
    }
    std::cout << data.kits.size() << " kits, " << rows << " Unity cases, tableaux:";
    for (const auto count : cases) std::cout << ' ' << count;
    std::cout << ", rest poses:";
    for (const auto count : restCases) std::cout << ' ' << count;
    std::cout << '\n';
    return in && in.peek() == EOF;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "Pass the Unity furniture-pile.bin fixture.\n";
        return 2;
    }
    std::ifstream fixture(argv[1], std::ios::binary);
    Checks checks;
    if (!Compare(fixture, checks)) {
        std::cerr << "Invalid Unity furniture-pile fixture.\n";
        return 2;
    }
    std::cout << checks.compared << " comparisons, " << checks.failed << " discrepancies.\n";
    return checks.failed != 0 ? 1 : 0;
}
