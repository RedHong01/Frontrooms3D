// FrontRooms phone screen: the look of the HALVERSON VISITOR's dot matrix, shared by the two shaders that draw it
// (the game-visual line's; Frontrooms3D/Documentation/research/info_type/PHONE_SCREEN_SPEC.md sections 2, 3 and 10.2,
// the information-design line's spec; the maths is their reference renderer's, W/info_type/phone/lcd_render.py
// render(), coverage(), gap_for()):
// - FrontRooms/PhoneDots, on the interaction line's layer at the display's native resolution, after post: the dots, the
//   off-dot tint, the strip, the grain, premultiplied over the 3D panel;
// - FrontRooms/PhoneLCD, the 3D panel in the scene: the field, the backlight's lerp, the vignette; and the docked
//   phone's whole screen.
// Plain HLSL with no library include, so it compiles in both (CGPROGRAM and URP HLSLPROGRAM). Colours are display
// values (sRGB-encoded, 0..1), as the spec gives them. Before including, define FRPD_DOT(kx, ky): the ink (0..1) of
// dot (kx, ky), counted from the glass's top-left with y down; it is called only for dots inside the grid.
#ifndef FR_PHONE_DOTS_INCLUDED
#define FR_PHONE_DOTS_INCLUDED

#define FRPD_GRID_W 144.0
#define FRPD_GRID_H 192.0
// The strip takes rows 0-11 and two rows stay clear: the matrix (and its off-dot tint) starts at row 14 (spec 4.1).
#define FRPD_STRIP_ROWS 12.0
#define FRPD_MATRIX_TOP 14.0
// The strip's unlit segments: 7.5 % of the dot colour over the field (spec 2.1).
#define FRPD_GHOST 0.075

struct FRPDLook
{
    float3 field;    // the EL glow (A) or the black glass (B)
    float3 ink;      // the dots
    float3 dimTo;    // where the backlight's scaling mixes to (wake, low warning)
    float offScale;  // off-dot tint inside the matrix: field x (1 + offScale)
    float offMix;    // ... then offMix of the way to the dot colour
    float grain;     // sigma, levels of 255
    float vign;      // the glass's own vignette
};

// Look A (PH-A), the room lit: dark dots on the blue-green EL field (spec 2.1, Red's pick).
FRPDLook FRPD_LookA()
{
    FRPDLook L;
    L.field = float3(126.0, 206.0, 190.0) / 255.0;
    L.ink = float3(11.0, 36.0, 40.0) / 255.0;
    L.dimTo = float3(20.0, 25.0, 24.0) / 255.0;
    L.offScale = -0.05;
    L.offMix = 0.0;
    L.grain = 2.0;
    L.vign = 0.07;
    return L;
}

// Look B (PH-B), the room dark by its lamps' modes: lit dots on black (spec 2.1, 2.2).
FRPDLook FRPD_LookB()
{
    FRPDLook L;
    L.field = float3(6.0, 16.0, 15.0) / 255.0;
    L.ink = float3(112.0, 226.0, 202.0) / 255.0;
    L.dimTo = float3(5.0, 8.0, 8.0) / 255.0;
    L.offScale = 0.0;
    L.offMix = 0.06;
    L.grain = 1.5;
    L.vign = 0.10;
    return L;
}

float3 FRPD_ToLinear(float3 c)
{
    c = saturate(c);
    float3 lo = c / 12.92;
    float3 hi = pow((c + 0.055) / 1.055, 2.4);
    return lerp(hi, lo, step(c, 0.04045));
}

float3 FRPD_ToDisplay(float3 c)
{
    c = max(c, 0.0);
    float3 lo = c * 12.92;
    float3 hi = 1.055 * pow(c, 1.0 / 2.4) - 0.055;
    return lerp(hi, lo, step(c, 0.0031308));
}

// The clear glass between dots, screen px, for a drawn dot of pd px (spec 3.2): none under 4 px, 1 px from 4 to 8 px,
// then 0.12 of the dot. The drawn dot is P, or P / 2 on a CJK (half-dot) mask.
float FRPD_GapPx(float pd)
{
    return pd < 4.0 ? 0.0 : (pd < 8.0 ? 1.0 : 0.12 * pd);
}

// The same rule without its steps, for the 3D panel, whose dot size on screen changes continuously with distance.
float FRPD_GapPxSmooth(float pd)
{
    return pd < 8.0 ? saturate(pd - 3.5) : 0.12 * pd;
}

// Where a dot's gap goes (the info design line's reference, PHONE_SCREEN_SPEC sec. 3.2 and lcd_render._axis, 12-04): a dot
// covers [k, k + 1 - gap) of its cell, the gap after it (right and below), so at a dot of a whole number of pixels from 4 px
// on (where FRPD_GapPx gives a whole pixel) the dot and its gap fall on whole pixels and no lit pixel is part-covered;
// a centred box (0.5) split the 1 px gap into two half pixels. The share of the gap before the box: 0 the reference,
// 0.5 the old centred box. Both FrontRooms/PhoneDots (the held glass) and FrontRooms/PhoneLCD (the docked screen) use it.
#ifndef FRPD_GAP_LEAD
#define FRPD_GAP_LEAD 0.0
#endif

// One axis: the share of the pixel span [c - w/2, c + w/2) (dots) that dot k's box [k + lead, k + 1 - (gap - lead))
// covers, lead = FRPD_GAP_LEAD x gap.
float FRPD_Span(float c, float w, float k, float gap)
{
    float lo = k + FRPD_GAP_LEAD * gap;
    float hi = k + 1.0 - (1.0 - FRPD_GAP_LEAD) * gap;
    return saturate((min(c + 0.5 * w, hi) - max(c - 0.5 * w, lo)) / max(w, 1e-5));
}

// Exact box coverage of the pixel centred at p (dots from the glass's top-left, y down), w dots wide per axis:
// x = ink (FRPD_DOT over the covered dots), y = the matrix's dot boxes (rows from mt down; the off-dot tint).
// n = the grid in dots (144 x 192, or 288 x 384 half-dots on a CJK screen); gap in dots. Exact for w up to 2 dots.
float2 FRPD_Coverage(float2 p, float2 w, float2 n, float gap, float mt)
{
    float2 k0 = floor(p - 0.5 * w);
    float ink = 0.0;
    float cell = 0.0;
    [unroll] for (int j = 0; j < 3; j++)
    {
        float ky = k0.y + (float)j;
        float cy = (ky >= 0.0 && ky < n.y) ? FRPD_Span(p.y, w.y, ky, gap) : 0.0;
        float inM = ky >= mt ? 1.0 : 0.0;
        [unroll] for (int i = 0; i < 3; i++)
        {
            float kx = k0.x + (float)i;
            float cx = (kx >= 0.0 && kx < n.x) ? FRPD_Span(p.x, w.x, kx, gap) : 0.0;
            float c = cx * cy;
            if (c > 0.0)
            {
                ink += c * FRPD_DOT(kx, ky);
                cell += c * inM;
            }
        }
    }
    return saturate(float2(ink, cell));
}

// The glass's own vignette at uv (0..1 over the active area): 1 - vign x r^2, r = 1 in the corners (render()).
float FRPD_Vignette(FRPDLook L, float2 uv)
{
    float2 d = uv * 2.0 - 1.0;
    return 1.0 - L.vign * 0.5 * dot(d, d);
}

// The screen in one look before the backlight (display, 0..1): the matrix (dots over the field and the off-dot tint),
// the strip (ghost, then lit), the grain (n ~ N(0, 1), in units of the look's sigma), the vignette V.
float3 FRPD_Shade(FRPDLook L, float inkc, float cellc, float lit, float ghost, float n, float V)
{
    float g = ghost * FRPD_GHOST;
    float rest = (1.0 - inkc) * (1.0 - g) * (1.0 - lit);
    float keepField = (1.0 + (L.offScale - L.offMix) * cellc) * rest;
    float keepInk = 1.0 - (1.0 - L.offMix * cellc) * rest;
    return (L.field * keepField + L.ink * keepInk + n * (L.grain / 255.0)) * V;
}

// The backlight's scaling (spec 2.1): b of the shaded screen, the rest the look's unlit colour.
float3 FRPD_Backlit(FRPDLook L, float3 shaded, float b)
{
    return shaded * b + L.dimTo * (1.0 - b);
}

// The 3D panel's field under the layer in one look (display): what FrontRooms/PhoneLCD draws where the layer draws
// nothing (the field x the vignette, backlit).
float3 FRPD_Panel(FRPDLook L, float V, float b)
{
    return FRPD_Backlit(L, L.field * V, b);
}

// The layer's premultiplied output over the panel: the screen should read `want` (display) where the panel already
// shows `under` (display). Blended in linear (the project's colour space): out = src + (1 - a) x under. The panel is
// kept as much as the result allows (its glass and reflection show through), never more than all of it.
float4 FRPD_Over(float3 want, float3 under)
{
    float3 w = FRPD_ToLinear(want);
    float3 u = FRPD_ToLinear(under);
    float3 r = w / max(u, 1e-6);
    float keep = saturate(min(r.x, min(r.y, r.z)));
    return float4(max(w - keep * u, 0.0), 1.0 - keep);
}

// Static grain: one N(0, 1) value per pixel cell q (integer coordinates on the glass), Box-Muller from two hashes, so
// it belongs to the glass and moves with it.
float FRPD_Hash(float2 q)
{
    float3 p3 = frac(float3(q.xyx) * 0.1031);
    p3 += dot(p3, p3.yzx + 33.33);
    return frac((p3.x + p3.y) * p3.z);
}

float FRPD_Gauss(float2 q)
{
    float u1 = max(FRPD_Hash(q), 1e-6);
    float u2 = FRPD_Hash(q + float2(17.13, 91.71));
    return sqrt(-2.0 * log(u1)) * cos(6.2831853 * u2);
}

#endif
