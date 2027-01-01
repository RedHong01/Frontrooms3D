#pragma once

#include "CoreMinimal.h"

/**
 * The board of the offices' records boxes, what is printed on it, and what ten years and many hands left there. The models
 * (unreal_records_cartons.py) say of every point what it lies on and how many metres from that face's lower left corner; the words come
 * from Carton_Marks_M (gen_carton_marks.py), whose cells are listed in both. Nothing has to be set on a part: each box takes its own
 * lot of board, words, tape and stains from where its stack stands, so two stacks differ and one stack never changes.
 * Follows FrontRoomsWallEdgeShader::Noise.
 */
namespace FrontRoomsCartonShader
{
    inline constexpr const TCHAR* Finish = TEXT("Prop_Cardboard_Box");
    inline constexpr const TCHAR* Suffix = TEXT("_Box");
    inline constexpr const TCHAR* Marks = TEXT("/Game/FrontRooms/UnityImported/Textures/Carton_Marks_M.Carton_Marks_M");

    /** Where a point lies, and which box of which stack it belongs to. */
    inline constexpr TCHAR Place[] = TEXT(R"FRCARTON(
struct FRInk
{
    // cell: texels from the picture's upper left corner and its size. p: metres from the cell's lower left corner.
    float Read(Texture2D Sheet, SamplerState Way, float4 cell, float2 p, float px)
    {
        float2 t = p * 2844.444;
        if (t.x < 1.0 || t.y < 1.0 || t.x > cell.z - 1.0 || t.y > cell.w - 1.0) return 0.0;
        float2 uv = (cell.xy + float2(t.x, cell.w - t.y)) / 2048.0;
        float v = Sheet.SampleLevel(Way, uv, clamp(log2(max(px * 2844.444, 1.0)) - 0.5, 0.0, 4.0)).g;
        return saturate(0.5 + (v - 0.5) * 0.0056 / clamp(px, 0.00035, 0.0056));
    }
    float4 Big(int k) { return float4((k % 3) * 682, (k / 3) * 128, 682, 128); }              // 24 x 4.5 cm
    float4 Second(int k) { return float4((k % 6) * 341, 1152 + (k / 6) * 128, 341, 128); }    // 12 x 4.5 cm
    float4 Row(int k) { return float4((k % 4) * 512, 1536 + (k / 4) * 64, 512, 64); }         // 18 x 2.25 cm
    float4 Caption(int k) { return float4((k % 4) * 256, 1920 + (k / 4) * 32, 256, 32); }     // 9 x 1.1 cm
    float4 Typed(int k) { return float4(1024 + k * 256, 1920, 256, 128); }                    // 9 x 4.5 cm
    float2 Turn(float2 p, float angle) { float s, c; sincos(angle, s, c); return float2(p.x * c + p.y * s, p.y * c - p.x * s); }
};
FREdge edge;
FRInk ink;
const int kind = (int)round(Box.x);
const bool labelled = Box.y > 15.9;
const bool away = Box.y - (labelled ? 16.0 : 0.0) > 7.9;
const float numbered = Box.y - (labelled ? 16.0 : 0.0) - (away ? 8.0 : 0.0);
const int number = (int)floor(numbered + 0.1);
const bool bare = numbered - number > 0.3;
// The pivot is the same for every level of a model.
const int3 spot = (int3)floor(LWCToFloat(PivotCm) * 0.1 + 0.37);
const uint stack = edge.Scramble((uint)spot.x * 73856093u ^ (uint)spot.y * 19349663u ^ (uint)spot.z * 83492791u) & 0xffffu;
const uint box = edge.Scramble(stack * 31u + (uint)number * 977u + 5u) & 0xffffu;
const uint hand = box + (away ? 271u : 0u);
const float2 at = BoardUV;
float3 look = (LWCToFloat(CameraCm) - LWCToFloat(PointCm)) * 0.01;
float range = max(length(look), 1e-3);
float px = 2.0 * range / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-3) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0) * max(abs(dot(FaceNormal, look / range)), 0.25));
if (IsOrthoProjection(ResolvedView)) px = 0.02 / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-6) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0));
px = clamp(px, 1e-5, 0.5);
#define FR_ROLL(n) edge.Knot(int2(hand, (n)), 11u)
)FRCARTON");

    inline constexpr TCHAR Board[] = TEXT(R"FRCARTON(
// Two boxes were never of one lot, and a lid has often come from another box. Some were bleached.
const bool lid = kind >= 3 && kind <= 5;
const uint lot = box + (lid ? 4099u : 0u);
const float tone = edge.Knot(int2(lot, 3), 5u), warm = edge.Knot(int2(lot, 7), 6u);
float3 color = Color * lerp(0.76, 1.12, tone) * float3(1.0 + 0.09 * (warm - 0.5), 1.0, 1.0 - 0.22 * (warm - 0.5));
if (edge.Knot(int2(lot, 11), 9u) > 0.80) color = lerp(color, float3(0.46, 0.385, 0.265), 0.55);
const float3 kraft = color;
float smoothness = Smoothness;
const bool face_ = kind == 0 || kind == 12, wall = face_ || kind == 1 || kind == 13;

if (kind <= 5 || (kind >= 11 && kind <= 15))
{
    // The flutes show through the liner: up a wall, across a lid. Then the fibres, and the flecks of what was pulped again.
    const float2 run = kind == 3 || kind >= 14 ? at.yx : at;
    const float flute = sin(run.x * 872.66 + 9.0 * edge.Soft(run * 4.0, lot + 1u));
    color *= 1.0 + 0.042 * saturate(1.55 - px / 0.0030) * flute * (0.30 + 1.2 * edge.Soft(run * float2(9.0, 5.0), lot + 2u));
    color *= 1.0 + 0.17 * saturate(0.0012 / px) * (edge.Soft(run * float2(780.0, 210.0), lot + 3u) + edge.Soft(run * 1350.0, lot + 4u) - 1.0);
    color *= 1.0 - 0.40 * saturate(0.0010 / px) * smoothstep(0.86, 0.97, edge.Soft(run * 520.0, lot + 5u));
    color *= 1.0 + 0.16 * (edge.Rough(run * 7.0, lot + 6u) - 0.5);

    // ---- what the press put on it: one dark green, a little thin in places
    float print = 0.0;
    const float press = 0.62 + 0.30 * edge.Rough(at * 60.0, lot + 8u);
    if (face_)
    {
        const float x0 = 0.0314, x1 = 0.2745, cut = 0.1824, rows[5] = { 0.0258, 0.0548, 0.0838, 0.1130, 0.1417 };
        const float inX = saturate(0.5 + min(at.x - x0, x1 - at.x) / px), inY = saturate(0.5 + min(at.y - rows[0], rows[4] - at.y) / px);
        for (int k = 0; k < 5; ++k) print = max(print, edge.Hair(at.y - rows[k], 0.0011, px) * inX);
        print = max(print, max(edge.Hair(at.x - x0, 0.0011, px), edge.Hair(at.x - x1, 0.0011, px)) * inY);
        print = max(print, edge.Hair(at.x - cut, 0.0011, px) * inY * step(rows[2], at.y));
        if (px < 0.0022)
        {
            const float2 left = at - float2(x0 - 0.0025, 0.0), right = at - float2(cut - 0.0025, 0.0);
            print = max(print, ink.Read(Marks, MarksSampler, ink.Caption(0), left - float2(0.0, rows[4] - 0.0108), px));
            print = max(print, ink.Read(Marks, MarksSampler, ink.Caption(1), right - float2(0.0, rows[4] - 0.0108), px));
            print = max(print, ink.Read(Marks, MarksSampler, ink.Caption(2), left - float2(0.0, rows[3] - 0.0108), px));
            print = max(print, ink.Read(Marks, MarksSampler, ink.Caption(3), right - float2(0.0, rows[3] - 0.0108), px));
            print = max(print, ink.Read(Marks, MarksSampler, ink.Caption(4), left - float2(0.0, rows[2] - 0.0108), px));
            print = max(print, ink.Read(Marks, MarksSampler, ink.Caption(5), left - float2(0.0, rows[1] - 0.0108), px));
        }
    }
    if (kind == 1)
    {
        const float2 seal = at - float2(0.0648, 0.0612);
        const float r = length(seal);
        print = max(edge.Hair(r - 0.0365, 0.0011, px), edge.Hair(r - 0.0225, 0.0009, px));
        const float spoke = abs(frac(atan2(seal.y, seal.x) * 1.59155) - 0.5) * 0.6283 * r;
        print = max(print, edge.Hair(spoke, 0.0010, px) * step(0.0260, r) * step(r, 0.0335));
        print = max(print, ink.Read(Marks, MarksSampler, ink.Caption(7), seal + float2(0.0127, 0.0056), px));
        const float inX = saturate(0.5 + min(at.x - 0.2217, 0.3505 - at.x) / px), inY = saturate(0.5 + min(at.y - 0.1427, 0.2128 - at.y) / px);
        print = max(print, max(edge.Hair(at.y - 0.1427, 0.0011, px), edge.Hair(at.y - 0.1778, 0.0011, px)) * inX);
        print = max(print, max(edge.Hair(at.x - 0.2217, 0.0011, px), edge.Hair(at.x - 0.3505, 0.0011, px)) * inY);
        print = max(print, ink.Read(Marks, MarksSampler, ink.Caption(6), at - float2(0.2190, 0.1290), px));
    }
    color = lerp(color, float3(0.030, 0.060, 0.048), print * press);

)FRCARTON");

    inline constexpr TCHAR Written[] = TEXT(R"FRCARTON(
    // ---- what people wrote on it
    float marker = 0.0, pen = 0.0;
    const float style = labelled ? 0.60 + 0.38 * FR_ROLL(21) : FR_ROLL(21);
    if (face_ || kind == 13)
    {
        const bool mover = kind == 13;
        const float2 p = ink.Turn(mover ? (at - float2(0.228, 0.25)) / 1.55 : at - float2(0.152, 0.085), 0.060 * (FR_ROLL(23) - 0.5));     // nobody writes level
        const float fine = mover ? px / 1.55 : px;
        const int word = min(24, (int)(FR_ROLL(22) * 25.0)), other = min(17, (int)(FR_ROLL(24) * 18.0));
        const float2 first = p + float2(0.120 - 0.012 * (FR_ROLL(25) - 0.5), -0.003 - 0.006 * FR_ROLL(26));
        if (style < 0.50)
        {
            marker = ink.Read(Marks, MarksSampler, ink.Big(word), first, fine);
            if (FR_ROLL(27) < 0.72) marker = max(marker, ink.Read(Marks, MarksSampler, ink.Second(other), p + float2(0.118 - 0.112 * FR_ROLL(28), 0.047), fine));
        }
        else if (style < 0.57)
        {
            // Used again for something else.
            const int next = (word + 7) % 25;
            const float gone = ink.Read(Marks, MarksSampler, ink.Big(word), first, fine), struck = ink.Read(Marks, MarksSampler, ink.Big(FR_ROLL(29) < 0.65 ? 25 : 26), first, fine);
            marker = max(max(gone * 0.72, struck), ink.Read(Marks, MarksSampler, ink.Big(next), p + float2(0.120, 0.050), fine));
        }
        else if (style < 0.68 && !labelled) marker = ink.Read(Marks, MarksSampler, ink.Second(other), p + float2(0.060, -0.004), fine);
        else if (style > 0.68 && style < 0.91 && !mover)
        {
            // Filled in as it was meant to be, by pen.
            const float rows[4] = { 0.1130, 0.0838, 0.0548, 0.0258 };
            for (int k = 0; k < 4; ++k)
                if (FR_ROLL(31 + k) < 0.85)
                    pen = max(pen, ink.Read(Marks, MarksSampler, ink.Row(min(23, (int)(FR_ROLL(36 + k) * 24.0))), ink.Turn(at - float2(0.036 + 0.022 * FR_ROLL(41 + k), rows[k] + 0.0005), 0.020 * (FR_ROLL(45 + k) - 0.5)), px));
        }
    }
    if (kind == 4 && FR_ROLL(51) < 0.34)
        marker = ink.Read(Marks, MarksSampler, ink.Second(min(17, (int)(FR_ROLL(52) * 18.0))), ink.Turn(at - float2(0.020 + 0.150 * FR_ROLL(53), 0.006), 0.05 * (FR_ROLL(54) - 0.5)), px);
    if (kind == 1 && FR_ROLL(55) < 0.22)
        marker = ink.Read(Marks, MarksSampler, ink.Second(min(17, (int)(FR_ROLL(56) * 18.0))), ink.Turn(at - float2(0.130 + 0.080 * FR_ROLL(57), 0.075), 0.08 * (FR_ROLL(58) - 0.5)), px);
    // Felt that runs dry leaves streaks; old ink has gone brown.
    const float dry = smoothstep(0.55, 1.0, FR_ROLL(61)) * smoothstep(0.35, 0.70, edge.Soft(at * float2(900.0, 120.0), hand + 62u));
    const float hue = FR_ROLL(63);
    const float3 felt = hue < 0.14 ? float3(0.20, 0.016, 0.012) : hue < 0.27 ? float3(0.014, 0.024, 0.13) : lerp(float3(0.011, 0.010, 0.012), float3(0.040, 0.026, 0.020), FR_ROLL(64));
    marker *= (0.94 - 0.12 * edge.Rough(at * 150.0, hand + 65u)) * (1.0 - 0.55 * dry * saturate(0.0016 / px));
    color = lerp(color, felt, marker);
    smoothness += 0.06 * marker;
    color = lerp(color, FR_ROLL(66) < 0.6 ? float3(0.020, 0.034, 0.17) : float3(0.016, 0.015, 0.017), 0.86 * pen);

)FRCARTON");

    inline constexpr TCHAR Worn[] = TEXT(R"FRCARTON(
    // ---- what has happened to it since
    const float2 whole = kind == 15 ? float2(0.60, 0.90) : kind == 13 || kind == 14 ? float2(0.457, 0.457) : kind == 3 ? float2(0.313, 0.389) : kind == 4 ? float2(0.313, 0.057) : kind == 5 ? float2(0.389, 0.057) : kind == 1 ? float2(0.381, 0.254) : float2(0.305, 0.254);
    if (kind != 11 && kind != 2)
    {
        // Edges are rubbed down to the pale inside of the paper, and then they pick up dirt.
        float rim = min(at.x, whole.x - at.x);
        if (kind == 3 || kind >= 14) rim = min(rim, min(at.y, whole.y - at.y));
        if (kind == 4 || kind == 5) rim = min(rim, min(at.y * 1.4, whole.y - at.y));
        if (wall) rim = min(rim, at.y * 1.2);
        const float bite = edge.Rough((kind == 3 ? at : float2(at.x, at.y)) * 95.0, lot + 13u);
        const float rubbed = smoothstep(0.0, 0.14, bite - 0.43 - max(rim, 0.0) * 88.0);
        color = lerp(color, kraft * 1.30 + 0.022, 0.62 * rubbed * saturate(0.0045 / px + 0.15));
        const float grey = smoothstep(0.35, 0.75, edge.Rough(at * float2(21.0, 27.0), lot + 14u)) * exp(-max(rim, 0.0) / 0.017);
        color *= 1.0 - 0.24 * grey;
        // Scuffs from being dragged out and pushed back in.
        const float drag = smoothstep(0.76, 0.88, edge.Soft(float2(at.x * 9.0, at.y * 260.0 + 6.0 * at.x), lot + 15u)) * smoothstep(0.50, 0.70, edge.Soft(at * float2(6.0, 15.0), lot + 16u));
        color = lerp(color, kraft * 1.22 + 0.015, 0.40 * drag * saturate(0.003 / px));

        // A corner that was knocked in: the liner cracked pale along the crease, and what lies beyond it is scuffed.
        const float crease = Wear.x + 0.0026 * (edge.Soft(at * 85.0, lot + 17u) - 0.5);
        const float over = saturate(0.5 - crease / max(px, 0.0025));
        color *= 1.0 - 0.13 * over;
        color = lerp(color, kraft * 1.45 + 0.028, 0.66 * edge.Hair(crease, 0.0016, px) * (0.35 + 0.9 * edge.Soft(at * 130.0, lot + 18u)));
        const float crack = over * smoothstep(0.60, 0.80, edge.Soft(float2(at.x + at.y, at.x - at.y) * float2(260.0, 46.0), lot + 19u)) * saturate(0.0025 / px);
        color = lerp(color, kraft * 1.35 + 0.022, 0.50 * crack);
    }
    if (face_)
    {
        // Hands round the grip.
        const float2 g = abs(at - float2(0.152, 0.169));
        const float hole = length(float2(max(g.x - 0.036, 0.0), g.y)) - 0.016;
        color *= 1.0 - 0.42 * exp(-max(hole, 0.0) / 0.015) * smoothstep(0.28, 0.72, edge.Rough(at * float2(24.0, 33.0), box + 20u));
        // The levels for farther away have the grip drawn on.
        if (kind == 12) color = lerp(color, float3(0.030, 0.022, 0.013), saturate(0.5 - hole / px));
    }
    if (face_ || kind == 1)
    {
        // In the shadow of the lid. The lowest box stands in what the mop leaves, and some stood in water once.
        color *= Wear.y > 0.0 ? 1.0 - 0.46 * exp(-Wear.y / 0.011) : 0.54;
        if (number == 0)
        {
            const float2 ground = LocalCm.xy * 0.01;
            color *= 1.0 - 0.34 * (1.0 - smoothstep(0.0, 0.012 + 0.030 * edge.Soft(ground * 17.0, stack + 21u), at.y));
            if (edge.Knot(int2(stack, 31), 3u) > 0.66)
            {
                const float rise = 0.022 + 0.055 * edge.Knot(int2(stack, 32), 4u) + 0.030 * (edge.Soft(ground * 8.0, stack + 33u) - 0.5) + 0.007 * (edge.Soft(ground * 47.0, stack + 34u) - 0.5);
                color *= 1.0 - 0.17 * smoothstep(0.004, -0.004, at.y - rise);
                color *= 1.0 - 0.34 * edge.Hair(at.y - rise, 0.0024, px) * (0.4 + edge.Soft(ground * 31.0, stack + 35u));
            }
        }
    }
    if ((kind == 3 || kind >= 14) && bare)
    {
        // Dust lies on the top one, less where sleeves went over it. Somebody had a coffee there.
        float film = 0.25 + 0.75 * edge.Rough(at * 6.0, lot + 22u);
        film *= 1.0 - 0.75 * smoothstep(0.52, 0.72, edge.Rough(float2(at.x * 5.0 + 0.4 * sin(at.y * 11.0), at.y * 16.0), lot + 23u));
        color = lerp(color, float3(0.285, 0.240, 0.180), 0.27 * film);
        if (edge.Knot(int2(lot, 41), 7u) > 0.80)
        {
            const float2 cup = at - float2(0.07 + 0.17 * edge.Knot(int2(lot, 42), 7u), 0.07 + 0.25 * edge.Knot(int2(lot, 43), 7u));
            const float turn = atan2(cup.y, cup.x);
            const float stain = edge.Hair(length(cup) - 0.0405 - 0.0006 * sin(turn * 3.0), 0.0030, px) * smoothstep(0.25, 0.60, edge.Soft(float2(turn * 2.2 + 7.0, 3.5), lot + 44u));
            color *= 1.0 - 0.42 * stain;
        }
    }
    if (kind == 11)
    {
        color *= 1.06;
        color *= lerp(0.10, 1.0, saturate(Wear.y));
    }
}
)FRCARTON");

    inline constexpr TCHAR Stuck[] = TEXT(R"FRCARTON(
if (kind == 6)
{
    // The cut edge: two liners and the wave between them, dark where one looks into it.
    const float deep = 0.0033, wave = 0.5 * deep + 0.40 * deep * sin(at.x * 872.66);
    const float paper = max(edge.Hair(at.y - wave, 0.00055, px), max(1.0 - smoothstep(0.00035, 0.00060, at.y), smoothstep(deep - 0.00060, deep - 0.00035, at.y)));
    const float seen = saturate(0.0013 / px);
    color = kraft * 1.12 * lerp(0.62, lerp(0.16, 1.0, paper), seen);
    color *= 1.0 + 0.3 * (edge.Soft(at.xx * float2(130.0, 1.0), lot + 25u) - 0.5);
    color *= lerp(0.10, 1.0, saturate(Wear.y));
}
else if (kind == 7)
{
    // Packing tape: brown film, paper tape, or a clear one that has turned yellow.
    const float what = edge.Knot(int2(box, 71), 8u), side = min(at.x, 0.046 - at.x);
    const float lifted = smoothstep(0.58, 0.72, edge.Rough(at * float2(44.0, 19.0), box + 72u));
    const float pull = edge.Soft(float2(at.x * 900.0, at.y * 7.0), box + 73u);
    if (what < 0.52)
    {
        color = lerp(kraft * float3(0.60, 0.43, 0.25), float3(0.235, 0.135, 0.058), 0.55) * (1.0 + 0.16 * (pull - 0.5) * saturate(0.0014 / px));
        color = lerp(color, color * 1.45 + 0.030, 0.60 * lifted);
        smoothness = 0.66 - 0.10 * lifted;
    }
    else if (what < 0.78)
    {
        color = float3(0.47, 0.375, 0.215) * (1.0 + 0.22 * saturate(0.0012 / px) * (edge.Soft(float2(at.x * 70.0, at.y * 820.0), box + 74u) - 0.5));
        color *= 1.0 - 0.15 * lifted;
        smoothness = 0.20;
    }
    else
    {
        color = kraft * float3(0.90, 0.77, 0.47) * (1.0 + 0.10 * (pull - 0.5) * saturate(0.0014 / px));
        color = lerp(color, color * 1.30 + 0.035, 0.55 * lifted);
        smoothness = 0.70 - 0.12 * lifted;
    }
    // Dirt sticks to the glue at its sides.
    color *= 1.0 - 0.45 * exp(-max(side, 0.0) / 0.0016) * (0.5 + edge.Soft(at * float2(40.0, 90.0), box + 75u));
}
else if (kind == 8)
{
    // A sticker: typed, or written by hand when nobody had the time.
    const float age = FR_ROLL(81), kind_ = FR_ROLL(82);
    color = lerp(float3(0.66, 0.64, 0.565), float3(0.585, 0.515, 0.355), age) * (1.0 + 0.09 * (edge.Rough(at * 55.0, box + 83u) - 0.5));
    smoothness = 0.28;
    if (kind_ > 0.45)
    {
        const float3 band = kind_ > 0.80 ? float3(0.33, 0.050, 0.040) : kind_ > 0.62 ? float3(0.045, 0.11, 0.24) : float3(0.060, 0.17, 0.085);
        color = lerp(color, band, 0.80 * saturate(0.5 + (at.y - 0.0405) / px));
    }
    float words = 0.0;
    if (FR_ROLL(84) < 0.62) words = ink.Read(Marks, MarksSampler, ink.Typed(min(3, (int)(FR_ROLL(85) * 4.0))), at - float2(0.0025, -0.0025), px) * 0.86;
    else
        for (int k = 0; k < 2; ++k)
            words = max(words, 0.9 * ink.Read(Marks, MarksSampler, ink.Row(min(23, (int)(FR_ROLL(86 + k) * 24.0))), (at - float2(0.004, 0.0215 - 0.0165 * k)) * 1.62, px * 1.62));
    color = lerp(color, float3(0.030, 0.029, 0.034), words);
    const float side = min(min(at.x, 0.099 - at.x), min(at.y, 0.046 - at.y));
    color *= 1.0 - 0.26 * exp(-max(side, 0.0) / 0.0030) * (0.3 + edge.Soft(at * 120.0, box + 88u));
}
else if (kind == 9)
{
    // A folder: buff, now and then a green or a blue one. Above its back edge there is only its tab, with a label on it.
    const uint file = stack + (uint)number * 131u;
    const float dye = edge.Knot(int2(file, 91), 9u);
    color = dye > 0.88 ? float3(0.105, 0.170, 0.085) : dye > 0.80 ? float3(0.110, 0.150, 0.205) : float3(0.560, 0.430, 0.225) * (0.88 + 0.22 * edge.Knot(int2(file, 92), 9u));
    color *= 1.0 + 0.12 * (edge.Rough(at * float2(38.0, 60.0), file + 93u) - 0.5);
    smoothness = 0.24;
    if (at.y > 0.0)
    {
        const float label = smoothstep(0.0016, 0.0022, at.y) * smoothstep(0.0100, 0.0094, at.y);
        color = lerp(color, float3(0.62, 0.60, 0.535), 0.88 * label);
        const float third = at.x - 0.012 - 0.0887 * floor((at.x - 0.012) / 0.0887);
        const float words = ink.Read(Marks, MarksSampler, ink.Row(min(23, (int)(edge.Knot(int2(file, 94), 9u) * 24.0))), (float2(third, at.y) - float2(0.006, 0.0008)) / 0.40, px / 0.40);
        color = lerp(color, edge.Knot(int2(file, 95), 9u) < 0.4 ? float3(0.030, 0.045, 0.19) : float3(0.035, 0.034, 0.040), 0.85 * words);
        color = lerp(color, dye > 0.4 ? float3(0.30, 0.045, 0.035) : float3(0.040, 0.10, 0.22), 0.75 * label * step(0.0082, at.y));
    }
    color *= lerp(0.10, 1.0, saturate(Wear.y));
}
else if (kind == 10)
{
    color = float3(0.66, 0.645, 0.575);
    smoothness = 0.26;
    if (at.y < 0.1) color *= (1.0 - 0.45 * edge.Soft(float2(at.x * 24.0, at.y * 5200.0), stack + 96u) * saturate(0.0007 / px) - 0.18 * (1.0 - saturate(0.0007 / px))) * lerp(0.2, 1.0, saturate(Wear.y));
    else
    {
        // The corner of a page that the lid caught: from a printer, with its green bars and the holes of the feed, or an empty margin.
        color = (FR_ROLL(97) < 0.5 ? float3(0.47, 0.37, 0.205) : lerp(float3(0.50, 0.470, 0.385), float3(0.46, 0.385, 0.250), FR_ROLL(100))) * (1.0 + 0.10 * (edge.Rough(at * 60.0, stack + 98u) - 0.5));
        if (FR_ROLL(97) >= 0.5 && FR_ROLL(99) < 0.6)
        {
            color *= lerp(float3(1.0, 1.0, 1.0), float3(0.72, 0.90, 0.74), smoothstep(-px, px, abs(frac(at.y / 0.0254) - 0.5) * 0.0254 - 0.00635));
            const float2 feed = float2(at.x - 0.0064, (frac(at.y / 0.0127) - 0.5) * 0.0127);
            color = lerp(color, float3(0.08, 0.062, 0.040), 0.9 * saturate(0.5 - (length(feed) - 0.0020) / px));
            color *= 1.0 - 0.25 * edge.Hair(at.x - 0.0127, 0.0005, px);
        }
    }
}
else if (kind == 16)
{
    // Strapping band: black plastic with a pressed grain.
    color = float3(0.020, 0.020, 0.022) * (1.0 + 0.5 * saturate(0.0008 / px) * (edge.Soft(float2(at.x * 1100.0, at.y * 1100.0), stack + 101u) - 0.5));
    smoothness = 0.46;
}
#undef FR_ROLL
UseSmoothness = saturate(smoothness);
return max(color, 0.0);
)FRCARTON");

    inline FString Code() { return FString(Place) + Board + Written + Worn + Stuck; }
}
