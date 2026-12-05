#include "FrontRoomsPrintTiming.hpp"

#include <bit>
#include <cassert>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <limits>
#include <string_view>

namespace Timing = frontrooms::migration::print_timing;

static void FloatBits(float value)
{
    std::cout << std::hex << std::setfill('0') << std::setw(8) << std::bit_cast<std::uint32_t>(value) << std::dec;
}

static void DoubleBits(double value)
{
    std::cout << std::hex << std::setfill('0') << std::setw(16) << std::bit_cast<std::uint64_t>(value) << std::dec;
}

static void VectorBits(const std::array<float, 4>& value)
{
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (i != 0) std::cout << ':';
        FloatBits(value[i]);
    }
}

int main()
{
    using Timing::HoldReason;
    using Timing::HunterState;
    Timing::Driver driver;
    bool reduce = false;
    const auto emit = [&](std::string_view label) {
        std::cout << label << ' ';
        DoubleBits(driver.State().frame);
        std::cout << ' ';
        DoubleBits(driver.Gate().ResumeIn());
        std::cout << ' ';
        DoubleBits(driver.Jumps().HoldLeft());
        std::cout << ' ' << driver.Gate().Held() << ' ' << driver.Gate().AtK00() << ' '
                  << driver.Gate().FullyLive() << ' ' << driver.Frozen() << ' ';
        VectorBits(driver.Output().printClock);
        std::cout << ' ';
        VectorBits(driver.Output().printWarp);
        std::cout << '\n';
    };
    const auto tick = [&](std::string_view label,float seconds) {
        driver.Tick(seconds,reduce);
        emit(label);
    };
    const auto live = [&] { return driver.Output().printClock[3]; };

    driver.Bind(8); emit("bind");
    const auto firstHold = driver.Jumps().HoldLeft();
    tick("titleNeverJumps",250.f);
    assert(driver.State().frame == 0.0 && driver.Jumps().HoldLeft() == firstHold);
    driver.StartRun(true); tick("runStart",0.f);
    tick("autoHold",43.f);
    tick("autoTimerCross",60.f);
    assert(driver.State().frame == 0.0);
    tick("autoBlendMid",.60f);
    assert(driver.State().frame == .5);
    driver.WarnStage(2); tick("warnFade",.25f);
    driver.SetHunterState(HunterState::Chase); driver.SetHold(HoldReason::Cue,true);
    driver.WarnStage(0); tick("chaseKeepsHold",.40f);
    driver.SetHunterState(HunterState::BreakDoor); tick("breakInChaseKeepsHold",.60f);
    assert(driver.Gate().Held() && driver.Gate().AtK00() && driver.State().frame == 0.0 && live() == 0.f);
    driver.SetHunterState(HunterState::Other); tick("cueKeepsHold",.25f);
    driver.SetHold(HoldReason::Cue,false); tick("allClearQuiet",0.f);
    const auto firstQuiet = driver.Gate().ResumeIn();
    assert(firstQuiet > 3.0 && firstQuiet < 6.5);
    driver.SetPaused(true); tick("pauseHoldsQuiet",10.f);
    assert(driver.Gate().ResumeIn() == firstQuiet);
    driver.SetPaused(false); tick("quietBeforeNewWarn",1.4f);
    driver.WarnStage(1); tick("warnCancelsQuiet",.12f);
    assert(driver.Gate().ResumeIn() == -1.0);
    driver.WarnStage(0); tick("nextQuietDraw",0.f);
    assert(driver.Gate().ResumeIn() != firstQuiet);
    tick("quietAlmostOver",5.1f);
    tick("quietExpiryUsesWholeFrame",.5f);
    assert(!driver.Gate().Held() && live() > .37f && live() < .38f);
    tick("liveAfterQuiet",2.0f);
    driver.SetHunterState(HunterState::BreakDoor); tick("huntBreakDoesNotHold",.2f);
    assert(!driver.Gate().Held());

    driver.CutTo(7); driver.JumpNext(reduce); tick("adjacentWrapSlice",.5f);
    assert(driver.State().frame > 7.0 && driver.State().frame < 8.0);
    tick("adjacentWrapFinishes",.71f);
    assert(driver.State().frame == 0.0);
    driver.CutTo(-1); tick("negativeCutWraps",0.f);
    assert(driver.State().frame == 7.0);
    driver.SetPaused(true);
    reduce = true; tick("reduceStartsUnderPause",.4f);
    tick("reduceSettlesWhilePaused",1.0f);
    assert(driver.Gate().AtK00() && driver.State().frame == 0.0 && driver.Output().printWarp[3] == 0.f);
    reduce = false; tick("reduceClearsQuietPaused",3.0f);
    assert(driver.Gate().Held() && driver.Gate().ResumeIn() > 3.0);
    driver.SetPaused(false); tick("reduceWaitThenResumes",7.0f);

    driver.JumpNext(reduce); tick("manualHalf",.4f);
    driver.WarnStage(1); tick("caughtBeforeFade",.3f);
    const auto beforeCaught = driver.Output().printClock;
    const auto warpBeforeCaught = driver.Output().printWarp;
    driver.Catch(); tick("caughtStopsFade",5.0f);
    assert(driver.Output().printClock == beforeCaught && driver.Output().printWarp == warpBeforeCaught);
    driver.StartRun(true); tick("freshRunResumesHeldRamp",.3f);
    assert(!driver.Frozen() && driver.State().frame == 0.0);
    tick("freshRunK00",1.0f);
    driver.EndRun(); tick("runEndStaticTitle",180.0f);
    driver.Bind(0); emit("bindNone"); tick("nullNeverTicks",100.0f);
    assert(live() == 0.f);
    driver.Bind(1); emit("bindSingle");
    driver.StartRun(true); tick("singleNeverJumps",120.0f);
    assert(driver.State().frame == 0.0 && driver.State().count == 1);

    Timing::HoldGate explicitGate({6.5f,3.f},std::numeric_limits<std::int32_t>::min());
    explicitGate.SetHold("test",true);
    const float held = explicitGate.Tick(.005,.0f);
    explicitGate.SetHold("test",false);
    const float quiet = explicitGate.Tick(6.498,.0f);
    const float allClear = explicitGate.Tick(.003,.0f);
    assert(held > 0.f && quiet == 0.f && allClear > 0.f);
    std::cout << "directGate ";
    FloatBits(held); std::cout << ' ';
    FloatBits(quiet); std::cout << ' ';
    FloatBits(allClear); std::cout << '\n';
}
