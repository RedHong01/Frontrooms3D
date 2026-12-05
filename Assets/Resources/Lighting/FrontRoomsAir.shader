// FrontRooms AIR (Lighting line): the lit, moving air of Red's pick, 2026-12-04 19:4x, step 3 of the lighter ladder = option B at
// sigma 0.003 (his words and the reasoning: research/light_design/30_air.md 7.1, 8; images vl530_air_options.jpg,
// vl538_air_lighter.jpg). The light read "dead" because
// the air carried no light: this is a participating medium lit by every live map lamp, stopped by the maze's walls through
// the map's wall rows (the test FrontRooms/Surface makes, 20_light_leaks.md 4.1), with a slow drift and dust motes.
// Driven by FrontRoomsAir (Assets/Scripts/Lighting). ASCII only.
//
// Passes (all full-screen triangles except the motes; no keyword, so one variant per pass):
//   0 AirMarch     per pixel of a reduced target: ray march of the medium (Hillaire 2015 step integration), out (in-scatter, T)
//   1 AirAnalytic  the cheap tier: closed-form single scattering per lamp over the view segment, out (in-scatter, T)
//   2 AirComposite full resolution: depth-aware 3 x 3 tent upsample, dither, Blend One SrcAlpha onto the camera colour
//   3 AirMotes     procedural camera-facing dust quads lit per lamp, additive, soft depth test against the camera depth
//
// Units: metres and URP's linear light units. A lamp is URP's punctual light at full fidelity (colour x intensity as URP uploads
// it, URP's distance and spot attenuation), lit from the nearest point of its lens rectangle with d^2 + R^2 (R^2 = lens area /
// pi), times PI (URP's diffuse has no 1/pi, so a URP light value is pi x the irradiance: the air stays in step with the
// surfaces). sigma_t = sigma_s / albedo.
Shader "Hidden/FrontRooms/Air"
{
    SubShader
    {
        Tags { "RenderPipeline" = "UniversalPipeline" "RenderType" = "Opaque" }
        ZWrite Off
        Cull Off

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

        // WebGL2 (GLES3): 32 lamps (5 x 32 = 160 uniform vectors, under GLES 3.0's guaranteed 224; URP itself caps a WebGL2 camera
        // at 32 visible lights). Everywhere else 96. FrontRoomsAir.MaxLamps follows (32 in WebGL players).
        #if defined(SHADER_API_GLES3) || defined(SHADER_API_WEBGPU)
        #define AIR_MAX_LAMPS 32
        #else
        #define AIR_MAX_LAMPS 96
        #endif

        // ------------------------------------------------------------------------------------------ per frame (material, C#)
        float4 _AirLampPos[AIR_MAX_LAMPS];    // xyz world position of the Light, w range
        float4 _AirLampDir[AIR_MAX_LAMPS];    // xyz the Light's forward, w 1 spot / 0 point
        float4 _AirLampCol[AIR_MAX_LAMPS];    // rgb URP's final colour (linear colour x intensity), a 0
        float4 _AirLampAtt[AIR_MAX_LAMPS];    // x 1/range^2, y 0, z spot invAngleRange, w -cosOuter x invAngleRange (point: 0, 1)
        float4 _AirLampRect[AIR_MAX_LAMPS];   // x, y half size of the lens along world x and z (0: a point), z R^2 = lens area / pi,
                                              // w 0 a map lamp (its wall row), 1 a title stream room's lamp (the stream gate)

        float4 _AirGrid;        // x, y world xz of the window's min corner, z cells per side, w cell size (m)
        float4 _AirGridInfo;    // x texels per cell in _AirCellLamps (slots / 4), y lamp count, z floor y (world), w 0
        float4 _AirMedium0;     // x sigma_s (1/m), y albedo, z max distance (m), w lamp scale (PI x lamp gain)
        float4 _AirMedium1;     // x noise amount, y noise scale (1/m), z time (s), w march steps
        float4 _AirMedium2;     // x g1, y g2, z lobe mix, w soft lobe for lensed lamps (1) or URP's own spot (0)
        float4 _AirMedium3;     // x ambient scale, y 0, z 0, w 0
        float4 _AirWind;        // xyz drift of the density field (m/s)
        float4 _AirAmbient;     // rgb linear ambient radiance: RenderSettings.ambientProbe averaged over +-X, +-Y, +-Z
        float4 _AirMote0;       // x count, y world size (m), z gain, w Henyey-Greenstein g
        float4 _AirMote1;       // x minimum size (px), y near fade (m), z far fade (m), w tile (m)
        float4 _AirMote2;       // x share of glinting flakes (0: none), y glint gain, z glint sharpness (Phong power), w tumble (rad/s)

        TEXTURE2D_FLOAT(_AirCellLamps);  // (cells x texelsPerCell) x cells, RGBA32F: lamp indices of each cell, -1 = empty
        TEXTURE3D(_AirNoise);            // 32^3 R8, two-octave tiling value noise, repeat, bilinear
        SAMPLER(sampler_AirNoise);

        // ------------------------------------------------------------------------------------------ per draw (property block)
        TEXTURE2D_FLOAT(_AirDepth);      // the camera depth texture (raw device depth), full resolution
        float4 _AirDepthSize;            // w, h, 1/w, 1/h
        float4x4 _AirInvVP;              // inverse GPU view-projection matching the target's UV origin
        float4x4 _AirVP;                 // GPU view-projection for the motes (same origin rule)
        float4 _AirCamPos;               // xyz camera world position
        float4 _AirCamRight;             // xyz camera right
        float4 _AirCamUp;                // xyz camera up
        float4 _AirCamFwd;               // xyz camera forward
        float4 _AirScreen;               // x target width px, y target height px, z tan(vertical fov / 2), w 0

        // ------------------------------------------------------------------------------------------ the map's globals
        // Written by FrontRoomsMapWorld (its wall-rows part) for FrontRooms/Surface; read here with the same meaning
        // (FrontRoomsSurface.shader, the block "wall rows and room tone"). FrontRoomsAir runs only while _FR_WallRowsOn is 1,
        // so these are bound and current whenever a pass of this shader draws.
        TEXTURE2D(_FR_WallRows);         // RGBAHalf K x MaxRows: (wallDist, openDist, openHead, openSill) per angle bin and row
        TEXTURE2D(_FR_LampCells);        // RGBAHalf T x T, toroidal over WORLD cells: (row + 1, fill, theme, built)
        float4 _FR_WallRowParams;        // (cellSize 3, T 128, K 512, MaxRows 256)
        float _FR_WallRowsOn;
        float _FR_RoomToneOn;
        float _FR_RoomToneFloor;
        float4 _FR_RoomToneTint0;
        float4 _FR_RoomToneTint1;

        // The title stream's gate and room tone (FrontRoomsStreamLight writes them; meaning as in
        // Assets/Resources/Lighting/FrontRoomsLightVis.hlsl, the block "stream gate and stream room tone"): the title's rooms are
        // axis-aligned 12 m boxes in a line along +z joined by door openings.
        float _FR_StreamGateOn;
        float _FR_StreamToneOn;
        float4 _FR_StreamGate;           // (centre x, z of the first kept door line, room length, 1 = a stream is written)
        float4 _FR_StreamGateY;          // (lowest y, ceiling y, door opening half width, door head y)
        float4 _FR_StreamGateX;          // (box half width x, rooms kept n, door sill y, 0)
        float4 _FR_StreamDoors[6];       // line k: (z, 0 shut / 1 open / 2 seam, 0, 0)
        float4 _FR_StreamGaps[5];        // room i's side opening: (centre z from its entrance, signed half length, bottom y, top y)
        float _FR_StreamOutside;         // 1: the map past the last line, through its door only
        float4 _FR_StreamTone[6];        // room i: (fill, tint rgb)
        float _FR_StreamToneFloor;

        #define AIR_TWO_PI 6.28318530718
        #define AIR_STREAM_SOFT 0.03     // FR_WR_OPEN_SOFT of FrontRoomsLightVis.hlsl (the soft rim of an opening)
        #define AIR_EDGE_IN 0.05         // horizontal m: lit to wallDist - 0.05, dark from wallDist + 0.10 (the air has no normal)
        #define AIR_EDGE_OUT 0.10
        #define AIR_OPEN_SOFT 0.06       // m of the ray's height at an opening: head and sill fade over +-0.06

        // ------------------------------------------------------------------------------------------ full-screen triangle
        struct AirFsVaryings
        {
            float4 positionCS : SV_POSITION;
            float2 uv : TEXCOORD0;
        };

        // As core's Blit.hlsl Vert with scale-bias (1, 1, 0, 0): the uv matches the render graph textures' memory layout.
        AirFsVaryings AirFullscreenVert(uint vertexID : SV_VertexID)
        {
            AirFsVaryings o;
            o.positionCS = GetFullScreenTriangleVertexPosition(vertexID);
            o.uv = GetFullScreenTriangleTexCoord(vertexID);
            return o;
        }

        float AirRawDepthUV(float2 uv)
        {
            int2 p = int2(clamp(uv * _AirDepthSize.xy, float2(0.0, 0.0), _AirDepthSize.xy - 1.0));
            return LOAD_TEXTURE2D(_AirDepth, p).r;
        }

        // World position as URP reconstructs it (ComputeWorldSpacePosition with the matching inverse VP).
        float3 AirWorldPos(float2 uv, float rawDepth)
        {
            return ComputeWorldSpacePosition(uv, rawDepth, _AirInvVP);
        }

        // Interleaved gradient noise (Jimenez 2014), static per pixel (no history: lamps flicker, stills stay exact).
        float AirIGN(float2 pixel)
        {
            return frac(52.9829189 * frac(dot(pixel, float2(0.06711056, 0.00583715))));
        }

        // Triangular noise in (-1, 1) from two decorrelated IGN samples.
        float AirTriNoise(float2 pixel)
        {
            return AirIGN(pixel) + AirIGN(pixel + float2(47.0, 17.0)) - 1.0;
        }

        // ------------------------------------------------------------------------------------------ phase
        // Normalised Henyey-Greenstein phase (1/sr).
        float AirHG(float c, float g)
        {
            float g2 = g * g;
            float den = max(1.0 + g2 - 2.0 * g * c, 1e-4);
            return (1.0 - g2) / (4.0 * PI * den * sqrt(den));
        }

        float AirPhase2(float c)
        {
            return _AirMedium2.z * AirHG(c, _AirMedium2.x) + (1.0 - _AirMedium2.z) * AirHG(c, _AirMedium2.y);
        }

        // ------------------------------------------------------------------------------------------ the map's tables
        float AirCellSize()
        {
            return _FR_WallRowParams.x > 0.0 ? _FR_WallRowParams.x : 3.0;
        }

        // The map's cell table texel for a world xz (its repeat done here: a texel load does not wrap), as FRLampCell.
        float4 AirMapCell(float2 xz)
        {
            float T = _FR_WallRowParams.y >= 1.0 ? _FR_WallRowParams.y : 128.0;
            float2 c = floor(xz / AirCellSize());
            float2 m = clamp(c - T * floor(c / T), 0.0, T - 1.0);
            return LOAD_TEXTURE2D(_FR_LampCells, int2(m));
        }

        // The ambient's factor in the cell of P: room tone's lerp(floor, 1, fill) x the theme's tint while room tone is on,
        // the bare fill while it is off (so dead cells stay dark either way), 0 in a cell the map does not hold (stream rooms,
        // stairwell, station: no lamp lights the air there).
        int AirStreamRoomOf(float3 q);

        float3 AirRoomTone(float3 P)
        {
            // the title stream's own room tone first, on its own switch (FRRoomTone's stream branch)
            if (_FR_StreamToneOn > 0.5)
            {
                int room = AirStreamRoomOf(P);
                if (room >= 0)
                {
                    float4 tone = _FR_StreamTone[clamp(room, 0, 5)];
                    float3 st = dot(tone.yzw, tone.yzw) > 0.0 ? tone.yzw : float3(1.0, 1.0, 1.0);
                    return st * lerp(_FR_StreamToneFloor, 1.0, saturate(tone.x));
                }
            }
            float4 cell = AirMapCell(P.xz);
            if (cell.a < 0.5) return float3(0.0, 0.0, 0.0);
            float fill = saturate(cell.g);
            if (_FR_RoomToneOn < 0.5) return float3(fill, fill, fill);
            float theme = round(cell.b);
            float3 tint = theme < 0.5 ? _FR_RoomToneTint0.rgb : (theme < 1.5 ? _FR_RoomToneTint1.rgb : float3(1.0, 1.0, 1.0));
            tint = dot(tint, tint) > 0.0 ? tint : float3(1.0, 1.0, 1.0);
            return tint * lerp(_FR_RoomToneFloor, 1.0, fill);
        }

        // One angle bin of a lamp's wall row seen from a point at horizontal distance dh and height py.
        float AirBinVis(int k, int row, float dh, float ly, float py)
        {
            float4 w = LOAD_TEXTURE2D(_FR_WallRows, int2(k, row));
            float v = 1.0 - smoothstep(w.x - AIR_EDGE_IN, w.x + AIR_EDGE_OUT, dh);
            if (dh > w.y)
            {
                // past an opening: the ray from the lamp crosses it between its sill and its head
                float h = ly + (py - ly) * (w.y / dh);
                v *= smoothstep(w.w - AIR_OPEN_SOFT, w.w + AIR_OPEN_SOFT, h) * (1.0 - smoothstep(w.z - AIR_OPEN_SOFT, w.z + AIR_OPEN_SOFT, h));
            }
            return v;
        }

        // How much of lamp idx's light reaches the air at P past the maze's walls: the lamp's own wall row (the row of the cell
        // under its Light, as FRWallRowVis finds it), read at the two angle bins round P's direction and blended (a soft edge one
        // bin wide: the air has no surface to put a hard edge on). A lamp whose cell holds no row lights no air at all: its light
        // would pass the walls (a lamp's first frame, the rare lamp without a slot). C# uploads only map lamps.
        float AirRowVis(float4 lp, float3 P)
        {
            float rowPlusOne = round(AirMapCell(lp.xz).r);
            float maxRows = _FR_WallRowParams.w >= 1.0 ? _FR_WallRowParams.w : 256.0;
            if (rowPlusOne < 0.5 || rowPlusOne > maxRows + 0.5) return 0.0;
            int row = (int)rowPlusOne - 1;
            float2 d = P.xz - lp.xz;
            float dh = length(d);
            if (dh < 1e-3) return 1.0;
            float K = _FR_WallRowParams.z >= 1.0 ? _FR_WallRowParams.z : 512.0;
            float a = atan2(d.y, d.x);
            a = a < 0.0 ? a + AIR_TWO_PI : a;
            float u = a * (K / AIR_TWO_PI) - 0.5;      // bin centres on integers
            float u0 = floor(u);
            float t = u - u0;
            int k0 = (int)(u0 - K * floor(u0 / K));
            int k1 = (int)((u0 + 1.0) - K * floor((u0 + 1.0) / K));
            float v0 = AirBinVis(k0, row, dh, lp.y, P.y);
            float v1 = AirBinVis(k1, row, dh, lp.y, P.y);
            return lerp(v0, v1, t);
        }

        // ---- the title stream's gate: FrontRoomsLightVis.hlsl's FRStreamRoomOf, FRStreamDoorPass, FRStreamBetween and FRStreamLeave,
        // the same arithmetic (renamed, float for half; change both together), and FRStreamGateVis taking the lamp's position.
        int AirStreamRoomOf(float3 q)
        {
            float len = max(_FR_StreamGate.z, 1.0);
            float n = _FR_StreamGateX.y;
            float u = (q.z - _FR_StreamGate.y) / len;
            bool inside = _FR_StreamGate.w > 0.5 && abs(q.x - _FR_StreamGate.x) < _FR_StreamGateX.x
                && q.y > _FR_StreamGateY.x && q.y < _FR_StreamGateY.y && u > 0.0 && u < n;
            return inside ? (int)min(floor(u), n - 1.0) : -1;
        }

        float AirStreamDoorPass(float3 a, float3 b, int k)
        {
            float4 door = _FR_StreamDoors[clamp(k, 0, 5)];
            if (door.y > 1.5) return 1.0;                                       // a seam: no wall
            if (door.y < 0.5) return 0.0;                                       // shut
            float dz = b.z - a.z;
            float t = (door.x - a.z) / (abs(dz) > 1e-6 ? dz : 1e-6);
            float3 c = a + (b - a) * t;
            float s = 0.5 * AIR_STREAM_SOFT;
            float vis = 1.0 - smoothstep(_FR_StreamGateY.z - s, _FR_StreamGateY.z + s, abs(c.x - _FR_StreamGate.x));
            vis *= smoothstep(_FR_StreamGateX.z - s, _FR_StreamGateX.z + s, c.y) * (1.0 - smoothstep(_FR_StreamGateY.w - s, _FR_StreamGateY.w + s, c.y));
            return vis;
        }

        float AirStreamBetween(float3 a, float3 b, int ra, int rb)
        {
            int lo = min(ra, rb);
            int hi = max(ra, rb);
            if (hi == lo) return 1.0;
            if (hi - lo > 2) return 0.0;
            float vis = AirStreamDoorPass(a, b, lo + 1);
            if (hi - lo == 2) vis *= AirStreamDoorPass(a, b, lo + 2);
            return vis;
        }

        float AirStreamLeave(float3 i, float3 o, int ri)
        {
            float3 d = o - i;
            float cx = _FR_StreamGate.x;
            float hx = _FR_StreamGateX.x;
            float len = max(_FR_StreamGate.z, 1.0);
            float n = _FR_StreamGateX.y;
            float z0 = _FR_StreamGate.y;
            float z1 = z0 + n * len;
            float ox = o.x - cx;
            float tx = abs(ox) >= hx ? ((ox > 0.0 ? hx : -hx) - (i.x - cx)) / d.x : 2.0;
            float ty = o.y >= _FR_StreamGateY.y ? (_FR_StreamGateY.y - i.y) / d.y : (o.y <= _FR_StreamGateY.x ? (_FR_StreamGateY.x - i.y) / d.y : 2.0);
            float tz = o.z >= z1 ? (z1 - i.z) / d.z : (o.z <= z0 ? (z0 - i.z) / d.z : 2.0);
            float3 e = i + d * min(tx, min(ty, tz));
            int re = (int)clamp(floor((e.z - z0) / len), 0.0, n - 1.0);
            float v = 0.0;
            if (tx <= ty && tx <= tz)
            {
                float4 g = _FR_StreamGaps[clamp(re, 0, 4)];
                float side = ox > 0.0 ? 1.0 : -1.0;
                if (g.y * side > 0.0)
                {
                    float s = 0.5 * AIR_STREAM_SOFT;
                    float hl = abs(g.y);
                    float along = e.z - (z0 + re * len) - g.x;
                    v = 1.0 - smoothstep(hl - s, hl + s, abs(along));
                    v *= smoothstep(g.z - s, g.z + s, e.y) * (1.0 - smoothstep(g.w - s, g.w + s, e.y));
                }
            }
            else if (tz < ty && o.z >= z1 && _FR_StreamOutside > 0.5)
            {
                v = AirStreamDoorPass(i, o, (int)n);
            }
            if (v <= 0.0) return 0.0;
            return v * AirStreamBetween(i, e, ri, re);
        }

        // How much of a light at lp reaches the air at P past the title stream's walls (FRStreamGateVis, the point itself: the air has
        // no surface to nudge): 1 when neither end is inside the stream's box or both are in one room, the door lines between rooms,
        // into or out of the box only through an opening.
        float AirStreamVis(float3 lp, float3 P)
        {
            int rl = AirStreamRoomOf(lp);
            int rp = AirStreamRoomOf(P);
            if (rl < 0 && rp < 0) return 1.0;
            if (rl >= 0 && rp >= 0) return AirStreamBetween(lp, P, rl, rp);
            float3 inner = rl >= 0 ? lp : P;
            float3 outer = rl >= 0 ? P : lp;
            return AirStreamLeave(inner, outer, max(rl, rp));
        }

        // How much of lamp idx's light reaches the air at P past the walls: a map lamp through its wall row (no row, or the rows off:
        // no air from it), a title stream room's lamp only while the stream gate is on; and while the gate is on every lamp's ray also
        // passes the stream's walls (FrontRooms/Surface multiplies FRWallRowVis by FRStreamGateVis the same way).
        float AirVisibility(int idx, float3 P)
        {
            float4 lp = _AirLampPos[idx];
            float vis = 1.0;
            if (_AirLampRect[idx].w > 0.5)
            {
                if (_FR_StreamGateOn < 0.5) return 0.0;
            }
            else
            {
                if (_FR_WallRowsOn < 0.5) return 0.0;
                vis = AirRowVis(lp, P);
                if (vis <= 0.0) return 0.0;
            }
            if (_FR_StreamGateOn > 0.5) vis *= AirStreamVis(lp.xyz, P);
            return vis;
        }

        // ------------------------------------------------------------------------------------------ lamps
        // URP's smooth range factor x spot factor at P (no 1/d^2), the light leaving the lamp's lens: direction and distance
        // from the nearest point of the lens rectangle (Karis' representative point), the distance with the lens's own size,
        // d^2 + R^2, so the glow next to a lens is bounded by the lens's brightness and the air under a troffer glows over the
        // whole lens instead of a cone from one point. The range factor uses the distance from the Light, as URP. With the soft
        // lobe (the analytic tier) a lensed lamp uses URP's spot with the inner angle forced to 0: an edgeless cushion.
        // wi: unit direction from the lens point to P; d2: squared distance from it plus R^2 (>= 0.04).
        float AirLampShape(int idx, float3 P, out float3 wi, out float d2)
        {
            float4 lp = _AirLampPos[idx];
            float4 ld = _AirLampDir[idx];
            float4 la = _AirLampAtt[idx];
            float4 rc = _AirLampRect[idx];
            float3 Lc = P - lp.xyz;
            float3 q = lp.xyz + float3(clamp(Lc.x, -rc.x, rc.x), 0.0, clamp(Lc.z, -rc.y, rc.y));
            float3 L = P - q;
            float r2 = dot(L, L);
            wi = L * rsqrt(max(r2, 1e-8));
            d2 = max(r2 + rc.z, 0.04);
            float f = max(dot(Lc, Lc), 0.04) * la.x;
            float s = saturate(1.0 - f * f);
            float invRange = la.z;
            float add = la.w;
            if (_AirMedium2.w > 0.5 && rc.x > 0.0 && la.z > 0.0)
            {
                float cosOuter = -la.w / la.z;
                invRange = 1.0 / max(1.0 - cosOuter, 1e-3);
                add = -cosOuter * invRange;
            }
            float ang = saturate(dot(ld.xyz, wi) * invRange + add);
            return s * s * ang * ang;
        }

        // The light lamp idx sends toward the eye from P, per unit sigma_s (radiance x phase, URP units, before the lamp scale).
        float3 AirLampScatter(int idx, float3 P, float3 toEye)
        {
            float4 lp = _AirLampPos[idx];
            float3 Lc = P - lp.xyz;
            if (dot(Lc, Lc) >= lp.w * lp.w) return float3(0.0, 0.0, 0.0);     // out of range: URP's factor is 0 there
            float3 col = _AirLampCol[idx].rgb;
            float3 wi;
            float d2;
            float shape = AirLampShape(idx, P, wi, d2);
            if (shape * (col.r + col.g + col.b) < 1e-6) return float3(0.0, 0.0, 0.0);
            float vis = AirVisibility(idx, P);
            if (vis <= 0.0) return float3(0.0, 0.0, 0.0);
            return col * (shape / d2 * vis * AirPhase2(dot(wi, toEye)));
        }

        // ------------------------------------------------------------------------------------------ the camera's cell window
        bool AirCellOf(float3 P, out int2 cell)
        {
            float2 c = floor((P.xz - _AirGrid.xy) / _AirGrid.w);
            cell = int2(c);
            return c.x >= 0.0 && c.y >= 0.0 && c.x < _AirGrid.z && c.y < _AirGrid.z;
        }

        float4 AirCellSlots(int2 cell, int k)
        {
            int texels = (int)_AirGridInfo.x;
            return LOAD_TEXTURE2D(_AirCellLamps, int2(cell.x * texels + k, cell.y));
        }

        // Every lamp of the cell's list (sorted, -1 terminated per texel).
        float3 AirLampsAt(int2 cell, float3 P, float3 toEye)
        {
            float3 sum = float3(0.0, 0.0, 0.0);
            int texels = (int)_AirGridInfo.x;
            [loop] for (int k = 0; k < texels; k++)
            {
                float4 s = AirCellSlots(cell, k);
                if (s.x < 0.0) break;
                sum += AirLampScatter((int)s.x, P, toEye);
                if (s.y >= 0.0) sum += AirLampScatter((int)s.y, P, toEye);
                if (s.z >= 0.0) sum += AirLampScatter((int)s.z, P, toEye);
                if (s.w >= 0.0) sum += AirLampScatter((int)s.w, P, toEye);
            }
            return sum;
        }

        // ------------------------------------------------------------------------------------------ density
        // sigma_s = base x lerp(1, 2 x noise, amount): a 2-octave tiling value noise drifting with the wind (mean 1).
        float AirSigmaS(float3 P)
        {
            float s = _AirMedium0.x;
            float amount = _AirMedium1.x;
            if (amount > 0.0)
            {
                float3 q = (P - _AirWind.xyz * _AirMedium1.z) * _AirMedium1.y;
                float n = SAMPLE_TEXTURE3D_LOD(_AirNoise, sampler_AirNoise, q, 0).r;
                s *= lerp(1.0, 2.0 * n, amount);
            }
            return max(s, 0.0);
        }

        // The view ray of a full-screen pixel, cut at the scene and at the max distance.
        void AirViewRay(float2 uv, out float3 o, out float3 dir, out float tEnd)
        {
            float3 pw = AirWorldPos(uv, AirRawDepthUV(uv));
            o = _AirCamPos.xyz;
            float3 ray = pw - o;
            float dist = length(ray);
            dir = ray / max(dist, 1e-5);
            tEnd = min(dist, _AirMedium0.z);
        }
        ENDHLSL

        // ---------------------------------------------------------------------------------------------- 0 march
        // Steps t_i = t_end ((i + j) / N)^1.5 with j the pixel's interleaved gradient noise, segments of the unjittered
        // stratification, energy-conserving integration (Hillaire 2015): S = sigma_s (lamps x scale + ambient x room tone),
        // scatter += T S (1 - exp(-sigma_t dt)) / sigma_t, T *= exp(-sigma_t dt).
        Pass
        {
            Name "AirMarch"
            ZTest Always
            Blend Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex AirFullscreenVert
            #pragma fragment Frag

            float4 Frag(AirFsVaryings i) : SV_Target
            {
                float3 o;
                float3 dir;
                float tEnd;
                AirViewRay(i.uv, o, dir, tEnd);
                if (tEnd <= 1e-3) return float4(0.0, 0.0, 0.0, 1.0);

                int n = (int)clamp(_AirMedium1.w, 1.0, 64.0);
                float invN = 1.0 / n;
                float j = AirIGN(i.positionCS.xy);
                float3 toEye = -dir;
                float albedo = max(_AirMedium0.y, 0.05);
                float lampScale = _AirMedium0.w;
                float3 ambient = _AirAmbient.rgb * _AirMedium3.x;
                float3 scatter = float3(0.0, 0.0, 0.0);
                float trans = 1.0;
                [loop] for (int k = 0; k < n; k++)
                {
                    float a0 = k * invN;
                    float a1 = (k + 1) * invN;
                    float aj = (k + j) * invN;
                    float dt = tEnd * (a1 * sqrt(a1) - a0 * sqrt(a0));
                    float t = tEnd * aj * sqrt(aj);
                    float3 p = o + dir * t;
                    float sigS = AirSigmaS(p);
                    if (sigS <= 0.0) continue;
                    float sigT = sigS / albedo;
                    float3 lamps = float3(0.0, 0.0, 0.0);
                    int2 cell;
                    if (AirCellOf(p, cell)) lamps = AirLampsAt(cell, p, toEye);
                    float3 src = sigS * (lamps * lampScale + ambient * AirRoomTone(p));
                    float ext = exp(-sigT * dt);
                    scatter += trans * src * ((1.0 - ext) / max(sigT, 1e-6));
                    trans *= ext;
                }
                return float4(scatter, trans);
            }
            ENDHLSL
        }

        // ---------------------------------------------------------------------------------------------- 1 analytic
        // No march. For the lamps of the camera's cell and of the end point's cell (union), the closed-form single scattering of
        // a point source over the view segment, clipped under the lamp's plane: I (atan((tb - t0) / h) - atan((ta - t0) / h)) / h.
        // The segment is cut at the closest approach t0 and at t0 -+ h into four parts; each part is lit from the lens point
        // nearest its own closest point (as the march), with d^2 + R^2 in the closed form, and its slow factors (range, soft lobe,
        // wall row, phase, transmittance) taken there. Uniform density (no noise), ambient from the two cells' room tone.
        Pass
        {
            Name "AirAnalytic"
            ZTest Always
            Blend Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex AirFullscreenVert
            #pragma fragment Frag

            float AtanSegment(float ta, float tb, float t0, float h)
            {
                return (atan((tb - t0) / h) - atan((ta - t0) / h)) / h;
            }

            // [ta, tb] inside [0, tEnd] where the ray's height stays below yc (y(t) = oy + dy t).
            bool BelowRange(float oy, float dy, float yc, float tEnd, out float ta, out float tb)
            {
                ta = 0.0;
                tb = tEnd;
                if (abs(dy) < 1e-5) return oy < yc;
                float tc = (yc - oy) / dy;
                if (dy > 0.0) tb = min(tb, tc);
                else ta = max(ta, tc);
                return tb > ta;
            }

            float3 LampSegment(int idx, float3 o, float3 dir, float tEnd, float sigS, float sigT)
            {
                float3 col = _AirLampCol[idx].rgb;
                if (col.r + col.g + col.b < 1e-6) return float3(0.0, 0.0, 0.0);
                float4 lp = _AirLampPos[idx];
                float4 rc = _AirLampRect[idx];
                float ta;
                float tb;
                if (!BelowRange(o.y, dir.y, lp.y - 0.02, tEnd, ta, tb)) return float3(0.0, 0.0, 0.0);
                float3 rel = lp.xyz - o;
                float t0 = dot(rel, dir);
                float hc = sqrt(max(dot(rel, rel) - t0 * t0, 0.01) + rc.z);
                float e1 = clamp(t0 - hc, ta, tb);
                float e2 = clamp(t0, ta, tb);
                float e3 = clamp(t0 + hc, ta, tb);
                float sum = 0.0;
                [unroll] for (int k = 0; k < 4; k++)
                {
                    float a = k == 0 ? ta : (k == 1 ? e1 : (k == 2 ? e2 : e3));
                    float b = k == 0 ? e1 : (k == 1 ? e2 : (k == 2 ? e3 : tb));
                    if (b - a < 1e-4) continue;
                    float tc = clamp(t0, a, b);
                    float3 pc = o + dir * tc;
                    float3 lc = pc - lp.xyz;
                    float3 q = lp.xyz + float3(clamp(lc.x, -rc.x, rc.x), 0.0, clamp(lc.z, -rc.y, rc.y));
                    float3 rq = q - o;
                    float tq = dot(rq, dir);
                    float hq = sqrt(max(dot(rq, rq) - tq * tq, 0.01) + rc.z);
                    float integral = sigS * AtanSegment(a, b, tq, hq);
                    if (integral <= 0.0) continue;
                    float3 wi;
                    float d2;
                    float shape = AirLampShape(idx, pc, wi, d2);
                    if (shape <= 0.0) continue;
                    float vis = AirVisibility(idx, pc);
                    if (vis <= 0.0) continue;
                    sum += integral * shape * vis * AirPhase2(dot(wi, -dir)) * exp(-sigT * tc);
                }
                return col * sum;
            }

            bool SlotListed(float4 s0, float4 s1, float4 s2, float4 s3, float idx)
            {
                return any(s0 == idx) || any(s1 == idx) || any(s2 == idx) || any(s3 == idx);
            }

            float4 Frag(AirFsVaryings i) : SV_Target
            {
                float3 o;
                float3 dir;
                float tEnd;
                AirViewRay(i.uv, o, dir, tEnd);
                if (tEnd <= 1e-3) return float4(0.0, 0.0, 0.0, 1.0);

                float albedo = max(_AirMedium0.y, 0.05);
                float sigS = _AirMedium0.x;
                float sigT = sigS / albedo;
                float trans = exp(-sigT * tEnd);
                int2 cellA;
                int2 cellB;
                bool inA = AirCellOf(o, cellA);
                float3 pEnd = o + dir * max(tEnd - 0.05, 0.0);
                bool inB = AirCellOf(pEnd, cellB);

                float3 lamps = float3(0.0, 0.0, 0.0);
                float4 a0 = float4(-1.0, -1.0, -1.0, -1.0);
                float4 a1 = a0;
                float4 a2 = a0;
                float4 a3 = a0;
                int texels = (int)_AirGridInfo.x;
                if (inA)
                {
                    a0 = texels > 0 ? AirCellSlots(cellA, 0) : a0;
                    a1 = texels > 1 ? AirCellSlots(cellA, 1) : a1;
                    a2 = texels > 2 ? AirCellSlots(cellA, 2) : a2;
                    a3 = texels > 3 ? AirCellSlots(cellA, 3) : a3;
                    [loop] for (int k = 0; k < texels; k++)
                    {
                        float4 s = AirCellSlots(cellA, k);
                        if (s.x < 0.0) break;
                        lamps += LampSegment((int)s.x, o, dir, tEnd, sigS, sigT);
                        if (s.y >= 0.0) lamps += LampSegment((int)s.y, o, dir, tEnd, sigS, sigT);
                        if (s.z >= 0.0) lamps += LampSegment((int)s.z, o, dir, tEnd, sigS, sigT);
                        if (s.w >= 0.0) lamps += LampSegment((int)s.w, o, dir, tEnd, sigS, sigT);
                    }
                }
                if (inB && (!inA || any(cellA != cellB)))
                {
                    [loop] for (int k = 0; k < texels; k++)
                    {
                        float4 s = AirCellSlots(cellB, k);
                        if (s.x < 0.0) break;
                        // lamps already summed for the camera's cell are skipped (its first 16 slots are checked)
                        if (!SlotListed(a0, a1, a2, a3, s.x)) lamps += LampSegment((int)s.x, o, dir, tEnd, sigS, sigT);
                        if (s.y >= 0.0 && !SlotListed(a0, a1, a2, a3, s.y)) lamps += LampSegment((int)s.y, o, dir, tEnd, sigS, sigT);
                        if (s.z >= 0.0 && !SlotListed(a0, a1, a2, a3, s.z)) lamps += LampSegment((int)s.z, o, dir, tEnd, sigS, sigT);
                        if (s.w >= 0.0 && !SlotListed(a0, a1, a2, a3, s.w)) lamps += LampSegment((int)s.w, o, dir, tEnd, sigS, sigT);
                    }
                }
                float3 tone = 0.5 * (AirRoomTone(o) + AirRoomTone(pEnd));
                float3 scatter = lamps * _AirMedium0.w + _AirAmbient.rgb * (_AirMedium3.x * albedo * (1.0 - trans)) * tone;
                return float4(scatter, trans);
            }
            ENDHLSL
        }

        // ---------------------------------------------------------------------------------------------- 2 composite
        // Full resolution onto the camera colour before post (bloom, tone mapping and grade apply to the air): a 3 x 3 tent
        // (radius 1.5 low-res texels) x depth agreement exp(-|z_tap - z| / (0.08 z)) upsamples and cancels the march's per-pixel
        // jitter; taps on another surface drop out, so no halo crosses a silhouette (the nearest-depth tap when none agrees).
        // A triangular dither of +-0.5/255 (and 0.8 % of the value, the R11G11B10 float step) where there is air, so smooth glows
        // never band. colour = in-scatter + scene x T. Transparents are hazed at their opaque background's depth.
        Pass
        {
            Name "AirComposite"
            ZTest Always
            Blend One SrcAlpha

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex AirFullscreenVert
            #pragma fragment Frag

            TEXTURE2D_FLOAT(_AirHaze);
            float4 _AirHazeSize;     // w, h, 1/w, 1/h of the haze target

            float EyeDepthAt(float2 uv)
            {
                return LinearEyeDepth(AirRawDepthUV(uv), _ZBufferParams);
            }

            float4 Frag(AirFsVaryings i) : SV_Target
            {
                float zc = EyeDepthAt(i.uv);
                float2 p = i.uv * _AirHazeSize.xy - 0.5;     // low-res texel space, texel centres on integers
                float2 c = floor(p + 0.5);                   // the nearest low-res texel
                float4 haze;
                if (_AirHazeSize.x >= _AirDepthSize.x - 0.5)
                {
                    haze = LOAD_TEXTURE2D(_AirHaze, int2(clamp(c, float2(0.0, 0.0), _AirHazeSize.xy - 1.0)));
                }
                else
                {
                    float4 acc = float4(0.0, 0.0, 0.0, 0.0);
                    float wsum = 0.0;
                    float4 best = float4(0.0, 0.0, 0.0, 1.0);
                    float bestDz = 1e20;
                    float tol = 0.08 * max(zc, 1e-3);
                    [unroll] for (int k = 0; k < 9; k++)
                    {
                        float2 off = float2((float)(k % 3) - 1.0, (float)(k / 3) - 1.0);
                        float2 tc = clamp(c + off, float2(0.0, 0.0), _AirHazeSize.xy - 1.0);
                        float2 tuv = (tc + 0.5) * _AirHazeSize.zw;
                        float zt = EyeDepthAt(tuv);
                        float4 h = LOAD_TEXTURE2D(_AirHaze, int2(tc));
                        float2 dxy = abs(c + off - p);
                        float wt = saturate(1.0 - dxy.x / 1.5) * saturate(1.0 - dxy.y / 1.5);
                        float dz = abs(zt - zc);
                        float w = wt * exp(-dz / tol);
                        acc += h * w;
                        wsum += w;
                        if (dz < bestDz)
                        {
                            bestDz = dz;
                            best = h;
                        }
                    }
                    haze = wsum > 1e-4 ? acc / wsum : best;
                }
                float lumH = dot(haze.rgb, float3(0.2126, 0.7152, 0.0722));
                float amp = max((0.5 / 255.0) * saturate(lumH * 64.0), 0.008 * lumH);
                float3 inscatter = max(haze.rgb + AirTriNoise(i.positionCS.xy) * amp, float3(0.0, 0.0, 0.0));
                inscatter = min(inscatter, float3(64.0, 64.0, 64.0));
                return float4(inscatter, saturate(haze.a));
            }
            ENDHLSL
        }

        // ---------------------------------------------------------------------------------------------- 3 motes
        // N camera-facing quads (6 vertices each, no buffers): a hash of the mote index in a world-aligned tile (tile x
        // floor+0.1..floor+2.85 m x tile) wrapped round the camera, so motes stay put in world space; drift (wind x time) plus a
        // slow wander (about 6 cm at 0.1-0.3 Hz). World size, never under the minimum pixel size (brightness scaled by
        // (world / drawn)^2: the same energy). Lit in the vertex stage from the mote's cell list (attenuation x wall row x
        // Henyey-Greenstein(g) x colour x gain, URP units x PI as the air). Fades within the near distance, beyond the far
        // distance and near the tile's edge (no pop when a mote wraps); a soft depth test against the camera depth (no hard cut
        // where a mote meets a wall). No per-frame random brightness: nothing flashes.
        Pass
        {
            Name "AirMotes"
            ZTest Always
            Blend One One

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag

            struct MoteVaryings
            {
                float4 positionCS : SV_POSITION;
                float3 q : TEXCOORD0;         // xy quad corner, z the mote's eye depth (m)
                float3 color : TEXCOORD1;
            };

            float Hash01(uint n)
            {
                n = (n ^ 61u) ^ (n >> 16);
                n *= 9u;
                n = n ^ (n >> 4);
                n *= 0x27d4eb2du;
                n = n ^ (n >> 15);
                return (float)(n & 0xffffffu) * (1.0 / 16777216.0);
            }

            MoteVaryings Vert(uint vid : SV_VertexID)
            {
                MoteVaryings o;
                uint id = vid / 6u;
                uint corner = vid - id * 6u;
                // two triangles: (-1,-1) (1,-1) (1,1) / (-1,-1) (1,1) (-1,1)
                float2 c = float2(-1.0, -1.0);
                if (corner == 1u) c = float2(1.0, -1.0);
                else if (corner == 2u || corner == 4u) c = float2(1.0, 1.0);
                else if (corner == 5u) c = float2(-1.0, 1.0);

                float tile = _AirMote1.w;
                float floorY = _AirGridInfo.z;
                float y0 = floorY + 0.1;
                float y1 = floorY + 2.85;
                float t = _AirMedium1.z;
                float3 p = float3(Hash01(id * 7u + 1u) * tile, lerp(y0, y1, Hash01(id * 7u + 2u)), Hash01(id * 7u + 3u) * tile);
                float freq = lerp(0.1, 0.3, Hash01(id * 7u + 4u));
                float ph = Hash01(id * 7u + 5u) * 6.2831853;
                float w = 6.2831853 * freq * t;
                p += _AirWind.xyz * t;
                p += 0.06 * float3(sin(w + ph), sin(0.73 * w + 1.7 * ph), cos(1.21 * w + 0.6 * ph));
                // world-aligned tile round the camera (xz), band (y)
                float2 lo = _AirCamPos.xz - 0.5 * tile;
                float2 rel = p.xz - lo;
                rel -= tile * floor(rel / tile);
                p.xz = lo + rel;
                float span = y1 - y0;
                float ry = p.y - y0;
                ry -= span * floor(ry / span);
                p.y = y0 + ry;

                float3 toCam = _AirCamPos.xyz - p;
                float dist = length(toCam);
                float3 toEye = toCam / max(dist, 1e-4);
                float depth = dot(p - _AirCamPos.xyz, _AirCamFwd.xyz);
                float2 e2 = abs(p.xz - _AirCamPos.xz);
                float edge = max(e2.x, e2.y);
                float fade = smoothstep(0.5 * _AirMote1.y, _AirMote1.y, dist) * (1.0 - smoothstep(0.8 * _AirMote1.z, _AirMote1.z, dist));
                fade *= 1.0 - smoothstep(0.4 * tile, 0.5 * tile, edge);

                float pxPerMetre = _AirScreen.y / (2.0 * _AirScreen.z * max(depth, 0.05));
                float worldSize = _AirMote0.y;
                float size = max(worldSize, _AirMote1.x / pxPerMetre);
                float energy = worldSize / size;
                energy *= energy;

                // a share of the motes are flakes: a unit normal tumbling slowly (each at its own rate), a sharp mirror lobe that
                // throws a lamp's light at the eye for about a tenth of a second as it turns past (a sparkle on a 1-2 px mote)
                float flake = Hash01(id * 7u + 6u) < _AirMote2.x ? 1.0 : 0.0;
                float spin = _AirMote2.w * lerp(0.6, 1.4, Hash01(id * 11u + 1u));
                float ta = Hash01(id * 11u + 3u) * 6.2831853 + spin * t;
                float tb = Hash01(id * 11u + 5u) * 6.2831853 + 0.71 * spin * t;
                float3 fn = float3(cos(ta) * sin(tb), cos(tb), sin(ta) * sin(tb));
                float3 light = float3(0.0, 0.0, 0.0);
                float3 glint = float3(0.0, 0.0, 0.0);
                int2 cell;
                if (fade > 0.0 && depth > 0.05 && AirCellOf(p, cell))
                {
                    int texels = (int)_AirGridInfo.x;
                    [loop] for (int k = 0; k < texels; k++)
                    {
                        float4 s = AirCellSlots(cell, k);
                        if (s.x < 0.0) break;
                        float4 idx4 = s;
                        [unroll] for (int m = 0; m < 4; m++)
                        {
                            float fi = m == 0 ? idx4.x : (m == 1 ? idx4.y : (m == 2 ? idx4.z : idx4.w));
                            if (fi < 0.0) continue;
                            int li = (int)fi;
                            float4 lp = _AirLampPos[li];
                            float3 Lc = p - lp.xyz;
                            if (dot(Lc, Lc) >= lp.w * lp.w) continue;
                            float3 wi;
                            float d2;
                            float shape = AirLampShape(li, p, wi, d2);
                            if (shape <= 0.0) continue;
                            float vis = AirVisibility(li, p);
                            if (vis <= 0.0) continue;
                            float3 lit = _AirLampCol[li].rgb * (shape / d2 * vis);
                            light += lit * AirHG(dot(wi, toEye), _AirMote0.w);
                            if (flake > 0.5)
                            {
                                float3 nn = dot(wi, fn) > 0.0 ? -fn : fn;       // the face the light falls on
                                float3 r = reflect(wi, nn);
                                glint += lit * pow(saturate(dot(r, toEye)), _AirMote2.z);
                            }
                        }
                    }
                }
                o.color = (light + glint * (_AirMote2.y * (_AirMote2.z + 2.0) / (8.0 * PI))) * (PI * _AirMote0.z * energy * fade);
                o.q = float3(c, depth);
                float3 world = p + (_AirCamRight.xyz * c.x + _AirCamUp.xyz * c.y) * (0.5 * size);
                o.positionCS = mul(_AirVP, float4(world, 1.0));
                // behind the camera, faded out or unlit: a degenerate quad (nothing rasterised)
                if (depth <= 0.05 || fade <= 0.0 || dot(o.color, float3(1.0, 1.0, 1.0)) <= 0.0) o.positionCS = float4(0.0, 0.0, -2.0, 1.0);
                return o;
            }

            float4 Frag(MoteVaryings i) : SV_Target
            {
                float r2 = dot(i.q.xy, i.q.xy);
                float a = saturate(1.0 - r2);
                a *= a;
                // soft depth test: the mote fades over its last 5 cm in front of the scene
                float2 uv = i.positionCS.xy * _AirDepthSize.zw;
                float scene = LinearEyeDepth(AirRawDepthUV(uv), _ZBufferParams);
                a *= saturate((scene - i.q.z) / 0.05);
                // (1 - r^2)^2 over the disc integrates to pi/3 of the disc area pi: x3 keeps the mote's energy
                return float4(i.color * (3.0 * a), 0.0);
            }
            ENDHLSL
        }
    }
    FallBack Off
}
