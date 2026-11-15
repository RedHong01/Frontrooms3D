// FrontRoomsGlassWave.hlsl -- the shape of a heat-treated pane, drawn by both passes of FrontRooms/Glass (included after their
// Hash11) as a tilt of the pane's normal along pane v (pane metres from the slab centre; v is up on an upright pane). Research
// and numbers: Documentation/research/glass/10_implementation.md, "Flat glass: keeping detail, reading flat", and the balanced
// office glass (2026-11-12), after Red's ask of 16:19:55 that the office glass read flat from afar and keep its detail.
//
//   roller wave  ASTM C1651: one-dimensional, its crests parallel to the furnace rolls; installed with the crests parallel to the
//                sill (Vitro), so the slope runs along pane v and long horizontal sightlines see its curvature sagittally
//                (x cos theta: 4 x less than crests across the sightline at 60 deg, 15 x less at 75 deg).
//                Slope = _RollStrength (Glass_Window 0.0015 rad: 0.18 mm peak to valley at the 0.37 m period, 51 mD, a good
//                12 mm tempered pane), the depth of each crest +-25 % (C1651's worked example differs x 2), a per-pane phase.
//                Held at a physical size on screen: x clamp(5 m / camera distance, 1/3, 2), so 3 mrad at 2.5 m or nearer,
//                1.5 at 5 m and 0.5 at 15 m or farther (102 / 51 / 17 mD, every one a real grade of glass): the reflection's
//                local magnification varies by about 13 % at every distance, so the wave neither vanishes up close nor folds
//                into bumps and dents far away (the old 0.02 rad wave focused each crest at 1.5 m and folded anything reflected
//                from beyond about 3 m). Faded out before it aliases: full while a period spans 16 px or more, gone at 8 px.
//   bow          the pane's own sag: a half sine across its height (zero at the top and bottom edges), peak slope 0.5-1.5 mrad,
//                either way, per pane (EN 12150 / GGF 4.4 allow far more; the framing takes most of it out): the reflections
//                of neighbouring panes do not line up at a joint, as on a real glazed wall. No fade (pane scale).
//   edge kink    the lift near the leading and trailing edges (NGA FB18-08): 0.10 mm over 60 mm at the top and bottom edges
//                (IIBEC / Vitrum allow 0.20 mm; AGNORA's zone is 25-75 mm), both toward one face, chosen per pane; 3.3 mrad at
//                the edge. Faded out when the band spans fewer than 6 px, gone at 3 px.
// The bow and the kink come with the wave (heat = saturate(_RollStrength / FR_WAVE_REF)): a pane with no roll (door lites, kit
// glass, the CRT faceplate) stays perfectly flat, as before. Every tilt is signed by the face (one bent sheet, seen from either
// side) and is zero on the thin edge faces (faceSign 0). No material property, no keyword: both passes keep their cbuffer.
#ifndef FRONTROOMS_GLASS_WAVE_INCLUDED
#define FRONTROOMS_GLASS_WAVE_INCLUDED

#define FR_WAVE_REF 0.0015          // the roller wave's slope (rad) at which the bow and the kink have their full size
#define FR_WAVE_HOLD 5.0            // the camera distance (m) at which the wave has exactly _RollStrength
#ifndef FR_WAVE_GAIN_MIN
#define FR_WAVE_GAIN_MIN 0.33333    // far: a third of _RollStrength, at 15 m and beyond
#endif
#ifndef FR_WAVE_GAIN_MAX
#define FR_WAVE_GAIN_MAX 2.0        // near: twice _RollStrength, at 2.5 m and nearer
#endif
#define FR_KINK_LIFT 0.0001         // the edge kink's lift (m)
#define FR_KINK_WIDTH 0.06          // the edge kink's band (m)

// m: pane metres (u, v); halfSize: half the pane (m); waveSlope: the roller wave's slope (rad); heat: 0-1, the size of the bow and
// the kink; period: the wave's period (m); keyA, keyB: the pane's two random keys (0-1); camDist: metres to the camera; vPx:
// fwidth(m.y), taken before any divergent branch; faceSign: +1 / -1 on the pane's faces, 0 on its edges. Returns the tilt along v.
half FRGlassWaveTilt(float2 m, float2 halfSize, half waveSlope, half heat, float period, float keyA, float keyB,
                     float camDist, float vPx, float faceSign)
{
    float lambda = max(period, 0.05);
    float k = TWO_PI / lambda;
    float ph = keyA * TWO_PI;
    float px = max(vPx, 1e-6);
    // roller wave: the slope along v, held at a physical size on screen, faded before it aliases
    float gain = clamp(FR_WAVE_HOLD / max(camDist, 0.05), FR_WAVE_GAIN_MIN, FR_WAVE_GAIN_MAX);
    float aa = saturate(lambda / px * 0.125 - 1.0);                     // 0 at <= 8 px a period, 1 at >= 16 px
    float depth = 0.75 + 0.25 * cos(m.y * k * 0.23 + ph * 3.1);
    float wave = (float)waveSlope * gain * aa * depth * cos(m.y * k + ph);
    // bow: the slope of a half-sine sag across the height, peak sigma at the top and bottom edges
    float H = max(2.0 * halfSize.y, 0.1);
    float sigma = (keyB >= 0.5 ? 1.0 : -1.0) * (0.0005 + 0.001 * frac(keyB * 2.0));
    float bow = -sigma * cos(PI * (m.y + halfSize.y) / H);
    // edge kink: the lift h (1 - d / w)^2 within w of the top and bottom edges, toward one face
    float kinkSide = frac(keyA * 13.7) >= 0.5 ? 1.0 : -1.0;
    float kinkAA = saturate(FR_KINK_WIDTH / px / 3.0 - 1.0);           // 0 at <= 3 px across the band, 1 at >= 6 px
    float pTop = saturate(1.0 - (halfSize.y - m.y) / FR_KINK_WIDTH);
    float pBot = saturate(1.0 - (m.y + halfSize.y) / FR_KINK_WIDTH);
    float kink = kinkSide * (2.0 * FR_KINK_LIFT / FR_KINK_WIDTH) * (pBot - pTop) * kinkAA;
    return (half)(faceSign * (wave + (float)heat * (bow + kink)));
}

#endif
