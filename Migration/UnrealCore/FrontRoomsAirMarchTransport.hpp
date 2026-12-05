#pragma once

#include "FrontRoomsAirTransport.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace frontrooms::migration::air
{
    inline constexpr int MarchSteps = 16;
    inline constexpr float MarchResolution = .35f;
    inline constexpr float NoiseAmount = .45f;
    inline constexpr float NoiseFrequency = .3f;
    inline constexpr std::array<float, 3> Wind{.05f, .015f, .03f};
    inline constexpr int NoiseSize = 32;
    inline constexpr int NoiseSalt = 1201;
    using NoiseVolume = std::array<std::uint8_t, NoiseSize * NoiseSize * NoiseSize>;

    inline float NoiseLattice(int x, int y, int z, int salt)
    {
        std::uint32_t hash = std::uint32_t(x) * 73856093u ^ std::uint32_t(y) * 19349663u ^
            std::uint32_t(z) * 83492791u ^ std::uint32_t(salt) * 668265263u;
        hash ^= hash >> 13u;
        hash *= 0x5bd1e995u;
        hash ^= hash >> 15u;
        return static_cast<float>(hash & 0xffffu) / 65535.f;
    }

    inline float NoiseOctave(int x, int y, int z, int period, int salt)
    {
        const int cells = NoiseSize / period;
        const int ix = x / period, iy = y / period, iz = z / period;
        const int nx = (ix + 1) % cells, ny = (iy + 1) % cells, nz = (iz + 1) % cells;
        const auto Smooth = [period](int coord)
        {
            const float t = static_cast<float>(coord % period) / static_cast<float>(period);
            return t * t * (3.f - 2.f * t);
        };
        const float tx = Smooth(x), ty = Smooth(y), tz = Smooth(z);
        const auto Blend = [](float a, float b, float t) { return a + (b - a) * t; };
        const auto Row = [&](int sy, int sz)
        {
            return Blend(NoiseLattice(ix, sy, sz, salt), NoiseLattice(nx, sy, sz, salt), tx);
        };
        return Blend(Blend(Row(iy, iz), Row(ny, iz), ty), Blend(Row(iy, nz), Row(ny, nz), ty), tz);
    }

    inline int RoundToEven(float value)
    {
        const int whole = static_cast<int>(value);
        const float fraction = value - static_cast<float>(whole);
        const bool up = fraction > .5f || (fraction == .5f && whole % 2 != 0);
        return whole + (up ? 1 : 0);
    }

    inline std::uint8_t NoiseByte(int x, int y, int z)
    {
        const float octaves = .62f * NoiseOctave(x, y, z, 8, 17 + NoiseSalt) +
            .38f * NoiseOctave(x, y, z, 4, 101 + NoiseSalt);
        return static_cast<std::uint8_t>(RoundToEven(std::clamp(octaves, 0.f, 1.f) * 255.f));
    }

    inline NoiseVolume MakeMarchNoise()
    {
        NoiseVolume result{};
        std::size_t at = 0;
        for (int z = 0; z < NoiseSize; ++z)
            for (int y = 0; y < NoiseSize; ++y)
                for (int x = 0; x < NoiseSize; ++x)
                    result[at++] = NoiseByte(x, y, z);
        return result;
    }

    inline int MarchDimension(int pixels)
    {
        return std::max(1, RoundToEven(static_cast<float>(std::max(1, pixels)) * MarchResolution));
    }

    struct MarchStep
    {
        double Distance;
        double Length;
    };

    inline MarchStep Step(double endpoint, int index, double jitter)
    {
        constexpr double spacing = 1. / MarchSteps;
        const auto Stratified = [endpoint](double interval)
        {
            const double scaled = interval * spacing;
            return endpoint * scaled * std::sqrt(scaled);
        };
        return {Stratified(index + jitter), Stratified(index + 1.) - Stratified(index)};
    }

    inline double MarchSigmaS(double unorm)
    {
        return SigmaS * (1. + NoiseAmount * (2. * std::clamp(unorm, 0., 1.) - 1.));
    }

    struct MarchMediumIntegral
    {
        double Transmittance = 1.;
        double ScatterWeight = 0.;

        // Returns this segment's weight for source air radiance per unit sigmaS.
        double Add(double distance, double sigmaS)
        {
            const double surviving = std::exp(-distance * sigmaS / Albedo);
            const double weight = Transmittance * Albedo * (1. - surviving);
            Transmittance *= surviving;
            ScatterWeight += weight;
            return weight;
        }
    };
}