#include "FrontRoomsTitleStream.hpp"

#include <cassert>
#include <cmath>

using frontrooms::migration::TitleStream;

int main() {
    TitleStream cold;
    const auto first = cold.BeginPlay();
    assert(first && first->terminal == 0 && first->doorLine == 6 && first->rearLine == -6 && first->playerPosition == 0);
    assert(!cold.BeginPlay());

    TitleStream moving;
    for (int frame = 0; frame < 160; ++frame) moving.Tick(.016f);
    const auto location = moving.Camera();
    const auto doorAlreadyMoving = moving.BeginPlay();
    assert(doorAlreadyMoving && doorAlreadyMoving->terminal == 1 && doorAlreadyMoving->doorLine == 18);
    assert(doorAlreadyMoving->playerPosition == location);
    for (int frame = 0; frame < 60; ++frame) moving.Tick(.016f);
    assert(moving.Camera() == location && moving.LogoOpacity() == 0);

    TitleStream longTitle;
    for (int frame = 0; frame < 12000; ++frame) longTitle.Tick(1.0f / 60.0f);
    assert(longTitle.CurrentRoom() > 10 && longTitle.Recycles() > 8);
    assert(longTitle.RebaseShift() == TitleStream::RebaseDistance);
    assert(std::abs(longTitle.Camera() + longTitle.RebaseShift() - 200 * TitleStream::Speed) < 0.03f);
    using namespace frontrooms::migration;
    TitleStream tour;
    TitleProgrammeOptions options;
    tour.ConfigureProgramme(options, 0x1fbf, 2554);
    bool sawSeam = false, sawTail = false;
    for (int frame = 0; frame < 4200; ++frame) {
        tour.Tick(1.f / 60.f);
        for (const auto& room : tour.Rooms()) {
            sawSeam |= room.family == TitleFamily::Run && room.seam && room.doorProgress == 0.f;
            sawTail |= room.family == TitleFamily::RunTail && room.connected && !room.rearSealed;
        }
    }
    assert(sawSeam && sawTail && tour.CurrentRoom() >= 6);

    const auto afterRebase = longTitle.BeginPlay();
    assert(afterRebase && std::fmod(afterRebase->doorLine, 3.0f) == 0 && afterRebase->doorLine > longTitle.Camera());
}
