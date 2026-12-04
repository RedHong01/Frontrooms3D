// FrontRooms phone LCD: the screen of the phone the player carries (Frontrooms3D/Documentation/system_design/player_phone.md,
// section 1, A74). The shader is the game-visual line's; what the screen SHOWS is not: the content texture comes from the
// interaction line's screen code, its graphics from the information-design line. Research and the look's reasons:
// Frontrooms3D/Documentation/research/player_phone/10_research.md (the period panel: R1; presenting it in hand: R2) and
// 20_design.md (the decisions, D2-D3).
//
// The panel: a positive-mode yellow-green STN dot matrix (blue-black dots on yellow-green) under a clear acrylic window,
// edge-lit by yellow-green LEDs (about 567 nm) hidden under the lower edge of the window, with a transflector behind it so
// it still reads with the light off, as the backlit 1991-92 handsets and two-way radios did. Lit, low and dead are this one
// shader, driven from C# (FrontRoomsPhoneLcd):
//   _Backlight  0..1 the LEDs: 1 lit; the warning's one dip; a steady dim with reduce flashing; 0 dead.
//   _Drive      0..1 the liquid crystal's drive: 1 powered. At zero charge it relaxes over about 0.4 s, so the last
//               picture fades out of the glass instead of vanishing, as a real STN panel does.
// Content contract: _ContentTex, R = ink 0..1 (grey levels allowed), origin bottom-left.
//   _ContentMode 0 (default): one texel per dot (_Dots, 120 x 160 on the REC handset), each dot one flat value, so the
//                picture is the panel's own dot matrix.
//   _ContentMode 1: any resolution, sampled as an image, the dot grid laid over it (a layout drawn at screen resolution).
// Black (no ink) when nothing is bound.
//
// Light: URP's own PBR (UniversalFragmentPBR) with FrontRooms/Surface's light keywords, so the panel with its light off
// takes exactly the light the phone's body takes; the front polarizer's own soft sheen is that PBR's specular. The
// window over it is clear acrylic (F0 0.04 and the Fresnel of URP's clear coat) that reflects the room through the
// scene's reflection probes only, topped up to the full captured light as every glass in the game is, so the ceiling's
// light fittings show in it in their own shapes and slide across it as the player moves. URP's clear coat would also add every punctual light as a round hotspot, which covered the top
// lines of the screen in the first in-game look, so the window is added here instead (_CLEARCOAT is not defined).
// The ink casts its shadow on the reflector one glass thickness below it (the double image of the period's reflective
// panels), offset by the view and by the ambient light's main direction (the light probe's first-order term). Reduce
// screen effects (_Reduce 1, C#): no window reflection and half the dot grid; C# stops the ghosting and the flicker.
//
// Band-limited like the tube (FrontRoomsScreenVideo): the dot grid is a Fourier series of the dot's profile whose k-th
// harmonic fades in from 2k to 4k screen px per dot (3 harmonics), so it never draws above the pixel grid's Nyquist limit
// and never shimmers as the phone sways; the reflector grain fades in from 2 to 4 px per grain. The picture's own dot
// edges are box-filtered over the pixel footprint. NO BOOST: nothing raises a level; the backlight term stays at or under
// 1 per channel, and the final colour passes a soft shoulder from 0.8 that never reaches 1 (the post Bloom threshold is
// 1.05), so neither the screen nor a reflection in its window ever blooms.
//
// Passes: ForwardLit; DepthOnly and DepthNormalsOnly for the docked phone in the world (the held phone's pass,
// FrontRoomsPhoneBody, draws only the forward pass). No ShadowCaster: the panel lies inside the body, which casts.
Shader "FrontRooms/PhoneLCD"
{
    Properties
    {
        _ContentTex ("Content: R = ink (the interaction line's)", 2D) = "black" {}
        _ContentMode ("Content: 0 one texel per dot, 1 image", Float) = 0
        _Dots ("Dots: x, y; z, w = 1/x, 1/y", Vector) = (120, 160, 0.0083333333, 0.00625)
        _ActiveRect ("Active area in window UV: min xy, max zw", Vector) = (0.0621, 0.0930, 0.9379, 0.9070)
        _WindowMM ("Window: x w mm, y h mm, z recess mm, w reflector depth mm", Vector) = (46.0, 60.0, 1.4, 0.55)
        [HDR] _BacklightColor ("Backlight through the panel (linear, max 1)", Color) = (0.40, 0.60, 0.045, 1)
        _Backlight ("Backlight 0..1 (C#)", Range(0, 1)) = 1
        _Drive ("Liquid crystal drive 0..1 (C#)", Range(0, 1)) = 1
        _BgAlbedo ("Panel, light off (no ink)", Color) = (0.56, 0.60, 0.40, 1)
        _InkAlbedo ("Ink, light off", Color) = (0.085, 0.10, 0.115, 1)
        _InkTransmit ("Ink: share of the backlight it passes", Range(0, 0.3)) = 0.035
        _GapFrac ("Gap between dots, share of the pitch", Range(0, 0.3)) = 0.1
        _GridFaint ("Faint grid of the electrodes", Range(0, 0.1)) = 0.02
        _Grain ("Reflector grain (+-)", Range(0, 0.1)) = 0.039
        _ShadowStrength ("Ink shadow on the reflector", Range(0, 1)) = 0.55
        _EdgeLobes ("LED lobes along the lower edge", Range(0, 0.4)) = 0.1
        _EdgeFalloff ("Backlight falloff to the top", Range(0, 0.4)) = 0.08
        _PolarizerSmooth ("Front polarizer smoothness (anti-glare)", Range(0, 1)) = 0.42
        _Coat ("Window reflection (probes only)", Range(0, 1)) = 1
        _CoatSmooth ("Window smoothness (pocket-worn acrylic)", Range(0, 1)) = 0.86
        _Smudge ("Window smudges", Range(0, 1)) = 0.35
        _Reduce ("Reduce screen effects (C#)", Range(0, 1)) = 0
        [HideInInspector] _BaseMap ("RT trace texture", 2D) = "white" {}
        [HideInInspector] _BaseColor ("RT trace tint", Color) = (0.56, 0.60, 0.40, 1)
    }

    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" "UniversalMaterialType" = "Lit" "Queue" = "Geometry" }
        LOD 300

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

        CBUFFER_START(UnityPerMaterial)
            float4 _BaseMap_ST;
            half4 _BaseColor;
            float4 _Dots;
            float4 _ActiveRect;
            float4 _WindowMM;
            half4 _BacklightColor;
            half4 _BgAlbedo;
            half4 _InkAlbedo;
            half _ContentMode;
            half _Backlight;
            half _Drive;
            half _InkTransmit;
            half _GapFrac;
            half _GridFaint;
            half _Grain;
            half _ShadowStrength;
            half _EdgeLobes;
            half _EdgeFalloff;
            half _PolarizerSmooth;
            half _Coat;
            half _CoatSmooth;
            half _Smudge;
            half _Reduce;
        CBUFFER_END
        ENDHLSL

        Pass
        {
            Name "ForwardLit"
            Tags { "LightMode" = "UniversalForward" }
            Cull Back
            ZWrite On

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment Frag

            // FrontRooms/Surface's light keywords, so the panel and the phone's body take the same light
            #pragma multi_compile _ _MAIN_LIGHT_SHADOWS _MAIN_LIGHT_SHADOWS_CASCADE _MAIN_LIGHT_SHADOWS_SCREEN
            #pragma multi_compile _ _ADDITIONAL_LIGHTS_VERTEX _ADDITIONAL_LIGHTS
            #pragma multi_compile _ EVALUATE_SH_MIXED EVALUATE_SH_VERTEX
            #pragma multi_compile_fragment _ _ADDITIONAL_LIGHT_SHADOWS
            #pragma multi_compile_fragment _ _SHADOWS_SOFT _SHADOWS_SOFT_LOW _SHADOWS_SOFT_MEDIUM _SHADOWS_SOFT_HIGH
            #pragma multi_compile_fragment _ _SCREEN_SPACE_OCCLUSION
            #pragma multi_compile_fragment _ _LIGHT_COOKIES
            #pragma multi_compile _ _LIGHT_LAYERS
            #pragma multi_compile _ _CLUSTER_LIGHT_LOOP
            #pragma multi_compile_fragment _ _REFLECTION_PROBE_BLENDING
            #pragma multi_compile_fragment _ _REFLECTION_PROBE_BOX_PROJECTION
            #pragma multi_compile_fragment _ LOD_FADE_CROSSFADE
            #include_with_pragmas "Packages/com.unity.render-pipelines.universal/ShaderLibrary/RenderingLayers.hlsl"
            #include_with_pragmas "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Fog.hlsl"
            #pragma multi_compile_instancing

            // no _CLEARCOAT: the window is added in Frag from the reflection probes only (see the header)
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Lighting.hlsl"
        #if defined(LOD_FADE_CROSSFADE)
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/LODCrossFade.hlsl"
        #endif

            TEXTURE2D(_ContentTex);

            // FrontRooms/Surface's zone height fog (FrontRoomsZoneLook), so a docked phone in a pool zone fogs like the
            // room around it; x is 0 everywhere else and the colour is returned untouched.
            float4 _FR_HeightFog;
            float4 _FR_HeightFogColor;
            // FrontRoomsZoneReflection: the steady linear intensity of the world's default reflection (the window's top-up)
            float _FR_ZoneReflNominal;

            half3 FRPhoneHeightFog(half3 color, float3 positionWS)
            {
                UNITY_BRANCH
                if (_FR_HeightFog.x <= 0.0)
                    return color;
                float3 cam = _WorldSpaceCameraPos.xyz;
                float len = length(positionWS - cam);
                float k = _FR_HeightFog.z;
                float ya = max(cam.y - _FR_HeightFog.y, 0.0);
                float yb = max(positionWS.y - _FR_HeightFog.y, 0.0);
                float t = k * (yb - ya);
                float f = abs(t) > 1e-3 ? (1.0 - exp(-t)) / t : 1.0 - 0.5 * t;
                float tau = _FR_HeightFog.x * len * exp(-k * ya) * f;
                return lerp(color, (half3)_FR_HeightFogColor.rgb, (half)saturate(1.0 - exp(-tau)));
            }

            // The final colour's soft shoulder: untouched up to 0.8, then bent (slope 1 at the knee) towards 1, never
            // reaching it, so nothing on the screen crosses the post's Bloom threshold (1.05).
            half3 FRPhoneShoulder(half3 c)
            {
                const half knee = 0.8h;
                half3 over = max(c - knee, 0.0h);
                return min(c, knee) + (1.0h - knee) * (1.0h - exp(-over / (1.0h - knee)));
            }

            struct Attributes
            {
                float4 positionOS : POSITION;
                float3 normalOS : NORMAL;
                float2 uv : TEXCOORD0;
                UNITY_VERTEX_INPUT_INSTANCE_ID
            };

            struct Varyings
            {
                float4 positionCS : SV_POSITION;
                float3 positionWS : TEXCOORD0;
                float3 normalWS : TEXCOORD1;
                float2 uv : TEXCOORD2;
                half4 fogAndVertexLight : TEXCOORD3;
                UNITY_VERTEX_INPUT_INSTANCE_ID
                UNITY_VERTEX_OUTPUT_STEREO
            };

            Varyings Vert(Attributes input)
            {
                Varyings o = (Varyings)0;
                UNITY_SETUP_INSTANCE_ID(input);
                UNITY_TRANSFER_INSTANCE_ID(input, o);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                VertexPositionInputs vp = GetVertexPositionInputs(input.positionOS.xyz);
                o.positionCS = vp.positionCS;
                o.positionWS = vp.positionWS;
                o.normalWS = TransformObjectToWorldNormal(input.normalOS);
                o.uv = input.uv;
                half3 vertexLight = half3(0, 0, 0);
            #if defined(_ADDITIONAL_LIGHTS_VERTEX)
                vertexLight = VertexLighting(vp.positionWS, o.normalWS);
            #endif
                o.fogAndVertexLight = half4(ComputeFogFactor(vp.positionCS.z), vertexLight);
                return o;
            }

            // One axis of the dot's profile, band-limited: 1 on the dot, dipping in the gap, mean (1 - gap). The k-th
            // harmonic of the pulse train fades in from 2k to 4k screen px per dot; amp scales all harmonics (reduce).
            half FRDotProfile(float x, half gap, float pxPerDot, half amp)
            {
                float ph = 6.2831853 * (frac(x) - 0.5);   // 0 at the dot's centre
                half duty = 1.0h - gap;
                half m = duty;
                [unroll]
                for (int k = 1; k <= 3; k++)
                {
                    half a = 2.0h * sin(3.14159265h * (half)k * duty) / (3.14159265h * (half)k);
                    half fade = (half)saturate((pxPerDot - 2.0 * k) / (2.0 * k));
                    m += amp * a * fade * (half)cos((float)k * ph);
                }
                return saturate(m);
            }

            float FRPhoneHash(float2 p)
            {
                p = frac(p * float2(443.897, 441.423));
                p += dot(p, p.yx + 19.19);
                return frac((p.x + p.y) * p.x);
            }

            float FRPhoneNoise(float2 p)
            {
                float2 i = floor(p);
                float2 f = frac(p);
                float2 u = f * f * (3.0 - 2.0 * f);
                float a = FRPhoneHash(i);
                float b = FRPhoneHash(i + float2(1, 0));
                float c = FRPhoneHash(i + float2(0, 1));
                float d = FRPhoneHash(i + float2(1, 1));
                return lerp(lerp(a, b, u.x), lerp(c, d, u.x), u.y);
            }

            // The LEDs' light in the guide: three lobes from LEDs 1.5 mm under the window's lower edge, a slow falloff
            // to the top, a little lost into the frame near the other edges. Mean about 1, peaks about 1 (no boost).
            half FRBacklightShape(float2 mm)
            {
                float w = _WindowMM.x, h = _WindowMM.y;
                float lobes = 0.0;
                [unroll]
                for (int k = 0; k < 3; k++)
                {
                    float2 d = mm - float2(w * (0.2 + 0.3 * k), -1.5);
                    lobes += exp(-dot(d, d) / (2.0 * 4.5 * 4.5));
                }
                float fall = 1.0 - _EdgeFalloff * saturate(mm.y / h);
                float edge = min(min(mm.x, w - mm.x), h - mm.y);
                float frame = 1.0 - 0.06 * (1.0 - smoothstep(0.0, 2.5, edge));
                return (half)((1.0 + _EdgeLobes * lobes) * fall * frame / (1.0 + 0.5 * _EdgeLobes));
            }

            void Frag(Varyings input, out half4 outColor : SV_Target0
            #ifdef _WRITE_RENDERING_LAYERS
                , out float4 outRenderingLayers : SV_Target1
            #endif
            )
            {
                UNITY_SETUP_INSTANCE_ID(input);
                UNITY_SETUP_STEREO_EYE_INDEX_POST_VERTEX(input);

                float2 uv = input.uv;
                float3 positionWS = input.positionWS;
                float3 nGeo = normalize(input.normalWS);
                float3 viewWS = GetWorldSpaceNormalizeViewDir(positionWS);

                // The panel's frame from the screen derivatives (the window is flat): +u and +v on its surface.
                float3 dp1 = ddx(positionWS);
                float3 dp2 = ddy(positionWS);
                float2 duv1 = ddx(uv);
                float2 duv2 = ddy(uv);
                float3 dp2perp = cross(dp2, nGeo);
                float3 dp1perp = cross(nGeo, dp1);
                float3 gu = dp2perp * duv1.x + dp1perp * duv2.x;
                float3 gv = dp2perp * duv1.y + dp1perp * duv2.y;
                float3 tU = gu * rsqrt(max(dot(gu, gu), 1e-20));
                float3 tV = gv * rsqrt(max(dot(gv, gv), 1e-20));

                // Dot space: p in dots from the active area's lower-left corner; ppd = screen px per dot, per axis.
                float2 aMin = _ActiveRect.xy;
                float2 aSize = max(_ActiveRect.zw - _ActiveRect.xy, 1e-4);
                float2 p = (uv - aMin) / aSize * _Dots.xy;
                float2 fw = max(fwidth(p), 1e-5);
                float2 ppd = 1.0 / fw;
                float2 mm = uv * _WindowMM.xy;
                float2 mmPx = max(fwidth(mm), 1e-6);
                float2 mmPerDot = aSize * _WindowMM.xy * _Dots.zw;

                // Inside the active area, its edge box-filtered over one pixel.
                float2 inside2 = saturate(min(p, _Dots.xy - p) * ppd + 0.5);
                half inside = (half)(inside2.x * inside2.y);

                // The picture. Mode 0: each dot one flat value, the edges between dots box-filtered over the pixel
                // footprint (bilinear at a remapped coordinate). Mode 1: an image under the grid, trilinear.
                float2 s = p - 0.5;
                float2 t = saturate((frac(s) - 0.5) * ppd + 0.5);
                float2 uvDots = (floor(s) + 0.5 + t) * _Dots.zw;
                half inkDots = SAMPLE_TEXTURE2D_LOD(_ContentTex, sampler_LinearClamp, uvDots, 0).r;
                float2 uvImage = p * _Dots.zw;
                half inkImage = SAMPLE_TEXTURE2D_GRAD(_ContentTex, sampler_LinearClamp, uvImage, ddx(uvImage), ddy(uvImage)).r;
                half ink = (_ContentMode < 0.5h ? inkDots : inkImage) * inside * _Drive;

                // The view's slant through the panel, and the ambient light's main direction (the probe's L1 term).
                float3 vT = float3(dot(viewWS, tU), dot(viewWS, tV), max(dot(viewWS, nGeo), 0.08));
                float3 shL = unity_SHAr.xyz * 0.30 + unity_SHAg.xyz * 0.59 + unity_SHAb.xyz * 0.11;
                float shLen = length(shL);
                float3 lWS = shLen > 1e-4 ? shL / shLen : nGeo;
                float3 lT = float3(dot(lWS, tU), dot(lWS, tV), max(dot(lWS, nGeo), 0.25));

                // Off axis an STN panel loses contrast (the docked phone seen from the side); held, it is face-on.
                ink *= (half)lerp(0.7, 1.0, saturate(vT.z * 1.25));

                // The dot grid: each dot a square of (1 - gap) of the pitch; ink covers the dot, never the gap.
                half amp = 1.0h - 0.5h * _Reduce;
                half gx = FRDotProfile(p.x, _GapFrac, ppd.x, amp);
                half gy = FRDotProfile(p.y, _GapFrac, ppd.y, amp);
                half dotMask = gx * gy;
                half duty2 = (1.0h - _GapFrac) * (1.0h - _GapFrac);
                half inkCov = ink * dotMask;
                // the unlit electrodes: dots a little darker than the gaps, mean 1
                half tGrid = 1.0h - _GridFaint * (dotMask - duty2) / max(1.0h - duty2, 0.05h) * inside;

                // The ink's shadow on the reflector, one glass thickness below: seen at p through the clear panel is the
                // reflector at p - (view slant) * depth, lit through the ink at that point + (light slant) * depth.
                float2 offMM = (-vT.xy / vT.z + lT.xy / lT.z) * (_WindowMM.w / 1.5);
                float2 offDots = clamp(offMM / max(mmPerDot, 1e-4), -1.5, 1.5);
                half shadowInk = SAMPLE_TEXTURE2D_LOD(_ContentTex, sampler_LinearClamp, (p + offDots) * _Dots.zw, 0).r;
                float2 insideS2 = saturate(min(p + offDots, _Dots.xy - p - offDots) * ppd + 0.5);
                shadowInk *= (half)(insideS2.x * insideS2.y) * _Drive;

                // The reflector's paper-like grain (+-3.9 %, R1), 0.22 mm cells, fading in from 2 to 4 px per cell.
                float ppg = 0.22 / max(mmPx.x, mmPx.y);
                half grain = 1.0h + _Grain * (half)saturate((ppg - 2.0) * 0.5) * (half)(2.0 * FRPhoneNoise(mm / 0.22) - 1.0);

                // The bezel's lip over the window's edge (the window sits _WindowMM.z below the face).
                float edgeD = min(min(mm.x, _WindowMM.x - mm.x), min(mm.y, _WindowMM.y - mm.y));
                half recess = (half)lerp(0.55, 1.0, smoothstep(0.0, _WindowMM.z * 1.6, edgeD));

                half3 albedo = lerp(_BgAlbedo.rgb, _InkAlbedo.rgb, inkCov) * (tGrid * grain * recess);
                albedo *= 1.0h - _ShadowStrength * shadowInk * (1.0h - inkCov);

                half trans = (1.0h - inkCov * (1.0h - _InkTransmit)) * tGrid;
                half3 emission = min(_BacklightColor.rgb, 1.0h) * (_Backlight * FRBacklightShape(mm) * trans);

                // The window: clear acrylic with soft smudges (static: they belong to this phone, never animate).
                float sm = FRPhoneNoise(mm / 7.0) * 0.65 + FRPhoneNoise(mm / 2.3 + 17.0) * 0.35;
                half smudge = (half)smoothstep(0.5, 0.85, sm) * _Smudge;

                InputData inputData = (InputData)0;
                inputData.positionWS = positionWS;
                inputData.positionCS = input.positionCS;
                inputData.normalWS = nGeo;
                inputData.viewDirectionWS = viewWS;
            #if defined(MAIN_LIGHT_CALCULATE_SHADOWS)
                inputData.shadowCoord = TransformWorldToShadowCoord(positionWS);
            #else
                inputData.shadowCoord = float4(0, 0, 0, 0);
            #endif
                inputData.fogCoord = InitializeInputDataFog(float4(positionWS, 1.0), input.fogAndVertexLight.x);
                inputData.vertexLighting = input.fogAndVertexLight.yzw;
                inputData.bakedGI = SampleSH(nGeo);
                inputData.normalizedScreenSpaceUV = GetNormalizedScreenSpaceUV(input.positionCS);
                inputData.shadowMask = half4(1, 1, 1, 1);

                SurfaceData surf = (SurfaceData)0;
                surf.albedo = albedo;
                surf.metallic = 0.0h;
                surf.specular = half3(0, 0, 0);
                surf.smoothness = _PolarizerSmooth;
                surf.normalTS = half3(0, 0, 1);
                surf.occlusion = recess;
                surf.emission = emission;
                surf.alpha = 1.0h;

            #if defined(LOD_FADE_CROSSFADE)
                LODFadeCrossFade(input.positionCS);
            #endif

                half4 color = UniversalFragmentPBR(inputData, surf);

                // The window (see the header): what URP's clear coat does for the probes, and only that. The panel's
                // light loses the window's Fresnel share; the room's reflection is added, hazier where a smudge sits
                // and shaded by the bezel's lip near the edge, as the clear coat's GI term is by occlusion.
                half coatMask = _Coat * (1.0h - _Reduce);
                half coatSmooth = saturate(_CoatSmooth - 0.25h * smudge);
                half coatPR = PerceptualSmoothnessToPerceptualRoughness(coatSmooth);
                half coatR = max(PerceptualRoughnessToRoughness(coatPR), HALF_MIN_SQRT);
                half fresnelTerm = Pow4(1.0h - saturate(dot(nGeo, viewWS)));
                half coatF = kDielectricSpec.x + kDielectricSpec.a * fresnelTerm;
                half3 room = GlossyEnvironmentReflection(reflect(-viewWS, nGeo), positionWS, coatPR, 1.0h,
                    inputData.normalizedScreenSpaceUV);
                half coatBrdf = lerp(kDielectricSpec.x, saturate(coatSmooth + kDielectricSpec.x), fresnelTerm) /
                    (coatR * coatR + 1.0h);
                // The world's default reflection is held at or under half the captured light
                // (FrontRoomsZoneReflection.MaxLinear); like every glass in the game (FrontRooms/Glass _ReflectionMin 1, the
                // tube's glass) the window takes the full captured light, which is physical: the cubes were captured under
                // the game's own lamps. The steady intensity, so the window still dips with the world; RGBM cubes as they are.
                half nominal = _FR_ZoneReflNominal > 0.0 ? (half)_FR_ZoneReflNominal : _GlossyEnvironmentCubeMap_HDR.x;
                half topUp = _GlossyEnvironmentCubeMap_HDR.w < 0.5h ? max(1.0h / max(nominal, 1e-3h), 1.0h) : 1.0h;
                color.rgb = color.rgb * (1.0h - coatF * coatMask) + room * (coatBrdf * coatMask * recess * topUp);

                color.rgb = MixFog(color.rgb, inputData.fogCoord);
                color.rgb = FRPhoneHeightFog(color.rgb, positionWS);
                color.rgb = FRPhoneShoulder(color.rgb);
                color.a = 1.0h;
                outColor = color;
            #ifdef _WRITE_RENDERING_LAYERS
                outRenderingLayers = EncodeMeshRenderingLayer();
            #endif
            }
            ENDHLSL
        }

        Pass
        {
            Name "DepthOnly"
            Tags { "LightMode" = "DepthOnly" }
            ZWrite On
            ColorMask R
            Cull Back

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex DepthVert
            #pragma fragment DepthFrag
            #pragma multi_compile_instancing

            struct DAttributes { float4 positionOS : POSITION; UNITY_VERTEX_INPUT_INSTANCE_ID };
            struct DVaryings { float4 positionCS : SV_POSITION; UNITY_VERTEX_OUTPUT_STEREO };

            DVaryings DepthVert(DAttributes input)
            {
                DVaryings o = (DVaryings)0;
                UNITY_SETUP_INSTANCE_ID(input);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                o.positionCS = TransformObjectToHClip(input.positionOS.xyz);
                return o;
            }

            half DepthFrag(DVaryings input) : SV_Target
            {
                return (half)input.positionCS.z;
            }
            ENDHLSL
        }

        Pass
        {
            Name "DepthNormalsOnly"
            Tags { "LightMode" = "DepthNormalsOnly" }
            ZWrite On
            Cull Back

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex NVert
            #pragma fragment NFrag
            #pragma multi_compile_fragment _ _GBUFFER_NORMALS_OCT
            #pragma multi_compile_instancing

            struct NAttributes { float4 positionOS : POSITION; float3 normalOS : NORMAL; UNITY_VERTEX_INPUT_INSTANCE_ID };
            struct NVaryings { float4 positionCS : SV_POSITION; float3 normalWS : TEXCOORD0; UNITY_VERTEX_OUTPUT_STEREO };

            NVaryings NVert(NAttributes input)
            {
                NVaryings o = (NVaryings)0;
                UNITY_SETUP_INSTANCE_ID(input);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                o.positionCS = TransformObjectToHClip(input.positionOS.xyz);
                o.normalWS = TransformObjectToWorldNormal(input.normalOS);
                return o;
            }

            half4 NFrag(NVaryings input) : SV_Target
            {
            #if defined(_GBUFFER_NORMALS_OCT)
                float3 n = normalize(input.normalWS);
                float2 oct = PackNormalOctQuadEncode(n);
                half3 packed = (half3)PackFloat2To888(saturate(oct * 0.5 + 0.5));
                return half4(packed, 0.0h);
            #else
                return half4(NormalizeNormalPerPixel(input.normalWS), 0.0h);
            #endif
            }
            ENDHLSL
        }
    }
    Fallback Off
}
