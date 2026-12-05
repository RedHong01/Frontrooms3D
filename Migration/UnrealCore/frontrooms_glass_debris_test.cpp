#include "FrontRoomsGlassDebris.hpp"
#include "FrontRoomsWindow.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

using namespace frontrooms::migration;

namespace {

void Check(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void Near(float actual, float expected, float tolerance, const char* message) {
    Check(std::abs(actual - expected) <= tolerance, message);
}

}  // namespace

int main() {
    try {
        const auto first = PlanGlassShard(4242, 1, 0, .0124763f, .4592055f, 0.f, .445f, .0002635f,
            0.f, 2.5687497f, 1, {.2f, -.1f, 2.99f});
        Near(first.seconds, .05f, 1.e-6f, "author's shatter object stop");
        Check(!first.backward && first.velocity.z > 0.f, "first authored shard releases to the far side");
        Near(first.velocity.Length(), 2.5687497f, 1.e-5f, "the authored shard speed");
        Check(first.velocity.x > 0.f && first.velocity.y > 0.f, "inner sweep and radial spread are both present");

        const auto otherSide = PlanGlassShard(4242, 1, 0, .0124763f, .4592055f, 0.f, .445f, .0002635f,
            124.f, 2.5687497f, -1, {.2f, -.1f, -2.99f});
        Near(otherSide.seconds, .174f, 1.e-6f, "release offset appends after the stop");
        Near(otherSide.velocity.z, -first.velocity.z, 1.e-5f, "opposite-side strike reflects the forward component");
        Near(otherSide.velocity.x, first.velocity.x, 1.e-6f, "opposite-side strike keeps the keyed spread");

        int smallBackward = 0, largeBackward = 0;
        for (unsigned id = 0; id < 150; ++id) {
            smallBackward += PlanGlassShard(4242, id, 2, .1f, .1f, 0.f, 0.f, .001f, 100.f, 2.f, 1, {}).backward;
            largeBackward += PlanGlassShard(4242, id, 2, .1f, .1f, 0.f, 0.f, .009f, 100.f, 2.f, 1, {}).backward;
        }
        Check(smallBackward > 5 * largeBackward && largeBackward > 0, "outer wave sends mostly small shards backward");

        Near(SashDropSeconds(.8f, 0.f), std::sqrt(2.f * .8f / 9.81f), 1.e-6f, "ballistic rail fall");
        Check(SashDropSeconds(.8f, .3f) > SashDropSeconds(.8f, 0.f), "the keeper starts with its authored upward flick");
        Near(SashDropBounce(.05f, .8f), .008f, 1.e-6f, "single capped sill bounce");
        Near(SashDropBounce(.1f, .8f), 0.f, 1.e-6f, "settled sill has no bounce");
        const auto pose = WindowShardRest::Encode(115, {-1.23456f, .00213f, 4.f}, {0.f, -.6f, -.8f, 0.f});
        const auto restoredPosition = pose.Position();
        const auto restoredRotation = pose.Rotation();
        Check(pose.piece == 115 && pose.largest == 2, "largest component follows the Unity record convention");
        Near(restoredPosition[0], -1.2346f, 1.e-6f, "the recorded piece uses a 0.1 mm position quantum");
        Near(restoredPosition[1], .0021f, 1.e-7f, "the record preserves signed window-local coordinates");
        Near(restoredPosition[2], 3.2767f, 1.e-6f, "the record saturates at the source displacement limit");
        Near(restoredRotation[1], .6f, 2.e-5f, "the compact rotation retains a non-dominant axis");
        Near(restoredRotation[2], .8f, 2.e-5f, "the decoded quaternion restores the same orientation");
        const auto zero = WindowShardRest::Encode(0, {}, {}).Rotation();
        Check(zero == std::array<float, 4>{0, 0, 0, 1}, "zero orientation falls back to identity");
        std::cout << "Authored glass launch, sash drop and settled record checks passed\n";
        return EXIT_SUCCESS;
    } catch (const std::exception& Error) {
        std::cerr << Error.what() << '\n';
        return EXIT_FAILURE;
    }
}
