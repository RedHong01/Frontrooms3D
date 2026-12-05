#include "FrontRoomsTouchHud.hpp"

#include <fstream>
#include <iostream>

using namespace frontrooms::migration::touchHud;

namespace
{
    struct Checks
    {
        std::size_t sprites = 0, pixels = 0, texelsDifferent = 0, styles = 0, controls = 0, failures = 0;
        int maxByteDelta = 0;
        float maxFloatDelta = 0.f;

        void Check(bool equal)
        {
            ++controls;
            if (equal) return;
            ++failures;
            if (failures <= 8) std::cerr << "HUD check " << controls << " differed\n";
        }

        void Float(float actual, float reference)
        {
            const float error = std::abs(actual - reference);
            maxFloatDelta = std::max(maxFloatDelta, error);
            Check(error <= .00015f);
        }
    };

    template<class T>
    T Read(std::istream& stream)
    {
        T value{};
        stream.read(reinterpret_cast<char*>(&value), sizeof(T));
        return value;
    }

    bool CompareSprite(std::istream& stream, bool arc, Checks& result)
    {
        using U8 = std::uint8_t;
        const float diameter = Read<float>(stream), stroke = Read<float>(stream), density = Read<float>(stream);
        Sprite sprite;
        if (arc)
        {
            const float half = Read<float>(stream), dash = Read<float>(stream), gap = Read<float>(stream);
            sprite = Arc(diameter, stroke, half, dash, gap, density);
        }
        else sprite = Ring(diameter, stroke, density);

        const int width = Read<int>(stream), height = Read<int>(stream);
        if (!stream || width <= 0 || height <= 0 || width > 1024 || height > 1024) return false;
        result.Check(sprite.width == width && sprite.height == height);
        result.Float(sprite.origin.x, Read<float>(stream));
        result.Float(sprite.origin.y, Read<float>(stream));
        std::vector<U8> expected(static_cast<std::size_t>(width * height));
        stream.read(reinterpret_cast<char*>(expected.data()), static_cast<std::streamsize>(expected.size()));
        if (!stream) return false;
        ++result.sprites;
        result.pixels += expected.size();
        if (sprite.alpha.size() != expected.size()) return false;
        for (std::size_t i = 0; i < expected.size(); ++i)
        {
            const int delta = std::abs(static_cast<int>(sprite.alpha[i]) - static_cast<int>(expected[i]));
            result.maxByteDelta = std::max(result.maxByteDelta, delta);
            if (delta) ++result.texelsDifferent;
            if (delta > 1)
            {
                ++result.failures;
                if (result.failures <= 8) std::cerr << "Sprite " << result.sprites << " texel " << i << " differs by " << delta << '\n';
            }
        }
        return true;
    }

    void CompareStyle(std::istream& stream, Checks& result)
    {
        const float active = Read<float>(stream), run = Read<float>(stream), reach = Read<float>(stream);
        const float slow = Read<float>(stream), winded = Read<float>(stream), opacity = Read<float>(stream);
        const bool runLine = Read<std::uint8_t>(stream) != 0;
        const auto actual = StickColors(active, run, reach, slow, winded, opacity, runLine);
        for (Color c : {actual.base, actual.rim, actual.slowDashed, actual.slowLit, actual.runDashed, actual.runLit, actual.thumb})
        {
            result.Float(c.red, Read<float>(stream));
            result.Float(c.green, Read<float>(stream));
            result.Float(c.blue, Read<float>(stream));
            result.Float(c.alpha, Read<float>(stream));
        }
        ++result.styles;
    }

    void CheckMotion(Checks& checks)
    {
        Motion motion;
        StateInput input;
        auto home = motion.Step(input);
        checks.Float(home.ghostAlpha, 1.f);
        checks.Float(home.liveAlpha, 0.f);
        checks.Float(home.ghostStyle.base.alpha, .18f);
        input.now = 1.f;
        input.touched = true;
        input.origin = {162.f, 122.f};
        input.thumb = {172.f, 140.f};
        input.slow = true;
        motion.Step(input);
        input.now = 1.15f;
        auto slow = motion.Step(input);
        checks.Float(slow.liveAlpha, 1.f);
        checks.Float(slow.ghostAlpha, 0.f);
        checks.Float(slow.liveOrigin.x, 162.f);
        checks.Float(slow.thumbOffset.y, 18.f);
        checks.Float(slow.liveStyle.slowLit.alpha, .6f);

        input.now = 2.f;
        input.running = true;
        input.slow = false;
        input.useVisible = true;
        input.useHeld = true;
        input.useHold = true;
        input.holdProgress = .9f;
        input.useRefused = true;
        input.delta = .03f;
        motion.Step(input);
        input.now = 2.2f;
        auto run = motion.Step(input);
        checks.Float(run.useAlpha, 1.f);
        checks.Float(run.holdProgress, .9f);
        checks.Float(run.holdTrack.alpha, .3f);
        checks.Float(run.usePressed.alpha, 0.f);
        checks.Float(run.useStyle.rim.alpha, 1.f);
        checks.Float(run.liveStyle.runLit.alpha, 1.f);
        checks.Float(run.liveStyle.thumb.green, Accent.green);

        input.now = 3.f;
        input.touched = false;
        input.running = false;
        input.winded = true;
        input.runWithStick = false;
        input.runPressed = true;
        input.useHeld = false;
        input.useVisible = false;
        motion.Step(input);
        input.now = 3.3f;
        auto rest = motion.Step(input);
        checks.Float(rest.runScale, .92f);
        checks.Float(rest.runStyle.label.red, Muted.red);
        checks.Float(rest.ghostAlpha, 1.f);
        checks.Float(rest.liveAlpha, 0.f);
        checks.Float(rest.thumbOffset.x, 0.f);

        input.reduced = true;
        auto reduced = motion.Step(input);
        checks.Float(reduced.runScale, 1.f);
        checks.Float(reduced.useScale, 1.f);
        checks.Float(reduced.liveScale, 1.f);
    }
}

int main(int argc, char** argv)
{
    Checks result;
    CheckMotion(result);
    if (argc == 2)
    {
        std::ifstream stream(argv[1], std::ios::binary);
        char type = 0;
        while (stream.get(type))
        {
            if (type == 'R' || type == 'A')
            {
                if (!CompareSprite(stream, type == 'A', result)) return 2;
            }
            else if (type == 'S') CompareStyle(stream, result);
            else if (type == 'E')
            {
                const auto ease = static_cast<Ease>(Read<std::uint8_t>(stream));
                const float time = Read<float>(stream);
                result.Float(Curve(ease, time), Read<float>(stream));
            }
            else return 2;
            if (!stream) return 2;
        }
        if (!stream.eof() || result.sprites == 0 || result.styles == 0) return 2;
    }
    std::cout << result.sprites << " sprites; " << result.pixels << " alpha texels; " << result.texelsDifferent
              << " differing texels; max byte difference " << result.maxByteDelta << '\n'
              << result.styles << " palettes; " << result.controls << " scalar/animation checks; "
              << result.failures << " failures; max float difference " << result.maxFloatDelta << '\n';
    return result.failures ? 1 : 0;
}
