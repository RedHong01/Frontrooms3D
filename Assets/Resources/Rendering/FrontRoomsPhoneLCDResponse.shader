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
// Passes 3 to 5, the shown strip's mips (StripResponse.Mips, the far strip fix of 12-11): each level is the strip's own CPU
// mip (Texture2D.Apply) plus the eased strip's difference from the strip at that level, so once every texel has landed
// (the difference 0) each level is the strip's own, bit for bit where the format holds it, and the hand-back to the strip
// changes nothing at any distance. RenderTexture.GenerateMips, which made them before, weights an odd side's two texels the
// other way round from the strip's CPU mips: from the 54 x 4 level on, the docked glass's strip read up to 40 levels of
// coverage heavier through a settle, then stepped back at the hand-back. Each pass draws one level of a target
// (Graphics.SetRenderTarget(rt, mip), a quad over the whole viewport with its corners in clip space, no matrices) and reads
// every source texel by its integer place at a given level (LOAD: no filter, no flip; row 0 is row 0 in every texture on
// every API). _FR_LCDLevel: x the level read of _MainTex (the strip), y that of _FR_LCDDelta and _FR_LCDBase, and for pass
// 4, z and w the size of that level.
// Pass 3, a level above the first odd side: R the strip's plus (_FR_LCDDelta, the eased strip's mips, less _FR_LCDBase, the
// strip's own top level's mips, both by GenerateMips), G the strip's ghost.
// Pass 4, the first level made from an odd side (the strip's 54 x 4 from 108 x 9), into a small target: the eased strip's
// difference by the strip's own rule, from the level above (the centre tap's two texels on each axis, weighted (1 - f, f)
// across and (f, 1 - f) down, as the 12-11 run's crisp far views show the CPU mips make an odd height; both rules are the
// 2 x 2 box on every even side). GenerateMips then makes its mips: every later step of the strip's sides is even, or odd
// across, where the two rules agree.
// Pass 5, the levels from the first odd side down: R the strip's plus pass 4's difference at that level, G the strip's ghost.
Shader "Hidden/FrontRooms/PhoneLCDResponse"
{
    Properties
    {
        _MainTex ("Content (passes 0, 2), the step (pass 1) or the strip (passes 3, 5)", 2D) = "black" {}
        _FR_LCDPrev ("Shown so far", 2D) = "black" {}
        _FR_LCDDelta ("The eased strip with its mips (passes 3, 4) or pass 4's difference (pass 5)", 2D) = "black" {}
        _FR_LCDBase ("The strip's top level with its GPU mips (passes 3, 4)", 2D) = "black" {}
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

        // passes 3 to 5 (the strip's mips): the levels read, and the quad's corners taken as they are (clip space)
        TEXTURE2D(_FR_LCDDelta);
        TEXTURE2D(_FR_LCDBase);
        float4 _FR_LCDLevel;

        struct LevelAttributes { float3 positionOS : POSITION; };

        float4 VertLevel(LevelAttributes input) : SV_POSITION
        {
            return float4(input.positionOS.xy, 0.5, 1.0);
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

        Pass
        {
            Name "PhoneLCDResponseStripLevel"
            ZTest Always
            ZWrite Off
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex VertLevel
            #pragma fragment FragLevel

            // a level above the first odd side: the strip's own texel plus the eased strip's difference from the strip there
            // (two GPU mip chains made alike from their top levels: 0 wherever the eased strip has landed)
            float4 FragLevel(float4 positionCS : SV_POSITION) : SV_Target
            {
                int2 t = int2(positionCS.xy);
                float2 own = LOAD_TEXTURE2D_LOD(_MainTex, t, (int)_FR_LCDLevel.x).rg;
                float eased = LOAD_TEXTURE2D_LOD(_FR_LCDDelta, t, (int)_FR_LCDLevel.y).r;
                float strip = LOAD_TEXTURE2D_LOD(_FR_LCDBase, t, (int)_FR_LCDLevel.y).r;
                return float4(saturate(own.x + (eased - strip)), own.y, 0.0, 1.0);
            }
            ENDHLSL
        }

        Pass
        {
            Name "PhoneLCDResponseStripOdd"
            ZTest Always
            ZWrite Off
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex VertLevel
            #pragma fragment FragOdd

            // the eased strip's difference from the strip at texel t of level lod
            float Difference(int2 t, int lod)
            {
                return LOAD_TEXTURE2D_LOD(_FR_LCDDelta, t, lod).r - LOAD_TEXTURE2D_LOD(_FR_LCDBase, t, lod).r;
            }

            // the first level made from an odd side, from the level above (level _FR_LCDLevel.y, _FR_LCDLevel.zw texels), by
            // the strip's own rule: each texel's centre tap s = (i + 0.5) n / m - 0.5 and its two texels on each axis, weighted
            // (1 - f, f) across and the other way round, (f, 1 - f), down (f is 0.5 on every even side: the 2 x 2 box)
            float4 FragOdd(float4 positionCS : SV_POSITION) : SV_Target
            {
                float2 n = max(_FR_LCDLevel.zw, 1.0);
                float2 m = max(floor(n * 0.5), 1.0);
                float2 s = clamp((floor(positionCS.xy) + 0.5) * n / m - 0.5, 0.0, n - 1.0);
                float2 i0 = floor(s);
                float2 f = s - i0;
                float2 i1 = min(i0 + 1.0, n - 1.0);
                int lod = (int)_FR_LCDLevel.y;
                float d00 = Difference(int2(i0.x, i0.y), lod);
                float d10 = Difference(int2(i1.x, i0.y), lod);
                float d01 = Difference(int2(i0.x, i1.y), lod);
                float d11 = Difference(int2(i1.x, i1.y), lod);
                float row0 = lerp(d00, d10, f.x);
                float row1 = lerp(d01, d11, f.x);
                return float4(lerp(row1, row0, f.y), 0.0, 0.0, 1.0);
            }
            ENDHLSL
        }

        Pass
        {
            Name "PhoneLCDResponseStripOddLevel"
            ZTest Always
            ZWrite Off
            Cull Off

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex VertLevel
            #pragma fragment FragOddLevel

            // a level from the first odd side down: the strip's own texel plus pass 4's difference at its level
            float4 FragOddLevel(float4 positionCS : SV_POSITION) : SV_Target
            {
                int2 t = int2(positionCS.xy);
                float2 own = LOAD_TEXTURE2D_LOD(_MainTex, t, (int)_FR_LCDLevel.x).rg;
                float difference = LOAD_TEXTURE2D_LOD(_FR_LCDDelta, t, (int)_FR_LCDLevel.y).r;
                return float4(saturate(own.x + difference), own.y, 0.0, 1.0);
            }
            ENDHLSL
        }
    }
    Fallback Off
}
