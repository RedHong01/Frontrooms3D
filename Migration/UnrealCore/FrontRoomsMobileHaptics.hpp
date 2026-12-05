#pragma once

#include <algorithm>
#include <array>
#include <initializer_list>
#include <vector>

namespace frontrooms::migration::mobile_haptics
{
    enum class Channel { Gameplay, Controls };
    enum class Style { Selection, Light, Medium, Heavy, Rigid, Soft };
    enum class Moment
    {
        Use, PhoneCommit, Run, Winded, Confirm, DoorLatch, Inspect, DoorRattle, BrokenDoor,
        GlassBeat, GlassCrack, GlassShatter, SashPry, DoorBarge, DoorSlam, LockOn, Caught
    };

    struct Beat
    {
        float delay;
        Style style;
        float intensity;
    };

    struct Settings
    {
        bool handheld = false;
        bool gameplay = true;
        bool controls = true;
    };

    class Queue
    {
    public:
        template <class Output>
        void MomentAt(Moment moment, float now, Settings settings, Output&& output, float value = 0.f)
        {
            if (!settings.handheld) return;
            using enum Style;
            using enum Channel;
            switch (moment)
            {
            case Moment::Use: Play(Controls, Rigid, .55f, now, settings, output); break;
            case Moment::PhoneCommit: Play(Controls, Light, .5f, now, settings, output); break;
            case Moment::Run: Play(Controls, Rigid, .8f, now, settings, output); break;
            case Moment::Winded: Pattern(Controls, now, {{0.f, Soft, .5f}, {.12f, Soft, .35f}}); break;
            case Moment::Confirm: Play(Controls, Selection, 1.f, now, settings, output); break;
            case Moment::DoorLatch: Play(Gameplay, Light, .5f, now, settings, output); break;
            case Moment::Inspect: Play(Gameplay, Light, .45f, now, settings, output); break;
            case Moment::DoorRattle: Pattern(Gameplay, now, {{.05f, Rigid, .8f}, {.16f, Rigid, .8f}}); break;
            case Moment::BrokenDoor: Pattern(Gameplay, now, {{.09f, Soft, .6f}}); break;
            case Moment::GlassBeat:
                Play(Gameplay, Light, .2f + (.6f - .2f) * std::clamp(value, 0.f, 1.f), now, settings, output); break;
            case Moment::GlassCrack: Play(Gameplay, Medium, value >= 2.f ? .8f : .7f, now, settings, output); break;
            case Moment::GlassShatter: Play(Gameplay, Heavy, 1.f, now, settings, output); break;
            case Moment::SashPry: Play(Gameplay, Medium, .6f, now, settings, output); break;
            case Moment::DoorBarge: Play(Gameplay, Medium, .75f, now, settings, output); break;
            case Moment::DoorSlam: Play(Gameplay, Heavy, .8f, now, settings, output); break;
            case Moment::LockOn: Pattern(Gameplay, now, {{0.f, Medium, .75f}, {.15f, Medium, .75f}}); break;
            case Moment::Caught:
                Pattern(Gameplay, now, {{0.f, Heavy, 1.f}, {.18f, Medium, .65f}, {.4f, Soft, .4f}, {.65f, Soft, .2f}}); break;
            }
        }

        template <class Output>
        void Tick(float now, Settings settings, Output&& output)
        {
            // If a frame arrives late, Unity processes the latest queued beat first.
            for (auto count = queued_.size(); count > 0; --count)
            {
                const auto item = queued_[count - 1];
                if (item.time > now) continue;
                queued_.erase(queued_.begin() + static_cast<std::ptrdiff_t>(count - 1));
                Play(item.channel, item.beat.style, item.beat.intensity, now, settings, output);
            }
        }

        void Reset()
        {
            previous_ = {-10.f, -10.f};
            queued_.clear();
        }

    private:
        struct Pending
        {
            float time;
            Channel channel;
            Beat beat;
        };

        void Pattern(Channel channel, float now, std::initializer_list<Beat> beats)
        {
            for (const Beat beat : beats) queued_.push_back({now + std::max(0.f, beat.delay), channel, beat});
        }

        template <class Output>
        void Play(Channel channel, Style style, float intensity, float now, Settings settings, Output& output)
        {
            if (!settings.handheld || (channel == Channel::Gameplay ? !settings.gameplay : !settings.controls)) return;
            auto& previous = previous_[static_cast<std::size_t>(channel)];
            if (now - previous < .03f) return;
            previous = now;
            output(channel, style, std::clamp(intensity, 0.f, 1.f));
        }

        std::array<float, 2> previous_{-10.f, -10.f};
        std::vector<Pending> queued_;
    };
}
