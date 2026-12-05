// The structures scene's VOID EDGE section (game visual line, structures G5, 2026-11-12: the K1 review's FR-6, "the KIT
// void-edge section reads as a 0.68 m slab"; research/structures_assets/20_research.md B F9 "Slab edges, cut floors and pits",
// F10; research/level_space/70_structures_districts.md section 5 (a) V1 "a slab edge that shows the section: carpet, slab 0.20,
// plenum ... down to the lower grid at -1.00, the grid cut back at the void"; 40 section 11.4 "VOID EDGE: guard 1.07 on a slab
// edge that shows its section (V1)").
// Structures G5.8 (2026-12-05, 60_build G5.8): the same section in runs round islands and under bridges, for Level0Beyond's F7
// lanes (PourStopRun, BeamLoop, IslandPlenum, SoffitLining).
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// The floor's section under a VOID EDGE, as the period built it, for FrontRoomsStructuresKit.Plate in NEW when the district asks
/// for it (Plate.SectionReal; KIT's two halls). Render only: no collider, no light; TODAY never reaches it (the plate keeps
/// today's section box there).
/// - Carpet (a Level 0 / office floor, F9's 1990 office build-up): under the carpet and its aluminium edge bar (the plate's own),
///   the composite slab's edge is its galvanised bent-plate pour stop (14 ga, 2 mm proud, the slab's full depth: V1's 0.20 under
///   the plate's floor box), and under it the opening's framing: a W16x26 edge beam (406 x 140 mm) in spray-applied
///   fireproofing (about 20 mm on every face but the deck's), its flanges 25 mm behind the pour stop's face, carried past the
///   corners so the beams frame into each other there. The plenum and the lower grid's cut edge are the lower room's own
///   (KitRow's Below); the beam hides most of the plenum from the rail, as a real opening's framing does.
/// - Tile (a pool deck): a natatorium leaves no slab or beam bare; the opening's sides are tiled down to the lower ceiling on
///   the hall's own field tile, flush with the deck's edge, every exposed arris in the tile's bullnose (K1's bevels give the box
///   its rounds by material).
/// - Runs (G5.8, Level0Beyond's F7: void lanes round two islands, crossed by four bridges, over a patch room): the pour stop along a
///   run of slab edges at one floor level as one mitred sweep, the edge beam round a closed framing line (mitred: an island's
///   corners are outside corners), the plenum under an island over its own lower ceiling, a bridge slab's soffit lining. The
///   district calls them in NEW instead of the plate's per-cell Section, whose square ends and run-on suit a void cut in a floor,
///   not an island standing in one.
/// District-local metres (the kit's root has no rotation). ASCII only.
/// </summary>
public static class FrontRoomsStructureVoidEdge
{
    /// <summary>The composite slab under the plate's floor box (V1's section: the slab's soffit 0.25 under the floor's top).</summary>
    public const float SlabSoffit = .25f;
    /// <summary>The pour stop: 14 ga (about 2 mm) galvanised bent plate, its face this far proud of the slab's edge line.</summary>
    const float PourStopProud = .002f, PourStopLeg = .05f;
    /// <summary>W16x26 (AISC: d 15.7 in, bf 5.5 in, tf 0.345 in, tw 0.25 in) and its spray-applied fireproofing.</summary>
    const float BeamD = .399f, BeamB = .140f, BeamTf = .0088f, BeamTw = .0064f, Sfrm = .020f;
    /// <summary>The beam's flanges stand this far behind the pour stop's face (the slab edge oversails the flange).</summary>
    const float BeamSetBack = .025f;
    /// <summary>How far each edge's beam runs on past the edge's ends (into the crossing beam at a corner).</summary>
    const float BeamRunOn = .25f;

    static readonly List<Vector3> sv = new List<Vector3>(), sn = new List<Vector3>();
    static readonly List<Vector2> suv = new List<Vector2>();
    static readonly List<int> st = new List<int>();

    /// <summary>
    /// One VOID EDGE's section (p0, p1 on the edge line in plan; 'intoFloor' from the edge into the floor side; fy the floor's
    /// top; floorThick the plate's floor box; depth the plate's SectionDepth, down to the lower ceiling). 'carpet': the Level 0 /
    /// office build-up; else the pool's tiled sides in 'tile' (the plate's WallMat).
    /// </summary>
    public static void Section(FrontRoomsStructuresKit kit, Vector3 p0, Vector3 p1, Vector3 intoFloor, float fy, float floorThick, float depth,
        bool carpet, Material tile)
    {
        if (kit == null || !kit.New) return;
        p0.y = p1.y = 0f;
        intoFloor.y = 0f;
        if (intoFloor.sqrMagnitude < 1e-8f || (p1 - p0).sqrMagnitude < 1e-6f) return;
        intoFloor.Normalize();
        var outward = -intoFloor;
        // walk the edge so that the section's +x (Cross(up, along)) points into the void, as Kit.EdgeBar lays the carpet bar
        if (Vector3.Dot(Vector3.Cross(Vector3.up, (p1 - p0).normalized), outward) < 0f) { var sw = p0; p0 = p1; p1 = sw; }
        if (!carpet)
        {
            if (tile == null) return;
            // the tiled side: the hall's field tile from the deck's floor box down to the lower ceiling, 0.1 into the floor side,
            // flush with the deck's edge; K1's bevels round its exposed arrises in the tile's bullnose
            var a0 = p0 + intoFloor * .1f;
            kit.Box(Vector3.Min(a0, p1) + Vector3.up * (fy - depth), Vector3.Max(a0, p1) + Vector3.up * (fy - floorThick), tile, false);
            return;
        }
        var soffit = fy - SlabSoffit;
        // the pour stop: its face from the slab's soffit up to just under the carpet bar, its leg under the slab onto the beam
        var trim = FrontRoomsStructuresAssets.TrimSheet();
        var plate = trim != null ? trim : FrontRoomsPoolMaterials.Surface("RunB_GalvSteel", new Color(.6f, .62f, .63f));
        var top = fy - .014f;
        var h = top - soffit;
        if (h > .02f)
        {
            var ps = new FrontRoomsStructureProfiles.Section("pour stop",
                new[] { new Vector2(-PourStopLeg, -h), new Vector2(0f, -h), new Vector2(0f, 0f) }, new[] { true, true, true }, false);
            var o = FrontRoomsStructureProfiles.SweepOptions.Default;
            o.plumb = true;
            o.creaseDeg = 10f;
            var lift = outward * PourStopProud + Vector3.up * top;
            if (trim != null)
            {
                o.vRange = FrontRoomsStructureProfiles.StripV(FrontRoomsStructureProfiles.Strip.PourStop);
                o.uScale = 1f / FrontRoomsStructureProfiles.TrimMetres;
                o.u0 = FrontRoomsStructureProfiles.WorldU(W(kit, p0), p1 - p0) / FrontRoomsStructureProfiles.TrimMetres;
            }
            else o.u0 = FrontRoomsStructureProfiles.WorldU(W(kit, p0), p1 - p0);
            Sweep(kit, new[] { p0 + lift, p1 + lift }, ps, o, plate);
        }
        // the edge beam in fireproofing: W16x26 grown by the coat on every face but the deck's (top flange's top at the soffit)
        var fire = FrontRoomsPoolMaterials.Surface("Prop_Fireproofing", new Color(.80f, .79f, .76f));
        var beam = FrontRoomsStructureProfiles.IBeam(BeamD + Sfrm, BeamB + 2f * Sfrm, BeamTf + Sfrm, BeamTw + 2f * Sfrm);
        var along = (p1 - p0).normalized;
        var web = intoFloor * (BeamSetBack - PourStopProud + (BeamB + 2f * Sfrm) * .5f) + Vector3.up * soffit;
        var b0 = p0 - along * BeamRunOn + web;
        var b1 = p1 + along * BeamRunOn + web;
        var ob = FrontRoomsStructureProfiles.SweepOptions.Default;
        ob.plumb = true;
        ob.capStart = ob.capEnd = true;
        ob.creaseDeg = 10f;
        ob.u0 = FrontRoomsStructureProfiles.WorldU(W(kit, b0), b1 - b0);
        Sweep(kit, new[] { b0, b1 }, beam, ob, fire);
    }

    /// <summary>How far under the floor's top the section's structure reaches (the beam's coated bottom flange).</summary>
    public static float StructureDepth { get { return SlabSoffit + BeamD + Sfrm; } }

    static void Sweep(FrontRoomsStructuresKit kit, IList<Vector3> path, FrontRoomsStructureProfiles.Section s, FrontRoomsStructureProfiles.SweepOptions o, Material m)
    {
        if (m == null) return;
        sv.Clear(); sn.Clear(); suv.Clear(); st.Clear();
        FrontRoomsStructureProfiles.Sweep(sv, sn, suv, st, path, Vector3.up, s, o);
        if (st.Count > 0) kit.Mesh.Append(sv, sn, suv, st, m, false);
    }

    static Vector3 W(FrontRoomsStructuresKit kit, Vector3 local) => kit.Root != null ? local + kit.Root.position : local;

    // ---------------------------------------------------------------- the lower room's side (KitRow's Below calls these)

    /// <summary>
    /// The plenum round a void through a storey (V1's "plenum ... down to the lower grid, the grid cut back at the void"): in the
    /// lower room's box x0..x1 by z0..z1 (district-local) and round the void vx0..vx1 by vz0..vz1, a dark lining on the slab's
    /// soffit (fy - SlabSoffit) and on the lower ceiling's top (ceilTop), dark closures on the room's sides between them, a dark
    /// skin on the cut ceiling's edge over the grid's trim, and the trim itself: a 7/8 in white angle along the cut edge at the
    /// ceiling's plane (ceilBottom), its leg under the tiles. Render only; NEW only.
    /// </summary>
    public static void Plenum(FrontRoomsStructuresKit kit, float x0, float x1, float z0, float z1, float vx0, float vx1, float vz0, float vz1,
        float fy, float ceilBottom, float ceilTop)
    {
        if (kit == null || !kit.New) return;
        // a dark grey, not black, so the slab, the beam and the plenum read as bands of their own (V1's lining, review SP3-F15)
        var lining = FrontRoomsPoolMaterials.Lit("KIT plenum lining", new Color(.10f, .10f, .10f), .2f);
        var soffit = fy - SlabSoffit - .002f;
        var up = Vector3.up;
        // the soffit's lining (facing down) and the ceiling's top (facing up), each round the void in four pieces
        Ring(kit, x0, x1, z0, z1, vx0, vx1, vz0, vz1, soffit, -1f, lining);
        Ring(kit, x0, x1, z0, z1, vx0 - .002f, vx1 + .002f, vz0 - .002f, vz1 + .002f, ceilTop + .001f, 1f, lining);
        // the closures on the room's four sides, from the ceiling's top to the soffit, facing in
        if (soffit > ceilTop + .01f)
        {
            kit.QuadPlanar(new Vector3(x0, ceilTop, z0), new Vector3(x0, ceilTop, z1), new Vector3(x0, soffit, z1), new Vector3(x0, soffit, z0), Vector3.right, lining);
            kit.QuadPlanar(new Vector3(x1, ceilTop, z1), new Vector3(x1, ceilTop, z0), new Vector3(x1, soffit, z0), new Vector3(x1, soffit, z1), Vector3.left, lining);
            kit.QuadPlanar(new Vector3(x1, ceilTop, z0), new Vector3(x0, ceilTop, z0), new Vector3(x0, soffit, z0), new Vector3(x1, soffit, z0), Vector3.forward, lining);
            kit.QuadPlanar(new Vector3(x0, ceilTop, z1), new Vector3(x1, ceilTop, z1), new Vector3(x1, soffit, z1), new Vector3(x0, soffit, z1), Vector3.back, lining);
        }
        // the cut ceiling's edge: the lid's side faces stand 2 mm behind the void's lines; a dark skin 1.5 mm behind the lines
        // over them above the trim, then the trim (white angle) with its face 1 mm behind the lines
        const float Angle = .0222f, Skin = .0015f, Face = .001f, SkinOver = .003f;
        var skinBottom = ceilBottom + Angle;
        // the skin stands 3 mm over the ceiling's top, so no sliver of the lid's own top shows between it and the top's lining
        var skinTop = ceilTop + SkinOver;
        if (ceilTop > skinBottom + .002f)
        {
            kit.QuadPlanar(new Vector3(vx0, skinBottom, vz0 - Skin), new Vector3(vx1, skinBottom, vz0 - Skin), new Vector3(vx1, skinTop, vz0 - Skin), new Vector3(vx0, skinTop, vz0 - Skin), Vector3.forward, lining);
            kit.QuadPlanar(new Vector3(vx1, skinBottom, vz1 + Skin), new Vector3(vx0, skinBottom, vz1 + Skin), new Vector3(vx0, skinTop, vz1 + Skin), new Vector3(vx1, skinTop, vz1 + Skin), Vector3.back, lining);
            kit.QuadPlanar(new Vector3(vx0 - Skin, skinBottom, vz1), new Vector3(vx0 - Skin, skinBottom, vz0), new Vector3(vx0 - Skin, skinTop, vz0), new Vector3(vx0 - Skin, skinTop, vz1), Vector3.right, lining);
            kit.QuadPlanar(new Vector3(vx1 + Skin, skinBottom, vz0), new Vector3(vx1 + Skin, skinBottom, vz1), new Vector3(vx1 + Skin, skinTop, vz1), new Vector3(vx1 + Skin, skinTop, vz0), Vector3.left, lining);
        }
        var trim = FrontRoomsStructuresAssets.TrimSheet();
        var white = trim != null ? trim : FrontRoomsPoolMaterials.Lit("KIT grid trim", new Color(.86f, .86f, .84f), .35f);
        var sec = new FrontRoomsStructureProfiles.Section("grid edge angle",
            new[] { new Vector2(-Angle, 0f), new Vector2(0f, 0f), new Vector2(0f, Angle) }, new[] { true, true, true }, false);
        var o = FrontRoomsStructureProfiles.SweepOptions.Default;
        o.plumb = true;
        o.creaseDeg = 10f;
        if (trim != null)
        {
            o.vRange = FrontRoomsStructureProfiles.StripV(FrontRoomsStructureProfiles.Strip.WallAngle);
            o.uScale = 1f / FrontRoomsStructureProfiles.TrimMetres;
        }
        // a closed loop round the void, walked so the angle's face (+x) looks into the void: clockwise seen from above
        var y = ceilBottom;
        var loop = new List<Vector3>
        {
            new Vector3((vx0 + vx1) * .5f, y, vz0 - Face), new Vector3(vx0 - Face, y, vz0 - Face), new Vector3(vx0 - Face, y, vz1 + Face),
            new Vector3(vx1 + Face, y, vz1 + Face), new Vector3(vx1 + Face, y, vz0 - Face), new Vector3((vx0 + vx1) * .5f, y, vz0 - Face),
        };
        if (Vector3.Dot(Vector3.Cross(up, (loop[1] - loop[0]).normalized), Vector3.forward) < 0f) loop.Reverse();
        o.u0 = FrontRoomsStructureProfiles.WorldU(W(kit, loop[0]), loop[1] - loop[0]) * (trim != null ? 1f / FrontRoomsStructureProfiles.TrimMetres : 1f);
        Sweep(kit, loop, sec, o, white);
    }

    // A flat lining round a void in four pieces (facing up when side > 0, down when side < 0).
    static void Ring(FrontRoomsStructuresKit kit, float x0, float x1, float z0, float z1, float vx0, float vx1, float vz0, float vz1, float y, float side, Material m)
    {
        Rect(kit, x0, z0, x1, vz0, y, side, m);
        Rect(kit, x0, vz1, x1, z1, y, side, m);
        Rect(kit, x0, vz0, vx0, vz1, y, side, m);
        Rect(kit, vx1, vz0, x1, vz1, y, side, m);
    }

    static void Rect(FrontRoomsStructuresKit kit, float xa, float za, float xb, float zb, float y, float side, Material m)
    {
        if (xb - xa < .001f || zb - za < .001f) return;
        var front = side > 0f ? Vector3.up : Vector3.down;
        kit.QuadPlanar(new Vector3(xa, y, za), new Vector3(xb, y, za), new Vector3(xb, y, zb), new Vector3(xa, y, zb), front, m);
    }

    // ---------------------------------------------------------------- runs round islands and under bridges (G5.8, F7's lanes)

    /// <summary>How far behind the void's edge line the edge beam's coated flanges stand (the pour stop's face is 2 mm proud of it).</summary>
    public static float BeamFaceBack { get { return BeamSetBack - PourStopProud; } }

    /// <summary>The coated beam's width: W16x26's flange and the fireproofing on both its edges.</summary>
    public static float BeamWidth { get { return BeamB + 2f * Sfrm; } }

    /// <summary>
    /// The pour stop along one run of slab edges at one floor level (structures G5.8: Level0Beyond's F7, whose lanes run round two
    /// islands and under four bridges): Section's plate swept as one piece, so it turns every corner of the run mitred where
    /// Section's pieces, one a cell edge, stop square (a 2 mm notch at an outside corner). 'path' on the edge lines in plan (y
    /// ignored), walked so the section's +x (Cross(up, along)) points into the void; fy the floor's top. Render only; NEW only.
    /// </summary>
    public static void PourStopRun(FrontRoomsStructuresKit kit, IList<Vector3> path, float fy)
    {
        if (kit == null || !kit.New) return;
        var top = fy - .014f;
        var h = top - (fy - SlabSoffit);
        var run = Lift(path, top);
        if (run.Count < 2 || h <= .02f) return;
        var trim = FrontRoomsStructuresAssets.TrimSheet();
        var plate = trim != null ? trim : FrontRoomsPoolMaterials.Surface("RunB_GalvSteel", new Color(.6f, .62f, .63f));
        // Section's plate with its face carried 2 mm proud in the section itself, so the mitres keep the face parallel to the lines
        var ps = new FrontRoomsStructureProfiles.Section("pour stop",
            new[] { new Vector2(PourStopProud - PourStopLeg, -h), new Vector2(PourStopProud, -h), new Vector2(PourStopProud, 0f) }, new[] { true, true, true }, false);
        var o = FrontRoomsStructureProfiles.SweepOptions.Default;
        o.plumb = true;
        o.creaseDeg = 10f;
        if (trim != null)
        {
            o.vRange = FrontRoomsStructureProfiles.StripV(FrontRoomsStructureProfiles.Strip.PourStop);
            o.uScale = 1f / FrontRoomsStructureProfiles.TrimMetres;
            o.u0 = FrontRoomsStructureProfiles.WorldU(W(kit, run[0]), run[1] - run[0]) / FrontRoomsStructureProfiles.TrimMetres;
        }
        else o.u0 = FrontRoomsStructureProfiles.WorldU(W(kit, run[0]), run[1] - run[0]);
        Sweep(kit, run, ps, o, plate);
    }

    /// <summary>
    /// The edge beam round a closed framing line (G5.8: F7's ring and islands): 'corners' the line's corners in plan (y ignored, at
    /// least three), walked as PourStopRun's; Section's W16x26 in fireproofing, its top at the slab's soffit and its flanges 25 mm
    /// behind the pour stop's face, mitred at every corner: an island's corners stand out in the void, where Section's run-on past
    /// an edge's ends would put 0.25 of beam out into the lane. One sweep from the middle of the first side (give the side a bridge
    /// hides, for the texture's seam). The beam counts as touching for the bevels (an occluder per side), so a wall carried up to
    /// its soffit keeps a square head. Render only; NEW only.
    /// </summary>
    public static void BeamLoop(FrontRoomsStructuresKit kit, IList<Vector3> corners, float fy)
    {
        if (kit == null || !kit.New || corners == null || corners.Count < 3) return;
        var soffit = fy - SlabSoffit;
        var n = corners.Count;
        var loop = new List<Vector3>(n + 2);
        var c0 = corners[0];
        var c1 = corners[1];
        c0.y = c1.y = soffit;
        loop.Add((c0 + c1) * .5f);
        for (var i = 1; i <= n; i++)
        {
            var c = corners[i % n];
            c.y = soffit;
            loop.Add(c);
        }
        loop.Add(loop[0]);
        var fire = FrontRoomsPoolMaterials.Surface("Prop_Fireproofing", new Color(.80f, .79f, .76f));
        // Section's coated W16x26, its web as far behind the lines as Section puts it, carried in the section so the mitres hold it
        var beam = Shifted(FrontRoomsStructureProfiles.IBeam(BeamD + Sfrm, BeamWidth, BeamTf + Sfrm, BeamTw + 2f * Sfrm), -(BeamFaceBack + BeamWidth * .5f));
        var o = FrontRoomsStructureProfiles.SweepOptions.Default;
        o.plumb = true;
        o.creaseDeg = 10f;
        o.u0 = FrontRoomsStructureProfiles.WorldU(W(kit, loop[0]), loop[1] - loop[0]);
        Sweep(kit, loop, beam, o, fire);
        // each side's coated beam as a box the bevels see, corner to corner (Mesh.Occluder: not drawn)
        var depth = BeamD + Sfrm;
        for (var i = 0; i < n; i++)
        {
            var a = corners[i];
            var b = corners[(i + 1) % n];
            a.y = b.y = 0f;
            var len = Vector3.Distance(a, b);
            if (len < 1e-3f) continue;
            var t = (b - a) / len;
            var intoFloor = -Vector3.Cross(Vector3.up, t);
            kit.Mesh.Occluder((a + b) * .5f + intoFloor * (BeamFaceBack + BeamWidth * .5f) + Vector3.up * (soffit - depth * .5f),
                new Vector3(BeamWidth, depth, len), Quaternion.LookRotation(t, Vector3.up));
        }
    }

    /// <summary>
    /// The plenum under an island (G5.8: F7's islands, slabs x0..x1 by z0..z1 at floor fy over a lower ceiling of the same footprint,
    /// soffit ceilBottom, top ceilTop, voids on every side): Plenum's dark linings on the slab's soffit and the ceiling's top, the
    /// cut ceiling's dark skin all round and its white 7/8 in trim angle, turned outward (the island's corners are outside corners).
    /// No closures: under the beams the plenum stays open to the voids, as V1's does; from the floors round it the eye looks down
    /// into it, onto the ceiling's lining. 'lining' null: Plenum's. Render only; NEW only.
    /// </summary>
    public static void IslandPlenum(FrontRoomsStructuresKit kit, float x0, float x1, float z0, float z1, float fy, float ceilBottom, float ceilTop,
        Material lining = null)
    {
        if (kit == null || !kit.New || x1 - x0 < .01f || z1 - z0 < .01f) return;
        if (lining == null) lining = FrontRoomsPoolMaterials.Lit("KIT plenum lining", new Color(.10f, .10f, .10f), .2f);
        // the slab's soffit (facing down) and the ceiling's top (facing up), each over the whole footprint
        SoffitLining(kit, x0, x1, z0, z1, fy, lining);
        Rect(kit, x0, z0, x1, z1, ceilTop + .001f, 1f, lining);
        // the cut ceiling's edge: the lid's sides stand on the lines; Plenum's layers, measured from them: a dark skin 0.5 mm proud over
        // the trim, each side run on to the next side's plane so the outside corners close, and the trim's face 1 mm proud. The trim
        // hangs 1 mm under the ceiling's soffit (the tile rests on its leg), so its leg never lies in the tile's plane
        const float Angle = .0222f, Skin = .0005f, Face = .001f, SkinOver = .003f, Drop = .001f;
        var y = ceilBottom - Drop;
        var skinBottom = y + Angle;
        var skinTop = ceilTop + SkinOver;
        if (skinTop > skinBottom + .002f)
        {
            kit.QuadPlanar(new Vector3(x0 - Skin, skinBottom, z0 - Skin), new Vector3(x1 + Skin, skinBottom, z0 - Skin), new Vector3(x1 + Skin, skinTop, z0 - Skin), new Vector3(x0 - Skin, skinTop, z0 - Skin), Vector3.back, lining);
            kit.QuadPlanar(new Vector3(x1 + Skin, skinBottom, z1 + Skin), new Vector3(x0 - Skin, skinBottom, z1 + Skin), new Vector3(x0 - Skin, skinTop, z1 + Skin), new Vector3(x1 + Skin, skinTop, z1 + Skin), Vector3.forward, lining);
            kit.QuadPlanar(new Vector3(x0 - Skin, skinBottom, z1 + Skin), new Vector3(x0 - Skin, skinBottom, z0 - Skin), new Vector3(x0 - Skin, skinTop, z0 - Skin), new Vector3(x0 - Skin, skinTop, z1 + Skin), Vector3.left, lining);
            kit.QuadPlanar(new Vector3(x1 + Skin, skinBottom, z0 - Skin), new Vector3(x1 + Skin, skinBottom, z1 + Skin), new Vector3(x1 + Skin, skinTop, z1 + Skin), new Vector3(x1 + Skin, skinTop, z0 - Skin), Vector3.right, lining);
        }
        var trim = FrontRoomsStructuresAssets.TrimSheet();
        var white = trim != null ? trim : FrontRoomsPoolMaterials.Lit("KIT grid trim", new Color(.86f, .86f, .84f), .35f);
        var sec = new FrontRoomsStructureProfiles.Section("grid edge angle",
            new[] { new Vector2(-Angle, 0f), new Vector2(0f, 0f), new Vector2(0f, Angle) }, new[] { true, true, true }, false);
        var o = FrontRoomsStructureProfiles.SweepOptions.Default;
        o.plumb = true;
        o.creaseDeg = 10f;
        if (trim != null)
        {
            o.vRange = FrontRoomsStructureProfiles.StripV(FrontRoomsStructureProfiles.Strip.WallAngle);
            o.uScale = 1f / FrontRoomsStructureProfiles.TrimMetres;
        }
        // a closed loop round the island, walked so the angle's face (+x) looks out into the void: anticlockwise seen from above, from
        // the middle of the west side (where F7's bridges meet the islands)
        var zm = (z0 + z1) * .5f;
        var loop = new List<Vector3>
        {
            new Vector3(x0 - Face, y, zm), new Vector3(x0 - Face, y, z0 - Face), new Vector3(x1 + Face, y, z0 - Face),
            new Vector3(x1 + Face, y, z1 + Face), new Vector3(x0 - Face, y, z1 + Face), new Vector3(x0 - Face, y, zm),
        };
        o.u0 = FrontRoomsStructureProfiles.WorldU(W(kit, loop[0]), loop[1] - loop[0]) * (trim != null ? 1f / FrontRoomsStructureProfiles.TrimMetres : 1f);
        Sweep(kit, loop, sec, o, white);
    }

    /// <summary>A slab's soffit lining (G5.8: under F7's islands and bridges, whose slabs are the kit's boxes): x0..x1 by z0..z1, 2 mm
    /// under the soffit (floor fy, SlabSoffit under it), facing down, so the pour stop's leg stays behind it. 'lining' null: Plenum's.
    /// Render only; NEW only.</summary>
    public static void SoffitLining(FrontRoomsStructuresKit kit, float x0, float x1, float z0, float z1, float fy, Material lining = null)
    {
        if (kit == null || !kit.New) return;
        if (lining == null) lining = FrontRoomsPoolMaterials.Lit("KIT plenum lining", new Color(.10f, .10f, .10f), .2f);
        Rect(kit, Mathf.Min(x0, x1), Mathf.Min(z0, z1), Mathf.Max(x0, x1), Mathf.Max(z0, z1), fy - SlabSoffit - .002f, -1f, lining);
    }

    // The path's points at height y, repeats dropped.
    static List<Vector3> Lift(IList<Vector3> path, float y)
    {
        var list = new List<Vector3>();
        if (path == null) return list;
        foreach (var p in path)
        {
            var q = new Vector3(p.x, y, p.z);
            if (list.Count == 0 || (q - list[list.Count - 1]).sqrMagnitude > 1e-8f) list.Add(q);
        }
        return list;
    }

    // A section moved across by dx (its +x into the void), so a sweep's mitres keep its faces parallel to the lines.
    static FrontRoomsStructureProfiles.Section Shifted(FrontRoomsStructureProfiles.Section s, float dx)
    {
        var p = new Vector2[s.P.Length];
        for (var i = 0; i < p.Length; i++) p[i] = new Vector2(s.P[i].x + dx, s.P[i].y);
        return new FrontRoomsStructureProfiles.Section(s.Name, p, (bool[])s.Hard.Clone(), s.Closed);
    }
}
