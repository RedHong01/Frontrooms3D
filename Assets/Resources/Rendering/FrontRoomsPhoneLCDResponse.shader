// The phone screen's response (FrontRoomsPhoneLcd.Response and StripResponse; PHONE_SCREEN_SPEC.md 2.4, Red's pick of
// 2026-12-09 16:37: an STN panel takes about 200 ms; 16:43 "the whole phone screen", the strip included): one step of the
// shown picture toward the content per frame. The game-visual line's.
// Pass 0, the step: Graphics.Blit(content, step, this, 0) with _FR_LCDPrev the picture shown so far. The target is ink: 1
// for any content texel that is not 0 (the view's mask holds 1 or 2, the panel's copies 255), else 0. _FR_LCDRate.x is
// the share of the way a dot that inks moves this step, .y a dot that clears (1 - exp(-dt / tau), tau 46.7 and 84.0 ms);
// a dot lands on its target at a = 1 (a hard cut), within .z of it, or when its move toward ink is under .z (a 16-bit
// float's own step near 1, where it would stop short). Out: R the ink as it stands, G 1, the mark that tells the readers
// (FrontRooms/PhoneLCD, FrontRooms/PhoneDots) to take R as a fraction, where a mask's G is 0.
// Pass 1, the copy: Graphics.Blit(step, shown, this, 1), R and G as they are, so the shown texture keeps its identity.
// Pass 2, the strip's step (StripResponse, only while a change settles): Graphics.Blit(strip, step, this, 2) with
// _FR_LCDPrev the strip shown so far, then pass 1 into the shown strip, whose mips are then made again. The strip is
// coverage (FrontRoomsPhoneStrip: R lit, G ghost, each 0..1), not a mask: R, the lit, moves toward the strip's R at the
// same rates (x inking, y clearing), never past it; G, the ghost, is copied as it is (it never eases: 7.5 % of the dot
// colour, FrontRoomsPhoneDots.hlsl FRPD_GHOST, never driven). An inking texel never shows less than the glass showed
// before the step (its lit over its ghost, as the readers compose them: lit + 0.075 x ghost x (1 - lit)), up to its
// target, so a part going from ghost to lit is never under its ghost (30 % on its first 60 Hz frame; the floor acts only
// where a step's own share is under 7.5 %, frames under 3.6 ms, or where a lit part takes another part's ghost). It lands
// at a = 1, within .z, or when its move toward a target above 0 is under .z (a 16-bit float's own step: inking near 1,
// or clearing toward a part's soft edge); a texel clearing to 0 is held exactly by the float and lands within .z.
// Out: R the lit as it stands, G the strip's ghost; the readers take both as they take the strip (no mark).
// One texel per dot (or half-dot), or per strip pixel: sampled by point at the top level, computed in float.
Shader "Hidden/FrontRooms/PhoneLCDResponse"
{
    Properties
    {
        _MainTex ("Content (passes 0, 2) or the step (pass 1)", 2D) = "black" {}
        _FR_LCDPrev ("Shown so far", 2D) = "black" {}
    }
    SubShader
    {
        Tags { "RenderPipeline" = "UniversalPipeline" }

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

        TEXTURE2D(_MainTex);
        TEXTURE2D(_FR_LCDPrev);
        float4 _FR_LCDRate;

        struct Attributes { float4 positionOS : POSITION; float2 uv : TEXCOORD0; };
        struct Varyings { float4 positionCS : SV_POSITION; float2 uv : TEXCOORD0; };

        Varyings Vert(Attributes input)
        {
            Varyings o = (Varyings)0;
            o.positionCS = TransformObjectToHClip(input.positionOS.xyz);
            o.uv = input.uv;
            return o;
        }
        ENDHLSL

        Pass
        {
            Name "PhoneLCDResponse"
            ZTest Always
            ZWrite Off
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag

            float4 Frag(Varyings input) : SV_Target
            {
                float target = step(0.5 / 255.0, SAMPLE_TEXTURE2D_LOD(_MainTex, sampler_PointClamp, input.uv, 0).r);
                float prev = SAMPLE_TEXTURE2D_LOD(_FR_LCDPrev, sampler_PointClamp, input.uv, 0).r;
                float a = target > prev ? _FR_LCDRate.x : _FR_LCDRate.y;
                float d = target - prev;
                float v = prev + d * a;
                bool land = a >= 1.0 || abs(target - v) <= _FR_LCDRate.z || (target > 0.5 && abs(d) * a < _FR_LCDRate.z);
                v = land ? target : v;
                return float4(v, 1.0, 0.0, 1.0);
            }
            ENDHLSL
        }

        Pass
        {
            Name "PhoneLCDResponseCopy"
            ZTest Always
            ZWrite Off
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment FragCopy

            float4 FragCopy(Varyings input) : SV_Target
            {
                float2 shown = SAMPLE_TEXTURE2D_LOD(_MainTex, sampler_PointClamp, input.uv, 0).rg;
                return float4(shown.x, shown.y, 0.0, 1.0);
            }
            ENDHLSL
        }

        Pass
        {
            Name "PhoneLCDResponseStrip"
            ZTest Always
            ZWrite Off
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment FragStrip

            // the ghost's share of the dot colour, as the readers compose it (FrontRoomsPhoneDots.hlsl FRPD_GHOST, spec 2.1)
            #define FR_LCDR_GHOST 0.075

            float4 FragStrip(Varyings input) : SV_Target
            {
                float2 want = SAMPLE_TEXTURE2D_LOD(_MainTex, sampler_PointClamp, input.uv, 0).rg;
                float2 was = SAMPLE_TEXTURE2D_LOD(_FR_LCDPrev, sampler_PointClamp, input.uv, 0).rg;
                float target = saturate(want.x);
                float prev = saturate(was.x);
                bool inking = target > prev;
                float a = inking ? _FR_LCDRate.x : _FR_LCDRate.y;
                float d = target - prev;
                float v = prev + d * a;
                float before = prev + FR_LCDR_GHOST * saturate(was.y) * (1.0 - prev);
                v = inking ? max(v, min(target, before)) : v;
                bool land = a >= 1.0 || abs(target - v) <= _FR_LCDRate.z || (target > 0.0 && a > 0.0 && abs(d) * a < _FR_LCDRate.z);
                v = land ? target : v;
                return float4(v, want.y, 0.0, 1.0);
            }
            ENDHLSL
        }
    }
    Fallback Off
}
