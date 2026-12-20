#ifndef FRONTROOMS_PAIR_GLINT_INCLUDED
#define FRONTROOMS_PAIR_GLINT_INCLUDED
// FrontRooms, the square lamps in glass (game visual line; Q2, A111; 2026-12-20). A pane adds URP's sharp highlight of every Light on top
// of its reflection. Under the long lamp the Light hung inside the mirrored lens, and the highlight read as the lens's hot core; a square
// lamp's one Light hangs on the dark tile between its two lenses, and the highlight stood there by itself, like a third lamp. Here a
// marked Light (ModuleUnits.SquareLightInner; FrontRoomsPairLight.hlsl) sends its light from the lens the mirrored view ray passes nearer
// to, so each mirrored lens has its own core for one light's cost, and the pane's dust keeps the light of the pair. Every other light is
// URP's.
//
// Include it after URP's RealtimeLights.hlsl and before its Lighting.hlsl: from here on GetAdditionalLight is FRGlintLight, in
// UniversalFragmentPBR too. The numbers are FrontRoomsPairLight.hlsl's.

#define FR_GLINT_Z 1.926204         // the mark in URP's spot attenuation: 1 / (cos 47.5 - cos 81) ...
#define FR_GLINT_W -0.301325        // ... and -cos 81 x that
#define FR_GLINT_HALF 0.6           // m, world z: ModuleUnits.SquareLensOffsetZ
#define FR_GLINT_LIFT 0.06          // m, from the Light up to the lens plane: ModuleUnits.LampDrop

Light FRGlintLight(uint i, float3 positionWS)
{
    return GetAdditionalLight(i, positionWS);
}

Light FRGlintLight(uint i, InputData inputData, half4 shadowMask, AmbientOcclusionFactor aoFactor)
{
    Light light = GetAdditionalLight(i, inputData, shadowMask, aoFactor);
#if USE_CLUSTER_LIGHT_LOOP
    int li = (int)i;
#else
    int li = GetPerObjectLightIndex(i);
#endif
#if USE_STRUCTURED_BUFFER_FOR_LIGHT_DATA
    float4 att = _AdditionalLightsBuffer[li].attenuation;
    float3 at = _AdditionalLightsBuffer[li].position.xyz;
#else
    float4 att = _AdditionalLightsAttenuation[li];
    float3 at = _AdditionalLightsPosition[li].xyz;
#endif
    UNITY_BRANCH
    if (abs(att.z - FR_GLINT_Z) < 0.004 && abs(att.w - FR_GLINT_W) < 0.002)
    {
        float3 d = at - inputData.positionWS;
        float3 a = float3(d.x, d.y + FR_GLINT_LIFT, d.z - FR_GLINT_HALF);
        float3 b = float3(d.x, d.y + FR_GLINT_LIFT, d.z + FR_GLINT_HALF);
        float3 mirrored = reflect(-(float3)inputData.viewDirectionWS, (float3)inputData.normalWS);
        float2 inv = rsqrt(max(float2(dot(a, a), dot(b, b)), 1e-4));
        bool first = dot(mirrored, a) * inv.x > dot(mirrored, b) * inv.y;
        float3 l = first ? a * inv.x : b * inv.y;
        float nearer = first ? inv.x : inv.y;
        light.direction = (half3)l;
        light.distanceAttenuation *= dot(d, d) * nearer * nearer;           // over that lens's own distance
    }
    return light;
}

#define GetAdditionalLight FRGlintLight
#endif // FRONTROOMS_PAIR_GLINT_INCLUDED
