#pragma once

#include <array>
#include <cstdint>

namespace frontrooms::migration::sp5_today_wire {

inline constexpr int Size = 64;
inline constexpr int Mips = 7;
inline constexpr std::uint8_t R = 176, G = 180, B = 182;
inline constexpr float Cutoff = .5f;
inline constexpr float Repeats = 20.f;

using Alpha = std::array<float, Size * Size>;
using Bytes = std::array<std::uint8_t, Size * Size>;

inline constexpr int Abs(int Value) { return Value < 0 ? -Value : Value; }

inline float Coverage(const Alpha& Pixels, int Count, float Scale)
{
    int Covered = 0;
    for (int Index = 0; Index < Count; ++Index)
        if (Pixels[Index] * Scale >= Cutoff) ++Covered;
    return float(Covered) / float(Count);
}

inline float ScaleForCoverage(const Alpha& Pixels, int Count, float Target)
{
    float Low = 0.f, High = 64.f;
    for (int Iteration = 0; Iteration < 24; ++Iteration)
    {
        const float Mid = (Low + High) * .5f;
        if (Coverage(Pixels, Count, Mid) < Target) Low = Mid;
        else High = Mid;
    }
    const float HighError = Coverage(Pixels, Count, High) - Target;
    const float LowError = Target - Coverage(Pixels, Count, Low);
    return HighError <= LowError ? High : Low;
}

inline std::uint8_t RoundByte(float AlphaValue)
{
    if (AlphaValue >= 1.f) return 255;
    if (AlphaValue <= 0.f) return 0;
    const float Value = AlphaValue * 255.f;
    const int Low = int(Value);
    const float Fraction = Value - float(Low);
    return std::uint8_t(Low + (Fraction > .5f || (Fraction == .5f && (Low & 1))));
}

// FrontRoomsPoolMaterials.ChainLink keeps the unscaled alpha as the input to
// the next 2x2 filter and applies a separate 24-step coverage scale to each mip.
template<class Output>
void ForEachMip(Output&& Emit)
{
    Alpha Level{};
    Bytes Encoded{};
    for (int Y = 0; Y < Size; ++Y)
    for (int X = 0; X < Size; ++X)
    {
        const int D1 = Abs(((X + Y) % Size) - Size / 2);
        const int D2 = Abs(((X - Y + Size) % Size) - Size / 2);
        const bool Wire = float(Abs(D1 - Size / 2)) < 3.2f || float(Abs(D2 - Size / 2)) < 3.2f;
        const int Index = X + Y * Size;
        Level[Index] = Wire ? 1.f : 0.f;
        Encoded[Index] = Wire ? 255 : 0;
    }
    const float Target = Coverage(Level, Size * Size, 1.f);
    Emit(0, Size, Encoded);
    int Dim = Size;
    for (int Mip = 1; Mip < Mips; ++Mip)
    {
        const int Next = Dim / 2;
        for (int Y = 0; Y < Next; ++Y)
        for (int X = 0; X < Next; ++X)
        {
            const int Prev = X * 2 + Y * 2 * Dim;
            Level[X + Y * Next] = (Level[Prev] + Level[Prev + 1] + Level[Prev + Dim] + Level[Prev + Dim + 1]) * .25f;
        }
        Dim = Next;
        const int Count = Dim * Dim;
        const float Scale = ScaleForCoverage(Level, Count, Target);
        for (int Index = 0; Index < Count; ++Index) Encoded[Index] = RoundByte(Level[Index] * Scale);
        Emit(Mip, Dim, Encoded);
    }
}

} // namespace frontrooms::migration::sp5_today_wire
