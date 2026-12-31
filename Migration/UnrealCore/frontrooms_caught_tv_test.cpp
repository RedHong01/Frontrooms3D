#include "FrontRoomsCaughtTv.hpp"

#include <cassert>
#include <cmath>
#include <iostream>

using namespace frontrooms::migration::caughtTv;
namespace words = frontrooms::migration::caughtTv::words;
namespace back = frontrooms::migration::caughtTv::back;

namespace {
constexpr float Frame = 1.f / 60.f;
constexpr float Shapes[]{4.f / 3.f, 16.f / 10.f, 16.f / 9.f, 21.f / 9.f, 32.f / 9.f, 9.f / 16.f};
constexpr Set Sets[]{Set::Cart, Set::Station, Set::Office};

bool Near(float a, float b, float within = 1e-4f) { return std::abs(a - b) <= within; }

float Length(Point p) { return std::sqrt(p.x * p.x + p.y * p.y + p.z * p.z); }

void Moves() {
    for (const Set set : Sets) for (const float aspect : Shapes) {
        const Plan plan = PlanFor(set);
        const float from = First(plan, aspect) * Taller(plan, aspect);

        // The first frame is the game's own picture: the glass fills more than the screen in both directions, straight on.
        const Pose first = PoseOf(plan, aspect, FramingAt(plan, aspect, 0.f, false));
        const float distance = Length(first.eye);
        assert(plan.halfH / distance > first.fieldTangent);
        assert(plan.halfW / distance >= first.fieldTangent * aspect || Spare(plan, aspect) > 1.f);
        assert(Near(first.eye.x, 0.f) && Near(first.eye.y, 0.f) && Near(first.turnRight, 0.f) && Near(first.turnUp, 0.f));
        // And the wide picture has everything the glass can show of it.
        assert(WideTangent(plan, aspect, .7f) >= .7f * plan.halfH / distance / first.fieldTangent - 1e-4f);

        // One move: always away from the glass, never a jump, and at rest before a creep nobody notices.
        float before = FramingAt(plan, aspect, 0.f, false).size, quickest = 0.f;
        assert(Near(before, from));
        for (float t = Frame; t < 40.f; t += Frame) {
            const Framing now = FramingAt(plan, aspect, t, false);
            assert(now.size <= before + 1e-6f && now.arc >= 0.f && now.arc <= 1.f);
            quickest = std::max(quickest, std::log(before / now.size) / Frame);
            before = now.size;
        }
        assert(quickest < 1.5f);
        assert(before > plan.last * std::exp(-plan.creep * 10.f) - 1e-4f && before < plan.last);
        // The camera stays in the room: in front of the wall behind the set and off the floor.
        const Pose last = PoseOf(plan, aspect, FramingAt(plan, aspect, 40.f, false));
        assert(last.eye.z > plan.faceZ && plan.tv.y + plan.faceY + last.eye.y > .3f);

        // Reduced motion: the end at once.
        const Framing still = FramingAt(plan, aspect, 0.f, true);
        assert(Near(still.size, plan.last) && Near(still.arc, 1.f));
    }
}

void Tubes() {
    for (const Set set : Sets) {
        const Plan plan = PlanFor(set);
        const Tube first = TubeAt(plan, 0.f, {}, false), last = TubeAt(plan, 60.f, {}, false);
        // Nothing of the tube on the first frame, all of it at the end, and the picture sinks to its rest.
        assert(first.swell == 0.f && first.grey == 0.f && first.falloff == 0.f && first.reflection == 0.f && first.snow == 0.f && first.worn == 0.f);
        assert(first.signal == 1.f && Near(last.signal, plan.signalEnd) && last.swell == 1.f && last.snow == 1.f && last.hum == 1.f);
        // A warning that had already made a tube of the picture is not taken back.
        assert(Near(TubeAt(plan, 0.f, {.6f, true}, false).swell, .6f) && TubeAt(plan, 0.f, {.6f, true}, false).snow == 1.f);
        // The flashing reduced: no snow and no hum at any time.
        for (float t = 0.f; t < 20.f; t += .1f) assert(TubeAt(plan, t, {}, true).snow == 0.f && TubeAt(plan, t, {}, true).hum == 0.f);
        const Lights dark = LightsAt(plan, 16.f / 9.f, First(plan, 16.f / 9.f), 0.f), lit = LightsAt(plan, 16.f / 9.f, plan.last, 1.f);
        assert(dark.lamp > 0.f && dark.lamp < lit.lamp && dark.screen < lit.screen && Near(lit.lamp, .95f * plan.lamp));
    }
    assert(MixOf(0.f, false) == 0.f && MixOf(MixAt + MixSeconds, false) == 1.f && MixOf(StillMixSeconds, true) == 1.f);
}

void Words() {
    for (const int count : {5, 8, 14}) {
        // Down the staircase one after another, each to its place for good.
        for (int index = 0; index < count; ++index) {
            float x = words::DealFrom + 1.f, seen = 0.f;
            for (float t = 0.f; t < 4.f; t += Frame) {
                const words::Card card = words::Dealt(index, count, t, false);
                assert(card.x <= x + 1e-4f && card.seen >= seen - 1e-6f);
                x = card.x;
                seen = card.seen;
                if (index) assert(words::Dealt(index - 1, count, t, false).seen >= card.seen - 1e-6f);
            }
            assert(x == 0.f && seen == 1.f);
            const words::Card gone = words::Undealt({0.f, 1.f}, index, count, 1.f);
            assert(gone.seen == 0.f && Near(gone.x, words::DealFrom));
        }
        // The last one leaves first.
        assert(words::Undealt({0.f, 1.f}, count - 1, count, .1f).seen < words::Undealt({0.f, 1.f}, 0, count, .1f).seen);
        assert(Near(words::Hairline(4, count, 0.f, false), .07f) && Near(words::Hairline(4, count, 9.f, false), .07f));
    }
    assert(words::Dealt(3, 8, words::StillSeconds, true).x == 0.f && words::Dealt(3, 8, words::StillSeconds, true).seen == 1.f);
}

void WayBack() {
    using back::Channel;
    assert(back::ShownAt(0.f, -1.f) == Channel::Catch && back::ShownAt(.2f, -1.f) == Channel::Office && back::ShownAt(1.f, -1.f) == Channel::Sale);
    assert(back::ShownAt(9.f, -1.f) == Channel::Ident && back::ShownAt(9.f, 3.f) == Channel::Room);
    // The ident is a plain cut, and with the flashing reduced every change is.
    assert(back::LookAt(back::OfficeAt + .02f, -1.f, false).change >= 0.f && back::LookAt(back::OfficeAt + .02f, -1.f, true).change < 0.f);
    assert(back::LookAt(back::IdentAt + .02f, -1.f, false).change < 0.f);
    assert(back::LookAt(3.02f, 3.f, false).before == Channel::Ident && back::NumberOf(Channel::Office) == 4 && back::NumberOf(Channel::Room) == 0);
    for (const Set set : Sets) for (const float aspect : Shapes) {
        const Plan plan = PlanFor(set);
        // From wherever the press stopped the camera, back onto the glass, never away from it, and square to it before the end.
        for (const float held : {plan.wordsAt, 9.f, 60.f}) {
            float size = FramingAt(plan, aspect, held, false).size;
            assert(Near(back::FramingAt(plan, aspect, held, 0.f, false).size, size, 1e-3f));
            for (float push = 0.f; push <= 1.f; push += .01f) {
                const Framing now = back::FramingAt(plan, aspect, held, push, false);
                assert(now.size >= size - 1e-4f);
                size = now.size;
            }
            const Framing end = back::FramingAt(plan, aspect, held, 1.f, false);
            assert(Near(end.size, First(plan, aspect) * Taller(plan, aspect), 1e-3f) && Near(back::FramingAt(plan, aspect, held, .9f, false).arc, 0.f));
        }
        // The last picture is the game's own: flat, clean and in colour, whatever came before.
        const Tube last = back::TubeAt(plan, 9.f, 1.f, back::LookAt(9.f, 3.f, false), false);
        assert(last.swell == 0.f && last.grey == 0.f && last.falloff == 0.f && last.reflection == 0.f && last.snow == 0.f && last.hum == 0.f && last.worn == 0.f);
        assert(last.colour == 1.f && last.signal == 1.f);
    }
}
}

int main() {
    Moves();
    Tubes();
    Words();
    WayBack();
    std::cout << "caught tv ok\n";
}
