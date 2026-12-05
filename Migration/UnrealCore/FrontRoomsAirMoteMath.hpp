#pragma once

#include "FrontRoomsAirMarchTransport.hpp"

namespace frontrooms::migration::air
{
    inline constexpr int MoteCountDefault = 3000;
    inline constexpr int MaximumMoteCount = 20000;
    inline constexpr double MoteSize = .0025;
    inline constexpr double MoteMinPixels = 1.2;
    inline constexpr double MoteNearFade = .4;
    inline constexpr double MoteFarFade = 7.;
    inline constexpr double MoteTile = 10.;
    inline constexpr double MotePhase = .85;
    inline constexpr double MoteGain = 1.;
    inline constexpr double MoteGlintShare = .35;
    inline constexpr double MoteGlintGain = 10.;
    inline constexpr double MoteGlintPower = 48.;
    inline constexpr double MoteGlintSpin = .9;
    inline constexpr double MoteDepthSoftness = .05;
    inline constexpr double MoteMinWorldHeight = .1;
    inline constexpr double MoteMaxWorldHeight = 2.85;
    using MoteVector = std::array<double, 3>;

    inline double MoteHash(std::uint32_t n)
    {
        n = (n ^ 61u) ^ (n >> 16u);
        n *= 9u;
        n ^= n >> 4u;
        n *= 0x27d4eb2du;
        n ^= n >> 15u;
        return static_cast<double>(n & 0xffffffu) / 16777216.;
    }

    inline double SmoothRange(double lo, double hi, double value)
    {
        const double fraction = std::clamp((value - lo) / (hi - lo), 0., 1.);
        return fraction * fraction * (3. - 2. * fraction);
    }

    inline double Wrap(double value, double lo, double length)
    {
        const double relative = value - lo;
        return value - length * std::floor(relative / length);
    }

    struct MotePose
    {
        MoteVector Position;
        MoteVector FlakeNormal;
        double Fade;
        bool Glints;
    };

    inline MotePose SampleMote(std::uint32_t index, double time, MoteVector eye, double floor, bool glints)
    {
        const double base = floor + MoteMinWorldHeight;
        constexpr double band = MoteMaxWorldHeight - MoteMinWorldHeight;
        const std::uint32_t offset = index * 7u;
        const double angularFrequency = (.1 + .2 * MoteHash(offset + 4u)) * (2. * Pi);
        const double phase = MoteHash(offset + 5u) * (2. * Pi);
        const double step = angularFrequency * time;
        const double x = MoteHash(offset + 1u) * MoteTile + Wind[0] * time + .06 * std::sin(step + phase);
        const double y = base + MoteHash(offset + 2u) * band + Wind[1] * time +
            .06 * std::sin(.73 * step + 1.7 * phase);
        const double z = MoteHash(offset + 3u) * MoteTile + Wind[2] * time +
            .06 * std::cos(1.21 * step + .6 * phase);

        MotePose result{};
        result.Position = {Wrap(x, eye[0] - .5 * MoteTile, MoteTile), Wrap(y, base, band),
            Wrap(z, eye[2] - .5 * MoteTile, MoteTile)};
        const double dx = std::abs(result.Position[0] - eye[0]);
        const double dy = result.Position[1] - eye[1];
        const double dz = std::abs(result.Position[2] - eye[2]);
        const double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
        result.Fade = SmoothRange(.5 * MoteNearFade, MoteNearFade, distance) *
            (1. - SmoothRange(.8 * MoteFarFade, MoteFarFade, distance)) *
            (1. - SmoothRange(.4 * MoteTile, .5 * MoteTile, std::max(dx, dz)));
        result.Glints = glints && MoteHash(offset + 6u) < MoteGlintShare;
        if (result.Glints)
        {
            const std::uint32_t flake = index * 11u;
            const double spin = MoteGlintSpin * (.6 + .8 * MoteHash(flake + 1u)) * time;
            const double azimuth = MoteHash(flake + 3u) * (2. * Pi) + spin;
            const double polar = MoteHash(flake + 5u) * (2. * Pi) + .71 * spin;
            result.FlakeNormal = {std::cos(azimuth) * std::sin(polar), std::cos(polar),
                std::sin(azimuth) * std::sin(polar)};
        }
        return result;
    }

    struct MoteBillboard
    {
        double Metres;
        double Brightness;
    };

    inline MoteBillboard ProjectMote(double eyeDepth, double tanHalfFov, int height)
    {
        const double pixelsPerMetre = static_cast<double>(height) /
            (2. * tanHalfFov * std::max(eyeDepth, .05));
        const double expanded = std::max(MoteSize, MoteMinPixels / pixelsPerMetre);
        const double ratio = MoteSize / expanded;
        return {expanded, ratio * ratio};
    }

    inline double MoteOpacity(double radiusSquared, double sceneDepth, double moteDepth)
    {
        const double disc = std::clamp(1. - radiusSquared, 0., 1.);
        const double softDepth = std::clamp((sceneDepth - moteDepth) / MoteDepthSoftness, 0., 1.);
        // The radial falloff integrates to one third of a unit disc.
        return 3. * disc * disc * softDepth;
    }
}