// The whole screen round the Relay, after FrontRooms/WarnSurface has drawn the black and white on the surfaces (FrontRoomsWarnLook.Screen.cs drives both):
//   1. once the player stands wholly in the black and white, the screen itself grows old from the bottom up, pixel by pixel, into a black and white tube, and stays one; leaving, it turns new again
//      from the top, twice as fast. Red 12-19 23:5x: 「我不希望你从中间向四周过渡，而是可以从屏幕的底部向上...每一个像素都在老化变旧，然后变成那个时代的那种显像管...而不是一闪而过的一个 motion design」. Its pixels are the
//      strip's on the walls (FrontRoomsSlotBed.hlsl), finer, in the same order: the picture's own colours, red green and blue, black and white, then the tube's lines;
//   2. the nearer the Relay, the more the picture lies on the pane of the caught TV (the interaction line's, option d v2), flat at 18 m, .8 of it at 3 m;
//   3. from about 20 m the lines bend sideways a little at the picture's sides, as a set's do with its hum; the middle 35 % stays still, so the way can be read.
// It never says where the Relay is, only that it is near: always the whole width (RULES 11). Uniforms:
//   _Screen   x the old screen's fine grain, z the bend's amplitude at the sides (uv), w the clock (s, wraps at 600)
//   _AgeW     x the ageing clock (s; below 0 none), y how much later the top begins than the bottom (s), z one pixel's life (s), w how far their beginnings scatter (s)
//   _AgeA     x a triad's width (px at 1080 rows), y the bed's depth, z its phosphors' strength, w the relief
//   _AgeB     x the share of dark lamps, y the lines at rest, z how much colour beyond the doors stays, w the greatest step from a lamp's light to the grille (linear; ITU-R BT.1702)
//   _AgeC     x the lines' period at rest (px at 1080 rows), y the clock at which all is old, z how far a triad shows one light, w how far apart the white and the black pixels are
//   _AgeL0..3 the lamps near the player, as the glass sees them: xyz toward the lamp (right, up, out of the screen), w how strong
//   _Tube     x the pane's amount T 0..1; every term grows with T as the caught TV's does from FrontRoomsWarnLook.TubeNow on, so the catch is no jump
//   _TubeU    at T = 1: x the rim's height (frame heights), y corner radius, z bow, w the dark margin round the raster (half heights)
//   _TubeV    at T = 1: x falloff, y the glass's grey (perceptual), z the unlit rim's grey, w the rim light
//   _TubeX    at T = 1: x the room's reflection in the glass, y the raster's halation into the rim, z the shadow along the raster's edge
// Everything works in a gamma-2 "perceptual" space (sqrt of the linear buffer), as a TV's luma does, and goes back squared. No keywords; the branches are on uniforms.
Shader "Hidden/FrontRooms/WarnScreen"
{
    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" }
        ZWrite Off Cull Off ZTest Always Blend Off

        Pass
        {
            Name "WarnScreen"

            HLSLPROGRAM
            #pragma target 3.5
            #pragma exclude_renderers gles3 webgpu
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"
            #include "Packages/com.unity.render-pipelines.core/Runtime/Utilities/Blit.hlsl"
            #include "FrontRoomsSlotBed.hlsl"

            float4 _ZD_Size;        // the picture: width, height and their inverses (px)
            float4 _Screen, _AgeW, _AgeA, _AgeB, _AgeC, _AgeL0, _AgeL1, _AgeL2, _AgeL3, _Tube, _TubeU, _TubeV, _TubeX;

            float H3(uint x, uint y, uint f)
            {
                uint h = (x * 1597334673u) ^ (y * 3812015801u) ^ (f * 2798796415u);
                h ^= h >> 16; h *= 0x7feb352du;
                h ^= h >> 15; h *= 0x846ca68bu;
                h ^= h >> 16;
                return (float)h * (1.0 / 4294967296.0);
            }

            // the tube's face: a rounded box whose sides bow outward a little (the caught TV's SdTube)
            float SdTube(float2 p, float2 b, float r, float bow)
            {
                float2 a = saturate(abs(p) / max(b, 1e-5));
                float2 be = b + bow * (1.0 - a.yx * a.yx);
                float2 q = abs(p) - be + r;
                return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
            }

            // ---- the pane (d v2, 12-19 23:0x; FrontRoomsTubePane, one block for any full-screen pass): the frame is a real sheet of glass
            // seen from a camera on its axis; bulge 0 = flat (the frame itself, exactly), 1 = a tube's face: its middle swells toward the
            // viewer, its rim stays. q: this pixel in frame half heights (x right, y up); size: the rim's height in frame heights.
            // Out: n -1..1 on the pane (what the picture is fixed to), N the glass's normal, V toward the eye, P the point (half heights).
            #define PANE_TAN 0.3443                    // the eye's half field of view (38 degrees)
            #define PANE_SAGX 0.2235                   // the swell across and up, in half heights (38 and 12 mm on a 340 mm high glass)
            #define PANE_SAGY 0.0706
            void TubePane(float2 q, float aspect, float bulge, float size, out float2 n, out float3 N, out float3 V, out float3 P)
            {
                float dist = 1.0 / (PANE_TAN * size);
                float2 r = q * PANE_TAN;               // the ray: (r.x, r.y, -1) s from (0, 0, dist)
                float a = bulge * PANE_SAGX / (aspect * aspect), b = bulge * PANE_SAGY;
                float top = dist - bulge * (PANE_SAGX + PANE_SAGY);
                float k = a * r.x * r.x + b * r.y * r.y;
                float s = 2.0 * top / (1.0 + sqrt(max(1.0 - 4.0 * k * top, 0.0)));
                P = float3(r * s, dist - s);
                n = P.xy / float2(aspect, 1.0);
                N = normalize(float3(2.0 * a * P.x, 2.0 * b * P.y, 1.0));
                V = normalize(float3(-r, 1.0));
            }
            // a light of the room mirrored in it: c its middle (half heights, z toward the viewer) and brightness, h its half size, wall 0 ceiling 1 wall, softness
            float PaneLight(float3 P, float3 R, float4 c, float4 h)
            {
                float2 l; float ok;
                if (h.z < 0.5) { float t = (c.y - P.y) / max(R.y, 1e-4); ok = step(1e-3, R.y); l = (P.xz + R.xz * t - c.xz) / h.xy; }
                else { float t = (c.z - P.z) / max(R.z, 1e-4); ok = step(1e-3, R.z); l = (P.xy + R.xy * t - c.xy) / h.xy; }
                float2 e = smoothstep(1.0 + h.w, 1.0 - h.w, abs(l));
                return ok * e.x * e.y * c.w;
            }
            // the room in the glass, linear: a square ceiling lamp, a lit doorway, a little of everything else; about 4 % head on
            float PaneRoom(float3 P, float3 N, float3 V)
            {
                float3 R = reflect(-V, N);
                float fr = 0.04 + 0.96 * pow(1.0 - saturate(dot(N, V)), 5.0);
                float env = PaneLight(P, R, float4(-4.4, 7.4, 8.8, 5.0), float4(1.76, 1.76, 0.0, 0.22))
                          + PaneLight(P, R, float4(7.9, -2.6, 20.0, 0.95), float4(2.65, 6.2, 1.0, 0.30)) + 0.10 * saturate(0.5 + 0.5 * R.y);
                return fr * env;
            }

            // ---- the ageing screen
            static const float3 kW = float3(0.2126, 0.7152, 0.0722);
            float VN(float2 p, uint f)                       // smooth noise: the patches wear comes in
            {
                float2 i = floor(p), t = p - i;
                t = t * t * (3.0 - 2.0 * t);
                uint x = (uint)(int)i.x, y = (uint)(int)i.y;
                return lerp(lerp(H3(x, y, f), H3(x + 1u, y, f), t.x), lerp(H3(x, y + 1u, f), H3(x + 1u, y + 1u, f), t.x), t.y);
            }
            float PicY(float2 px) { return max(dot(SAMPLE_TEXTURE2D_X_LOD(_BlitTexture, sampler_LinearClamp, px / _ZD_Size.xy, 0).rgb, kW), 0.0); }

            float3 Pic(float2 px) { return max(SAMPLE_TEXTURE2D_X_LOD(_BlitTexture, sampler_LinearClamp, px / _ZD_Size.xy, 0).rgb, 0.0); }

            float3 AgeScreen(float3 c, float2 uv0)
            {
                float2 res = _ZD_Size.xy;
                float k0 = res.y / 1080.0, clock = _AgeW.x;
                float P = _AgeA.x * k0;
                float2 px = uv0 * res, q = px / P, id = BedCell(q);
                float2 cc = float2(id.x + 0.5, (id.y + 0.5 - 0.5 * fmod(abs(id.x), 2.0)) * BED_V) * P;     // the triad's middle, px
                uint ux = (uint)(int)id.x, uy = (uint)(int)id.y;
                float Y = max(dot(c, kW), 0.0);
                float a = 1.0;
                [branch] if (clock < _AgeC.y)
                {
                    // when its life begins: the lower sooner; the edge between those that have begun and those that have not wanders like a coastline, as the strip's on the walls does; lives scatter as
                    // lamps' do (Weibull 4.2); bright things let go last
                    float u = clamp(H3(ux, uy, 31u), 0.001, 0.995);
                    float wb = pow(-log(1.0 - u) / 0.6931472, 1.0 / 4.2) - 1.0;
                    float scat = 0.55 * wb + 2.6 * ((VN(cc / (0.36 * res.y), 43u) - 0.5) + 0.58 * (VN(cc / (0.13 * res.y), 44u) - 0.5) + 0.37 * (VN(cc / (0.05 * res.y), 45u) - 0.5));
                    float Yl = (PicY(cc) * 2.0 + PicY(cc + float2(-0.5 * P, 0)) + PicY(cc + float2(0.5 * P, 0)) + PicY(cc + float2(0, 0.4 * P)) + PicY(cc - float2(0, 0.4 * P))) / 6.0;
                    float t0 = 0.15 + _AgeW.y * saturate(cc.y / res.y) + _AgeW.w * scat + 0.35 * smoothstep(0.35, 0.90, sqrt(Yl));
                    a = saturate((clock - max(t0, 0.0)) / (_AgeW.z * (0.94 + 0.13 * H3(ux, uy, 32u))));
                }
                [branch] if (a <= 0.0) return c;
                // one pixel's life in the order of the strip on the walls (Red 12-20 01:2x: the real picture's own colours in pixels, then coloured ones, then black and white ones; not a fade, this logic).
                // Every step is taken at once, by the whole pixel
                float opn = smoothstep(0.00, 0.03, a);                                              // 1 it is a pixel: three glass lamps in a black grille, in the picture's own colours
                float phos = smoothstep(0.22, 0.25, a) * (1.0 - smoothstep(0.52, 0.55, a));         // 2 red, green and blue
                float cut = smoothstep(0.52, 0.55, a);                                              // 3 black and white: a pixel is white or black, and one of three lamps may be weak by now
                float run = smoothstep(0.78, 0.82, a);                                              // 4 the grille closes: the lamps of a row become a line
                float calm = smoothstep(0.82, 1.00, a);                                             // 5 the tube comes to rest: fine lines, and a grain that never moves
                float gls = opn * (1.0 - run), worn = cut * (1.0 - run);
                // a tube's triad has one light and colour: the picture at its middle. Nothing of what is drawn runs through the glass, so it is pixels that are seen and not a picture under a net
                float one = _AgeC.z * opn * (1.0 - run);
                [branch] if (one > 0.0)
                {
                    float3 ct = (Pic(cc) * 2.0 + Pic(cc + float2(-0.3 * P, 0)) + Pic(cc + float2(0.3 * P, 0)) + Pic(cc + float2(0, 0.3 * P)) + Pic(cc - float2(0, 0.3 * P))) / 6.0;
                    // but for what stands out against what is round it (the arrows, a lamp's edge): that keeps most of its shape, so the way can be read all the time
                    one *= 1.0 - 0.75 * smoothstep(0.10, 0.30, abs(sqrt(Y) - sqrt(max(dot(ct, kW), 0.0))));
                    c = lerp(c, ct, one);
                    Y = max(dot(c, kW), 0.0);
                }
                float sat = 1.0 - smoothstep(0.22, 0.25, a);
                float hi = max(c.r, max(c.g, c.b)), lo = min(c.r, min(c.g, c.b));
                sat += (1.0 - sat) * _AgeB.z * saturate((hi - lo) / max(hi, 1e-4) * 2.2 - 0.2);      // (the conservative version) what lies beyond the doors keeps its colour
                float3 o = Y + (c - Y) * sat;
                [branch] if (a < 1.0)
                {
                    SlotBed b = BedAt(q, BedLod(P));
                    float covs = b.cov.r + b.cov.g + b.cov.b;
                    float r = 26.0 * k0;                                                              // the light round it
                    float gl = sqrt(PicY(cc - float2(r, 0))), gr = sqrt(PicY(cc + float2(r, 0))), gd = sqrt(PicY(cc - float2(0, r))), gu = sqrt(PicY(cc + float2(0, r)));
                    float Ys = 0.2 * (gl * gl + gr * gr + gd * gd + gu * gu + Y);                     // one blackness for the grille of a whole neighbourhood: no pixel shows as a square
                    float s = min(_AgeA.y * opn * (1.0 - run), _AgeB.w * BED_F / max(Ys, 1e-4));      // a dark picture: whole lamps; a lit wall: fewer
                    float sr = s / max(_AgeA.y, 1e-3);
                    float u3 = H3(ux, uy, 35u), u4 = H3(ux, uy, 36u), dead = H3(ux, uy, 34u) < _AgeB.x ? 1.0 : 0.0;
                    float live = BedLife(_Screen.w, u3, u4, H3(ux, uy, 80u + (uint)(int)BedRound(_Screen.w, u4)), px.y / res.y * 1.4 - 0.45 * _Screen.w);      // alive, as on the walls
                    o *= lerp(1.0, live, 0.7 * gls);
                    // black and white: what the picture is at the pixel's middle, its contrast against what is round it raised: the dark black, the bright white (Red 12-20 11:4x: 「屏幕变老也是」, no random pattern)
                    float m0 = sqrt(Ys), qo = sqrt(max(dot(o, kW), 1e-6)), qv = max(m0 + (qo - m0) * (1.0 + 2.5 * _AgeC.w), 0.0);
                    o *= lerp(1.0, min(qv / qo, 3.0), worn);
                    float3 weak = float3(u3 < 0.45 ? 1 : 0, u3 >= 0.80 ? 1 : 0, u3 >= 0.45 && u3 < 0.80 ? 1 : 0);
                    float loss = worn * (0.34 * dot(weak, b.cov) / max(covs, 1e-3) + 0.16 * u4) * _AgeA.y + worn * 0.8 * dead;
                    o *= (1.0 + s * (b.lit / BED_F - 1.0)) * (1.0 - loss * lerp(0.6, 1.0, saturate(sr))) * (1.0 - 0.07 * opn * (1.0 - run));   // behind the grille the picture is a little dimmer
                    // its three phosphors at the picture's own light; a lamp's edge deeper in colour than its middle
                    float Yo = dot(o, kW);
                    float3 tint = BedTint(b.cov, o, Yo, 1.0 - saturate(sr * 1.4));
                    float core = saturate(b.lit / max(covs, 1e-3));
                    float kc = saturate(phos * _AgeA.z * saturate(covs * 2.0) * (1.12 - 0.42 * smoothstep(0.55, 1.0, core)) * lerp(0.80, 1.0, saturate(sr * 1.3)));
                    o = lerp(o, Yo * tint, kc);
                    // the glass answers to the light: the brighter side of the picture round it, and the lamps near the player
                    [branch] if (gls > 0.0)
                    {
                        float3 n = normalize(float3(b.n * _AgeA.w * 1.25, sqrt(clamp(1.0 - dot(b.n, b.n), 0.05, 1.0))));
                        const float3 v = float3(0, 0, 1);
                        float num = 0.20 * b.ao, den = 0.20, spec = 0.0;
                        BedLight(n, normalize(float3((gr - gl) * 5.0, (gu - gd) * 5.0, 0.55)), v, (gl + gr + gd + gu) * 0.275, num, den, spec);
                        float nn = 0.0, nd = 0.0;
                        BedLight(n, float3(-0.62, 0.26, 0.74), v, 0.8 * Y / (Y + 0.02), nn, nd, spec);             // a soft light on every lamp's shoulder
                        BedLight(n, _AgeL0.xyz, v, _AgeL0.w, num, den, spec);
                        BedLight(n, _AgeL1.xyz, v, _AgeL1.w, num, den, spec);
                        BedLight(n, _AgeL2.xyz, v, _AgeL2.w, num, den, spec);
                        BedLight(n, _AgeL3.xyz, v, _AgeL3.w, num, den, spec);
                        float rel = num / den, kr = gls * lerp(0.45, 1.0, saturate(sr * 1.1));
                        o *= 1.0 + (clamp(rel, 0.25, 1.9) - 1.0) * kr * 0.9;
                        float3 lit = (0.0130 * covs + 0.0028) * rel * (1.0 + (tint - 1.0) * 0.6 * kc) + spec * (0.046 * covs + 0.006) * (1.0 + 7.0 * Y) * b.ao * (1.0 + (tint - 1.0) * 0.2 * kc);
                        o += lit * kr * (1.0 - 0.4 * run);
                    }
                }
                // at rest: lines, thin in the shadows and nearly closed in the lights, and a grain that never moves
                float lp = max(1.0, floor(_AgeC.x * k0 + 0.5));
                float yl = frac(floor(px.y) / lp + 0.5 / lp) - 0.5;
                float wl = 0.60 + 0.22 * saturate(sqrt(Y) * 1.3);
                float3 yk = (yl + float3(-1, 0, 1)) / wl;
                float ln = dot(exp2(-4.0 * yk * yk), float3(1.0, 1.0, 1.0)), mean = 0.5 * sqrt(3.14159265 / 0.6931472) * wl;
                float sl = min(run * (1.0 - calm) * 0.9 + calm * _AgeB.y * 2.2, _AgeB.w / max(Y, 1e-4)) * smoothstep(0.62, 0.80, a);
                float gn = H3((uint)(px.x * 0.5), (uint)(px.y * 0.5), 77u) - 0.5;
                return max(o * (1.0 + sl * (ln / mean - 1.0)) * (1.0 + calm * _Screen.x * gn), 0.0);
            }

            half4 Frag(Varyings input) : SV_Target
            {
                UNITY_SETUP_STEREO_EYE_INDEX_POST_VERTEX(input);
                float2 uv0 = input.texcoord, uv = uv0;
                // where this pixel lies on the pane: the picture is fixed to a convex sheet of glass, its middle nearer to the viewer, its rim where it was
                float asp0 = _ZD_Size.x * _ZD_Size.w;
                float T = _Tube.x, paneSize = lerp(1.0, _TubeU.x, T);
                float2 tw = uv0 * 2.0 - 1.0;                                // -1..1 on the pane
                float3 paneN = float3(0.0, 0.0, 1.0), paneV = paneN, paneP = 0.0;
                float inPic = 1.0;
                [branch] if (T > 0.0)
                {
                    TubePane(float2((uv0.x - 0.5) * asp0, uv0.y - 0.5) * 2.0, asp0, T, paneSize, tw, paneN, paneV, paneP);
                    uv = 0.5 + 0.5 * tw;
                    inPic = step(0.0, uv.x) * step(uv.x, 1.0) * step(0.0, uv.y) * step(uv.y, 1.0);
                }
                // the bend: one cycle a height riding with the hum (0.06 Hz at any point) and a 1.5-cycle ripple drifting down (0.10 Hz: out of the 0.2-0.4 Hz band where a sway sickens most)
                float bend = 0.0;
                [branch] if (_Screen.z > 0.0)
                {
                    float yd = 1.0 - uv.y;
                    float side = smoothstep(0.35, 0.85, abs(uv.x * 2.0 - 1.0));
                    float wave = sin(6.2831853 * (yd + _Screen.w * 0.06)) + 0.4 * sin(6.2831853 * (1.5 * yd - _Screen.w * 0.10) + 1.3);
                    bend = _Screen.z * side * wave * (1.0 / 1.4);
                }
                float3 c = SAMPLE_TEXTURE2D_X_LOD(_BlitTexture, sampler_LinearClamp, float2(uv.x + bend, uv.y), 0).rgb;
                [branch] if (_AgeW.x >= 0.0) c = AgeScreen(max(c, 0.0), uv0);
                [branch] if (T > 0.0)
                {
                    // the caught TV's terms in its order, each by T: the falloff, the glass that is never quite black, the room mirrored in it, the thin light on one shoulder of the glass's edge, the
                    // shadow along the raster's edge; round the raster the tube's own dark glass
                    float3 p = sqrt(max(c, 0.0));
                    p *= 1.0 - _TubeV.x * T * pow(smoothstep(0.55, 1.25, length(tw * float2(0.92, 0.98))), 1.5);
                    float gb = _TubeV.y * T;
                    p = gb + p * (1.0 - gb);
                    p = max(p, 0.0);
                    p = sqrt(p * p + PaneRoom(paneP, paneN, paneV) * _TubeX.x * T);
                    p = lerp(gb.xxx, p, inPic);
                    float2 g2 = float2(tw.x * asp0, tw.y);
                    float cr = _TubeU.y * T, bw = _TubeU.z * T;
                    float dm = SdTube(g2, float2(asp0, 1.0) + 0.006 * (1.0 - saturate(T * 8.0)) - _TubeU.w * T - bw, cr + 1e-5, bw) * 0.5 * paneSize;
                    float dg = SdTube(g2, float2(asp0, 1.0) - 0.004, cr * 1.05 + 1e-5, 0.0);
                    float shd = saturate(dot(normalize(tw + 1e-4), float2(-0.6, 0.8)));
                    float rim = (dg + 0.030) / 0.013;
                    p += _TubeV.w * T * (0.18 + 0.82 * pow(shd, 4.0)) * exp(-rim * rim);
                    float aaF = max(fwidth(dm), _ZD_Size.w);
                    p *= 1.0 - _TubeX.z * T * (1.0 - smoothstep(0.0, -0.035 * paneSize, dm));
                    float rimG = _TubeV.z + _TubeX.y * 0.35 * exp(-max(dm, 0.0) / paneSize / 0.012);
                    p = lerp(rimG.xxx, p, smoothstep(aaF, -aaF, dm));
                    p = saturate(p);
                    c = p * p;
                }
                return half4(c, 1.0);
            }
            ENDHLSL
        }
    }
}
