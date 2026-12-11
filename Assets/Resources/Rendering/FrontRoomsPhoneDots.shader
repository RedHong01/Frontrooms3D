// FrontRooms phone screen dots: the HALVERSON VISITOR's dot matrix, drawn on the interaction line's screen-space layer
// at the display's native resolution, after post (PHONE_SCREEN_SPEC.md section 10.2; the game-visual line's shader, the
// interaction line's layer, the information-design line's look). One RawImage covers the glass (FrontRoomsPhone's
// ScreenRect, 144 P x 192 P px) and draws, per output pixel, what the spec's reference renderer draws
// (W/info_type/phone/lcd_render.py render()): the dots by exact box coverage (P may be fractional), the off-dot tint
// inside the matrix, the strip's ghost and lit segments, the grain, the glass's vignette and the backlight's lerp, in
// look A or B or between them. It is premultiplied over the 3D panel (FrontRooms/PhoneLCD, FrontRoomsPhoneBody), which
// draws the same field, backlight and vignette under it: where the screen reads as the bare field the layer adds
// nothing, so the panel's glass, recess and reflection show; a dark dot covers it; a lit dot adds to it.
// - _MainTex (the RawImage's texture): the mask, R8, 144 x 192 dots (288 x 384 half-dots on a CJK screen), Unity's
//   orientation (the glass's bottom row first); 0 off, any other value on (1 ink, 2 pattern ink). uvRect (0, 0, 1, 1).
//   Under the held phone's body the panel's response stands in for it (PHONE_SCREEN_SPEC 2.4, Red 12-09 16:37;
//   FrontRoomsPhoneLcd.HeldScreen): a float texture of the same size whose G is 1 and whose R is each dot's ink as
//   it stands, a fraction while the dot changes, mixed by coverage like any partial ink. A mask's G is 0, so a mask still
//   reads 0 off, else on, exactly as before (REDUCE SCREEN EFFECTS, the settings preview, the placeholder).
// - _StripTex: the annunciator strip over rows 0-11, R = lit, G = ghost, upright, composed at 12 px a dot (the view
//   composes it from PhoneStrip on a change of battery, date or language), read as stored: linear, mipmapped, clamped.
//   Sampled as a 4 x 4 box of taps over each output pixel, at the mip whose texels are a quarter of the pixel (spec
//   10.2, VL522). Black (none) when unset. Under the held phone's body, while a change of the strip settles, the panel's
//   response stands in for it (spec 2.4; FrontRoomsPhoneLcd.HeldStrip): a float texture of its size, mips and
//   sampler, R the lit as it stands, G the ghost as composed, read the same way; the strip itself again at rest.
// - The global _FR_PhoneScreen (FrontRoomsPhoneBody, every frame): x = 1 - backlight, y = the A/B mix (0 A, 1 B), z = 1
//   while nothing is driven (dead: the layer draws nothing). All zero (no body) is lit A.
// - _FR_ScreenOverride 1 (a material's own, default 0): the material's _FR_ScreenValue (the same x, y, z) instead of the
//   global, for a screen that must not follow the held phone (the settings preview: lit, its own look, alive). Both are in
//   the Properties, so the value is the material's on every API.
// - The vertex colour's alpha (a CanvasGroup) fades the whole layer toward the bare panel; its colour is not used.
// Box filters only, no derivatives of anything but the quad's own uv, taken outside any branch (the same on Metal,
// D3D11, GLES3/WebGL2).
Shader "FrontRooms/PhoneDots"
{
    Properties
    {
        [PerRendererData] _MainTex ("Mask: 0 off, else on (R8, 144 x 192 or 288 x 384)", 2D) = "black" {}
        _StripTex ("Strip: R lit, G ghost (mipmapped)", 2D) = "black" {}
        _Color ("Tint (unused; the vertex alpha fades)", Color) = (1, 1, 1, 1)
        _FR_ScreenOverride ("Own screen state instead of the held phone's (0 / 1)", Float) = 0
        _FR_ScreenValue ("Own screen state: x 1 - backlight, y A/B mix, z dead", Vector) = (0, 0, 0, 0)
        _StencilComp ("Stencil Comparison", Float) = 8
        _Stencil ("Stencil ID", Float) = 0
        _StencilOp ("Stencil Operation", Float) = 0
        _StencilWriteMask ("Stencil Write Mask", Float) = 255
        _StencilReadMask ("Stencil Read Mask", Float) = 255
        _ColorMask ("Color Mask", Float) = 15
        [Toggle(UNITY_UI_ALPHACLIP)] _UseUIAlphaClip ("Use Alpha Clip", Float) = 0
    }
    SubShader
    {
        Tags { "Queue"="Transparent" "IgnoreProjector"="True" "RenderType"="Transparent" "PreviewType"="Plane" "CanUseSpriteAtlas"="False" }
        Stencil
        {
            Ref [_Stencil]
            Comp [_StencilComp]
            Pass [_StencilOp]
            ReadMask [_StencilReadMask]
            WriteMask [_StencilWriteMask]
        }
        Cull Off
        Lighting Off
        ZWrite Off
        ZTest [unity_GUIZTestMode]
        Blend One OneMinusSrcAlpha
        ColorMask [_ColorMask]

        Pass
        {
            Name "Default"
            CGPROGRAM
            #pragma vertex vert
            #pragma fragment frag
            #pragma target 3.0
            #include "UnityCG.cginc"
            #include "UnityUI.cginc"
            #pragma multi_compile_local _ UNITY_UI_CLIP_RECT
            #pragma multi_compile_local _ UNITY_UI_ALPHACLIP

            struct appdata_t { float4 vertex : POSITION; float4 color : COLOR; float2 texcoord : TEXCOORD0; UNITY_VERTEX_INPUT_INSTANCE_ID };
            struct v2f { float4 vertex : SV_POSITION; float4 color : COLOR; float2 uv : TEXCOORD0; float4 worldPosition : TEXCOORD1; UNITY_VERTEX_OUTPUT_STEREO };

            sampler2D _MainTex;
            float4 _MainTex_TexelSize;
            sampler2D _StripTex;
            float4 _StripTex_TexelSize;
            float4 _Color;
            float4 _ClipRect;
            float4 _FR_PhoneScreen;
            float _FR_ScreenOverride;
            float4 _FR_ScreenValue;

            // the mask's dot (kx, ky), y down from the glass's top, at its texel's centre (any filter mode reads it exact): a
            // mask's 0 off, any other value on; the panel's response's shown ink (G 1, see the header) as it stands, a
            // fraction while the dot changes, which FrontRoomsPhoneDots.hlsl mixes by coverage like any partial ink
            float FRPDMaskDot(float kx, float ky)
            {
                float2 m = tex2Dlod(_MainTex, float4((kx + 0.5) * _MainTex_TexelSize.x, 1.0 - (ky + 0.5) * _MainTex_TexelSize.y, 0.0, 0.0)).rg;
                return m.y > 0.5 ? saturate(m.x) : step(1e-4, m.x);
            }
            #define FRPD_DOT(kx, ky) FRPDMaskDot(kx, ky)
            #include "FrontRoomsPhoneDots.hlsl"

            v2f vert(appdata_t v)
            {
                v2f o;
                UNITY_SETUP_INSTANCE_ID(v);
                UNITY_INITIALIZE_VERTEX_OUTPUT_STEREO(o);
                o.worldPosition = v.vertex;
                o.vertex = UnityObjectToClipPos(v.vertex);
                o.uv = v.texcoord;
                o.color = v.color;
                return o;
            }

            float4 frag(v2f i) : SV_Target
            {
                float4 screen = _FR_ScreenOverride > 0.5 ? _FR_ScreenValue : _FR_PhoneScreen;
                if (screen.z > 0.5)
                    return float4(0.0, 0.0, 0.0, 0.0);
                float b = saturate(1.0 - screen.x);
                float mixAB = saturate(screen.y);

                // the grid: dots (or half-dots on a CJK screen) from the glass's top-left, y down; one output pixel's size
                // in them (the quad is screen-aligned, so this is exact to float rounding: fwidth wavers by a few parts
                // in 1e5 from one 2 x 2 block to the next; pd below is rounded where a step depends on it)
                float2 n = max(_MainTex_TexelSize.zw, float2(1.0, 1.0));
                float density = max(1.0, floor(n.x / FRPD_GRID_W + 0.5));
                float2 uv = i.uv;
                float2 p = float2(uv.x, 1.0 - uv.y) * n;
                float2 w = max(float2(fwidth(uv.x), fwidth(uv.y)) * n, 1e-4);
                // pd (the drawn dot in px) decides only the gap. FRPD_GapPx steps at 4 px (no gap below, 1 px from 4) and
                // at 8 px (1 px below, 0.12 pd from 8), and a whole-pixel glass puts pd exactly on a step on common screens:
                // 4 px at 2160p, and at PHONE TEXT SIZE 125 % at 1728p, 150 % at 1440p, 200 % at 1080p, a CJK screen's
                // half-dots at 200 % at 2160p and 150 % at 2880p; 8 px at 200 % at 2160p and 150 % at 2880p. Unrounded,
                // fwidth's waver put pd either side of the 4 px step, and two blocks in three drew no gap, in stripes
                // (grid check 12-04). Rounded to 1/256 px it is exact at both steps; no held glass from 360p to 4320p at
                // 100-200 % has a pd within 1/512 px below a step. At least 1/256 px: a glass under a pixel, no gap, no 0/0.
                float pd = max(floor(256.0 / max(w.x, w.y) + 0.5), 1.0) / 256.0;
                float gap = FRPD_GapPx(pd) / pd;
                float2 cov = FRPD_Coverage(p, w, n, gap, FRPD_MATRIX_TOP * density);

                // the strip (rows 0-11): its own texture, composed at 12 px a dot, so minified 12 / P times (9 at 720p).
                // One tex2D is trilinear at LOD log2(12 / P): a mip finer and a mip coarser than the pixel, each read
                // bilinearly, so unless the pixels sit on a mip's texels (12 / P a power of two, as at P 3, and the glass
                // on whole pixels) it reaches past the pixel and a thin segment takes in the field beside it (in the
                // harness the battery and the date kept 0.84 of their ink at 720p, 0.89 at 1080p, 0.96 at P 3.32 and 4).
                // A 4 x 4 box of taps over the pixel's footprint, at the mip whose texels are a quarter of it, keeps 0.99
                // or more (VL522). The footprint is w's, so no derivative is taken inside the branch; none below its
                // last row.
                float stripRows = FRPD_STRIP_ROWS * density;
                float2 suv = float2(uv.x, 1.0 - p.y / stripRows);
                float2 strip = float2(0.0, 0.0);
                if (p.y - 0.5 * w.y < stripRows)
                {
                    float2 du = float2(w.x / n.x, w.y / stripRows);   // one output pixel in the strip's uv
                    float lod = max(0.0, log2(max(du.x * _StripTex_TexelSize.z, du.y * _StripTex_TexelSize.w) * 0.25));
                    [unroll] for (int ty = 0; ty < 4; ty++)            // not i: frag's v2f is i
                        [unroll] for (int tx = 0; tx < 4; tx++)
                            strip += tex2Dlod(_StripTex, float4(saturate(suv + (float2(tx, ty) - 1.5) * 0.25 * du), 0.0, lod)).rg;
                    strip *= saturate((stripRows - (p.y - 0.5 * w.y)) / w.y) / 16.0;
                }

                // grain: one value per output pixel of the glass, fixed to it
                float g = FRPD_Gauss(floor(p / w));

                FRPDLook A = FRPD_LookA();
                FRPDLook B = FRPD_LookB();
                float vA = FRPD_Vignette(A, uv);
                float vB = FRPD_Vignette(B, uv);
                float3 wantA = FRPD_Backlit(A, FRPD_Shade(A, cov.x, cov.y, strip.r, strip.g, g, vA), b);
                float3 wantB = FRPD_Backlit(B, FRPD_Shade(B, cov.x, cov.y, strip.r, strip.g, g, vB), b);
                float3 want = lerp(wantA, wantB, mixAB);
                float3 under = lerp(FRPD_Panel(A, vA, b), FRPD_Panel(B, vB, b), mixAB);
                // vertex alpha scales the whole result: the interaction line's view draws this pass once at a run's first
                // frame with alpha 0 to build its Metal pipeline (12-04 18:54), so keep the multiply
                float4 o = FRPD_Over(want, under) * i.color.a;

                #ifdef UNITY_UI_CLIP_RECT
                o *= UnityGet2DClipping(i.worldPosition.xy, _ClipRect);
                #endif
                #ifdef UNITY_UI_ALPHACLIP
                // a lit dot in B adds light with no alpha: clip only what adds and covers nothing
                clip(max(o.a, max(o.r, max(o.g, o.b))) - 0.0001);
                #endif
                return o;
            }
            ENDCG
        }
    }
    Fallback Off
}
