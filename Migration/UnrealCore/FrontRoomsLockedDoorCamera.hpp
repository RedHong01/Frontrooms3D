#pragma once

#include "FrontRoomsStationDoorRattle.hpp"

#include <cmath>
#include <cstddef>
#include <vector>

namespace frontrooms::locked_door_camera
{
    struct Frame
    {
        double playerXcm = 0.;
        double playerYcm = 0.;
        float mapSeconds = 0.f;
        float rigSeconds = 0.f;
        float motionScale = 1.f;
        bool tickMap = false;
        bool tickRig = false;
        bool playing = false;
    };

    class State
    {
    public:
        void Schedule(double lockXcm, double lockYcm)
        {
            const float x = SourceMetres(lockXcm), y = SourceMetres(lockYcm);
            pending.push_back({elapsed + station_door_rattle::FirstJolt, x, y});
            pending.push_back({elapsed + station_door_rattle::SecondJolt, x, y});
        }

        float Tick(const Frame& frame)
        {
            if (frame.tickMap)
            {
                elapsed += frame.mapSeconds;
                const float x = SourceMetres(frame.playerXcm), y = SourceMetres(frame.playerYcm);
                for (std::size_t i = pending.size(); i > 0; --i)
                {
                    const Beat& beat = pending[i - 1];
                    if (elapsed < beat.at) continue;

                    const float dx = beat.x - x;
                    const float dy = beat.y - y;
                    const float degrees = .25f * frame.motionScale;
                    if (frame.playing && dx * dx + dy * dy <= RangeMetres * RangeMetres && std::abs(degrees) >= 1.e-5f)
                        active.push_back({degrees, 0.f});
                    pending.erase(pending.begin() + static_cast<std::ptrdiff_t>(i - 1));
                }
            }

            if (frame.tickRig)
            {
                float down = 0.f;
                for (std::size_t i = active.size(); i > 0; --i)
                {
                    Kick& kick = active[i - 1];
                    if (kick.age >= DecaySeconds)
                    {
                        active.erase(active.begin() + static_cast<std::ptrdiff_t>(i - 1));
                        continue;
                    }

                    // Display the current age first. An impulse due on this frame starts at full strength.
                    down += kick.degrees * (1.f - kick.age / DecaySeconds);
                    kick.age += frame.rigSeconds;
                }
                pitchDegrees = -down;
            }
            return pitchDegrees;
        }

        float PitchDegrees() const { return pitchDegrees; }

        void Reset()
        {
            elapsed = 0.f;
            pitchDegrees = 0.f;
            pending.clear();
            active.clear();
        }

    private:
        // Original reach plus 1.2 times the one-metre map leaf width.
        static constexpr float RangeMetres = 2.4f + 1.f * 1.2f;
        static constexpr float DecaySeconds = .15f;

        // Subtract after converting both positions at the source float precision.
        static float SourceMetres(double centimetres) { return static_cast<float>(centimetres * .01); }

        struct Beat
        {
            float at;
            float x, y;
        };
        struct Kick
        {
            float degrees, age;
        };

        float elapsed = 0.f;
        float pitchDegrees = 0.f;
        std::vector<Beat> pending;
        std::vector<Kick> active;
    };
}

