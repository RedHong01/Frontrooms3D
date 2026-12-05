#include "FrontRoomsTouchGameplay.hpp"

#include <fstream>
#include <iostream>
#include <vector>

using frontrooms::migration::PlayerGait;
using namespace frontrooms::migration::touchGameplay;

namespace
{
    struct Comparison
    {
        std::size_t checks = 0, failures = 0;
        float maxError = 0.f;

        void Near(float actual, float expected)
        {
            ++checks;
            const float error = std::abs(actual - expected);
            maxError = std::max(maxError, error);
            if (error <= .00015f) return;
            ++failures;
            if (failures <= 8) std::cerr << "check " << checks << ": have " << actual << ", want " << expected << '\n';
        }

        void Near(Point actual, Point expected)
        {
            Near(actual.x, expected.x);
            Near(actual.y, expected.y);
        }
    };

    Point ReadPoint(std::istream& input)
    {
        Point value;
        input >> value.x >> value.y;
        return value;
    }

    Rect ReadRect(std::istream& input)
    {
        Rect value;
        input >> value.left >> value.bottom >> value.right >> value.top;
        return value;
    }

    float ReadNumber(std::istream& input)
    {
        float value = 0.f;
        input >> value;
        return value;
    }

    void CompareLayout(std::istream& input, Comparison& compare)
    {
        const Point frame = ReadPoint(input);
        const Rect safe = ReadRect(input);
        const float scale = ReadNumber(input);
        const float edge = ReadNumber(input);
        const Rect glass = ReadRect(input);
        std::array<float, 4> corners;
        for (float& radius : corners) input >> radius;
        std::vector<Rect> cutouts;
        int count = 0;
        input >> count;
        for (int i = 0; i < count; ++i) cutouts.push_back(ReadRect(input));
        const Point touch = ReadPoint(input);
        const Layout layout({frame, safe, corners, cutouts}, scale, edge, glass);
        compare.Near(layout.StickRest(), ReadPoint(input));
        compare.Near(layout.RunCentre(), ReadPoint(input));
        compare.Near(layout.UseCentre(), ReadPoint(input));
        compare.Near(layout.InspectBackCentre(), ReadPoint(input));
        compare.Near(layout.PauseCentre(), ReadPoint(input));
        compare.Near(layout.FloatingOrigin(touch), ReadPoint(input));
        compare.Near(layout.TopBandBottom(), ReadNumber(input));
        compare.Near(layout.InMoveZone(touch), ReadNumber(input));
        compare.Near(layout.InLookZone(touch), ReadNumber(input));
        compare.Near(layout.MeetsRaisedGlass(layout.UseCentre(), layout.UseHitRadius()), ReadNumber(input));
    }

    void CompareStick(std::istream& input, Stick& stick, Comparison& compare)
    {
        std::int64_t frame = 0;
        char action = 0;
        bool floating = false, inspect = false, phone = false, winded = false, runByStick = false;
        float scale = 1.f;
        input >> frame >> action >> floating >> inspect >> phone >> winded >> runByStick >> scale;
        const Point point = ReadPoint(input);
        const Layout layout({{874.f, 402.f}, {62.f, 21.f, 812.f, 402.f}}, scale);
        if (frame == 0) stick = Stick{};
        stick.SetWinded(winded);
        stick.SetRunByStick(runByStick);
        switch (action)
        {
        case 'B': stick.Begin(layout, point, floating, inspect); break;
        case 'M': stick.Move(point); break;
        case 'E': stick.End(); break;
        case 'R': stick.RunButtonReleased(frame, phone); break;
        case 'C': stick.Cancel(); break;
        default: break;
        }
        const StickFrame actual = stick.Update(layout, frame, phone, floating, inspect);
        compare.Near(actual.move, ReadPoint(input));
        compare.Near(actual.thumb, ReadPoint(input));
        compare.Near(static_cast<float>(actual.gait), ReadNumber(input));
        compare.Near(actual.runReach, ReadNumber(input));
        compare.Near(actual.sprintHeld, ReadNumber(input));
        compare.Near(actual.shotBack, ReadNumber(input));
        compare.Near(actual.windedRunPress, ReadNumber(input));
    }

    void TestUseAndLook(Comparison& compare)
    {
        UseHold use;
        compare.Near(use.Begin({100.f, 100.f}, false), false);
        compare.Near(use.Begin({100.f, 100.f}, true), true);
        compare.Near(use.Begin({130.f, 100.f}, true), false);
        compare.Near(use.Move({112.f, 100.f}, 150.f, false), {});
        compare.Near(use.Move({113.f, 101.f}, 150.f, false), {});
        compare.Near(use.Move({116.f, 103.f}, 150.f, true), {.9f, -.6f});
        compare.Near(use.PromptChanged(true), false);
        compare.Near(use.IsHeld(), true);
        compare.Near(use.PromptChanged(false), true);
        compare.Near(use.IsHeld(), false);
        compare.Near(use.End(), false);
        compare.Near(IsLookTap({10.f, 10.f}, {18.f, 10.f}, .22f, false, false), true);
        compare.Near(IsLookTap({10.f, 10.f}, {18.f, 11.f}, .22f, false, false), false);
        compare.Near(IsLookTap({10.f, 10.f}, {18.f, 10.f}, .221f, false, false), false);
        compare.Near(IsLookTap({10.f, 10.f}, {18.f, 10.f}, .20f, true, false), false);
        compare.Near(IsLookTap({10.f, 10.f}, {18.f, 10.f}, .20f, false, true), false);
    }
}

int main(int argc, char** argv)
{
    Comparison compare;
    TestUseAndLook(compare);
    if (argc == 2)
    {
        std::ifstream input(argv[1]);
        Stick stick;
        char kind = 0;
        std::size_t rows = 0;
        while (input >> kind)
        {
            switch (kind)
            {
            case 'L': CompareLayout(input, compare); break;
            case 'S': CompareStick(input, stick, compare); break;
            default: return 2;
            }
            if (!input) return 2;
            ++rows;
        }
        if (!rows || !input.eof()) return 2;
        std::cout << rows << " source layout and stick rows\n";
    }
    std::cout << compare.checks << " checks; " << compare.failures << " failures; maximum absolute difference "
              << compare.maxError << '\n';
    return compare.failures ? 1 : 0;
}
