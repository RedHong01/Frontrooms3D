// FrontRooms/TrofferLensDepth, v2c (lamp_square, 2026-12-19; Red 16:1x in the lamp_square chat: make the lens shader, the tubes
// must read in depth; v2 answered the 17:2x review, review/v2/review_wf_9fb9b057_findings.txt; v2b answers the two v2 reviews,
// review/v2/reviews_v2.txt: the far fade at 16 / 32 mm (D2), the D8 gain over the slide and the visible plate, the limits in D7;
// v2c the owner review: the slide fitted to the whole fixture rendered through its real prisms, the reads kept in the cavity (D9),
// so the picture holds at every angle and every resolution).
// The desktop L11 lens renderer draws its one mesh with two materials (Troffer_L11.prefab's Lens child, read by
// FrontRoomsTrofferKit.LoadDesktop): first Troffer_L11_Lens.mat (FrontRooms/Surface: the lit plate plus its flat emission,
// _EmissionMap = Troffer_L11_Lens_E.png; the material the phone tier and every other reader such as GlassRT keep, unchanged),
// then Troffer_L11_LensDepth.mat (this shader). This one swaps the lens plate's light: it takes away the Surface pass's flat plate
// light (the same _EmissionMap texel, times the same drive) and adds the light of the fixture behind the plate read at its real
// depths (FrontRoomsTrofferLensDepth.hlsl): the two U-bent lamps, their caps, holders, wires and clips and the ballast cover in
// the mid layer 61.25 mm behind the plate, the pan top and its walls 91.45 mm behind, so the tube images slide against the frame
// and the cavity as the player walks. Everything else stays the Surface pass's: the plate's lit and off look and its prism
// highlights, the lit return walls, shadows, the lamp's look in glass (GlassRT reads slot 0).
// D1 LOD 0: the layer texture is the interior already blurred by the prism scatter (26 mm at the mid depth, 38.8 mm at the back;
//    2.34 mm texels), so both layers are read at LOD 0 (its importer: no mips, bilinear, clamp) and the level curve always sees
//    true composites (run after mip averaging, it made far lenses 15-40 % darker).
// D2 Far fade: one weight w = 1 - smoothstep(_LensFarMM.x, _LensFarMM.y, fw), fw the pixel's footprint in mm of plate (the longer of
//    ddx and ddy of the unclamped plate mm, taken first, in uniform control flow; both passes take it from the same interpolants,
//    so w is the same in both). Where w > 0 LensFlatOut takes the whole flat light away and ForwardLit adds lerp(flat, depth, w)
//    (v2c; v2b scaled both passes by w, which on a target without HDR, whose flat light had clipped at 1 first, took more away
//    than was there: a lamp dimmed to .9 of itself while the fade passed over it). From 16 to 32 mm per pixel (v2b; v2 had 32 / 64)
//    the depth light gives way to slot 0's flat map (mipped, filtered): at 1080p, vertical FOV 76, the eye 1.28 m under the
//    ceiling, about 3.75 to 5.3 m away (camera level; 3.5 to 5.15 m with the lamp at the screen centre), and it hides the LOD-0
//    read's crawl across the tubes where a pixel covers more than the tubes' blur (the level curve narrows the brightest tube;
//    the v2 review's crawl times w across the tubes: 2.1 % rms with 16 / 32, 11.6 % with 32 / 64). The window is per pixel, so it
//    moves out with the screen's rows (1440p about 4.3 to 6.1 m, 2160p 5.3 to 7.5 m, a 5K desktop's 2880 about 6 to 8.5 m); since
//    the slide levels off and the reads stay in the cavity (D9) the depth picture holds out there as it does near. At w = 0 the
//    swap adds and removes nothing: slot 0 alone.
// D3 Parity by construction: the flat map's lens plate (Lens_E columns 0..791) is painted from this same model at zero offset
//    (sim_l11.py, the hlsl's CPU twin: level(composite) x marks, point sampled at the atlas texel centres, the layer texture read
//    as the GPU reads it), and the level curve is rank-matched to the painted 12:3x map (kit/tex/LampOpt_L11_Lens_E.png: the
//    painted plate's mean and p50 within 1 % of it, the rebuild's levels check; its p95 about 3 % low, D7). The flat light taken
//    away and the depth light added are then one picture straight up (equal at the flat map's texel centres up to its 8-bit
//    rounding, its hold at 1 and, on the GPU, its block compression: D7), so the far fade, the phone tier and the lamp in glass,
//    which show the flat map, show what the depth light shows straight up; walking by, only the parallax tells them apart.
// D4 The plate's own marks are filtered over fw: the prism lattice fades to its cell mean, the tray lip and the clips take the
//    share of the footprint they cover (FRLensPlateMarks; sim_l11.marks gives the same numbers).
// D5 Fog per pixel, as Surface takes it: fogCoord = InitializeInputDataFog(positionWS, the vertex factor) (view depth, the same in
//    every projection, so an oblique planar-water camera fogs both slots alike); both MixFog calls use it. Height fog as before.
// D6 Self test (_LensSelfTest, the clone harness's): 1 ForwardLit adds the flat _EmissionMap sample back (the swap must cancel to
//    slot 0 alone: what is left is the passes' rounding); 2 ForwardLit adds 0 (with the real drive the lens must then equal slot
//    0 drawn with its _EmissionColor black: true only while LensFlatOut removes exactly Surface's own emission). Both keep
//    onPlate, so every eye nearer than the far fade's end sees the whole swap.
// The drive reaches this pass as it reaches the Surface one: a renderer's property block (_EmissionColor, _FR_LampDip) applies
// to every material slot, so flicker, stutter, dead lamps, zone tints, overrides and Tied all move both together; the lens
// dip is Surface's (FRLampDip with the global _FR_LampDipK); the handheld user value is read the same way (FrontRoomsUserValue
// .hlsl), though the phone tier never draws this material.
// Two passes, both with sources >= 0 so they hold on an HDR target and on an LDR one alike (FrontRooms3DGame can turn a
// camera's HDR off): "LensFlatOut" (LightMode SRPDefaultUnlit, BlendOp RevSub) takes the flat plate light away, "ForwardLit"
// (UniversalForward, Add) adds the depth light; URP's opaque pass draws both tags. No depth write, depth test LEqual against
// the Surface pass with one depth unit toward the eye and no slope term (the same mesh, drawn first: Geometry before Geometry+1;
// a slope-scaled offset could carry the pass over the door frame at grazing views).
// D8 View gain: as the layers slide, the part of the plate a player sees past the door frame (the frame, 20.5 mm below the plate,
//    hides a strip at the near edge) holds a little more or less of the tubes, so the depth light's mean there strays from the flat
//    map's, down to .8 of it (v2c; v2b's slab slide to .2). FragDepth multiplies the depth light by a gain read from
//    Troffer_L11_LensGain (sim_l11.py gain; FRLensGain here, sim_l11.gain_lookup its CPU twin): _LensGainTable.x a side (61)
//    texel centres over the slide s (FRLensSlide: what the layer reads depend on, linear in their shift) at -_LensGainTable.y ..
//    _LensGainTable.y (-2.25 .. 2.25) per axis, each the straight-up mean over the mean seen at s, both over the visible part of the
//    plate; 16 bits of gain / _LensGainTable.z (4) over R (the high byte) and G (the low byte), so bilinear filtering stays
//    exact; s = 0 reads 1. The visible plate thus keeps the flat map's mean at every angle, as slot 0's flat emission does, while
//    its picture still slides: sim_l11.py walk (an eye 1.28 m under the plate, 1080p, FOV 76, walking 0.5-8 m away toward the
//    bends, the sockets and across, the far fade applied) holds lens / flat within 1 +- .05 (2026-12-19: 1.000-1.004). The view is
//    taken in float (GetWorldSpaceViewDir), so the slide the gain is read at is the one the sim's table is made for. Self tests 1,
//    2 skip it.
// D9 The slide (v2c, the owner review; FRLensSlide): v2b slid a layer h behind the plate by h tan, as if the lens were a flat slab; the
//    whole fixture rendered through its real cone prisms from 11 oblique eyes (Tools/lookdev/troffer/build_square_full.py views
//    obl_*, depth/fit_oblique.py) shows less, the flatter the view: h sin / sqrt(1.2 - sin^2), .84 h at 45 degrees,
//    1.5 h at 66, at most 2.24 h edge-on, and toward the socket end three quarters of it. A read past the cavity's end stays at
//    FR_LENS_LO / _HI, where the pan's end walls are lit. v2b's slide put a dark band, a 35th of the tubes' light, along the
//    plate's far edge, 10 % of it at 45 degrees and half of it at 5 m on a 5K desktop.
// Known limits (D7). The swap cancels the flat light only while slot 0 keeps _TileSize 1, an identity _BaseMap_ST and no
// _FR_LAMP_FIELD, both materials share _EmissionMap, and FRLampDip / FRHeightFogKeep here stay copies of Surface's (self test 2
// fails otherwise). On the R11G11B10 HDR target slot 0's stored lit + flat keeps half a step of rounding (1/64 R, G and 1/32 B at
// 2-4 linear) that the take-away cannot remove: where a dim depth image lies under a bright flat stripe at 30-60 degrees its p99
// relative error is 2.5-4.8 % R, G and 5-10 % B (the 17:2x review's simulation; accepted; on the HDR target self test 2's
// residual is this rounding; a 64-bit colour buffer would remove it at a global cost, a decision for the settings line). With a
// camera's HDR off (the HDR RENDER setting, the back feed) a flat light above 1 clips before it is taken away, so such a plate
// shows the depth light (in the far fade its blend with the flat map) alone, clipped: it loses at most the lit term. The ballast cover's underside is 44.25 mm behind the plate
// but sits in the 61.25 mm mid layer: its band slides about 38 % too far (14 mm at 45 degrees, hard to see under the 26 mm scatter). One
// slide stands for the spread the prisms' cones give an oblique ray, so the tubes stay crisper than through the real lens, whose
// contrast halves by 45 degrees (kept: the flat map it fades to, and the long lamp L03, keep theirs). The lamp's off look (slot 0's albedo) stays flat: only the plate's light has depth. Glass reflections show slot 0's flat map, which
// D3 makes the straight-up picture. Surface's debug views show it wrong.
// D8's gain evens the visible plate's mean over the plate's area seen from one view, not over the screen: the camera gives the
// plate's near part more pixels per mm2 than its far part (about 1.3-1.4 x at 4-5 m), each pixel has its own slide and, in the
// fade window, its own w, and the slid picture is uneven (its tubes move toward the near edge), so the lamp's screen mean still
// strays a little from the flat map's (the v2 review's camera-weighting finding; per pixel, the camera level, at 1080 and at 2880
// rows alike .94-1.04, v2b .93-1.10), and the gain lifts the slid tube images with the rest: their brightest pixels reach up to
// about 1.2 x the flat map's p99 (v2b 1.85). Accepted.
// D3's levels: the painted plate's p95 sits about 3 % under the approved map's (the 12 evenly spaced knots cannot follow the
// approved tube cores' plateau at composite .92-.96; the mean and p50 match within 1 %); where the model exceeds 1 (0.27 % of
// the plate texels, the bends' end, up to 1.025) the 8-bit flat map holds 1; and the GPU reads the flat map block-compressed
// (BC7 on desktop): the take-away removes the same compressed texel slot 0 adds, so the swap still cancels, and only the far
// fade's blend sees the compression (about 1/255). Accepted.
// Fog: URP's MixFog and FrontRooms' FRHeightFog are both affine in the colour (lerps toward a fog colour), and Surface adds its
// emission after the lighting and before both, so light swapped on the plate reaches the eye times their transmittance alone;
// this pass multiplies by exactly that, with Surface's own fog coordinate (D5). No shadow caster, depth, depth-normals or meta
// pass: slot 0 has them. ASCII only.
Shader "FrontRooms/TrofferLensDepth"
{
    Properties
    {
        [NoScaleOffset] _LensGainMap ("D8 view gain (N x N over the slide at -range .. range; R high, G low byte of gain / scale; linear)", 2D) = "black" {}
        [NoScaleOffset] _LensDepthMap ("Interior layers (R mid light, G mid cover, B back light: sRGB; A back colour: linear; read at LOD 0)", 2D) = "black" {}
        [NoScaleOffset] _EmissionMap ("The Surface pass's emission map (the same texture as slot 0)", 2D) = "black" {}
        [HDR] _EmissionColor ("Lamp drive (as slot 0's; the renderer's property block sets it per lamp)", Color) = (1.8, 1.7181818, 1.4727273, 1)
        [HideInInspector] _FR_LampDip ("Lamp lens dip (the map's per-lens block; 1 = none)", Float) = 1
        _LensRegionUV ("Lens plate in the mesh UVs (u0, v0, du, dv)", Vector) = (0.000488, 0.000488, 0.772461, 0.999023)
        _LensPlateMM ("Plate width, length, layer texture span (mm)", Vector) = (510, 524, 600, 0)
        _LensLayerMM ("Mid depth, back depth, tray lip (mm), mid colour", Vector) = (61.25, 91.45, 2.5, 0.745)
        _LensCurve0 ("Level curve knots 0-3", Vector) = (0, 0.1, 0.2, 0.3)
        _LensCurve1 ("Level curve knots 4-7", Vector) = (0.4, 0.5, 0.6, 0.7)
        _LensCurve2 ("Level curve knots 8-11", Vector) = (0.8, 0.9, 1, 1)
        _LensFarMM ("Far fade: mm of plate per pixel where the depth light starts (x) and finishes (y) giving way to slot 0's flat map", Vector) = (16, 32, 0, 0)
        _LensGainTable ("D8 gain table: texels a side N, slide range (texel centres at -range .. range), gain scale, 0", Vector) = (61, 2.25, 4, 0)
        _LensDepthOn ("Depth (1), or the straight-up picture everywhere (0), for A/B renders", Range(0, 1)) = 1
        [HideInInspector] _LensSelfTest ("Self test: 1 adds the flat light back (the lens must look as slot 0 alone), 2 adds nothing (as slot 0 with its emission black)", Float) = 0
    }

    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" "Queue" = "Geometry+1" "IgnoreProjector" = "True" }
        LOD 300

        HLSLINCLUDE
        #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
        #include "Assets/Resources/Rendering/FrontRoomsUserValue.hlsl"

        CBUFFER_START(UnityPerMaterial)
            half4 _EmissionColor;
            half _FR_LampDip;
            float4 _LensRegionUV;
            float4 _LensPlateMM;
            float4 _LensLayerMM;
            float4 _LensCurve0;
            float4 _LensCurve1;
            float4 _LensCurve2;
            float4 _LensFarMM;
            float4 _LensGainTable;
            half _LensDepthOn;
            half _LensSelfTest;
        CBUFFER_END

        TEXTURE2D(_EmissionMap);
        SAMPLER(sampler_EmissionMap);
        TEXTURE2D(_LensGainMap);
        SAMPLER(sampler_LensGainMap);

        // D8: the depth light's mean-keeping gain at this slide (FRLensSlide; sim_l11.gain_lookup is the CPU twin): n =
        // _LensGainTable.x texels a side with their centres at s = -_LensGainTable.y .. _LensGainTable.y per axis, the 16-bit
        // value (gain / _LensGainTable.z) split over R (high byte) and G (low byte) so bilinear filtering stays exact, read in
        // float at LOD 0 (no derivatives); no table (black) or no table size: 1
        float FRLensGain(float2 slide)
        {
            float n = _LensGainTable.x;
            float2 guv = 0.5 + slide / _LensGainTable.y * ((n - 1.0) / (2.0 * n));
            float4 t = SAMPLE_TEXTURE2D_LOD(_LensGainMap, sampler_LensGainMap, guv, 0);
            float g = (t.r * 65280.0 + t.g * 255.0) * (_LensGainTable.z / 65535.0);
            return (n >= 2.0 && _LensGainTable.y > 0.0 && g > 0.01) ? g : 1.0;
        }

        #include "Assets/Resources/Rendering/FrontRoomsTrofferLensDepth.hlsl"

        // the lens drive exactly as FrontRooms/Surface reads it (FR_EMISSION_COLOR, FR_LAMP_DIP, FRLampDip)
    #if FR_HANDHELD
        half FRLampDipValue()
        {
            float factor;
            half dip;
            return FRUVLens(factor, dip) ? dip : _FR_LampDip;
        }
        #define FR_LAMP_DIP FRLampDipValue()
        #define FR_EMISSION_COLOR FRUVLensColor(_EmissionColor.rgb)
    #else
        #define FR_LAMP_DIP _FR_LampDip
        #define FR_EMISSION_COLOR _EmissionColor.rgb
    #endif
        half _FR_LampDipK;
        #define FR_LAMP_DIP_K 1.0h

        half FRLampDip()
        {
            half k = _FR_LampDipK > 0.0h ? _FR_LampDipK : FR_LAMP_DIP_K;
            return FR_LAMP_DIP < 1.0h ? (half)pow(max(FR_LAMP_DIP, 0.0001h), k) : 1.0h;
        }

        // FrontRooms' height fog (FrontRoomsSurface.shader FRHeightFog, the same globals): here only what it lets through
        float4 _FR_HeightFog;

        half FRHeightFogKeep(float3 positionWS)
        {
            half keep = 1.0h;
            UNITY_BRANCH
            if (_FR_HeightFog.x > 0.0)
            {
                float3 cam = _WorldSpaceCameraPos.xyz;
                float len = length(positionWS - cam);
                float k = _FR_HeightFog.z;
                float ya = max(cam.y - _FR_HeightFog.y, 0.0);
                float yb = max(positionWS.y - _FR_HeightFog.y, 0.0);
                float t = k * (yb - ya);
                float f = abs(t) > 1e-3 ? (1.0 - exp(-t)) / t : 1.0 - 0.5 * t;
                float tau = _FR_HeightFog.x * len * exp(-k * ya) * f;
                keep = (half)(1.0 - saturate(1.0 - exp(-tau)));
            }
            return keep;
        }

        struct Attributes
        {
            float4 positionOS : POSITION;
            float3 normalOS : NORMAL;
            float4 tangentOS : TANGENT;
            float2 uv : TEXCOORD0;
            UNITY_VERTEX_INPUT_INSTANCE_ID
        };

        struct Varyings
        {
            float4 positionCS : SV_POSITION;
            float2 uv : TEXCOORD0;
            float3 positionWS : TEXCOORD1;
            float3 normalWS : TEXCOORD2;
            float3 tangentWS : TEXCOORD3;
            float3 bitangentWS : TEXCOORD4;
            half fogFactor : TEXCOORD5;        // the vertex fog factor: only InitializeInputDataFog's fallback argument (D5)
            UNITY_VERTEX_INPUT_INSTANCE_ID
            UNITY_VERTEX_OUTPUT_STEREO
        };

        Varyings Vert(Attributes input)
        {
            Varyings output = (Varyings)0;
            UNITY_SETUP_INSTANCE_ID(input);
            UNITY_TRANSFER_INSTANCE_ID(input, output);
            UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(output);
            VertexPositionInputs pos = GetVertexPositionInputs(input.positionOS.xyz);   // as Surface's Vert
            VertexNormalInputs nrm = GetVertexNormalInputs(input.normalOS, input.tangentOS);
            output.positionCS = pos.positionCS;
            output.positionWS = pos.positionWS;
            output.normalWS = nrm.normalWS;
            output.tangentWS = nrm.tangentWS;
            output.bitangentWS = nrm.bitangentWS;
            output.uv = input.uv;
            output.fogFactor = ComputeFogFactor(pos.positionCS.z);
            return output;
        }

        // The fragment's place on the lens plate, the same in both passes (the same Vert, raster state and uv): returns onPlate,
        // 1 on the lens plate (Surface's lens UV is the mesh UV: _FR_MESH_UV, _TileSize 1, _BaseMap_ST identity on the L11 lens
        // material) where the far fade leaves the depth light any weight, and 0 past the fade and on the return walls (their own
        // atlas strips, left to the Surface pass; told by their normal too: they stand sideways while the plate looks down, and a
        // wall's edge pixel far off shades with a uv run over onto the plate's region); p the plate mm clamped to the plate
        // (x across, y along the legs: for reading); fw the pixel's footprint, mm of plate per pixel, from the unclamped plate mm
        // pu; w the far fade (D2). The derivatives come first, before any branch; a mask, not an early return, so every texture read
        // keeps its derivatives across the quad (Surface's FXC X4000 note).
        half FRLensPlate(float2 uv, float3 normalWS, out float2 p, out float fw, out half w)
        {
            float2 a = (uv - _LensRegionUV.xy) / _LensRegionUV.zw;
            float2 pu = (a - 0.5) * _LensPlateMM.xy;
            fw = max(length(ddx(pu)), length(ddy(pu)));
            w = (half)(1.0 - smoothstep(_LensFarMM.x, _LensFarMM.y, fw));
            p = (saturate(a) - 0.5) * _LensPlateMM.xy;
            return (half)(all(a >= 0.0) && all(a <= 1.0) && w > 0.0h && normalWS.y < -0.5);
        }

        // what the plate's light becomes on its way to the eye: the drive, the lens dip, both fogs (each affine in the colour), the
        // fog coordinate taken as Surface takes it (D5)
        half3 FRLensToEye(half3 level, float3 positionWS, half fogCoord)
        {
            half3 light = level * FR_EMISSION_COLOR;
        #if !defined(SHADER_API_GLES3) && !defined(SHADER_API_WEBGPU)
            light *= FRLampDip();
        #endif
            light = MixFog(light, fogCoord) - MixFog(half3(0, 0, 0), fogCoord);
            return max(light * FRHeightFogKeep(positionWS), 0.0h);
        }
        ENDHLSL

        Pass
        {
            // 1. the Surface pass's flat plate light, taken away (dst - src)
            Name "LensFlatOut"
            Tags { "LightMode" = "SRPDefaultUnlit" }
            BlendOp RevSub
            Blend One One
            ZWrite Off
            ZTest LEqual
            Offset 0, -1
            Cull Back

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment FragFlatOut
            #include_with_pragmas "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Fog.hlsl"
            #pragma multi_compile_instancing

            half4 FragFlatOut(Varyings input) : SV_Target
            {
                UNITY_SETUP_INSTANCE_ID(input);
                UNITY_SETUP_STEREO_EYE_INDEX_POST_VERTEX(input);
                float2 p;
                float fw;
                half w;
                half onPlate = FRLensPlate(input.uv, input.normalWS, p, fw, w);
                half3 flat = SAMPLE_TEXTURE2D(_EmissionMap, sampler_EmissionMap, input.uv).rgb;
                half fogCoord = InitializeInputDataFog(float4(input.positionWS, 1.0), input.fogFactor);
                return half4(FRLensToEye(flat * onPlate, input.positionWS, fogCoord), 0);     // D2: the whole flat light
            }
            ENDHLSL
        }

        Pass
        {
            // 2. the light of the fixture behind the plate, at its depths, added
            Name "ForwardLit"
            Tags { "LightMode" = "UniversalForward" }
            BlendOp Add
            Blend One One
            ZWrite Off
            ZTest LEqual
            Offset 0, -1
            Cull Back

            HLSLPROGRAM
            #pragma target 3.5
            #pragma vertex Vert
            #pragma fragment FragDepth
            #include_with_pragmas "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Fog.hlsl"
            #pragma multi_compile_instancing

            half4 FragDepth(Varyings input) : SV_Target
            {
                UNITY_SETUP_INSTANCE_ID(input);
                UNITY_SETUP_STEREO_EYE_INDEX_POST_VERTEX(input);
                float2 p;
                float fw;
                half w;
                half onPlate = FRLensPlate(input.uv, input.normalWS, p, fw, w);
                // the flat texel as LensFlatOut reads it (uniform control flow): the far fade hands over to it, self test 1 adds it
                half3 flat = SAMPLE_TEXTURE2D(_EmissionMap, sampler_EmissionMap, input.uv).rgb;
                // the view in tangent space, toward the eye, in float (GetWorldSpaceNormalizeViewDir is half): the slide the layers
                // are read along and the D8 gain is read at
                float3 V = normalize(GetWorldSpaceViewDir(input.positionWS));
                float3 viewTS = float3(dot(V, normalize(input.tangentWS)), dot(V, normalize(input.bitangentWS)), dot(V, normalize(input.normalWS)));
                viewTS = lerp(float3(0, 0, 1), viewTS, (float)_LensDepthOn);
                float2 slide = FRLensSlide(viewTS);
                float2 inside = FRLensInterior(p, slide, _LensPlateMM, _LensLayerMM);
                float level = FRLensCurve(inside.x, _LensCurve0, _LensCurve1, _LensCurve2);
                float2 marks = FRLensPlateMarks(p, _LensPlateMM.xy, _LensLayerMM.z, fw);
                half3 add = (half3)(level * marks.x * FRLensGain(slide));   // D8: the visible plate keeps the flat map's mean
                add = lerp(flat, add, w);                                   // D2: the far fade
                // the harness's self tests (D6): 1 the flat light back (the swap must cancel to slot 0 alone), 2 nothing (the lens
                // must equal slot 0 with its emission black)
                add = _LensSelfTest > 0.5h ? flat : add;
                add = _LensSelfTest > 1.5h ? half3(0, 0, 0) : add;
                half fogCoord = InitializeInputDataFog(float4(input.positionWS, 1.0), input.fogFactor);
                return half4(FRLensToEye(add * onPlate, input.positionWS, fogCoord), 0);
            }
            ENDHLSL
        }
    }
    Fallback Off
}
