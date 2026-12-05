#include "FrontRoomsExitChainFall.hpp"

#include <array>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace Chain = frontrooms::migration::exitChain;

int main()
{
    // The original C# solver, stepped with the source's ten-degree EXIT crack, produces
    // these contacts and positions at all three rates. Its baked final pose is exact.
    constexpr std::array expected{
        Chain::FallContact{Chain::FallCue::RunFromBar, {.115822f, 1.031597f, .798580f}, .950833f},
        Chain::FallContact{Chain::FallCue::HaulThroughStaple, {.117650f, 1.f, 1.14f}, 1.255003f},
        Chain::FallContact{Chain::FallCue::PadlockTap, {.101020f, .698187f, 1.233151f}, 1.267503f},
        Chain::FallContact{Chain::FallCue::PadlockKnock, {.117650f, 1.f, 1.14f}, 1.655009f},
        Chain::FallContact{Chain::FallCue::ChainSway, {.117650f, 1.f, 1.14f}, 1.655009f},
        Chain::FallContact{Chain::FallCue::ChainFloor, {.092005f, .0175f, 1.481092f}, 1.663342f}
    };
    for (const int fps : {30, 60, 144})
    {
        Chain::Fall fall;
        Chain::FallPicture pose;
        std::vector<Chain::FallContact> contacts;
        for (int frame = 1; frame < fps * 9 && !fall.Done(); ++frame)
        {
            const float now = Chain::Fall::Slip + frame / static_cast<float>(fps);
            const auto leaf = now >= 1.f ? Chain::AngleAxis(-10.f, Chain::Up) : Chain::Rotation{};
            fall.Advance(now, {{}, leaf});
            contacts.insert(contacts.end(), fall.Contacts().begin(), fall.Contacts().end());
            fall.ClearContacts();
        }
        assert(fall.Done() && fall.Jammed() && fall.StapleSigma() == 1.f);
        assert(std::abs(fall.JamClock() - (fps == 144 ? 1.659167f : 1.663333f)) < 1.e-5f);
        assert(std::abs(fall.EndClock() - (fps == 144 ? 3.888333f : 3.896667f)) < 1.e-5f);
        assert(contacts.size() == expected.size());
        for (std::size_t i = 0; i < contacts.size(); ++i)
        {
            assert(contacts[i].cue == expected[i].cue);
            assert(Chain::Length(contacts[i].point - expected[i].point) < .0001f);
            assert(std::abs(contacts[i].clock - expected[i].clock) < .0001f);
        }
        fall.Sample(pose);
        assert(pose.nodes.size() == Chain::RestNodes.size());
        for (std::size_t i = 0; i < pose.nodes.size(); ++i)
            assert(Chain::Length(pose.nodes[i] - Chain::RestNodes[i]) == 0.f);
        assert(Chain::Length(pose.padlock.position - Chain::ReleasedBody().position) == 0.f);
    }
    std::puts("EXIT chain matches six ordered source contacts and the authored rest at 30/60/144 Hz.");
}
