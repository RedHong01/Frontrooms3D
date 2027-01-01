#pragma once

#include "CoreMinimal.h"

/**
 * Things that were used for years. A finish with _Worn behind its name is that finish on a model whose parts know where their edges are
 * and what people do with them (unreal_wear.py), and this is what the years did: plastic turned yellow, every part in its own way,
 * paint left the edges, dirt went into the corners, dust lay down on top, fingers polished the keys. Nothing has to be set on a part.
 * A thing takes its own marks from where it stands, the same at every visit and at every level of detail.
 * Follows FrontRoomsWallEdgeShader::Noise.
 */
namespace FrontRoomsPropUse
{
    inline constexpr const TCHAR* Suffix = TEXT("_Worn");
    /** Where a thing that can be pushed about got its marks: four of a part's own numbers, place and 1. */
    inline constexpr int32 PlaceSlot = 4;
    /** What people wrote, and what is printed on keys and tags (gen_carton_marks.py, gen_device_marks.py). */
    inline constexpr const TCHAR* Marks = TEXT("/Game/FrontRooms/UnityImported/Textures/Carton_Marks_M.Carton_Marks_M");
    inline constexpr const TCHAR* Print = TEXT("/Game/FrontRooms/UnityImported/Textures/Device_Marks_M.Device_Marks_M");

    enum class EStuff : uint8 { None, Plastic, Paper, Paint, Board, Cloth, Wood };

    /** Paper: white plastic, which also carries the keys, the notes and the tags. */
    inline EStuff StuffOf(const FString& Surface)
    {
        if (!Surface.EndsWith(Suffix)) return EStuff::None;
        if (Surface.StartsWith(TEXT("Prop_PlasticWhite"))) return EStuff::Paper;
        if (Surface.StartsWith(TEXT("Prop_Plastic"))) return EStuff::Plastic;
        if (Surface.StartsWith(TEXT("Prop_Fabric")) || Surface.StartsWith(TEXT("Prop_Velvet"))) return EStuff::Cloth;
        if (Surface.StartsWith(TEXT("Prop_Wood")) || Surface.StartsWith(TEXT("Prop_Ply")) || Surface.StartsWith(TEXT("Prop_Pine"))) return EStuff::Wood;
        return Surface.StartsWith(TEXT("Prop_Steel")) ? EStuff::Paint : EStuff::Board;
    }

    /** Where a point lies on which part of which thing. */
    inline constexpr TCHAR Place[] = TEXT(R"FRUSE(
FREdge edge;
const float3 P = LocalCm * 0.01, N = LocalNormal;
const float3 n = abs(N);
const float2 face = n.z > 0.7 ? P.xy : n.x > n.y ? P.yz : P.xz;
const float outer = Wear.x, inner = Wear.y;
const int kind = (int)round(Part.y);
const bool stands = Part.y - kind > 0.12;                   // on the floor, and higher than a desk
// The pivot is the same for every level of a model.
const int3 spot = (int3)floor((OwnPlace.w > 0.5 ? OwnPlace.xyz : LWCToFloat(PivotCm)) * 0.1 + 0.37);
const uint thing = edge.Scramble((uint)spot.x * 73856093u ^ (uint)spot.y * 19349663u ^ (uint)spot.z * 83492791u) & 0xffffu;
const uint piece = (thing + (uint)round(Part.x * 1024.0) * 389u) & 0xfffffu;
float3 look = (LWCToFloat(CameraCm) - LWCToFloat(PointCm)) * 0.01;
float range = max(length(look), 1e-3);
float px = 2.0 * range / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-3) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0) * max(abs(dot(FaceNormal, look / range)), 0.25));
if (IsOrthoProjection(ResolvedView)) px = 0.02 / (max(abs(ResolvedView.ViewToClip[1][1]), 1e-6) * max(ResolvedView.ViewSizeAndInvSize.y, 1.0));
px = clamp(px, 1e-5, 0.5);
const float age = edge.Knot(int2(thing, 3), 21u);           // one thing is ten years older than another
const float light = smoothstep(0.10, 0.40, Color.g);
float3 color = Color;
float smoothness = Smoothness;
)FRUSE");

    inline constexpr TCHAR Moulded[] = TEXT(R"FRUSE(
// No two parts came from one batch, and light yellowed what it reached: the top most, and where nothing stood before it.
color *= 0.94 + 0.10 * edge.Knot(int2(piece, 5), 22u);
const float cloud = edge.Rough(face * 3.3, thing + 1u);
float yellow = (0.25 + 0.75 * age) * (0.55 + 0.45 * N.z) * (0.55 + 0.9 * cloud) * (0.70 + 0.60 * edge.Knot(int2(piece, 6), 23u));
color = lerp(color, color * float3(1.01, 0.885, 0.62), saturate(0.95 * yellow) * light);
// The mould's grain.
color *= 1.0 + 0.055 * saturate(0.0007 / px) * (edge.Soft(face * 1250.0, piece + 2u) - 0.5);
// Hands and sleeves, mostly low on the front: a greyer skin that shines a little.
const float hands = smoothstep(0.46, 0.80, edge.Rough(face * float2(9.0, 13.0), thing + 3u));
color *= 1.0 - 0.10 * hands * light;
smoothness += 0.05 * hands - 0.03;
// Fine scratches, and a few deep ones that show pale on dark plastic.
const float fine = smoothstep(0.80, 0.90, edge.Soft(float2(face.x * 21.0 + face.y * 9.0, face.y * 520.0 - face.x * 60.0), thing + 4u)) * smoothstep(0.55, 0.75, edge.Soft(face * 14.0, thing + 5u)) * saturate(0.0011 / px);
color = lerp(color, color * (light > 0.5 ? 0.86 : 1.9) + 0.004, 0.45 * fine);
// An edge that stands out is rubbed smooth and a little pale, and dark in spots where it was knocked.
const float bite = edge.Rough(face * 170.0, piece + 6u);
const float rubbed = smoothstep(0.0, 0.22, bite - 0.40 - outer * 130.0);
color = lerp(color, color * (light > 0.5 ? 1.10 : 1.7) + 0.006, 0.55 * rubbed * saturate(0.0026 / px + 0.1));
color *= 1.0 - 0.20 * smoothstep(0.62, 0.80, edge.Rough(face * 150.0, thing + 7u) * 0.6 + edge.Rough(face * 43.0, thing + 13u) * 0.45) * exp(-outer / 0.0013) * light;
// Dirt that no cloth reaches.
const float gap = exp(-inner / 0.0013) * (0.45 + 0.75 * edge.Rough(face * 90.0, thing + 8u));
color = lerp(color, float3(0.050, 0.042, 0.030), saturate(0.62 * gap) * (0.35 + 0.65 * light));
smoothness -= 0.12 * gap;
if (kind == 1)
{
    // What fingers press: polished in the middle, a dark line round it.
    color *= 1.0 - 0.16 * exp(-outer / 0.0012) * light;
    smoothness += 0.11;
}
if (kind == 2) color = lerp(color, color * 0.72 + 0.010, 0.75 * edge.Rough(face * 60.0, thing + 9u));      // lint between the ribs of a vent
// Dust on top, thick at the back and where something stops the cloth.
const float up = smoothstep(0.55, 0.92, N.z);
float film = up * (0.30 + 0.70 * edge.Rough(face * 7.0, thing + 10u)) * (0.55 + 0.75 * edge.Knot(int2(thing, 11), 24u));
film *= 1.0 - 0.70 * smoothstep(0.50, 0.70, edge.Rough(float2(face.x * 5.0 + 0.5 * sin(face.y * 13.0), face.y * 15.0), thing + 12u));
film = saturate(film + up * 0.35 * exp(-inner / 0.0045));
color = lerp(color, float3(0.300, 0.275, 0.225), (light > 0.5 ? 0.30 : 0.16) * film);
smoothness -= 0.20 * film;
)FRUSE");

    /** What stands on the floor for years: shoes and mops below, hands above, the marks of labels and tape, a knock here and there. */
    inline constexpr TCHAR Stood[] = TEXT(R"FRUSE(
if (stands)
{
    // No two were bought together, and one in five came from another firm.
    color *= timber ? lerp(0.90, 1.06, edge.Knot(int2(thing, 7), 61u)) : lerp(float3(0.930, 0.912, 0.880), float3(1.030, 1.035, 1.045), edge.Knot(int2(thing, 7), 61u));
    if (!timber && edge.Knot(int2(thing, 8), 62u) < 0.20) color = lerp(color, dot(color, float3(0.30, 0.55, 0.15)).xxx * float3(0.97, 0.99, 0.97), 0.62);
    const float wall = 1.0 - smoothstep(0.25, 0.55, n.z), high = P.z;
    const int turned = n.x > n.y ? 31 : 0;
    // The mop's tide and what shoes, carts and the cleaner's machine left above it.
    const float tide = exp(-high / 0.048) * (0.45 + 0.85 * edge.Rough(float2(face.x * 5.0, 0.3 + turned), thing + 63u));
    color = lerp(color, float3(0.062, 0.055, 0.044), saturate(0.62 * tide) * wall * (0.4 + 0.6 * light));
    const float band = smoothstep(0.015, 0.045, high) * (1.0 - smoothstep(0.17, 0.30, high));
    const float scuff = smoothstep(0.66, 0.78, edge.Soft(float2(face.x * 5.0 + 1.3 * sin(high * 37.0), high * 88.0), thing + 64u)) * smoothstep(0.44, 0.64, edge.Soft(face * float2(3.6, 8.0), thing + 65u))
        * smoothstep(0.28, 0.66, edge.Soft(float2(face.x * 31.0 + high * 9.0, high * 60.0), thing + 88u));
    color = lerp(color, light > 0.5 ? color * 0.42 + 0.004 : color * 1.6 + 0.010, 0.56 * scuff * band * wall * saturate(0.004 / px));
    // Hands: a skin of grease where people lean and pull.
    const float grease = smoothstep(0.47, 0.74, edge.Rough(face * float2(3.1, 4.4), thing + 66u)) * smoothstep(0.35, 0.60, high) * (1.0 - smoothstep(1.35, 1.60, high)) * wall;
    color *= lerp(float3(1.0, 1.0, 1.0), float3(0.800, 0.765, 0.700), 0.62 * grease);
    smoothness += 0.09 * grease;
    if (wall > 0.5)
    {
        // Where a label or a strip of tape was: the paint is clean below it, and dust holds on to the gum along its rim.
        const float2 room = float2(0.44, 0.37), cell = floor(face / room);
        const int2 c = int2(cell) + int2(turned, N.x + N.y > 0.0 ? 0 : 17);
        const float lot = edge.Knot(c, thing + 67u);
        if (!timber && lot < 0.34 && high > 0.34)
        {
            const float2 centre = (cell + 0.5 + 0.44 * (float2(edge.Knot(c, thing + 68u), edge.Knot(c, thing + 69u)) - 0.5)) * room;
            const float lean = 0.14 * (edge.Knot(c, thing + 70u) - 0.5), wide = edge.Knot(c, thing + 71u);
            const float2 d = float2(face.x - centre.x + lean * (face.y - centre.y), face.y - centre.y - lean * (face.x - centre.x));
            const float2 q = abs(d) - (lot < 0.15 ? float2(0.0095, 0.018 + 0.020 * wide) : float2(0.026 + 0.022 * wide, 0.0125 + 0.008 * wide));
            const float border = max(q.x, q.y), within = saturate(0.5 - border / max(px, 0.0007));
            const float torn = smoothstep(0.30, 0.74, 0.6 * edge.Soft(face * 210.0, thing + 72u) + 0.4 * edge.Soft(face * 64.0, thing + 87u));
            color = lerp(color, color * (light > 0.5 ? float3(1.13, 1.12, 1.10) : float3(1.4, 1.4, 1.35)), 0.85 * within);
            color = lerp(color, float3(0.225, 0.190, 0.125), (light > 0.5 ? 0.40 : 0.14) * within * torn);
            color *= 1.0 - 0.34 * exp(-abs(border) / max(0.0011, 0.6 * px)) * saturate(0.0030 / px) * light;
            smoothness -= 0.10 * within * torn;
        }
        // A knock: light from above leaves its upper half dark and its lower half bright.
        const float2 field = float2(0.37, 0.31), spot_ = floor(face / field + 0.37);
        const int2 k_ = int2(spot_) + int2(turned + 7, N.x + N.y > 0.0 ? 3 : 23);
        if (edge.Knot(k_, thing + 73u) < 0.42)
        {
            const float2 centre = (spot_ - 0.37 + 0.5 + 0.5 * (float2(edge.Knot(k_, thing + 74u), edge.Knot(k_, thing + 75u)) - 0.5)) * field;
            const float wide = lerp(0.010, 0.030, edge.Knot(k_, thing + 76u) * edge.Knot(k_, thing + 77u) + 0.15);
            const float2 d = (face - centre) / (wide * float2(1.0 + 0.8 * edge.Knot(k_, thing + 78u), 1.0));
            const float fall = exp(-1.5 * dot(d, d));
            color *= 1.0 - 0.34 * d.y * fall;
            const float bare = saturate(0.5 - (length(d + 0.25 * (edge.Soft(face * 420.0, thing + 79u) - 0.5)) * wide - 0.0022) / max(px, 0.0006)) * step(edge.Knot(k_, thing + 80u), 0.55);
            color = lerp(color, timber ? color * 0.45 : light > 0.5 ? float3(0.150, 0.130, 0.110) : color * 2.2 + 0.02, 0.80 * bare);
        }
        // Long scratches, from a belt or from the edge of a desk that was carried past.
        const float2 wide_ = float2(0.62, 0.53), at_ = floor(face / wide_ + 0.19);
        const int2 m = int2(at_) + int2(turned + 11, N.x + N.y > 0.0 ? 5 : 29);
        if (edge.Knot(m, thing + 81u) < 0.55)
        {
            const float2 centre = (at_ - 0.19 + 0.5 + 0.4 * (float2(edge.Knot(m, thing + 82u), edge.Knot(m, thing + 83u)) - 0.5)) * wide_;
            const float way = 1.1 * (edge.Knot(m, thing + 84u) - 0.5), half_ = lerp(0.03, 0.13, edge.Knot(m, thing + 85u));
            const float2 dir = float2(cos(way), sin(way)), d = face - centre;
            const float along = dot(d, dir), off = abs(d.y * dir.x - d.x * dir.y - 0.0016 * sin(along * 31.0));
            const float line_ = edge.Hair(off, 0.0009, px) * step(abs(along), half_) * smoothstep(0.30, 0.52, edge.Soft(float2(along * 140.0, 3.0), thing + 86u));
            color = lerp(color, light > 0.5 ? color * 0.58 : color * 1.9 + 0.012, 0.75 * line_);
        }
    }
}
)FRUSE");

    /** Keys, notes and tags. Their first channel is metres on themselves: a key's from its upper left corner down, a paper's from its lower left up. */
    inline constexpr TCHAR Carried[] = TEXT(R"FRUSE(
struct FRPrint
{
    float Read(Texture2D Sheet, SamplerState Way, float4 cell, float2 p, float px, float scale, float reach)
    {
        // p: metres from the cell's upper left corner.
        float2 t = p * scale;
        if (t.x < 1.0 || t.y < 1.0 || t.x > cell.z - 1.0 || t.y > cell.w - 1.0) return 0.0;
        float v = Sheet.SampleLevel(Way, (cell.xy + t) / 2048.0, clamp(log2(max(px * scale, 1.0)) - 0.5, 0.0, 4.0)).g;
        return saturate(0.5 + (v - 0.5) * 2.0 * reach / clamp(px, 0.12 * reach, 2.0 * reach));
    }
    // A line of handwriting, 18 cm wide as it was drawn. p from its lower left corner.
    float Hand(Texture2D Sheet, SamplerState Way, int k, float2 p, float px) { return Read(Sheet, Way, float4((k % 4) * 512, 1536 + (k / 4) * 64, 512, 64), float2(p.x, 0.0225 - p.y), px, 2844.444, 0.0028); }
    float Legend(Texture2D Sheet, SamplerState Way, int k, float2 p, float px) { return Read(Sheet, Way, float4((k % 12) * 170, (k / 12) * 140, 170, 140), p, px, 10000.0, 0.0004); }
};
FRPrint print;
const float2 at = BoardUV;
if (kind == 3 || kind == 8)
{
    const int key = (int)floor(Part.x * 128.0);
    const float worked = edge.Knot(int2(thing, key), 31u) * (kind == 3 ? 1.0 : 0.6);
    const float lot = edge.Knot(int2(thing, key), 32u), cap = smoothstep(0.45, 0.85, N.z);
    color = kind == 3 ? Color * 0.97 : Color * float3(0.475, 0.462, 0.445);
    color *= 0.95 + 0.09 * lot;
    color = lerp(color, color * float3(1.01, 0.88, 0.62), saturate((0.30 + 0.60 * age) * (0.55 + 0.75 * edge.Knot(int2(thing, key), 33u)) * (kind == 3 ? 1.0 : 0.7)));
    color *= 1.0 + 0.05 * saturate(0.0007 / px) * (edge.Soft(at * 1300.0, thing + 34u) - 0.5);
    // Fingers leave the flanks grey and the hollow shining.
    color *= lerp(0.66 + 0.20 * edge.Rough(at * 130.0, thing + key + 35u), 1.0, cap);
    const float grime = smoothstep(0.35, 0.75, edge.Rough(at * 210.0 + key, thing + 36u));
    color *= 1.0 - 0.20 * grime * worked * cap;
    smoothness = 0.36 + 0.26 * worked * cap;
    const float ink = print.Legend(Print, PrintSampler, key, at, px) * cap * (1.0 - 0.55 * smoothstep(0.72, 1.0, worked) * edge.Rough(at * 380.0, thing + key));
    color = lerp(color, float3(0.030, 0.030, 0.034), 0.90 * ink);
}
else if (kind == 5)
{
    // A note that somebody stuck on and nobody took off.
    const float dye = edge.Knot(int2(piece, 41), 34u), pen_ = edge.Knot(int2(piece, 42), 35u);
    color = dye < 0.74 ? float3(0.70, 0.555, 0.135) : dye < 0.84 ? float3(0.64, 0.300, 0.270) : float3(0.235, 0.455, 0.480);
    color = lerp(color, dot(color, float3(0.35, 0.5, 0.15)).xxx * float3(1.12, 1.0, 0.72), 0.16 + 0.34 * age);
    color *= 1.0 + 0.07 * (edge.Rough(at * 90.0, piece + 43u) - 0.5);
    smoothness = 0.22;
    const float top_ = 0.0330 - 0.0040 * edge.Knot(int2(piece, 44), 36u);
    float ink = 0.0;
    for (int k = 0; k < 3; ++k)
        if (k < 2 || edge.Knot(int2(piece, 45), 37u) < 0.45)
            ink = max(ink, print.Hand(Marks, MarksSampler, min(23, (int)(edge.Knot(int2(piece, 46 + k), 38u) * 24.0)), (at - float2(-0.0030, top_ + 0.0020 - 0.0090 * k)) * 4.3, px * 4.3));
    color = lerp(color, pen_ < 0.55 ? float3(0.018, 0.030, 0.17) : pen_ < 0.9 ? float3(0.018, 0.017, 0.020) : float3(0.26, 0.018, 0.015), 0.88 * ink);
}
else if (kind == 6)
{
    // An asset tag: foil with a number and bars.
    color = float3(0.46, 0.455, 0.430) * (0.92 + 0.14 * edge.Rough(at * 120.0, piece + 51u));
    smoothness = 0.52;
    const float2 down = float2(at.x, 0.0130 - at.y);
    float ink = print.Read(Print, PrintSampler, float4((piece % 5u) * 340, 1324, 340, 40), down - float2(0.0008, 0.0006), px, 10000.0, 0.0004);
    const float bar = edge.Knot(int2((int)floor(at.x / 0.00042), 3), piece + 52u), inBars = step(0.0016, at.x) * step(at.x, 0.0150) * step(0.0015, at.y) * step(at.y, 0.0080);
    ink = max(ink, inBars * lerp(0.5, step(0.5, bar), saturate(0.0006 / px)));
    for (int k = 0; k < 5; ++k)
    {
        const int digit = min(9, (int)(edge.Knot(int2(piece, 53 + k), 39u) * 10.0));
        ink = max(ink, print.Read(Print, PrintSampler, float4(digit * 48, 1260, 48, 64), (down - float2(0.0168 + 0.0032 * k, 0.0058)) * 1.36, px * 1.36, 10000.0, 0.0004));
    }
    color = lerp(color, float3(0.020, 0.022, 0.030), 0.88 * ink);
    const float rim = min(min(at.x, 0.0340 - at.x), min(at.y, 0.0130 - at.y));
    color *= 1.0 - 0.35 * exp(-max(rim, 0.0) / 0.0009) * (0.4 + edge.Soft(at * 260.0, piece + 58u));
}
)FRUSE");

    /** Letters, printouts, forms, the sides of a pile and the folders round them. Metres from the lower left corner of the sheet. */
    inline constexpr TCHAR Filed[] = TEXT(R"FRUSE(
else if (kind == 9 || kind == 10)
{
    const float sort = edge.Knot(int2(piece, 71), 51u), old = (0.25 + 0.60 * age) * (0.25 + 0.75 * edge.Knot(int2(piece, 72), 52u));
    color = lerp(float3(0.685, 0.675, 0.625), float3(0.630, 0.545, 0.385), old);
    smoothness = 0.24;
    if (kind == 10)
    {
        // The sides of a pile: sheet on sheet, a shadow where one stands back, a coloured copy here and there.
        color *= 1.0 - 0.40 * saturate(0.00035 / px) * (1.0 - edge.Soft(float2(at.x * 2.0, at.y * 9000.0), piece + 73u));
        color *= 1.0 - 0.34 * smoothstep(0.50, 0.80, edge.Soft(float2(at.x * 1.3 + 7.0, at.y * 2400.0), piece + 74u)) * saturate(0.0011 / px + 0.2);
        const float copy = edge.Knot(int2((int)floor(at.y / 0.0011), 5), thing + 75u);
        const float3 tint = copy > 0.94 ? float3(1.0, 0.80, 0.42) : copy > 0.90 ? float3(1.0, 0.72, 0.72) : copy > 0.87 ? float3(0.74, 0.90, 1.0) : float3(1.0, 1.0, 1.0);
        color *= lerp(float3(0.992, 0.974, 0.954), tint, saturate(0.0007 / px));
    }
    else
    {
        color *= 1.0 + 0.05 * (edge.Rough(at * 24.0, piece + 76u) - 0.5);
        float black = 0.0, blue = 0.0;
        const float near = saturate(0.0011 / px);
        if (sort < 0.36)
        {
            // A letter from a typewriter.
            const float pitch = 0.0047, row = floor(at.y / pitch), within = frac(at.y / pitch);
            const float chosen = edge.Knot(int2((int)row, 3), piece + 77u);
            const float right = chosen < 0.20 ? 0.09 : 0.172 + 0.020 * chosen;
            const float body = step(0.034, at.y) * step(at.y, 0.240) * step(0.026, at.x) * step(at.x, right) * step(0.15, edge.Knot(int2((int)row, 4), piece + 78u));
            const float words = smoothstep(0.26, 0.34, edge.Soft(float2(at.x * 175.0, row * 7.3), piece + 79u)) * step(0.30, within) * step(within, 0.78);
            const float glyphs = lerp(0.42, smoothstep(0.38, 0.62, edge.Soft(float2(at.x * 1450.0, at.y * 900.0), piece + 80u)), saturate(0.00042 / px));
            black = body * words * glyphs * (0.30 + 0.70 * near);
        }
        else if (sort < 0.62)
        {
            // Continuous paper: green bars, the holes of the feed, columns of figures.
            color *= lerp(float3(1.0, 1.0, 1.0), float3(0.74, 0.90, 0.76), smoothstep(-px, px, abs(frac(at.y / 0.0254) - 0.5) * 0.0254 - 0.00635));
            const float side = min(at.x, abs(0.2795 - at.x));
            const float2 feed = float2(side - 0.0064, (frac(at.y / 0.0127) - 0.5) * 0.0127);
            color = lerp(color, float3(0.10, 0.078, 0.050), 0.85 * saturate(0.5 - (length(feed) - 0.0020) / px));
            color *= 1.0 - 0.25 * edge.Hair(side - 0.0127, 0.0005, px);
            const float2 cell = float2(floor(at.x / 0.00254), floor(at.y / 0.00423)), in_ = float2(frac(at.x / 0.00254), frac(at.y / 0.00423));
            const float column = edge.Knot(int2((int)floor(cell.x / 9.0), 7), piece + 81u), printed = step(0.0150, side) * step(0.28, column) * step(1.0, fmod(cell.x, 9.0)) * step(0.10, edge.Knot(int2((int)cell.y, 8), piece + 82u))
                * step(edge.Knot(int2((int)floor(cell.x / 9.0), (int)cell.y), piece + 83u) * 7.0, fmod(cell.x, 9.0));
            const float dots = lerp(0.36, smoothstep(0.42, 0.60, edge.Soft(cell * 3.1 + in_ * float2(3.0, 4.0), piece + 84u)), saturate(0.00045 / px)) * step(0.14, in_.x) * step(0.18, in_.y) * step(in_.y, 0.86);
            black = 0.72 * printed * dots * (0.30 + 0.70 * near);
        }
        else
        {
            // A form, filled in by hand.
            const float field = 0.0125, row = floor((at.y - 0.030) / field);
            const float box = step(0.014, at.x) * step(at.x, 0.200) * step(0.030, at.y) * step(at.y, 0.2425);
            black = 0.8 * box * max(edge.Hair(frac((at.y - 0.030) / field) * field, 0.0005, px), max(edge.Hair(at.x - 0.0146, 0.0005, px), max(edge.Hair(at.x - 0.0900, 0.0005, px), edge.Hair(at.x - 0.1994, 0.0005, px))));
            for (int k = 0; k < 2; ++k)
                if (edge.Knot(int2((int)row, 20 + k), piece + 85u) < 0.62)
                    blue = max(blue, box * print.Hand(Marks, MarksSampler, min(23, (int)(edge.Knot(int2((int)row, 22 + k), piece + 86u) * 24.0)), (at - float2(0.010 + 0.0760 * k, 0.030 + row * field + 0.0012)) * 2.15, px * 2.15));
        }
        color = lerp(color, float3(0.040, 0.040, 0.046), 0.88 * saturate(black));
        color = lerp(color, float3(0.022, 0.036, 0.20), 0.85 * saturate(blue));
        // A thumb or two on the corners.
        color *= 1.0 - 0.10 * smoothstep(0.58, 0.78, edge.Rough(at * 31.0, piece + 87u));
    }
}
else if (kind == 11)
{
    // A folder: buff board, paler along its folds.
    color = float3(0.545, 0.415, 0.215) * (0.90 + 0.18 * edge.Knot(int2(thing, (int)round(Part.x * 1024.0) / 7), 53u)) * (1.0 + 0.10 * (edge.Rough(at * 33.0, piece + 88u) - 0.5));
    color *= 1.0 - 0.14 * smoothstep(0.55, 0.78, edge.Rough(at * 12.0, piece + 89u));
    smoothness = 0.24;
}
else if (kind == 12)
{
    // A card in the holder of a drawer, or the slip in the back of a binder: one line by hand, some left empty.
    color = lerp(float3(0.660, 0.640, 0.575), float3(0.600, 0.505, 0.340), (0.20 + 0.60 * age) * (0.3 + 0.7 * edge.Knot(int2(piece, 91), 63u)));
    color *= 1.0 + 0.05 * (edge.Rough(at * 70.0, piece + 92u) - 0.5);
    smoothness = 0.26;
    const float pen_ = edge.Knot(int2(piece, 93), 64u);
    const float ink = step(0.12, edge.Knot(int2(piece, 94), 65u)) * print.Hand(Marks, MarksSampler, min(23, (int)(edge.Knot(int2(piece, 95), 66u) * 24.0)), (at - float2(0.0040, 0.0070)) * 2.6, px * 2.6);
    color = lerp(color, pen_ < 0.6 ? float3(0.018, 0.030, 0.17) : float3(0.020, 0.018, 0.022), 0.88 * ink);
}
)FRUSE");

    inline constexpr TCHAR Painted[] = TEXT(R"FRUSE(
// Baked enamel on sheet steel.
color *= 0.95 + 0.08 * edge.Knot(int2(piece, 5), 22u);
color = lerp(color, color * float3(1.0, 0.95, 0.84), (0.2 + 0.5 * age) * light * edge.Rough(face * 2.6, thing + 1u));
const float hands = smoothstep(0.48, 0.82, edge.Rough(face * float2(6.0, 9.0), thing + 3u));
color *= 1.0 - 0.09 * hands * light;
smoothness += 0.05 * hands;
const float near = saturate(0.0012 / px);
const float fine = smoothstep(0.82, 0.91, edge.Soft(float2(face.x * 15.0 - face.y * 6.0, face.y * 470.0 + face.x * 40.0), thing + 4u)) * smoothstep(0.55, 0.75, edge.Soft(face * 9.0, thing + 5u));
color = lerp(color, color * (light > 0.5 ? 0.80 : 1.8) + 0.004, 0.50 * fine * near);
// Paint leaves the edges first: primer below, and the steel where it was knocked hardest.
const float bite = edge.Rough(face * 150.0, piece + 6u) * 0.7 + edge.Rough(face * 31.0, thing + 7u) * 0.5;
const float gone = bite - 0.725 + 0.085 * age - outer * 100.0;
const float chip = smoothstep(0.0, 0.035, gone) * saturate(0.0026 / px + 0.1);
color = lerp(color, float3(0.155, 0.135, 0.115), 0.85 * chip);
color = lerp(color, float3(0.34, 0.33, 0.315), 0.80 * smoothstep(0.075, 0.12, gone) * near);
smoothness -= 0.12 * chip;
const float gap = exp(-inner / 0.0015) * (0.45 + 0.75 * edge.Rough(face * 80.0, thing + 8u));
color = lerp(color, float3(0.046, 0.039, 0.030), saturate(0.58 * gap));
smoothness -= 0.12 * gap;
if (kind == 1)
{
    color *= 1.0 - 0.14 * light;
    smoothness += 0.10;
}
const float up = smoothstep(0.60, 0.95, N.z);
float film = up * (0.30 + 0.70 * edge.Rough(face * 5.0, thing + 10u)) * (0.55 + 0.75 * edge.Knot(int2(thing, 11), 24u));
film *= 1.0 - 0.70 * smoothstep(0.50, 0.70, edge.Rough(float2(face.x * 4.0 + 0.5 * sin(face.y * 9.0), face.y * 12.0), thing + 12u));
color = lerp(color, float3(0.300, 0.275, 0.225), (light > 0.5 ? 0.26 : 0.16) * film);
smoothness -= 0.18 * film;
)FRUSE");

    inline constexpr TCHAR Boarded[] = TEXT(R"FRUSE(
// Laminate on board, or the strip along its edge.
color *= 0.95 + 0.08 * edge.Knot(int2(piece, 5), 22u);
const float up = smoothstep(0.60, 0.95, N.z);
color *= 1.0 + 0.07 * saturate(0.0011 / px) * (edge.Soft(face * 640.0, thing + 1u) + edge.Soft(face * 1500.0, thing + 2u) - 1.0);
// A desk shows where somebody sat: dull and dark at the front, wiped in half circles.
const float wipe = edge.Rough(float2(face.x * 1.8 + 0.3 * sin(face.y * 6.0 + 6.28 * age), face.y * 8.0), thing + 3u);
color *= 1.0 - 0.08 * smoothstep(0.50, 0.76, wipe);
smoothness += 0.14 * (wipe - 0.5);
const float fine = smoothstep(0.82, 0.91, edge.Soft(float2(face.x * 11.0 - face.y * 7.0, face.y * 430.0 + face.x * 70.0), thing + 4u)) * smoothstep(0.52, 0.72, edge.Soft(face * 7.0, thing + 5u));
color = lerp(color, color * (light > 0.5 ? 0.82 : 1.6) + 0.004, 0.55 * fine * saturate(0.0012 / px));
// Its edge is worn through to the brown core.
const float bite = edge.Rough(face * 140.0, piece + 6u) * 0.7 + edge.Rough(face * 26.0, thing + 7u) * 0.5;
const float gone = smoothstep(0.0, 0.05, bite - 0.72 + 0.10 * age - outer * 110.0) * saturate(0.0026 / px + 0.1);
color = lerp(color, light > 0.3 ? float3(0.115, 0.075, 0.045) : color * 1.8 + 0.01, 0.75 * gone);
const float gap = exp(-inner / 0.0016) * (0.45 + 0.75 * edge.Rough(face * 80.0, thing + 8u));
color = lerp(color, float3(0.046, 0.039, 0.030), saturate(0.55 * gap));
// A cup stood there, often.
if (light > 0.3 && N.z > 0.9)
    for (int k = 0; k < 2; ++k)
        if (edge.Knot(int2(thing, 60 + k), 41u) > 0.55)
        {
            const float2 cup = P.xy - float2(1.3 * (edge.Knot(int2(thing, 62 + k), 42u) - 0.5), 0.55 * (edge.Knot(int2(thing, 64 + k), 43u) - 0.5));
            const float turn = atan2(cup.y, cup.x);
            color *= 1.0 - 0.36 * edge.Hair(length(cup) - 0.0395 - 0.0005 * sin(turn * 3.0), 0.0026, px) * smoothstep(0.30, 0.62, edge.Soft(float2(turn * 2.1 + 7.0, 3.5 + k), thing + 66u));
        }
float film = up * (0.25 + 0.75 * edge.Rough(face * 4.0, thing + 10u)) * (0.45 + 0.75 * edge.Knot(int2(thing, 11), 24u));
film *= 1.0 - 0.75 * smoothstep(0.46, 0.66, edge.Rough(float2(face.x * 3.0 + 0.6 * sin(face.y * 7.0), face.y * 9.0), thing + 12u));
color = lerp(color, float3(0.300, 0.275, 0.225), 0.22 * film);
smoothness -= 0.16 * film;
)FRUSE");

    inline constexpr TCHAR Woven[] = TEXT(R"FRUSE(
// Cloth over a seat or a panel. Lamps have faded it, seats are flat and dark where people sat.
color *= 0.94 + 0.11 * edge.Knot(int2(piece, 5), 22u);
const float up = smoothstep(0.35, 0.85, N.z), cloud = edge.Rough(face * 2.7, thing + 1u);
const float faded = saturate((0.20 + 0.55 * age) * (0.35 + 0.9 * cloud));
color = lerp(color, dot(color, float3(0.30, 0.55, 0.15)).xxx * 0.45 + color * 0.75 + 0.008, 0.55 * faded);
color *= 1.0 + 0.20 * saturate(0.0012 / px) * (edge.Soft(face * float2(820.0, 240.0), thing + 2u) + edge.Soft(face * float2(240.0, 820.0), thing + 3u) - 1.0);
const float sat = up * smoothstep(0.42, 0.72, edge.Rough(face * 5.5, thing + 4u));
color *= 1.0 - 0.17 * sat;
smoothness += 0.07 * sat;
// Lint and crumbs, and the grey that hands leave along an edge.
const float lint = smoothstep(0.90, 0.97, edge.Soft(face * float2(310.0, 190.0), thing + 5u)) * smoothstep(0.45, 0.70, edge.Soft(face * 9.0, thing + 6u)) * saturate(0.0016 / px);
color = lerp(color, float3(0.34, 0.33, 0.30), (0.18 + 0.30 * up) * lint);
const float rubbed = smoothstep(0.0, 0.3, edge.Rough(face * 130.0, piece + 7u) - 0.34 - outer * 105.0);
color = lerp(color, color * 1.30 + 0.012, 0.50 * rubbed);
// Something was spilt once or twice, and dried with a rim.
const float pool = edge.Rough(face * 3.9 + 5.3, thing + 8u) + 0.035 * (edge.Soft(face * 60.0, thing + 9u) - 0.5);
const float spill = smoothstep(0.700, 0.722, pool) * step(0.68, edge.Knot(int2(thing, 10), 25u));
color *= 1.0 - 0.07 * spill - 0.08 * spill * (1.0 - smoothstep(0.716, 0.745, pool));
const float gap = exp(-inner / 0.0030);
color *= 1.0 - 0.35 * gap;
float film = up * (0.30 + 0.70 * edge.Rough(face * 6.0, thing + 12u)) * (0.45 + 0.75 * edge.Knot(int2(thing, 11), 24u));
color = lerp(color, float3(0.270, 0.250, 0.210), 0.13 * film);
)FRUSE");

    inline constexpr TCHAR Lacquered[] = TEXT(R"FRUSE(
// Lacquer on wood or on its picture.
color *= 0.93 + 0.13 * edge.Knot(int2(piece, 5), 22u);
const float up = smoothstep(0.60, 0.95, N.z);
const float hands = smoothstep(0.48, 0.80, edge.Rough(face * float2(5.0, 8.0), thing + 3u));
smoothness += 0.06 * hands - 0.04 * age;
color *= 1.0 - 0.10 * hands;
const float near = saturate(0.0012 / px);
const float fine = smoothstep(0.80, 0.90, edge.Soft(float2(face.x * 13.0 - face.y * 8.0, face.y * 410.0 + face.x * 55.0), thing + 4u)) * smoothstep(0.50, 0.72, edge.Soft(face * 8.0, thing + 5u));
color = lerp(color, color * 1.45 + 0.010, 0.45 * fine * near);
// Edges lost it: bare wood, and grey from hands after that.
const float bite = edge.Rough(face * 145.0, piece + 6u) * 0.7 + edge.Rough(face * 29.0, thing + 7u) * 0.5;
const float gone = smoothstep(0.0, 0.06, bite - 0.66 + 0.12 * age - outer * 100.0) * saturate(0.0026 / px + 0.1);
color = lerp(color, color * 0.55 + float3(0.150, 0.096, 0.052), 0.62 * gone);
smoothness -= 0.16 * gone;
const float knock = smoothstep(0.90, 0.96, edge.Soft(face * float2(70.0, 120.0), thing + 9u)) * smoothstep(0.50, 0.70, edge.Soft(face * 6.0, thing + 13u));
color *= 1.0 - 0.45 * knock * saturate(0.003 / px);
const float gap = exp(-inner / 0.0018) * (0.45 + 0.75 * edge.Rough(face * 80.0, thing + 8u));
color = lerp(color, color * 0.25, saturate(0.60 * gap));
// Glasses left white rings on top.
if (N.z > 0.9)
    for (int k = 0; k < 2; ++k)
        if (edge.Knot(int2(thing, 60 + k), 41u) > 0.60)
        {
            const float2 cup = P.xy - float2(0.9 * (edge.Knot(int2(thing, 62 + k), 42u) - 0.5), 0.34 * (edge.Knot(int2(thing, 64 + k), 43u) - 0.5));
            const float turn = atan2(cup.y, cup.x);
            color = lerp(color, color * 1.5 + 0.05, 0.32 * edge.Hair(length(cup) - 0.0330, 0.0034, px) * smoothstep(0.30, 0.62, edge.Soft(float2(turn * 2.1 + 7.0, 3.5 + k), thing + 66u)));
        }
float film = up * (0.35 + 0.65 * edge.Rough(face * 5.0, thing + 10u)) * (0.55 + 0.75 * edge.Knot(int2(thing, 11), 24u));
film *= 1.0 - 0.75 * smoothstep(0.50, 0.68, edge.Rough(float2(face.x * 4.0 + 0.5 * sin(face.y * 9.0), face.y * 12.0), thing + 12u));
color = lerp(color, float3(0.300, 0.275, 0.225), 0.24 * film);
smoothness -= 0.20 * film;
)FRUSE");

    inline constexpr TCHAR End[] = TEXT(R"FRUSE(
UseSmoothness = saturate(smoothness);
return max(color, 0.0);
)FRUSE");

    inline FString Code(EStuff Stuff)
    {
        const bool bStands = Stuff != EStuff::Board && Stuff != EStuff::Cloth;
        return FString(Place) + (Stuff == EStuff::Paint ? Painted : Stuff == EStuff::Board ? Boarded : Stuff == EStuff::Cloth ? Woven : Stuff == EStuff::Wood ? Lacquered : Moulded) + (bStands ? FString::Printf(TEXT("const bool timber = %s;\n"), Stuff == EStuff::Wood ? TEXT("true") : TEXT("false")) + Stood : FString()) + (Stuff == EStuff::Paper ? FString(Carried) + Filed : FString()) + End;
    }
}
