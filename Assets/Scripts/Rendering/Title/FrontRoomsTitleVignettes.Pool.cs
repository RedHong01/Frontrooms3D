using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The title stream's two pool rooms (Pool, and Descent's DarkPool) built to image 1's standard (line game visual, stage
/// STREAM-POOL, 2026-11-12). Red's ask, 2026-11-12 in this line's chat with a screenshot of this room through the open PD-A doors:
/// the pool here was far too shallow to read as a real swimming pool; add the finished ring buoys on both sides; make the room's
/// pool structure reasonable; its lamps were not really integrated; many stream assets were still the old ones (verbatim in
/// Documentation/TITLE_SEQUENCE.md, "The stream's pool room to image 1's standard"). Binding: 2026-11-07 21:54:49, keep image 1's
/// water, tile, terrain and spatial design (scene 4's SP1 / SP2 / SP6) lit by image 2's lamps (the zone lamps line's P1-A / P2-A).
///
/// What the room is (room space: x across, z from the entrance door line, y up from the deck):
///   - a tiled CAUSEWAY on the doors' axis (x +-1.25, door to door): the title camera's path and the player's walk keep their line,
///     never over water; dry END DECKS 1.48 m deep at both doors (the walnut or PD-A leaves never swing over water) and SIDE DECKS
///     1.17 m wide along both long walls, so every basin has deck on all four sides (as image 2's hall and SP2's F0 basin);
///   - two BASINS (x 1.25..4.45 each side, z 1.5..10.5: 3.2 x 9.0 m), a real depth: 1.07 m (3 ft 6 in) at the foot of the entry
///     steps, a 1:15 fall to 1.52 m (5 ft) and a flat deep end with its main drain (ANSI/NSPI-1 1991 public pools: at most 1:12
///     before 5 ft); water 50 mm under the deck behind image 1's ROLL-OUT edge (FrontRoomsStructureCurveTile.Edge.RollOut, Red's
///     ask 1 for SP1 and SP2 F0: the tiled curb with its r 15 bullnose, the flush porcelain finger grate behind it);
///   - entry STEPS across each basin's shallow end (three treads 0.30 deep, risers 0.27-0.28, Red's dark nosing L of 10-31 on every
///     nose) and no ladder (image 1's own rule: the ways out are steps; no handrails, as image 1's catch pools);
///   - the pool's cove r 50 at every basin wall's foot, a cove base along the room's walls on the decks (G5), the aqua course at
///     1.05-1.35 m as before, a lane line with T ends and an end-wall target in the dark Lane mosaic, a main drain in its Lane square,
///     return inlets 0.30 m under the water, deck drains and framed blank depth inlays (image 1's G2-d kits and pieces, as scene 4
///     places them);
///   - the RING BUOYS (Kit_RingBuoy, image 1's G2-d kit) on both sides of the far door, on the deep end's wall over its end deck, each
///     on its basin's axis (lifesaving gear by the deep water, reachable from the deck; seen framed by the doors from the room before);
///   - the LAMPS of image 2 as the zone lamps line built them (FrontRoomsLampKit): P1-A wall boxes, one per 6 m bay on both long
///     walls (z 3 and 9) at 2.05 m, each with its up-light thrown 30 degrees off the wall and its bounce coming down from the lit
///     ceiling 1.2 m out (the map's rig, scene 4's DownFill; the bounce follows its box: FrontRoomsTitleVignette.follow); P2-A wet
///     niches on each basin's outer wall at 3 m centres (z 3, 6, 9), the ring 0.70 m under the water, registered with the water
///     (FrontRoomsWaterSubmerged.RegisterNiche) while it is on. The slot's twelve L03 are put away (the room has its own lamps).
///     The dark pool: the same room with every wall box dead (no light, a dark lens and no lit patch) and its niches the only light.
/// The player after the handoff is the game's CharacterController (gravity on: without a guard it steps off the curb, drops to the
/// basin's bed 1.1 m down and has no way out; STREAM-POOL's walk test, 2026-11-12 22:05), so every basin is fenced by its EDGE
/// GUARDS: four invisible box colliders standing on the deck on the basin's faces, PoolGuardHeight tall and PoolGuardThick thick. The
/// player stops on the roll-out curb (the capsule's 0.30 m radius off the face) and looks down into the water; nobody falls in and
/// nobody walks on the water. keepOut holds the basins' plans (InTitleWater answers over them; no player foot is ever there).
/// Everything here is render only but the decks' and basins' colliders (as the old sills and basin). ASCII only.
/// </summary>
public static partial class FrontRoomsTitleVignettes
{
    // ---------------------------------------------------------------------------------------------------------- the plan
    /// <summary>The water line: 50 mm under the deck behind the roll-out curb (image 1's SP1 / SP2 F0 and KIT's roll-out bay).</summary>
    public const float PoolWater = -.05f;
    /// <summary>The basins' inner faces (the causeway's edges, x +-) and outer faces (the side decks' edges, x +-).</summary>
    public const float PoolCausewayHalf = 1.25f, PoolBasinOuter = 4.45f;
    /// <summary>The basins' shallow-end and deep-end faces (z): the end decks before the doors are 1.48 m deep.</summary>
    public const float PoolBasinZ0 = 1.5f, PoolBasinZ1 = 10.5f;
    /// <summary>The entry steps: three treads this deep, the top one this far under the deck, then this rise a step.</summary>
    public const float PoolStepTread = .30f, PoolTopTread = -.30f, PoolStepRise = .27f;
    public const int PoolSteps = 3;
    /// <summary>The basin floor at the foot of the steps (1.07 m of water) and at the deep end (1.52 m), the deep end's flat run.</summary>
    public const float PoolShallowFloor = -1.12f, PoolDeepFloor = -1.57f, PoolDeepFlat = 1.5f;
    /// <summary>The aqua course on the room's walls (the old band's world heights: deck + 1.05 .. 1.35).</summary>
    public const float PoolBand0 = 1.05f, PoolBand1 = 1.35f;
    /// <summary>The roll-out edge's pool face reaches this far under the deck (the top tread's level); the basin tile starts there.</summary>
    public const float PoolEdgeDrop = .30f;
    /// <summary>The water's colour (FrontRoomsWaterSurface.absorbScale): image 1's deep basins under scene 4's water look W-D
    /// (Turquoise, AbsorbDeep 4: the look scene 4 opens on, FrontRoomsStructuresWater). The 11-05 ankle water took 12 to look deep at
    /// 0.12 m; at 1.07-1.52 m image 1's 4 is already a deeper colour (absorption 4 x 1.3 m against 12 x 0.12 m) with the floor and
    /// walls still seen.</summary>
    public static float PoolAbsorbScale = 4f;
    /// <summary>P1-A: the boxes' bays (z), their mount on the long walls (m over the deck), the up-light and the bounce.</summary>
    public static readonly float[] PoolBoxBays = { 3f, 9f };
    public const float PoolBoxMount = 2.05f;
    public const float PoolBoxUpRange = 4f, PoolBoxBounceRange = 8f, PoolBoxBounceOut = 1.2f;
    /// <summary>The boxes' up-lights and bounces and the niches at full output (static so a tool may set them before the bank is
    /// built: the look rounds of STREAM-POOL; the game never changes them).</summary>
    public static float PoolBoxUpIntensity = 2.0f, PoolBoxBounceIntensity = 14f, PoolNicheIntensity = 2.4f;
    /// <summary>The metal-halide white (the map's rig) and its lens drive (the light's colour x 1.65).</summary>
    public static readonly Color PoolBoxColour = new Color(.90f, .97f, 1f);
    public const float PoolBoxLensPeak = 1.65f;
    /// <summary>P2-A: the niches' places (z), the ring under the water, the light out of the ring and its aim down, and its output.</summary>
    public static readonly float[] PoolNicheBays = { 3f, 6f, 9f };
    public const float PoolNicheRing = .70f, PoolNicheOut = .12f, PoolNicheAimDown = .22f;
    public const float PoolNicheRange = 6f, PoolNicheLensPeak = 2.2f;
    /// <summary>The lit pool's niches (the map's pool level rig) and the dark pool's (today's dark pool, kept).</summary>
    public static readonly Color PoolNicheColour = new Color(.55f, .92f, 1f), DarkNicheColour = new Color(.62f, .92f, 1f);
    public const float DarkNicheIntensity = 1.6f, DarkNicheRange = 5f, DarkNicheLensPeak = 3.2f;
    /// <summary>The ring buoys' bracket on the deep end's wall (m over the deck): the ring hangs 0.95-1.45 m, 0.13 m off the wall, on its
    /// basin's axis either side of the far door.</summary>
    public const float PoolBuoyBracket = 1.45f;
    /// <summary>The basins' edge guards (invisible box colliders on the deck on each basin's faces, the player stops at them on the
    /// curb): their height (under the 2.9 m ceiling, over any eye) and thickness.</summary>
    public const float PoolGuardHeight = 2.6f, PoolGuardThick = .06f;
    /// <summary>The caustic nets' source radius for the boxes' bounces (m): a lit ceiling patch is a broad source.</summary>
    public static float PoolCausticRadius = .6f;
    /// <summary>The deck's tile and the basin mosaic's (world-planar, from 0).</summary>
    const float DeckTile = .15f, MosaicTile = .025f;

    /// <summary>The basin floor's height at room z (the steps' foot, the fall, the deep end's flat).</summary>
    public static float PoolFloorAt(float z)
    {
        var z0 = PoolBasinZ0 + PoolSteps * PoolStepTread;
        var z1 = PoolBasinZ1 - PoolDeepFlat;
        if (z <= z0) return PoolShallowFloor;
        if (z >= z1) return PoolDeepFloor;
        return Mathf.Lerp(PoolShallowFloor, PoolDeepFloor, (z - z0) / (z1 - z0));
    }

    static FrontRoomsTitleVignette Pool(Transform bank, bool dark)
    {
        var v = Begin(dark ? FrontRoomsRoomStream.TitleFamily.DarkPool : FrontRoomsRoomStream.TitleFamily.Pool, bank, dark ? "Pool dark" : "Pool level");
        var t = v.root.transform;
        var phone = Phone;
        var field = PoolTile("Field", FrontRoomsPoolMaterials.Tile);
        var course = PoolTile("Course", FrontRoomsPoolMaterials.Band);
        v.wall = field;
        v.ceiling = field;
        v.floor = null;
        v.hideShellFloor = true;
        v.hideBaseboards = true;
        v.reflectionZone = dark ? "PoolDead" : "PoolLevel";
        // the surfaces at the water's edge take the wet band and the meniscus at the water line (FrontRoomsPoolTile.ForWater: the
        // rooms stand at y 0, so room y is world y)
        var wetField = WaterTile("Field", field);
        var wetMosaic = WaterTile("Mosaic", PoolTile("Mosaic", FrontRoomsPoolMaterials.Tile));
        var wetLane = WaterTile("Lane", null);
        var parts = new PoolMesh();
        // ---------------------------------------------------------------- decks and causeway (the old sills' slab, colliders kept)
        var decks = new GameObject("pool decks").transform;
        decks.SetParent(t, false);
        DeckSlab(decks, "pool deck entry", -SideFace, SideFace, -.02f, PoolBasinZ0, field);
        DeckSlab(decks, "pool deck far", -SideFace, SideFace, PoolBasinZ1, L + .02f, field);
        DeckSlab(decks, "pool causeway", -PoolCausewayHalf, PoolCausewayHalf, PoolBasinZ0, PoolBasinZ1, field);
        DeckSlab(decks, "pool deck left", -SideFace, -PoolBasinOuter, PoolBasinZ0, PoolBasinZ1, field);
        DeckSlab(decks, "pool deck right", PoolBasinOuter, SideFace, PoolBasinZ0, PoolBasinZ1, field);
        // ---------------------------------------------------------------- the two basins
        var keep = new List<Rect>(2);
        var waterRects = new List<Rect>(2);
        for (var s = -1; s <= 1; s += 2)
        {
            var xa = s < 0 ? -PoolBasinOuter : PoolCausewayHalf;
            var xb = s < 0 ? -PoolCausewayHalf : PoolBasinOuter;
            Basin(parts, t, s, xa, xb, wetField, wetMosaic, wetLane);
            keep.Add(Rect.MinMaxRect(xa, PoolBasinZ0, xb, PoolBasinZ1));
            waterRects.Add(Rect.MinMaxRect(xa, PoolBasinZ0, xb, PoolBasinZ1));
        }
        v.keepOut = keep.ToArray();
        // ---------------------------------------------------------------- the room's walls on the decks
        // The aqua course (the level's one accent) on every face at deck + 1.05 .. 1.35, 2 mm proud, round the doors' casings.
        var casing = FrontRoomsDoubleDoorKit.TrimStopHalfFor(FrontRoomsDoubleDoorKit.Zone.Pool);
        for (var s = -1; s <= 1; s += 2)
            Slab(t, s < 0 ? "pool band left" : "pool band right", new Vector3(s * (SideFace - .001f), (PoolBand0 + PoolBand1) * .5f, L * .5f),
                new Vector3(.002f, PoolBand1 - PoolBand0, L - 2f * EndFace), course, false, ShadowCastingMode.Off);
        for (var e = 0; e < 2; e++)
        {
            var z = e == 0 ? EndFace + .006f : L - EndFace - .006f;
            var span = SideFace - casing;
            for (var s = -1; s <= 1; s += 2)
                Slab(t, "pool band end " + e + (s < 0 ? " left" : " right"), new Vector3(s * (casing + span * .5f), (PoolBand0 + PoolBand1) * .5f, z),
                    new Vector3(span, PoolBand1 - PoolBand0, .002f), course, false, ShadowCastingMode.Off);
        }
        // The cove base at the walls' feet on the decks (G5; Prop_PoolTile_Cove r 50 with its flats), from one door casing round the
        // long wall to the other, the wall on the walker's left.
        var dryCove = PoolTile("Cove", null);
        if (dryCove != null)
            for (var s = -1; s <= 1; s += 2)
            {
                var a = new Vector3(s * casing, 0f, s < 0 ? EndFace : L - EndFace);
                var b = new Vector3(s * SideFace, 0f, s < 0 ? EndFace : L - EndFace);
                var c = new Vector3(s * SideFace, 0f, s < 0 ? L - EndFace : EndFace);
                var d = new Vector3(s * casing, 0f, s < 0 ? L - EndFace : EndFace);
                CoveSweep(parts, dryCove, new[] { a, b, c, d });
            }
        parts.Flush(t, "pool tile ", ShadowCastingMode.On);
        // ---------------------------------------------------------------- image 1's kits on the decks and in the basins
        var kits = new GameObject("pool fittings").transform;
        kits.SetParent(t, false);
        for (var s = -1; s <= 1; s += 2)
        {
            var mid = s * (PoolCausewayHalf + PoolBasinOuter) * .5f;
            var outer = s * PoolBasinOuter;
            // the ring buoys either side of the far door, on the deep end's wall over its end deck, each on its basin's axis
            if (FrontRoomsKitLibrary.Has("Kit_RingBuoy"))
                WallKit(kits, "Kit_RingBuoy", new Vector3(mid, PoolBuoyBracket, L - EndFace), Vector3.back, s < 0 ? "pool ring buoy left" : "pool ring buoy right");
            // the main drain at the deepest point, in the middle of the deep end's flat run (its Lane square is the basin's)
            if (FrontRoomsKitLibrary.Has("Kit_MainDrainGrate"))
                FrontRoomsKitLibrary.Spawn("Kit_MainDrainGrate", kits, new Vector3(mid, PoolDeepFloor + .001f, PoolBasinZ1 - PoolDeepFlat * .5f), 0f, null, false, "pool main drain " + (s < 0 ? "left" : "right"), false);
            // return inlets 0.30 m under the water on the outer wall, between the niches
            if (FrontRoomsKitLibrary.Has("Kit_ReturnInlet"))
                for (var k = 0; k < 2; k++)
                    WallKit(kits, "Kit_ReturnInlet", new Vector3(outer, PoolWater - .30f, k == 0 ? 4.5f : 7.5f), new Vector3(-s, 0f, 0f), "pool return inlet " + (s < 0 ? "left " : "right ") + k);
            // deck drains on the side decks, each on the centre of its 150 mm tile
            if (FrontRoomsKitLibrary.Has("Kit_FloorDrain"))
                for (var k = 0; k < 2; k++)
                    FrontRoomsKitLibrary.Spawn("Kit_FloorDrain", kits, new Vector3(s * 5.025f, 0f, k == 0 ? 4.575f : 7.425f), 0f, null, false, "pool deck drain " + (s < 0 ? "left " : "right ") + k, false);
        }
        DepthInlays(t, field);
        // ---------------------------------------------------------------- the lamps
        PoolLamps(v, t, dark, phone);
        // ---------------------------------------------------------------- the water, its probe, its zone
        var water = PoolWaterBody(t, waterRects, PoolWater, H - PoolWater, PoolAbsorbScale,
            new Vector2(SideFace - PoolBasinOuter, PoolBasinZ0 - EndFace), (PoolShallowFloor + PoolDeepFloor) * -.5f + PoolWater);
        if (water != null) v.seenOnly = new[] { water };
        v.causticRadius = PoolCausticRadius;
        // The lamps held in the glaze (title_renovation, scene 4's GZ-A): the lit pool's box probe, captured by the stream once per
        // attach; desktop only (phones keep Refl_PoolLevel). The dark pool keeps Refl_PoolDead: its niches stand under the water.
        if (!dark && !phone) v.glaze = FrontRoomsTitlePoolGlaze.Build(t, PoolWater, PoolDeepFloor, SideFace, EndFace);
        var zone = dark ? "PoolDark" : "PoolLevel";
        var box = new Vector3(SideFace * 2f, H - PoolDeepFloor, L - .3f);
        var centre = new Vector3(0f, (H + PoolDeepFloor) * .5f, L * .5f);
        Grade(t, zone, centre, box, 1f);
        ZoneLook(t, zone, centre, box, 1f, PoolWater);
        return v;
    }

    // ---------------------------------------------------------------------------------------------------------- one basin
    static void Basin(PoolMesh parts, Transform t, int s, float xa, float xb, Material wetField, Material wetMosaic, Material wetLane)
    {
        var z0 = PoolBasinZ0;
        var z1 = PoolBasinZ1;
        var zFoot = z0 + PoolSteps * PoolStepTread;
        var zFlat = z1 - PoolDeepFlat;
        var top = -PoolEdgeDrop;
        // its four tiled faces under the edge (the long faces follow the floor; the shallow end's is the steps' back, under the edge)
        var zs = new[] { z0, zFoot, zFlat, z1 };
        for (var k = 0; k < zs.Length - 1; k++)
        {
            float za = zs[k], zb = zs[k + 1];
            float ya = k == 0 ? PoolShallowFloor : PoolFloorAt(za), yb = k == 0 ? PoolShallowFloor : PoolFloorAt(zb);
            parts.Quad(wetField, new Vector3(xa, ya, za), new Vector3(xa, yb, zb), new Vector3(xa, top, zb), new Vector3(xa, top, za), Vector3.right);
            parts.Quad(wetField, new Vector3(xb, ya, za), new Vector3(xb, yb, zb), new Vector3(xb, top, zb), new Vector3(xb, top, za), Vector3.left);
        }
        parts.Quad(wetField, new Vector3(xa, PoolDeepFloor, z1), new Vector3(xb, PoolDeepFloor, z1), new Vector3(xb, top, z1), new Vector3(xa, top, z1), Vector3.back);
        // its bed: the fall from the steps' foot, the deep end's flat (1 in mosaic)
        var bed = wetMosaic != null ? wetMosaic : wetField;
        parts.Quad(bed, new Vector3(xa, PoolShallowFloor, zFoot), new Vector3(xb, PoolShallowFloor, zFoot), new Vector3(xb, PoolDeepFloor, zFlat), new Vector3(xa, PoolDeepFloor, zFlat), Vector3.up);
        parts.Quad(bed, new Vector3(xa, PoolDeepFloor, zFlat), new Vector3(xb, PoolDeepFloor, zFlat), new Vector3(xb, PoolDeepFloor, z1), new Vector3(xa, PoolDeepFloor, z1), Vector3.up);
        // the entry steps across the shallow end: treads and risers in the basin's tile, Red's dark nosing L on every nose
        var nosing = WaterTile("Nosing", null);
        if (nosing != null) nosing = FrontRoomsStructuresAssets.FarAA(nosing, .55f);
        for (var k = 0; k < PoolSteps; k++)
        {
            var y = PoolTopTread - k * PoolStepRise;
            var yNext = k == PoolSteps - 1 ? PoolShallowFloor : PoolTopTread - (k + 1) * PoolStepRise;
            var za = z0 + k * PoolStepTread;
            var zb = za + PoolStepTread;
            parts.Quad(wetField, new Vector3(xa, y, za), new Vector3(xb, y, za), new Vector3(xb, y, zb), new Vector3(xa, y, zb), Vector3.up);
            parts.Quad(wetField, new Vector3(xa, yNext, zb), new Vector3(xb, yNext, zb), new Vector3(xb, y, zb), new Vector3(xa, y, zb), Vector3.forward);
            if (nosing != null)
                parts.Sweep(nosing, new[] { new Vector3(xb - .002f, y, zb), new Vector3(xa + .002f, y, zb) }, FrontRoomsStructureProfiles.PoolNosing(), 25f);
        }
        // the pool's cove r 50 at the long faces' and the deep end's feet (the walker keeps the face on the left)
        var cove = WaterTile("Cove", null);
        if (cove != null)
            CoveSweep(parts, cove, new[]
            {
                new Vector3(xa, PoolShallowFloor, zFoot), new Vector3(xa, PoolDeepFloor, zFlat), new Vector3(xa, PoolDeepFloor, z1),
                new Vector3(xb, PoolDeepFloor, z1), new Vector3(xb, PoolDeepFloor, zFlat), new Vector3(xb, PoolShallowFloor, zFoot),
            });
        // the roll-out edge round the basin at the deck, the water on the walker's left (counter-clockwise seen from above), from and
        // back to the middle of the shallow end
        string edgeKind;
        var edge = FrontRoomsStructureCurveTile.EdgeSection(FrontRoomsStructureCurveTile.Edge.RollOut, PoolEdgeDrop, out edgeKind);
        var edgeTile = WaterTile(edgeKind, wetField);
        var m = (xa + xb) * .5f;
        parts.Sweep(edgeTile, new[]
        {
            new Vector3(m, 0f, z0), new Vector3(xb, 0f, z0), new Vector3(xb, 0f, z1), new Vector3(xa, 0f, z1), new Vector3(xa, 0f, z0), new Vector3(m, 0f, z0),
        }, edge, 10f);
        // the lane line in the dark Lane mosaic (10 in wide, its T ends 1.5 m from the deep end and past the steps), the end-wall
        // target (its cross bar 0.375 m under the water, its top on the edge's pool face), the main drain's contrasting square (its
        // grate is Kit_MainDrainGrate)
        if (wetLane != null)
        {
            const float Half = .125f, Lift = .002f, TBar = .45f;
            float zA = zFoot + .6f, zB = zFlat;
            LaneStrip(parts, wetLane, m - Half, m + Half, zA, zB, Lift);
            LaneStrip(parts, wetLane, m - TBar, m + TBar, zB - 2f * Half, zB, Lift);
            LaneStrip(parts, wetLane, m - TBar, m + TBar, zA, zA + 2f * Half, Lift);
            var zw = z1 - Lift;
            parts.Quad(wetLane, new Vector3(m - Half, PoolDeepFloor, zw), new Vector3(m + Half, PoolDeepFloor, zw), new Vector3(m + Half, top, zw), new Vector3(m - Half, top, zw), Vector3.back);
            parts.Quad(wetLane, new Vector3(m - .25f, top - .25f, zw - .0005f), new Vector3(m + .25f, top - .25f, zw - .0005f), new Vector3(m + .25f, top, zw - .0005f), new Vector3(m - .25f, top, zw - .0005f), Vector3.back);
            var zd = z1 - PoolDeepFlat * .5f;
            parts.Quad(wetLane, new Vector3(m - .225f, PoolDeepFloor + Lift, zd - .225f), new Vector3(m + .225f, PoolDeepFloor + Lift, zd - .225f), new Vector3(m + .225f, PoolDeepFloor + Lift, zd + .225f), new Vector3(m - .225f, PoolDeepFloor + Lift, zd + .225f), Vector3.up);
        }
        // the bed's collider (as the old basin's); the decks carry theirs
        var bedCollider = new GameObject("pool basin bed " + (s < 0 ? "left" : "right"));
        bedCollider.transform.SetParent(t, false);
        bedCollider.transform.localPosition = new Vector3(m, PoolShallowFloor - .1f, (z0 + z1) * .5f);
        bedCollider.AddComponent<BoxCollider>().size = new Vector3(xb - xa, .2f, z1 - z0);
        // the edge guards: the opening closed by four invisible boxes on the deck on the basin's faces, their corners overlapping
        var guard = new GameObject("pool edge guard " + (s < 0 ? "left" : "right"));
        guard.transform.SetParent(t, false);
        float gy = PoolGuardHeight * .5f, zc = (z0 + z1) * .5f, len = z1 - z0 + PoolGuardThick, wid = xb - xa + PoolGuardThick;
        AddGuard(guard, new Vector3(xa, gy, zc), new Vector3(PoolGuardThick, PoolGuardHeight, len));
        AddGuard(guard, new Vector3(xb, gy, zc), new Vector3(PoolGuardThick, PoolGuardHeight, len));
        AddGuard(guard, new Vector3(m, gy, z0), new Vector3(wid, PoolGuardHeight, PoolGuardThick));
        AddGuard(guard, new Vector3(m, gy, z1), new Vector3(wid, PoolGuardHeight, PoolGuardThick));
    }

    static void AddGuard(GameObject go, Vector3 centre, Vector3 size)
    {
        var c = go.AddComponent<BoxCollider>();
        c.center = centre;
        c.size = size;
    }

    // a lane strip on the basin's bed, its corners on the fall
    static void LaneStrip(PoolMesh parts, Material m, float x0, float x1, float z0, float z1, float lift)
    {
        float y0 = PoolFloorAt(z0) + lift, y1 = PoolFloorAt(z1) + lift;
        parts.Quad(m, new Vector3(x0, y0, z0), new Vector3(x1, y0, z0), new Vector3(x1, y1, z1), new Vector3(x0, y1, z1), Vector3.up);
    }

    /// <summary>A dry deck slab (top at the deck, 0.24 m deep, as the old sills) with its collider.</summary>
    static void DeckSlab(Transform parent, string name, float x0, float x1, float z0, float z1, Material m)
    {
        Slab(parent, name, new Vector3((x0 + x1) * .5f, -.12f, (z0 + z1) * .5f), new Vector3(x1 - x0, .24f, z1 - z0), m, true, ShadowCastingMode.On);
    }

    /// <summary>The kind for the surfaces at this room's water line; the fallback when the pool look is absent.</summary>
    static Material WaterTile(string kind, Material fallback)
    {
        var m = PoolLookPresent ? FrontRoomsPoolTile.ForWater(kind, PoolWater) : null;
        return m != null ? m : fallback;
    }

    /// <summary>The cove base (and the pool's cove) as scene 4's builder lays it (FrontRoomsStructuresKit.CoveBase: the r 50 cove
    /// with its 50 mm flats, 2 mm proud, a 4 mm skirt into the faces), plumb, the face on the walker's left.</summary>
    static void CoveSweep(PoolMesh parts, Material m, IList<Vector3> path)
    {
        const float Lift = .002f, Skirt = .004f;
        var c = FrontRoomsStructureProfiles.Cove(.05f, .05f, 6);
        var n = c.P.Length;
        var p = new Vector2[n + 2];
        var vv = new float[n + 2];
        var hard = new bool[n + 2];
        p[0] = new Vector2(c.P[0].x + Lift, Lift - Skirt);
        vv[0] = c.V[0];
        for (var i = 0; i < n; i++) { p[i + 1] = c.P[i] + new Vector2(Lift, Lift); vv[i + 1] = c.V[i]; }
        p[n + 1] = new Vector2(Lift - Skirt, c.P[n - 1].y + Lift);
        vv[n + 1] = c.V[n - 1];
        hard[0] = hard[1] = hard[n] = hard[n + 1] = true;
        parts.Sweep(m, path, new FrontRoomsStructureProfiles.Section("cove r 50", p, hard, false, vv), 10f);
    }

    /// <summary>Framed blank depth inlays at the water's edge (image 1's G2-d, TM 5-662 2-5): ten whole 150 mm tiles in the dark lane
    /// colour round a 2 x 1 field of the deck's own tile, 1 mm proud, on the deck's grid, at the shallow and deep ends of both long
    /// edges of each basin, each against its roll-out edge (the grate's back edge 0.28 m from the basin's face, the frame 0.07 m
    /// behind it: a marker reads beside its own water, not in the middle of the walk); the numerals are the narrative line's
    /// words, so the field stays blank.</summary>
    static void DepthInlays(Transform t, Material deck)
    {
        var inlay = InlayTile(deck);
        if (inlay == null) return;
        var parts = new PoolMesh();
        var zs = new[] { PoolBasinZ0 + PoolSteps * PoolStepTread, PoolBasinZ1 - PoolDeepFlat };
        for (var s = -1; s <= 1; s += 2)
            for (var k = 0; k < zs.Length; k++)
            {
                var za = zs[k];
                // on the side deck and on the causeway beside this basin, each 4 tiles along and 3 across, its water side 0.35 m
                // from the basin's face (the roll-out edge's 0.28 m of curb and grate, then one 0.07 m strip of deck)
                InlayFrame(parts, inlay, s < 0 ? -5.25f : 4.80f, za, true);
                InlayFrame(parts, inlay, s < 0 ? -.90f : .45f, za, true);
            }
        parts.Flush(t, "pool depth inlay ", ShadowCastingMode.Off);
    }

    // a frame of ten tiles: x0 the frame's low x, z0 its low z (both on the 150 mm grid); 3 tiles across x, 4 along z
    static void InlayFrame(PoolMesh parts, Material m, float x0, float z0, bool alongZ)
    {
        const float T = DeckTile, Lift = .001f;
        for (var i = 0; i < 3; i++)
            for (var j = 0; j < 4; j++)
            {
                if (i == 1 && (j == 1 || j == 2)) continue;   // the 2 x 1 blank field of deck tile
                float xa = x0 + i * T, za = z0 + j * T;
                parts.Quad(m, new Vector3(xa, Lift, za), new Vector3(xa + T, Lift, za), new Vector3(xa + T, Lift, za + T), new Vector3(xa, Lift, za + T), Vector3.up);
            }
    }

    static Material inlayTile;
    static Material inlaySource;

    /// <summary>The deck's tile in the lane colour, matte as an abrasive deck tile (FrontRoomsStructurePoolFinish's inlay tile).</summary>
    static Material InlayTile(Material deck)
    {
        if (deck == null) return null;
        if (inlayTile != null && inlaySource == deck) return inlayTile;
        var lane = PoolTile("Lane", null);
        inlayTile = new Material(deck) { name = deck.name + " (title depth inlay)", hideFlags = HideFlags.DontSave };
        var c = lane != null && lane.HasProperty("_BaseColor") ? lane.GetColor("_BaseColor") : new Color(.1f, .12f, .16f, 1f);
        if (inlayTile.HasProperty("_BaseColor")) inlayTile.SetColor("_BaseColor", c);
        if (inlayTile.HasProperty("_EdgeColor")) inlayTile.SetColor("_EdgeColor", c);
        if (inlayTile.HasProperty("_TileWear")) inlayTile.SetFloat("_TileWear", 0f);
        if (inlayTile.HasProperty("_Smoothness")) inlayTile.SetFloat("_Smoothness", .45f);
        inlaySource = deck;
        return inlayTile;
    }

    // ---------------------------------------------------------------------------------------------------------- the lamps
    /// <summary>P1-A's wall boxes (lamps 0-3, each with its bounce) and P2-A's niches (lamps 4-9) of the lit pool; the dark pool's
    /// boxes dead (no lamp) and its six niches its lamps 0-5.</summary>
    static void PoolLamps(FrontRoomsTitleVignette v, Transform t, bool dark, bool phone)
    {
        v.ownLamps = true;
        v.keepSlotFixtures = false;
        v.secondDrive = FrontRoomsTitleVignette.SecondDrive.LensBlock;
        v.lampColor = dark ? DarkNicheColour : PoolBoxColour;
        v.lensColor = dark ? DarkNicheColour : PoolBoxColour;
        v.lensPeak = dark ? DarkNicheLensPeak : PoolBoxLensPeak;
        // the lit pool is pristine (image 1, A.8): a box dies one time in ten, a niche never; nothing sways (metal halide and
        // incandescent lamps do not flicker on a failing ballast: FrontRoomsRoomStream.ConfigureVignetteLamps)
        v.deadChance = dark ? 0f : .10f;
        v.unstableChance = 0f;
        var boxCount = dark ? 0 : PoolBoxBays.Length * 2;
        var nicheCount = PoolNicheBays.Length * 2;
        var count = boxCount + nicheCount;
        Alloc(v, count, true, false);
        v.follow = new Light[count];
        v.followBase = new float[count];
        v.lensColors = new Color[count];
        v.lensPeaks = new float[count];
        var niches = new List<Light>(nicheCount);
        var lamps = new GameObject("pool lamps").transform;
        lamps.SetParent(t, false);
        var i = 0;
        // P1-A on both long walls, one per 6 m bay, its glass up: the up-light 30 degrees off the wall into the room, its lit ceiling
        // the box's own patch (the second renderer, written the lens's block), its bounce down from that ceiling 1.2 m out
        var throwUp = H - PoolBoxMount;
        for (var s = -1; s <= 1; s += 2)
            for (var b = 0; b < PoolBoxBays.Length; b++)
            {
                var outward = new Vector3(-s, 0f, 0f);
                var mount = new Vector3(s * SideFace, PoolBoxMount, PoolBoxBays[b]);
                MeshRenderer glow;
                var lens = FrontRoomsLampKit.BuildWallBox(lamps, mount, Quaternion.LookRotation(outward, Vector3.up), "pool box lens " + (s < 0 ? "L" : "R") + b, phone, throwUp, out glow);
                if (dark)
                {
                    // dead: no light, a dark lens, no lit patch (a dark bay, the period's ageing read)
                    Dark(lens);
                    if (glow != null) glow.enabled = false;
                    continue;
                }
                if (lens == null) continue;
                var aim = Vector3.up * Mathf.Cos(30f * Mathf.Deg2Rad) + outward * Mathf.Sin(30f * Mathf.Deg2Rad);
                var up = SpotLight(lamps, "pool box up " + i, mount + outward * .16f + Vector3.up * .22f, Quaternion.LookRotation(aim, outward), 110f, 70f, PoolBoxColour, PoolBoxUpIntensity, PoolBoxUpRange);
                var bounce = SpotLight(lamps, "pool box bounce " + i, new Vector3(s * (SideFace - PoolBoxBounceOut), H - .05f, PoolBoxBays[b]), Quaternion.Euler(90f, 0f, 0f), 170f, 130f, PoolBoxColour, PoolBoxBounceIntensity, PoolBoxBounceRange);
                bounce.enabled = false;
                v.lens[i] = lens;
                v.second[i] = glow;
                v.lights[i] = up;
                v.baseIntensity[i] = PoolBoxUpIntensity;
                v.follow[i] = bounce;
                v.followBase[i] = PoolBoxBounceIntensity;
                v.lensColors[i] = PoolBoxColour;
                v.lensPeaks[i] = PoolBoxLensPeak;
                i++;
            }
        // P2-A on each basin's outer face at 3 m centres, facing the causeway, the ring 0.70 m under the water
        var colour = dark ? DarkNicheColour : PoolNicheColour;
        var intensity = dark ? DarkNicheIntensity : PoolNicheIntensity;
        var range = dark ? DarkNicheRange : PoolNicheRange;
        var peak = dark ? DarkNicheLensPeak : PoolNicheLensPeak;
        for (var s = -1; s <= 1; s += 2)
            for (var k = 0; k < PoolNicheBays.Length; k++)
            {
                var inward = new Vector3(-s, 0f, 0f);
                var ring = new Vector3(s * PoolBasinOuter, PoolWater - PoolNicheRing, PoolNicheBays[k]);
                var lens = FrontRoomsLampKit.Build(FrontRoomsLampKit.Family.Niche, lamps, ring, Quaternion.LookRotation(inward, Vector3.up), "pool niche lens " + i, phone);
                var light = SpotLight(lamps, "pool niche " + i, ring + inward * PoolNicheOut, Quaternion.LookRotation((inward + Vector3.down * PoolNicheAimDown).normalized, Vector3.up),
                    110f, 40f, colour, intensity, range);
                v.lens[i] = lens;
                v.second[i] = null;
                v.lights[i] = light;
                v.baseIntensity[i] = intensity;
                v.lensColors[i] = colour;
                v.lensPeaks[i] = peak;
                niches.Add(light);
                i++;
            }
        v.niches = niches.ToArray();
        v.shadowCount = 0;
    }

    static Light SpotLight(Transform parent, string name, Vector3 at, Quaternion rotation, float outer, float inner, Color color, float intensity, float range)
    {
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = at;
        go.transform.localRotation = rotation;
        var light = go.AddComponent<Light>();
        light.type = LightType.Spot;
        light.spotAngle = outer;
        light.innerSpotAngle = inner;
        light.color = color;
        light.range = range;
        light.intensity = intensity;
        light.shadows = LightShadows.None;
        FrontRoomsMapWorld.ShippedShadowFilter(light);
        return light;
    }

    static MaterialPropertyBlock darkBlock;

    // a dead lamp's lens: its emission black (the stream never drives a lamp that is not one of its channels)
    static void Dark(Renderer r)
    {
        if (r == null) return;
        if (darkBlock == null) darkBlock = new MaterialPropertyBlock();
        r.GetPropertyBlock(darkBlock);
        darkBlock.SetColor("_EmissionColor", Color.black);
        r.SetPropertyBlock(darkBlock);
    }

    // ---------------------------------------------------------------------------------------------------------- the water
    /// <summary>One body of water over the basins (one mesh, a rectangle a basin), so its reflections are projected on the room's own
    /// box (the basins grown by <paramref name="roomMargin"/> to the room's faces) and the two basins share one mirror and one body
    /// of the submerged look. The pool look's FrontRooms/Water and FrontRoomsWaterSurface (a deep body) when present, else main's
    /// stand-in water; the component the stream switches with the room's visibility (null with the stand-in).</summary>
    static Behaviour PoolWaterBody(Transform parent, List<Rect> areas, float y, float roomHeight, float absorbScale, Vector2 roomMargin, float depth)
    {
        var go = new GameObject("pool water");
        go.SetActive(false);
        go.transform.SetParent(parent, false);
        var mesh = new Mesh { name = "Title pool water", hideFlags = HideFlags.DontSave };
        var verts = new List<Vector3>(4 * areas.Count);
        var uvs = new List<Vector2>(4 * areas.Count);
        var normals = new List<Vector3>(4 * areas.Count);
        var tris = new List<int>(6 * areas.Count);
        for (var i = 0; i < areas.Count; i++)
        {
            var a = areas[i];
            var b0 = verts.Count;
            verts.Add(new Vector3(a.xMin, y, a.yMin)); verts.Add(new Vector3(a.xMin, y, a.yMax));
            verts.Add(new Vector3(a.xMax, y, a.yMax)); verts.Add(new Vector3(a.xMax, y, a.yMin));
            uvs.Add(new Vector2(a.xMin, a.yMin)); uvs.Add(new Vector2(a.xMin, a.yMax));
            uvs.Add(new Vector2(a.xMax, a.yMax)); uvs.Add(new Vector2(a.xMax, a.yMin));
            for (var k = 0; k < 4; k++) normals.Add(Vector3.up);
            tris.Add(b0); tris.Add(b0 + 1); tris.Add(b0 + 2); tris.Add(b0); tris.Add(b0 + 2); tris.Add(b0 + 3);
        }
        mesh.SetVertices(verts);
        mesh.SetNormals(normals);
        mesh.SetUVs(0, uvs);
        mesh.SetTriangles(tris, 0);
        mesh.RecalculateBounds();
        go.AddComponent<MeshFilter>().sharedMesh = mesh;
        var r = go.AddComponent<MeshRenderer>();
        r.shadowCastingMode = ShadowCastingMode.Off;
        r.receiveShadows = false;
        Behaviour surface = null;
        var shader = Shader.Find("FrontRooms/Water");
        var type = FindType("FrontRoomsWaterSurface");
        if (shader != null && shader.isSupported && type != null)
        {
            r.sharedMaterial = new Material(shader) { name = "Title pool water (FrontRooms/Water)", renderQueue = (int)RenderQueue.Transparent, hideFlags = HideFlags.DontSave };
            r.reflectionProbeUsage = ReflectionProbeUsage.Off;
            // on the water layer from the start (the surface puts it there when it first enables): the pool's probe captures the
            // room before its water is on and leaves the water layer out (title_renovation)
            go.layer = FrontRoomsWaterPlanar.WaterLayer;
            surface = go.AddComponent(type) as Behaviour;
            SetField(surface, "roomHeight", roomHeight);
            SetField(surface, "roomMargin", roomMargin);
            SetField(surface, "absorbScale", absorbScale);
            SetField(surface, "depth", depth);
            var kind = type.GetNestedType("Kind");
            if (kind != null) SetField(surface, "kind", Enum.ToObject(kind, 0));     // Basin
            if (surface != null) surface.enabled = false;
        }
        else
        {
            r.sharedMaterial = FrontRoomsPoolMaterials.WaterOf(FrontRoomsPoolMaterials.Water.Level);
            surface = null;
        }
        go.SetActive(true);
        return surface;
    }

    // ---------------------------------------------------------------------------------------------------------- the merged tile
    /// <summary>The room's tile pieces and trims merged per material (one renderer a material), as scene 4's builder merges a
    /// district's: quads in the world-planar tile (their UVs in metres for any mesh-UV kind) and sweeps with their own UVs.</summary>
    sealed class PoolMesh
    {
        sealed class Part
        {
            public readonly List<Vector3> v = new List<Vector3>(256);
            public readonly List<Vector3> n = new List<Vector3>(256);
            public readonly List<Vector2> uv = new List<Vector2>(256);
            public readonly List<int> t = new List<int>(384);
        }

        readonly List<Material> order = new List<Material>(8);
        readonly Dictionary<Material, Part> parts = new Dictionary<Material, Part>();

        Part Of(Material m)
        {
            Part p;
            if (parts.TryGetValue(m, out p)) return p;
            p = new Part();
            parts[m] = p;
            order.Add(m);
            return p;
        }

        /// <summary>A quad p0..p3 (in order round it) facing <paramref name="facing"/>; UVs in metres on its dominant plane.</summary>
        public void Quad(Material m, Vector3 p0, Vector3 p1, Vector3 p2, Vector3 p3, Vector3 facing)
        {
            if (m == null) return;
            var p = Of(m);
            var nrm = Vector3.Cross(p1 - p0, p3 - p0);
            if (nrm.sqrMagnitude < 1e-12f) nrm = facing;
            nrm.Normalize();
            if (Vector3.Dot(nrm, facing) < 0f) nrm = -nrm;
            var b = p.v.Count;
            var q = new[] { p0, p1, p2, p3 };
            for (var i = 0; i < 4; i++)
            {
                p.v.Add(q[i]);
                p.n.Add(nrm);
                var a = new Vector3(Mathf.Abs(nrm.x), Mathf.Abs(nrm.y), Mathf.Abs(nrm.z));
                p.uv.Add(a.y >= a.x && a.y >= a.z ? new Vector2(q[i].x, q[i].z) : a.x >= a.z ? new Vector2(q[i].z, q[i].y) : new Vector2(q[i].x, q[i].y));
            }
            Tri(p, b, b + 1, b + 2, nrm);
            Tri(p, b, b + 2, b + 3, nrm);
        }

        static void Tri(Part p, int i0, int i1, int i2, Vector3 facing)
        {
            var c = Vector3.Cross(p.v[i1] - p.v[i0], p.v[i2] - p.v[i0]);
            if (c.sqrMagnitude < 1e-18f) return;
            if (Vector3.Dot(c, facing) >= 0f) { p.t.Add(i0); p.t.Add(i1); p.t.Add(i2); }
            else { p.t.Add(i0); p.t.Add(i2); p.t.Add(i1); }
        }

        /// <summary>A plumb sweep of <paramref name="section"/> along <paramref name="path"/>, u in metres from the path's start along
        /// its first direction (room space: the rooms stand on the stream's 12 m module, so the tile's joints keep their places).</summary>
        public void Sweep(Material m, IList<Vector3> path, FrontRoomsStructureProfiles.Section section, float creaseDeg)
        {
            if (m == null || path == null || path.Count < 2 || section == null) return;
            var p = Of(m);
            var o = FrontRoomsStructureProfiles.SweepOptions.Default;
            o.plumb = true;
            o.creaseDeg = creaseDeg;
            o.u0 = FrontRoomsStructureProfiles.WorldU(path[0], path[1] - path[0]);
            FrontRoomsStructureProfiles.Sweep(p.v, p.n, p.uv, p.t, path, Vector3.up, section, o);
        }

        /// <summary>One renderer a material under <paramref name="parent"/>.</summary>
        public void Flush(Transform parent, string prefix, ShadowCastingMode shadows)
        {
            for (var i = 0; i < order.Count; i++)
            {
                var m = order[i];
                var p = parts[m];
                if (p.t.Count == 0) continue;
                var go = new GameObject(prefix + m.name);
                go.transform.SetParent(parent, false);
                var mesh = new Mesh { name = prefix + m.name, hideFlags = HideFlags.DontSave };
                if (p.v.Count > 65000) mesh.indexFormat = IndexFormat.UInt32;
                mesh.SetVertices(p.v);
                mesh.SetNormals(p.n);
                mesh.SetUVs(0, p.uv);
                mesh.SetTriangles(p.t, 0);
                mesh.RecalculateBounds();
                mesh.RecalculateTangents();
                go.AddComponent<MeshFilter>().sharedMesh = mesh;
                var r = go.AddComponent<MeshRenderer>();
                r.sharedMaterial = m;
                r.shadowCastingMode = shadows;
            }
            order.Clear();
            parts.Clear();
        }
    }
}
