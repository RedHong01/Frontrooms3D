#include "FrontRoomsTouchWorldTap.hpp"

#include <fstream>
#include <iostream>
#include <vector>

using namespace frontrooms::migration::touchWorldTap;

namespace
{
    struct Checks
    {
        int count = 0;
        int failed = 0;
        float maximumDelta = 0.f;

        void Equal(bool matches)
        {
            ++count;
            if (matches) return;
            ++failed;
            if (failed <= 6) std::cerr << "World tap check " << count << " failed\n";
        }

        void Near(float actual, float expected)
        {
            const float delta = std::abs(actual - expected);
            maximumDelta = std::max(delta, maximumDelta);
            Equal(delta <= .000001f);
        }
    };

    int Index(std::optional<std::size_t> index) { return index ? static_cast<int>(*index) : -1; }

    void HitRow(std::istream& input, Checks& checks)
    {
        int count = 0;
        input >> count;
        std::vector<RayHit> hits;
        for (int n = 0; n < count; ++n)
        {
            int kind = 0;
            float distance = 0.f;
            input >> kind >> distance;
            hits.push_back({static_cast<Surface>(kind), distance});
        }
        int solid = -1, key = -1;
        input >> solid >> key;
        checks.Equal(Index(NearestSolid(hits)) == solid);
        checks.Equal(Index(VisibleKey(hits)) == key);
    }

    void ViewRow(std::istream& input, Checks& checks)
    {
        Point at, screen;
        input >> at.x >> at.y >> screen.x >> screen.y;
        for (const Point sample : NearbyKeySamples(at, screen))
        {
            Point expected;
            input >> expected.x >> expected.y;
            checks.Near(sample.x, expected.x);
            checks.Near(sample.y, expected.y);
        }
    }

    void ChoiceRow(std::istream& input, Checks& checks)
    {
        CentreHit hit;
        bool nearbyKey = false, broken = false;
        int expected = 0;
        input >> hit.inspect >> hit.canPressInspect >> hit.key >> hit.hasUseDescription >> hit.hold >> nearbyKey >> broken >> expected;
        auto result = DirectAction(hit);
        if (result == Action::TryNearbyKey) result = AfterNearbySearch(nearbyKey, broken);
        checks.Equal(static_cast<int>(result) == expected);
    }
}

int main(int argc, char** argv)
{
    Checks checks;
    const std::array<RayHit, 5> hit{{
        {Surface::Solid, 2.f}, {Surface::Self, .1f}, {Surface::OtherTrigger, .2f},
        {Surface::KeyTrigger, .75f}, {Surface::KeyTrigger, .9f}}};
    checks.Equal(Index(NearestSolid(hit)) == 0);
    checks.Equal(Index(VisibleKey(hit)) == 3);
    const std::array<RayHit, 2> tied{{{Surface::KeyTrigger, 1.f}, {Surface::Solid, 1.f}}};
    checks.Equal(!VisibleKey(tied));
    checks.Equal(DirectAction({true, false, true, true, false}) == Action::InspectBlocked);
    checks.Equal(DirectAction({false, false, false, true, true}) == Action::TryNearbyKey);
    checks.Equal(AfterNearbySearch(true, true) == Action::Key);
    checks.Equal(AfterNearbySearch(false, true) == Action::BrokenDoor);
    if (argc == 2)
    {
        std::ifstream stream(argv[1]);
        int rows = 0;
        char kind = 0;
        while (stream >> kind)
        {
            switch (kind)
            {
            case 'H': HitRow(stream, checks); break;
            case 'V': ViewRow(stream, checks); break;
            case 'D': ChoiceRow(stream, checks); break;
            default: return 2;
            }
            if (!stream) return 2;
            ++rows;
        }
        if (!rows || !stream.eof()) return 2;
        std::cout << rows << " source rays, view samples and interaction choices\n";
    }
    std::cout << checks.count << " checks; " << checks.failed << " failures; max coordinate difference "
              << checks.maximumDelta << '\n';
    return checks.failed ? 1 : 0;
}
