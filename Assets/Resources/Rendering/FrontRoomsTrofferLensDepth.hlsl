#ifndef FRONTROOMS_TROFFER_LENS_DEPTH_INCLUDED
#define FRONTROOMS_TROFFER_LENS_DEPTH_INCLUDED
// L11 depth lens, v2c (lamp_square, Red 2026-12-19 16:1x: make the lens shader, the tubes must read in depth; v2 answered the
// 17:2x review, review/v2/review_wf_9fb9b057_findings.txt; v2b the two v2 reviews, review/v2/reviews_v2.txt; v2c the owner review's
// finding against the whole fixture rendered through its real prisms: the tubes slid too far, into a dark band).
// FrontRoomsTrofferLensDepth.shader swaps the lens plate's flat light (slot 0's _EmissionMap, Troffer_L11_Lens_E) for the light
// of the fixture behind the plate at its real depths; these functions model that light. The square troffer's interior
// (Tools/lookdev/troffer/build_square_full.py models the whole fixture): the mid layer (the two U-bent T12 lamps, their caps, the
// lampholders and wires, the bend clips, the ballast cover) at the lamp axis, 61.25 mm behind the lens's upper face, the back
// layer (the pan top and its walls) 91.45 mm behind. The eye's ray through a point of the lens plate runs on into the cavity: at
// depth h it is slide * h away from that point in the plate's tangent plane. v2b took the lens for a flat slab, which a ray leaves
// parallel to itself (slide = tan, capped at 5); the cone prisms spread an oblique ray instead, and what comes through slides less
// the flatter the view. v2c fits the slide to the whole fixture rendered through its real prisms (build_square_full.py views obl_*,
// 11 oblique eyes at 30-72 degrees; depth/fit_oblique.py): slide = -V.xy / sqrt(1.2 - sin^2) (FRLensSlide; V the unit view
// direction in tangent space, toward the eye): .84 at 45 degrees, 1.5 at 66, at most 2.24 edge-on. Seen across the plate it puts the
// tubes' images within 4 mm of the render's at 45 degrees and 16 mm at 30 and 66. Toward the socket end it is FR_LENS_SOCKET_END of
// that: the lamp caps and holders that end the picture there stand nearer the lens than the lamps' axis (the tubes end at y -210,
// -192 and -162 mm in the render at 45, 57 and 66 degrees, here at -190, -176 and -160). Past the cavity a read stays at FR_LENS_LO /
// _HI: the pan's end walls, the socket one painted lit like the gaps between the lamps, as the render shows it, beyond the plate's
// own end (make_depth_tex.py; the straight-up picture never reads it). Each layer is read there from Troffer_L11_LensDepth (256 x 256
// over the cavity's +-300 mm, 2.34 mm texels, rows from +Y, columns from -X: R mid light, G mid cover, B back light, all three
// sRGB-encoded so the GPU decodes them; A back diffuse colour, linear), which is the interior already blurred by the Pattern 12
// prisms' scatter (a gaussian of 26 mm at the mid depth, 38.8 mm at the back, fitted to the whole fixture rendered through its
// real cone prisms). The shader's D8 gain table is indexed by the same slide.
// D1 LOD 0: so the layers need no mip averaging; both are read at LOD 0 (the importer keeps no mips: bilinear, clamp), and the
// level curve always runs on true composites (run after mip averaging it made far lenses 15-40 % darker). The composite c = mid
// + back * (1 - cover) runs through the level curve (12 knots, composite 0..1 -> the lens's emission level, rank-matched by
// make_depth_tex.py to the painted flat map kit/tex/LampOpt_L11_Lens_E.png, the 12:3x calibration: the mean and p50 match, the
// p95 sits about 3 % low, as 12 even knots cannot follow the approved tube cores' plateau at composite .92-.96), then the lens
// plate's own marks multiply it: the brown film toward the channel sides, the corner dust, the prism lattice, and what sits on
// the plate itself (the tray lip round it, the four retainer clips).
// D4 the marks are filtered over the pixel's footprint fw (mm of plate per pixel, the shader's): the lattice fades to its cell
// mean, the lip and the clips take the exact share of the footprint they cover.
// D3 parity by construction: sim_l11.py is these functions' CPU twin (slide, Layers.sample / composite / level for FRLensSlide,
// FRLensInterior and FRLensCurve, marks for FRLensPlateMarks: the same numbers, to float and texture-filter precision), and the
// flat map's lens plate (Lens_E columns 0..791) is painted from it at zero offset, point sampled at the atlas texel centres, the
// layer texture read as the GPU reads it. So the depth light seen straight up equals the flat map at its texel centres up to its
// 8-bit rounding (where the model exceeds 1, 0.27 % of the plate texels at the bends' end, the map holds 1; on the GPU the map is
// also block-compressed: the shader's D7), and what shows the flat map (the shader's far fade D2, the phone tier, the lamp in
// glass) shows the same picture. Walking by, the tube images slide against the frame and against the cavity top behind them.
// D2 (the far fade), D5 (the fog per pixel), D6 (the self test) and D8 (the view gain) belong to the shader's two passes: see its
// header.
// Known limit (D7; the shader's header lists the swap's own): the ballast cover's underside is 44.25 mm behind the plate but sits
// in the 61.25 mm mid layer, so its band slides about 38 % too far (14 mm at 45 degrees, hard to see under the 26 mm scatter); and one
// slide stands for the spread the cones give an oblique ray, so the tubes stay crisper than in the render, whose contrast halves
// by 45 degrees (kept: the far fade's flat map and the long lamp L03 keep theirs). ASCII only.

TEXTURE2D(_LensDepthMap);
SAMPLER(sampler_LensDepthMap);

// _LensRegionUV  (u0, v0, du, dv): the lens plate's rectangle in the mesh UVs (the "lens" atlas region)
// _LensPlateMM   (W, L, layer domain, 0): plate 510 x 524 mm, layer texture over 600 mm
// _LensLayerMM   (mid depth, back depth, tray lip width, cover albedo of the mid layer)
// _LensCurve0..2 the level curve's 12 knots at composite 0, 1/11, ..., 1
// _LensFarMM     (start, end, 0, 0): the far fade's footprint range, mm of plate per pixel (the shader's FRLensPlate, D2)
// _LensGainTable (N, slide range, gain scale, 0): the D8 gain table's shape (the shader's FRLensGain)

float FRLensCurve(float c, float4 k0, float4 k1, float4 k2)
{
    float x = saturate(c) * 11.0;
    float i = min(floor(x), 10.0);
    float f = x - i;
    // knots i and i + 1 without dynamic array indexing (one select chain, unrolled by the compiler)
    float a = k0.x, b = k0.y;
    a = i >= 1.0 ? k0.y : a;  b = i >= 1.0 ? k0.z : b;
    a = i >= 2.0 ? k0.z : a;  b = i >= 2.0 ? k0.w : b;
    a = i >= 3.0 ? k0.w : a;  b = i >= 3.0 ? k1.x : b;
    a = i >= 4.0 ? k1.x : a;  b = i >= 4.0 ? k1.y : b;
    a = i >= 5.0 ? k1.y : a;  b = i >= 5.0 ? k1.z : b;
    a = i >= 6.0 ? k1.z : a;  b = i >= 6.0 ? k1.w : b;
    a = i >= 7.0 ? k1.w : a;  b = i >= 7.0 ? k2.x : b;
    a = i >= 8.0 ? k2.x : a;  b = i >= 8.0 ? k2.y : b;
    a = i >= 9.0 ? k2.y : a;  b = i >= 9.0 ? k2.z : b;
    a = i >= 10.0 ? k2.z : a; b = i >= 10.0 ? k2.w : b;
    return lerp(a, b, f);
}

// The length of [a0, a1] inside [b0, b1] (sim_l11.overlap).
float FRLensOverlap(float a0, float a1, float b0, float b1)
{
    return max(min(a1, b1) - max(a0, b0), 0.0);
}

// The lens plate's own marks at plate mm p (x across, y along) over a pixel footprint of fw mm (D4; sim_l11.marks is the CPU twin
// and gives the same numbers): the film toward the long (channel) sides and the dust in the corners (smooth: read at p); the prism
// lattice (Pattern 12 cones, 4.8 mm on the plate axes, as gen_lamp_textures.prisms), which fades to the cone's mean over a cell,
// pi / 12, as the footprint passes the lattice's 2.4 mm half period (k 0 up to fw 1.2 mm, 1 from 3.6 mm), so the level curve's
// calibration holds; the tray lip and the retainer clips as the share of the footprint's fw x fw box they cover (exact for a box;
// fw floored at 1e-3 mm, and point sampled at or under it, as the flat map's painter reads them at fw 0).
// Returns (emission factor, albedo factor).
float2 FRLensPlateMarks(float2 p, float2 plate, float lip, float fw)
{
    float2 h = plate * 0.5;
    float film = saturate(exp(-(h.x - abs(p.x)) / 45.0) * 0.8 + 0.18);
    float corner = exp(-(h.x - abs(p.x)) / 55.0) * exp(-(h.y - abs(p.y)) / 55.0);
    float2 cell = frac(p / 4.8) - 0.5;
    float cone = saturate(1.0 - length(cell) * 2.0);
    cone = lerp(cone, PI / 12.0, saturate(fw / 2.4 - 0.5));
    float e = (1.0 - 0.15 * film) * (1.0 - 0.10 * corner) * (0.95 + 0.05 * (1.0 - cone));
    float a = (1.0 - 0.06 * film) * (1.0 - 0.08 * corner) * (0.975 + 0.03 * (1.0 - cone));
    // the tray lip round the plate (lip mm in from either edge) and the four clips over its edges (mid-sides, 10 mm wide, 9 mm
    // in): no light through them; d is the distance in from the long (x) and the short (y) edges
    float2 d = h - abs(p);
    float wf = max(fw, 1e-3);
    float hw = wf * 0.5;
    float lipX = FRLensOverlap(d.x - hw, d.x + hw, 0.0, lip) / wf;
    float lipY = FRLensOverlap(d.y - hw, d.y + hw, 0.0, lip) / wf;
    float onLip = saturate(lipX + lipY - lipX * lipY);
    float clipX = FRLensOverlap(d.x - hw, d.x + hw, 0.0, 9.0) / wf * FRLensOverlap(p.y - hw, p.y + hw, -5.0, 5.0) / wf;
    float clipY = FRLensOverlap(d.y - hw, d.y + hw, 0.0, 9.0) / wf * FRLensOverlap(p.x - hw, p.x + hw, -5.0, 5.0) / wf;
    bool sharp = fw <= 1e-3;
    onLip = sharp ? step(min(d.x, d.y), lip) : onLip;
    clipX = sharp ? step(d.x, 9.0) * step(abs(p.y), 5.0) : clipX;
    clipY = sharp ? step(d.y, 9.0) * step(abs(p.x), 5.0) : clipY;
    float block = saturate(onLip + clipX + clipY);
    e *= 1.0 - block;
    a = lerp(a, 0.80, block);
    return float2(e, a);
}

// The slide per mm of depth for the unit tangent-space view direction viewTS (toward the eye, z > 0 in front of the plate): the light
// seen at plate point p comes from p + slide * h at depth h. Fitted to the fixture's own render (the header): at most 2.24, edge-on,
// toward -y (the socket end) a quarter less. FRLensInterior reads both layers along it, and the shader's D8 gain table is indexed by
// it (sim_l11.slide).
#define FR_LENS_N2 1.2
#define FR_LENS_SOCKET_END 0.75
#define FR_LENS_LO float2(-262.0, -295.0)      // mm: the reads' ends in the cavity, toward -x and the sockets (-y)
#define FR_LENS_HI float2(262.0, 295.0)        // mm: toward +x and the bends (+y)
float2 FRLensSlide(float3 viewTS)
{
    float2 s = -viewTS.xy / sqrt(max(FR_LENS_N2 - dot(viewTS.xy, viewTS.xy), FR_LENS_N2 - 1.0));
    s.y *= s.y < 0.0 ? FR_LENS_SOCKET_END : 1.0;
    return s;
}

// The interior at plate mm p seen along the slide (FRLensSlide). Both layers at LOD 0 (D1): no derivatives, so any control flow
// may read them. Returns (composite light, interior diffuse colour). A soft floor under the composite comes in with the slide (all of
// it from 30 degrees on): the dimmest places, the ballast cover's end and the gaps at the holders, sit at the plate's very edge seen
// straight up, but slide into the open, where the level curve turned them into dark smudges the render does not show (its ballast
// strip is even to the end). Straight up nothing changes, so the parity (D3) holds.
#define FR_LENS_FLOOR 0.16
#define FR_LENS_FLOOR_SOFT 0.06
float2 FRLensInterior(float2 p, float2 slide, float4 plateMM, float4 layerMM)
{
    float2 pm = clamp(p + slide * layerMM.x, FR_LENS_LO, FR_LENS_HI);
    float2 pb = clamp(p + slide * layerMM.y, FR_LENS_LO, FR_LENS_HI);
    float2 tm = pm / plateMM.z + 0.5;
    float2 tb = pb / plateMM.z + 0.5;
    half4 sm = SAMPLE_TEXTURE2D_LOD(_LensDepthMap, sampler_LensDepthMap, tm, 0);
    half4 sb = SAMPLE_TEXTURE2D_LOD(_LensDepthMap, sampler_LensDepthMap, tb, 0);
    float light = sm.r + sb.b * (1.0 - sm.g);
    float over = light - FR_LENS_FLOOR;
    float lifted = 0.5 * (light + FR_LENS_FLOOR + sqrt(over * over + FR_LENS_FLOOR_SOFT * FR_LENS_FLOOR_SOFT));
    light = lerp(light, lifted, saturate(dot(slide, slide) * 4.0));
    float colour = layerMM.w * sm.g + sb.a * (1.0 - sm.g);
    return float2(light, colour);
}

#endif
