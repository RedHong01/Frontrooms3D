#ifndef FRONTROOMS_PAIR_LIGHT_INCLUDED
#define FRONTROOMS_PAIR_LIGHT_INCLUDED
// FrontRooms, the square lamps' light (game visual line; Q2, A111; Red 2026-12-19 23:50: the lit area must fit the smaller lamps, by ray
// tracing, across the game's lighting). FrontRooms/Surface includes this after FrontRoomsLightVis.hlsl, whose light-index helpers it
// uses, and takes every punctual light of its pixel loops through FRAdditionalLight and its ambient with FRPairTop added.
//
// A square-lamp cell hangs two L11 lenses, 0.51 x 0.52 m each, 0.6 m either side of its one Light (one Light a cell: the budgets, the
// wall rows, the circuits and the telemetry count Lights). URP lit the cell from that one point. Ray traced with the real lenses
// (structures_assets/square_q2/light_check: the map's plain rooms, every bounce), the floor is the same light either way, but the walls
// are not: along the pair the traced wall is nearly even where the one point left a bright patch between the two lamps (2.5 : 1 along
// the wall at 1.9 m, measured in the map), and the wall a lamp hangs near is brightest at 2.2 m where the one point put it at 1.6 m.
//
// So the Light's output leaves from its two lenses here: half from each lens's centre, in the ceiling plane, falling with the angle as
// cos^1.25 (fitted to the traced rooms: the lens by itself falls as about cos^1.5, and the difference stands in for the light the walls
// throw back), softened by the lens's size, with URP's range window. The two arrive as one vector: its length is the attenuation and its
// direction the light's. A lens the surface turns away from is left out of it, so for a diffuse surface the vector gives exactly the sum
// of the two (a body passing under a lamp has one lens before it and one behind). FR_PAIR_GAIN keeps the floor's mean what the one spot
// gave it.
//
// Forward+ lists a Light only inside its cone (81 degrees off straight down), so the loops cannot light the top 0.3 m of a wall: the
// light fades out of them from 78 to 81 degrees, and FRPairTop adds what the fade took, for the pixels within 1 m of the ceiling
// alone, from the camera's own light list, past the same walls (FRWallRowVis, FRStreamGateVis). It comes with the ambient: no shadow
// map (a column's shadow on a wall ends where the strip begins) and no highlight. The pool's tile and the stair's and Run!'s own-light
// surfaces, which no pair lights, compile without it.
//
// The mark is the Light's inner cone angle, 95 degrees where every other troffer, pendant and wrap of the map has 96 (ModuleUnits.
// SquareLightInner; a shader that takes the cone as it is sees 1 % less on the floor, 2.5 % less high on a wall): no keyword, no per-light
// table, no branch for any other light beyond the test. The pair lies along world z everywhere (the map, the start room, the title's
// rooms). A tight shadow cone (the title's furnished rooms) is not marked and stays one spot. WebGL compiles it out with the wall rows and
// keeps the one spot, as does a desktop scene with neither the map's wall rows nor the stream gate on (FRLitPBR then runs URP's own loop).
// What else lights itself from these Lights (the ray-traced glass's kernel, small props on URP's own shaders, the water) sees the one spot.
//
// A wall square to the pair (north, south) hangs 0.8 m from the near lens, so its upper half and its door heads are bright (traced
// 1.07 at 2.2 m under the lamp, here 1.13, the one spot 0.47). _FR_PairHeads 0..1 (FrontRoomsLampKit.PairHeads; 0 as traced) draws the two
// lenses in toward the cell's centre for such walls alone; at 1 the same place reads 0.78. Tools' A|B: _FR_PairLightOff 1 = the one spot,
// 2 = the two lenses inside the cone alone.

#define FR_PAIR_Z 1.926204          // 1 / (cos 47.5 - cos 81): the mark in URP's spot attenuation ...
#define FR_PAIR_W -0.301325         // ... and -cos 81 x that (a 96 degree lamp has 1.950473 and -0.305121)
#define FR_PAIR_CUT 0.156434        // cos 81: the Light's cone
#define FR_PAIR_TOP 0.207912        // cos 78: the loops carry all of the light from here in
#define FR_PAIR_HALF 0.6            // m, world z: ModuleUnits.SquareLensOffsetZ
#define FR_PAIR_LIFT 0.06           // m, from the Light up to the lens plane: ModuleUnits.LampDrop
#define FR_PAIR_SIZE2 0.12          // m2, the lens's size in the squared distance
#define FR_PAIR_GAIN 1.274
#define FR_PAIR_STRIP 1.0           // m under a pair's lens plane that FRPairTop lights: 81 degrees at 6 m, the farthest lamp it takes

#if FR_WALL_ROWS
float _FR_PairLightOff;
float _FR_PairHeads;

// URP's attenuation constants of a light: (1 / range^2, -, 1 / (cos inner - cos outer), -cos outer x that)
float4 FRLightAttAt(int perObjectLightIndex)
{
#if USE_STRUCTURED_BUFFER_FOR_LIGHT_DATA
    return _AdditionalLightsBuffer[perObjectLightIndex].attenuation;
#else
    return _AdditionalLightsAttenuation[perObjectLightIndex];
#endif
}

bool FRIsPair(float4 att)
{
    return abs(att.z - FR_PAIR_Z) < 0.004 && abs(att.w - FR_PAIR_W) < 0.002;
}

// The light of the two lenses at a point as one vector (length: the attenuation), and the share of it the loops carry. d: from the point
// to the Light; a lens behind the surface (normalWS) gives nothing; a zero normal takes both.
float3 FRPairVector(float3 d, float invRange2, float3 normalWS, out float inCone)
{
    float q = max(dot(d, d), 1e-4);
    float window = saturate(1.0 - (q * invRange2) * (q * invRange2));
    float cone = saturate((d.y * rsqrt(q) - FR_PAIR_CUT) * (1.0 / (FR_PAIR_TOP - FR_PAIR_CUT)));
    inCone = cone * cone * (3.0 - 2.0 * cone);
    float y = d.y + FR_PAIR_LIFT;
    float2 z = d.z + float2(-FR_PAIR_HALF, FR_PAIR_HALF) * (1.0 - _FR_PairHeads * abs(normalWS.z));
    float2 inv = rsqrt(d.x * d.x + y * y + z * z + FR_PAIR_SIZE2);
    float2 c = saturate(y * inv);
    float2 a = c * sqrt(sqrt(c)) * inv * inv * inv;         // the profile over the squared distance, x 1 / distance for the vectors
    a *= step(0.0, normalWS.x * d.x + normalWS.y * y + normalWS.z * z);
    return float3(d.x * (a.x + a.y), y * (a.x + a.y), dot(z, a)) * (0.5 * FR_PAIR_GAIN * window * window);
}
#endif

// A square-lamp cell's Light as its two lenses send it: light.direction and light.distanceAttenuation rewritten, everything else (colour,
// shadow, cookie, layers) as URP gave it. Any other light is untouched.
void FRPairLight(inout Light light, uint lightIndex, float3 positionWS, half3 normalWS)
{
#if FR_WALL_ROWS
    int li = FRPerObjectLightIndex(lightIndex);
    float4 att = FRLightAttAt(li);
    UNITY_BRANCH
    if (FRIsPair(att) && abs(_FR_PairLightOff - 1.0) > 0.5)
    {
        float inCone;
        float3 s = FRPairVector(FRLightPosAt(li).xyz - positionWS, att.x, (float3)normalWS, inCone) * inCone;
        float len = length(s);
        light.distanceAttenuation = len;
        light.direction = len > 1e-6 ? half3(s / len) : light.direction;
    }
#endif
}

// What the pixel loops of FrontRooms/Surface take a punctual light through (URP's GetAdditionalLight, then the pair's light): for the
// surface's own normal, or for another one (the back of a thin sheet).
Light FRAdditionalLightFor(uint lightIndex, InputData inputData, half4 shadowMask, AmbientOcclusionFactor aoFactor, half3 normalWS)
{
    Light light = GetAdditionalLight(lightIndex, inputData, shadowMask, aoFactor);
    FRPairLight(light, lightIndex, inputData.positionWS, normalWS);
    return light;
}

Light FRAdditionalLight(uint lightIndex, InputData inputData, half4 shadowMask, AmbientOcclusionFactor aoFactor)
{
    return FRAdditionalLightFor(lightIndex, inputData, shadowMask, aoFactor, inputData.normalWS);
}

// The pairs' light on what hangs or stands within FR_PAIR_STRIP of their lens plane, past their Lights' cones: the share FRPairLight's
// fade left out, in the ambient's units (add it to bakedGI). below: how far the point is under the ceiling its renderer knows (FR_CEILING_
// HEIGHT, which the map writes on every shell), at most FR_PAIR_STRIP + slack for the loop to run at all. slack: 0.5 where the renderer
// may only hold the default 2.9 m in a room of 2.4 m (a door, a prop), so the strip itself is measured from each lamp.
half3 FRPairTop(float3 positionWS, half3 normalWS, float below, float slack)
{
    float3 sum = float3(0.0, 0.0, 0.0);
#if FR_WALL_ROWS && USE_CLUSTER_LIGHT_LOOP && !defined(_FR_TILE) && !defined(_FR_OWN_LIGHTS)
    UNITY_BRANCH
    if (below > -0.05 && below < FR_PAIR_STRIP + slack && normalWS.y > -0.95h && _FR_PairLightOff < 0.5)
    {
        // the camera's punctual lights: after the directional ones, as the clustered loops count them
        uint first = min(URP_FP_DIRECTIONAL_LIGHTS_COUNT, (uint)MAX_VISIBLE_LIGHTS);
        uint last = min(first + URP_FP_PROBES_BEGIN, (uint)MAX_VISIBLE_LIGHTS);
        [loop] for (uint i = first; i < last; i++)
        {
            float3 d = FRLightPosAt((int)i).xyz - positionWS;
            float flat2 = dot(d.xz, d.xz);
            UNITY_BRANCH
            if (flat2 < 36.0 && d.y > -0.1 && d.y < FR_PAIR_STRIP)
            {
                float4 att = FRLightAttAt((int)i);
                UNITY_BRANCH
                if (FRIsPair(att))
                {
                    float inCone;
                    float3 s = FRPairVector(d, att.x, (float3)normalWS, inCone);
                    // soft at the strip's lower edge and at its farthest lamps
                    float e = saturate(dot(s, (float3)normalWS)) * (1.0 - inCone)
                        * saturate((FR_PAIR_STRIP - d.y - FR_PAIR_LIFT) * 4.0) * saturate((36.0 - flat2) * (1.0 / 14.0));
                    UNITY_BRANCH
                    if (e > 1e-4)
                    {
                    #if USE_STRUCTURED_BUFFER_FOR_LIGHT_DATA
                        float3 color = _AdditionalLightsBuffer[i].color.rgb;
                    #else
                        float3 color = _AdditionalLightsColor[i].rgb;
                    #endif
                        sum += color * (e * FRWallRowVis(i, positionWS, normalWS) * FRStreamGateVis(i, positionWS, normalWS));
                    }
                }
            }
        }
    }
#endif
    return (half3)sum;
}
#endif // FRONTROOMS_PAIR_LIGHT_INCLUDED
