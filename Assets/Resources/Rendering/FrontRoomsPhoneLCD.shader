// FrontRooms phone LCD: the screen of the phone the player carries, the HALVERSON VISITOR
// (Frontrooms3D/Documentation/system_design/player_phone.md, section 1, A74). The shader is the game-visual line's; what
// the screen SHOWS is not: the screen's content comes from the interaction line's view, its look and graphics from the
// information-design line (Frontrooms3D/Documentation/research/info_type/PHONE_SCREEN_SPEC.md; Red's pick, A and B).
// Research and the look's reasons: Frontrooms3D/Documentation/research/player_phone/20_design.md.
//
// The panel: a dot matrix of 144 x 192 dots on a 42 x 56 mm active area in a 46 x 60 mm window, lit by an
// electroluminescent (EL) sheet behind it, in one of two looks (spec 2.1): A, dark dots on the blue-green glow, in a lit
// room; B, lit dots on black, when the room's lamps are off. Which one shows is FrontRoomsPhone.ScreenDark, the PHONE
// SCREEN setting resolved (AUTO follows the room's lamps, RoomDark, the dock room's while docked; LIGHT keeps A; DARK
// keeps B), through FrontRoomsPhoneBody's swap rules; the held panel only while the view's layer draws through
// FrontRooms/PhoneDots (FrontRoomsPhoneView.LooksAB), else it stays in A. The shared look and its maths (the spec's
// reference renderer) are FrontRoomsPhoneDots.hlsl, which FrontRooms/PhoneDots also includes. Driven from C#
// (FrontRoomsPhoneLcd):
//   _Backlight  0..1: the spec's backlight scaling (wake, the low warning), a lerp toward the look's unlit colour.
//   _Look       0 A .. 1 B (a crossfade only under REDUCE SCREEN EFFECTS; otherwise 0 or 1).
//   _Dead       1: nothing driven, no backlight. The window then shows the unlit panel (_UnlitAlbedo) in the room's light:
//               grey-green in a lit room, dark in a dark one.
//   _Driven     1: FrontRoomsPhoneLcd drives this panel (it sets 1 on its own material as it makes it, before the first
//               draw: the phone in hand and the docked phone, unchanged). 0, the default: no phone drives the panel (a
//               handset in the world with the kit's shared material, Prop_PhoneLCD: the last guard's phone lying on the
//               reception's counter until the take), so its backlight is off whatever _Backlight holds: the glass shows the
//               look's unlit colour (spec 2.1, A (20, 25, 24)) and the room's glare, as the held glass does before a wake.
//               The graphic line's finding of 2026-12-09: on the counter the shared material's lit field glowed a flat
//               cyan-green at every distance (nothing drives it there, so _Backlight stayed 1), where the tutorial line's
//               RT3 reads the handset by its silhouette, its glass dark until the take, and the phone's cold boot at the
//               first raise powers up from that dark glass (spec 6.8).
//   _ContentMode 0: the field only. The held phone with the interaction line's layer: FrontRooms/PhoneDots draws the dots
//               at native resolution over this panel, which draws the same field, backlight and vignette under them.
//               1: the field and the matrix's off-dot tint, at the panel's own resolution, while the view's layer does
//               not draw through FrontRooms/PhoneDots (LooksAB false: the view's fallback, whose look-A copy is clear
//               but for its ink, so this panel shows between).
//               2: the whole screen from _ContentTex (a mask: 0 off .. 1 on, one texel per dot or half-dot) and
//               _StripTex (R lit, G ghost): the docked phone in the world, and lookdev.
//               3: mode 2 as the layer draws it, for the held phone while its glass turns away and the view's layer is
//               hidden (A78, the set-aside and the return; 20_design D15; its spec,
//               W/structures_assets/kits/player_phone/research/aside/spec.md, 1.7): so the last frame
//               of 3D dots and the layer's first, at the raise's end, show the same picture, it takes FrontRooms/
//               PhoneDots' own dot gap (stepped at the dot's size rounded to 1/256 px, blended into the smooth rule
//               by _RaisedTurn as the glass turns, where a stepped gap would band across it), its grain (one value per
//               output pixel of the glass), its strip filter (a 4 x 4 box of taps, VL522) and its glare (the window's
//               reflection and the sheen held back by the share of the panel the layer would keep). The dock's mode 2
//               is unchanged. What the shader cannot match is the post (bloom, grain, aberration) and the resolution,
//               which the layer, drawn after post at native resolution, does not get. Mode 3 also carries the held phone
//               while it sways off its registered pose (walking, a turn; the A78 revision of 12-05), and the three-frame
//               hand-over with the layer: _RaisedWeight is the panel's share (the layer at 1 - it), the panel's dots
//               stay whole and are mixed with the bare field in linear light so that the two add up to one picture
//               (Frag, the glare's block; sheet 2's finding of 12-11).
//               The panel's response (PHONE_SCREEN_SPEC 2.4, Red 12-09 16:37; FrontRoomsPhoneLcd.Response): in modes 2
//               and 3 _ContentTex is then the response's shown ink, a float texture whose G is 1 and whose R is
//               the ink as it stands (a fraction while a dot changes); FRPhoneMaskDot reads it as it is, and a mask
//               (G 0: R8, Alpha8, black) as before, 0 off and any other value on. And while a change of the strip settles,
//               _StripTex is the response's eased strip (FrontRoomsPhoneLcd.StripResponse: a float texture of the
//               strip's size and mips, R the lit as it stands, G the ghost as composed), read as the strip is; the strip
//               itself again at rest. Under REDUCE SCREEN EFFECTS the mask and the strip themselves are bound, so the panel
//               draws today's pixels exactly.
//
// Colour: the spec's colours are what the player sees, so the panel's light is solved per pixel through the camera's own
// grade (FrontRoomsPhoneBody binds URP's colour-grading LUT, its post exposure and its vignette): Newton steps through
// the LUT find the scene-linear colour that the post turns into the spec's display colour, divided by the camera
// vignette's factor at that pixel. So the field reads the same in every zone's grade and lines up with the layer's dots,
// which are drawn after post. Without a bound LUT (post off, another camera) the display colour is emitted as it is.
// The light this asks for passes 1 where the vignette is strongest (look A's field, low on a wide screen): the game's
// HDR colour buffer keeps it; an 8-bit one (Settings' HDR RENDER off) cannot, and the solve then holds the brightest
// channel at the buffer's top and lets the other two take up the grade's cross-talk, so that part of the field comes
// out as near as the buffer allows (clipped channel by channel, the grade would turn it darker and bluer).
// Light: URP's PBR (UniversalFragmentPBR) for the unlit panel and the front polarizer's soft sheen, with FrontRooms/
// Surface's light keywords, so the panel takes the light the phone's body takes. The window over it is clear acrylic (F0
// 0.04 and the Fresnel of URP's clear coat) that reflects the room through the scene's reflection probes only, topped up to
// the full captured light as every glass in the game is; URP's clear coat would also add every punctual light as a round
// hotspot, so the window is added here instead (_CLEARCOAT is not defined). In a lit room the two lift the field a few
// levels, nearly evenly over the glass (the harness's lit room: about 4 levels in red and 1 in green and blue, 8-bit;
// calib/compare.py, cal_A_glare_bare against cal_A_bare). REDUCE SCREEN EFFECTS (_Reduce 1): no glare while the screen
// is lit, neither the window's reflection nor the polarizer's sheen, so the screen reads as the spec's colours alone;
// the unlit panel (dead) keeps its sheen. The screen's own light is added after the window's share, so the window never
// dims the spec's colours.
//
// Passes: ForwardLit; DepthOnly and DepthNormalsOnly for the docked phone in the world (the held phone's pass,
// FrontRoomsPhoneBody, draws only the forward pass). No ShadowCaster: the panel lies inside the body, which casts.
Shader "FrontRooms/PhoneLCD"
{
    Properties
    {
        _ContentTex ("Mask (modes 2, 3): 0 off .. 1 on, one texel per dot", 2D) = "black" {}
        _StripTex ("Strip (modes 2, 3): R lit, G ghost", 2D) = "black" {}
        _ContentMode ("Content: 0 field, 1 field and off-dot tint, 2 whole screen, 3 raised (the layer's shading)", Float) = 0
        _RaisedTurn ("Raised (mode 3): 0 square to the view .. 1 turned (C#)", Range(0, 1)) = 0
        _RaisedWeight ("Raised (mode 3): the panel's share of the hand-over, the layer at 1 - this (C#)", Range(0, 1)) = 1
        _Dots ("Dots: x, y; z, w = 1/x, 1/y", Vector) = (144, 192, 0.0069444444, 0.0052083333)
        _ActiveRect ("Active area in window UV: min xy, max zw", Vector) = (0.0434783, 0.0333333, 0.9565217, 0.9666667)
        _WindowMM ("Window: x w mm, y h mm, z recess mm, w unused", Vector) = (46.0, 60.0, 1.4, 0.55)
        _Backlight ("Backlight 0..1 (C#)", Range(0, 1)) = 1
        _Look ("Look: 0 A, 1 B (C#)", Range(0, 1)) = 0
        _Dead ("Nothing driven (C#)", Range(0, 1)) = 0
        _Driven ("Driven by FrontRoomsPhoneLcd (C#); 0: no phone drives it, the backlight off", Range(0, 1)) = 0
        _UnlitAlbedo ("The panel unlit (dead), in the room's light", Color) = (0.30, 0.35, 0.33, 1)
        _Grain ("The unlit panel's grain (+-)", Range(0, 0.1)) = 0.039
        _PolarizerSmooth ("Front polarizer smoothness (anti-glare)", Range(0, 1)) = 0.42
        _Coat ("Window reflection (probes only)", Range(0, 1)) = 1
        _CoatSmooth ("Window smoothness (pocket-worn acrylic)", Range(0, 1)) = 0.86
        _Smudge ("Window smudges", Range(0, 1)) = 0.35
        _Reduce ("Reduce screen effects (C#)", Range(0, 1)) = 0
        [HideInInspector] _BaseMap ("RT trace texture", 2D) = "white" {}
        [HideInInspector] _BaseColor ("RT trace tint", Color) = (0.30, 0.35, 0.33, 1)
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
            float4 _ContentTex_TexelSize;
            float4 _StripTex_TexelSize;
            float4 _Dots;
            float4 _ActiveRect;
            float4 _WindowMM;
            half4 _UnlitAlbedo;
            half _ContentMode;
            half _Backlight;
            half _Look;
            half _Dead;
            half _Driven;
            half _Grain;
            half _PolarizerSmooth;
            half _Coat;
            half _CoatSmooth;
            half _Smudge;
            half _Reduce;
            half _RaisedTurn;
            half _RaisedWeight;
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
            #include "Packages/com.unity.render-pipelines.core/ShaderLibrary/Color.hlsl"
        #if defined(LOD_FADE_CROSSFADE)
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/LODCrossFade.hlsl"
        #endif

            TEXTURE2D(_ContentTex);
            TEXTURE2D(_StripTex);

            // The mask's dot (kx, ky), y down from the glass's top (modes 2 and 3): 0 off, any other value on (the view's
            // mask holds 1 or 2 as bytes; the charger's and the held body's copies 255). The panel's response's shown ink
            // (G 1, see the header) is read as it stands, a fraction while the dot changes. The far coverage reads the
            // mips (the copy's 0 or 1 a dot, the shown ink's fractions).
            float FRPhoneMaskDot(float kx, float ky)
            {
                float2 t = float2((kx + 0.5) * _ContentTex_TexelSize.x, 1.0 - (ky + 0.5) * _ContentTex_TexelSize.y);
                float2 m = SAMPLE_TEXTURE2D_LOD(_ContentTex, sampler_PointClamp, t, 0).rg;
                return m.y > 0.5 ? saturate(m.x) : step(0.5 / 255.0, m.x);
            }
            #define FRPD_DOT(kx, ky) (_ContentMode > 1.5 ? FRPhoneMaskDot(kx, ky) : 0.0)
            #include "FrontRoomsPhoneDots.hlsl"

            // The camera's grade, bound by FrontRoomsPhoneBody for the game's view camera each frame (see the header).
            TEXTURE2D(_FR_PhoneLut);
            // 1 / width, 1 / height, height - 1 (URP's _Lut_Params), w = the post exposure (linear)
            float4 _FR_PhoneLutParams;
            // x = 1 while the LUT above is this camera's; 0: no grade (the display colour is emitted as it is).
            // y = 1: the camera's colour buffer is 8-bit (nothing above 1 is kept; see the light below)
            float4 _FR_PhoneUnpost;
            // URP's vignette as its uber pass packs it: colour rgb, roundness; centre xy, intensity x 3, smoothness x 5
            float4 _FR_PhoneVignette1;
            float4 _FR_PhoneVignette2;

            // FrontRooms/Surface's zone height fog (FrontRoomsZoneLook), so a docked phone in a pool zone fogs like the
            // room around it; x is 0 everywhere else and the colour is returned untouched.
            float4 _FR_HeightFog;
            float4 _FR_HeightFogColor;
            // FrontRoomsZoneReflection: the steady linear intensity of the world's default reflection (the window's top-up)
            float _FR_ZoneReflNominal;

            half3 FRPhoneHeightFog(half3 color, float3 positionWS)
            {
                // no return inside the UNITY_BRANCH (FXC X4000): the colour untouched or fogged, returned once
                half3 fogged;
                UNITY_BRANCH
                if (_FR_HeightFog.x <= 0.0)
                    fogged = color;
                else
                {
                    float3 cam = _WorldSpaceCameraPos.xyz;
                    float len = length(positionWS - cam);
                    float k = _FR_HeightFog.z;
                    float ya = max(cam.y - _FR_HeightFog.y, 0.0);
                    float yb = max(positionWS.y - _FR_HeightFog.y, 0.0);
                    float t = k * (yb - ya);
                    float f = abs(t) > 1e-3 ? (1.0 - exp(-t)) / t : 1.0 - 0.5 * t;
                    float tau = _FR_HeightFog.x * len * exp(-k * ya) * f;
                    fogged = lerp(color, (half3)_FR_HeightFogColor.rgb, (half)saturate(1.0 - exp(-tau)));
                }
                return fogged;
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

            // The camera's grade at LogC input l, as display colour (sRGB-encoded): URP's HDR grading (ApplyColorGrading).
            float3 FRPhoneGrade(float3 l)
            {
                float3 c = ApplyLut2D(TEXTURE2D_ARGS(_FR_PhoneLut, sampler_LinearClamp), saturate(l), _FR_PhoneLutParams.xyz);
                return FRPD_ToDisplay(c);
            }

            // Solves [c0 c1 c2] x = b by Cramer's rule (the columns given); b itself when the matrix is singular.
            float3 FRPhoneSolve3(float3 c0, float3 c1, float3 c2, float3 b)
            {
                float3 x12 = cross(c1, c2);
                float det = dot(c0, x12);
                return abs(det) > 1e-12 ? float3(dot(b, x12), dot(c0, cross(b, c2)), dot(c0, cross(c1, b))) / det : b;
            }

            // The scene-linear colour (before the post exposure) that the camera's grade turns into display colour d, or
            // the nearest it can reach (least squares in display levels): Newton steps in LogC against the display value,
            // the Jacobian by forward differences at every step (near no light a channel barely moves the display, so a
            // kept Jacobian crawls there). Light is never negative: LogC stops at LinearToLogC(0), and a channel that sits
            // there while the step pushes it lower is held, the step then taken over the others by least squares. So a
            // colour under the grade's floor (its lift) comes out as near as the grade allows, never brighter, never
            // white. Checked offline against an optimum solver in every zone grade (calib/newton_check.py): within
            // 0.7 of a level. cap: the most light the colour buffer keeps, per channel, in the units returned (an 8-bit
            // buffer keeps nothing over 1 after the vignette's division, so there it is the vignette's factor; else
            // none). A channel at its cap while the step pushes it higher is held the same way, so where an 8-bit
            // buffer cannot hold look A's field (low on a wide screen) its brightest channel stays at the top and the
            // other two take up the grade's cross-talk: that part of the field comes out as near as the buffer allows.
            float3 FRPhoneUnpost(float3 d, float3 cap)
            {
                float3 t = FRPD_ToLinear(d);
                if (_FR_PhoneUnpost.x < 0.5)
                    return min(t, cap);
                const float h = 1.0 / 128.0;
                const float lo = LinearToLogC(float3(0.0, 0.0, 0.0)).x;
                float3 hi = min(LinearToLogC(cap * _FR_PhoneLutParams.w), 1.0);
                float3 l = clamp(LinearToLogC(t), lo, hi);
                [unroll] for (int it = 0; it < 5; it++)
                {
                    float3 f = FRPhoneGrade(l);
                    float3 s = lerp(float3(h, h, h), float3(-h, -h, -h), step(0.9, l));
                    float3 c0 = (FRPhoneGrade(l + float3(s.x, 0.0, 0.0)) - f) / s.x;
                    float3 c1 = (FRPhoneGrade(l + float3(0.0, s.y, 0.0)) - f) / s.y;
                    float3 c2 = (FRPhoneGrade(l + float3(0.0, 0.0, s.z)) - f) / s.z;
                    float3 r = d - f;
                    float3 dl = FRPhoneSolve3(c0, c1, c2, r);
                    float3 held = max(step(l, lo + 1e-5) * step(dl, 0.0), step(hi - 1e-5, l) * step(0.0, dl));
                    float3 free = 1.0 - held;
                    float3 a0 = c0 * free.x;
                    float3 a1 = c1 * free.y;
                    float3 a2 = c2 * free.z;
                    float3 ls = FRPhoneSolve3(float3(dot(a0, a0) + held.x, dot(a1, a0), dot(a2, a0)),
                                              float3(dot(a0, a1), dot(a1, a1) + held.y, dot(a2, a1)),
                                              float3(dot(a0, a2), dot(a1, a2), dot(a2, a2) + held.z),
                                              float3(dot(a0, r), dot(a1, r), dot(a2, r)));
                    dl = lerp(dl, ls, saturate(held.x + held.y + held.z));
                    l = clamp(l + clamp(dl, -0.25, 0.25), lo, hi);
                }
                return max(LogCToLinear(l), 0.0) / max(_FR_PhoneLutParams.w, 1e-4);
            }

            // URP's vignette factor at this pixel of the camera's target (applied before the grade, at the uv the uber
            // pass samples, which is the pixel's own place in the target): the panel's light is divided by it.
            float3 FRPhoneCameraVignette(float2 uv)
            {
                // no return inside the UNITY_BRANCH (FXC X4000): 1 with no vignette, else its factor, returned once
                float3 factor;
                UNITY_BRANCH
                if (_FR_PhoneVignette2.z <= 0.0)
                    factor = float3(1, 1, 1);
                else
                {
                    float2 dist = abs(uv - _FR_PhoneVignette2.xy) * _FR_PhoneVignette2.z;
                    dist.x *= _FR_PhoneVignette1.w;
                    float vf = pow(saturate(1.0 - dot(dist, dist)), _FR_PhoneVignette2.w);
                    factor = max(lerp(_FR_PhoneVignette1.rgb, float3(1, 1, 1), vf), 0.05);
                }
                return factor;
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
                float2 screenUV = GetNormalizedScreenSpaceUV(input.positionCS);

                // The active area: ua 0..1 over it (bottom-left origin); p in dots (or half-dots) from its top-left, y down.
                float2 aMin = _ActiveRect.xy;
                float2 aSize = max(_ActiveRect.zw - _ActiveRect.xy, 1e-4);
                float2 ua = (uv - aMin) / aSize;
                float2 dUaX = ddx(ua);
                float2 dUaY = ddy(ua);
                float2 mm = uv * _WindowMM.xy;
                float2 mmPx = max(fwidth(mm), 1e-6);

                // The matrix (modes 1 to 3): exact box coverage of the pixel's footprint (axis-aligned, from the
                // derivatives; exact up to two dots), and past one and a half dots a pixel the mask's mips x the dot's
                // fill, so the docked phone seen across a room neither shimmers nor turns grey.
                float2 n = _ContentMode > 1.5 ? max(_ContentTex_TexelSize.zw, float2(1, 1)) : _Dots.xy;
                float density = max(1.0, floor(n.x / FRPD_GRID_W + 0.5));
                float2 p = float2(ua.x, 1.0 - ua.y) * n;
                float2 w = max(float2(abs(dUaX.x) + abs(dUaY.x), abs(dUaX.y) + abs(dUaY.y)) * n, 1e-5);
                float pd = 1.0 / max(w.x, w.y);
                float gap = FRPD_GapPxSmooth(pd) / pd;
                // Mode 3 (the raised glass, see the header): FrontRooms/PhoneDots' stepped gap, at the dot's size rounded to
                // 1/256 px as the layer rounds it, so at registration the dots match the layer's; it gives way to the
                // smooth rule as the glass turns (the dot's size then runs across the glass, and a step would band it).
                float raised = _ContentMode > 2.5 ? 1.0 : 0.0;
                float pdr = max(floor(256.0 / max(w.x, w.y) + 0.5), 1.0) / 256.0;
                gap = raised > 0.5 ? lerp(FRPD_GapPx(pdr) / pdr, gap, saturate((float)_RaisedTurn)) : gap;
                float mt = FRPD_MATRIX_TOP * density;
                float stripRows = FRPD_STRIP_ROWS * density;
                float2 cov = float2(0, 0);
                float2 strip = float2(0, 0);
                UNITY_BRANCH
                if (_ContentMode > 0.5)
                {
                    float far = saturate((max(w.x, w.y) - 1.5) / 0.75);
                    float2 near = far < 1.0 ? FRPD_Coverage(p, min(w, float2(2, 2)), n, gap, mt) : float2(0, 0);
                    float fill = (1.0 - gap) * (1.0 - gap);
                    float inX = saturate((min(p.x + 0.5 * w.x, n.x) - max(p.x - 0.5 * w.x, 0.0)) / w.x);
                    float inM = saturate((min(p.y + 0.5 * w.y, n.y) - max(p.y - 0.5 * w.y, mt)) / w.y) * inX;
                    float inkFar = 0.0;
                    UNITY_BRANCH
                    if (_ContentMode > 1.5 && far > 0.0)
                        inkFar = SAMPLE_TEXTURE2D_GRAD(_ContentTex, sampler_TrilinearClamp, ua, dUaX, dUaY).r * fill;
                    cov = lerp(near, float2(inkFar, fill * inM), far);
                    UNITY_BRANCH
                    if (_ContentMode > 1.5)
                    {
                        float2 suv = float2(ua.x, 1.0 - p.y / stripRows);
                        UNITY_BRANCH
                        if (raised > 0.5)
                        {
                            // mode 3: the layer's filter (FrontRooms/PhoneDots, VL522), a 4 x 4 box of taps over the pixel's
                            // footprint at the mip whose texels are a quarter of it (explicit LODs: no derivative in here)
                            UNITY_BRANCH
                            if (p.y - 0.5 * w.y < stripRows)
                            {
                                float2 du = float2(w.x / n.x, w.y / stripRows);
                                float lod = max(0.0, log2(max(du.x * _StripTex_TexelSize.z, du.y * _StripTex_TexelSize.w) * 0.25));
                                [unroll] for (int ty = 0; ty < 4; ty++)
                                    [unroll] for (int tx = 0; tx < 4; tx++)
                                        strip += SAMPLE_TEXTURE2D_LOD(_StripTex, sampler_TrilinearClamp,
                                            saturate(suv + (float2(tx, ty) - 1.5) * 0.25 * du), lod).rg;
                                strip *= 1.0 / 16.0;
                            }
                        }
                        else
                        {
                            float k = n.y / stripRows;
                            strip = SAMPLE_TEXTURE2D_GRAD(_StripTex, sampler_TrilinearClamp, saturate(suv),
                                float2(dUaX.x, dUaX.y * k), float2(dUaY.x, dUaY.y * k)).rg;
                        }
                        strip *= saturate((stripRows - (p.y - 0.5 * w.y)) / w.y) * inX;
                    }
                }
                // mode 3: the layer's grain, one N(0, 1) value per output pixel of the glass, fixed to it (the same cells
                // as the layer's at registration: p / w is the pixel's place on the glass in both)
                float g = 0.0;
                UNITY_BRANCH
                if (raised > 0.5)
                    g = FRPD_Gauss(floor(p / w));
                // mode 3 while the held phone sways (A78 revision, 12-05) and through the hand-over with the layer, three
                // frames each way (FrontRoomsPhoneBody.RegisteredWeight: the layer at RW, this panel's share _RaisedWeight =
                // 1 - RW; 1 while the glass turns aside, the layer hidden): the panel's own dots whole, mixed with the bare
                // field below (the glare's block) so that the two add up to one picture. At 0 this is mode 0's field exactly.
                UNITY_BRANCH
                if (raised > 0.5)
                {
                    float whole = _RaisedWeight > 0.0h ? 1.0 : 0.0;
                    cov *= whole;
                    strip *= whole;
                    g *= whole;
                }

                // The screen in its look(s), display colour, and the light that puts it on screen through the post.
                FRPDLook A = FRPD_LookA();
                FRPDLook B = FRPD_LookB();
                // no phone drives the panel (_Driven 0, see the header): the backlight off, so it shows the look's unlit
                // colour; driven (1) this is _Backlight exactly, as before
                float b = saturate(_Backlight) * saturate((float)_Driven);
                float vA = FRPD_Vignette(A, ua);
                float vB = FRPD_Vignette(B, ua);
                float3 shownA = FRPD_Backlit(A, FRPD_Shade(A, cov.x, cov.y, strip.r, strip.g, g, vA), b);
                float3 shownB = FRPD_Backlit(B, FRPD_Shade(B, cov.x, cov.y, strip.r, strip.g, g, vB), b);
                float3 shown = lerp(shownA, shownB, saturate(_Look));
                half alive = (half)(1.0 - saturate(_Dead));
                // mode 3: the glare (the sheen and the window's reflection, below) held back where the layer would cover
                // the panel, by the share of the panel its premultiplied dots keep (FRPD_Over), as on the layer's glass:
                // under look A's ink about 0.02, over the field and B's lit dots all of it.
                // The hand-over (0 < _RaisedWeight < 1; sheet 2's finding of 12-11): the layer is no plain alpha over this
                // panel. Its dots are premultiplied for the bare field under them (FRPD_Over, linear light: src = want -
                // keep x under, coverage 1 - keep) and its alpha RW scales both, so it keeps share = wr + (1 - wr) x keep of
                // whatever the panel shows (wr = 1 - RW). The panel's dots scaled by wr before the shading (a lerp in display
                // terms) had left look A's ink up to 64 levels paler and B's lit dots up to 25 darker than either picture
                // alone, two frames each way; dots whole under it would double B's light. So the panel shows the bare field
                // and its whole picture mixed in linear light at wr / share, and its glare at keep / share: RW x src plus
                // share x the panel is then the picture and its glare as at either end, at every weight (offline model:
                // W/structures_assets/phone_lcd_response/fix/build/crossfade_model.py). At 1 and at 0 nothing changes.
                half keepGlare = 1.0h;
                UNITY_BRANCH
                if (raised > 0.5 && alive > 0.0h)
                {
                    float3 under = lerp(FRPD_Panel(A, vA, b), FRPD_Panel(B, vB, b), saturate(_Look));
                    float keep = 1.0 - FRPD_Over(shown, under).a;
                    float wr = saturate((float)_RaisedWeight);
                    UNITY_BRANCH
                    if (wr > 0.0 && wr < 1.0)
                    {
                        float share = wr + (1.0 - wr) * keep;
                        shown = FRPD_ToDisplay(lerp(FRPD_ToLinear(under), FRPD_ToLinear(shown), wr / share));
                        keep /= share;
                    }
                    keepGlare = (half)keep;
                }
                float3 light = float3(0, 0, 0);
                UNITY_BRANCH
                if (alive > 0.0h)
                {
                    // an 8-bit colour buffer (HDR RENDER off) keeps nothing over 1 after the vignette's division: the
                    // solve holds each channel under that (see FRPhoneUnpost)
                    float3 vig = FRPhoneCameraVignette(screenUV);
                    float3 cap = _FR_PhoneUnpost.y > 0.5 ? vig : float3(1e4, 1e4, 1e4);
                    light = FRPhoneUnpost(shown, cap) / vig * alive;
                }

                // The unlit panel (dead): the EL sheet's pale phosphor behind the clear, undriven crystal, with a fine
                // grain (0.22 mm cells, fading in from 2 to 4 px per cell); the bezel's lip shades the window's edge.
                float ppg = 0.22 / max(mmPx.x, mmPx.y);
                half grain = 1.0h + _Grain * (half)saturate((ppg - 2.0) * 0.5) * (half)(2.0 * FRPhoneNoise(mm / 0.22) - 1.0);
                float edgeD = min(min(mm.x, _WindowMM.x - mm.x), min(mm.y, _WindowMM.y - mm.y));
                half recess = (half)lerp(0.55, 1.0, smoothstep(0.0, _WindowMM.z * 1.6, edgeD));
                half3 albedo = _UnlitAlbedo.rgb * (grain * recess) * (1.0h - alive);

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
                inputData.normalizedScreenSpaceUV = screenUV;
                inputData.shadowMask = half4(1, 1, 1, 1);

                SurfaceData surf = (SurfaceData)0;
                surf.albedo = albedo;
                surf.metallic = 0.0h;
                surf.specular = half3(0, 0, 0);
                surf.smoothness = _PolarizerSmooth;
                surf.normalTS = half3(0, 0, 1);
                surf.occlusion = recess;
                surf.emission = half3(0, 0, 0);
                surf.alpha = 1.0h;

            #if defined(LOD_FADE_CROSSFADE)
                LODFadeCrossFade(input.positionCS);
            #endif

                half4 color = UniversalFragmentPBR(inputData, surf);
                // REDUCE SCREEN EFFECTS: while lit, the polarizer's sheen goes too (the window's below), so no lamp glints
                // on the screen; the albedo is 0 while lit, so this is the sheen alone
                color.rgb *= 1.0h - (half)_Reduce * alive;

                // The window (see the header): what URP's clear coat does for the probes, and only that. The room's light
                // off the panel loses the window's Fresnel share; the room's reflection is added, hazier where a smudge
                // sits and shaded by the bezel's lip near the edge, as the clear coat's GI term is by occlusion.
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
                color.rgb *= keepGlare;
                // the screen's own light, at the spec's colour through the post
                float3 lit = (float3)color.rgb + light;

                lit = MixFog(lit, inputData.fogCoord);
                lit = FRPhoneHeightFog((half3)lit, positionWS);
                outColor = half4((half3)lit, 1.0h);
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
