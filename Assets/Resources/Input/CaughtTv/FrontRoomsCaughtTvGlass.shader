// The glass of the caught TV (interaction line, 2026-12-20; Scripts/Input/CaughtTv/FrontRoomsCaughtTvStage.cs draws it). The frame the
// player was seeing lies on a real pane: flat and framed so that the first frame is the game's own; then the pane swells into a tube's
// face (the middle comes toward the viewer, the rim stays in its bezel), the room's reflection slides over it as it bends, and the
// camera backs away, so the corners, the rim and the set come in from outside.
// The picture carries an old set's faults (_SnowA.._SnowG: the layout of the warning look's own pass, so that one can hand its look
// over at the catch). They lie in the first frame's coordinates (f0); the stripes leave before the pane shrinks (no fine pattern is
// ever scaled); the snow is a new field 30 times a second, in whole pixels of the target, zero mean.
// Photosafety: no flash, every cue eased; the snow keeps any pixel's swing under 0.08 of relative luminance, the stripes stay under
// ITU-R BT.1702's harmful pattern (the caps at their lines).
// The maths is in the root of the light, as a TV's luma; what comes out is linear, and grey but at the end of the way back. ASCII only, no keywords. In Resources so
// Shader.Find has it in a build.
Shader "Hidden/FrontRooms/CaughtTvGlass"
{
    Properties
    {
        _TvPic ("The frame of the catch, wide", 2D) = "black" {}
        _TvText ("The words on the glass", 2D) = "black" {}
        _TvOld ("The channel before", 2D) = "black" {}
        _BkA ("The change of channel", Vector) = (-1, 1, 1, 1)
        _BkB ("The way back", Vector) = (0, 0, 0, 0)
        _BkC ("The old picture's share", Vector) = (1, 1, 0, 0)
    }
    SubShader
    {
        Tags { "RenderType" = "Opaque" "RenderPipeline" = "UniversalPipeline" "Queue" = "Geometry" }
        Pass
        {
            Name "CaughtTvGlass"
            Tags { "LightMode" = "UniversalForward" }
            Cull Off
            ZWrite On
            HLSLPROGRAM
            #pragma target 3.5
            #pragma exclude_renderers gles gles3 glcore webgpu
            #pragma editor_sync_compilation
            #pragma vertex Vert
            #pragma fragment Frag
            #include "Packages/com.unity.render-pipelines.universal/ShaderLibrary/Core.hlsl"

            float4 _SnowA;   // y the snow's amplitude, z fade toward a lifted grey, w time (s)
            float4 _SnowB;   // y hum bar
            float4 _SnowC;   // x scan lines, y vignette
            float4 _SnowD;   // w gain
            float4 _SnowE;   // x rows a frame, y a cell's width over its height, z contrast
            float4 _SnowF;   // x the stripes' largest step, y their period (pixels), z the bend at the sides (of the frame's width), w its share in the middle
            float4 _SnowG;   // x y where the bend grows (of the half width), z how much the dark stripes thin the snow, w the stripes' least step
            float4 _GlA;     // x the swell 0..1, y z how far the middle comes forward (m, by the sides' bow, by the top's), w the glass's height in the first frame
            float4 _GlB;     // x y the glass's half size (m), z the first frame's aspect
            float4 _GlC;     // x the glass's grey, y its falloff, z the room's reflection, w the signal: 1 the picture .. 0 lost
            float4 _GlD;     // x the snow at the end, y its share over the first one, z the stripes kept, w the grey a lost picture sinks to
            float4 _GlE;     // x the raster's corner radius, y its bow, z the dark margin round it (glass half heights), w the lit rim
            float4 _GlF;     // x y the target's pixels, z hum bar, w the raster's edge 0..1
            float4 _GlG;     // x y the share of the wide frame the pane covers, z the margin's blur (mip), w 1 = words on the glass
            // the way back (FrontRoomsCaughtTvReturn): the set changes channel, and the colour returns
            float4 _BkA;     // x the change 0..1, below 0 none; y the picture's gain, z the old one's, w the old one's signal
            float4 _BkB;     // x colour 0 grey .. 1, z a seed, w how far the new picture still rolls (of its height)
            float4 _BkC;     // x y the share of the old picture the pane covers
            float4 _GlP0, _GlP1, _GlP2, _GlP3;   // two lights the glass mirrors: centre and brightness; half size x y, 0 a ceiling's or 1 a wall's, softness
            TEXTURE2D(_TvPic); SAMPLER(sampler_TvPic);
            TEXTURE2D(_TvText); SAMPLER(sampler_TvText);
            TEXTURE2D(_TvOld);

            static const float3 Luma = float3(0.2126, 0.7152, 0.0722);

            struct Attributes { float4 positionOS : POSITION; float2 uv : TEXCOORD0; };
            struct Varyings { float4 positionCS : SV_POSITION; float2 uv : TEXCOORD0; float3 positionWS : TEXCOORD1; float3 normalWS : TEXCOORD2; };

            // FrontRoomsCaughtTvStage.FromGlass has the same swell: change both
            Varyings Vert(Attributes i)
            {
                Varyings o;
                float2 n = i.uv * 2.0 - 1.0;                                    // -1..1, x to the viewer's right, y up
                float2 sag = _GlA.yz * _GlA.x;
                float3 p = i.positionOS.xyz;
                p.z += sag.x * (1.0 - n.x * n.x) + sag.y * (1.0 - n.y * n.y);   // the rim stays, the middle comes forward
                float3 nrm = normalize(float3(2.0 * sag * p.xy / (_GlB.xy * _GlB.xy), 1.0));
                o.positionWS = TransformObjectToWorld(p);
                o.positionCS = TransformWorldToHClip(o.positionWS);
                o.normalWS = TransformObjectToWorldNormal(nrm);
                o.uv = i.uv;
                return o;
            }

            // lowbias32 over three uints, as the warning look's snow
            float H3(uint x, uint y, uint f)
            {
                uint h = (x * 1597334673u) ^ (y * 3812015801u) ^ (f * 2798796415u);
                h ^= h >> 16; h *= 0x7feb352du;
                h ^= h >> 15; h *= 0x846ca68bu;
                h ^= h >> 16;
                return (float)h * (1.0 / 4294967296.0);
            }

            // the pane's point on the wide frame, whose middle it shows
            float2 OnWide(float2 uv) { return 0.5 + (uv - 0.5) * _GlG.xy; }

            float SdBox(float2 p, float2 b, float r)
            {
                float2 q = abs(p) - b + r;
                return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
            }

            float SdTube(float2 p, float2 b, float r, float bow)
            {
                float2 t = saturate(abs(p) / b);
                return SdBox(p, b + bow * (1.0 - t.yx * t.yx), r);
            }

            // one mirrored light: where the ray meets its plane, inside its soft rectangle
            float Panel(float3 P, float3 R, float4 c, float4 h)
            {
                float2 l; float ok;
                if (h.z < 0.5) { float t = (c.y - P.y) / max(R.y, 1e-4); ok = step(1e-3, R.y) * step(0.0, t); l = (P.xz + R.xz * t - c.xz) / h.xy; }
                else { float t = (c.z - P.z) / max(R.z, 1e-4); ok = step(1e-3, R.z) * step(0.0, t); l = (P.xy + R.xy * t - c.xy) / h.xy; }
                float2 e = 1.0 - smoothstep(1.0 - h.w, 1.0 + h.w, abs(l));
                return ok * e.x * e.y * c.w;
            }

            float H1(float x) { return frac(sin(x * 12.9898 + 4.137) * 43758.5453); }
            float Tri(float x) { return abs(frac(x) * 2.0 - 1.0) * 2.0 - 1.0; }

            half4 Frag(Varyings i) : SV_Target
            {
                float2 n = i.uv * 2.0 - 1.0;
                float asp = _GlB.x / _GlB.y, aspect = _GlB.z, first = _GlA.w;
                float2 f0 = 0.5 + 0.5 * float2(n.x * asp / aspect, n.y) * first;   // where this point stood in the first frame (0..1)
                float2 px = floor(i.positionCS.xy);
                float t = _SnowA.w;
                uint f = (uint)(t * 30.0 + 0.5);
                float yd = 1.0 - f0.y;

                // ---- the picture, its lines shifted by a slow wave, the middle of the frame left still
                float bend = 0.0;
                [branch] if (_SnowF.z > 0.0)
                {
                    float side = lerp(_SnowF.w, 1.0, smoothstep(_SnowG.x, _SnowG.y, abs(f0.x * 2.0 - 1.0)));
                    float wave = sin(6.2831853 * (yd + t * 0.06)) + 0.4 * sin(6.2831853 * (2.5 * yd - t * 0.25) + 1.3);
                    bend = _SnowF.z * side * wave * (1.0 / 1.4);
                }
                float2 at = i.uv + float2(bend * aspect / (asp * first), 0.0);
                // A change of channel, four steps of a thirtieth: the old picture torn sideways, noise, the new one as a torn ghost, then clean, rolling
                // into its lock with the blanking bar between two pictures.
                float turn = floor(saturate(_BkA.x) * 3.999), hiss = 0.0, seam = 1.0;
                bool fresh = _BkA.x < 0.0 || turn > 1.5;
                [branch] if (_BkA.x >= 0.0)
                {
                    float seed = _BkB.z + turn * 7.0;
                    float tear = turn < 0.5 ? 0.07 : turn < 1.5 ? 0.20 : turn < 2.5 ? 0.11 : 0.025;
                    hiss = turn < 0.5 ? 0.30 : turn < 1.5 ? 0.85 : turn < 2.5 ? 0.55 : 0.18;
                    float zig = Tri(i.uv.y * 2.3 + H1(seed)) + 0.55 * Tri(i.uv.y * 6.1 + H1(seed + 1.0)) + 0.30 * Tri(i.uv.y * 15.0 + H1(seed + 2.0));
                    at.x += tear * (0.55 * zig + 0.35 * (H1(floor(i.uv.y * 240.0) * 0.37 + seed) - 0.5));
                }
                [branch] if (fresh && _BkB.w > 0.0005)
                {
                    float rolled = at.y + _BkB.w;
                    at.y = frac(rolled);
                    seam = smoothstep(0.0, 0.012, abs(rolled - 1.0) - 0.022);
                }
                float3 own = fresh ? sqrt(SAMPLE_TEXTURE2D(_TvPic, sampler_TvPic, OnWide(at)).rgb * _BkA.y)
                                   : sqrt(SAMPLE_TEXTURE2D(_TvOld, sampler_TvPic, 0.5 + (at - 0.5) * _BkC.xy).rgb * _BkA.z);
                float p = dot(own, Luma);
                float3 tint = (own - p) * _BkB.x;
                p *= lerp(0.35, 1.0, seam);
                [branch] if (!fresh) p = lerp(_GlD.w, p, _BkA.w);
                p = saturate((p * (1.0 + _SnowD.w) - 0.30) * (1.0 + _SnowE.z) + 0.30);
                p = lerp(_GlD.w, p, _GlC.w);
                [branch] if (_GlG.w > 0.005)
                    p = lerp(p, 0.90, SAMPLE_TEXTURE2D(_TvText, sampler_TvText, 0.5 + 0.5 * float2(n.x * 0.75, n.y)).a * _GlG.w);

                // ---- the snow: cells wider than tall, each line with a phase of its own, thinner on the dark stripes
                float keep = _GlD.z;
                float stripe = 0.0;
                [branch] if (_SnowF.x > 0.0) stripe = 0.5 + 0.5 * cos(6.2831853 * floor(f0.x * _GlF.x) / max(_SnowF.y, 2.0));   // 1 on a dark one
                uint row = (uint)((px.y + 0.5) * _SnowE.x / _GlF.y);
                float cell = (px.x + 0.5) * _SnowE.x / (_GlF.y * max(_SnowE.y, 0.1)) + H3(row, 11u, f) * 8.0;
                uint ix = (uint)cell;
                float grain = lerp(H3(ix, row, f), H3(ix + 1u, row, f), frac(cell));
                p = lerp(p, lerp(_GlD.w, 0.30, _GlC.w), _SnowA.z);
                float q = p;
                float amp = min(lerp(_SnowA.y, _GlD.x, _GlD.y), 0.02 / max(q, 1e-3));   // +-a at level q swings the light 4qa
                p += (grain - 0.5) * 2.0 * amp * (1.0 - _SnowG.z * stripe * keep);
                p = lerp(p, 0.33 + (grain - 0.5) * 0.36, hiss);                 // the change's noise, round the pictures' middle level
                p *= 1.0 - _SnowC.x * keep * (0.5 + 0.5 * cos(6.2831853 * f0.y * _SnowE.x));

                // ---- two soft bars rolling up the picture, one pass in 16.7 s; the first frame's dark corners; the stripes last
                float shade = 1.0 + _SnowB.y * (exp(-Sq((frac(yd + t * 0.06) - 0.5) * 5.0)) - 0.35);
                shade *= 1.0 + _GlF.z * (exp(-Sq((frac(yd + t * 0.06 + 0.37) - 0.5) * 5.0)) - 0.35);
                float2 v = min(abs(f0 - 0.5), 0.62);
                shade *= 1.0 - _SnowC.y * dot(v, v) * 1.6;
                p *= shade;
                // the step follows the level (0.026 q is under 1/17 of contrast on any panel), but never under the floor a dark wall needs
                float ridge = min(_SnowF.x, max(min(_SnowG.w, _SnowF.x), 0.026 * q * shade));
                p += ridge * keep * (1.0 - 2.0 * stripe);

                // ---- the tube: its falloff, the raster's rounded edge with a dark unlit margin, the glass's grey
                float2 g = float2(n.x * asp, n.y);                              // glass half heights
                float d = SdTube(g, float2(asp, 1.0) - _GlE.z - _GlE.y, _GlE.x, _GlE.y);   // the raster's edge, negative inside
                p *= 1.0 - _GlC.y * smoothstep(0.45, 1.30, length(n * float2(0.92, 0.98)));
                p *= 1.0 - 0.28 * _GlF.w * smoothstep(-0.22, 0.0, d);
                float gb = _GlC.x;
                p = gb + p * (1.0 - gb);
                // the dark margin mirrors the picture's edge, soft and faint, under the raster's halation
                float out0 = max(d, 0.0);
                float edgeL = dot(SAMPLE_TEXTURE2D_LOD(_TvPic, sampler_TvPic, OnWide(clamp(i.uv, 0.05, 0.95)), _GlG.z).rgb, Luma);
                float margin = gb * 0.70 + 0.05 * exp(-out0 / 0.03) + 0.22 * sqrt(edgeL) * _GlC.w * exp(-out0 / 0.06);
                float aa = max(fwidth(d), 1e-4);
                p = lerp(p, margin, smoothstep(-aa, aa, d) * _GlF.w);
                // the glass's edge catches the room's light, hottest on one shoulder (the lamp stands to the viewer's left), a hair inside
                float dg = SdTube(g, float2(asp, 1.0) - 0.004, _GlE.x * 1.05, 0.0);
                float shoulder = saturate(dot(normalize(n + 1e-4), float2(-0.6, 0.8)));
                p += _GlE.w * (0.18 + 0.82 * Sq(Sq(shoulder))) * exp(-Sq((dg + 0.026) / 0.012));

                // ---- the room in the glass: a convex mirror, about 4 % head on
                float3 N = normalize(i.normalWS);
                float3 V = normalize(GetCameraPositionWS() - i.positionWS);
                float3 R = reflect(-V, N);
                float fresnel = 0.04 + 0.96 * pow(1.0 - saturate(dot(N, V)), 5.0);
                float room = Panel(i.positionWS, R, _GlP0, _GlP1) + Panel(i.positionWS, R, _GlP2, _GlP3) + 0.10 * saturate(0.5 + 0.5 * R.y);
                float3 light = Sq(max(p + tint * (1.0 - gb), 0.0)) + fresnel * room * _GlC.z;
                return half4(light, 1.0);
            }
            ENDHLSL
        }
    }
}
