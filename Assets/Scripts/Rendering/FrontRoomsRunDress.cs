using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Run! direction B (EMERGENCY POWER), production dress (run_b_production/10_plan.md s.1.2-s.1.3, s.2.4): the
/// finishes and props of one Run room, from a RunRigLayout, under "Run B / dress". It knows nothing about the
/// map or the stream.
///   Floor: glossy waxed 12 in VCT (Red, 2026-10-03), world-projected 1.2 m (RunB_VCT), laid as ADJACENT slabs
///     (no overlay, no shader change): field, two accent rows on the lane edges (snapped to the world 0.30 m tile
///     grid), a burnished lane and a waxed 0.15 m perimeter. One texture set fits the 3 m corridor and the 11.5 m room.
///   Walls: a lower-tone slab 0 - 1.2 m (RunB_BlockLower, 2 mm proud), a cove base and, on the long walls, a vinyl
///     bumper rail at 0.9 m; the upper tone is the host's wall (or a shell slab when the layout builds the shell).
///   Overhead: the red sprinkler main with upright heads and band hangers every 3 m, the ladder tray on its
///     trapezes, three 3/4 in EMT runs with straps every 1.5 m and a handy box every 3 m.
///   Fire gear (red: sprinkler main, pull station, bell, extinguisher cabinet), plates, locked RN-K side-door props
///   (2026-10-31: Kit_DoorFrame_Steel_DA + Kit_DoorLeaf_SteelRun_DA, the map's RN-K row; F4 frame, A12 no closer, a dead
///   F5 lite, the locked trim on the corridor face, almond leaf, plate or NOT AN EXIT stencil over the lite), obstacles.
///   No EXIT sign anywhere (C41).
///   Shell: look-dev builds its own (buildShell); on the map the map builds the structure and the dress skins the corridor's
///   inner faces (skinShell: the upper tone and the soffit 2 mm proud, the arch's reveal on the room's half of the wall, the
///   VCT 1 mm over the map's floor), so the map's CR-3 finish (FrontRoomsSurfaces' RoomRule.Run set, which the title stream
///   shares and keeps as Ward's, C40) shows nowhere. The goal door's DA frame sleeves its own reveal.
/// Stage C (60_production_66.md): a wall item outside the corridor (the NOTICE plate on the host face, F8) hangs under
/// <c>parent</c>, not under the dress, so it takes the host's light and ambient like the ALARM ZONE cards; the overhead
/// services cast no shadow (every wrap is shadowed since F7: the tray and the main would band the walls, F9, as r8 never did).
/// run_port (2026-11-12, PORT-AUDIT PA.5 item 1: our structures upgrades into the game's rooms): where the host builds the shell
/// (TakesServices: the title stream's Run room, the map's Run! modules) the dress also takes P20's back-of-house kits from scene 4
/// (structures_run_service, research/structures_assets/60_build.md G4-b): the 24 x 12 in supply duct high on the main's side with its
/// strap hangers, coming from a wall and going into one (Duct), the Class II hose cabinet where the host opens its wall, the time clock
/// by the entrance and the mop rack by the janitor's closet (WallServices). The look-dev shell (scene 4's SP7, the rig tests) keeps
/// today's dress; WebGL keeps today's (ServicesToday).
/// Render-only except the obstacles (box colliders from their sidecars), the look-dev shell, and run_port's time clock and mop rack
/// (boxes from their bounds: deeper than a wall unit's 0.15 m, research/level_space/63 2.1).
/// Every object name avoids the room stream's material words (floor, carpet, ceiling, wall, seal, partition).
/// </summary>
public static class FrontRoomsRunDress
{
    const float Grid = .30f;     // the VCT tile (RunB_VCT: 1.2 m world tile = 4 x 4)

    static Material Mat(string name) => FrontRoomsSurfaces.Get(name);

    /// <summary>The side doors (the map's RN-K row, FrontRoomsInteractableKit.DoorRowFor(Run, true)).</summary>
    public const string SideDoorFrameKit = "Kit_DoorFrame_Steel_DA", SideDoorLeafKit = "Kit_DoorLeaf_SteelRun_DA";
    /// <summary>The locked trim (the map's RN-K row: escutcheon, cylinder shell, plug, knob).</summary>
    public const string EscutcheonKit = "Kit_Lock_Escutcheon", CylinderKit = "Kit_Lock_CylinderShell", PlugKit = "Kit_Lock_Plug", KnobKit = "Kit_Lock_Knob";
    /// <summary>The side door's plate or stencil: centred on the leaf, over the F5 lite (the lite fills 1.194-1.575 m).</summary>
    public const float SideDoorPlateY = 1.75f;

#if UNITY_WEBGL && !UNITY_EDITOR
    /// <summary>WebGL players keep today's Run! doors (rule 5).</summary>
    public static bool DoorsToday { get { return true; } set { } }
#else
    /// <summary>
    /// Zone doors, Run! polish (2026-11-06, research/double_doors/30_build.md Part R; inventory rows C2 / C3). False (the default):
    /// the side doors stand in Kit_DoorFrame_Steel_DA_Wall (the F4 sleeve on the corridor face only, at the true section, with
    /// black strips behind the leaf's gaps and the strike's lip on the latch soffit) instead of the squeezed Kit_DoorFrame_Steel_DA,
    /// and each held-open compartment leaf carries a regular-arm closer (sprayed to match its 630 hardware) and a swivel armature on its pull face,
    /// its holder set where the armature meets it. True: today's dress, byte for byte. Read while a dress is built, as
    /// FrontRoomsDoubleDoorKit.Today; without the new kits in the library the dress falls back to today's.
    /// </summary>
    public static bool DoorsToday { get; set; }
#endif

    /// <summary>Run! polish: the side doors' one-face frame (Tools/Blender/frontrooms_kit/assets/door_frame_steel_da_wall.py), authored
    /// in the prop leaf's root (the wall face at X 0.020), and the strike on its latch soffit (the map's RN-K strike).</summary>
    public const string SideDoorWallFrameKit = "Kit_DoorFrame_Steel_DA_Wall", SideDoorStrikeKit = "Kit_Lock_StrikeMortise_DA";
    /// <summary>Run! polish: the compartment leaves' closer kits (the landed regular arm, LOD0 / 1 / 2) and armature (run_magnet_armature.py).</summary>
    public const string CloserBodyKit = "Kit_DoorCloser_Body", CloserArmKit = "Kit_DoorCloser_Arm", CloserForearmKit = "Kit_DoorCloser_Forearm",
        CloserShoeKit = "Kit_DoorCloser_Shoe", ArmatureKit = "Kit_RunMagnetArmature";
    /// <summary>Run! polish: the almond props' worn face, Prop_SteelAlmond with the leaf wear layer (_FR_LEAFWEAR) and the kit leaf's
    /// mask DoorWear_RunMap (Tools/lookdev/gen_door_wear_run_map.py: the knob's hand marks, cart rubber and primer chips over the
    /// kick plate, the mop line), the C-1 pair's wear language on the kit leaf.</summary>
    public const string WornAlmond = "Door_RunAlmond_Map";
    static readonly int LeafWearMapId = Shader.PropertyToID("_FR_LeafWearMap");

    /// <summary>The worn almond, or null without it. The kit leaf's face P runs its mesh u along -Z, so the mask is read with wrapU
    /// Mirror (both faces wear the latch edge at u 1), as FrontRoomsInteractableKit's DoorParts.MirrorLeafWear does for the map rows.</summary>
    static Material WornAlmondMaterial()
    {
        var m = FrontRoomsSurfaces.TryGet(WornAlmond);
        if (m == null || !m.HasProperty(LeafWearMapId)) return m;
        var tex = m.GetTexture(LeafWearMapId);
        if (tex != null && tex.wrapModeU != TextureWrapMode.Mirror) tex.wrapModeU = TextureWrapMode.Mirror;
        return m;
    }

    public static Transform Build(Transform parent, RunRigLayout l) => Build(parent, l, false);

    /// <param name="hostOpensRecess">run_port: the host's long walls leave the hose cabinet's rough opening (HoseCabinetAt, HoseOpening*):
    /// the title stream's block walls do (FrontRoomsTitleVignettes.Run); the map's Run! walls do not, so there no hose cabinet is built.</param>
    public static Transform Build(Transform parent, RunRigLayout l, bool hostOpensRecess)
    {
        var root = new GameObject("Run B / dress").transform;
        root.SetParent(parent, false);
        var hose = new WallSpot();
        if (hostOpensRecess && FrontRoomsKitLibrary.Has(HoseCabinetKit) && HoseCabinetAt(l, out var hoseZ, out var hoseSide))
        {
            hose.on = true;
            hose.z = hoseZ;
            hose.side = hoseSide;
        }
        Vct(root, l);
        if (l.buildShell) Shell(root, l);
        else if (l.skinShell) Skin(root, l, hose);
        Faces(root, l, hose);
        var overhead = new GameObject("run b overhead services").transform;
        overhead.SetParent(root, false);
        Overhead(overhead, l);
        RemoteCircuit(overhead, l);
        Duct(overhead, l);
        foreach (var r in overhead.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
        for (var i = 0; i < l.wallItems.Length; i++)
        {
            var it = l.wallItems[i];
            var outside = it.point.z < -.001f || it.point.z > l.length + .001f;
            Kit(it.kit, outside ? parent : root, it.point, Quaternion.LookRotation(it.normal, Vector3.up), false, "run b " + it.kit);
        }
        SideDoors(root, l);
        CompartmentFrames(root, l);
        for (var i = 0; i < l.obstacles.Length; i++)
        {
            var o = l.obstacles[i];
            var go = Kit(o.kit, root, o.position, Quaternion.Euler(0f, o.yaw, 0f), true, "run b obstacle " + o.kit);
            if (go != null)
                foreach (var r in go.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.On;
        }
        WallServices(root, l, hose);
        return root;
    }

    static GameObject Kit(string asset, Transform parent, Vector3 position, Quaternion rotation, bool colliders, string label, Vector3? scale = null)
    {
        return FrontRoomsKitLibrary.Spawn(asset, parent, position, rotation, scale, colliders, label, false);
    }

    static GameObject Slab(Transform parent, string name, Vector3 centre, Vector3 size, Quaternion rotation, Material material, bool collider = false, bool shadows = true)
    {
        var go = new GameObject(name);
        go.transform.SetParent(parent, false);
        go.transform.localPosition = centre;
        go.transform.localRotation = rotation;
        go.AddComponent<MeshFilter>().sharedMesh = FrontRoomsFilmMesh.GetPlanarBox(size);
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = shadows ? ShadowCastingMode.On : ShadowCastingMode.Off;
        if (collider) go.AddComponent<BoxCollider>().size = size;
        return go;
    }

    // ------------------------------------------------------------------ floor
    enum Band : byte { Field, Accent, Lane }

    /// <summary>The nearest world tile seam (local x).</summary>
    static float Snap(float local, float originX)
    {
        var w = originX + local;
        return Mathf.Floor(w / Grid + .5f) * Grid - originX;
    }

    /// <summary>The centre of the world tile column under local x.</summary>
    static float SnapCentre(float local, float originX)
    {
        var w = originX + local;
        return (Mathf.Floor(w / Grid) + .5f) * Grid - originX;
    }

    static void Vct(Transform root, RunRigLayout l)
    {
        var field = Mat("RunB_Floor");
        var wax = Mat("RunB_FloorWax");
        var collider = l.buildShell;
        // Look-dev: the slabs are the floor (top at 0). On the map the map's floor is at 0: the VCT lies 1 mm over it.
        var lift = l.buildShell ? 0f : .001f;
        const float t = .02f;
        float x0 = l.floorX0, x1 = l.floorX1, z0 = l.floorZ0, z1 = l.floorZ1, wb = l.waxBand;
        var zl = z1 - z0;
        // Waxed perimeter (build-up along the walls), four slabs round the inner field.
        var y = lift - t * .5f;
        Slab(root, "run b vct wax left", new Vector3(x0 + wb * .5f, y, (z0 + z1) * .5f), new Vector3(wb, t, zl), Quaternion.identity, wax, collider);
        Slab(root, "run b vct wax right", new Vector3(x1 - wb * .5f, y, (z0 + z1) * .5f), new Vector3(wb, t, zl), Quaternion.identity, wax, collider);
        Slab(root, "run b vct wax entry", new Vector3((x0 + x1) * .5f, y, z0 + wb * .5f), new Vector3(x1 - x0 - 2f * wb, t, wb), Quaternion.identity, wax, collider);
        Slab(root, "run b vct wax goal", new Vector3((x0 + x1) * .5f, y, z1 - wb * .5f), new Vector3(x1 - x0 - 2f * wb, t, wb), Quaternion.identity, wax, collider);
        // Inner field: breakpoints across x, every edge on the world tile grid.
        var originX = root.position.x;
        var ix0 = x0 + wb; var ix1 = x1 - wb;
        var cuts = new System.Collections.Generic.List<float> { ix0, ix1 };
        var lane0 = Snap(-l.laneHalf, originX); var lane1 = Snap(l.laneHalf, originX);
        cuts.Add(lane0); cuts.Add(lane1);
        // Accent rows: whole tile columns (0.30 m) centred under the layout's x.
        var accents = new float[l.accentRowsX.Length];
        var half = Mathf.Max(1, Mathf.RoundToInt(l.accentWidth / Grid)) * Grid * .5f;
        for (var i = 0; i < l.accentRowsX.Length; i++)
        {
            accents[i] = SnapCentre(l.accentRowsX[i], originX);
            cuts.Add(accents[i] - half);
            cuts.Add(accents[i] + half);
        }
        cuts.Sort();
        var iz0 = z0 + wb; var iz1 = z1 - wb;
        float runStart = ix0; Band runBand = Band.Field; var first = true;
        for (var i = 0; i + 1 < cuts.Count; i++)
        {
            var a = Mathf.Clamp(cuts[i], ix0, ix1); var b = Mathf.Clamp(cuts[i + 1], ix0, ix1);
            if (b - a < .001f) continue;
            var mid = (a + b) * .5f;
            var band = mid > lane0 && mid < lane1 ? Band.Lane : Band.Field;
            for (var k = 0; k < accents.Length; k++)
                if (Mathf.Abs(mid - accents[k]) < half) band = Band.Accent;
            if (first) { runStart = a; runBand = band; first = false; continue; }
            if (band == runBand) continue;
            Strip(root, runStart, a, iz0, iz1, runBand, t, lift, collider);
            runStart = a; runBand = band;
        }
        if (!first) Strip(root, runStart, ix1, iz0, iz1, runBand, t, lift, collider);
    }

    static void Strip(Transform root, float a, float b, float z0, float z1, Band band, float t, float lift, bool collider)
    {
        var name = band == Band.Lane ? "run b vct lane" : band == Band.Accent ? "run b vct accent" : "run b vct field";
        var mat = Mat(band == Band.Lane ? "RunB_FloorLane" : band == Band.Accent ? "RunB_FloorAccent" : "RunB_Floor");
        Slab(root, name, new Vector3((a + b) * .5f, lift - t * .5f, (z0 + z1) * .5f), new Vector3(b - a, t, z1 - z0), Quaternion.identity, mat, collider);
    }

    // ------------------------------------------------------------------ shell (corridor look-dev / a map module without its own finish)
    static void Shell(Transform root, RunRigLayout l)
    {
        var upper = Mat("RunB_BlockUpper");
        var soffit = Mat("RunB_Soffit");
        var zl = l.floorZ1 - l.floorZ0;
        Slab(root, "run b soffit deck", new Vector3(0f, l.height + .05f, (l.floorZ0 + l.floorZ1) * .5f), new Vector3(l.halfWidth * 2f + .2f, .1f, zl), Quaternion.identity, soffit);
        for (var i = 0; i < l.walls.Length; i++)
        {
            var f = l.walls[i];
            var rot = Quaternion.LookRotation(f.normal, Vector3.up);
            var shortFace = Mathf.Abs(f.along.x) > .5f;
            // Long faces are continuous (their gaps are prop gaps); short faces open their gaps up to 2.2 m.
            var spans = shortFace ? Spans(f) : new[] { new Vector2(0f, f.length) };
            for (var s = 0; s < spans.Length; s++)
            {
                var a = spans[s].x; var b = spans[s].y;
                var c = f.start + f.along * ((a + b) * .5f) - f.normal * .05f;
                Slab(root, "run b block upper", new Vector3(c.x, l.height * .5f, c.z), new Vector3(b - a, l.height, .1f), rot, upper, true);
            }
            if (shortFace && f.gaps != null)
                for (var g = 0; g < f.gaps.Length; g++)
                {
                    var a = f.gaps[g].x; var b = f.gaps[g].y;
                    var top = f.GapTop(g);
                    var c = f.start + f.along * ((a + b) * .5f) - f.normal * .05f;
                    Slab(root, "run b block header", new Vector3(c.x, (l.height + top) * .5f, c.z), new Vector3(b - a, l.height - top, .1f), rot, upper);
                }
        }
    }

    // ------------------------------------------------------------------ skin (the map module: the map's shell, the dress's surfaces)
    /// <summary>The side door frame's head: the skin over a door starts here, under the F4 casing (opening top 2.098, casing to 2.149).</summary>
    public const float SideDoorSkinBottom = 2.12f;

    /// <summary>
    /// On the map: the corridor's inner faces in the dress's own renderers, so the rig's ambient (its SH blocks) and the
    /// trip reach every visible surface (the map's shell renderers are merged per chunk and keep the global ambient). The
    /// upper tone from lowerToneTop to the soffit (the lower tone and cove are Faces'): on the long faces it stops only at
    /// the side doors (a header from SideDoorSkinBottom, under the casing) and runs over the cabinet, whose semi-recessed
    /// box stands proud of it; on the end faces it stops at the openings and closes over each from its clear top. The
    /// soffit is one slab under the ceiling; the arch gets its reveal (Reveal). 2 mm, no collider, no shadow (the map's walls
    /// and ceiling cast). The map's own shell stands behind in its CR-3 Run finish and shows nowhere.
    /// </summary>
    static void Skin(Transform root, RunRigLayout l, WallSpot hose)
    {
        var upper = Mat("RunB_BlockUpper");
        var soffit = Mat("RunB_Soffit");
        const float t = .002f;
        var zl = l.floorZ1 - l.floorZ0;
        Slab(root, "run b soffit skin", new Vector3(0f, l.height - t * .5f, (l.floorZ0 + l.floorZ1) * .5f), new Vector3(l.halfWidth * 2f, t, zl), Quaternion.identity, soffit, false, false);
        var h = l.height - l.lowerToneTop;
        for (var i = 0; i < l.walls.Length; i++)
        {
            var f = l.walls[i];
            var rot = Quaternion.LookRotation(f.normal, Vector3.up);
            var shortFace = Mathf.Abs(f.along.x) > .5f;
            Vector2[] openings;
            float[] tops;
            if (shortFace)
            {
                openings = f.gaps ?? new Vector2[0];
                tops = new float[openings.Length];
                for (var g = 0; g < openings.Length; g++) tops[g] = f.GapTop(g);
            }
            else
            {
                DoorGaps(l, f, out openings, out tops);
                // run_port: the hose cabinet's rough opening, its upper tone closed over it from the opening's head (as over a door).
                if (hose.on && FaceSide(f) == hose.side)
                {
                    var ha = Along(f, hose.z);
                    System.Array.Resize(ref openings, openings.Length + 1);
                    System.Array.Resize(ref tops, tops.Length + 1);
                    openings[openings.Length - 1] = new Vector2(ha - HoseOpeningHalf, ha + HoseOpeningHalf);
                    tops[tops.Length - 1] = HoseOpeningTop;
                }
            }
            var spans = Spans(new RunWallFace { start = f.start, along = f.along, length = f.length, normal = f.normal, gaps = openings });
            for (var s = 0; s < spans.Length; s++)
            {
                var a = spans[s].x; var b = spans[s].y;
                var c = f.start + f.along * ((a + b) * .5f) + f.normal * (t * .5f);
                Slab(root, "run b upper tone", new Vector3(c.x, l.lowerToneTop + h * .5f, c.z), new Vector3(b - a, h, t), rot, upper, false, false);
            }
            for (var g = 0; g < openings.Length; g++)
            {
                var a = openings[g].x; var b = openings[g].y;
                var bottom = Mathf.Max(tops[g], l.lowerToneTop);
                if (bottom >= l.height - .001f) continue;
                var c = f.start + f.along * ((a + b) * .5f) + f.normal * (t * .5f);
                Slab(root, "run b upper tone header", new Vector3(c.x, (l.height + bottom) * .5f, c.z), new Vector3(b - a, l.height - bottom, t), rot, upper, false, false);
            }
            // An end-face opening without a door (the arch; the goal door's DA frame sleeves its own reveal): its reveal.
            // Card 4: a Run door entrance (RunRigLayout.entranceDoor) is sleeved by its own DA frame too.
            if (shortFace && !IsGoalFace(l, f) && !(l.entranceDoor && IsEntranceFace(l, f)))
                for (var g = 0; g < openings.Length; g++) Reveal(root, l, f, openings[g], tops[g]);
        }
    }

    /// <summary>Card 4: the end face the entrance stands in (its plane within half a wall of the entrance line, z 0).</summary>
    static bool IsEntranceFace(RunRigLayout l, RunWallFace f) => Mathf.Abs(Vector3.Dot(-f.start, f.normal)) <= l.WallHalf + .01f;

    /// <summary>The end face the goal door stands in (its plane within half a wall of the goal point).</summary>
    static bool IsGoalFace(RunRigLayout l, RunWallFace f) =>
        Mathf.Abs(Vector3.Dot(new Vector3(l.goalPoint.x, 0f, l.goalPoint.z) - f.start, f.normal)) <= l.WallHalf + .01f;

    /// <summary>
    /// The arch's reveal on the room's half of the wall (the map splits a wall's two finishes at its centre line, so this
    /// half carries the Run finish): both jambs in the lower tone to lowerToneTop with the cove, the upper tone above, and
    /// the head's underside in the upper tone, 2 mm proud, from the centre line to the room face. With it the map's Run
    /// finish shows nowhere (the title stream's RoomRule.Run set stays Ward's, C40). No collider, no shadow.
    /// </summary>
    static void Reveal(Transform root, RunRigLayout l, RunWallFace f, Vector2 opening, float top)
    {
        var lower = Mat("RunB_BlockLower");
        var upper = Mat("RunB_BlockUpper");
        var cove = Mat("RunB_Cove");
        const float t = .002f;
        var depth = l.WallHalf + t;                     // the centre line to 2 mm proud of the room face
        var mid = f.normal * (depth * .5f - l.WallHalf); // the reveal's centre along the normal, from the room face plane
        var ends = new[] { opening.x, opening.y };
        for (var e = 0; e < 2; e++)
        {
            var into = e == 0 ? f.along : -f.along;     // the jamb face looks into the opening
            var rot = Quaternion.LookRotation(into, Vector3.up);
            var p = f.start + f.along * ends[e] + into * (t * .5f) + mid;
            var lowTop = Mathf.Min(l.lowerToneTop, top);
            Slab(root, "run b arch reveal lower tone", new Vector3(p.x, lowTop * .5f, p.z), new Vector3(depth, lowTop, t), rot, lower, false, false);
            Slab(root, "run b arch reveal cove", new Vector3(p.x, l.coveHeight * .5f, p.z) + into * .0005f, new Vector3(depth, l.coveHeight, .003f), rot, cove, false, false);
            if (top > lowTop + .001f)
                Slab(root, "run b arch reveal upper tone", new Vector3(p.x, (lowTop + top) * .5f, p.z), new Vector3(depth, top - lowTop, t), rot, upper, false, false);
        }
        var hc = f.start + f.along * ((opening.x + opening.y) * .5f) + mid;
        Slab(root, "run b arch reveal head", new Vector3(hc.x, top - t * .5f, hc.z), new Vector3(opening.y - opening.x, t, depth), Quaternion.LookRotation(f.normal, Vector3.up), upper, false, false);
    }

    /// <summary>The side doors on a long face, as (from, to) along it (the leaf plus the casing's 45 mm, as Corridor1x9's
    /// gaps) with the skin's header bottom.</summary>
    static void DoorGaps(RunRigLayout l, RunWallFace f, out Vector2[] gaps, out float[] tops)
    {
        var list = new System.Collections.Generic.List<Vector2>();
        var faceSide = f.normal.x < 0f ? 1f : -1f;   // the right wall (x = +halfWidth) faces -X
        for (var i = 0; i < l.sideDoors.Length; i++)
        {
            var d = l.sideDoors[i];
            if (Mathf.Sign(d.side) != faceSide) continue;
            var along = Vector3.Dot(new Vector3(0f, 0f, d.z) - f.start, f.along);
            list.Add(new Vector2(along - SideDoorHalfGap, along + SideDoorHalfGap));
        }
        gaps = list.ToArray();
        tops = new float[gaps.Length];
        for (var i = 0; i < tops.Length; i++) tops[i] = SideDoorSkinBottom;
    }

    /// <summary>A side door's half gap in the wall finishes: the leaf's half width plus 45 mm under the F4 casing (0.549).</summary>
    public const float SideDoorHalfGap = .545f;

    static Vector2[] Spans(RunWallFace f)
    {
        var list = new System.Collections.Generic.List<Vector2>();
        var at = 0f;
        var gaps = f.gaps ?? new Vector2[0];
        var sorted = (Vector2[])gaps.Clone();
        System.Array.Sort(sorted, (p, q) => p.x.CompareTo(q.x));
        for (var i = 0; i < sorted.Length; i++)
        {
            if (sorted[i].x > at + .001f) list.Add(new Vector2(at, sorted[i].x));
            at = Mathf.Max(at, sorted[i].y);
        }
        if (f.length > at + .001f) list.Add(new Vector2(at, f.length));
        return list.ToArray();
    }

    // ------------------------------------------------------------------ wall finishes
    static void Faces(Transform root, RunRigLayout l, WallSpot hose)
    {
        var lower = Mat("RunB_BlockLower");
        var cove = Mat("RunB_Cove");
        for (var i = 0; i < l.walls.Length; i++)
        {
            var f = l.walls[i];
            var rot = Quaternion.LookRotation(f.normal, Vector3.up);
            var spans = Spans(f);
            var longFace = Mathf.Abs(f.along.z) > .5f;
            // On the map (skin) the lower tone and cove stop only at the side doors: they run on behind the semi-recessed
            // cabinet (its box stands 85 mm proud, its bottom at 0.795 m), so the map's own finish never shows under it.
            // The look-dev shell keeps every gap. The rail keeps every gap either way (it would cross the cabinet).
            var finish = spans;
            Vector2[] doorGaps = null;
            if (l.skinShell && !l.buildShell && longFace)
            {
                DoorGaps(l, f, out doorGaps, out _);
                finish = Spans(new RunWallFace { start = f.start, along = f.along, length = f.length, normal = f.normal, gaps = doorGaps });
            }
            if (doorGaps != null && hose.on && FaceSide(f) == hose.side)
            {
                // run_port: the hose cabinet's rough opening reaches down into the lower tone (0.98 - 1.2 m): the tone round it and under
                // it; the cove runs on, and so does the rail (the cabinet's door clears its top by 5 mm, as the kit was built).
                var ha = Along(f, hose.z) - HoseOpeningHalf;
                var hb = ha + 2f * HoseOpeningHalf;
                var cut = new Vector2[doorGaps.Length + 1];
                System.Array.Copy(doorGaps, cut, doorGaps.Length);
                cut[doorGaps.Length] = new Vector2(ha, hb);
                var round = Spans(new RunWallFace { start = f.start, along = f.along, length = f.length, normal = f.normal, gaps = cut });
                for (var s = 0; s < round.Length; s++)
                {
                    var a = round[s].x; var b = round[s].y;
                    var c = f.start + f.along * ((a + b) * .5f);
                    Slab(root, "run b lower tone", c + f.normal * .001f + Vector3.up * (l.lowerToneTop * .5f), new Vector3(b - a, l.lowerToneTop, .002f), rot, lower, false, false);
                }
                var hc = f.start + f.along * ((ha + hb) * .5f);
                Slab(root, "run b lower tone under the hose cabinet", hc + f.normal * .001f + Vector3.up * (HoseOpeningBottom * .5f), new Vector3(hb - ha, HoseOpeningBottom, .002f), rot, lower, false, false);
                for (var s = 0; s < finish.Length; s++)
                {
                    var a = finish[s].x; var b = finish[s].y;
                    var c = f.start + f.along * ((a + b) * .5f);
                    Slab(root, "run b cove", c + f.normal * .0015f + Vector3.up * (l.coveHeight * .5f), new Vector3(b - a, l.coveHeight, .003f), rot, cove, false, false);
                }
            }
            else
            {
                for (var s = 0; s < finish.Length; s++)
                {
                    var a = finish[s].x; var b = finish[s].y;
                    var c = f.start + f.along * ((a + b) * .5f);
                    Slab(root, "run b lower tone", c + f.normal * .001f + Vector3.up * (l.lowerToneTop * .5f), new Vector3(b - a, l.lowerToneTop, .002f), rot, lower, false, false);
                    Slab(root, "run b cove", c + f.normal * .0015f + Vector3.up * (l.coveHeight * .5f), new Vector3(b - a, l.coveHeight, .003f), rot, cove, false, false);
                }
            }
            for (var s = 0; s < spans.Length; s++)
            {
                var a = spans[s].x; var b = spans[s].y;
                if (!longFace) continue;
                // Bumper rail tiles (1.2 m) wherever a whole tile fits in the span.
                var n = Mathf.FloorToInt((b - a - .02f) / 1.2f);
                var start = a + ((b - a) - n * 1.2f) * .5f;
                for (var k = 0; k < n; k++)
                {
                    var p = f.start + f.along * (start + .6f + 1.2f * k);
                    Kit(RailTile(k, n, Vector3.Dot(rot * Vector3.right, f.along) > 0f), root, new Vector3(p.x, l.railY, p.z), rot, false, "run b bumper rail");
                }
            }
        }
    }

    /// <summary>
    /// The bumper rail's tile at place <paramref name="k"/> of <paramref name="n"/> in a run. Where the run ends, its vinyl comes back to the wall
    /// in a moulded cap: Kit_BumperRail_1200_A has it at the tile's own +x, _B at -x, _AB at both. <paramref name="alongOwnX"/>: the places count
    /// up along the tile's own +x. The phone tier keeps the plain tile.
    /// </summary>
    public static string RailTile(int k, int n, bool alongOwnX)
    {
        bool first = k == 0, last = k == n - 1;
        var plus = alongOwnX ? last : first;
        var minus = alongOwnX ? first : last;
        var tile = plus && minus ? "Kit_BumperRail_1200_AB" : plus ? "Kit_BumperRail_1200_A" : minus ? "Kit_BumperRail_1200_B" : "Kit_BumperRail_1200";
        return !FrontRoomsTrofferKit.PhoneTier && FrontRoomsKitLibrary.Has(tile, true) ? tile : "Kit_BumperRail_1200";
    }

    // ------------------------------------------------------------------ overhead services
    static void Overhead(Transform root, RunRigLayout l)
    {
        var galv = Mat("RunB_GalvSteel");
        var along = Quaternion.Euler(0f, 90f, 0f);   // kit +X (Blender) = Unity -X -> along +Z
        var z0 = l.runZ0; var z1 = l.runZ1;
        for (var z = z0; z < z1 - .01f; z += 3f)
        {
            Kit("Kit_SprinklerMain_3m", root, new Vector3(l.mainX, l.mainY, z), along, false, "run b sprinkler main");
            Kit("Kit_SprinklerHead_Upright", root, new Vector3(l.mainX, l.mainY + .05f, z + 1.5f), Quaternion.identity, false, "run b sprinkler head");
            Kit("Kit_PipeHanger_Band", root, new Vector3(l.mainX, l.mainY, z + .5f), along, false, "run b pipe hanger");
            Kit("Kit_CableTray_3m", root, new Vector3(l.trayX, l.trayY, z), along, false, "run b cable tray");
            // Tray trapeze: a strut under the tray on two threaded rods to the deck.
            var tz = z + .4f;
            Slab(root, "run b tray strut", new Vector3(l.trayX, l.trayY - .0105f, tz), new Vector3(.42f, .021f, .041f), Quaternion.identity, galv, false, false);
            for (var s = -1; s <= 1; s += 2)
            {
                var top = l.height + .02f; var bottom = l.trayY - .021f;
                Slab(root, "run b tray rod", new Vector3(l.trayX + s * .19f, (top + bottom) * .5f, tz), new Vector3(.0095f, top - bottom, .0095f), Quaternion.identity, galv, false, false);
            }
        }
        // EMT: three 3/4 in runs on one wall (1 m tiles), straps every 1.5 m, a handy box every 3 m.
        var n = l.emtWallX > 0f ? Vector3.left : Vector3.right;
        var run = Quaternion.LookRotation(n, Vector3.forward);
        var tiles = Mathf.FloorToInt(z1 - z0 + .001f);
        for (var e = 0; e < l.emtY.Length; e++)
        {
            for (var k = 0; k < tiles; k++)
                Kit("Kit_ConduitEMT", root, new Vector3(l.emtWallX, l.emtY[e], z0 + k), run, false, "run b emt");
            for (var zs = z0 + .75f; zs < z1; zs += 1.5f)
                Kit("Kit_ConduitStrap", root, new Vector3(l.emtWallX, l.emtY[e], zs), run, false, "run b emt strap");
        }
        if (l.emtY.Length > 0)
        {
            var low = l.emtY[0];
            for (var e = 1; e < l.emtY.Length; e++) low = Mathf.Min(low, l.emtY[e]);
            for (var zb = z0 + 1.5f; zb < z1; zb += 3f)
                Kit("Kit_OutletHandyBox", root, new Vector3(l.emtWallX, low - .113f, zb), Quaternion.LookRotation(n, Vector3.up), false, "run b junction box");
        }
    }

    // ------------------------------------------------------------------ run_port: P20's services (structures G4-b) in the game's Run rooms
    /// <summary>run_port: P20's kits (package structures_run_service, research/structures_assets/60_build.md G4-b, in main since 11-11):
    /// the 24 x 12 in 26 ga supply duct (1.5 m sections, S-slips and drive cleats at the joints, cross-broken faces) in 3 m lengths and a
    /// 0.5 m length for the stub, its 1 in strap hangers and the fire damper sleeves' angles; the semi-recessed Class II hose cabinet; the
    /// time clock station with one card in IN; the mop rack with one mop out (the janitor's cart is in the corridor). No FD frames and
    /// no DA leaves: they would be more doors that never open.</summary>
    public const string DuctKit = "Kit_Duct_3m", DuctStubKit = "Kit_Duct_0500", DuctHangerKit = "Kit_DuctHanger", DuctCollarKit = "Kit_DuctWallCollar",
        HoseCabinetKit = "Kit_HoseCabinet", TimeClockKit = "Kit_TimeClockStation_OneIn", MopRackKit = "Kit_MopRack_OneOut";

#if UNITY_WEBGL && !UNITY_EDITOR
    /// <summary>WebGL players keep today's Run! dress (rule 5).</summary>
    public static bool ServicesToday { get { return true; } set { } }
#else
    /// <summary>run_port: true builds today's dress (no P20 services) everywhere; false (the default) builds them where TakesServices.
    /// Read while a dress is built.</summary>
    public static bool ServicesToday { get; set; }
#endif

    /// <summary>run_port: a Run room takes P20's services when its host builds the shell (skinShell: the title stream's Run room, the
    /// map's Run! modules once runRooms is on), it is no receding room and has no compartment frames, and ServicesToday is off. The
    /// dress's own look-dev shell (buildShell: scene 4's SP7, which waits on Red's pick, and the rig tests' corridor) keeps today's
    /// dress; scene 4's SP5 has K4's own services.</summary>
    public static bool TakesServices(RunRigLayout l) => l != null && !ServicesToday && l.skinShell && !l.buildShell && l.recedeLine < 0f
        && (l.compartmentFrames == null || l.compartmentFrames.Length == 0);

    /// <summary>The duct (Kit_Duct_*: 0.6096 x 0.3048 m; its joint bands 3-4 mm proud): its axis DuctInset in from the long wall's face on
    /// the main's side (K4's SP5 spine, x 0.995 in the 2.84 m corridor: its inner edge 78 mm clear of the 4 in main at x 0.55, its outer
    /// edge 0.12 m off the wall) and the hanger's reach under the soffit (Kit_DuctHanger's soffit anchor, 0.3024: the straps reach the
    /// soffit 0.15 m over the duct's top, so the duct's underside is at 2.45 under a 2.9 m soffit: 63 RN-SPINE's ">= 2.45 m clear").</summary>
    const float DuctInset = .425f, DuctHalfW = .3048f, DuctHalfH = .1524f, DuctToSoffit = .3024f;
    /// <summary>The fire damper angles' half extents (Kit_DuctWallCollar: 0.6856 x 0.3808).</summary>
    const float CollarHalfW = .3428f, CollarHalfH = .1904f;
    /// <summary>Strap hangers about every 2.4 m (SMACNA's 8 ft for this size; K4's spacing), lengths about every 3 m.</summary>
    const float HangerPitch = 2.4f, LengthNominal = 3f, StubNominal = .5f;
    /// <summary>A twin-head unit on the duct's wall (its cabinet 0.346 wide at 2.35-2.55 m, its heads over it on the map) keeps the duct
    /// UnitClear off its cabinet: a 12 in duct with its underside at 2.45 cannot pass over it. A run shorter than DuctMinRun is not built.</summary>
    const float UnitHalf = .173f, UnitClear = .45f, DuctMinRun = 6f;
    /// <summary>An end wall's opening (the arch, a door) with its casing: the duct goes through that wall only when its angles clear the
    /// opening by OpeningCasing; a blocked end turns into the long wall EndClear inside the end wall's face.</summary>
    const float OpeningCasing = .08f, EndClear = .10f;
    /// <summary>The square elbow into the long wall: the stub's side StubOffset off the capped end (its joint flange clear of the cap), into
    /// the wall StubEmbed (at most 0.6 of its thickness).</summary>
    const float StubOffset = .0062f, StubEmbed = .09f;
    /// <summary>The dress's wall finishes stand 2-3 mm proud of the host's face (upper tone 2 mm, cove 3 mm): a wall-mounted kit stands
    /// on them, WallUnitProud off the face (its own wall legs and plates would hide behind the skin).</summary>
    const float WallUnitProud = .003f;

    /// <summary>The end wall's face (rig space): on the title stream's corridor the services stop at the door walls' faces (runZ0 / runZ1
    /// inside the room); on the map they run to the walls' centre lines and the faces are half a wall inside z 0 and z length.</summary>
    static float FaceZ(RunRigLayout l, bool goal) => goal ? (l.runZ1 < l.length - .001f ? l.runZ1 : l.length - l.WallHalf)
        : (l.runZ0 > .001f ? l.runZ0 : l.WallHalf);

    /// <summary>The long face's wall: +1 the right wall (x = +halfWidth, its normal -X), -1 the left.</summary>
    static float FaceSide(RunWallFace f) => f.normal.x < 0f ? 1f : -1f;

    /// <summary>A rig-space z as a distance along a long face.</summary>
    static float Along(RunWallFace f, float z) => Vector3.Dot(new Vector3(0f, 0f, z) - f.start, f.along);

    /// <summary>The duct's angles clear the end wall's opening (the arch or the entrance door at x 0, the goal door at the goal point).</summary>
    static bool DuctPasses(RunRigLayout l, bool goal, float x, float y)
    {
        var half = goal ? l.goalHalf : l.archHalf;
        var top = goal ? l.goalTop : l.archTop;
        var cx = goal ? l.goalPoint.x : 0f;
        if (y - CollarHalfH >= top + OpeningCasing) return true;
        return Mathf.Abs(x - cx) - CollarHalfW >= half + OpeningCasing;
    }

    /// <summary>
    /// run_port: where the supply duct runs (rig space). The 24 x 12 in duct goes on the main's side (sign of mainX), high: its axis
    /// DuctInset in from the long wall and the hanger's reach under the soffit (services run high along the corridor: research/level_space/
    /// 63 RN-SPINE, the duct along one side of the soffit, >= 2.45 m clear), along the longest stretch of that wall clear of every unit on
    /// it (UnitClear off its cabinet), at least DuctMinRun. Each end of the stretch leaves the room through a wall, as a duct does: at an end
    /// wall whose opening leaves room above it for the fire damper's angles (the map's arch and door) it runs into that wall, the angles on
    /// its face, as K4 at SP5's entry and goal walls (wallEnd); at any other end (a unit; the title stream's door pairs, 2.66 m with their
    /// casing to 2.72) it turns into the long wall in a square elbow: the trunk capped, a stub through the wall, the angles round it.
    /// False when no stretch is long enough or a kit is missing.
    /// </summary>
    public static bool DuctRun(RunRigLayout l, out float x, out float y, out float z0, out float z1, out bool wallEnd0, out bool wallEnd1)
    {
        x = y = z0 = z1 = 0f;
        wallEnd0 = wallEnd1 = false;
        if (!TakesServices(l) || !FrontRoomsKitLibrary.Has(DuctKit) || !FrontRoomsKitLibrary.Has(DuctStubKit)
            || !FrontRoomsKitLibrary.Has(DuctHangerKit) || !FrontRoomsKitLibrary.Has(DuctCollarKit)) return false;
        var s = l.mainX >= 0f ? 1f : -1f;
        x = s * (l.halfWidth - DuctInset);
        var hanger = FrontRoomsKitLibrary.GetInfo(DuctHangerKit);
        y = l.height - (hanger != null && hanger.TryAnchor("soffit", out var soffit) ? soffit.y : DuctToSoffit);
        var face0 = FaceZ(l, false);
        var face1 = FaceZ(l, true);
        var pass0 = DuctPasses(l, false, x, y);
        var pass1 = DuctPasses(l, true, x, y);
        var cuts = new System.Collections.Generic.List<Vector2>();
        if (l.units != null)
            for (var i = 0; i < l.units.Length; i++)
                if (l.units[i].side * s > 0f) cuts.Add(new Vector2(l.units[i].z - UnitHalf - UnitClear, l.units[i].z + UnitHalf + UnitClear));
        cuts.Sort((p, q) => p.x.CompareTo(q.x));
        var best = 0f;
        var from = pass0 ? face0 : face0 + EndClear;
        var fromWall = pass0;
        for (var i = 0; i <= cuts.Count; i++)
        {
            var last = i == cuts.Count;
            var to = last ? (pass1 ? face1 : face1 - EndClear) : Mathf.Min(cuts[i].x, face1 - EndClear);
            if (to - from > best && to - from >= DuctMinRun)
            {
                best = to - from;
                z0 = from;
                z1 = to;
                wallEnd0 = fromWall;
                wallEnd1 = last && pass1;
            }
            if (last) break;
            if (cuts[i].y > from)
            {
                from = cuts[i].y;
                fromWall = false;
            }
        }
        return best > 0f;
    }

    /// <summary>
    /// run_port: the supply duct (DuctRun): whole 3 m lengths scaled to the run (two 1.5 m sections each, a joint at each section's far end),
    /// strap hangers about every 2.4 m in the middle of their intervals (K4's rule), and its two ends (DuctEnd). Under the overhead group:
    /// no shadow (F9), the rig's high ambient band on the map.
    /// </summary>
    static void Duct(Transform overhead, RunRigLayout l)
    {
        if (!DuctRun(l, out var x, out var y, out var z0, out var z1, out var w0, out var w1)) return;
        var galv = FrontRoomsSurfaces.TryGet("Prop_DoorSlatGalv") ?? Mat("RunB_GalvSteel");
        var info = FrontRoomsKitLibrary.GetInfo(DuctKit);
        var nominal = info != null && info.Max.z > .1f ? info.Max.z : LengthNominal;
        // A wall end runs into the end wall (its open end hidden there, as the main's and the tray's).
        var a = w0 ? z0 - Mathf.Min(StubEmbed, l.WallHalf) : z0;
        var b = w1 ? z1 + Mathf.Min(StubEmbed, l.WallHalf) : z1;
        var n = Mathf.Max(1, Mathf.RoundToInt((b - a) / nominal));
        var seg = (b - a) / n;
        for (var k = 0; k < n; k++)
            Kit(DuctKit, overhead, new Vector3(x, y, a + seg * k), Quaternion.identity, false, "run b duct", new Vector3(1f, 1f, seg / nominal));
        DuctEnd(overhead, l, x, y, z0, -1f, w0, galv);
        DuctEnd(overhead, l, x, y, z1, 1f, w1, galv);
        var nd = Mathf.Max(1, Mathf.RoundToInt((z1 - z0) / HangerPitch));
        for (var k = 0; k < nd; k++)
            Kit(DuctHangerKit, overhead, new Vector3(x, y, z0 + (z1 - z0) * (k + .5f) / nd), Quaternion.identity, false, "run b duct hanger");
    }

    /// <summary>One end of the duct at z, <paramref name="outward"/> along the duct out of it (-1 the entrance's end, +1 the goal's).
    /// Through an end wall: the angles on its face (on the skin), the duct leaving into the room. Into the long wall: a square elbow,
    /// the trunk capped (Cap), a stub of the duct's section from the trunk's side through the wall (its joint at the trunk, its raw end
    /// in the wall), the angles on the wall round it.</summary>
    static void DuctEnd(Transform overhead, RunRigLayout l, float x, float y, float z, float outward, bool wallEnd, Material galv)
    {
        if (wallEnd)
        {
            Kit(DuctCollarKit, overhead, new Vector3(x, y, z - outward * WallUnitProud), Quaternion.LookRotation(new Vector3(0f, 0f, -outward), Vector3.up), false, "run b duct angles");
            return;
        }
        var s = x >= 0f ? 1f : -1f;
        Cap(overhead, x, y, z, outward, outward < 0f, galv);
        var zc = z - outward * (DuctHalfW + StubOffset);
        var face = s * l.halfWidth;
        var inner = x + s * DuctHalfW;
        var deep = face + s * Mathf.Min(StubEmbed, l.wallThickness * .6f);
        var stub = FrontRoomsKitLibrary.GetInfo(DuctStubKit);
        var stubNominal = stub != null && stub.Max.z > .05f ? stub.Max.z : StubNominal;
        var into = Quaternion.LookRotation(new Vector3(-s, 0f, 0f), Vector3.up);   // the kit's +Z (its joint) toward the trunk
        Kit(DuctStubKit, overhead, new Vector3(deep, y, zc), into, false, "run b duct stub", new Vector3(1f, 1f, Mathf.Abs(deep - inner) / stubNominal));
        Kit(DuctCollarKit, overhead, new Vector3(face - s * WallUnitProud, y, zc), into, false, "run b duct angles");
    }

    /// <summary>An end cap on the trunk's open end at z (<paramref name="outward"/> out of the duct): a 26 ga plate in the section and, on
    /// a raw end (the first length's start), its four 25 mm flanges slipped over the duct like the joints' S-slips and drive cleats; on a
    /// joint end (the last length's far end) the plate sits inside the joint's bands. Metre UVs (FrontRoomsFilmMesh), the duct's slot.</summary>
    static void Cap(Transform root, float x, float y, float z, float outward, bool flanges, Material galv)
    {
        const float t = .0016f, jw = .025f;
        var pz = flanges ? z + outward * (t * .5f) : z - outward * (t * .5f);
        Slab(root, "run b duct end cap", new Vector3(x, y, pz), new Vector3(DuctHalfW * 2f, DuctHalfH * 2f, t), Quaternion.identity, galv, false, false);
        if (!flanges) return;
        var bz = z - outward * (jw * .5f - t);
        for (var sg = -1; sg <= 1; sg += 2)
        {
            Slab(root, "run b duct end cap slip", new Vector3(x, y + sg * (DuctHalfH + .0021f), bz), new Vector3(DuctHalfW * 2f - .006f, .0042f, jw), Quaternion.identity, galv, false, false);
            Slab(root, "run b duct end cap cleat", new Vector3(x + sg * (DuctHalfW + .0016f), y, bz), new Vector3(.0032f, DuctHalfH * 2f + .006f, jw), Quaternion.identity, galv, false, false);
        }
    }

    /// <summary>A wall unit's spot (rig space): on (built), its long wall (+1 right, -1 left) and its centre z.</summary>
    struct WallSpot
    {
        public bool on;
        public float z, side;
    }

    /// <summary>Kit_HoseCabinet's rough opening (its sidecar's wallOpening; _struct_run.py CAB_W, CAB_H, CAB_Y0): 0.90 wide, 0.98 - 2.03 m
    /// over the floor; its tub 0.12 into the wall (0.13 with its back sheet), its door 0.08 proud.</summary>
    public const float HoseOpeningHalf = .45f, HoseOpeningBottom = .98f, HoseOpeningTop = 2.03f, HoseRecessDepth = .13f;
    /// <summary>The time clock by the entrance: its centre this far from the entrance wall's line (the staff's way in, 63 RN-SPINE).</summary>
    const float TimeClockZ = 2.1f;
    /// <summary>The mop rack beside the janitor's closet door (NOT AN EXIT): its edge this far past the door's casing.</summary>
    const float MopRackGap = .35f;
    /// <summary>A wall unit keeps this far from a door's casing, another wall item, a unit's cabinet and the end walls' faces.</summary>
    const float WallUnitClear = .15f;

    /// <summary>
    /// run_port: the Class II hose cabinet's spot (NFPA 14, 1990: every point within 130 ft, 39.6 m, of a 1-1/2 in hose station; 63 RN-SPINE:
    /// one a spine): on the wall opposite the first extinguisher cabinet, at its z, so the corridor has one fire point and one station
    /// reaches every Corridor(n) (at most 42 m: 31.8 m from z 10.2). Semi-recessed (the 4 in protrusion limit of ANSI A117.1-1980 4.4.1:
    /// its door 0.08 proud), so the dress builds it only where the host opens its wall (Build's hostOpensRecess). False without an
    /// extinguisher cabinet, outside TakesServices, or with a door, a wall item or a unit in the way.
    /// </summary>
    public static bool HoseCabinetAt(RunRigLayout l, out float z, out float side)
    {
        z = 0f;
        side = 0f;
        if (!TakesServices(l) || l.wallItems == null) return false;
        for (var i = 0; i < l.wallItems.Length; i++)
        {
            var it = l.wallItems[i];
            if (it.kit != "Kit_ExtinguisherCabinet" || it.point.z < 0f || it.point.z > l.length) continue;
            if (side == 0f || it.point.z < z)
            {
                z = it.point.z;
                side = it.point.x > 0f ? -1f : 1f;
            }
        }
        return side != 0f && WallClear(l, side, z, HalfWidthOf(HoseCabinetKit, .49f), WallUnitClear);
    }

    /// <summary>A wall kit's half width along its wall (its bounds' larger side).</summary>
    static float HalfWidthOf(string kit, float fallback)
    {
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        return info != null ? Mathf.Max(-info.Min.x, info.Max.x) : fallback;
    }

    /// <summary>A wall unit half <paramref name="h"/> wide centred at z on <paramref name="side"/>'s long wall keeps clear (by
    /// <paramref name="m"/>) of the end walls' faces, the side doors' casings, the layout's wall items and the units on that wall.</summary>
    static bool WallClear(RunRigLayout l, float side, float z, float h, float m)
    {
        if (z - h < FaceZ(l, false) + m || z + h > FaceZ(l, true) - m) return false;
        if (l.sideDoors != null)
            for (var i = 0; i < l.sideDoors.Length; i++)
                if (l.sideDoors[i].side * side > 0f && Mathf.Abs(l.sideDoors[i].z - z) < h + SideDoorHalfGap + m) return false;
        if (l.wallItems != null)
            for (var i = 0; i < l.wallItems.Length; i++)
            {
                var it = l.wallItems[i];
                if (it.point.z < 0f || it.point.z > l.length || it.point.x * side <= 0f) continue;
                if (Mathf.Abs(it.point.z - z) < h + HalfWidthOf(it.kit, .15f) + m) return false;
            }
        if (l.units != null)
            for (var i = 0; i < l.units.Length; i++)
                if (l.units[i].side * side > 0f && Mathf.Abs(l.units[i].z - z) < h + UnitHalf + m) return false;
        return true;
    }

    /// <summary>
    /// run_port: the wall-mounted P20 kits (TakesServices), each standing on the dress's finishes over the bumper rail as the kits were
    /// built for it (the hose cabinet's door 5 mm over the rail's top, the time clock's board behind it):
    /// - the hose cabinet at HoseCabinetAt, where the host opened its wall (Skin and Faces leave the rough opening; render-only: 0.08 proud),
    ///   casting no shadow, as the side doors' leaves: its 1.5 mm tub and trim under the strips' 172 degree cones banded the wall beside it
    ///   and the tub's floor in streaks (run_port's first renders, 3 m and nearer);
    /// - the time clock station by the entrance (TimeClockZ, the staff's way in), on the wall opposite the entry unit (the pull station,
    ///   the bell and the entry unit on the other), one card standing in IN (63's event: somebody clocked in);
    /// - the mop rack by the janitor's closet (the side door with the NOT AN EXIT stencil), on the door's hinge side (else its latch side),
    ///   MopRackGap past its casing: where the wet mops hang to dry by the closet, one out (the janitor's cart is in the corridor).
    /// The time clock (0.21 m deep) and the mop rack (0.29 m) take a box collider from their bounds, so a body along the wall stops at
    /// them; both stand outside the lane (x within 1.1 m of the axis stays clear). They cast their soft shadows on the desktop (the
    /// shelf's band under the mops, the recorder on its board); on phones and tablets (FrontRoomsHandheld.Active) they cast none, as the
    /// hose cabinet everywhere: each caster is drawn into the eight strips' shadow maps (run_port's counters: about 8 x their triangles).
    /// </summary>
    static void WallServices(Transform root, RunRigLayout l, WallSpot hose)
    {
        if (!TakesServices(l)) return;
        var used = new System.Collections.Generic.List<Vector3>();   // (side, z, half width) of the units placed here
        if (hose.on)
        {
            NoShadows(WallUnit(root, l, HoseCabinetKit, hose.side, hose.z, false, "run b hose cabinet"));
            used.Add(new Vector3(hose.side, hose.z, HalfWidthOf(HoseCabinetKit, .49f)));
        }
        if (FrontRoomsKitLibrary.Has(TimeClockKit))
        {
            var entry = -1;
            if (l.units != null)
                for (var i = 0; i < l.units.Length; i++)
                    if (entry < 0 || l.units[i].z < l.units[entry].z) entry = i;
            var side = entry >= 0 ? (l.units[entry].side > 0f ? -1f : 1f) : (l.mainX >= 0f ? -1f : 1f);
            var h = HalfWidthOf(TimeClockKit, .40f);
            for (var k = 0; k < 4; k++)
            {
                var z = TimeClockZ + .3f * k;
                if (!WallClear(l, side, z, h, WallUnitClear) || Taken(used, side, z, h)) continue;
                var clock = WallUnit(root, l, TimeClockKit, side, z, true, "run b time clock");
                if (FrontRoomsHandheld.Active) NoShadows(clock);
                used.Add(new Vector3(side, z, h));
                break;
            }
        }
        if (FrontRoomsKitLibrary.Has(MopRackKit) && l.sideDoors != null)
        {
            var h = HalfWidthOf(MopRackKit, .48f);
            for (var i = 0; i < l.sideDoors.Length; i++)
            {
                var d = l.sideDoors[i];
                if (d.face != "stencil") continue;
                var side = d.side > 0f ? 1f : -1f;
                // A right-wall door hangs on its +Z jamb, a left-wall door on its -Z jamb (SideDoors): the hinge side first.
                for (var t = 0; t < 2; t++)
                {
                    var dir = t == 0 ? side : -side;
                    var z = d.z + dir * (SideDoorHalfGap + MopRackGap + h);
                    if (!WallClear(l, side, z, h, WallUnitClear) || Taken(used, side, z, h)) continue;
                    var rack = WallUnit(root, l, MopRackKit, side, z, true, "run b mop rack");
                    if (FrontRoomsHandheld.Active) NoShadows(rack);
                    used.Add(new Vector3(side, z, h));
                    break;
                }
                break;
            }
        }
    }

    /// <summary>Every renderer of a part (all LODs) casts no shadow.</summary>
    static void NoShadows(GameObject go)
    {
        if (go == null) return;
        foreach (var r in go.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
    }

    /// <summary>True when a unit half h wide at z on side would come within WallUnitClear of one already placed (side, z, half).</summary>
    static bool Taken(System.Collections.Generic.List<Vector3> used, float side, float z, float h)
    {
        for (var i = 0; i < used.Count; i++)
            if (used[i].x == side && Mathf.Abs(used[i].y - z) < h + used[i].z + WallUnitClear) return true;
        return false;
    }

    /// <summary>A P20 wall kit on a long wall (side), centred at z, its back WallUnitProud off the face (on the dress's finishes), its front
    /// into the corridor; with <paramref name="collider"/> a box from its bounds.</summary>
    static GameObject WallUnit(Transform root, RunRigLayout l, string kit, float side, float z, bool collider, string label)
    {
        var n = side > 0f ? Vector3.left : Vector3.right;
        var go = Kit(kit, root, new Vector3(side * l.halfWidth, 0f, z) + n * WallUnitProud, Quaternion.LookRotation(n, Vector3.up), false, label);
        if (go == null || !collider) return go;
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        if (info == null) return go;
        var box = go.AddComponent<BoxCollider>();
        box.center = (info.Min + info.Max) * .5f;
        box.size = info.Size;
        return go;
    }

    // ------------------------------------------------------------------ the remote circuit (zone lamps, T-B)
    // The unit root sits UnitRootBelowCentre under the cabinet's centre (FrontRoomsRunRig.BuildUnits); the remote mount's
    // octagon box (ZL_RPLATE, built in the cabinet's frame) is centred RemoteBoxCentre above it, its side flats RemoteBoxFlat
    // off its centre (the 4 in box's 54 mm corner radius x cos 22.5 deg): where the run enters.
    const float UnitRootBelowCentre = .0955f, RemoteBoxCentre = .095f, RemoteBoxFlat = .0499f;
    // 3/4 in EMT as Kit_ConduitEMT: 17.9 mm across, its axis 11.5 mm off the wall; corners bent on a hand bender's 4.5 in
    // centreline radius; strapped within 0.3 m of each box and at most every 1.5 m between (the dress's own runs: 1.5 m).
    const float EmtRadius = .00895f, EmtOffset = .0115f, EmtBend = .114f, StrapEnd = .3f, StrapPitch = 1.5f;
    static Mesh bendMesh;

    /// <summary>
    /// T-B (zone lamps, Red 2026-10-31: T-A and T-B combined): the remote heads (RunUnitDef.remote) are fed from the entry
    /// unit (the self-contained unit nearest the entrance) by surface EMT at the remote boxes' centre height: along the entry
    /// unit's wall from its cabinet's far side into each box beyond it, and to the other wall from its cabinet's entrance
    /// side, round the corner, across the entrance wall above the arch and along the other wall into its boxes. Built only
    /// with the remote-mount kit in the build (without it every unit keeps its cabinet and its own feed). Corridor1x9: z 3 R
    /// feeds z 15 R (11.8 m) and z 9 L (2.9 m + 2.9 m across + 8.8 m); clear of the fire bell (z 1, top 2.38 m), the left
    /// wall's three runs and handy boxes (2.56 m up) and the side doors. Render-only, no shadows, as the overhead services.
    /// </summary>
    static void RemoteCircuit(Transform root, RunRigLayout l)
    {
        if (l.units == null || !FrontRoomsLampKit.Available(FrontRoomsLampKit.Family.RemotePlate)) return;
        var source = l.RemoteSource();   // the rig's RelayPoint uses the same unit
        if (source < 0) return;
        var s = l.units[source];
        var cabinet = FrontRoomsKitLibrary.GetInfo("Kit_EmergencyTwinHead");
        var cabinetHalf = cabinet != null ? cabinet.Max.x : .17275f;
        var y = l.unitBoxCentreY - UnitRootBelowCentre + RemoteBoxCentre;
        var sameWall = new System.Collections.Generic.List<float>();
        var otherWall = new System.Collections.Generic.List<float>();
        for (var u = 0; u < l.units.Length; u++)
        {
            var d = l.units[u];
            if (!d.remote) continue;
            if (d.side * s.side < 0f) otherWall.Add(d.z);
            else if (d.z > s.z) sameWall.Add(d.z);   // a remote between the entrance and the entry unit is not fed (no layout has one)
        }
        sameWall.Sort();
        otherWall.Sort();
        const string label = "run b remote emt";
        var from = s.z + cabinetHalf;
        for (var i = 0; i < sameWall.Count; i++)
        {
            WallRun(root, l, s.side, y, from, sameWall[i] - RemoteBoxFlat, label);
            from = sameWall[i] + RemoteBoxFlat;
        }
        if (otherWall.Count == 0) return;
        var corner = l.WallHalf + EmtOffset + EmtBend;   // where a long wall's run meets its bend
        var across = l.halfWidth - EmtOffset - EmtBend;  // where the entrance wall's run meets each bend
        WallRun(root, l, s.side, y, corner, s.z - cabinetHalf, label);
        Bend(root, l, s.side, y, label + " bend");
        Tiles(root, new Vector3(-across, y, l.WallHalf), Vector3.right, 2f * across, Quaternion.LookRotation(Vector3.forward, Vector3.right), label);
        Bend(root, l, -s.side, y, label + " bend");
        from = corner;
        for (var i = 0; i < otherWall.Count; i++)
        {
            WallRun(root, l, -s.side, y, from, otherWall[i] - RemoteBoxFlat, label);
            from = otherWall[i] + RemoteBoxFlat;
        }
    }

    /// <summary>A run on a long wall (x = side x halfWidth, its face) from z0 to z1 at height y.</summary>
    static void WallRun(Transform root, RunRigLayout l, float side, float y, float z0, float z1, string label)
    {
        if (z1 - z0 < .01f) return;
        var x = side > 0f ? l.halfWidth : -l.halfWidth;
        Tiles(root, new Vector3(x, y, z0), Vector3.forward, z1 - z0, Quaternion.LookRotation(side > 0f ? Vector3.left : Vector3.right, Vector3.forward), label);
    }

    /// <summary>EMT from a wall-face point along <paramref name="dir"/>: 1 m tiles and the rest scaled, then its straps.
    /// <paramref name="rotation"/> turns the kit's +Z out of the wall and its +Y along the run (as the dress's own runs).</summary>
    static void Tiles(Transform root, Vector3 start, Vector3 dir, float length, Quaternion rotation, string label)
    {
        var n = Mathf.FloorToInt(length + .0001f);
        for (var k = 0; k < n; k++) Kit("Kit_ConduitEMT", root, start + dir * k, rotation, false, label);
        var rest = length - n;
        if (rest > .002f) Kit("Kit_ConduitEMT", root, start + dir * n, rotation, false, label, new Vector3(1f, rest, 1f));
        if (length < 2f * StrapEnd)
        {
            Kit("Kit_ConduitStrap", root, start + dir * (length * .5f), rotation, false, label + " strap");
            return;
        }
        var spans = Mathf.Max(1, Mathf.CeilToInt((length - 2f * StrapEnd) / StrapPitch));
        for (var k = 0; k <= spans; k++)
            Kit("Kit_ConduitStrap", root, start + dir * (StrapEnd + (length - 2f * StrapEnd) * k / spans), rotation, false, label + " strap");
    }

    /// <summary>The 90 deg bend in the corner of the entrance wall and the long wall on <paramref name="side"/>: from the long
    /// wall's run (tangent at z = corner) to the entrance wall's (tangent at x = side x across).</summary>
    static void Bend(Transform root, RunRigLayout l, float side, float y, string label)
    {
        var go = new GameObject(label);
        go.transform.SetParent(root, false);
        go.transform.localPosition = new Vector3(side * (l.halfWidth - EmtOffset - EmtBend), y, l.WallHalf + EmtOffset + EmtBend);
        // The mesh's quarter runs from +X to +Z round its centre: turned to run from the long wall (side x X) to -Z.
        go.transform.localRotation = Quaternion.Euler(0f, side > 0f ? 90f : 180f, 0f);
        go.AddComponent<MeshFilter>().sharedMesh = BendMesh();
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = Mat("Prop_Aluminium");   // Kit_ConduitEMT's slot
        r.shadowCastingMode = ShadowCastingMode.Off;
    }

    /// <summary>A quarter torus: centreline radius EmtBend from +X to +Z about the origin, tube radius EmtRadius; uv in metres.</summary>
    static Mesh BendMesh()
    {
        if (FrontRoomsMemoryRelease.Usable(bendMesh)) return bendMesh;
        const int along = 12, round = 12;
        var verts = new Vector3[(along + 1) * (round + 1)];
        var normals = new Vector3[verts.Length];
        var uvs = new Vector2[verts.Length];
        for (var i = 0; i <= along; i++)
        {
            var a = Mathf.PI * .5f * i / along;
            var radial = new Vector3(Mathf.Cos(a), 0f, Mathf.Sin(a));
            for (var j = 0; j <= round; j++)
            {
                var f = Mathf.PI * 2f * j / round;
                var n = radial * Mathf.Cos(f) + Vector3.up * Mathf.Sin(f);
                var k = i * (round + 1) + j;
                verts[k] = radial * EmtBend + n * EmtRadius;
                normals[k] = n;
                uvs[k] = new Vector2(EmtBend * a, EmtRadius * f);
            }
        }
        var tris = new int[along * round * 6];
        var t = 0;
        for (var i = 0; i < along; i++)
            for (var j = 0; j < round; j++)
            {
                var p = i * (round + 1) + j;
                var q = p + round + 1;
                // Front faces outward: Unity's front side is Cross(b - a, c - a); flip the quad when it points inward.
                var outward = Vector3.Dot(Vector3.Cross(verts[q] - verts[p], verts[q + 1] - verts[p]), normals[p] + normals[q + 1]) > 0f;
                if (outward) { tris[t++] = p; tris[t++] = q; tris[t++] = q + 1; tris[t++] = p; tris[t++] = q + 1; tris[t++] = p + 1; }
                else { tris[t++] = p; tris[t++] = q + 1; tris[t++] = q; tris[t++] = p; tris[t++] = p + 1; tris[t++] = q + 1; }
            }
        bendMesh = new Mesh { name = "run b remote emt bend" };
        bendMesh.vertices = verts;
        bendMesh.normals = normals;
        bendMesh.uv = uvs;
        bendMesh.triangles = tris;
        bendMesh.RecalculateTangents();
        bendMesh.RecalculateBounds();
        return FrontRoomsMemoryRelease.Seal(bendMesh);   // H17: no CPU copy on handhelds (nothing reads it back)
    }

    // ------------------------------------------------------------------ locked side doors (props)
    // The locked trim's offsets on the leaf face (FrontRoomsInteractableKit.Door.cs, DoorParts: EscKeyhole, EscKnobPivot,
    // FaceS), so a prop door carries the same hardware in the same place as a map RN-K door.
    static readonly Vector3 EscKeyhole = new Vector3(0f, .032f, .0095f), EscKnobPivot = new Vector3(0f, -.0315f, .002f);
    static readonly Quaternion FaceS = Quaternion.Euler(0f, 90f, 0f);

    /// <summary>
    /// The locked side doors (B: ELECTRICAL ROOM, STAFF ONLY, NOT AN EXIT), non-opening props in the long walls, on the map's
    /// RN-K row (door vision set A, 2026-10-30; A12, F4, 10_runb_state s.7):
    /// - frame Kit_DoorFrame_Steel_DA (F4, 50.8 mm face, its casings 11.1 mm proud of a 0.16 m wall) and leaf
    ///   Kit_DoorLeaf_SteelRun_DA (the F5 15 x 15 in lite), both on the hinge point as the map hangs them; no closer (A12);
    /// - a prop has no opening, so the frame is squeezed along the wall normal until its far casing sits 2.5 mm inside the
    ///   wall (it never shows on the neighbour's face): x 0.92 with the 0.16 m wall, the near casing 10.2 mm proud;
    /// - the leaf 2 mm proud of the face (the wall stands behind it), its F5 lite DEAD for good (FrontRoomsDoorLite.AttachDead:
    ///   dark wired glass, no peek: the kit is spawned without its EXAMINE block, so nothing offers a peek onto the wall);
    /// - the locked trim (escutcheon, cylinder, plug, knob) on the corridor face, the kits' satin chrome / stainless swaps,
    ///   the leaf in B's almond enamel; the plate or the NOT AN EXIT stencil centred over the lite.
    /// The Relay never breaks it; real RN-K edges would be map work.
    /// stream_feedback (Red, 2026-11-12 18:18:31 in the game visual chat: these doors give the stream away, and a door a player
    /// cannot enter should shake but not open, as the basement door does without its key; 18:46:29 in the interaction design
    /// line's chat: not fake doors but any door that does not open by default), not under DoorsToday (WebGL keeps today's look):
    /// - the lite shows the room behind it (FrontRoomsLiteInterior: ELECTRICAL ROOM an electrical room, STAFF ONLY a store, NOT
    ///   AN EXIT a janitor's closet; the dark lite where the room's material is missing), instead of the dead dark pane that read as
    ///   a flat pale panel under the strips;
    /// - every side door is a FrontRoomsLockedDoor (on every platform): a collider over the leaf for the game's USE ray and the
    ///   body, the lock point at the escutcheon, the leaf's rattle (two jolts, the knob's 40 degrees) when the game's entry point
    ///   takes a try (the level design line's half: W/structures_assets/kits/stream_doors/theirs/README.md).
    /// </summary>
    static void SideDoors(Transform root, RunRigLayout l)
    {
        if (l.sideDoors == null || l.sideDoors.Length == 0) return;
        var almond = Mat("Prop_SteelAlmond");
        var satin = FrontRoomsSurfaces.TryGet(FrontRoomsInteractableKit.HardwareChromeTo);
        var stainless = FrontRoomsSurfaces.TryGet(FrontRoomsInteractableKit.LeafPlateTo) ?? satin;
        var frameInfo = FrontRoomsKitLibrary.GetInfo(SideDoorFrameKit);
        var leafInfo = FrontRoomsKitLibrary.GetInfo(SideDoorLeafKit);
        var wallHalf = l.WallHalf;
        // The frame's half depth (both casings) and the squeeze that keeps its far casing inside the wall.
        var frameHalf = frameInfo != null ? Mathf.Max(-frameInfo.Min.x, frameInfo.Max.x) : .0911f;
        var squeeze = Mathf.Clamp((l.wallThickness - .0025f) / (wallHalf + frameHalf), .8f, 1f);
        var frameBack = wallHalf * squeeze;    // the near casing's back on the wall face
        var leafFace = leafInfo != null && leafInfo.TryAnchor("escutcheon_s", out var esc0) ? esc0.x : .022f;
        // Run! polish: the one-face frame, in the leaf's own root (spawned at the leaf's point), when the kit is in the library.
        var wallFrame = !DoorsToday && FrontRoomsKitLibrary.Has(SideDoorWallFrameKit);
        var leafFinish = wallFrame ? (WornAlmondMaterial() ?? almond) : almond;
        for (var i = 0; i < l.sideDoors.Length; i++)
        {
            var d = l.sideDoors[i];
            var right = d.side > 0f;
            var face = right ? l.halfWidth : -l.halfWidth;
            var n = right ? Vector3.left : Vector3.right;          // into the corridor
            // Local +X (the kits' S face) into the corridor, local +Z from the hinge to the latch along the wall.
            var rot = Quaternion.Euler(0f, right ? 180f : 0f, 0f);
            var hingeZ = right ? d.z + .5f : d.z - .5f;
            GameObject frame;
            if (wallFrame)
            {
                frame = Kit(SideDoorWallFrameKit, root, new Vector3(face - n.x * (leafFace - .002f), 0f, hingeZ), rot, false, "run b side door frame");
                // The strike (the RN-K row's mortise strike, in the row's satin chrome) on the latch soffit, 0.3 mm proud of it: only its
                // corridor-side lip stands in front of the wall face, in the 9.1 mm return.
                if (frame != null)
                    Swap(Kit(SideDoorStrikeKit, frame.transform, new Vector3(0f, StrikeY, StrikeZ), StrikeTurn, false, "run b side door strike"),
                        FrontRoomsInteractableKit.HardwareChromeFrom, satin);
            }
            else frame = Kit(SideDoorFrameKit, root, new Vector3(face - n.x * frameBack, 0f, hingeZ), rot, false, "run b side door frame", new Vector3(squeeze, 1f, 1f));
            Swap(frame, FrontRoomsInteractableKit.HardwareChromeFrom, satin);
            var leaf = Kit(SideDoorLeafKit, root, new Vector3(face - n.x * (leafFace - .002f), 0f, hingeZ), rot, false, "run b side door leaf");
            if (leaf == null) continue;
            foreach (var r in leaf.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
            Swap(leaf, "Door_Enamel", leafFinish);
            Swap(leaf, FrontRoomsInteractableKit.HardwareChromeFrom, satin);
            Swap(leaf, FrontRoomsInteractableKit.LeafPlateFrom, stainless);
            // stream_feedback: the room behind the lite (a door that never opens may show one), else today's dead lite.
            // Its pane 1.2 mm in front of the wall's face (the leaf's S face 2 mm proud of it): the lite's own glass is inside the wall.
            var interior = !DoorsToday && leafInfo != null && leafInfo.HasLite
                && FrontRoomsLiteInterior.Apply(leaf, leaf.transform, FrontRoomsLiteInterior.RoomFor(d.face), leafInfo.LiteRect, LeafFaceX - .0008f);
            if (!interior && leafInfo != null && leafInfo.HasLite) FrontRoomsDoorLite.AttachDead(leaf, leaf.transform, leafInfo.LiteRect);
            // The locked trim, S face (the corridor's), as DoorParts.Build hangs it.
            var lt = leaf.transform;
            var esc = leafInfo != null && leafInfo.TryAnchor("escutcheon_s", out var e) ? e : new Vector3(.022f, .968f, .920f);
            var keyhole = esc + FaceS * EscKeyhole;
            var escutcheon = Kit(EscutcheonKit, lt, esc, FaceS, false, "run b side door escutcheon");
            Swap(escutcheon, FrontRoomsInteractableKit.HardwareChromeFrom, satin);
            Swap(Kit(CylinderKit, lt, keyhole, FaceS, false, "run b side door cylinder"), FrontRoomsInteractableKit.HardwareChromeFrom, satin);
            Swap(Kit(PlugKit, lt, keyhole, FaceS, false, "run b side door plug"), FrontRoomsInteractableKit.HardwareChromeFrom, satin);
            var knob = Kit(KnobKit, lt, esc + FaceS * EscKnobPivot, FaceS, false, "run b side door knob");
            Swap(knob, FrontRoomsInteractableKit.HardwareChromeFrom, satin);
            // stream_feedback: tried, it rattles like the keyless basement door (the game's entry point raises the reaction).
            var leafMin = leafInfo != null ? leafInfo.Min : new Vector3(-.0245f, .015f, .005f);
            var leafMax = leafInfo != null ? leafInfo.Max : new Vector3(.0253f, 2.095f, .995f);
            FrontRoomsLockedDoor.Attach(leaf, leafMin, leafMax, knob != null ? knob.transform : null, escutcheon != null ? escutcheon.transform : null, d.face);
            // The plate (10 x 7 in) or the NOT AN EXIT stencil (22 in), centred on the leaf over the F5 lite.
            var plate = d.face == "staff" ? "Kit_SafetyPlate_Staff" : d.face == "electrical" ? "Kit_SafetyPlate_Electrical" : "Kit_StencilNotExit";
            var centreZ = leafInfo != null ? (leafInfo.Min.z + leafInfo.Max.z) * .5f : .5f;
            Kit(plate, lt, new Vector3(leafFace + .0005f, SideDoorPlateY, centreZ), FaceS, false, "run b side door " + d.face);
        }
    }

    /// <summary>The compartment frame's kit and its opening's half width (Kit_RunCompartmentFrame: a 2.0 x 2.1 m pair frame).</summary>
    public const string FrameKit = "Kit_RunCompartmentFrame", FrameHolderKit = "Kit_RunMagnetHolder";
    const float FrameHingeX = .988f, FrameHingeZ = .095f, FrameLeafOpen = 115f, FrameHolderY = 1.95f, FrameHolderZ = .86f;

    // Run! polish (30_build.md Part R; the numbers are the leaf at 115 deg on its knuckle (FrameHingeX, FrameHingeZ), the kit leaf's
    // faces at +-0.022, Kit_RunMagnetHolder's coil cap 68.8 mm off the wall).
    /// <summary>The side door's strike on Kit_DoorFrame_Steel_DA_Wall's latch soffit (its "strike" anchor, Y 0.968, Z 0.998), 0.3 mm
    /// proud of the soffit so its lip never shares the soffit's plane; turned as the map's strike (DoorParts: StrikeTurn).</summary>
    const float StrikeY = .968f, StrikeZ = .9977f;
    static readonly Quaternion StrikeTurn = Quaternion.Euler(0f, 180f, 0f);
    /// <summary>The holder's centre along the corridor from the frame line: there the armature's disc meets its face 0.3 mm clear (today
    /// 0.86, where the leaf's face cut 16 mm into the magnet), and the armature's centre on the pull face, along the leaf from the knuckle.</summary>
    const float HolderZPolish = .7438f, ArmatureAlong = .7401f;
    /// <summary>The closer body's mount on the pull face (the spindle 0.35 m from the knuckle at 2.0675 m, the stairwell's heights) and the
    /// shoe's pivot in the shut leaf's root: its back on the head casing's +Z face (z 0.091 of the frame, 16 mm in front of the shut
    /// leaf's centre plane), 0.10 m in from the knuckle. Elbow 110 deg at 115 deg open; the forearm crosses over the leaf's top by the
    /// hinge, its rod's underside 17 mm over the top (Kit_DoorCloser_Forearm's gooseneck).</summary>
    const float LeafFaceX = .022f, CloserMountY = 2.0275f, CloserMountZ = .375f, ShoeOut = .016f, ShoeY = 2.13f, ShoeAlong = .10f;
    /// <summary>The closers' paint: "spray painted to match door hardware" (the 1992 spec, research Z1 2.6), the period's sprayed
    /// aluminium finish over the leaves' 630 hardware: the kick plates' satin stainless (a bare metal slot reflected the dark soffit
    /// as near black in the lab).</summary>
    const string CloserPaint = FrontRoomsInteractableKit.LeafPlateTo;

    /// <summary>
    /// The compartment frames (71 s.10 SP7: FD1 on z 9, the receding variant's trigger plane, and FD2 on z 18; 10 RN-2; card 2):
    /// Kit_RunCompartmentFrame on each line, its two leaves (the side doors' Kit_DoorLeaf_SteelRun_DA in almond with a dead lite and no
    /// trim) hinged on the jambs' goal side and swung 115 deg toward the goal until their edges meet the side walls, each held there by a
    /// Kit_RunMagnetHolder at 1.95 m (held open on magnets; 叙事设计 P1, 11-04: the frames behind the runner stay open at the trip).
    /// None unless the layout asks (rule 5b: never in today's game). Render-only.
    /// </summary>
    static void CompartmentFrames(Transform root, RunRigLayout l)
    {
        if (l.compartmentFrames == null || l.compartmentFrames.Length == 0) return;
        var almond = Mat("Prop_SteelAlmond");
        var satin = FrontRoomsSurfaces.TryGet(FrontRoomsInteractableKit.HardwareChromeTo);
        var stainless = FrontRoomsSurfaces.TryGet(FrontRoomsInteractableKit.LeafPlateTo) ?? satin;
        var leafInfo = FrontRoomsKitLibrary.GetInfo(SideDoorLeafKit);
        // Run! polish: closers and armatures on the held-open leaves, when every kit is in the library (else today's pairs, whole).
        var polish = !DoorsToday && FrontRoomsKitLibrary.Has(CloserBodyKit) && FrontRoomsKitLibrary.Has(CloserArmKit)
            && FrontRoomsKitLibrary.Has(CloserForearmKit) && FrontRoomsKitLibrary.Has(CloserShoeKit) && FrontRoomsKitLibrary.Has(ArmatureKit);
        var paint = polish ? FrontRoomsSurfaces.TryGet(CloserPaint) : null;
        var leafFinish = polish ? (WornAlmondMaterial() ?? almond) : almond;
        for (var i = 0; i < l.compartmentFrames.Length; i++)
        {
            var z = l.compartmentFrames[i];
            Kit(FrameKit, root, new Vector3(0f, 0f, z), Quaternion.identity, false, "run b compartment frame");
            for (var s = -1; s <= 1; s += 2)
            {
                // Closed, a leaf runs from its hinge toward the axis (the kit's +Z from the hinge to the latch); open, it has turned
                // FrameLeafOpen about the hinge toward the goal: Euler(0, s x (115 - 90)).
                var hinge = new Vector3(s * FrameHingeX, 0f, z + FrameHingeZ);
                var leaf = Kit(SideDoorLeafKit, root, hinge, Quaternion.Euler(0f, s * (FrameLeafOpen - 90f), 0f), false, "run b compartment leaf");
                if (leaf != null)
                {
                    foreach (var r in leaf.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
                    Swap(leaf, "Door_Enamel", leafFinish);
                    Swap(leaf, FrontRoomsInteractableKit.HardwareChromeFrom, satin);
                    Swap(leaf, FrontRoomsInteractableKit.LeafPlateFrom, stainless);
                    if (leafInfo != null && leafInfo.HasLite) FrontRoomsDoorLite.AttachDead(leaf, leaf.transform, leafInfo.LiteRect);
                    if (polish) HoldOpenHardware(root, leaf.transform, hinge, s, satin, paint);
                }
                Kit(FrameHolderKit, root, new Vector3(s * l.halfWidth, FrameHolderY, z + (polish ? HolderZPolish : FrameHolderZ)),
                    Quaternion.LookRotation(s > 0 ? Vector3.left : Vector3.right, Vector3.up), false, "run b compartment magnet");
            }
        }
    }

    /// <summary>
    /// Run! polish (research 10_research.md R.5: a held-open fire door shuts by its closer when the magnet lets go, US 3,204,154; the
    /// 1989 holder's armature sits on the door's pull side, US 4,852,919): on the leaf's pull face (the goal side when shut, the wall
    /// side at 115 deg) a regular-arm closer, body at the top rail by the hinge, its shoe on the frame's head casing, the arm solved
    /// once for the held pose (the two circles of FrontRoomsStairwellDresser's closer: arm 0.24, forearm 0.26, the elbow on the root
    /// farther from the leaf); and the swivel armature where the wall magnet meets it. The kits are authored with +X on the pull
    /// face: they hang under roots scaled (pull, 1, 1), the right leaf's pull face being the leaf kit's +X (S), the left one's -X (P).
    /// Render-only, no shadows (as the leaves), the paint matched to the 630 hardware, satin chrome.
    /// </summary>
    static void HoldOpenHardware(Transform root, Transform leaf, Vector3 hinge, int s, Material satin, Material paint)
    {
        var pull = s > 0 ? 1f : -1f;
        var onLeaf = new GameObject("run b compartment hold-open (pull side)").transform;
        onLeaf.SetParent(leaf, false);
        onLeaf.localScale = new Vector3(pull, 1f, 1f);
        var rs = Quaternion.Euler(0f, 90f, 0f);
        var mount = new Vector3(LeafFaceX, CloserMountY, CloserMountZ);
        var body = Kit(CloserBodyKit, onLeaf, mount, rs, false, "run b compartment closer body");
        var spindle = mount + rs * new Vector3(.025f, .0405f, .04f);
        // The shoe hangs on the frame: a root at the knuckle in the shut leaf's yaw, scaled as the leaf's.
        var onFrame = new GameObject("run b compartment closer shoe (pull side)").transform;
        onFrame.SetParent(root, false);
        onFrame.localPosition = hinge;
        onFrame.localRotation = Quaternion.Euler(0f, -s * 90f, 0f);
        onFrame.localScale = new Vector3(pull, 1f, 1f);
        var shoe = Kit(CloserShoeKit, onFrame, new Vector3(ShoeOut, ShoeY, ShoeAlong), rs, false, "run b compartment closer shoe");
        var arm = Kit(CloserArmKit, onLeaf, spindle, Quaternion.identity, false, "run b compartment closer arm");
        var fore = Kit(CloserForearmKit, onLeaf, spindle, Quaternion.identity, false, "run b compartment closer forearm");
        if (shoe != null && arm != null && fore != null) SolveCloser(onLeaf, spindle, shoe.transform, arm.transform, fore.transform);
        var armature = Kit(ArmatureKit, onLeaf, new Vector3(LeafFaceX, FrameHolderY, ArmatureAlong), Quaternion.identity, false, "run b compartment armature");
        foreach (var go in new[] { body, shoe, arm, fore, armature })
        {
            if (go == null) continue;
            foreach (var r in go.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
            Swap(go, "Prop_SteelBrown", paint);
            Swap(go, FrontRoomsInteractableKit.HardwareChromeFrom, satin);
        }
    }

    /// <summary>The arm's elbow from the spindle (on the leaf) and the shoe (on the frame) in plan, in the pull-side root: circle
    /// (spindle, 0.24) and circle (shoe, 0.26), the root farther from the leaf (+X); the forearm on the arm's elbow_top (0.012 up).</summary>
    static void SolveCloser(Transform onLeaf, Vector3 spindle, Transform shoe, Transform arm, Transform fore)
    {
        const float a = .24f, b = .26f;
        var info = FrontRoomsKitLibrary.GetInfo(CloserArmKit);
        var rise = info != null && info.TryAnchor("elbow_top", out var top) ? top.y : .012f;
        var sh = onLeaf.InverseTransformPoint(shoe.position);
        var p0 = new Vector2(spindle.x, spindle.z);
        var p1 = new Vector2(sh.x, sh.z);
        var dist = Mathf.Max(1e-4f, Vector2.Distance(p0, p1));
        var along = (a * a - b * b + dist * dist) / (2f * dist);
        var h = Mathf.Sqrt(Mathf.Max(0f, a * a - along * along));
        var dir = (p1 - p0) / dist;
        var mid = p0 + dir * Mathf.Min(along, a);
        var perp = new Vector2(-dir.y, dir.x);
        var e1 = mid + perp * h;
        var e2 = mid - perp * h;
        var e = e1.x >= e2.x ? e1 : e2;
        arm.localPosition = spindle;
        arm.localRotation = Quaternion.Euler(0f, Yaw(p0, e), 0f);
        fore.localPosition = new Vector3(e.x, spindle.y + rise, e.y);
        fore.localRotation = Quaternion.Euler(0f, Yaw(e, p1), 0f);
    }

    static float Yaw(Vector2 from, Vector2 to) => Mathf.Atan2(-(to.y - from.y), to.x - from.x) * Mathf.Rad2Deg;

    /// <summary>Every slot named <paramref name="from"/> on every renderer of a part (all LODs) takes <paramref name="to"/>.</summary>
    static void Swap(GameObject go, string from, Material to)
    {
        if (go == null || to == null) return;
        foreach (var r in go.GetComponentsInChildren<Renderer>(true))
        {
            var mats = r.sharedMaterials;
            var changed = false;
            for (var m = 0; m < mats.Length; m++)
                if (mats[m] != null && mats[m].name.StartsWith(from, System.StringComparison.Ordinal)) { mats[m] = to; changed = true; }
            if (changed) r.sharedMaterials = mats;
        }
    }
}
