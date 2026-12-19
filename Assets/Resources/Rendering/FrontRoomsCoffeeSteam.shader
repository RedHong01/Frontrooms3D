// FrontRooms coffee steam (game visual, 2026-12-17; FrontRoomsCoffeeSteam): a slow wisp over a hot cup on one camera-facing card.
// Three soft curls rise from the coffee (uv.y 0) and widen as they climb, broken up by value noise advected upward; the card fades
// in over the first 6 % (inside the cup) and out toward the top. Colour = the room's light level (the ambient probe, which the map's
// room tone scales with its lamps) scattered by a near-white vapour, capped at white; premultiplied, so it adds the light it scatters
// and dims what is behind only a little: a pale wisp in a lit room, dark in a dark one (nothing glows). Per renderer (a MaterialPropertyBlock): _Heat (0..1: density and height), _SteamClock (game seconds: a paused
// world holds it), _Seed (each cup its own curls). The card turns to the camera about its own vertical axis in the vertex stage.
// Transparent, no depth write, both faces; no keywords beyond URP's fog.
Shader "FrontRooms/CoffeeSteam"
{
    Properties
    {
        _Heat ("Heat 0..1", Range(0, 1)) = 1
        _SteamClock ("Game seconds", Float) = 0
        _Seed ("Per cup", Float) = 0
        _Vapour ("Vapour albedo", Color) = (0.92, 0.92, 0.9, 1)
        _MaxAlpha ("Densest alpha", Range(0, 0.6)) = 0.32
        _Scatter ("Light scattered toward the eye, x the room's light from above", Range(0, 4)) = 2.2
    }

    SubShader
    {
        Tags { "RenderType" = "Transparent" "Queue" = "Transparent" "RenderPipeline" = "UniversalPipeline" "IgnoreProjector" = "True" }

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
        CBUFFER_START(UnityPerMaterial)
            float _Heat, _SteamClock, _Seed, _MaxAlpha, _Scatter;
            half4 _Vapour;
        CBUFFER_END
        ENDHLSL

        Pass
        {
            Name "CoffeeSteam"
            Tags { "LightMode" = "UniversalForward" }
            // premultiplied: vapour adds the light it scatters and dims what is behind only a little (it absorbs little), so it
            // reads as a pale haze on a bright wall and on a dark doorway alike
            Blend One OneMinusSrcAlpha
            ZWrite Off
            Cull Off

            HLSLPROGRAM
            #pragma target 3.0
            #pragma vertex Vert
            #pragma fragment Frag
            #pragma multi_compile_fog
            #pragma multi_compile_instancing

            #include "Packages/com.unity.render-pipelines.core/ShaderLibrary/AmbientProbe.hlsl"

            struct Attributes { float4 positionOS : POSITION; float2 uv : TEXCOORD0; UNITY_VERTEX_INPUT_INSTANCE_ID };
            struct Varyings { float4 positionCS : SV_POSITION; float2 uv : TEXCOORD0; float fogCoord : TEXCOORD1; UNITY_VERTEX_OUTPUT_STEREO };

            Varyings Vert(Attributes input)
            {
                Varyings o = (Varyings)0;
                UNITY_SETUP_INSTANCE_ID(input);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                // turn the card about its vertical axis toward the camera: its x along the camera's flat right
                float3 originWS = TransformObjectToWorld(float3(0, 0, 0));
                float3 toCam = _WorldSpaceCameraPos - originWS;
                toCam.y = 0;
                float len = length(toCam);
                float3 fwd = len > 1e-4 ? toCam / len : float3(0, 0, 1);
                float3 right = normalize(cross(float3(0, 1, 0), fwd));
                float3 scaleX = float3(length(UNITY_MATRIX_M._m00_m10_m20), length(UNITY_MATRIX_M._m01_m11_m21), 1);
                float3 posWS = originWS + right * input.positionOS.x * scaleX.x + float3(0, 1, 0) * input.positionOS.y * scaleX.y;
                o.positionCS = TransformWorldToHClip(posWS);
                o.uv = input.uv;
                o.fogCoord = ComputeFogFactor(o.positionCS.z);
                return o;
            }

            float Hash(float2 p)
            {
                float3 p3 = frac(float3(p.xyx) * 0.1031);
                p3 += dot(p3, p3.yzx + 33.33);
                return frac((p3.x + p3.y) * p3.z);
            }

            float Noise(float2 p)
            {
                float2 i = floor(p);
                float2 f = frac(p);
                float2 u = f * f * (3.0 - 2.0 * f);
                return lerp(lerp(Hash(i), Hash(i + float2(1, 0)), u.x), lerp(Hash(i + float2(0, 1)), Hash(i + float2(1, 1)), u.x), u.y);
            }

            half4 Frag(Varyings input) : SV_Target
            {
                float heat = saturate(_Heat);
                float t = _SteamClock + _Seed * 7.3;
                float x = input.uv.x - 0.5;          // across, -0.5..0.5 of the card
                float y = input.uv.y;                // up, 0..1 of the card
                // the column's reach shrinks as the cup cools
                float top = lerp(0.35, 1.0, heat);
                float d = 0.0;
                [unroll] for (int k = 0; k < 3; k++)
                {
                    float kk = k;
                    float phase = t * (0.55 + 0.17 * kk) + kk * 2.09 + _Seed;
                    float centre = (0.10 + 0.05 * kk) * y * sin(y * (4.1 + kk) - phase) + 0.03 * sin(phase * 0.7 + kk);
                    float width = 0.07 + 0.22 * y;
                    float z = (x - centre) / width;
                    float g = exp(-z * z);
                    d += g * (0.55 - 0.12 * kk);
                }
                // break-up: value noise advected upward, two octaves
                float2 q = float2(x * 7.0 + 0.6 * sin(t * 0.4 + y * 3.0), y * 5.0 - t * 0.9);
                float n = Noise(q) * 0.65 + Noise(q * 2.3 + 11.7) * 0.35;
                d *= smoothstep(0.25, 0.85, n + 0.25 * (1.0 - y));
                // in over the first 6 % (under the rim), out toward the top
                d *= smoothstep(0.0, 0.06, y) * (1.0 - smoothstep(top * 0.45, top, y));
                float alpha = saturate(d) * _MaxAlpha * heat;
                // vapour scatters the room's light from above toward the eye: brighter than a wall it hangs in front of, as
                // steam reads in a lit room, and as dark as the room where there is no light (never a glow)
                // the room's light level from the ambient probe (the map's room tone keeps it low and scales it with the lamps):
                // x _Scatter x 2.5, capped; a dark room gives a dark wisp (never a glow)
                half3 ambient = max((half3)SampleSH(half3(0, 1, 0)), (half3)0.0h);
                half lum = dot(ambient, half3(0.2126h, 0.7152h, 0.0722h));
                half3 col = _Vapour.rgb * saturate(lum * (half)_Scatter * 2.5h);
                col = MixFog(col, input.fogCoord);
                return half4(col * (half)alpha, (half)(alpha * 0.45));
            }
            ENDHLSL
        }
    }
    Fallback Off
}
