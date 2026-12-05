#ifndef FRONTROOMS_LIGHT_VIS_INCLUDED
#define FRONTROOMS_LIGHT_VIS_INCLUDED
// FrontRooms light visibility and room tone (Lighting line; Red 2026-12-04 23:03-23:04: the light-leak work is Lighting's to
// build, in Lighting's own folders). FrontRooms/Surface's ForwardLit pass includes this file after URP's Lighting.hlsl. The
// shader keeps its own light loops (FRWallRowsPBR, FRLitPBR, FRVertexLighting and the loops of its other paths): at each of
// their 17 sites a light's distanceAttenuation is multiplied by FRWallRowVis(...) * FRStreamGateVis(...), and its ambient goes
// through FRRoomTone. In here:
//   - the map's wall rows and room tone, moved byte for byte from FrontRoomsSurface.shader (its version e2f15293, lines
//     334-519): their globals, constants and helpers, FRWallRowVis and FRRoomTone;
//   - the title stream's gate and room tone (Red 2026-12-04 23:19, D-T1 = A), inserted between those lines: its globals after
//     the rows' constants, its functions after FRWallRowVis, its branch at the top of FRRoomTone.
// No keyword, pass, pragma or variant: each feature has a switch read in a uniform branch, every global sits outside
// UnityPerMaterial (the SRP batcher layout does not change), and GLES3 / WebGPU (WebGL) compile both features out: there
// FRWallRowVis and FRStreamGateVis are the constant 1 and FRRoomTone returns its input.

            // ---------------------------------------------------------------- wall rows and room tone (Lighting line)
            // Red 2026-12-04 (research/light_design/20_light_leaks.md 4.1 option 1 "wall rows", 4.2 D2 "room tone"; the look he
            // approved after the clone A/B of section 8): on phones and on every setting without ray tracing a map lamp's light stops
            // at the maze's walls through its polar wall row, tested per pixel here, and the ambient follows the live lamps per cell.
            // FrontRoomsMapWorld writes the globals below (its wall-rows part, FrontRoomsMapWorld.WallRows.cs). With both switches off
            // (0, which is also what an unset global reads) FRWallRowVis returns 1 and FRRoomTone the ambient as it came, before any
            // fetch, and URP's own UniversalFragmentPBR runs where it ran (FRLitPBR): every draw renders as before. No keyword, pass,
            // render state or variant is added: the switches are uniforms read in uniform branches, and the globals sit outside
            // UnityPerMaterial, so the SRP batcher layout never changes.
            //   _FR_WallRows       RGBAHalf, K x MaxRows, point, clamp. Texel (bin k, row r) = (wallDist, openDist, openHead, openSill) in
            //                      metres. wallDist: horizontal distance from the lamp's Light to the near face of the first full-height
            //                      obstruction (openings pass), the 0.05 m bias already in, capped at range + 1: of the faces the bin's 4
            //                      sub-rays meet the nearest, each face at its farthest sub-ray hit, so a face the lamp sees at a grazing
            //                      angle does not stripe (read with one fetch). openDist: horizontal distance to the first opening crossing
            //                      before it (10000: none). openHead, openSill: that opening's head and sill, world y (sill = floor for
            //                      doors, arches and portals). Bin k holds atan2(dz, dx) in [k, k + 1) x 2 pi / K, the angle taken in
            //                      [0, 2 pi).
            //   _FR_LampCells      RGBAHalf, T x T, point, repeat. Texel (cx mod T, cz mod T) of the WORLD cell (cx, cz) = floor(world xz /
            //                      cellSize) = (lamp row + 1, 0 = no enabled lamp with a row; fill 0..1; theme 0 Level 0, 1 Office, 2+ the
            //                      others; built 0 / 1).
            //   _FR_WallRowParams  (cellSize 3, T 128, K 512, MaxRows 256)
            //   _FR_WallRowsOn, _FR_RoomToneOn          0 / 1
            //   _FR_RoomToneFloor                       the ambient factor in a cell no live lamp lights (0.3)
            //   _FR_RoomToneTint0, _FR_RoomToneTint1    rgb on the ambient of theme 0 (Level 0) and theme 1 (Office); other themes 1
            // A light is a map lamp, and takes the row of the cell under it, only if it is a spot pointing straight down (every map
            // lamp is, A5 4.1), it hangs within FR_WR_LAMP_CENTRE of that cell's centre (every map lamp's Light does since the map's
            // M1, FrontRoomsMapWorld.BuildFixture) and the cell holds a row. Every other light keeps all its light: directional
            // lights, the stream rooms', the stair's and the station's lights, and also the Relay's lens light, a door-break breach
            // light or a held light standing in a lamp's cell, which that lamp's row would mask from the wrong origin.
            // WebGL (GLES3, WebGPU) compiles it out, as it does the cue ink: the print variant already binds 12 of WebGL2's 16 sampler
            // units (+2 with light cookies, which the station TV light uses; +1 with probe blending; see _FR_Print), and these are two
            // more. That budget is the WebGL line's call; there FRWallRowVis is the constant 1 and FRRoomTone returns its input.
        #if !defined(SHADER_API_GLES3) && !defined(SHADER_API_WEBGPU)
            #define FR_WALL_ROWS 1
            TEXTURE2D(_FR_WallRows);
            TEXTURE2D(_FR_LampCells);
            float4 _FR_WallRowParams;
            float _FR_WallRowsOn;
            float _FR_RoomToneOn;
            float _FR_RoomToneFloor;
            float4 _FR_RoomToneTint0;
            float4 _FR_RoomToneTint1;
        #else
            #define FR_WALL_ROWS 0
        #endif

            #define FR_WR_NUDGE 0.05        // m along the surface normal: a face belongs to the cell it faces (R3 rule 4)
            #define FR_WR_EDGE_IN 0.02      // the wall edge: fully lit to wallDist - 0.02, dark from wallDist + 0.06 (horizontal m)
            #define FR_WR_EDGE_OUT 0.06
            #define FR_WR_OPEN_SOFT 0.03    // the soft edge of an opening's head and sill (m of the ray's height at the crossing)
            #define FR_WR_LAMP_CENTRE 0.15  // m: the farthest a map lamp's Light stands from its cell's centre (horizontal)
            #define FR_WR_TWO_PI 6.28318530718

            // ---------------------------------------------------------------- stream gate and stream room tone (Lighting line)
            // Red 2026-12-04 23:19 (D-T1 = A, research/light_design/20_light_leaks.md section 9, the look he chose from the clone A/B
            // of the title beat): the title sequence follows the maze's standard, so the room behind each title door stays dark
            // until its own lamps strike. The title's rooms are axis-aligned boxes 12 m long in a line along +z joined by door
            // openings, so "the walls stop every lamp" is an analytic box test with no texture: FRStreamGateVis multiplies into the
            // same 17 sites as FRWallRowVis, and FRRoomTone takes the stream room's own tone before the map's cell table (its own
            // switch: no map exists at the title). FrontRoomsStreamLight (Assets/Scripts/Lighting) writes the globals below from the
            // live stream. With both switches off (0, which is also what an unset global reads) FRStreamGateVis returns 1 and
            // FRRoomTone's stream branch is skipped before any arithmetic, and FRLitPBR keeps URP's own path unless the rows are on:
            // every draw renders as before. Compiled out with the wall rows (GLES3, WebGPU), so WebGL keeps today's title.
            //   _FR_StreamGateOn, _FR_StreamToneOn      0 / 1
            //   _FR_StreamGate      (centre x, z of the first kept door line, room length 12, 1 = a stream is written)
            //   _FR_StreamGateY     (lowest y -1.7, ceiling y 2.9, door opening half width 1.219 (the clear 1.2 and its 0.019
            //                       lining), door head y 2.66)
            //   _FR_StreamGateX     (box half width x 5.75 (the side walls' centre lines), rooms kept n 1..5, door sill y 0, 0)
            //   _FR_StreamDoors[6]  door line k = 0..n: (z, 0 shut / 1 open (off its latch: opening, open, closing or broken) /
            //                       2 seam (no wall), 0, 0). Line 0 is the oldest kept room's rear (its seal: always 0), line k
            //                       the far door of room k - 1, line n the last room's far door; lines past n are 0.
            //   _FR_StreamGaps[5]   room i's side opening: (centre z from the room's entrance line, half length along z signed by its
            //                       wall: > 0 the +x wall, < 0 the -x wall, 0 none; bottom y; top y): the dock's gap under its coiling door
            //   _FR_StreamOutside   1: the map lies past line n (the terminal door), reached only through its opening while it is open;
            //                       0 (the title): nothing past either end
            //   _FR_StreamTone[6]   room i: (fill 0..1 = the live output of its own lamps over their steady output, dead lamps 0;
            //                       tint rgb)
            //   _FR_StreamToneFloor the ambient factor of a room with no live lamp (0.3, the map's RoomToneFloor)
            // Each array is written whole (6, 5 and 6 entries): Unity sizes a global array at its first write.
        #if FR_WALL_ROWS
            float _FR_StreamGateOn;
            float _FR_StreamToneOn;
            float4 _FR_StreamGate;
            float4 _FR_StreamGateY;
            float4 _FR_StreamGateX;
            float4 _FR_StreamDoors[6];
            float4 _FR_StreamGaps[5];
            float _FR_StreamOutside;
            float4 _FR_StreamTone[6];
            float _FR_StreamToneFloor;
        #endif

            // The index URP 17.6 reads a light's data at, for the index a loop passes to GetAdditionalLight (RealtimeLights.hlsl:245-262):
            // Forward+ passes the light's own index (LIGHT_LOOP_BEGIN has already added URP_FP_DIRECTIONAL_LIGHTS_COUNT, and the
            // directional loop runs 0 .. that count), the classic loop maps it through GetPerObjectLightIndex (unity_PackedLightIndices).
            int FRPerObjectLightIndex(uint lightIndex)
            {
            #if USE_CLUSTER_LIGHT_LOOP
                return (int)lightIndex;
            #else
                return GetPerObjectLightIndex(lightIndex);
            #endif
            }

            // The position URP shades a light with (GetAdditionalPerObjectLight, RealtimeLights.hlsl:156-170): xyz world and w 1 for a
            // punctual light, xyz its direction and w 0 for a directional one. USE_STRUCTURED_BUFFER_FOR_LIGHT_DATA is 0 in 17.6
            // (Input.hlsl:12), so it is the UBO array _AdditionalLightsPosition; the other branch keeps the helper exact if that changes.
            float4 FRLightPosAt(int perObjectLightIndex)
            {
            #if USE_STRUCTURED_BUFFER_FOR_LIGHT_DATA
                return _AdditionalLightsBuffer[perObjectLightIndex].position;
            #else
                return _AdditionalLightsPosition[perObjectLightIndex];
            #endif
            }

            // The position URP uses for the light a loop shades as lightIndex, in either loop.
            float4 FRAdditionalLightPos(uint lightIndex)
            {
                return FRLightPosAt(FRPerObjectLightIndex(lightIndex));
            }

            // URP's spot direction (minus the light's forward, UniversalRenderPipelineCore.cs:1850-1854): (0, 1, 0) for a light pointing
            // straight down; (0, 0, 1) for point and directional lights.
            half3 FRLightSpotDirAt(int perObjectLightIndex)
            {
            #if USE_STRUCTURED_BUFFER_FOR_LIGHT_DATA
                return (half3)_AdditionalLightsBuffer[perObjectLightIndex].spotDirection.xyz;
            #else
                return (half3)_AdditionalLightsSpotDir[perObjectLightIndex].xyz;
            #endif
            }

        #if FR_WALL_ROWS
            // The map's cell size (m)
            float FRWallRowCellSize()
            {
                return _FR_WallRowParams.x > 0.0 ? _FR_WallRowParams.x : 3.0;
            }

            // The cell table's texel for a world xz (the table's repeat is done here: a texel load does not wrap)
            float4 FRLampCell(float2 xz)
            {
                float cellSize = FRWallRowCellSize();
                float T = _FR_WallRowParams.y >= 1.0 ? _FR_WallRowParams.y : 128.0;
                float2 c = floor(xz / cellSize);
                float2 m = clamp(c - T * floor(c / T), 0.0, T - 1.0);       // c mod T, exact for T a power of two
                return LOAD_TEXTURE2D(_FR_LampCells, int2(m));
            }
        #endif

            // How much of the light a loop shades as lightIndex reaches this surface past the maze's walls: 1 lit, 0 behind a wall or
            // above an opening's head (below a window's sill), soft at the edges. p is the surface nudged FR_WR_NUDGE along its normal,
            // the bin is atan2 of p - the light in the horizontal plane. 1 for every light that is not a map lamp, and while
            // _FR_WallRowsOn is off. Multiply it into light.distanceAttenuation, so the diffuse and the specular both go.
            half FRWallRowVis(uint lightIndex, float3 posWS, half3 normalWS)
            {
            #if FR_WALL_ROWS
                UNITY_BRANCH
                if (_FR_WallRowsOn > 0.5)
                {
                    int li = FRPerObjectLightIndex(lightIndex);
                    float4 lp = FRLightPosAt(li);
                    if (lp.w < 0.5)
                        return 1.0h;                                            // directional
                    if (FRLightSpotDirAt(li).y < 0.99h)
                        return 1.0h;                                            // not a spot pointing straight down: not a map lamp
                    float cellSize = FRWallRowCellSize();
                    float2 offCentre = lp.xz - (floor(lp.xz / cellSize) + 0.5) * cellSize;
                    if (dot(offCentre, offCentre) > FR_WR_LAMP_CENTRE * FR_WR_LAMP_CENTRE)
                        return 1.0h;                                            // not over its cell's centre: not a map lamp
                    float rowPlusOne = round(FRLampCell(lp.xz).r);
                    float maxRows = _FR_WallRowParams.w >= 1.0 ? _FR_WallRowParams.w : 256.0;
                    if (rowPlusOne < 0.5 || rowPlusOne > maxRows + 0.5)
                        return 1.0h;                                            // no row under this light: not a map lamp
                    int row = (int)rowPlusOne - 1;
                    float3 p = posWS + (float3)normalWS * FR_WR_NUDGE;
                    float2 d = p.xz - lp.xz;
                    float dh = length(d);
                    if (dh < 1e-3)
                        return 1.0h;                                            // straight under the lamp (and atan2(0, 0) is undefined)
                    float K = _FR_WallRowParams.z >= 1.0 ? _FR_WallRowParams.z : 512.0;
                    float a = atan2(d.y, d.x);
                    a = a < 0.0 ? a + FR_WR_TWO_PI : a;
                    float u = a * (K / FR_WR_TWO_PI);
                    float kf = clamp(floor(u), 0.0, K - 1.0);
                    int k = (int)kf;
                    float4 w = LOAD_TEXTURE2D(_FR_WallRows, int2(k, row));
                    float wallDist = w.x;
                    float vis = 1.0 - smoothstep(wallDist - FR_WR_EDGE_IN, wallDist + FR_WR_EDGE_OUT, dh);
                    if (dh > w.y)
                    {
                        // past an opening: the ray from the lamp must cross it between its sill and its head
                        float h = lp.y + (p.y - lp.y) * (w.y / dh);
                        float s = 0.5 * FR_WR_OPEN_SOFT;
                        vis *= smoothstep(w.w - s, w.w + s, h) * (1.0 - smoothstep(w.z - s, w.z + s, h));
                    }
                    return (half)vis;
                }
            #endif
                return 1.0h;
            }

        #if FR_WALL_ROWS
            // The stream room (0 .. n - 1, counted from the first kept door line) that the point q stands in; -1 outside the stream's
            // box (x within the side walls' centre lines, y between the lowest floor and the ceiling, z between lines 0 and n).
            int FRStreamRoomOf(float3 q)
            {
                float len = max(_FR_StreamGate.z, 1.0);
                float n = _FR_StreamGateX.y;
                float u = (q.z - _FR_StreamGate.y) / len;
                bool inside = _FR_StreamGate.w > 0.5 && abs(q.x - _FR_StreamGate.x) < _FR_StreamGateX.x
                    && q.y > _FR_StreamGateY.x && q.y < _FR_StreamGateY.y && u > 0.0 && u < n;
                return inside ? (int)min(floor(u), n - 1.0) : -1;
            }

            // How much of the ray a -> b passes door line k, which it crosses: a seam passes, a shut door (or the rear seal) stops it,
            // an open door passes it where it crosses inside the opening, soft by FR_WR_OPEN_SOFT at the jambs, the head and the sill.
            half FRStreamDoorPass(float3 a, float3 b, int k)
            {
                float4 door = _FR_StreamDoors[clamp(k, 0, 5)];
                if (door.y > 1.5)
                    return 1.0h;                                                // a seam: no wall
                if (door.y < 0.5)
                    return 0.0h;                                                // shut
                float dz = b.z - a.z;
                float t = (door.x - a.z) / (abs(dz) > 1e-6 ? dz : 1e-6);
                float3 c = a + (b - a) * t;
                float s = 0.5 * FR_WR_OPEN_SOFT;
                float vis = 1.0 - smoothstep(_FR_StreamGateY.z - s, _FR_StreamGateY.z + s, abs(c.x - _FR_StreamGate.x));
                vis *= smoothstep(_FR_StreamGateX.z - s, _FR_StreamGateX.z + s, c.y) * (1.0 - smoothstep(_FR_StreamGateY.w - s, _FR_StreamGateY.w + s, c.y));
                return (half)vis;
            }

            // A ray between two points inside the stream's box, in rooms ra and rb: every door line between them must pass. No stream
            // lamp reaches past 14 m (the dock's well strips) and the lines are 12 m apart, so a lit pair is at most two lines apart.
            half FRStreamBetween(float3 a, float3 b, int ra, int rb)
            {
                int lo = min(ra, rb);
                int hi = max(ra, rb);
                if (hi == lo)
                    return 1.0h;
                if (hi - lo > 2)
                    return 0.0h;
                half vis = FRStreamDoorPass(a, b, lo + 1);
                if (hi - lo == 2)
                    vis *= FRStreamDoorPass(a, b, lo + 2);
                return vis;
            }

            // A ray from i (inside the box, room ri) to o (outside it): it must leave the box through an opening, the side gap of the
            // room where it reaches a side wall, or (_FR_StreamOutside) the terminal door, line n; the door lines it crosses before it
            // leaves must pass too. Through the floor, the ceiling or the rear line it never leaves.
            half FRStreamLeave(float3 i, float3 o, int ri)
            {
                float3 d = o - i;
                float cx = _FR_StreamGate.x;
                float hx = _FR_StreamGateX.x;
                float len = max(_FR_StreamGate.z, 1.0);
                float n = _FR_StreamGateX.y;
                float z0 = _FR_StreamGate.y;
                float z1 = z0 + n * len;
                float ox = o.x - cx;
                // the ray's parameter (0 at i, 1 at o) where it leaves each slab; 2 where o lies within that slab
                float tx = abs(ox) >= hx ? ((ox > 0.0 ? hx : -hx) - (i.x - cx)) / d.x : 2.0;
                float ty = o.y >= _FR_StreamGateY.y ? (_FR_StreamGateY.y - i.y) / d.y : (o.y <= _FR_StreamGateY.x ? (_FR_StreamGateY.x - i.y) / d.y : 2.0);
                float tz = o.z >= z1 ? (z1 - i.z) / d.z : (o.z <= z0 ? (z0 - i.z) / d.z : 2.0);
                float3 e = i + d * min(tx, min(ty, tz));                       // where it leaves the box
                int re = (int)clamp(floor((e.z - z0) / len), 0.0, n - 1.0);     // the room it leaves from (n - 1 at the far end)
                float v = 0.0;
                if (tx <= ty && tx <= tz)
                {
                    // through a side wall: only inside the gap of that room on that side
                    float4 g = _FR_StreamGaps[clamp(re, 0, 4)];
                    float side = ox > 0.0 ? 1.0 : -1.0;
                    if (g.y * side > 0.0)
                    {
                        float s = 0.5 * FR_WR_OPEN_SOFT;
                        float hl = abs(g.y);
                        float along = e.z - (z0 + re * len) - g.x;
                        v = 1.0 - smoothstep(hl - s, hl + s, abs(along));
                        v *= smoothstep(g.z - s, g.z + s, e.y) * (1.0 - smoothstep(g.w - s, g.w + s, e.y));
                    }
                }
                else if (tz < ty && o.z >= z1 && _FR_StreamOutside > 0.5)
                {
                    // through the far end: the terminal door, while it is open, to the map past it
                    v = FRStreamDoorPass(i, o, (int)n);
                }
                if (v <= 0.0)
                    return 0.0h;
                return (half)v * FRStreamBetween(i, e, ri, re);                 // and the door lines inside the box before it leaves
            }
        #endif

            // How much of the light a loop shades as lightIndex reaches this surface past the title stream's walls (the stream gate):
            // 1 lit, 0 behind a wall, soft at an opening's rims. p is the surface nudged FR_WR_NUDGE along its normal, as the rows do.
            // 1 for a directional light, when neither the light nor p is inside the stream's box and when both are in the same room;
            // between rooms every door line crossed must pass; into or out of the box only through an opening. 1 while
            // _FR_StreamGateOn is off. Multiply it into light.distanceAttenuation beside FRWallRowVis (the rows take the map's lamps,
            // the gate every light with an end inside the stream's box), so the diffuse and the specular both go. Like FRWallRowVis it
            // takes the loop's lightIndex and reads the light's position only inside its switch. The rims are soft by FR_WR_OPEN_SOFT;
            // there is no FR_WR_EDGE_IN / OUT ramp at a wall: the rows need it because a texel quantizes wallDist, the gate knows each
            // plane exactly, and across a 0.04 m door wall that 0.08 m ramp would leave a lit strip on the far floor under every shut
            // door.
            half FRStreamGateVis(uint lightIndex, float3 posWS, half3 normalWS)
            {
            #if FR_WALL_ROWS
                UNITY_BRANCH
                if (_FR_StreamGateOn > 0.5)
                {
                    float4 lp = FRAdditionalLightPos(lightIndex);
                    if (lp.w < 0.5)
                        return 1.0h;                                            // directional
                    float3 p = posWS + (float3)normalWS * FR_WR_NUDGE;
                    int rl = FRStreamRoomOf(lp.xyz);
                    int rp = FRStreamRoomOf(p);
                    if (rl < 0 && rp < 0)
                        return 1.0h;                                            // neither end in the stream
                    if (rl >= 0 && rp >= 0)
                        return FRStreamBetween(lp.xyz, p, rl, rp);
                    // one end inside: the ray from that end must leave the box through an opening (the same ray either way)
                    float3 inner = rl >= 0 ? lp.xyz : p;
                    float3 outer = rl >= 0 ? p : lp.xyz;
                    return FRStreamLeave(inner, outer, max(rl, rp));
                }
            #endif
                return 1.0h;
            }

            // Room tone: the ambient (bakedGI) of the cell this surface faces, x lerp(_FR_RoomToneFloor, 1, its fill) x its theme's
            // tint, while _FR_RoomToneOn is on. A cell the table does not hold (built 0: outside the map, the stream rooms) keeps the
            // ambient as it came.
            // The stream's room tone comes first, on its own switch (_FR_StreamToneOn; no map exists at the title): a surface whose
            // nudged point is inside the stream's box takes its room's tone, bakedGI x lerp(_FR_StreamToneFloor, 1, the room's fill)
            // x the room's tint (an unset tint is no tint); any other surface goes on to the map's path, unchanged.
            half3 FRRoomTone(half3 bakedGI, float3 posWS, half3 normalWS)
            {
            #if FR_WALL_ROWS
                UNITY_BRANCH
                if (_FR_StreamToneOn > 0.5)
                {
                    int room = FRStreamRoomOf(posWS + (float3)normalWS * FR_WR_NUDGE);
                    if (room >= 0)
                    {
                        float4 tone = _FR_StreamTone[clamp(room, 0, 5)];
                        float3 tint = dot(tone.yzw, tone.yzw) > 0.0 ? tone.yzw : float3(1.0, 1.0, 1.0);    // an unset tint (0) is no tint
                        half k = lerp((half)_FR_StreamToneFloor, 1.0h, (half)saturate(tone.x));
                        return bakedGI * (k * (half3)tint);
                    }
                }
                UNITY_BRANCH
                if (_FR_RoomToneOn > 0.5)
                {
                    float4 cell = FRLampCell(posWS.xz + (float2)normalWS.xz * FR_WR_NUDGE);
                    if (cell.a > 0.5)
                    {
                        float theme = round(cell.b);
                        float3 tint = theme < 0.5 ? _FR_RoomToneTint0.rgb : (theme < 1.5 ? _FR_RoomToneTint1.rgb : float3(1.0, 1.0, 1.0));
                        tint = dot(tint, tint) > 0.0 ? tint : float3(1.0, 1.0, 1.0);        // an unset tint (0) is no tint
                        half k = lerp((half)_FR_RoomToneFloor, 1.0h, (half)saturate(cell.g));
                        return bakedGI * (k * (half3)tint);
                    }
                }
            #endif
                return bakedGI;
            }
#endif // FRONTROOMS_LIGHT_VIS_INCLUDED
