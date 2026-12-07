#pragma once

namespace frontrooms::migration::poolReflection {

struct SourceTexel final {
    int face, column, row;
};

inline constexpr int CubeFaces = 6;

// The stock EXR is the Unity bake's horizontal +X,-X,+Y,-Y,+Z,-Z strip.
// Its file rows already follow cubemap sampling, verified against imported faces and seams.
// UE world directions (north, east, up) become Unity (east, up, north).
constexpr SourceTexel UnityStripTexel(int unrealFace, int column, int row, int size) {
    const int last = size - 1;
    switch (unrealFace) {
        case 0: return {4, last - row, column};
        case 1: return {5, row, last - column};
        case 2: return {0, last - column, last - row};
        case 3: return {1, column, row};
        case 4: return {2, last - row, column};
        case 5: return {3, last - row, column};
    }
    return {-1, column, row};
}

} // namespace frontrooms::migration::poolReflection
