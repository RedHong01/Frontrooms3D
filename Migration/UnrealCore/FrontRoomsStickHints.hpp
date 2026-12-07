#pragma once

#include "FrontRoomsPhoneTouch.hpp"
#include "FrontRoomsTouchHud.hpp"

#include <array>

namespace frontrooms::migration::stick_hints
{
    using phoneTouch::Point;
    using phoneTouch::Rect;
    using touchHud::Ease;
    using touchHud::Tween;

    enum class Word { None, Slow, Preview, Run, Winded };
    enum class Place { Hidden, Above, Below };
    using Places = std::array<Place, 5>;
    using Widths = std::array<float, 5>;

    constexpr float SlowDwell = .25f, SlowGrace = .20f, CreepSeconds = 1.5f, PreviewSeconds = 4.f;
    constexpr float SlotIn = .14f, SlotOut = .10f, CapHalf = 17.f * .714f * .5f;
    constexpr float MinCreepCmPerSecond = 50.f;

    constexpr std::size_t Index(Word word) { return static_cast<std::size_t>(word); }

    struct Flags
    {
        bool slow = false, run = false;
        constexpr bool operator==(const Flags&) const = default;
    };

    class Learning
    {
    public:
        explicit constexpr Learning(Flags flags = {}) : Learned(flags) {}
        constexpr Flags GetFlags() const { return Learned; }
        constexpr bool Enabled(bool stickRun) const { return !Learned.slow || (stickRun && !Learned.run); }

        constexpr void SetEnabled(bool enabled)
        {
            Learned = {!enabled, !enabled};
            if (enabled) PreviewShown = 0.f;
        }

    private:
        friend class State;
        Flags Learned;
        float PreviewShown = 0.f;
    };

    struct Geometry
    {
        Rect safe;
        std::span<const Rect> keepOut;
        Point runCentre;
        float runHitRadius = 0.f, scale = 1.f;
        bool runWithStick = true;
    };

    inline bool Clear(const Geometry& geometry, Rect rect)
    {
        const auto safe = geometry.safe;
        if (rect.left < safe.left || rect.right > safe.right || rect.bottom < safe.bottom || rect.top > safe.top)
            return false;
        for (const auto& block : geometry.keepOut)
        {
            if (block.right > rect.left && block.left < rect.right && block.top > rect.bottom && block.bottom < rect.top)
                return false;
        }
        if (geometry.runWithStick) return true;
        const auto run = geometry.runCentre;
        const float dx = std::clamp(run.x, rect.left, rect.right) - run.x;
        const float dy = std::clamp(run.y, rect.bottom, rect.top) - run.y;
        return dx * dx + dy * dy >= geometry.runHitRadius * geometry.runHitRadius;
    }

    inline Places Decide(const Geometry& geometry, Point origin, const Widths& widths)
    {
        constexpr float RunArcSine = .93969262f, RunArcCosine = .34202014f; // The authored 70-degree half-angle.
        const std::array<Rect, 5> reaches{{{}, {-38.f, -38.f, 38.f, 38.f},
            {-88.f * RunArcSine, 60.f * RunArcCosine, 88.f * RunArcSine, 88.f},
            {-88.f, 0.f, 88.f, 88.f}, {-60.f, -60.f, 60.f, 60.f}}};

        Places out{};
        const float s = geometry.scale;
        const float lift = 33.f * s + 14.f;
        for (const Word word : {Word::Slow, Word::Preview, Word::Run, Word::Winded})
        {
            if (!geometry.runWithStick && (word == Word::Run || word == Word::Preview)) continue;
            const auto i = Index(word);
            if (!(widths[i] > 0.f)) continue;
            const auto reach = reaches[i];
            const float hx = widths[i] * .5f + s, hy = CapHalf + s;
            const Rect above{origin.x + reach.left * s - hx, origin.y + lift + reach.bottom * s - hy,
                origin.x + reach.right * s + hx, origin.y + lift + reach.top * s + hy};
            const float top = origin.y - 60.f * s - 14.f + s;
            const Rect below{origin.x - hx, top - 2.f * hy, origin.x + hx, top};
            out[i] = Clear(geometry, above) ? Place::Above : Clear(geometry, below) ? Place::Below : Place::Hidden;
        }
        return out;
    }

    struct Input
    {
        Places places{};
        Point thumb;
        float now = 0.f, delta = 0.f, scale = 1.f, runReach = 0.f;
        bool touched = false, running = false, winded = false, slow = false, reduced = false;
        bool runWithStick = true, phoneRaised = false, creepCounts = false, relayReleased = false;
    };

    struct Output
    {
        Word word = Word::None;
        Place place = Place::Hidden;
        Point offset;
        float alpha = 0.f;
        bool leaving = false;
    };

    class State
    {
    public:
        bool NeedsPlacement(bool touched) const { return touched && !WasTouched; }

        Output Step(const Input& input, Learning& learning)
        {
            const float dt = std::max(0.f, input.delta);
            if (NeedsPlacement(input.touched))
            {
                SlotPlaces = input.places;
                TeachSlow = !learning.Learned.slow;
                TeachRun = input.runWithStick && !learning.Learned.run;
            }
            WasTouched = input.touched;
            if (input.running && !WasRunning && input.touched && input.runWithStick)
                learning.Learned.run = true;
            WasRunning = input.running;

            if (input.touched && input.slow && !input.phoneRaised)
            {
                SlowOutFor = 0.f;
                SlowFor += dt;
                if (SlowFor >= SlowDwell) SlowDwelled = true;
            }
            else
            {
                SlowFor = 0.f;
                SlowOutFor += dt;
                if (SlowOutFor >= SlowGrace) SlowDwelled = false;
            }

            const auto Duration = [&input](float seconds)
            {
                return input.reduced ? std::min(seconds, .12f) * .9f : seconds;
            };
            const auto Show = [&]
            {
                Alpha.StartFrom(input.now, 0.f, 1.f, Duration(SlotIn), Ease::CubicOut);
            };

            Word want = Word::None;
            if (input.touched)
            {
                if (input.winded) want = Word::Winded;
                else if (input.running && input.runWithStick) want = Word::Run;
                else if (TeachRun && !input.running && input.runReach > 0.f) want = Word::Preview;
                else if (TeachSlow && SlowDwelled) want = Word::Slow;
                if (SlotPlaces[Index(want)] == Place::Hidden) want = Word::None;
            }

            if (want != Shown)
            {
                if (Shown == Word::Preview && want == Word::Run && !Leaving) Shown = Word::Run;
                else if (want > Shown)
                {
                    Shown = want;
                    Leaving = false;
                    Show();
                }
                else
                {
                    if (!Leaving)
                    {
                        Leaving = true;
                        Frozen = PreviousOffset;
                        Alpha.Retarget(input.now, 0.f, Duration(SlotOut), Ease::CubicIn);
                    }
                    if (Alpha.At(input.now) <= .001f)
                    {
                        Leaving = false;
                        Shown = want;
                        if (want != Word::None) Show();
                    }
                }
            }
            else if (Leaving && want != Word::None)
            {
                Leaving = false;
                Alpha.Retarget(input.now, 1.f, Duration(SlotIn), Ease::CubicOut);
            }

            const float alpha = Alpha.At(input.now);
            const Place place = SlotPlaces[Index(Shown)];
            if (Leaving) PreviousOffset = Frozen;
            else if (place == Place::Below) PreviousOffset = {0.f, -60.f * input.scale - 14.f - CapHalf};
            else PreviousOffset = {input.thumb.x, input.thumb.y + 33.f * input.scale + 14.f -
                (input.reduced ? 0.f : 6.f * (1.f - alpha))};

            const bool counts = Shown == Word::Slow && !Leaving && alpha > .5f && input.relayReleased &&
                input.creepCounts && !input.phoneRaised;
            CreepFor = counts ? CreepFor + dt : 0.f;
            if (CreepFor >= CreepSeconds) learning.Learned.slow = true;
            if (Shown == Word::Preview && !Leaving) learning.PreviewShown += dt;
            if (learning.PreviewShown >= PreviewSeconds) learning.Learned.run = true;

            return {Shown, place, PreviousOffset, Shown == Word::None ? 0.f : alpha, Leaving};
        }

    private:
        Places SlotPlaces{};
        Tween Alpha;
        Word Shown = Word::None;
        Point PreviousOffset, Frozen;
        float SlowFor = 0.f, SlowOutFor = 0.f, CreepFor = 0.f;
        bool WasTouched = false, WasRunning = false, TeachSlow = false, TeachRun = false, SlowDwelled = false, Leaving = false;
    };
}
