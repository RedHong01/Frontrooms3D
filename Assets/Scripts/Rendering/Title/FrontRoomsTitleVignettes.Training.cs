using System;
using UnityEngine;

/// <summary>
/// The title stream's training room (line game visual, stage FAM-TRAINING of the title families, 2026-11-13). Red, 2026-11-13
/// 00:06:36 and 00:06:52 in this line's chat (plain user turns, after the ask which of scene 4's rooms join the stream, with the
/// sheets structures_g3_sp3.jpg and structures_g4_sp5.jpg): the computer room first, then every room offered, the training room
/// among them flattened to the slot (the wish of 2026-11-04 09:13:40: these rooms as the opening rooms of the infinite stream;
/// verbatim in Documentation/TITLE_SEQUENCE.md). The room is scene 4's SP3 training room (FrontRoomsStructuresLevel0Beyond's K3
/// TrainingNew, research/structures_assets/60_build.md G3-a2: P16's kits) at the stream's module, a vignette of it, never a new
/// design.
///
/// What the room is (room space: x across, z from the entrance door line, y up from the floor):
///   - Level 0's own finish (SP3 is Level 0's field): the slot's paper, carpet and lay-in ceiling print stay, no base (the game's
///     Level 0 walls have none: the slot's raised rails go), Level 0's reflection zone;
///   - the audience faces the front wall (z 12, the far door in its middle): two sections of ganged 60 in training tables
///     (Kit_TrainingTable_Row2*, 3.05 m) either side of a 1.7 m centre aisle on the doors' axis (the title camera's line and the
///     walk from door to door), side aisles of 1.72 m along both long walls; four stack chairs at each pair facing it, one fabric
///     a pair with an odd chair here and there; three rows with their chairs pushed in (TrainingRowZ, 1.8 m apart: 0.96 m clear
///     between a pair and the chairs of the row before it) and the session row nearest the front (handouts, name tents and a cup on
///     its tables, its eight chairs pulled out 0.64 m, each a little turned: 0.72 m clear behind them);
///   - the front wall: the 70 in pull-down screen left of the far door, pulled down and lit by the overhead (its keystoned square,
///     emissive and steady), the 8 x 4 ft marker board right of it (a diagram, no words); before them the 1988 overhead on its low
///     AV cart (its operator side and throw to the screen), the walnut lectern with its lamp on and the notes on its top, the
///     instructor's table with its modesty panels to the rows (dove laminate), its chair, binders, a stack of handouts and a cup,
///     a carton of course material, the flip chart easel in the corner;
///   - the back: a sign-in table against the back wall right of the entrance (handouts, a binder), the clock over it (where a
///     presenter sees it), a coat stand in the corner, a stack of six chairs along the left wall, a notice board on it, a bin;
///   - the lamps: the room's own L03 troffers (FrontRoomsTrofferKit, the stream's Level 0 lamp: lens 1.8, its light at 5.2 / 10 m /
///     162 x 96 deg, warm white) in a training room's layout on the ceiling print's 2 x 4 ft cells: four columns (x +-1.8 over the
///     sections' inner tables, +-4.2 over their outer ends) by three lit rows (z 3.0, 5.4, 7.8) = the slot's twelve channels; the row
///     over the screen zone (z 10.2) is switched off at the wall for the overhead, as a 1990 training room's front row is (a lit
///     row over a screen washes the projection out): four troffers built, no light, the lens at the stream's unlit level. The
///     print's cells are the title's own (its axis on a cell's centre line, as the slot's L03 at x 0 / +-3.6 show); these troffers
///     do not re-snap as the slot's own do (RoomStream.AlignFixtures), as the Office's pendants do not.
/// Flattened and cut to fit the 11.24 x 11.96 m slot: the four tiers (0 / -0.30 / -0.60 / -0.90 m) with their kerbs and step runs
/// (no ramp, no step anywhere: the floor is the slot's), the side passage and both arches (the stream's doors are the room's ways in
/// and out), the presenter's tier (now a flat front zone 1.2-2.5 m deep), each row's single middle table (the aisle takes its
/// place: 8.4 m bars became two 3.05 m pairs), the tall AV cart and its TV (Red 2026-11-12 18:19:31: no small TV in a stream room).
/// The lamps run the stream's lamp logic (strike, rise, steady, a failing ballast, dead; dimmed behind a shut door): the family's
/// odds are Level 0's and the Office's between them (dead 3 %, failing 8 %); every channel is an L03 driven exactly as the slot's
/// own (TitleRooms.ApplyVignetteLampVisual: lerp(0.02, LensPeak, level) x the lamp colour). Row 4 (FamilyShadows): the four lamps
/// over the most furniture cast, as tight cones; the rest light unshadowed.
/// The player after the handoff is the game's CharacterController: every floor piece is solid (the kits' own colliders; the overhead,
/// the bin and the carton get a box of their footprint here, a low one stood up to 0.9 m so the 0.3 m step offset never climbs it);
/// no gap a 0.6 m capsule can enter is narrower than 0.7 m, so nothing traps it; the centre aisle stays clear from door to door; both
/// door pairs' leaves sweep only free floor (nothing within 1.35 m of the axis less than 1.3 m from either door line). Walked by the
/// game's body after Space (FAM-TRAINING, 2026-11-13): 49 m over 17 legs through every aisle and passage, 4 bumps into furniture
/// stopped short, nothing stuck, the eye and the feet never off their height.
/// The phone tier (FrontRoomsTrofferKit.PhoneTier): the desktop's layout, every kit at its LOD1 from the near plane keeping LOD1's
/// own switch and cull (the level transitions' phone rule), a one-level small kit culled past TrainingPhoneCull; the troffers take
/// their phone mesh. Its family is FrontRoomsRoomStream.TitleFamily.Training once the stream has it (the integration appends it,
/// with Available's and Build's cases: TrainingAvailable, Training(bank, seed)); until then the name resolves to Level 0 and
/// nothing builds this room. Names avoid floor, carpet, ceiling, wall, seal and partition; ASCII only.
/// </summary>
public static partial class FrontRoomsTitleVignettes
{
    // ---------------------------------------------------------------------------------------------------------- the plan
    /// <summary>The name of the stream family this room stands for (FrontRoomsRoomStream.TitleFamily, appended by the integration).</summary>
    public const string TrainingFamilyName = "Training";
    /// <summary>The centre aisle's half width: the two sections' inner ends (the doors' axis, the title camera's line).</summary>
    public const float TrainingAisleHalf = .85f;
    /// <summary>Half of a ganged pair of 60 in training tables (Kit_TrainingTable_Row2*: 3.048 m, 0.457 m deep, top 0.737 m).</summary>
    const float TrainingPairHalf = 1.527f, TrainingTableHalfDepth = .231f, TrainingTableTop = .737f;
    /// <summary>The rows' table centres (z): three rows with their chairs pushed in, 1.8 m apart, then the session row 1.95 m on (its
    /// chairs pulled out), the front zone before the front wall beyond it.</summary>
    public static readonly float[] TrainingRowZ = { 2.25f, 4.05f, 5.85f, 7.8f };
    /// <summary>The chairs, at these seats along a pair (two to a 60 in table), each facing its table: in the three back rows pushed
    /// in (their centres this far behind the tables' centre line: the seat's front 0.15-0.2 m under the top), in the session row
    /// pulled out; each moved and turned a little (deterministic from the bank's seed). Kit_TrainingTable_Row2_Tucked is not used:
    /// its four chairs face away from the table (backs to its edge; scene 4's SP3 rows show it too), a kit fix for later.</summary>
    const float TrainingChairIn = .33f, TrainingChairInJitter = .05f, TrainingChairInYaw = 4f;
    const float TrainingChairOut = .64f, TrainingChairJitterXZ = .05f, TrainingChairJitterYaw = 7f;
    static readonly float[] TrainingSeatX = { -1.142f, -.381f, .381f, 1.142f };
    /// <summary>The lamps: L03 troffers on the print's 2 x 4 ft cells (cell centres x 0.6 k, z 0.6 + 1.2 k from the stream's axis and
    /// door line, as the slot's own L03 stand at x 0 / +-3.6: the title's axis on a cell's centre line), four columns by three lit
    /// rows (the slot's twelve channels), and the screen row switched off.</summary>
    public static readonly float[] TrainingLampX = { -4.2f, -1.8f, 1.8f, 4.2f };
    public static readonly float[] TrainingLampZ = { 3.0f, 5.4f, 7.8f };
    public const float TrainingScreenRowZ = 10.2f;
    /// <summary>The L03's light as the stream's Level 0 rooms throw it (RoomStream.BuildRoom: 162 / 96 deg, 0.05 m under the plane).</summary>
    public const float TrainingLampIntensity = 5.2f, TrainingLampRange = 10f;
    static readonly Color TrainingLampColour = new Color(1f, .96f, .88f);
    /// <summary>The front: the screen's centre (x) and its case top (y) on the front wall, the marker board's centre, the overhead's
    /// cart (z, before the screen), the instructor's table (x, z, before the board), the lectern (x, z, yaw: its panels to the rows).</summary>
    public const float TrainingScreenX = -3.44f, TrainingScreenTop = 2.75f, TrainingBoardX = 3.25f, TrainingCartZ = 9.75f;
    public const float TrainingDeskX = 3.0f, TrainingDeskZ = 9.75f, TrainingLecternX = -1.9f, TrainingLecternZ = 10.45f, TrainingLecternYaw = -19f;
    /// <summary>Colliders: a floor piece lower than the player's step offset (0.3 m) gets a box this tall instead of its own height.</summary>
    const float TrainingLowSolid = .35f, TrainingLowSolidHeight = .9f;
    /// <summary>The phone tier: a one-level kit no bigger than this (m) is culled past TrainingPhoneCull (m).</summary>
    const float TrainingPhoneSmall = .7f, TrainingPhoneCull = 7f;

    /// <summary>True when this project can build the training room (its P16 kits and the L03 troffer kit are present).</summary>
    public static bool TrainingAvailable =>
        FrontRoomsTrofferKit.Available && FrontRoomsKitLibrary.Has("Kit_TrainingTable_Row2_Tucked") && FrontRoomsKitLibrary.Has("Kit_StackChair")
        && FrontRoomsKitLibrary.Has("Kit_ProjectionScreen_WallLit") && FrontRoomsKitLibrary.Has("Kit_OverheadProjector_Lit");

    /// <summary>FrontRoomsRoomStream.TitleFamily.Training by name; Level 0 while the stream has no such family.</summary>
    static FrontRoomsRoomStream.TitleFamily TrainingFamily
    {
        get
        {
            FrontRoomsRoomStream.TitleFamily family;
            return Enum.TryParse(TrainingFamilyName, false, out family) ? family : FrontRoomsRoomStream.TitleFamily.Level0;
        }
    }

    // ---------------------------------------------------------------------------------------------------------- the room
    static FrontRoomsTitleVignette Training(Transform bank, int seed)
    {
        var v = Begin(TrainingFamily, bank, "Training room");
        var t = v.root.transform;
        // Level 0's finish (null keeps the slot's paper, carpet and lay-in print), no base, Level 0's reflection zone.
        v.wall = null;
        v.floor = null;
        v.ceiling = null;
        v.hideShellFloor = false;
        v.hideBaseboards = true;
        v.reflectionZone = "Level0";
        var rng = new System.Random(seed);
        var dress = new GameObject("training dress").transform;
        dress.SetParent(t, false);
        TrainingRows(dress, rng);
        TrainingFront(dress, rng);
        TrainingBack(dress);
        TrainingLamps(v, t);
        // Row 4: the lamps over the rows and the front cast, tight; the rest light unshadowed at the L03's own cone and range.
        v.occluders = Occluders(t, dress);
        PickOwnShadows(v, 162f, v.second.Length > 0 && v.second[0] != null ? FrontRooms.Map.ModuleUnits.SquareLightInner : 96f, TrainingLampRange);
        return v;
    }

    /// <summary>The four rows of both sections: ganged pairs of tables (one in dove laminate now and then, as scene 4's rows mix
    /// them), four stack chairs at each pair facing it (one fabric a pair, an odd chair here and there, as scene 4's rows), pushed in
    /// at the three back rows; the session row with its handouts and its chairs pulled out.</summary>
    static void TrainingRows(Transform parent, System.Random rng)
    {
        // per row (back to front) and side (left, right): the pair, its chairs' fabric, and the seat of an odd chair (-1: none)
        string[] pairs = { "Kit_TrainingTable_Row2", "Kit_TrainingTable_Row2", "Kit_TrainingTable_Row2_Dove", "Kit_TrainingTable_Row2",
            "Kit_TrainingTable_Row2", "Kit_TrainingTable_Row2_Dove", "Kit_TrainingTable_Row2_Handouts", "Kit_TrainingTable_Row2_Handouts" };
        string[] fabric = { "Kit_StackChair", "Kit_StackChair", "Kit_StackChair_Charcoal", "Kit_StackChair", "Kit_StackChair", "Kit_StackChair_Charcoal",
            "Kit_StackChair", "Kit_StackChair" };
        int[] odd = { -1, 1, -1, 2, 3, -1, 3, 1 };
        var sx = TrainingAisleHalf + TrainingPairHalf;
        var last = TrainingRowZ.Length - 1;
        for (var k = 0; k <= last; k++)
            for (var s = -1; s <= 1; s += 2)
            {
                var z = TrainingRowZ[k];
                var i = k * 2 + (s < 0 ? 0 : 1);
                var side = s < 0 ? " left" : " right";
                // yaw 180: the kits' sitting side (+Z) toward the back, so the rows face the front wall
                TrainingFloor(parent, pairs[Mathf.Min(i, pairs.Length - 1)], new Vector3(s * sx, 0f, z), 180f, "training row " + k + side);
                var session = k == last;
                for (var c = 0; c < TrainingSeatX.Length; c++)
                {
                    // the chair's sitter faces +Z: yaw about 0 faces the front wall and the pair in front of it
                    var back = session ? TrainingChairOut : TrainingChairIn;
                    var jxz = session ? TrainingChairJitterXZ : TrainingChairInJitter;
                    var jyaw = session ? TrainingChairJitterYaw : TrainingChairInYaw;
                    var at = new Vector3(s * sx + TrainingSeatX[c] + TrainingJitter(rng, jxz * .6f), 0f, z - back + TrainingJitter(rng, jxz));
                    var kit = c == odd[Mathf.Min(i, odd.Length - 1)] ? "Kit_StackChair_Teal" : fabric[Mathf.Min(i, fabric.Length - 1)];
                    TrainingFloor(parent, kit, at, TrainingJitter(rng, jyaw), (session ? "training session chair" : "training chair " + k) + side + " " + c);
                }
            }
    }

    /// <summary>The front: the screen and the board on the front wall either side of the far door, the overhead on its cart, the
    /// lectern, the instructor's table and chair with what is on it, a carton, the easel; every piece clear of the far pair's
    /// leaves.</summary>
    static void TrainingFront(Transform parent, System.Random rng)
    {
        var front = L - EndFace;
        TrainingWall(parent, "Kit_ProjectionScreen_WallLit", new Vector3(TrainingScreenX, TrainingScreenTop, front), Vector3.back, "training screen");
        TrainingWall(parent, "Kit_MarkerBoard_Written", new Vector3(TrainingBoardX, 0f, front), Vector3.back, "training marker board");
        // the overhead: on the low cart's top, its operator side (+Z) and its throw toward the screen, the post at the rows' edge
        TrainingFloor(parent, "Kit_AVCart_Low", new Vector3(TrainingScreenX, 0f, TrainingCartZ), 0f, "training av cart");
        var top = .6612f;
        var cart = FrontRoomsKitLibrary.GetInfo("Kit_AVCart_Low");
        Vector3 anchor;
        if (cart != null && cart.TryAnchor("top", out anchor)) top = anchor.y;
        TrainingFloor(parent, "Kit_OverheadProjector_Lit", new Vector3(TrainingScreenX, top, TrainingCartZ), 0f, "training overhead projector");
        // the lectern beside the screen, the speaker's side (+Z) to the front wall, its panels turned to the rows
        TrainingFloor(parent, "Kit_Lectern_Lit", new Vector3(TrainingLecternX, 0f, TrainingLecternZ), TrainingLecternYaw, "training lectern");
        // the instructor's table before the board (its user side to the board, the modesty panels to the rows) and its chair
        TrainingFloor(parent, "Kit_TrainingTable_Row2_Modesty_Dove", new Vector3(TrainingDeskX, 0f, TrainingDeskZ), 0f, "training instructor table");
        TrainingFloor(parent, "Kit_StackChair_Charcoal", new Vector3(TrainingDeskX + TrainingJitter(rng, .08f), 0f, TrainingDeskZ + .67f), 180f + TrainingJitter(rng, 12f), "training instructor chair");
        TrainingTop(parent, "Kit_Binders", new Vector3(TrainingDeskX + .75f, TrainingTableTop, TrainingDeskZ + .03f), 172f, "training instructor binders");
        TrainingTop(parent, "Kit_PaperStack", new Vector3(TrainingDeskX - .7f, TrainingTableTop, TrainingDeskZ - .03f), 4f, "training instructor handouts");
        TrainingTop(parent, "Kit_CoffeeCup", new Vector3(TrainingDeskX + 1.25f, TrainingTableTop, TrainingDeskZ + .11f), 35f, "training instructor cup");
        // a carton of course material on the floor by the table's end; the flip chart easel in the corner, its pad turned to the rows
        TrainingFloor(parent, "Kit_RecordsCarton_LidOff", new Vector3(TrainingDeskX - 1.05f, 0f, TrainingDeskZ + .75f), 8f, "training carton");
        TrainingFloor(parent, "Kit_FlipChartEasel_Written", new Vector3(4.95f, 0f, 10.75f), 210f, "training flip chart");
        TrainingFloor(parent, "Kit_TrashBin", new Vector3(5.3f, 0f, 9.3f), 0f, "training bin");
    }

    /// <summary>The back and the side aisles: the sign-in table against the back wall with handouts and a binder, the clock over it,
    /// the coat stand, the stack of six chairs and the notice board on the left wall.</summary>
    static void TrainingBack(Transform parent)
    {
        var desk = EndFace + .03f + TrainingTableHalfDepth;
        TrainingFloor(parent, "Kit_TrainingTable_Dove", new Vector3(3.3f, 0f, desk), 0f, "training sign-in table");
        TrainingTop(parent, "Kit_PaperStack", new Vector3(3.0f, TrainingTableTop, desk + .02f), -3f, "training sign-in sheets");
        TrainingTop(parent, "Kit_Binders", new Vector3(3.8f, TrainingTableTop, desk - .01f), 95f, "training sign-in binder");
        TrainingWall(parent, "Kit_WallClock", new Vector3(3.3f, 2.15f, EndFace), Vector3.forward, "training clock");
        TrainingFloor(parent, "Kit_HatStand", new Vector3(-5.2f, 0f, .5f), 20f, "training coat stand");
        // the stack's backs (-Z) to the left wall, 3 cm off it
        var stack = FrontRoomsKitLibrary.GetInfo("Kit_StackChair_Stack6");
        var back = stack != null ? -stack.Min.z : .413f;
        TrainingFloor(parent, "Kit_StackChair_Stack6", new Vector3(-(SideFace - back - .03f), 0f, 2.0f), 90f, "training chair stack");
        TrainingWall(parent, "Kit_NoticeBoard", new Vector3(-SideFace, 0f, 5.0f), Vector3.right, "training notice board");
    }

    // ---------------------------------------------------------------------------------------------------------- the lamps
    /// <summary>The room's own L03 troffers: twelve lit channels (rows from the entrance, columns from the left), each with the slot's
    /// light under it, and the screen row's four troffers built switched off (no Light; the lens at the stream's unlit level).
    /// Q2 (A111, FrontRoomsLampKit.SquareLamps): each troffer a pair of L11 on its column, centred SquareFromTroffer from the L03's
    /// centre (the light with it), the pair's second lens in the channel's second slot, driven as the first (SecondDrive.LensBlock).</summary>
    static void TrainingLamps(FrontRoomsTitleVignette v, Transform t)
    {
        v.ownLamps = true;
        v.keepSlotFixtures = false;
        var square = FrontRoomsLampKit.SquareLamps;
        v.secondDrive = square ? FrontRoomsTitleVignette.SecondDrive.LensBlock : FrontRoomsTitleVignette.SecondDrive.None;
        v.lampColor = TrainingLampColour;
        v.lensColor = TrainingLampColour;
        v.lensPeak = FrontRoomsTrofferKit.LensPeak;
        v.deadChance = .03f;
        v.unstableChance = .08f;
        var lamps = new GameObject("training troffers").transform;
        lamps.SetParent(t, false);
        var count = TrainingLampX.Length * TrainingLampZ.Length;
        Alloc(v, count, square, false);
        var shift = square ? FrontRoomsLampKit.SquareFromTroffer : 0f;
        for (var r = 0; r < TrainingLampZ.Length; r++)
            for (var c = 0; c < TrainingLampX.Length; c++)
            {
                var i = r * TrainingLampX.Length + c;
                var frame = new GameObject("training troffer " + i).transform;
                frame.SetParent(lamps, false);
                frame.localPosition = new Vector3(TrainingLampX[c], H, TrainingLampZ[r] + shift);
                if (square)
                {
                    v.lens[i] = FrontRoomsLampKit.BuildSquarePair(frame, Vector3.zero, "training troffer lens " + i, "training troffer lens " + i + " b", out var second);
                    v.second[i] = second;
                }
                // no whole pair (part of L11's kit missing): this troffer stays L03, its frame back on its 2 x 4 ft cell
                if (square && (v.lens[i] == null || v.second[i] == null)) v.lens[i] = TrainingL03Instead(frame, v, i, shift);
                else if (!square) v.lens[i] = FrontRoomsTrofferKit.Build(frame, Vector3.zero, Quaternion.identity, "training troffer lens " + i);
                // "fluorescent light N": the sound line's fixture hum finds the lamp by name (a T8 / T12 troffer)
                v.lights[i] = DownLight(frame, "fluorescent light " + i, .05f, 162f, square && v.second[i] != null ? FrontRooms.Map.ModuleUnits.SquareLightInner : 96f, TrainingLampColour, TrainingLampIntensity, TrainingLampRange, false);
                v.baseIntensity[i] = TrainingLampIntensity;
            }
        for (var c = 0; c < TrainingLampX.Length; c++)
        {
            var frame = new GameObject("training troffer screen row " + c).transform;
            frame.SetParent(lamps, false);
            frame.localPosition = new Vector3(TrainingLampX[c], H, TrainingScreenRowZ + shift);
            MeshRenderer offA = null, offB = null;
            if (square) offA = FrontRoomsLampKit.BuildSquarePair(frame, Vector3.zero, "training troffer lens off " + c, "training troffer lens off " + c + " b", out offB);
            if (square && offA != null && offB != null)
            {
                TrainingLensOff(offA);
                TrainingLensOff(offB);
                continue;
            }
            if (square)
            {
                // no whole pair (part of L11's kit missing): L03 on its 2 x 4 ft cell, as before Q2
                for (var k = frame.childCount - 1; k >= 0; k--) UnityEngine.Object.Destroy(frame.GetChild(k).gameObject);
                frame.localPosition -= new Vector3(0f, 0f, shift);
            }
            TrainingLensOff(FrontRoomsTrofferKit.Build(frame, Vector3.zero, Quaternion.identity, "training troffer lens off " + c));
        }
    }

    // Q2's pair could not be built: what of it was built goes, the frame moves back by the pair's shift and hangs L03.
    static Renderer TrainingL03Instead(Transform frame, FrontRoomsTitleVignette v, int i, float shift)
    {
        for (var c = frame.childCount - 1; c >= 0; c--)
        {
            var go = frame.GetChild(c).gameObject;
            if (go.GetComponent<Light>() != null) continue;
            UnityEngine.Object.Destroy(go);
        }
        if (v.second != null && i < v.second.Length) v.second[i] = null;
        frame.localPosition -= new Vector3(0f, 0f, shift);
        return FrontRoomsTrofferKit.Build(frame, Vector3.zero, Quaternion.identity, "training troffer lens " + i);
    }

    static MaterialPropertyBlock trainingOffBlock;

    /// <summary>A troffer switched off at the wall: its lens as the stream shows an unlit L03 (the lamp colour x 0.02).</summary>
    static void TrainingLensOff(Renderer lens)
    {
        if (lens == null) return;
        if (trainingOffBlock == null) trainingOffBlock = new MaterialPropertyBlock();
        lens.GetPropertyBlock(trainingOffBlock);
        trainingOffBlock.SetColor("_EmissionColor", TrainingLampColour * .02f);
        lens.SetPropertyBlock(trainingOffBlock);
    }

    // ---------------------------------------------------------------------------------------------------------- the kits
    /// <summary>A floor piece (or one standing on another, as the overhead on its cart): the kit's colliders, a box of its footprint
    /// when it has none.</summary>
    static GameObject TrainingFloor(Transform parent, string kit, Vector3 at, float yaw, string label)
    {
        var go = FrontRoomsKitLibrary.Spawn(kit, parent, at, yaw, null, true, label, false);
        TrainingFinish(go, kit, true);
        return go;
    }

    /// <summary>A wall piece, flush (no collider: the wall stops the player 0.3 m off it).</summary>
    static GameObject TrainingWall(Transform parent, string kit, Vector3 wallPoint, Vector3 normal, string label)
    {
        var go = WallKit(parent, kit, wallPoint, normal, label);
        TrainingFinish(go, kit, false);
        return go;
    }

    /// <summary>A desk-top piece (on a table whose collider keeps the player off it).</summary>
    static GameObject TrainingTop(Transform parent, string kit, Vector3 at, float yaw, string label)
    {
        var go = FrontRoomsKitLibrary.Spawn(kit, parent, at, yaw, null, false, label, false);
        TrainingFinish(go, kit, false);
        return go;
    }

    static void TrainingFinish(GameObject go, string kit, bool solid)
    {
        if (go == null) return;
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        if (solid) TrainingSolid(go, info);
        if (Phone) TrainingPhoneKit(go, info);
    }

    /// <summary>A box collider over the kit's footprint for a floor piece that carries none (the overhead on its cart, a bin, a
    /// carton); stood up to TrainingLowSolidHeight when the piece is under TrainingLowSolid, so the player never steps onto it.</summary>
    static void TrainingSolid(GameObject go, FrontRoomsKitLibrary.Info info)
    {
        if (go == null || info == null || go.GetComponentInChildren<Collider>(true) != null) return;
        var fp = info.Footprint;
        var y0 = Mathf.Max(0f, info.Min.y);
        var h = info.Max.y - y0;
        if (h <= .02f || fp.width <= .01f || fp.height <= .01f) return;
        if (h < TrainingLowSolid) h = TrainingLowSolidHeight;
        var box = go.AddComponent<BoxCollider>();
        box.center = new Vector3(fp.center.x, y0 + h * .5f, fp.center.y);
        box.size = new Vector3(fp.width, h, fp.height);
    }

    /// <summary>The phone tier for one kit: its LOD1 from the near plane (LOD0's renderers off) keeping LOD1's own switch and cull, as
    /// the level transitions' phone props (FrontRoomsTransitionKit.Chunk); a small kit with one level culled past TrainingPhoneCull.</summary>
    static void TrainingPhoneKit(GameObject go, FrontRoomsKitLibrary.Info info)
    {
        var group = go.GetComponent<LODGroup>();
        if (group != null)
        {
            var lods = group.GetLODs();
            if (lods.Length < 2 || lods[1].renderers == null || lods[1].renderers.Length == 0) return;
            var lod1 = lods[1].renderers;
            var keep = new LOD[lods.Length - 1];
            keep[0] = new LOD(lods[1].screenRelativeTransitionHeight, lod1);
            for (var i = 2; i < lods.Length; i++) keep[i - 1] = lods[i];
            group.SetLODs(keep);
            FrontRoomsLodFade.Apply(group);
            if (lods[0].renderers != null)
                for (var i = 0; i < lods[0].renderers.Length; i++)
                    if (lods[0].renderers[i] != null && Array.IndexOf(lod1, lods[0].renderers[i]) < 0) lods[0].renderers[i].enabled = false;
            return;
        }
        if (info == null) return;
        var size = info.Size;
        var s = Mathf.Max(size.x, Mathf.Max(size.y, size.z));
        if (s <= 0f || s > TrainingPhoneSmall) return;
        var renderers = go.GetComponentsInChildren<Renderer>(true);
        if (renderers.Length == 0) return;
        group = go.AddComponent<LODGroup>();
        group.localReferencePoint = (info.Min + info.Max) * .5f;
        group.size = s;
        // the kit importer's rule: screen height = size / (2 d tan 38 deg) at the reference 76 deg vertical field
        group.SetLODs(new[] { new LOD(s / (2f * TrainingPhoneCull * Mathf.Tan(38f * Mathf.Deg2Rad)), renderers) });
        FrontRoomsLodFade.Apply(group);
    }

    static float TrainingJitter(System.Random rng, float amount)
    {
        return (float)(rng.NextDouble() * 2.0 - 1.0) * amount;
    }
}
