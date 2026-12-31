#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsDrySurfaceDetail
{
    inline const FName EnabledParameter(TEXT("FrontRoomsDryDetail"));

    inline constexpr TCHAR Shader[] = TEXT(R"FRDRY(
// UE material custom-node support for the authored dry-wall (1) and vinyl-floor (10) treatments.
// Inputs are in the source geometric frame. Map vectors are linear floats and normal slopes are signed.
// Decode the base normal into source tangent space before this stage. Project its output to the UE surface frame once.
struct FRDryMaterial
{
    float3 Color;
    float3 TangentNormal;
    float Smoothness;
    float Cavity;
};

struct FRDrySurface
{
    uint Hash(uint3 cell, uint salt)
    {
        uint n = cell.x * 73856093u ^ cell.y * 19349663u ^ cell.z * 83492791u ^ salt * 2654435761u;
        n ^= n >> 16;
        n *= 0x7feb352du;
        n ^= n >> 15;
        n *= 0x846ca68bu;
        n ^= n >> 16;
        return n;
    }

    float4 Bytes(uint3 cell, uint salt)
    {
        uint n = Hash(cell, salt);
        return float4(n & 255u, (n >> 8) & 255u, (n >> 16) & 255u, n >> 24) / 255.0;
    }

    uint WrapIndex(float index, float period)
    {
        return (uint)(index - period * floor(index / period));
    }

    float Noise(float x, uint seed)
    {
        float i = floor(x);
        float f = x - i;
        uint u = (uint)(int)i;
        float p = (Hash(uint3(u, seed, 7u), 3u) & 65535u) / 65535.0;
        float q = (Hash(uint3(u + 1u, seed, 7u), 3u) & 65535u) / 65535.0;
        return lerp(p, q, f * f * (3.0 - 2.0 * f));
    }

    uint WallId(float3 world, float3 normal)
    {
        bool useX = abs(normal.x) >= abs(normal.z);
        uint signBit = (useX ? normal.x : normal.z) >= 0.0 ? 1u : 0u;
        int plane = (int)round(dot(world, normal) * 4.0);
        uint periodic = (uint)((plane % 768 + 768) % 768);
        return periodic * 4u + (useX ? 0u : 2u) + signBit;
    }

    float Line(float distance, float width, float footprint)
    {
        return saturate((0.5 * (width + footprint) - abs(distance)) / footprint) * saturate(width / footprint);
    }

    float4 PackedAt(Texture2D data, SamplerState filter, float2 uv, float footprint, float texelMetres, float lodBias)
    {
        float mip = max(log2(max(footprint, 1e-6) / texelMetres), 0.0) + lodBias;
        return data.SampleLevel(filter, float2(uv.x, 1.0 - uv.y), mip);
    }

    float3 CombineNormals(float3 baseNormal, float3 overlay)
    {
        float3 t = normalize(baseNormal) + float3(0.0, 0.0, 1.0);
        float3 u = overlay * float3(-1.0, -1.0, 1.0);
        return t * (dot(t, u) / t.z) - u;
    }

    float Footprint(float3 world, float3 normal, float3 camera, float projectionY, float viewportHeight)
    {
        float3 viewRay = camera - world;
        float distance = max(length(viewRay), 1e-4);
        float facing = max(abs(dot(normal, viewRay / distance)), 0.2);
        return max((2.0 * distance) / (max(abs(projectionY), 1e-3) * max(viewportHeight, 1.0) * facing), 1e-5);
    }

    void PaintRelief(Texture2D detail, SamplerState filter, float2 metres, float footprint, float span, float amplitude,
        inout FRDryMaterial surface)
    {
        span = max(span, 0.001);
        float texel = span / 512.0;
        float4 paint = PackedAt(detail, filter, metres / span, footprint, texel, 0.0);
        float fade = saturate(1.5 - footprint / (3.0 * texel));
        float2 slope = (paint.rg - 0.5) * (0.25 * amplitude * fade);
        surface.TangentNormal = CombineNormals(surface.TangentNormal, normalize(float3(-slope, 1.0)));
        surface.Smoothness += (paint.b - 0.5) * (0.4 * fade);
        surface.Color *= 1.0 + (paint.a - 0.5) * (0.4 * fade);
    }

    // Unreal only (gen_unreal_maps.py, Metal_Handled_D). Its mips average to the plain metal, so nothing has to fade.
    // From is the way from the thing's pivot in metres and own its axes. Measured along those, the marks keep their size on a
    // stretched cube, whose mesh UVs are no metres, and stay where they are on a turning door.
    void HandledMetal(Texture2D marks, SamplerState filter, float3 from, float3 normal, float3x3 own, float3x3 tangentToWorld,
        float footprint, float span, float amplitude, inout FRDryMaterial surface)
    {
        own = float3x3(normalize(own[0]), normalize(own[1]), normalize(own[2]));
        float3 facing = abs(mul(own, normal));
        bool lid = facing.z >= max(facing.x, facing.y);
        float3 right = !lid && facing.x >= facing.y ? own[1] : own[0], rise = lid ? own[1] : own[2];
        float4 mark = PackedAt(marks, filter, float2(dot(from, right), dot(from, rise)) / span, footprint, span / 1024.0, 0.0);
        float2 slope = (mark.rg - 0.5) * (0.25 * amplitude);
        float3 tilt = mul(tangentToWorld, right * slope.x + rise * slope.y);
        surface.TangentNormal = normalize(surface.TangentNormal - float3(tilt.xy, 0.0));
        surface.Smoothness += (mark.b - 0.5) * (0.8 * amplitude);
        surface.Color *= 1.0 + (mark.a - 0.5) * (0.4 * amplitude);
    }

)FRDRY")
    TEXT(R"FRDRY(
    void Gypsum(Texture2D marks, SamplerState filter, float3 p, float3 n, float2 metres, float footprint,
        float4 a, float4 b, float4 c, float ceilingHeight, float initialNormalY, inout FRDryMaterial surface)
    {
        const float boardWidth = 1.2;
        uint wall = WallId(p, n);
        float4 wallRandom = Bytes(uint3(wall, 0u, 0u), 31u);
        float y = p.y;
        float u = metres.x + wallRandom.x * boardWidth;
        float board = floor(u / boardWidth);
        float boardU = u - board * boardWidth;
        float side = boardU < 0.5 * boardWidth ? -1.0 : 1.0;
        float jointDistance = min(boardU, boardWidth - boardU);
        uint joint = WrapIndex(board + (side > 0.0 ? 1.0 : 0.0), 160.0);
        float4 jointRandom = Bytes(uint3(wall, joint, 1u), 32u);
        float4 coatRandom = Bytes(uint3(wall, joint, 7u), 38u);
        float feather = 0.13 + 0.05 * jointRandom.x;
        float coatNoise = 0.6 * Noise(y * 1.3 + jointRandom.y * 37.0, joint * 7u + wall)
            + 0.4 * Noise(y * 4.1 + coatRandom.x * 19.0, joint * 7u + wall + 1u);
        float coat = (0.35 + 0.65 * coatNoise) * (0.3 + 0.7 * coatRandom.y);
        float band = (1.0 - smoothstep(0.35 * feather, feather, jointDistance)) * coat;
        float flashing = jointRandom.z < 0.78 ? -(0.55 + 0.45 * jointRandom.w) : (0.5 + 0.5 * jointRandom.w);
        surface.Smoothness += a.x * flashing * band;
        surface.Color *= 1.0 + a.y * band;
        float crown = (0.00045 + 0.0004 * jointRandom.y) * coat;
        float distanceRatio = saturate(jointDistance / feather);
        surface.TangentNormal.x += -side * 4.0 * crown * distanceRatio * (1.0 - distanceRatio * distanceRatio) / feather;
        surface.Smoothness -= 0.025 * Line(jointDistance - 0.026, 0.002, footprint) * coat;

        uint boardId = WrapIndex(board, 160.0);
        float4 boardRandom = Bytes(uint3(wall, boardId, 2u), 33u);
        float studIndex = round(boardU / 0.4);
        float rowStart = 0.15 + 0.06 * boardRandom.x;
        float rowIndex = round((y - rowStart) / 0.3);
        float screwY = rowStart + 0.3 * rowIndex;
        float4 screwRandom = Bytes(uint3(wall, boardId * 4u + (uint)studIndex, WrapIndex(rowIndex, 64.0) + 3u), 34u);
        float2 screwOffset = float2(boardU - studIndex * 0.4 - (screwRandom.x - 0.5) * 0.012,
            y - screwY - (screwRandom.w - 0.5) * 0.08);
        float r = length(screwOffset);
        float spotRadius = 0.016 + 0.01 * frac(screwRandom.x * 7.0);
        float visibility = (screwRandom.y < 0.55 ? 0.0 : (screwRandom.y < 0.9 ? 0.3 : 0.8)) * a.z;
        visibility *= step(0.05, screwY) * step(screwY, ceilingHeight - 0.05);
        float spot = (1.0 - smoothstep(0.45 * spotRadius, spotRadius + 0.5 * footprint, r)) * visibility;
        surface.Smoothness -= 0.03 * spot;
        surface.Color *= 1.0 + 0.004 * spot;
        float popped = (screwRandom.z > 0.967 ? 1.0 : 0.0) * a.z * step(0.05, screwY);
        const float popRadius = 0.006;
        float2 popSlope = r > 1e-5 && r < popRadius ? screwOffset / r * (0.0008 * saturate(r / popRadius) / popRadius) : 0.0;
        surface.TangentNormal.xy += popSlope * popped;
        surface.Color *= 1.0 + popSlope.y * popped * 0.6;
        surface.Color *= 1.0 - 0.12 * Line(r - popRadius, 0.0008, footprint) * popped;

        float passWidth = 0.55 + 0.15 * wallRandom.y;
        float passU = metres.x + 0.07 * (Noise(y * 0.9 + wallRandom.z * 13.0, wall * 3u + 11u) - 0.5)
            + wallRandom.w * passWidth;
        float passIndex = floor(passU / passWidth);
        float passLocal = passU - passIndex * passWidth;
        float lapDistance = min(passLocal, passWidth - passLocal);
        float4 passRandom = Bytes(uint3(wall, WrapIndex(passIndex, 1024.0), 4u), 35u);
        float lap = (1.0 - smoothstep(0.012, 0.05, lapDistance)) * passRandom.x * passRandom.x * 1.5;
        float runOut = smoothstep(0.25, 0.7, y) * (1.0 - smoothstep(ceilingHeight - 0.5, ceilingHeight - 0.1, y));
        surface.Smoothness += b.x * ((passRandom.y - 0.5) * 0.6 + lap * runOut);

        float2 boardPosition = float2(metres.x, y);
        float2 patchCell = floor(boardPosition / float2(1.2, 0.9));
        uint2 patchId = uint2(WrapIndex(patchCell.x, 1024.0), WrapIndex(patchCell.y, 16.0));
        float4 patch0 = Bytes(uint3(wall, patchId.x, patchId.y + 8u), 36u);
        float4 patch1 = Bytes(uint3(wall, patchId.x, patchId.y + 40u), 37u);
        float2 halfSize = float2(0.06 + 0.18 * patch0.y, 0.05 + 0.13 * patch0.z);
        float2 patchCenter = (patchCell + 0.25 + 0.5 * patch1.xy) * float2(1.2, 0.9);
        float2 signedEdge = abs(boardPosition - patchCenter) - halfSize + 0.03;
        float roundedDistance = length(max(signedEdge, 0.0)) + min(max(signedEdge.x, signedEdge.y), 0.0) - 0.03;
        float edgeFade = 0.02 + 0.04 * patch1.z;
        float patch = (1.0 - smoothstep(-0.3 * edgeFade, edgeFade, roundedDistance))
            * (patch0.x < b.y ? 1.0 : 0.0) * step(0.15, patchCenter.y);
        surface.Smoothness += b.z * (patch1.w < 0.7 ? 1.0 : -0.7) * patch;
        surface.Color *= 1.0 + (patch0.w - 0.5) * 0.4 * b.z * patch;

        float cutDepth = b.w * (0.75 + 0.5 * Noise(metres.x * 2.3 + wallRandom.y * 9.0, wall + 77u));
        float cut = smoothstep(ceilingHeight - cutDepth - 0.01, ceilingHeight - cutDepth + 0.01, y);
        surface.Smoothness += cut * (wallRandom.z < 0.5 ? 0.025 : -0.02);
        float brush = Noise(y * 700.0 + Noise(metres.x * 3.0, wall + 5u) * 9.0, wall + 9u) - 0.5;
        surface.TangentNormal.y += cut * brush * 0.03 * saturate(0.0025 / footprint - 0.3);

        float chair = smoothstep(0.70, 0.78, y) * (1.0 - smoothstep(0.92, 1.0, y))
            * smoothstep(0.55, 0.85, Noise(metres.x * 1.3 + wallRandom.x * 21.0, wall + 13u)) * c.x;
        surface.Smoothness += 0.05 * chair;
        surface.Color *= 1.0 - 0.03 * chair;
        if (y < 0.62)
        {
            float2 wear = PackedAt(marks, filter, float2(metres.x / 4.8, y / 0.6), footprint, 4.8 / 2048.0, 0.0).rg;
            wear = saturate(wear * c.y);
            surface.Color = lerp(surface.Color, surface.Color * 0.18 + 0.02, wear.r * 0.85);
            surface.Smoothness += 0.06 * (wear.r - wear.g);
            surface.Color *= 1.0 + 0.06 * wear.g;
        }

        surface.Color *= 1.0 + (a.w * saturate(footprint / 0.0025)) * initialNormalY;
    }

)FRDRY")
    TEXT(R"FRDRY(
    void Vct(Texture2D detail, Texture2D marks, SamplerState detailFilter, SamplerState marksFilter,
        float2 metres, float footprint, float span, float4 a, float4 b, float4 c,
        bool reduced, inout FRDryMaterial surface)
    {
        float2 bend = float2(
            Noise(dot(metres, float2(0.8, 0.6)) * 0.55, 201u) + Noise(dot(metres, float2(-0.28, 0.96)) * 0.9, 202u) - 1.0,
            Noise(dot(metres, float2(0.6, -0.8)) * 0.6, 203u) + Noise(dot(metres, float2(0.96, 0.28)) * 1.1, 204u) - 1.0);
        surface.TangentNormal.xy += bend * tan(radians(a.w));

        float tileSize = c.x;
        if (tileSize > 0.01)
        {
            float2 tileUV = metres / tileSize;
            float2 tileCoord = floor(tileUV);
            uint2 tileId = uint2(WrapIndex(tileCoord.x, 640.0), WrapIndex(tileCoord.y, 640.0));
            float4 tile = Bytes(uint3(tileId, 0u), 121u);
            float joint = Bytes(uint3(tileId, 1u), 122u).x;
            surface.Smoothness += a.x * (2.0 * tile.x - 1.0);
            surface.Color *= 1.0 + a.y * (2.0 * tile.y - 1.0);
            surface.TangentNormal.xy += (2.0 * tile.zw - 1.0) * tan(radians(a.z));
            float2 f = frac(tileUV);
            float2 edgeDistance = min(f, 1.0 - f) * tileSize;
            float seamMask = Line(min(edgeDistance.x, edgeDistance.y), 0.0011 + 0.0012 * joint, footprint);
            surface.Color *= 1.0 - b.x * 0.55 * seamMask;
            surface.Smoothness -= b.x * 0.25 * seamMask;
            surface.Cavity *= 1.0 - 0.4 * seamMask;
        }

        if (abs(c.z) > 0.0 && !reduced)
        {
            span = max(span, 0.1);
            float texel = span / 1024.0;
            float3 buffer = PackedAt(detail, detailFilter, metres / span, footprint, texel, max(c.w, 0.0)).rgb;
            float fade = c.w > 0.5 ? 0.0 : saturate(1.5 - footprint / (3.0 * texel));
            surface.TangentNormal.xy += (buffer.rg - 0.5) * (0.25 * c.z * fade);
            surface.Smoothness += (buffer.b - 0.5) * (0.4 * c.z);
        }

        float trafficWear = b.w * (0.7 + 0.6 * (Noise(dot(metres, float2(0.35, 0.21)), 205u) - 0.5));
        surface.Smoothness += 0.05 * c.y - trafficWear;
        surface.Color *= lerp(1.0, float3(0.97, 0.93, 0.80), c.y);

        const float markSpan = 0.6;
        float2 marksUV = metres / markSpan;
        float2 markCoord = floor(marksUV);
        uint2 markId = uint2(WrapIndex(markCoord.x, 320.0), WrapIndex(markCoord.y, 320.0));
        float4 mark = Bytes(uint3(markId, 7u), 123u);
        if (mark.x < b.y)
        {
            float2 g = frac(marksUV) - 0.5;
            if (mark.y > 0.5) g = float2(-g.y, g.x);
            if (frac(mark.y * 2.0) > 0.5) g = -g;
            if (mark.w > 0.5) g.x = -g.x;
            float2 atlas = (g + 0.5) * 0.5 + float2(mark.z < 0.5 ? 0.0 : 0.5, frac(2.0 * mark.z) < 0.5 ? 0.0 : 0.5);
            float2 wear = saturate(PackedAt(marks, marksFilter, atlas, footprint, markSpan / 512.0, 0.0).rg * b.z);
            surface.Color = lerp(surface.Color, 0.16 * surface.Color + 0.015, 0.85 * wear.r);
            surface.Smoothness -= dot(wear, float2(0.1, 0.18));
            surface.Color *= 1.0 + 0.1 * wear.g;
        }
    }

    FRDryMaterial Apply(Texture2D detail, Texture2D wear, SamplerState detailSampler, SamplerState wearSampler,
        float3 pos, float3 geometricNormal, float2 metres, float footprint, float4 kind, float4 a, float4 b, float4 c,
        float ceilingHeight, bool reduced, FRDryMaterial surface)
    {
        float mapY = surface.TangentNormal.y;
        if (kind.x == 1.0)
        {
            if (kind.z > 0.0 && !reduced)
                PaintRelief(detail, detailSampler, metres, footprint, kind.y, kind.z, surface);
            Gypsum(wear, wearSampler, pos, geometricNormal, metres, footprint, a, b, c, ceilingHeight, mapY, surface);
        }
        else if (kind.x == 10.0)
        {
            Vct(detail, wear, detailSampler, wearSampler, metres, footprint, kind.y, a, b, c, reduced, surface);
        }
        surface.Color = max(surface.Color, 0.0);
        return surface;
    }
};
)FRDRY");


    // FrontRoomsSurface.shader, FRDetailBlock. Each course is offset by half a block.
    inline constexpr TCHAR PaintedBlockShader[] = TEXT(R"FRBLOCK(
struct FRPaintedBlock
{
    FRDryMaterial Apply(Texture2D marks, SamplerState filter, float3 pos, float3 normal, float2 metres,
        float px, float4 a, float4 b, float4 c, float originalNormalY, FRDryMaterial surface)
    {
        FRDrySurface common;
        const float width = 0.4;
        const float height = 0.2;
        const float jointWidth = 0.0095;
        uint wall = common.WallId(pos, normal);
        float row = floor(metres.y / height);
        float y = metres.y - row * height;
        float along = metres.x - (common.WrapIndex(row, 2.0) == 1u ? 0.5 * width : 0.0);
        float column = floor(along / width);
        float x = along - column * width;
        uint3 id = uint3(wall, common.WrapIndex(row, 1024.0), common.WrapIndex(column, 480.0));
        float4 paint = common.Bytes(id, 111u);
        float4 shape = common.Bytes(id, 112u);
        float vertical = common.Line(min(x, width - x), jointWidth, px);
        float horizontal = common.Line(min(y, height - y), jointWidth, px);
        float joint = max(vertical, horizontal);
        float face = 1.0 - joint;
        surface.Smoothness += a.x * (paint.x * 2.0 - 1.0) * face;
        surface.Color *= 1.0 + a.y * (paint.y * 2.0 - 1.0) * face;
        float2 tilt = (paint.zw * 2.0 - 1.0) * tan(radians(a.z));
        float bow = a.w * 0.001 * (0.35 + 0.65 * shape.x) * (shape.y < 0.8 ? 1.0 : -0.6);
        float2 centre = float2(x / width, y / height) - 0.5;
        float2 gradient = -8.0 * bow * centre * (1.0 - 4.0 * centre.yx * centre.yx) / float2(width, height);
        float2 slope = (tilt - gradient) * face;
        surface.TangentNormal.xy += slope;
        surface.Smoothness -= b.x * joint;
        surface.Color *= 1.0 - b.y * horizontal * (y < 0.5 * height ? 1.0 : -0.4);
        surface.Color *= 1.0 - b.y * 0.3 * vertical;
        surface.Cavity *= 1.0 - 0.15 * joint;

        float2 group = floor(float2(column, row) / float2(5.0, 6.0));
        uint3 groupId = uint3(wall, common.WrapIndex(group.x, 96.0), common.WrapIndex(group.y, 256.0) + 9u);
        float4 patch = common.Bytes(groupId, 113u);
        if (patch.x < b.z)
        {
            float2 local = float2(column, row) - group * float2(5.0, 6.0);
            float2 first = floor(patch.yw * 3.0);
            float2 last = first + 1.0 + floor(float2(patch.z * 2.5, frac(patch.y * 7.0) * 3.0));
            if (all(local >= first) && all(local <= last))
            {
                float2 repaint = common.Bytes(groupId, 114u).xy;
                surface.Smoothness += b.w * (repaint.x < 0.65 ? 1.0 : -0.8);
                surface.Color *= 1.0 + (repaint.y - 0.5) * 0.05;
            }
        }
        [branch]
        if (metres.y < 0.62 && c.x > 0.0)
        {
            float2 uv = metres / float2(4.8, 0.6);
            float2 wear = saturate(common.PackedAt(marks, filter, uv, px, 4.8 / 2048.0, 0.0).rg * c.x);
            surface.Color = lerp(surface.Color, surface.Color * 0.18 + 0.02, wear.r * 0.85);
            surface.Smoothness += dot(wear, float2(0.06, -0.08));
            surface.Color *= 1.0 + 0.06 * wear.g;
        }
        surface.Color *= 1.0 + c.y * saturate(px / 0.003) * (slope.y + 0.5 * originalNormalY);
        surface.Color = max(surface.Color, 0.0);
        return surface;
    }
};
)FRBLOCK");

    // FrontRoomsSurface.shader detail kinds 2, 3 and 8 use the packed stains atlas, without fine relief.
    inline constexpr TCHAR CarpetAndCeilingShader[] = TEXT(R"FRDRYC(
struct FRDryCarpetAndCeiling
{
    void CarpetTiles(Texture2D marks, SamplerState filter, float2 m, float px, float2 viewAlongSurface,
        float4 valuesA, float4 valuesB, inout FRDryMaterial surface)
    {
        FRDrySurface common;
        const float TS = 0.6;
        float2 cf = floor(m / TS);
        uint2 c = uint2(common.WrapIndex(cf.x, 320.0), common.WrapIndex(cf.y, 320.0));
        float2 f = m / TS - cf;
        float4 h = common.Bytes(uint3(c, 0u), 41u);
        float lot = (valuesA.x * (h.x * 2.0 - 1.0));
        float hue = (valuesA.y * (h.y * 2.0 - 1.0));
        surface.Color *= float3(1.0 + lot + hue, 1.0 + lot, 1.0 + lot - hue);
        float fresh = h.z < valuesB.x ? 1.0 : 0.0;
        surface.Color = lerp(surface.Color, surface.Color * (1.0 + valuesB.y) + 0.004, fresh);
        // the lay: the map's quarter-turn (tiles with cx + cy even lie along v, odd along u), a few degrees off per tile
        float ang = ((c.x + c.y) % 2u == 0u ? 1.5707963 : 0.0) + (h.w - 0.5) * 0.35;
        float2 lay = float2(cos(ang), sin(ang));
        float vl = length(viewAlongSurface);
        float along = vl > 1e-4 ? dot(-viewAlongSurface / vl, lay) : 0.0;
        surface.Color *= 1.0 + valuesA.z * along * saturate(vl * 1.4) * (1.0 - 0.5 * fresh);
        // seams: each edge open or tight
        float2 e = min(f, 1.0 - f) * TS;
        bool ex = e.x < e.y;
        float edgeI = ex ? cf.x + (f.x > 0.5 ? 1.0 : 0.0) : cf.y + (f.y > 0.5 ? 1.0 : 0.0);
        float4 he = common.Bytes(uint3(common.WrapIndex(edgeI, 320.0), common.WrapIndex(ex ? cf.y : cf.x, 320.0), ex ? 5u : 6u), 42u);
        float open = he.x * he.x;
        surface.Color *= 1.0 - (common.Line(min(e.x, e.y), 0.0008 + 0.0014 * open, px) * (0.2 + 0.5 * open) * valuesA.w);
        // a corner lifted 2-3 mm (one tile in forty): it catches the light
        float4 hc = common.Bytes(uint3(c, 2u), 43u);
        float2 corner = float2(hc.y < 0.5 ? 0.0 : 1.0, frac(hc.y * 2.0) < 0.5 ? 0.0 : 1.0);
        float lift = (hc.x < 0.025 ? 1.0 : 0.0) * (1.0 - smoothstep(0.02, 0.09, length(f - corner) * TS));
        surface.TangentNormal.xy += (normalize(corner - f + 1e-4) * 0.035 * lift);
        surface.Color *= 1.0 + (0.03 * lift);
        // a stain from the atlas (quadrant 0 or 1), turned by quarter turns
        float4 hs = common.Bytes(uint3(c, 3u), 44u);
        [branch]
        if (hs.x < valuesB.z)
        {
            float2 g = f - 0.5;
            if (hs.y > 0.5) g = float2(-g.y, g.x);
            if (frac(hs.y * 2.0) > 0.5) g = -g;
            float2 auv = (g + 0.5) * 0.5 + float2(hs.z < 0.5 ? 0.0 : 0.5, 0.0);
            float4 st = common.PackedAt(marks, filter, auv, px, TS / 512.0, 0.0);
            float body = st.r * valuesB.w;
            surface.Color = lerp(surface.Color, surface.Color * float3(0.62, 0.50, 0.38), body);
            surface.Color *= 1.0 - 0.22 * st.g * valuesB.w;
        }
    }

)FRDRYC")
    TEXT(R"FRDRYC(
    void CeilingPanels(Texture2D marks, SamplerState filter, float2 m, float px, float damp,
        float4 valuesA, float4 valuesB, float4 valuesC, inout FRDryMaterial surface)
    {
        FRDrySurface common;
        const float TS = 0.6, HALF_TBAR = 0.0119;
        float2 cf = floor(m / TS);
        uint2 c = uint2(common.WrapIndex(cf.x, 320.0), common.WrapIndex(cf.y, 320.0));
        float2 g = m / TS - cf - 0.5;
        float2 e = (0.5 - abs(g)) * TS;
        float de = min(e.x, e.y);
        float tile = smoothstep(HALF_TBAR - 0.5 * px, HALF_TBAR + 0.5 * px, de);
        float4 h = common.Bytes(uint3(c, 0u), 51u);
        float4 h2 = common.Bytes(uint3(c, 1u), 52u);
        float fresh = h.y < valuesA.y ? 1.0 : 0.0;
        float age = (h.x * 2.0 - 1.0) * (1.0 - fresh);
        float3 tone = float3(1.0 + valuesA.x * age, 1.0 + valuesA.x * age, 1.0 + valuesA.x * age * 1.7);
        float newLift = (valuesC.y > 0.0 ? valuesC.y : 0.035);
        tone = lerp(tone, float3(1.0 + newLift, 1.0 + newLift, 1.0 + 1.4 * newLift), fresh);
        surface.Color *= lerp(float3(1.0, 1.0, 1.0), tone, tile);
        // sag toward the room: h = s (1 - 4 gx^2)(1 - 4 gy^2); the normal tilts out from the middle; and a small tilt
        float sag = valuesA.z * 0.001 * (0.2 + 0.45 * h.z + 0.6 * damp) * (1.0 - 0.6 * fresh);
        float ax = 1.0 - 4.0 * g.x * g.x, ay = 1.0 - 4.0 * g.y * g.y;
        float2 grad = sag * float2(-8.0 * g.x * ay, -8.0 * g.y * ax) / TS;
        float2 tl = (h2.xy * 2.0 - 1.0) * tan(radians(valuesA.w));
        surface.TangentNormal.xy += ((tl - grad) * tile);
        // pushed up at one edge: tilted up toward it, the plenum's dark along it
        float4 h3 = common.Bytes(uint3(c, 2u), 53u);
        if (h3.x < valuesB.y)
        {
            float sideI = floor(h3.y * 4.0);
            float2 dir = sideI < 1.0 ? float2(1.0, 0.0) : sideI < 2.0 ? float2(-1.0, 0.0) : sideI < 3.0 ? float2(0.0, 1.0) : float2(0.0, -1.0);
            float lift = 0.004 + 0.006 * h3.z;
            surface.TangentNormal.xy += (dir * (lift / TS) * tile);
            float dEdge = (0.5 - dot(g, dir)) * TS - HALF_TBAR;
            float gapW = lift * 0.7;
            surface.Color *= 1.0 - (0.8 * common.Line(dEdge - 0.5 * gapW, gapW, px) * tile);
        }
        // the edges soiled by the air leaking round them
        float soil = (1.0 - smoothstep(HALF_TBAR, HALF_TBAR + 0.02 + 0.025 * h2.z, de)) * tile * (0.3 + 0.7 * h2.w) * valuesB.x;
        surface.Color *= 1.0 - 0.12 * soil;
        // a water stain, more often where it is damp
        float4 hs = common.Bytes(uint3(c, 3u), 54u);
        [branch]
        if (hs.x < valuesB.z * (0.5 + damp))
        {
            float2 q = g;
            if (hs.y > 0.5) q = float2(-q.y, q.x);
            if (frac(hs.y * 2.0) > 0.5) q = -q;
            float2 auv = (q + 0.5) * 0.5 + float2(hs.z < 0.5 ? 0.0 : 0.5, 0.5);
            float4 st = common.PackedAt(marks, filter, auv, px, TS / 512.0, 0.0);
            float k = (valuesB.w * tile);
            surface.Color = lerp(surface.Color, surface.Color * float3(0.93, 0.86, 0.70), st.r * k);
            surface.Color = lerp(surface.Color, surface.Color * float3(0.70, 0.58, 0.42), st.g * k);
        }
        // the flange bows between the hangers: a tilt across the bar that wanders along it
        float onBar = 1.0 - tile;
        bool barAlongV = e.x < e.y;
        float wob = (common.Noise((barAlongV ? m.y : m.x) * 1.6, common.WrapIndex(barAlongV ? cf.x : cf.y, 320.0) + 61u) - 0.5) * 2.0;
        float wt = tan(radians(valuesC.x)) * wob * onBar;
        surface.TangentNormal.xy += (barAlongV ? float2(wt, 0.0) : float2(0.0, wt));
    }

)FRDRYC")
    TEXT(R"FRDRYC(
    float Noise2(float2 x, uint seed)
    {
        FRDrySurface common;
        float2 i = floor(x), f = x - i;
        f = f * f * (3.0 - 2.0 * f);
        uint2 k = (uint2)(int2)i;
        float a = (common.Hash(uint3(k, seed), 5u) & 0xffffu) / 65535.0;
        float b = (common.Hash(uint3(k + uint2(1u, 0u), seed), 5u) & 0xffffu) / 65535.0;
        float c = (common.Hash(uint3(k + uint2(0u, 1u), seed), 5u) & 0xffffu) / 65535.0;
        float d = (common.Hash(uint3(k + uint2(1u, 1u), seed), 5u) & 0xffffu) / 65535.0;
        return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
    }

    void Broadloom(Texture2D marks, SamplerState filter, float2 m, float px, float2 viewAlongSurface,
        float4 m1, float4 m2, float4 valuesA, float4 valuesB, float4 valuesC, inout FRDryMaterial surface)
    {
        FRDrySurface common;
        const float RW = 192.0 / 52.0, PL = 9.6;
        // the roll and the piece of it this point lies on
        float rx = m.x + 1.37;
        float ri = floor(rx / RW);
        float fx = rx - ri * RW;
        uint roll = common.WrapIndex(ri, 52.0);
        float4 hr = common.Bytes(uint3(roll, 0u, 0u), 101u);
        float ry = m.y + hr.x * PL;
        float pj = floor(ry / PL);
        float fy = ry - pj * PL;
        uint piece = common.WrapIndex(pj, 20.0);
        float4 hp = common.Bytes(uint3(roll, piece, 1u), 102u);
        float4 hp2 = common.Bytes(uint3(roll, piece, 2u), 103u);
        // the dye lot
        float lot = (valuesA.x * (hp.x * 2.0 - 1.0));
        float hue = (valuesA.y * (hp.y * 2.0 - 1.0));
        surface.Color *= float3(1.0 + lot + hue, 1.0 + lot, 1.0 + lot - 1.5 * hue);
        // the lay: along +v, or turned end for end, a few degrees off, and wandering inside the piece (walked, vacuumed and
        // crushed one way here and another there: soft patches a metre or two across); lighter looking along it, darker against
        float2 pq = float2(fx, fy);
        float wander = Noise2(pq * 0.55 + hp.xy * 31.0, roll * 13u + piece) * 2.0 - 1.0;
        float ang = (hp.z < valuesC.x ? -1.5707963 : 1.5707963) + (hp.w - 0.5) * 0.10 + wander * valuesC.z;
        float2 lay = float2(cos(ang), sin(ang));
        float vl = length(viewAlongSurface);
        float along = vl > 1e-4 ? dot(-viewAlongSurface / vl, lay) : 0.0;
        surface.Color *= 1.0 + valuesA.z * along * saturate(vl * 1.4);
        // the seams: a hairline over the tape, both edges peaking about 1 mm in a soft ridge 2-3 cm wide
        float ds = min(fx, RW - fx);
        float de = min(fy, PL - fy);
        float sideS = fx < 0.5 * RW ? 1.0 : -1.0;
        float sideE = fy < 0.5 * PL ? 1.0 : -1.0;
        float gap = max(common.Line(ds, 0.0025, px), common.Line(de, 0.0025, px));
        surface.Color *= 1.0 - valuesA.w * 0.45 * gap;
        surface.Cavity *= 1.0 - valuesA.w * 0.3 * gap;
        const float W0 = 0.022;
        float pk = 0.0012 * valuesA.w * saturate(0.06 / px - 0.5);
        float gS = pk * (-2.0 * ds / (W0 * W0)) * exp(-(ds * ds) / (W0 * W0));
        float gE = pk * (-2.0 * de / (W0 * W0)) * exp(-(de * de) / (W0 * W0));
        surface.TangentNormal.xy -= float2(gS * sideS, gE * sideE);
        // buckles: up to two long soft ridges in a piece that let go, mostly across the roll, stopping short of the seams
        [branch]
        if (hp2.x < valuesB.x)
        {
            float2 q = float2(fx, fy);
            float edge = smoothstep(0.0, 0.35, min(ds, de));
            float2 grad = float2(0.0, 0.0);
            float lift = 0.0;
            for (uint k = 0u; k < 2u; k++)
            {
                float4 hk = common.Bytes(uint3(roll, piece, 3u + k), 104u + k);
                float on = (k == 0u || hp2.y < 0.45) ? 1.0 : 0.0;
                float2 c = float2(RW * (0.15 + 0.7 * hk.x), PL * (0.12 + 0.76 * hk.y));
                float a = (hk.z - 0.5) * 0.9;
                float2 dir = float2(cos(a), sin(a));
                float2 nrm = float2(-dir.y, dir.x);
                float halfLen = 0.6 + 1.2 * hk.w;
                float w = 0.08 + 0.12 * frac(hk.x * 7.31);
                float hgt = valuesB.y * 0.001 * (0.5 + 0.5 * frac(hk.y * 5.17)) * on;
                float s = dot(q - c, dir);
                float d = dot(q - c, nrm) + 0.10 * (common.Noise(s * 1.1 + hk.z * 17.0, roll * 31u + piece + k * 7u) - 0.5);
                float env = (1.0 - smoothstep(halfLen - 0.5, halfLen, abs(s))) * edge;
                float hh = hgt * env * exp(-(d * d) / (w * w));
                grad += (-2.0 * d / (w * w)) * hh * nrm;
                lift += hh;
            }
            surface.TangentNormal.xy -= (grad * saturate(0.3 / px - 0.5));
            // the crest's loops open up a little (lighter), as stretched pile does
            surface.Color *= 1.0 + (3.5 * lift);
        }
        // spills and water marks: some 1.6 m cells (120 in 192 m) hold one, the atlas square 0.45-1.0 m, turned
        const float SC = 1.6;
        float2 sc = floor(m / SC);
        uint3 sid = uint3(common.WrapIndex(sc.x, 120.0), common.WrapIndex(sc.y, 120.0), 4u);
        float4 hs = common.Bytes(sid, 106u);
        [branch]
        if (hs.x < valuesB.z)
        {
            float4 hs2 = common.Bytes(sid, 107u);
            float S = 0.45 + 0.55 * hs2.x;
            float2 c = (sc + 0.5) * SC + (hs2.yz - 0.5) * (SC - S);
            float2 g = (m - c) / S;
            if (max(abs(g.x), abs(g.y)) < 0.5)
            {
                if (hs.y > 0.5) g = float2(-g.y, g.x);
                if (frac(hs.y * 2.0) > 0.5) g = -g;
                bool water = hs.w < 0.35;
                float2 auv = (g + 0.5) * 0.5 + (water ? float2(0.0, 0.5) : float2(hs.z < 0.5 ? 0.0 : 0.5, 0.0));
                float4 st = common.PackedAt(marks, filter, auv, px, S / 512.0, 0.0);
                float k = valuesB.w;
                if (water)
                {
                    surface.Color = lerp(surface.Color, surface.Color * float3(0.88, 0.82, 0.70), st.r * k);
                    surface.Color = lerp(surface.Color, surface.Color * float3(0.64, 0.54, 0.42), st.g * k);
                }
                else
                {
                    surface.Color = lerp(surface.Color, surface.Color * float3(0.62, 0.50, 0.38), st.r * k);
                    surface.Color *= 1.0 - 0.22 * st.g * k;
                }
                surface.Smoothness += 0.02 * st.g * k;
            }
        }
        // crushed where the floor is dirtiest and where people walked most (patches inside the piece): the loops flattened (less
        // relief, less cavity), darker and a little glossier
        float walked = smoothstep(0.58, 0.85, Noise2(pq * 0.32 + hp.zw * 17.0, roll * 7u + piece + 3u));
        float cr = valuesC.y * saturate(smoothstep(0.55, 0.95, m1.g * 0.6 + m2.g * 0.4) + walked);
        surface.Color *= 1.0 - 0.07 * cr;
        surface.TangentNormal.xy *= 1.0 - 0.6 * cr;
        surface.Smoothness += 0.03 * cr;
        surface.Cavity = lerp(surface.Cavity, 1.0, 0.4 * cr);
    }

)FRDRYC")
    TEXT(R"FRDRYC(
    FRDryMaterial Apply(Texture2D marks, SamplerState filter, float2 metres, float footprint,
        float2 viewAlongSurface, float4 m1, float4 m2, float kind, float4 a, float4 b, float4 c, FRDryMaterial surface)
    {
        if (kind == 2.0)
            CarpetTiles(marks, filter, metres, footprint, viewAlongSurface, a, b, surface);
        else if (kind == 3.0)
            CeilingPanels(marks, filter, metres, footprint, smoothstep(0.35, 0.85, m1.b * 0.7 + m2.b * 0.5), a, b, c, surface);
        else if (kind == 8.0)
            Broadloom(marks, filter, metres, footprint, viewAlongSurface, m1, m2, a, b, c, surface);
        surface.Color = max(surface.Color, 0.0);
        return surface;
    }
};
)FRDRYC");

    // FrontRoomsSurface.shader laminate and painted steel, using the instance pivot and mesh UV metres.
    inline constexpr TCHAR PropShader[] = TEXT(R"FRDRYP(
struct FRDryPropSurface
{
    void Laminate(Texture2D marks, SamplerState filter, float2 metres, float px, float3 normal,
        float4 lot, float4 a, float4 b, inout FRDryMaterial surface)
    {
        FRDrySurface common;
        surface.Color *= 1.0 + b.z * (lot.x * 2.0 - 1.0);
        float top = saturate((normal.y - 0.6) / 0.3);
        [branch]
        if (top > 0.0)
        {
            float span = max(b.x, 0.1);
            float4 wear = common.PackedAt(marks, filter, (metres + lot.yz * span) / span, px, span / 1024.0, 0.0);
            float scratch = wear.r * a.y * top;
            surface.Smoothness -= 0.10 * scratch;
            surface.Color *= 1.0 + 0.05 * scratch;
            surface.Smoothness += a.z * wear.g * top;
            float dust = wear.b * a.w * top;
            surface.Smoothness -= dust;
            surface.Color = lerp(surface.Color, float3(0.56, 0.54, 0.50), dust * 0.5);
            float ring = wear.a * b.y * top;
            surface.Smoothness -= 0.08 * ring;
            surface.Color *= 1.0 - 0.07 * ring;
        }
    }

    void PaintedSteel(Texture2D marks, SamplerState filter, float2 metres, float px, float worldHeight,
        float4 lot, float4 a, float4 b, inout FRDryMaterial surface)
    {
        FRDrySurface common;
        surface.Color *= 1.0 + b.x * (lot.x * 2.0 - 1.0);
        float span = max(a.x, 0.1);
        float4 wear = common.PackedAt(marks, filter, (metres + lot.yz * span) / span, px, span / 1024.0, 0.0);
        float scratch = wear.r * a.y;
        surface.Smoothness -= 0.12 * scratch;
        surface.Color *= 1.0 - 0.10 * scratch;
        surface.Smoothness += a.z * wear.g;
        float dust = wear.b * a.w;
        surface.Smoothness -= dust;
        surface.Color = lerp(surface.Color, float3(0.55, 0.53, 0.50), dust * 0.35);
        float kick = (1.0 - smoothstep(0.03, max(b.y, 0.05), worldHeight)) * b.z;
        surface.Color *= 1.0 - 0.25 * kick * (0.5 + 0.5 * common.Noise(metres.x * 23.0 + lot.w * 17.0, 83u));
        surface.Smoothness -= 0.1 * kick;
    }

    // Soft noise over a face, 0 to 1 around 0.5.
    float Cloud(float2 at, uint seed)
    {
        FRDrySurface common;
        float2 cell = floor(at), f = at - cell;
        f = f * f * (3.0 - 2.0 * f);
        uint2 k = (uint2)(int2)cell;
        float4 corner = float4(common.Hash(uint3(k, seed), 5u) & 65535u, common.Hash(uint3(k + uint2(1u, 0u), seed), 5u) & 65535u,
            common.Hash(uint3(k + uint2(0u, 1u), seed), 5u) & 65535u, common.Hash(uint3(k + 1u, seed), 5u) & 65535u) / 65535.0;
        return lerp(lerp(corner.x, corner.y, f.x), lerp(corner.z, corner.w, f.x), f.y);
    }

    // Threads of two shades, across and along. The finest cells are 4.3 mm wide.
    float Yarn(float2 metres, uint seed)
    {
        return Cloud(metres * float2(65.0, 230.0), seed) + Cloud(metres * float2(230.0, 80.0), seed + 1u) - 1.0;
    }

    // Every panel is its own dye lot, kicked and vacuumed darker along the bottom.
    FRDryMaterial Fabric(float3 world, float3 originMetres, float2 metres, float footprint, float4 a, float4 b, FRDryMaterial surface)
    {
        FRDrySurface common;
        uint3 origin = (uint3)(int3)floor(originMetres * 4.0 + 8192.0);
        float4 lot = common.Bytes(origin, 71u);
        float tone = a.z * (lot.x * 2.0 - 1.0);
        float hue = a.w * (lot.y * 2.0 - 1.0);
        surface.Color *= float3(1.0 + tone - hue, 1.0 + tone, 1.0 + tone + hue);
        surface.Color *= 1.0 - b.x * (1.0 - smoothstep(0.04, max(b.y, 0.05), world.y));

        // Unreal only. Two steps away the weave has averaged out, and a cloth stretched over a board still shows
        // its heathered yarn and the soft pulls of the stretching. Both keep the mean.
        uint cut = common.Hash(origin, 72u);
        // From farther away several yarns run together in a pixel: larger cells, paler by as much.
        float level = max(log2(footprint * 460.0), 0.0), coarse = exp2(floor(level));
        float yarn = lerp(Yarn(metres / coarse, cut) / coarse, Yarn(metres / (2.0 * coarse), cut) / (2.0 * coarse), frac(level));
        float cloud = (Cloud(metres * float2(19.0, 41.0), cut + 2u) - 0.5) * saturate(2.0 - 82.0 * footprint);
        surface.Color *= 1.0 + 0.2 * yarn + 0.07 * cloud;
        float2 pull = float2(Cloud(metres * float2(5.3, 1.7), cut + 3u), Cloud(metres * float2(1.1, 6.1), cut + 4u)) - 0.5;
        surface.TangentNormal = normalize(surface.TangentNormal + float3(pull * float2(0.03, 0.05), 0.0));
        surface.Color = max(surface.Color, 0.0);
        return surface;
    }

    FRDryMaterial Apply(Texture2D marks, SamplerState filter, float2 metres, float footprint, float3 world,
        float3 normal, float3 originMetres, float kind, float4 a, float4 b, FRDryMaterial surface)
    {
        FRDrySurface common;
        uint3 origin = (uint3)(int3)floor(originMetres * 4.0 + 8192.0);
        if (kind == 5.0)
            Laminate(marks, filter, metres, footprint, normal, common.Bytes(origin, 81u), a, b, surface);
        else
            PaintedSteel(marks, filter, metres, footprint, world.y, common.Bytes(origin, 82u), a, b, surface);
        surface.Color = max(surface.Color, 0.0);
        return surface;
    }
};
)FRDRYP");

    // FRDetailCove: the 10 cm strip drawn as 4 in vinyl with a toe, butted lengths and the marks of shoes and the vacuum.
    // The top edge and the marks belong to that strip only. Door casings share its rubber and stand taller.
    inline constexpr TCHAR CoveShader[] = TEXT(R"FRDRYV(
struct FRDryCoveBase
{
    FRDryMaterial Apply(Texture2D marks, SamplerState filter, float3 world, float3 normal, float2 metres, float footprint,
        float4 a, float4 b, FRDryMaterial surface)
    {
        FRDrySurface common;
        float front = 1.0 - saturate(abs(normal.y) * 2.0);
        float topFace = saturate((normal.y - 0.5) * 2.0);
        float rise = world.y;
        uint wall = common.WallId(world, normal);
        float4 wallRandom = common.Bytes(uint3(wall, 0u, 0u), 91u);

        // The bottom 12.7 mm turns out onto the floor by up to 60 degrees. The top 2.5 mm rounds back to the wall.
        const float toe = 0.0127;
        float top = max(a.w, 0.02);
        float strip = step(rise, top + 0.002);
        float low = saturate(1.0 - rise / toe);
        float high = saturate((rise - (top - 0.0025)) / 0.0025) * saturate(0.0025 / footprint) * strip;
        float turn = (1.05 * low * low + 1.2 * high) * front;
        float c = cos(turn), s = sin(turn);
        float3 n = surface.TangentNormal;
        surface.TangentNormal = float3(n.x, n.y * c + n.z * s, -n.y * s + n.z * c);
        float contact = (1.0 - smoothstep(0.0, 0.0025 + footprint, rise)) * front;
        surface.Color *= 1.0 - 0.5 * contact;
        surface.Cavity *= 1.0 - 0.4 * contact;

        // 4 ft lengths butted: a hairline, one end a hair proud.
        float along = metres.x + wallRandom.x * 1.2;
        float index = floor(along / 1.2);
        float local = along - index * 1.2;
        float4 joint = common.Bytes(uint3(wall, common.WrapIndex(index, 160.0), 1u), 92u);
        surface.Color *= 1.0 - 0.6 * common.Line(min(local, 1.2 - local), 0.0004 + 0.0008 * joint.x, footprint) * front;
        surface.Color *= 1.0 + (joint.y - 0.5) * 0.04 * (1.0 - smoothstep(0.0, 0.05, local)) * front;

        // The satin wanders with the adhesive under it and the strip waves a little.
        surface.Smoothness += b.z * (common.Noise(along * 3.7 + wallRandom.y * 11.0, wall + 3u) - 0.5) * 2.0 * front;
        surface.TangentNormal.x += tan(radians(b.w)) * (common.Noise(along * 5.3 + wallRandom.z * 7.0, wall + 4u) - 0.5) * 2.0 * front;

        // Black rubber is darker and glossier, abrasion lighter and dull. Dust lies on the top.
        float4 wear = common.PackedAt(marks, filter, float2(metres.x / 4.8, rise / 0.6), footprint, 4.8 / 2048.0, 0.0);
        float black = saturate(wear.r * b.x) * front * strip;
        float grey = saturate(wear.g * b.x) * front * strip;
        surface.Color = lerp(surface.Color, float3(0.022, 0.020, 0.018), black * 0.8);
        surface.Smoothness += 0.08 * black;
        surface.Color = lerp(surface.Color, surface.Color * 1.9 + 0.03, grey * 0.7);
        surface.Smoothness -= 0.15 * grey;
        surface.Color = lerp(surface.Color, float3(0.30, 0.29, 0.27), b.y * topFace);
        surface.Smoothness -= 0.2 * topFace;
        surface.Color = max(surface.Color, 0.0);
        return surface;
    }
};
)FRDRYV");
}
