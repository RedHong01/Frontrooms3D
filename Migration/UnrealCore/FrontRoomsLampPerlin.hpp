#pragma once

#include <array>
#include <cmath>
#include <cstdint>

namespace frontrooms::migration::lamps {

namespace perlin_detail {

// The improved-noise permutation. The third lookup selects the z=0 slice.
constexpr std::array<std::uint8_t, 256> Permutation{
    151, 160, 137, 91, 90, 15, 131, 13, 201, 95, 96, 53, 194, 233, 7, 225,
    140, 36, 103, 30, 69, 142, 8, 99, 37, 240, 21, 10, 23, 190, 6, 148,
    247, 120, 234, 75, 0, 26, 197, 62, 94, 252, 219, 203, 117, 35, 11, 32,
    57, 177, 33, 88, 237, 149, 56, 87, 174, 20, 125, 136, 171, 168, 68, 175,
    74, 165, 71, 134, 139, 48, 27, 166, 77, 146, 158, 231, 83, 111, 229, 122,
    60, 211, 133, 230, 220, 105, 92, 41, 55, 46, 245, 40, 244, 102, 143, 54,
    65, 25, 63, 161, 1, 216, 80, 73, 209, 76, 132, 187, 208, 89, 18, 169,
    200, 196, 135, 130, 116, 188, 159, 86, 164, 100, 109, 198, 173, 186, 3, 64,
    52, 217, 226, 250, 124, 123, 5, 202, 38, 147, 118, 126, 255, 82, 85, 212,
    207, 206, 59, 227, 47, 16, 58, 17, 182, 189, 28, 42, 223, 183, 170, 213,
    119, 248, 152, 2, 44, 154, 163, 70, 221, 153, 101, 155, 167, 43, 172, 9,
    129, 22, 39, 253, 19, 98, 108, 110, 79, 113, 224, 232, 178, 185, 112, 104,
    218, 246, 97, 228, 251, 34, 242, 193, 238, 210, 144, 12, 191, 179, 162, 241,
    81, 51, 145, 235, 249, 14, 239, 107, 49, 192, 214, 31, 181, 199, 106, 157,
    184, 84, 204, 176, 115, 121, 50, 45, 127, 4, 150, 254, 138, 236, 205, 93,
    222, 114, 67, 29, 24, 72, 243, 141, 128, 195, 78, 66, 215, 61, 156, 180,
};

constexpr int Permute(int position) {
    return Permutation[position & 255];
}

constexpr float Fade(float t) {
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}

constexpr float Blend(float weight, float a, float b) {
    return a + weight * (b - a);
}

constexpr float Gradient(int latticeX, int latticeY, float x, float y) {
    const int hash = Permute(Permute(Permute(latticeX) + latticeY)) & 15;
    const float u = hash < 8 ? x : y;
    const float v = hash < 4 ? y : (hash == 12 || hash == 14 ? x : 0.f);
    return (hash & 1 ? -u : u) + (hash & 2 ? -v : v);
}

}  // namespace perlin_detail

/** Mathf.PerlinNoise's absolute input, lattice, and normalization. It can exceed 0..1. */
inline float UnityPerlin(float x, float y) {
    using namespace perlin_detail;
    const float px = std::fmod(std::abs(x), 256.f);
    const float py = std::fmod(std::abs(y), 256.f);
    const int cellX = static_cast<int>(px);
    const int cellY = static_cast<int>(py);
    const float u = px - static_cast<float>(cellX);
    const float v = py - static_cast<float>(cellY);
    const float sx = Fade(u), sy = Fade(v);

    const float low = Blend(sx, Gradient(cellX, cellY, u, v), Gradient(cellX + 1, cellY, u - 1.f, v));
    const float high = Blend(sx, Gradient(cellX, cellY + 1, u, v - 1.f),
        Gradient(cellX + 1, cellY + 1, u - 1.f, v - 1.f));
    return (Blend(sy, low, high) + .69f) / 1.483f;
}

}  // namespace frontrooms::migration::lamps
