#pragma once

namespace frontrooms::migration::structures_sp3::background
{
    enum class Cube { Level0, Tall };

    // Unity FrontRoomsStructuresLevel0.PresetAt, queried at the walker feet.
    // Unreal's corridor X is Unity Z, and Unreal Y is Unity X.
    constexpr Cube AtUnityMetres(float localX,float localZ)
    {
        return localX>39.f && localX<48.f && localZ>6.f && localZ<18.f?Cube::Tall:Cube::Level0;
    }

    constexpr Cube AtUnrealCentimetres(double forward,double across)
    {
        return across>3900. && across<4800. && forward>600. && forward<1800.?Cube::Tall:Cube::Level0;
    }

    constexpr float LinearGain(Cube cube) { return cube==Cube::Tall?.45f:.5f; }
}
