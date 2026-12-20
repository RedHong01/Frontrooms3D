// The pixel bed: one for the strip on the walls (FrontRoomsWarnSurface.shader) and the ageing screen (FrontRoomsWarnScreen.shader).
// Red 2026-12-20 00:1x: make the whole pixel a real thing, then give it a normal map, so that it has a texture and reacts to the lights; then bake it, mask it into the game.
// The thing: an ordinary 1990 colour set's slot-mask screen: upright glass lamps, red, green, blue, in a black grille, every other triad half a step lower. Modelled and baked by
// Tools/warn_look/build_bed.py + pack.py; sizes in triad widths: a lamp .185 x .89 (a 19 to 20 inch set at home in the USA: .155 x .75 mm in a triad of .84 mm), the vertical step 1. One tile =
// 2 triads x 2 steps.
#ifndef FRONTROOMS_SLOT_BED
#define FRONTROOMS_SLOT_BED

TEXTURE2D(_SlotBedN);   // R, G the normal's x, y (.5 = 0), B the height, A how open it is
TEXTURE2D(_SlotBedM);   // R, G, B the share of the red, green, blue lamp, A all three times the light inside the glass
SAMPLER(sampler_trilinear_repeat);

#define BED_V 1.0      // the vertical step in triad widths
#define BED_F 0.3945    // the mean of the light over a tile: divide by it and the picture keeps its light
#define BED_TEXELS 512.0 // texels a triad

struct SlotBed { float2 n; float h, ao; float3 cov; float lit; };

// q: where on the bed, in triad widths (x along, y up); lod from the triad's size on the screen
SlotBed BedAt(float2 q, float lod)
{
    float2 uv = float2(0.5 * q.x, q.y / (2.0 * BED_V));
    float4 a = SAMPLE_TEXTURE2D_LOD(_SlotBedN, sampler_trilinear_repeat, uv, lod);
    float4 b = SAMPLE_TEXTURE2D_LOD(_SlotBedM, sampler_trilinear_repeat, uv, lod);
    SlotBed s;
    s.n = a.rg * 2.0 - 1.0; s.h = a.b; s.ao = a.a; s.cov = b.rgb; s.lit = b.a;
    return s;
}

// the same, seen at a slant: a and b are how far one pixel to the right and one up reach on the bed (triad widths). Four taps along the longer way, so the lamps stay sharp across; but no more
// than 2.2 times sharper across than along: a lamp that cannot show its own length melts into its neighbours instead of being drawn out into a line
SlotBed BedAtSlant(float2 q, float2 a, float2 b)
{
    float la = length(a), lb = length(b), far = max(la, lb);
    float2 way = la > lb ? a : b;
    float lod = max(log2(BED_TEXELS * max(min(la, lb), far / 2.2)) - 0.6, 0.0);
    float4 n = float4(0.0, 0.0, 0.0, 0.0), m = n;
    [unroll] for (int i = 0; i < 4; i++)
    {
        float2 p = q + way * (0.25 * (float)i - 0.375);
        float2 uv = float2(0.5 * p.x, p.y / (2.0 * BED_V));
        n += 0.25 * SAMPLE_TEXTURE2D_LOD(_SlotBedN, sampler_trilinear_repeat, uv, lod);
        m += 0.25 * SAMPLE_TEXTURE2D_LOD(_SlotBedM, sampler_trilinear_repeat, uv, lod);
    }
    SlotBed s;
    s.n = n.rg * 2.0 - 1.0; s.h = n.b; s.ao = n.a; s.cov = m.rgb; s.lit = m.a;
    return s;
}

float BedLod(float triadPx) { return max(log2(BED_TEXELS / max(triadPx, 0.25)) - 0.8, 0.0); }

// the relief: the glass stands `deep` triad widths out of the grille, so from the side one lamp hides the next, as rows of real ones do. q where the eye's ray meets the plane of the
// lamps' tops, v toward the eye (the bed's own axes, z out of it); gives where it meets the glass. 10 steps and one in between; only where the pixels are large enough to show it
float2 BedRelief(float2 q, float3 v, float deep, float lod)
{
    float2 run = -v.xy / max(v.z, 0.28) * deep;       // along the bed from the tops down to the ground
    float t = 0.0, over = 0.0, was = 0.0;
    [loop] for (int i = 0; i < 11; i++)
    {
        float2 p = q + run * t;
        float h = SAMPLE_TEXTURE2D_LOD(_SlotBedN, sampler_trilinear_repeat, float2(0.5 * p.x, p.y / (2.0 * BED_V)), lod).b;
        over = (1.0 - h) - t;                         // > 0: still above the glass
        if (over <= 0.0) { t -= 0.1 * saturate(-over / max(was - over, 1e-4)); break; }
        was = over;
        t += 0.1;
    }
    return q + run * saturate(t);
}

// which triad, and its place in the brick (the brick's every other column half a step lower)
float2 BedCell(float2 q)
{
    float t = floor(q.x);
    return float2(t, floor(q.y / BED_V + 0.5 * fmod(abs(t), 2.0)));
}

// the three lamps' colours over the picture's light: alike to the eye, as in the photograph, and together grey where a picture is seen smaller than its pixels (mixed in display values;
// in light they lean 5 % to violet), red at most 3/4 of a pixel; each as strong as its own channel of the picture (a yellow wall: red and green lit, blue nearly out). even 1: the three at one brightness
// (a lit wall: the colours stay to be seen, and no pattern of light and dark comes of them)
float3 BedTint(float3 cov, float3 c, float Y, float even)
{
    float3 sh = cov / max(cov.r + cov.g + cov.b, 1e-3) * clamp(c / max(Y, 1e-4), 0.0, 3.0);
    return sh.r * lerp(float3(2.55, 0.42, 0.30), float3(2.10, 0.72, 0.66), even) + sh.g * lerp(float3(0.15, 1.95, 0.22), float3(0.15, 1.36, 0.22), even)
         + sh.b * lerp(float3(0.30, 0.42, 2.90), float3(0.80, 0.82, 2.40), even);
}

// a lamp is never quite still (Red 12-20 00:4x: the parts with the tube's effect should be alive): it breathes at its own pace, now and then one catches, flares and sinks back, and a
// soft bar of light runs over all of them, the picture being written (scan: where the point lies on its way, in bar lengths). r1, r2 the triad's own random numbers, r3 a new one each
// `round`; t seconds. Slow (under 1 a second each) and each for itself: no flash
float BedRound(float t, float r2) { return floor(t * 0.23 + r2 * 7.0); }
float BedLife(float t, float r1, float r2, float r3, float scan)
{
    float breath = 0.09 * sin(6.2831853 * (t * (0.35 + 0.50 * r2) + r1));
    float k = frac(t * 0.23 + r2 * 7.0);
    float flare = r3 < 0.06 ? smoothstep(0.0, 0.02, k) * exp(-k * 10.0) : 0.0;
    float b = (frac(scan) - 0.5) / 0.11;
    return 1.0 + breath + 0.55 * flare + 0.22 * exp(-b * b);
}

// one light on the glass: d toward it (the bed's own axes: x along, y up, z out of it), v toward the eye, w how strong; adds to the light on the bent glass, on a flat one, and the glint
void BedLight(float3 n, float3 d, float3 v, float w, inout float num, inout float den, inout float spec)
{
    num += w * saturate(dot(n, d));
    den += w * saturate(d.z);
    float3 h = normalize(d + v);
    float s = saturate(dot(n, h));
    s *= s; s *= s;                  // ^4
    float s12 = s * s * s, s48 = s12 * s12; s48 *= s48;
    spec += w * (0.22 * s12 + 1.1 * s48);   // a soft sheen along the glass and the lamp's own glint on it
}
#endif
