// The black and white round the Relay, drawn ON the surfaces: whole 3 m squares of wall, floor and ceiling lose their colour where it has come near, and between them and the real place lies a
// strip of a real 1990 colour screen: pixels of the place's own colours, then red green and blue ones, then black and white ones, 40 mm each, modelled and baked, lit by the lamps.
// One full-screen pass after URP's post-processing, for the game camera only (FrontRoomsWarnLook.Pass.cs); everything it shows comes from FrontRoomsWarnLook.cs through the uniforms below.
// Red's words that shaped each part stand where the part is. The look was tuned in the lighting_zones work folder (README, "r14"); the numbers: FrontRoomsWarnTuning.
// Tables, 64 x 64 texels, one a map cell, toroidal (texel = cell & 63), read with LOAD:
//   _ZD_Cells   r the cell's loss of colour (for the grey's curve), g bits 0-3 its open sides (+x, -x, +z, -z), bits 4-7 the same four where a wall is drawn (a doorway's or a door's included),
//               b its lamps out (eased), a its ceiling above the map root / 8 m (the last bit: its walls carry the Level 0 print)
//   _ZD_Path    r the cell's own number (metres; a square turns as it runs past P0: P0 + 4 real ... P0 - 4 black and white ... P0 - 7 at rest), g its four sides, two bits each (ZdSide)
//   _ZD_Gaps    the doorways' middles along the four sides (0..1 = -1.5 .. 1.5 m), and 64 rows on half their widths (0..1 = 0 .. 1.5 m)
//   _ZD_Lamps   how bright each cell's lamps are now (0..1, with every flicker)
// Uniforms:
//   _ZD_Size / _ZD_DepthSize  the picture's and the depth texture's width, height and their inverses (under a render scale they differ)
//   _ZD_Origin  xy the map root's world x / z, z the cell size (3 m), w 1 on
//   _ZD_Window  xy the cell in the middle of the tables, z how far round it they hold (cells)
//   _ZD_Lens    x on, y DistTheta, z DistSigma, w DistScale, _ZD_LensSign +1 / -1: URP's LensDistortion as the post stack applied it, so the depth is read where a pixel's colour came from
//   _ZD_Style   y how far off the surface a point is taken (m), so that a wall belongs to the cell in front of it
//   _ZD_Look    x the grey's curve on, z the clock (s, wraps at 600); _ZD_Look2 x the white glow on, y the map root's height
//   _ZD_Edge    x P0 (m), y half the strip's width (m), z the faint lines' least pitch (px); _ZD_Edge2 y the strip's own light, w how far its edges wander (m)
//   _ZD_Edge4   the set's snow and lines on the black and white surfaces: x on, y full at this number (m), z the snow's step, w the lines'
//   _ZD_Edge5   y which way the pixels on floors and ceilings lie (0 along z, 1 along x), z how far they have turned to it
//   _ZD_Edge6   the Relay itself: x its mask is drawn, z the loss where it stands
//   _ZD_BareOn  walls that have lost their paper (FrontRoomsWallDamage): x their mask is drawn, y how black they are
//   _ZD_Bw      the black and white as it is tuned: x black (above 0 crushed, below 0 lifted), y white, z the power of the greys between, w 0: all at their plain values
//   _ZD_Ink     x the glowing arrows' white, y the power that keeps the rest of the print below it, z the snow's grains (times), w how often a second it is drawn anew
//   _ZD_TuneA, B, C  FrontRoomsWarnTuning's numbers for ZdScreen; _ZD_RelayL the light it carries (xyz where, w how strong); _ZD_Lite 1 on phones and tablets
// Photosafety (crt_research/10_crt_boundary.md 6): nothing here flashes: a pixel changes at once but each at its own moment; the snow moves a pixel by at most .08 of relative luminance; the step
// from a lamp to the grille is capped (ITU-R BT.1702). WebGL does not draw it (its own track), so it is not compiled for it.
Shader "Hidden/FrontRooms/WarnSurface"
{
    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" }
        ZWrite Off Cull Off ZTest Always

        Pass
        {
            Name "WarnSurface"

            HLSLPROGRAM
            #pragma target 3.5
            #pragma exclude_renderers gles3 webgpu
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/DeclareDepthTexture.hlsl"
            #include "Packages/com.unity.render-pipelines.core/Runtime/Utilities/Blit.hlsl"
            #include "FrontRoomsSlotBed.hlsl"

            float4 _ZD_Size, _ZD_DepthSize, _ZD_Origin, _ZD_Window, _ZD_Lens, _ZD_Style, _ZD_Look, _ZD_Look2;
            float _ZD_LensSign, _ZD_Lite, _ZD_HandOn;
            float4 _ZD_Edge, _ZD_Edge2, _ZD_Edge4, _ZD_Edge5, _ZD_Edge6, _ZD_TuneA, _ZD_TuneB, _ZD_TuneC, _ZD_RelayL;
            TEXTURE2D(_ZD_Cells); TEXTURE2D(_ZD_Path); TEXTURE2D(_ZD_Gaps); TEXTURE2D(_ZD_Lamps);
            TEXTURE2D(_ZD_Body);    // the Relay's own eye depth (m, 0: not the Relay), pass 1
            TEXTURE2D(_ZD_Hand);    // the phone in the player's hand (1 where it is), pass 2
            TEXTURE2D(_ZD_Bare);    // walls coming off: eye depth, above 0 the bare board or the paper's back, below 0 paper still on it, 0 neither; passes 3 and 4
            float4 _ZD_BareOn, _ZD_Bw, _ZD_Ink;
            // the Level 0 wallpaper's print (R ink density) and where it lies (rollUV = metres x xy + zw), and the arrows' own globals (FrontRoomsCueInk, FrontRoomsWayCueDriver), so that both glow
            TEXTURE2D(_ZD_PrintTex); SAMPLER(sampler_ZD_PrintTex);
            float4 _ZD_PrintST;
            TEXTURE2D_ARRAY(_FR_CueT2); SAMPLER(sampler_FR_CueT2);
            TEXTURE2D(_FR_WayCells);
            TEXTURE2D(_FR_WayTurn);
            float4 _FR_WayOrigin;
            float _FR_CueReady, _FR_CueForgedReady, _FR_CueT2Ready, _FR_WayTurnOn;

            // URP's DistortUV (PostProcessing, centre 0.5, axes 1): the source uv the output pixel uv was sampled from
            float2 ZdDistortUV(float2 uv)
            {
                if (_ZD_Lens.x < 0.5) return uv;
                uv = (uv - 0.5) * _ZD_Lens.w + 0.5;
                float2 ruv = uv - 0.5;
                float ru = length(ruv);
                if (ru < 1e-5) return uv;
                if (_ZD_LensSign > 0.0)
                    ru = tan(ru * _ZD_Lens.y) * rcp(ru * _ZD_Lens.z);
                else
                    ru = rcp(ru) * _ZD_Lens.y * atan(ru * _ZD_Lens.z);
                return uv + ruv * (ru - 1.0);
            }

            float CellLoss(int2 c)
            {
                return LOAD_TEXTURE2D(_ZD_Cells, (uint2)c & 63u).r;
            }

            float ZdH3(uint x, uint y, uint f)
            {
                uint h = (x * 1597334673u) ^ (y * 3812015801u) ^ (f * 2798796415u);
                h ^= h >> 16; h *= 0x7feb352du;
                h ^= h >> 15; h *= 0x846ca68bu;
                h ^= h >> 16;
                return (float)h * (1.0 / 4294967296.0);
            }

            float ZdS(float q, float p, float c)
            {
                float lo = p * pow(saturate(q / p), c);
                float hi = 1.0 - (1.0 - p) * pow(saturate((1.0 - q) / (1.0 - p)), c);
                return q < p ? lo : hi;
            }

            static const float2 kZdDisc[12] =
            {
                float2(0.5, 0.0), float2(0.25, 0.4330127), float2(-0.25, 0.4330127),
                float2(-0.5, 0.0), float2(-0.25, -0.4330127), float2(0.25, -0.4330127),
                float2(0.8660254, 0.5), float2(0.0, 1.0), float2(-0.8660254, 0.5),
                float2(-0.8660254, -0.5), float2(0.0, -1.0), float2(0.8660254, -0.5)
            };

            // the grey (Red 12-19 19:3x, K3: 「这个素描式的逻辑我比较喜欢」): a charcoal sketch's values: the large masses take a strong curve, what is fine keeps 45 % of its contrast, small bright
            // things all of it. Pivot .25, where the floor of a dark place lies, so the way stays readable
            half ZdGrey(half l, float d, float2 uv)
            {
                float qg = sqrt(max((float)l, 0.0));
                float qc = saturate(qg), q1;
                // K3 "sketch": the strong curve on the local mean (a disc of radius 0.018 x the screen height), the detail
                // (qg - base) at 45 %
                float2 r = (0.018 * _ZD_Size.y) / _ZD_Size.xy;
                float s = qg;
                [unroll] for (int i = 0; i < 12; i++)
                {
                    float3 ct = SAMPLE_TEXTURE2D_X_LOD(_BlitTexture, sampler_LinearClamp, uv + kZdDisc[i] * r, 0).rgb;
                    s += sqrt(max(dot(ct, float3(0.2126, 0.7152, 0.0722)), 0.0));
                }
                float base = saturate(s * (1.0 / 13.0));
                // detail kept .45 on the mid-tones (wall texture), whole on bright small things (a far lamp narrower
                // than the disc would otherwise sink toward its ceiling: .9 on .25 ended at .40)
                float keep = lerp(0.45, 1.0, smoothstep(0.60, 0.85, qc));
                q1 = saturate((ZdS(base, 0.25, 2.0) + keep * (qc - base) - 0.01) / 0.99);

                q1 += max(qg - 1.0, 0.0);   // over 1 (an HDR buffer) the excess is kept: the curves only see 0..1
                float qk = lerp(qg, q1, smoothstep(0.15, 0.9, d));
                return (half)(qk * qk);
            }

            float3 ZdSnap(float3 n)
            {
                float3 a = abs(n);
                if (a.y >= a.x && a.y >= a.z) return float3(0.0, n.y >= 0.0 ? 1.0 : -1.0, 0.0);
                if (a.x >= a.z) return float3(n.x >= 0.0 ? 1.0 : -1.0, 0.0, 0.0);
                return float3(0.0, 0.0, n.z >= 0.0 ? 1.0 : -1.0);
            }

            // ---- the arrows as the walls draw them (FrontRoomsSurface.shader, T2: the same functions, word for word; its header says what they do)
            #define FR_CREAM_MIX   0.55h
            #define FR_T2_TILE      float2(750.0, 1125.0)     // mm, one roll repeat (hard_edge TW, TH)
            #define FR_T2_UNIT      375.0                     // column unit (UNIT); unit 2 is half-dropped by FR_T2_DROP
            #define FR_T2_DROP      562.5
            #define FR_T2_COL_X     262.45                    // field column centre of unit 1 (FIELD_XC)
            #define FR_T2_ROWA_Y    194.7995                  // centre of the upper field stack (cue_flipbook FIELDS[0])
            #define FR_T2_ROWB_Y    412.7995                  // centre of the lower field stack (FIELDS[1])
            #define FR_T2_MOT_X     74.3                      // motif band centre (BAND_XC)
            #define FR_T2_MOT_Y     319.7804                  // centre of the first motif arrow (MOTIFS[0]); one every FR_T2_MOT_P
            #define FR_T2_MOT_P     281.25
            #define FR_T2_FIT       float2(0.654, 0.255)      // field, motif (motion_demo FIT)
            #define FR_T2_FIT_TURN  0.866667
            #define FR_T2_FIELD_BOX 400.0                     // mm, glyph box of slices 1, 2, 4 and 5
            #define FR_T2_MOTIF_BOX 200.0                     // mm, glyph box of slice 3
            #define FR_T2_GROUND    half2(0.141176h, 0.0h)    // the ground, encoded (36/255, 0); its P is the same (no cream)

            half2 FRT2ToP(half2 rg) { return half2((1.0h - FR_CREAM_MIX * rg.y) * rg.x, rg.y); }
            half2 FRT2FromP(half2 p) { return half2(saturate(p.x / max(1.0h - FR_CREAM_MIX * p.y, 0.05h)), p.y); }

            // One glyph (slice 1..3) at glyph-local mm q (y down), with q's screen derivatives; outside its box: no ink.
            half3 FRT2Glyph(float slice, float box, float2 q, float2 qx, float2 qy)
            {
                half3 g = half3(FR_T2_GROUND, 0.0h);
                UNITY_BRANCH
                if (all(abs(q) < box * 0.5))
                {
                    half4 t = (half4)SAMPLE_TEXTURE2D_ARRAY_GRAD(_FR_CueT2, sampler_FR_CueT2, float2(0.5 + q.x / box, 0.5 - q.y / box), slice,
                        float2(qx.x, -qx.y) / box, float2(qy.x, -qy.y) / box);
                    g = half3(FRT2ToP(t.rg), t.a);
                }
                return g;
            }

            // One field row over W: its nearest stack (columns FR_T2_UNIT apart, slid by h along the arrows; odd columns are unit 2,
            // half-dropped; rows repeat every tile), turned by R(-a) (cs = cos a, sin a) about its centre and scaled by s.
            void FRT2FieldRow(inout half2 W, float slice, float rowY, float h, float sgn, float2 p, float2 px, float2 py, float2 cs, float s)
            {
                float j = round((p.x - FR_T2_COL_X - sgn * h) / FR_T2_UNIT);
                float2 d = p - float2(FR_T2_COL_X + FR_T2_UNIT * j + sgn * h, rowY + FR_T2_DROP * (frac(j * 0.5) * 2.0));
                d.y -= FR_T2_TILE.y * round(d.y / FR_T2_TILE.y);
                float2 q = float2(cs.x * d.x + cs.y * d.y, cs.x * d.y - cs.y * d.x) / s;
                float2 qx = float2(cs.x * px.x + cs.y * px.y, cs.x * px.y - cs.y * px.x) / s;
                float2 qy = float2(cs.x * py.x + cs.y * py.y, cs.x * py.y - cs.y * py.x) / s;
                half3 g = FRT2Glyph(slice, FR_T2_FIELD_BOX, q, qx, qy);
                W = W - g.z * (W - FR_T2_GROUND) + (g.xy - FR_T2_GROUND);
            }

            // The T2 ink at print uv puv (gradients dx, dy already scaled), arrows along +u (sgn 1) or -u (-1), the rows slid by hA, hB mm;
            // the field stacks from slices field and field + 1 (1: the true arrows, 4: a forged set's).
            // quiet 1 (message 3): the field arrows deep; the stripes and the small marks sink to a third or away and the ground lifts toward the cream, by the turn, so nothing jumps at turn 0.
            half2 CueInkT2(float2 puv, float2 dx, float2 dy, float sgn, float turn, float hA, float hB, float field, float quiet)
            {
                float2 t = frac(puv);
                float2 p = float2(t.x, 1.0 - t.y) * FR_T2_TILE;                    // tile mm, y down (the slices' image rows)
                float2 px = float2(dx.x, -dx.y) * FR_T2_TILE, py = float2(dy.x, -dy.y) * FR_T2_TILE;
                half4 bg = (half4)SAMPLE_TEXTURE2D_ARRAY_GRAD(_FR_CueT2, sampler_FR_CueT2, puv, 0.0, dx, dy);
                half2 P = FRT2ToP(bg.rg);
                half big = 0.0h;                                                   // how much of a field arrow is here
                float tp = saturate(turn / FR_T2_FIT_TURN);
                float sa, ca;
                sincos(turn * (PI * 0.5) * sgn, sa, ca);
                float2 cs = float2(ca, sa);
                UNITY_BRANCH
                if (bg.b > 0.002h)
                {
                    half2 W = FR_T2_GROUND;
                    float s = 1.0 + (FR_T2_FIT.x - 1.0) * tp;
                    FRT2FieldRow(W, field, FR_T2_ROWA_Y, hA, sgn, p, px, py, cs, s);
                    FRT2FieldRow(W, field + 1.0, FR_T2_ROWB_Y, hB, sgn, p, px, py, cs, s);
                    P += bg.b * (W - FR_T2_GROUND);
                    big = bg.b * (W.x - FR_T2_GROUND.x);
                }
                UNITY_BRANCH
                if (bg.a > 0.002h)
                {
                    // the motif arrows point the other way round (they turn by -a): R(+a); they never slide
                    float s = 1.0 + (FR_T2_FIT.y - 1.0) * tp;
                    float2 d = p - float2(FR_T2_MOT_X + FR_T2_UNIT * round((p.x - FR_T2_MOT_X) / FR_T2_UNIT),
                                          FR_T2_MOT_Y + FR_T2_MOT_P * round((p.y - FR_T2_MOT_Y) / FR_T2_MOT_P));
                    float2 q = float2(cs.x * d.x - cs.y * d.y, cs.y * d.x + cs.x * d.y) / s;
                    float2 qx = float2(cs.x * px.x - cs.y * px.y, cs.y * px.x + cs.x * px.y) / s;
                    float2 qy = float2(cs.x * py.x - cs.y * py.y, cs.y * py.x + cs.x * py.y) / s;
                    half3 g = FRT2Glyph(3.0, FR_T2_MOTIF_BOX, q, qx, qy);
                    P += bg.a * (g.xy - FR_T2_GROUND);
                }
                UNITY_BRANCH
                if (quiet > 0.0)
                {
                    half2 hushed = lerp(FRT2ToP(bg.rg * half2(0.30h, 0.40h) + half2(0.0h, 0.43h)), half2(1.0h, 0.0h), saturate(big * 1.8h));
                    P = lerp(P, hushed, (half)smoothstep(0.04, 0.60, turn));
                }
                return FRT2FromP(P);
            }

            float ZdCueInk(float2 puv, float2 dx, float2 dy, float3 wp, float3 n, float ink)
            {
                if (_FR_WayOrigin.w < 0.5 || _FR_CueReady < 0.5 || _FR_WayTurnOn < 0.5 || _FR_CueT2Ready < 0.5) return ink;
                float2 p = (wp.xz + n.xz * 0.5 - _FR_WayOrigin.xy) / _FR_WayOrigin.z;
                uint2 texel = (uint2)(int2)floor(p) & 63u;
                half4 w = LOAD_TEXTURE2D(_FR_WayCells, texel);
                uint code = (uint)round(w.a * 255.0);
                uint msg = code >> 2, dir = code & 3u;
                if (msg == 0u || (msg == 2u && _FR_CueForgedReady < 0.5)) return ink;
                float2 dd = dir == 0u ? float2(1, 0) : dir == 1u ? float2(0, 1) : dir == 2u ? float2(-1, 0) : float2(0, -1);
                float faceSign = dot(dd, float2(n.z, -n.x));
                if (abs(faceSign) < 0.5) return ink;
                float turn = LOAD_TEXTURE2D(_FR_WayTurn, texel).r;
                float cF = max(round(w.r * 255.0) - 3.0, 0.0), cT = max(round(w.g * 255.0) - 3.0, 0.0);
                cT += cT < cF && cF > 4.5 ? 6.0 : 0.0;
                float e = cT != cF ? smoothstep(0.0, 1.0, (float)w.b) : 1.0;
                float hA = 125.0 * lerp(cF, cT, e);
                float hB = 375.0 * lerp(step(2.0, cF) + step(5.0, cF), step(2.0, cT) + step(5.0, cT), e);
                if (abs(turn) < 0.005 && hA + hB < 1e-3) return ink;
                return CueInkT2(puv, dx, dy, faceSign > 0.0 ? 1.0 : -1.0, turn, hA, hB, msg == 2u ? 4.0 : 1.0, msg == 3u ? 1.0 : 0.0).r;
            }

            // Red 12-19 19:5x: 「如果在纯黑色的一个区域里，就比如说当灯关掉的时候，我认为墙上的壁纸应该还是能保持一个类似于黑白2分的那种反色的一个效果的，就是它还是维持之前那种荧光，但是这种荧光可能变成了在黑白电视
            // 中那种纯白色」: where the lamps are out the print glows white, the paper black. mpp: the metres a pixel covers along the wall and up it
            half3 ZdGlow(half3 c, float d, float3 wp, float3 n, float dark, float2 mpp)
            {
                [branch] if (abs(n.y) > 0.5 || dark <= 0.0) return c;
                float3 ns = ZdSnap(n);
                float3 t = normalize(cross(float3(0.0, 1.0, 0.0), ns));
                float3 b = cross(ns, t);
                float2 puv = float2(dot(wp, t), dot(wp, b)) * _ZD_PrintST.xy + _ZD_PrintST.zw;
                float2 dx = float2(min(mpp.x * abs(_ZD_PrintST.x), 0.05), 0.0), dy = float2(0.0, min(mpp.y * abs(_ZD_PrintST.y), 0.05));
                float ink = SAMPLE_TEXTURE2D_GRAD(_ZD_PrintTex, sampler_ZD_PrintTex, puv, dx, dy).r;
                ink = ZdCueInk(puv, dx, dy, wp, ns, ink);
                float k = dark * smoothstep(0.60, 0.90, d);
                float3 p = sqrt(max((float3)c, 0.0));
                // the deep ink (the arrows, about .95) a set's white; the print's stripes (about .55) a dim grey, under BT.1702's 20 cd/m2 for a pattern; the ground black
                float g = saturate((ink - 0.2) / 0.75);
                p = lerp(p, (_ZD_Ink.x * pow(max(g, 1e-4), _ZD_Ink.y)).xxx, k);
                return (half3)(p * p);
            }

            // ---- the surface a pixel shows, read on the depth texture's own texels (the film look's lens bends the picture a little, so a pixel does not sit on a texel: the neighbours are the
            // texel's own, and the point is where this pixel's ray meets the texel's plane)
            float3 ZdTexelWorld(int2 t, out float raw)
            {
                t = clamp(t, int2(0, 0), (int2)_ZD_DepthSize.xy - 1);
                raw = LoadSceneDepth((uint2)t);
                #if !UNITY_REVERSED_Z
                    raw = lerp(UNITY_NEAR_CLIP_VALUE, 1.0, raw);
                #endif
                return ComputeWorldSpacePosition(((float2)t + 0.5) * _ZD_DepthSize.zw, raw, UNITY_MATRIX_I_VP);
            }

            void ZdSurfaceAt(float2 suv, out float3 wp, out float3 n, out float raw)
            {
                int2 t = (int2)(suv * _ZD_DepthSize.xy);
                float3 C = _WorldSpaceCameraPos;
                float q;
                float3 P = ZdTexelWorld(t, raw);
                float3 L = ZdTexelWorld(t - int2(1, 0), q), R = ZdTexelWorld(t + int2(1, 0), q);
                float3 D = ZdTexelWorld(t - int2(0, 1), q), U = ZdTexelWorld(t + int2(0, 1), q);
                float dP = length(P - C);
                // the nearer neighbour on each axis: no outline where one surface ends in front of another
                float3 ex = abs(length(L - C) - dP) < abs(length(R - C) - dP) ? P - L : R - P;
                float3 ey = abs(length(D - C) - dP) < abs(length(U - C) - dP) ? P - D : U - P;
                n = cross(ey, ex);
                n = dot(n, n) > 1e-16 ? normalize(n) : float3(0.0, 1.0, 0.0);
                if (dot(n, C - P) < 0.0) n = -n;
                float3 r = ComputeWorldSpacePosition(suv, raw, UNITY_MATRIX_I_VP) - C;
                float lr = max(length(r), 1e-4);
                float den = dot(r, n);
                float3 hit = r * (abs(den) > 1e-3 * lr ? dot(P - C, n) / den : dP / lr);
                wp = C + (abs(length(hit) - dP) < 0.03 * dP ? hit : r * (dP / lr));
            }

            // the Relay's own pixels (Red 12-19 22:45: it broke into pieces): all of it goes by the place it stands on. Its mask has the camera's own pixels and matrices
            static const int2 kZdBodyTap[5] = { int2(0, 0), int2(1, 0), int2(-1, 0), int2(0, 1), int2(0, -1) };
            bool ZdIsBody(float2 suv, float raw)
            {
                [branch] if (_ZD_Edge6.x < 0.5) return false;
                uint mw, mh;
                _ZD_Body.GetDimensions(mw, mh);
                int2 t = (int2)(suv * float2(mw, mh)), hi = int2((int)mw - 1, (int)mh - 1);
                float e = LinearEyeDepth(raw, _ZBufferParams);
                float tol = 0.004 * e + 0.015;
                bool hit = false;
                [unroll] for (int i = 0; i < 5; i++)
                {
                    float b = LOAD_TEXTURE2D(_ZD_Body, (uint2)clamp(t + kZdBodyTap[i], int2(0, 0), hi)).r;
                    if (b > 0.0 && abs(b - e) < tol) hit = true;
                }
                return hit;
            }

            // a wall whose paper has come off (Red 12-20 02:2x: 「已经脱落的部分的墙不会显示黑白的箭头…它就会只是一个纯黑的一个墙了」)
            bool ZdIsBare(float2 suv, float raw)
            {
                [branch] if (_ZD_BareOn.x < 0.5) return false;
                float b = LOAD_TEXTURE2D(_ZD_Bare, (uint2)clamp((int2)(suv * _ZD_Size.xy), int2(0, 0), (int2)_ZD_Size.xy - 1)).r, e = LinearEyeDepth(raw, _ZBufferParams);
                return b > 0.0 && abs(b - e) < 0.004 * e + 0.015;
            }

            float ZdPathCell(int2 c) { return LOAD_TEXTURE2D(_ZD_Path, (uint2)c & 63u).r; }
            // r14: a cell's four sides, two bits each (+x, -x, +z, -z): 0 flat, 1 the field runs on, 2 the line lies in this opening between two walls, 3 in this doorway
            uint ZdSide(int2 c, uint k) { return ((uint)round(LOAD_TEXTURE2D(_ZD_Path, (uint2)c & 63u).g) >> (2u * k)) & 3u; }

            // where a taken room ends: the distance from a point to the opening it ends at (a: from the wall's line, lat: along it, y: up), in metres
            // (through the wall's own thickness, .16 m, it grows to .10 only, so a doorway's jambs carry most of the strip and its faces a frame of it)
            float ZdToGap(float a, float lat, float mid, float wide, float y, uint kind)
            {
                float hw = kind == 3u ? wide : 1.42, top = kind == 3u ? 2.2 : 99.0;
                a = a < 0.08 ? a * 1.25 : a + 0.02;
                return length(float3(a, max(abs(lat - mid) - hw, 0.0), max(y - top, 0.0)));
            }

            float2 ZdSurfUV(float3 w, float3 ns)   // walls: along the wall and up; floor and ceiling: x and z
            {
                return abs(ns.y) > 0.5 ? w.xz : abs(ns.x) > 0.5 ? w.zy : w.xy;
            }

            // a world step along the surface's own two axes
            float3 ZdSurfStep(float2 d, float3 ns)
            {
                return abs(ns.y) > 0.5 ? float3(d.x, 0.0, d.y) : abs(ns.x) > 0.5 ? float3(0.0, d.y, d.x) : float3(d.x, d.y, 0.0);
            }

            // sw: on the floor and the ceiling the pixels may lie along either axis (below); their own step back to the surface's
            float3 ZdStep(float2 d, float3 ns, bool sw) { return ZdSurfStep(sw ? d.yx : d, ns); }

            static const float2 kZdTap[5] = { float2(0, 0), float2(1, 0), float2(-1, 0), float2(0, 1), float2(0, -1) };
            static const float3 kZdW = float3(0.2126, 0.7152, 0.0722);

            // r14: the pixels on the walls are real ones (SlotBed.hlsl): the lamps of this cell and of the cells open to it, and the Relay's own light, run over their glass. n the bed's
            // normal in its own axes; gives the light on the bent glass over the light on a flat wall (rel) and the glints (spec)
            void ZdBedLights(float3 wp, float3 ns, float3 tx, float3 ty, float3 v, float3 n, float ao, out float rel, out float spec)
            {
                float num = 0.20 * ao, den = 0.20;
                spec = 0.0;
                float2 p = (wp.xz + ns.xz * _ZD_Style.y - _ZD_Origin.xy) / _ZD_Origin.z;
                int2 c0 = (int2)floor(p);
                int far = _ZD_Lite > 0.5 ? 0 : 1;                                 // (phones and tablets: this cell's own)
                [loop] for (int y = -far; y <= far; y++)
                    [loop] for (int x = -far; x <= far; x++)
                    {
                        int2 c = c0 + int2(x, y);
                        float lv = LOAD_TEXTURE2D(_ZD_Lamps, (uint2)c & 63u).r;
                        bool shut = (x != 0 && y == 0 && ZdSide(c0, x > 0 ? 0u : 1u) == 0u) || (y != 0 && x == 0 && ZdSide(c0, y > 0 ? 2u : 3u) == 0u)
                                 || (x != 0 && y != 0 && ZdSide(c0, x > 0 ? 0u : 1u) == 0u && ZdSide(c0, y > 0 ? 2u : 3u) == 0u);
                        [branch] if (lv > 0.01 && !shut)
                        {
                            float3 L = float3(((float)c.x + 0.5) * _ZD_Origin.z + _ZD_Origin.x, _ZD_Look2.y + LOAD_TEXTURE2D(_ZD_Cells, (uint2)c & 63u).a * 8.0 - 0.05,
                                              ((float)c.y + 0.5) * _ZD_Origin.z + _ZD_Origin.y) - wp;
                            float d2 = dot(L, L);
                            L /= sqrt(max(d2, 1e-4));
                            BedLight(n, float3(dot(L, tx), dot(L, ty), dot(L, ns)), v, 1.4 * lv / (1.0 + d2 / 3.0), num, den, spec);
                        }
                    }
                [branch] if (_ZD_RelayL.w > 0.0)
                {
                    float3 L = _ZD_RelayL.xyz - wp;
                    float d2 = dot(L, L);
                    L /= sqrt(max(d2, 1e-4));
                    BedLight(n, float3(dot(L, tx), dot(L, ty), dot(L, ns)), v, 2.0 * _ZD_RelayL.w / (1.0 + d2 / 4.0), num, den, spec);
                }
                rel = num / den;
            }

            // r14 (Red 12-20 02:0x: from the spreading to the standing still, the strip that goes on moving is there in one stroke; make it natural, spread as the black and white does): the field ZdScreen
            // goes by: metres inside the black and white (negative: still the real place), and how far this place is in its turn. A square's own number runs from -4 (real) through 0 to 4 (black and
            // white) and on to 7 (at rest). In those last metres its strip settles: the front comes up to the opening, runs out of it pixel by pixel and stops there; leaving, it draws back first.
            float ZdTurn(float own) { return own < 0.0 ? saturate((3.95 + own) / 0.8) : 1.0 - smoothstep(0.5, 3.95, own); }
            float ZdLate(float own) { return (_ZD_Edge.y + _ZD_Edge2.w + 0.25) * (1.0 - smoothstep(2.0, 7.0, own)); }     // how far the front has still to come at this square's openings (m)
            float ZdFieldAt(float2 p, float y, float2 back, out float turn)
            {
                int2 c = (int2)floor(p);
                float2 f = p - (float2)c - 0.5;
                int2 s = int2(f.x >= 0.0 ? 1 : -1, f.y >= 0.0 ? 1 : -1);
                uint dx = s.x > 0 ? 0u : 1u, dy = s.y > 0 ? 2u : 3u;
                uint kx = ZdSide(c, dx), ky = ZdSide(c, dy);
                float P0 = _ZD_Edge.x, x0 = P0 - ZdPathCell(c);
                float nx = P0 - ZdPathCell(c + int2(s.x, 0)), ny = P0 - ZdPathCell(c + int2(0, s.y));
                float ex = kx == 1u ? nx : x0, ey = ky == 1u ? ny : x0, ed = ex + ey - x0;
                [branch] if (kx == 1u && ky == 1u)
                {
                    if (ZdSide(c + int2(s.x, 0), dy) == 1u || ZdSide(c + int2(0, s.y), dx) == 1u) ed = P0 - ZdPathCell(c + s);
                }
                float2 a = abs(f);
                float x = lerp(lerp(x0, ex, a.x), lerp(ey, ed, a.x), a.y);
                turn = saturate(lerp(lerp(ZdTurn(x0), ZdTurn(ex), a.x), lerp(ZdTurn(ey), ZdTurn(ed), a.x), a.y));
                [branch] if (kx > 1u || ky > 1u)
                {
                    float cell = _ZD_Origin.z;
                    uint2 gt = (uint2)c & 63u;
                    float4 mid = LOAD_TEXTURE2D(_ZD_Gaps, gt) * 3.0 - 1.5, wide = LOAD_TEXTURE2D(_ZD_Gaps, gt + uint2(0u, 64u)) * 1.5;
                    float2 ft = f * cell - back;
                    [branch] if (kx > 1u)
                    {
                        float g = ZdToGap(abs(0.5 * cell - (float)s.x * ft.x), ft.y, kx == 3u ? (s.x > 0 ? mid.x : mid.y) : 0.0, s.x > 0 ? wide.x : wide.y, y, kx);
                        if (x0 > nx) { x = min(x, g - ZdLate(x0)); turn *= saturate(g / 1.2); } else x = max(x, -g - ZdLate(nx));
                    }
                    [branch] if (ky > 1u)
                    {
                        float g = ZdToGap(abs(0.5 * cell - (float)s.y * ft.y), ft.x, ky == 3u ? (s.y > 0 ? mid.z : mid.w) : 0.0, s.y > 0 ? wide.z : wide.w, y, ky);
                        if (x0 > ny) { x = min(x, g - ZdLate(x0)); turn *= saturate(g / 1.2); } else x = max(x, -g - ZdLate(ny));
                    }
                }
                return x;
            }

            // r14, the strip between the real place and the black and white one, as Red built it up on 12-20:
            // 00:5x: the pixels laid bare on the wall do not look like pixels, too much of it peels, it is something between wallpaper and pixels; that is why the pixel was to be a real model, baked, a
            //        normal map, then put on. So it is a piece of a real colour screen let into the surface: every lamp there, black between them, each triad one light (the picture at its middle).
            // 01:1x: do not stretch the pixels, tile them evenly, a fixed size. So a triad is 40 mm everywhere, on every surface: 4 to a wall's thickness, 15 to a ceiling tile, 75 to a cell. Never
            //        enlarged far away, never drawn out at a slant.
            // 01:2x: I like this more irregular transition; a little more of it; three zones, yellow pixels, then coloured ones, then black and white ones, the yellow nearest the real place; in the
            //        office the office's own colours. Not a fade: this logic. So every pixel is one of five things at any moment and goes from one to the next at once and whole:
            //        0 the real place, 1 a pixel of the place's own colours, 2 red, green and blue, 3 black and white, 4 the black and white picture. Nothing is blended.
            // 01:3x: and let them answer to the matching colours where the wall has a pattern. So each of the three lamps of an own-colour pixel takes the wall at its own middle, the print's
            //        contrast against what is round it doubled, and the print is read on through the coloured and the black and white ones too.
            static float gZdState = 4.0;     // this pixel's, for Frag: the white glow and the set's snow belong to 4 alone

            float ZdVn(float3 p, uint f)     // smooth noise in the world, -1 .. 1: it runs on round every corner
            {
                float3 i = floor(p), t = p - i;
                t = t * t * (3.0 - 2.0 * t);
                uint x = (uint)(int)i.x, y = (uint)(int)i.y, g = f + (uint)(int)i.z * 7919u, k = g + 7919u;
                return lerp(lerp(lerp(ZdH3(x, y, g), ZdH3(x + 1u, y, g), t.x), lerp(ZdH3(x, y + 1u, g), ZdH3(x + 1u, y + 1u, g), t.x), t.y),
                            lerp(lerp(ZdH3(x, y, k), ZdH3(x + 1u, y, k), t.x), lerp(ZdH3(x, y + 1u, k), ZdH3(x + 1u, y + 1u, k), t.x), t.y), t.z) * 2.0 - 1.0;
            }

            // the black and white as it is tuned: black, the greys between and white, in the set's own even steps
            half ZdLevels(half g)
            {
                [branch] if (_ZD_Bw.w < 0.5) return g;
                float q = sqrt(max((float)g, 0.0));
                q = _ZD_Bw.x > 0.0 ? max(q - _ZD_Bw.x, 0.0) / (1.0 - _ZD_Bw.x) : q - _ZD_Bw.x * (1.0 - min(q, 1.0));
                q = _ZD_Bw.y * pow(max(q, 1e-5), _ZD_Bw.z);
                return (half)min(q * q, max((float)g, 1.0));
            }

            // ---- the black and white picture at a place of a surface: the picture itself and the strip's black and white pixels both come from here. l the scene's light there, d the loss of colour,
            // p the place in cells, wp and nw the place and its snapped normal, uv where it is on the screen, mpp the metres its print is read over. glows: how far the
            // print glows white there by itself (0: the place is as the scene lights it)
            half3 ZdPicture(half l, float d, float2 p, float3 wp, float3 nw, float2 uv, float2 mpp, bool body, out float glows)
            {
                glows = 0.0;
                half g = l;
                [branch] if (_ZD_Look.x > 0.5 && d > 0.15) g = ZdGrey(l, d, uv);
                half3 o = g;
                float y = wp.y - _ZD_Look2.y;
                int2 c = (int2)floor(p);
                float2 f = p - (float2)c - 0.5;
                half4 t = LOAD_TEXTURE2D(_ZD_Cells, (uint2)c & 63u);
                uint e = (uint)round(t.g * 255.0), ca = (uint)round(t.a * 255.0);
                [branch] if (!body && _ZD_Look2.x > 0.5 && d > 0.6 && (ca & 1u) != 0u && y < t.a * 8.0 - 0.10)
                {
                    // the white glow, only on walls with the Level 0 print: never on the Relay, a prop, a doorsill or a shut door. A wall is drawn on this cell's side behind the surface, the surface
                    // lies on that side, and not in the doorway it may have
                    float2 pg = p - 0.5;
                    int2 cg = (int2)floor(pg);
                    float2 fg = pg - (float2)cg;
                    float d00 = LOAD_TEXTURE2D(_ZD_Cells, (uint2)cg & 63u).b, d10 = LOAD_TEXTURE2D(_ZD_Cells, (uint2)(cg + int2(1, 0)) & 63u).b;
                    float d01 = LOAD_TEXTURE2D(_ZD_Cells, (uint2)(cg + int2(0, 1)) & 63u).b, d11 = LOAD_TEXTURE2D(_ZD_Cells, (uint2)(cg + int2(1, 1)) & 63u).b;
                    float dark = lerp(lerp(d00, d10, fg.x), lerp(d01, d11, fg.x), fg.y);
                    uint wb = nw.x > 0.5 ? 32u : nw.x < -0.5 ? 16u : nw.z > 0.5 ? 128u : nw.z < -0.5 ? 64u : 0u;
                    float to = abs(nw.x) > 0.5 ? wp.x - _ZD_Origin.x : wp.z - _ZD_Origin.y;
                    to = abs(frac(to / _ZD_Origin.z + 0.5) - 0.5) * _ZD_Origin.z;
                    float on = (e & wb) != 0u ? (1.0 - smoothstep(0.22, 0.30, to)) * smoothstep(0.05, 0.12, y) : 0.0;
                    [branch] if (on > 0.0 && (e & (wb >> 4u)) != 0u)
                    {
                        uint2 gt = (uint2)c & 63u;
                        float4 mid = LOAD_TEXTURE2D(_ZD_Gaps, gt) * 3.0 - 1.5, wide = LOAD_TEXTURE2D(_ZD_Gaps, gt + uint2(0u, 64u)) * 1.5;
                        float4 pick = float4(wb == 16u ? 1.0 : 0.0, wb == 32u ? 1.0 : 0.0, wb == 64u ? 1.0 : 0.0, wb == 128u ? 1.0 : 0.0);
                        float lat = (abs(nw.x) > 0.5 ? f.y : f.x) * _ZD_Origin.z;
                        if (y < 2.2 && abs(lat - dot(mid, pick)) < dot(wide, pick)) on = 0.0;
                    }
                    o = ZdGlow(o, d, wp, nw, dark * on, mpp);
                    glows = dark * on * smoothstep(0.60, 0.90, d);
                }
                return ZdLevels(o.g).xxx;
            }

            // the same at the middle of a pixel of the strip, over the pixel's whole width; where the paper is gone it is plain black, as the picture is. raw the depth seen there; ra is for the tuning
            // page, which reads its finished picture instead (build_tuner.py)
            float ZdBw(float l, float loss, float2 p, float3 w, float3 ns, float2 uv, float raw, float2 wide, float ra, out float glows)
            {
                glows = 1.0;
                [branch] if (ZdIsBare(ZdDistortUV(uv), raw)) return ZdLevels((half)(l * (1.0 - _ZD_BareOn.y)));
                return dot((float3)ZdPicture((half)l, loss, p, w, ns, uv, wide, false, glows), kZdW);
            }

            // loss: the cell's, for the grey's curve; even: how nearly the surface lies along the model's axes (a slanted face would draw the pixels out)
            half3 ZdScreen(half3 c0, half gk, float loss, float3 wp, float3 ns, float even, float2 px, float depth, bool body, float2 uv, float2 jx, float2 jy, float2 mpp, float mm, float mw,
                           float k0, float sg, float lim, out float4 tvA, out float3 tvB)
            {
                float3 C = _WorldSpaceCameraPos;
                float2 ps = _ZD_Size.xy;
                float P0 = _ZD_Edge.x, s1080 = max(1.0, ps.y / 1080.0), ck = _ZD_Look.z;
                float2 back = ns.xz * _ZD_Style.y, pp = (wp.xz + back - _ZD_Origin.xy) / _ZD_Origin.z;
                // metres inside the black and white, and whether a whole square is on its way over here: then the three zones run over all of it
                float turn = 0.0, xP = 9.0;
                if (!body) xP = ZdFieldAt(pp, wp.y - _ZD_Look2.y, back, turn);
                float k = log2(max(_ZD_Edge.z * s1080 * mm, 0.025) / 0.025), o = floor(k);
                tvA = float4(uv, mpp); tvB = float3(0.025 * exp2(o), smoothstep(0.50, 0.95, k - o), P0 - xP);      // (the grey part's faint lines up the walls keep to the screen's own fineness)

                // half the strip's width and how far its edges wander (m); a pixel's size never changes, but where they are too small to be told apart on the screen they go in groups, as many across
                // and along as make about 3 to 6 px each way: no dash is ever drawn out on a far floor
                float P = _ZD_TuneB.y;
                float W = lerp(_ZD_Edge.y, 2.4, turn), amp = lerp(_ZD_Edge2.w, _ZD_TuneA.x, turn);
                float2 grp = exp2(clamp(ceil(log2(3.0 * s1080 * mpp / P)), 0.0, 7.0));
                float gmax = max(grp.x, grp.y);
                gZdState = xP > 0.0 ? 4.0 : 0.0;
                [branch] if (body || abs(xP) > W + 1.2 * amp + 0.4 * turn + 2.2 * P * gmax) return xP > 0.0 ? (half3)gk : c0;

                // on the floor and the ceiling the lamps point away from the eye, as they stand upright on the walls: all of them the same way, along whichever of the model's two axes the player looks
                // (it changes only once they have turned well past the middle, by tiles of 2 x 2 pixels within half a second)
                bool sw = false;
                [branch] if (abs(ns.y) > 0.5)
                {
                    int2 tl = (int2)floor(uv / (2.0 * P));
                    sw = (ZdH3((uint)tl.x, (uint)tl.y, 71u) < _ZD_Edge5.z ? _ZD_Edge5.y : 1.0 - _ZD_Edge5.y) > 0.5;
                    if (sw) { uv = uv.yx; jx = jx.yx; jy = jy.yx; grp = grp.yx; }
                }
                // the glass stands out of the wall (SlotBed.hlsl's relief), so the eye's ray meets it a little further on (not where it lies flat to the eye: the relief would draw the lamps out)
                float3 tx = ZdStep(float2(1, 0), ns, sw), ty = ZdStep(float2(0, 1), ns, sw), V = normalize(C - wp);
                float3 ve = float3(dot(V, tx), dot(V, ty), max(dot(V, ns), 0.05));
                float px1 = P / lerp(mm, mw, 0.6);
                float2 q = uv / P;
                float deep = _ZD_TuneC.y * smoothstep(9.0, 20.0, px1) * smoothstep(0.35, 0.65, ve.z);
                [branch] if (deep > 0.0) q = BedRelief(q, ve, deep, BedLod(px1));

                // which pixel (or group), where its middle is, and where that lies on the screen (two steps from where the first ended: every point of it reads the very same spot)
                float2 ci = BedCell(q);
                float2 cen = float2(ci.x + 0.5, (ci.y + 0.5 - 0.5 * fmod(abs(ci.x), 2.0)) * BED_V) * P;
                if (gmax > 1.5) { ci = floor(q / grp); cen = (ci + 0.5) * grp * P; }
                float2 dc = cen - uv;
                float det = jx.x * jy.y - jx.y * jy.x;
                det = abs(det) < 1e-12 ? 1e-12 : det;
                float2 toC = float2(jy.y * dc.x - jy.x * dc.y, -jx.y * dc.x + jx.x * dc.y) / det;
                [unroll] for (int it = 0; it < 2; it++)
                {
                    float3 rq = ComputeWorldSpacePosition(ZdDistortUV((px + toC) / ps), depth, UNITY_MATRIX_I_VP) - C;
                    float2 uq = ZdSurfUV(C + rq * (k0 / (sg * max(sg * dot(rq, ns), lim))), ns);
                    float2 e2 = cen - (sw ? uq.yx : uq);
                    toC += float2(jy.y * e2.x - jy.x * e2.y, -jx.y * e2.x + jx.x * e2.y) / det;
                }
                float2 st = floor((px + toC) * 4.0 + 0.5) * 0.25;
                float3 wc = wp + ZdStep(dc, ns, sw);
                float turnC, xC = ZdFieldAt((wc.xz + back - _ZD_Origin.xy) / _ZD_Origin.z, wc.y - _ZD_Look2.y, back, turnC);
                // a middle past a wall reads the other side's number: between squares it changes by at most 11 m in 3, so a jump is a wall
                if (abs(xC - xP) > 4.5 * length(dc) + 0.05) { xC = xP; turnC = turn; }
                turn = turnC; W = lerp(_ZD_Edge.y, 2.4, turn); amp = lerp(_ZD_Edge2.w, _ZD_TuneA.x, turn);      // one for the whole pixel

                // which of the five it is. The strip's edges wander as a coastline does (three sizes of noise, on the surface), and the pixels at them draw anew now and then, each at its own
                // moment (every 1.3 to 3 s), so one goes over here and one comes back there: the edge is alive
                uint ux = (uint)(int)ci.x, uy = (uint)(int)ci.y;
                float a1 = ZdH3(ux, uy, 51u), a2 = ZdH3(ux, uy, 52u);
                float h = ZdH3(ux, uy, 600u + (uint)(_ZD_TuneB.x * ck * (0.33 + 0.42 * a1) + a2 * 9.0)) * 2.0 - 1.0;
                float bay = _ZD_TuneA.y;
                float coast = clamp(1.05 * ZdVn(wc / bay, 11u) + 0.60 * ZdVn(wc / (0.35 * bay), 15u) + 0.38 * ZdVn(wc / (0.13 * bay), 19u), -1.0, 1.0);
                float x = xC + amp * coast + lerp(1.3 * P * sqrt(grp.x * grp.y), 0.26, turn) * h;
                float wob = 0.20 * W * min(1.0, amp / (0.4 * W + 1e-3)) * ZdVn(wc / (0.39 * bay) + 7.3, 23u);
                float is = x < -W ? 0.0 : x < _ZD_TuneA.z * W + wob ? 1.0 : x < _ZD_TuneA.w * W + wob ? 2.0 : x < W ? 3.0 : 4.0;
                gZdState = is;
                [branch] if (is < 0.5) return c0;
                [branch] if (is > 3.5) return (half3)gk;

                // the picture at each lamp's middle (of a black and white pixel: at its own), and what is round it, 10 cm away: the print's contrast doubled (what stands in front of the wall there does
                // not count)
                float lamp = gmax > 1.5 || is > 2.5 ? 0.0 : clamp(floor(frac(q.x) * 3.0), 0.0, 2.0) - 1.0;
                float2 sl = st + float2(jy.y, -jx.y) * (lamp * P / 3.0 / det);
                float3 cm = float3(0.0, 0.0, 0.0), cB = cm;
                float ra = gmax > 1.5 ? 1.2 * s1080 : (is > 2.5 ? 0.26 : 0.14) * px1, rb = clamp(0.10 / mm, 4.0, 48.0);
                [unroll] for (int i = 0; i < 5; i++) cm += SAMPLE_TEXTURE2D_X_LOD(_BlitTexture, sampler_LinearClamp, (sl + kZdTap[i] * ra) / ps, 0).rgb * 0.2;
                [unroll] for (int m = 1; m < 5; m++) cB += SAMPLE_TEXTURE2D_X_LOD(_BlitTexture, sampler_LinearClamp, (st + kZdTap[m] * rb) / ps, 0).rgb * 0.25;
                float rawC = SampleSceneDepth(ZdDistortUV(st / ps));
                #if !UNITY_REVERSED_Z
                    rawC = lerp(UNITY_NEAR_CLIP_VALUE, 1.0, rawC);
                #endif
                float3 pC = ComputeWorldSpacePosition(ZdDistortUV(st / ps), rawC, UNITY_MATRIX_I_VP);
                float2 at = st;                                                   // where the pixel's middle is seen; hidden behind something: this very place
                if (abs(dot(pC - wp, ns)) > 0.03 + 0.012 * length(wp - C)) { cm = (float3)c0; cB = cm; at = px; rawC = depth; }
                float l0 = max(dot(cm, kZdW), 1e-5);
                cB = clamp(cB, 0.5 * cm, 2.0 * cm + 1e-4);                        // (a lamp or a shadow's edge beside it is no print)
                cm = max(cB + (cm - cB) * _ZD_TuneB.z, 0.12 * cB);
                float lC = max(dot(cm, kZdW), 1e-5), lB = max(dot(cB, kZdW), 1e-5), gr = 1.0;
                [branch] if (_ZD_Look.x > 0.5 && loss > 0.15) gr = clamp((float)ZdGrey((half)lB, loss, st / ps) / lB, 0.05, 3.0);      // the grey's curve

                // the glass over it, as modelled and baked; none on a slanted face, nor on the narrow sides of the lamps in the ceiling (upright faces just under it that are no wall: a wall lies along
                // the cells' lines)
                SlotBed b = BedAtSlant(q, jx / P, jy / P);
                float wallOff = abs(frac(dot(wp.xz - _ZD_Origin.xy, abs(ns.xz)) / _ZD_Origin.z + 0.5) - 0.5) * _ZD_Origin.z;
                float glass = even > 0.9 ? 1.0 : 0.0;
                if (abs(ns.y) < 0.5 && wallOff > 0.25 && wp.y > _ZD_Look2.y + LOAD_TEXTURE2D(_ZD_Cells, (uint2)(int2)floor(pp) & 63u).a * 8.0 - 0.20) glass = 0.0;
                b.lit = lerp(BED_F, b.lit, glass); b.cov = lerp(float3(0.147, 0.147, 0.147), b.cov, glass); b.n *= glass;

                // its light: the place's own colours; or red, green and blue, all three lit alike; or black and white
                float glow = _ZD_Edge2.y, Ys = lB;                                // (and the phosphor's own little light: the strip reads in the dark)
                float3 E;
                if (is < 1.5) E = max(lC + (cm - lC) * 1.25, 0.0) * (1.0 + glow / lB);
                else if (is < 2.5) E = float3(1.0, 1.0, 1.0) * (1.15 * lC * lerp(1.0, gr, 0.5) * (1.0 + 1.5 * glow / lB));
                else
                {
                    // Red 12-20 11:3x: the black and white should follow what the black and white wall really shows there, as the colours do, and be no regular pattern: 「相当于彩色部分的逻辑，but对应的
                    // 是黑白的」. So the pixel is the black and white picture at its own middle: black on a black wall, white in an arrow, the floor's grey on the floor; the print's contrast doubled, as it
                    // is in the own colours, and raised by _ZD_TuneB.w
                    float own, w = ZdBw(l0, loss, (wc.xz + back - _ZD_Origin.xy) / _ZD_Origin.z, wc, ns, at / ps, rawC, max(mpp, 0.5 * P * grp), ra, own);
                    w = lerp(min(w * lC / l0 * pow(lC / lB, 3.0 * _ZD_TuneB.w), max(w, 0.67)), w, own);      // (a print that glows by itself is black and white enough)
                    E = float3(1.0, 1.0, 1.0) * (w + 0.08 * glow * min(lC / lB, 2.0));
                    Ys = max(lB * gr, 0.22 * w);                                  // (an arrow is a small thing: its lamps may stand out)
                }
                // alive: the signal is never quite still, every lamp breathes a little, a few flare, a soft bar of light climbs through all of it (2 m apart, 1 m a second)
                uint ul = (uint)(int)floor(q.x) * 3u + (uint)clamp(floor(frac(q.x) * 3.0), 0.0, 2.0);
                float b1 = ZdH3(ul, uy, 53u), b2 = ZdH3(ul, uy, 54u);
                float life = BedLife(ck, b1, b2, ZdH3(ul, uy, 80u + (uint)(int)BedRound(ck, b2)), dot(wp, float3(0.19, 0.50, 0.13)) - 0.5 * ck) * (0.95 + 0.10 * ZdH3(ux, uy, 200u + (uint)(ck * 15.0)));
                E *= max(1.0 + _ZD_TuneC.w * (life - 1.0), 0.05);
                // it goes through the lamps, its mean kept; the grille is black. (The step from a lamp to the grille at most .32, .20 while a whole square turns: ITU-R BT.1702 counts patterns over a
                // quarter of the screen; from the picture itself, not from the lamps' breathing: the grille never moves)
                float Yv = dot(E, kZdW), covs = b.cov.r + b.cov.g + b.cov.b;
                float s = min(1.0, _ZD_TuneC.x * lerp(0.32, 0.20, turn) * BED_F / max(Ys, 1e-4));
                float3 v = E * (1.0 + s * (b.lit / BED_F - 1.0)), tint = float3(1.0, 1.0, 1.0);
                [branch] if (is > 1.5 && is < 2.5 && gmax > 1.5)
                {
                    // far away a group is all red, all green or all blue, in turn: the coloured zone stays coloured, its pixels as small on the screen as they were
                    uint rgb = (uint)((int)ci.x + 3000000) % 3u;
                    tint = rgb == 0u ? float3(2.05, 0.58, 0.52) : rgb == 1u ? float3(0.45, 1.38, 0.50) : float3(0.62, 0.72, 2.20);
                    v *= tint;
                }
                else if (is > 1.5 && is < 2.5)
                {
                    tint = BedTint(b.cov, E, Yv, 1.0 - saturate(s * 1.2));
                    v = lerp(v, dot(v, kZdW) * tint, saturate(covs * 2.0) * (1.0 - 0.30 * smoothstep(0.60, 1.0, saturate(b.lit / max(covs, 1e-3)))));
                }
                // and answers to the lamps of the rooms round it, to the Relay's light, and to a soft light from above
                float3 nb = normalize(float3(b.n * 1.25, sqrt(clamp(1.0 - dot(b.n, b.n), 0.05, 1.0))));
                float rel, spec, nn = 0.0, nd = 0.0, sky = 0.0;
                ZdBedLights(wp, ns, tx, ty, ve, nb, b.ao, rel, spec);
                BedLight(nb, float3(-0.62, 0.26, 0.74), ve, 1.0, nn, nd, sky);
                spec += sky * 1.3 * Yv / (Yv + 0.02);
                v *= 1.0 + (clamp(rel, 0.25, 1.9) - 1.0) * 0.85 * glass;
                if (is > 2.5) spec *= 0.08 + 0.92 * Yv / (Yv + 0.05);               // (a black and white pixel is as dark as the wall there: its glass may not light it up)
                v += _ZD_TuneC.z * spec * glass * (0.15 * covs + 0.015) * (1.0 + 5.0 * Yv) * b.ao * (1.0 + (tint - 1.0) * 0.2);
                return (half3)max(v, 0.0);
            }

            half3 ZdSurface(half3 c0, half l, half gk, float loss, float3 wp, float3 n, float2 px, float depth, bool body, out float3 ns, out float4 tvA, out float3 tvB)
            {
                tvA = 0.0; tvB = float3(1.0, 0.0, 99.0);
                float3 C = _WorldSpaceCameraPos;
                float d0 = length(wp - C);
                ns = ZdSnap(n);

                // how far one pixel reaches on that plane, along its two axes (from the rays, so a depth edge does not disturb it)
                float2 ps = _ZD_Size.xy;
                float3 r0 = wp - C;
                float3 rx = ComputeWorldSpacePosition(ZdDistortUV((px + float2(1, 0)) / ps), depth, UNITY_MATRIX_I_VP) - C;
                float3 ry = ComputeWorldSpacePosition(ZdDistortUV((px + float2(0, 1)) / ps), depth, UNITY_MATRIX_I_VP) - C;
                float k0 = dot(r0, ns);
                float sg = k0 < 0.0 ? -1.0 : 1.0;
                k0 = sg * max(abs(k0), 1e-3);
                float dx = dot(rx, ns), dy = dot(ry, ns);
                float lim = 0.02 * d0;
                dx = sg * max(sg * dx, lim); dy = sg * max(sg * dy, lim);
                float2 uv = ZdSurfUV(wp, ns);
                float2 jx = ZdSurfUV(C + rx * (k0 / dx), ns) - uv;   // d(uv) for one pixel to the right
                float2 jy = ZdSurfUV(C + ry * (k0 / dy), ns) - uv;   // and one up or down
                float2 mpp = float2(length(float2(jx.x, jy.x)), length(float2(jx.y, jy.y)));   // metres a pixel along u and v
                mpp = clamp(mpp, 1e-5, 0.5);

                float mm = sqrt(mpp.x * mpp.y), mw = max(mpp.x, mpp.y);
                return ZdScreen(c0, gk, loss, wp, ns, abs(dot(n, ns)), px, depth, body, uv, jx, jy, mpp, mm, mw, k0, sg, lim, tvA, tvB);
            }

            // S1: the set's snow and its lines on the surfaces, past the line and stronger toward the Relay; drawn last, over the white glow too, so every
            // wall of the drained part carries it. a: the surface's uv and the metres a pixel covers; b: the weave's pitch, its cross-fade, the path distance
            half3 ZdSurfTv(half3 c, float4 a, float3 b)
            {
                float P0 = _ZD_Edge.x;
                [branch] if (_ZD_Edge4.x < 0.5 || b.z >= P0) return c;
                const float base = 0.6 / 1024.0;
                float r = smoothstep(P0, _ZD_Edge4.y, b.z);
                float3 p = sqrt(max((float3)c, 0.0));
                float q0 = dot(p, kZdW);
                // fine grains as wide as high on the surface (Red 12-20 01:1x: nothing drawn out), 1.3 to 2.6 px on the screen, blurred along the row as a set's are, a random phase a row, a new field 30
                // times a second
                float2 cs = float2(1.0, 1.0) * (base * exp2(ceil(log2(max(1.3 * _ZD_Ink.z * max(1.0, _ZD_Size.y / 1080.0) * sqrt(a.z * a.w), base) / base))));
                uint f30 = (uint)(_ZD_Look.z * _ZD_Ink.w + 0.5);
                uint row = (uint)(int)floor(a.y / cs.y);
                float cx = a.x / cs.x + ZdH3(row, 11u, f30) * 8.0;
                uint ix = (uint)(int)floor(cx);
                float nz = lerp(ZdH3(ix, row, f30), ZdH3(ix + 1u, row, f30), frac(cx));
                // the lines up the wall: the weave's own pitch, so they meet the threads of the boundary
                float ln = lerp(cos(6.2831853 * a.x / b.x), cos(6.2831853 * a.x / (2.0 * b.x)), b.y);
                float sv = 0.5 + 0.5 * ln;
                float amp = min(_ZD_Edge4.z * r, 0.02 / max(q0, 1e-3));
                p += (nz - 0.5) * 2.0 * amp * (1.0 - 0.6 * r * sv);
                float sd = min(_ZD_Edge4.w * r, max(0.0064 * r, 0.026 * q0));
                p += sd * (1.0 - 2.0 * sv);
                p = saturate(p);
                return (half3)(p * p);
            }

            half4 Frag(Varyings input) : SV_Target
            {
                UNITY_SETUP_STEREO_EYE_INDEX_POST_VERTEX(input);
                half4 col = SAMPLE_TEXTURE2D_X_LOD(_BlitTexture, sampler_PointClamp, input.texcoord, 0);
                float2 px = input.texcoord * _ZD_Size.xy, suv = ZdDistortUV(input.texcoord);
                // the phone in the hand is no part of the place (and in no depth texture): it is left as it is
                float hand = 0.0;
                [branch] if (_ZD_HandOn > 0.5) hand = SAMPLE_TEXTURE2D_LOD(_ZD_Hand, sampler_PointClamp, suv, 0).r;
                [branch] if (_ZD_Origin.w < 0.5 || hand > 0.5) return col;

                float3 wp, n;
                float depth;
                ZdSurfaceAt(suv, wp, n, depth);
                float2 p = (wp.xz + n.xz * _ZD_Style.y - _ZD_Origin.xy) / _ZD_Origin.z;
                int2 c = (int2)floor(p);
                float2 f = p - (float2)c - 0.5;
                bool body = ZdIsBody(suv, depth);
                // nothing of it here: this square and those the pixel leans toward are still the real place (or lie outside the tables)
                int2 s = int2(f.x >= 0.0 ? 1 : -1, f.y >= 0.0 ? 1 : -1);
                float2 off = abs((float2)c - _ZD_Window.xy);
                [branch] if (max(off.x, off.y) > _ZD_Window.z) return col;
                [branch] if (!body && min(min(ZdPathCell(c), ZdPathCell(c + int2(s.x, 0))), min(ZdPathCell(c + int2(0, s.y)), ZdPathCell(c + s))) > _ZD_Edge.x + 3.9) return col;

                half4 t = LOAD_TEXTURE2D(_ZD_Cells, (uint2)c & 63u);
                uint e = (uint)round(t.g * 255.0);
                float d0 = t.r, d = d0;
                if ((e & 1u) != 0u) d += smoothstep(0.0, 0.5, f.x) * 0.5 * (CellLoss(c + int2(1, 0)) - d0);
                if ((e & 2u) != 0u) d += smoothstep(0.0, 0.5, -f.x) * 0.5 * (CellLoss(c + int2(-1, 0)) - d0);
                if ((e & 4u) != 0u) d += smoothstep(0.0, 0.5, f.y) * 0.5 * (CellLoss(c + int2(0, 1)) - d0);
                if ((e & 8u) != 0u) d += smoothstep(0.0, 0.5, -f.y) * 0.5 * (CellLoss(c + int2(0, -1)) - d0);
                d = body ? _ZD_Edge6.z : saturate(d);

                half l = dot(col.rgb, half3(0.2126h, 0.7152h, 0.0722h));
                float3 nw, tvB;
                float4 tvA;
                col.rgb = ZdSurface(col.rgb, l, l, d, wp, n, px, depth, body, nw, tvA, tvB);
                [branch] if (gZdState < 3.5) return col;

                // the black and white picture itself; where the paper is gone there is nothing to glow or to point: plain black
                [branch] if (!body && ZdIsBare(suv, depth)) { col.rgb = ZdLevels(l * (1.0 - _ZD_BareOn.y)); return col; }
                float glows;
                col.rgb = ZdPicture(l, d, p, wp, nw, input.texcoord, tvA.zw, body, glows);
                col.rgb = ZdSurfTv(col.rgb, tvA, tvB);
                return col;
            }
            ENDHLSL
        }

        // the Relay's renderers once more: how far from the eye
        Pass
        {
            Name "WarnBody"
            ZWrite On ZTest LEqual Cull Off

            HLSLPROGRAM
            #pragma exclude_renderers gles3 webgpu
            #pragma vertex BodyVert
            #pragma fragment BodyFrag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            float4x4 _ZD_BodyVP;
            struct BodyIn { float4 positionOS : POSITION; };
            struct BodyOut { float4 positionCS : SV_POSITION; float eye : TEXCOORD0; };

            BodyOut BodyVert(BodyIn i)
            {
                BodyOut o;
                o.positionCS = mul(_ZD_BodyVP, mul(UNITY_MATRIX_M, float4(i.positionOS.xyz, 1.0)));
                o.eye = o.positionCS.w;
                return o;
            }

            float4 BodyFrag(BodyOut i) : SV_Target { return float4(i.eye, 0.0, 0.0, 0.0); }
            ENDHLSL
        }

        // (after it, below: 3 and 4, the walls coming off)
        // the raised phone, where it is on the screen (its own view and projection: FrontRoomsPhoneBody)
        Pass
        {
            Name "WarnHand"
            ZWrite Off ZTest Always Cull Off

            HLSLPROGRAM
            #pragma exclude_renderers gles3 webgpu
            #pragma vertex HandVert
            #pragma fragment HandFrag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            struct HandIn { float4 positionOS : POSITION; };
            float4 HandVert(HandIn i) : SV_POSITION { return TransformObjectToHClip(i.positionOS.xyz); }
            float4 HandFrag() : SV_Target { return float4(1.0, 1.0, 1.0, 1.0); }
            ENDHLSL
        }

        // the bare board and the paper's back: their eye depth
        Pass
        {
            Name "WarnBare"
            ZWrite On ZTest LEqual Cull Back

            HLSLPROGRAM
            #pragma exclude_renderers gles3 webgpu
            #pragma vertex BareVert
            #pragma fragment BareFrag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            float4x4 _ZD_BodyVP;
            struct BareIn { float4 positionOS : POSITION; };
            struct BareOut { float4 positionCS : SV_POSITION; float eye : TEXCOORD0; };
            BareOut BareVert(BareIn i) { BareOut o; o.positionCS = mul(_ZD_BodyVP, mul(UNITY_MATRIX_M, float4(i.positionOS.xyz, 1.0))); o.eye = o.positionCS.w; return o; }
            float4 BareFrag(BareOut i) : SV_Target { return float4(i.eye, 0.0, 0.0, 0.0); }
            ENDHLSL
        }

        // paper still on such a wall, in front of them: the same below 0
        Pass
        {
            Name "WarnPaper"
            ZWrite On ZTest LEqual Cull Back

            HLSLPROGRAM
            #pragma exclude_renderers gles3 webgpu
            #pragma vertex PaperVert
            #pragma fragment PaperFrag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            float4x4 _ZD_BodyVP;
            struct PaperIn { float4 positionOS : POSITION; };
            struct PaperOut { float4 positionCS : SV_POSITION; float eye : TEXCOORD0; };
            PaperOut PaperVert(PaperIn i) { PaperOut o; o.positionCS = mul(_ZD_BodyVP, mul(UNITY_MATRIX_M, float4(i.positionOS.xyz, 1.0))); o.eye = o.positionCS.w; return o; }
            float4 PaperFrag(PaperOut i) : SV_Target { return float4(-i.eye, 0.0, 0.0, 0.0); }
            ENDHLSL
        }
    }
}
