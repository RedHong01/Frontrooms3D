using System;
using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>Hiding (交互设计 · 躲藏, 2026-12-17): what a hide spot is made of. Append only.</summary>
public enum FrontRoomsHideKind : byte
{
    /// <summary>The knee space under an office desk: the player lies under it along the knee, the head at the desk's open end turned
    /// to the room (D-B, Red 2026-12-19 18:37; FrontRoomsHideDress.OfficeDeskHideEye).</summary>
    Desk,
    /// <summary>A storage room's back corner (a closet once it is dressed as one): the player crouches there, facing into the room.</summary>
    Closet
}

/// <summary>Hiding: where the player is with a hide spot. The game sets it every frame (FrontRoomsMapHunter.SetHiding). Append only.</summary>
public enum FrontRoomsHidePhase : byte
{
    /// <summary>Not in a spot.</summary>
    None,
    /// <summary>Going in (FrontRooms3DGame.HideEnterSeconds): seen as ever, and its noise is made as it begins.</summary>
    Entering,
    /// <summary>In: never seen, never touched; only a check of this spot finds the player.</summary>
    Hidden,
    /// <summary>Coming out (FrontRooms3DGame.HideLeaveSeconds): seen as ever, and its noise is made as it begins.</summary>
    Leaving
}

/// <summary>
/// Hiding (交互设计 · 躲藏; Red 2026-12-17: "用办公室现成的地方，比如桌底和储物间。玩家进去时如果被它听到，它就会来搜。"): a place the
/// office already has where the player can hide: the knee space under a desk, or a storage room's back corner. The place hides the
/// player, never the dark (rule 11). Read by FrontRoomsHideSpots from the dressed floor; used by the game (FrontRooms3DGame.Hide.cs)
/// and the Relay (FrontRoomsMapHunter.Hide.cs). World points, as the floor stands (a floor is read again after the map's root moves).
/// </summary>
public sealed class FrontRoomsHideSpot
{
    /// <summary>Its number on the floor (unique per floor, for the logs).</summary>
    public readonly int Id;
    public readonly FrontRoomsHideKind Kind;
    /// <summary>The cell the hidden body is in, and the cell of the stand point.</summary>
    public readonly GridCoord Cell, StandCell;
    /// <summary>Feet in front of the opening: where the player comes out, and where the Relay stands to look in.</summary>
    public readonly Vector3 StandPoint;
    /// <summary>Feet while hidden.</summary>
    public readonly Vector3 HidePoint;
    /// <summary>Flat unit vector out of the opening: the middle of the peek.</summary>
    public readonly Vector3 Out;
    /// <summary>The camera's height over HidePoint while hidden.</summary>
    public readonly float EyeHeight;
    /// <summary>What E aims at (world, axis aligned).</summary>
    public readonly Bounds AimBox;
    /// <summary>What it was made from, for the logs.</summary>
    public readonly string Source;
    /// <summary>
    /// A closet planned where the desks leave an Office zone thin (FrontRoomsHideSpots.Read): it waits for 游戏视觉's closet to be
    /// built at Doorway, and until then it is never offered to the player or the Relay.
    /// </summary>
    public readonly bool Planned;
    /// <summary>
    /// A closet's doorway: the middle of its planned box's front at floor height, facing out of it (Pose.identity for other spots). The
    /// built closet's doors stand 0.075 m behind it, and its way in is off the middle (FrontRoomsHideCloset.OpeningWorld).
    /// </summary>
    public readonly Pose Doorway;
    /// <summary>The closet built there (游戏视觉's FrontRoomsHideCloset: its doors, its inside and the hidden feet), or null (a desk, a storage corner).</summary>
    public readonly FrontRoomsHideCloset Closet;
    /// <summary>
    /// A lesson closet (FrontRoomsHideSpots.MarkLesson; 12-18, floor 1's reception, 教程设计 S3): it may stand in the station, where
    /// no other spot may; never in a stairwell or a Run! room all the same.
    /// </summary>
    public readonly bool Lesson;

    public FrontRoomsHideSpot(int id, FrontRoomsHideKind kind, GridCoord cell, GridCoord standCell, Vector3 standPoint, Vector3 hidePoint, Vector3 outward, float eyeHeight, Bounds aimBox, string source)
        : this(id, kind, cell, standCell, standPoint, hidePoint, outward, eyeHeight, aimBox, source, false, Pose.identity)
    {
    }

    public FrontRoomsHideSpot(int id, FrontRoomsHideKind kind, GridCoord cell, GridCoord standCell, Vector3 standPoint, Vector3 hidePoint, Vector3 outward, float eyeHeight, Bounds aimBox, string source,
        bool planned, Pose doorway, FrontRoomsHideCloset closet = null, bool lesson = false)
    {
        Id = id;
        Kind = kind;
        Cell = cell;
        StandCell = standCell;
        StandPoint = standPoint;
        HidePoint = hidePoint;
        outward.y = 0f;
        Out = outward.sqrMagnitude > 1e-6f ? outward.normalized : Vector3.forward;
        EyeHeight = eyeHeight;
        AimBox = aimBox;
        Source = source ?? "";
        Planned = planned;
        Doorway = doorway;
        Closet = closet;
        Lesson = lesson;
    }

    /// <summary>The middle of the opening, where its noises are made and where the Relay looks.</summary>
    public Vector3 Opening => (StandPoint + HidePoint) * .5f;

    public override string ToString() => "spot " + Id + " (" + (Planned ? "planned " : "") + (Lesson ? "lesson " : "") + Kind + " " + Source + " at " + HidePoint.x.ToString("0.0", CultureInfo.InvariantCulture) + ", "
        + HidePoint.z.ToString("0.0", CultureInfo.InvariantCulture) + ")";
}

/// <summary>
/// Hiding: the hide spots of a built, dressed chunk, and the rules for where one may be (交互设计 · 躲藏, 2026-12-17). Read by the game
/// (FrontRooms3DGame.Hide.cs) once the map has settled, and by the map interaction tests.
/// - A desk: every Kit_OfficeDesk under the chunk's root (the dressing's workstations and an office terminal's desk; a pile's pieces are
///   named "Kit_OfficeDesk / ..." and never match). Its knee space opens on the kit's +Z (Kit_OfficeDesk.json, office_desk.py): clear
///   x -0.30..+0.69, about 0.71 m deep from the front at z +0.381, 0.665 m under the apron. Until 游戏视觉's dressing clears it (a knee
///   space with no collider, the chair aside) the kit's one box fills it: the hidden body's controller is off while it is in.
/// - A storage room: every intact back-of-house module room (Low_Storage_2x3 today): a corner of its back cell (the farthest from its
///   openings, walking inside it) against two of its walls, clear of its shelving. A stand-in until a closet is dressed there.
/// - Office closets: in an Office zone the desks leave cells far from any spot (the first check, 12-17: desks alone reach 52 % of
///   Office-zone cells within 5 cells of walking). Each chunk plans up to MaxClosetsPerChunk closets against plain walls (a cell with no
///   door, arch or window edge), where the closet's volume and its stand point are clear, greedily covering the chunk's Office cells to
///   ClosetCoverCells of walking, and builds each (游戏视觉's FrontRoomsHideDress.Closet at its Doorway: a steel two-door wardrobe,
///   coats inside). A chunk read again keeps the closets it has: they count as spots, as cover and toward the chunk's
///   MaxClosetsPerChunk, so reading a chunk again never adds closets (the combined test, 12-17 09:20: a second read built 5 more).
/// - Reading dresses too (游戏视觉's, idempotent): every desk's knee space is cleared (FrontRoomsHideDress.DeskKnee: chairs rolled
///   out, the solid box swapped for the desk's parts) before its spot is made. A chunk in the camera's view is read undressed (Read's
///   dress false: desks as they stand, the kit's box still in the knee, no closet planned or built) and read again, dressed, once it
///   is out of sight (12-18: until then a chunk in view was not read at all, so the chunk the player stood in offered no spot).
/// - Lesson closets (MarkLesson; 12-18, floor 1's reception, 教程设计 S3): a closet built anywhere and marked is a spot while it
///   stands, read at once (it needs no dressing); the station takes it; it counts toward no chunk's closets.
/// - Never in a stairwell, the start area, the station, a Run! room or a Run! room's armed area (Allowed; the game asks again when it
///   offers HIDE, as Run! rooms are planned when their zones are first met).
/// </summary>
public static class FrontRoomsHideSpots
{
    public const string DeskKit = "Kit_OfficeDesk";
    /// <summary>The camera over the hidden feet: under a desk's apron (0.665 m), and crouched in a closet (between two of its louvres' blades) or a storage corner.</summary>
    public const float DeskEyeHeight = .5f, ClosetEyeHeight = FrontRoomsHideCloset.HideEye;
    // Kit_OfficeDesk's knee space, kit-local: the middle across and the front edge, where the stand tries start (the hidden feet:
    // FrontRoomsHideDress.OfficeDeskHideEye since D-B, 12-19).
    const float DeskKneeX = .2f, DeskFrontZ = .381f;
    // Where the stand point may go out from the desk's front and across it, tried in order (a chair may stand in the first).
    static readonly float[] DeskStandOut = { .75f, 1f, .6f, 1.25f };
    static readonly float[] DeskStandAcross = { 0f, -.4f, .4f };
    // A storage corner: this far from each wall; the stand point this far from it toward the cell's middle; the crouched body's height.
    const float CornerInset = .55f, CornerStand = 1.1f, CrouchHeight = 1f;
    static readonly List<Transform> scratch = new List<Transform>();
    static readonly List<Transform> desks = new List<Transform>();
    static readonly List<FrontRoomsHideCloset> closetScratch = new List<FrontRoomsHideCloset>();
    /// <summary>
    /// A closet's stand point this far in front of it: clear of its moving door, which hangs on the jamb at the room viewer's right and
    /// swings 0.35 m out past the front.
    /// </summary>
    public const float ClosetStandOut = 1f;
    /// <summary>
    /// A closet's hidden feet, and so its eye, this far behind its door plane: 0.11 m behind the doors' inner side, at the crouched eye
    /// (ClosetEyeHeight), so what the doors leave open shows the room (Red 12-19: 「玩家应该能够透过缝隙去看周围的环境」). The point itself is
    /// the closet's (FrontRoomsHideCloset.HideLocal: its door plane stands behind the planned front, its eye off the middle). The game
    /// lowers the camera's near clip while hidden in a closet (FrontRooms3DGame.HideClosetNearClip), so nothing of the doors is cut at
    /// any look on any screen.
    /// </summary>
    public const float ClosetPeekBack = FrontRoomsHideCloset.HideBack;
    static readonly List<GridCoord> roomCells = new List<GridCoord>();
    static readonly Dictionary<GridCoord, int> roomDepth = new Dictionary<GridCoord, int>();
    static readonly Queue<GridCoord> roomQueue = new Queue<GridCoord>();
    /// <summary>A planned office closet: width along its wall, height, depth out of it (metres).</summary>
    public const float ClosetWidth = 1f, ClosetHeight = 2.1f, ClosetDepth = .7f;
    /// <summary>Closets are planned until every Office cell of the chunk lies within this many cells of walking of a spot, at most this many a chunk.</summary>
    public const int ClosetCoverCells = 4, MaxClosetsPerChunk = 3;
    static readonly Collider[] overlaps = new Collider[16];
    static readonly GridCoord[] Steps = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };
    static readonly List<GridCoord> officeCells = new List<GridCoord>();
    static readonly HashSet<GridCoord> uncovered = new HashSet<GridCoord>();
    static readonly List<GridCoord> gainOrder = new List<GridCoord>();
    static readonly Dictionary<GridCoord, int> gainOf = new Dictionary<GridCoord, int>();
    static readonly Dictionary<GridCoord, int> walkDepth = new Dictionary<GridCoord, int>();
    static readonly Queue<GridCoord> walkQueue = new Queue<GridCoord>();

    /// <summary>
    /// The hide spots of one built chunk (its root as built now), allowed by the rules, added to <paramref name="into"/>; ids from
    /// <paramref name="nextId"/> on. <paramref name="ignore"/>: a collider the clearance tests pass by (the player's own). Physics
    /// must be in step with the transforms (the caller syncs). Returns how many it added. <paramref name="dress"/> false (a chunk in
    /// the camera's view): nothing is dressed or built (no knee cleared, no closet planned); the closets already standing are read.
    /// </summary>
    public static int Read(FrontRoomsMapWorld map, GridCoord chunk, GameObject root, List<FrontRoomsHideSpot> into, ref int nextId, Collider ignore = null,
        bool dress = true)
    {
        if (map == null || root == null || into == null) return 0;
        var before = into.Count;
        scratch.Clear();
        root.GetComponentsInChildren(true, scratch);
        // The desks' knee spaces cleared first (chairs out), so the stand points are tried where the chairs now stand.
        desks.Clear();
        for (var i = 0; i < scratch.Count; i++)
        {
            var t = scratch[i];
            if (t == null || t.name != DeskKit || !t.gameObject.activeInHierarchy || !Upright(t)) continue;
            if (dress) FrontRoomsHideDress.DeskKnee(t.gameObject, true);
            desks.Add(t);
        }
        scratch.Clear();
        for (var i = 0; i < desks.Count; i++)
        {
            var spot = DeskSpot(map, desks[i], ref nextId, ignore);
            if (spot != null && Allowed(map, spot, out _)) into.Add(spot);
        }
        desks.Clear();
        StorageSpots(map, chunk, into, ref nextId, ignore);
        // Closets already built in this chunk (a chunk read again) are spots and cover; new ones are planned round them and built.
        closetScratch.Clear();
        root.GetComponentsInChildren(true, closetScratch);
        var closetsHere = 0;
        for (var i = 0; i < closetScratch.Count; i++)
        {
            // Every closet standing in the chunk counts toward its cap, a spot or not (one a Run! room took since).
            if (closetScratch[i] != null) closetsHere++;
            // A lesson closet (MarkLesson) is the game's to read, wherever it stands.
            if (closetScratch[i] == null || lessons.Contains(closetScratch[i])) continue;
            var spot = ClosetSpotOf(map, closetScratch[i], nextId);
            if (spot == null || !Allowed(map, spot, out _)) continue;
            nextId++;
            into.Add(spot);
        }
        closetScratch.Clear();
        // In the camera's view no closet is planned or built (it would be seen to appear): the game reads the chunk again out of sight.
        if (!dress) return into.Count - before;
        var planned = into.Count;
        PlanClosets(map, chunk, into, before, closetsHere, ref nextId, ignore);
        for (var i = planned; i < into.Count; i++)
        {
            var plan = into[i];
            var built = FrontRoomsHideDress.Closet(root.transform, plan.Doorway, ClosetWidth, ClosetHeight, ClosetDepth);
            into[i] = (built != null ? ClosetSpotOf(map, built, plan.Id) : null) ?? plan;
        }
        return into.Count - before;
    }

    // Lesson closets (MarkLesson), wherever they stand (floor 1's reception props are the map's, not a chunk's); a destroyed one drops out.
    static readonly List<FrontRoomsHideCloset> lessons = new List<FrontRoomsHideCloset>();

    /// <summary>
    /// Floor 1's reception lesson closet (12-18; Red 「教玩家去如何使用这个柜子去进行躲避」, 教程设计 S3, 关卡设计's first room): a built
    /// closet (FrontRoomsHideDress.Closet) marked here is a hide spot while it stands, wherever it stands, the station included (never
    /// a stairwell, the start area, which is reserved and never built, or a Run! room). It counts toward no chunk's closets.
    /// </summary>
    public static void MarkLesson(FrontRoomsHideCloset closet)
    {
        if (closet != null && !lessons.Contains(closet)) lessons.Add(closet);
    }

    /// <summary>
    /// Keeps <paramref name="spots"/> in step with this map's lesson closets: one spot for each that stands, is enabled and is
    /// allowed (ids from <paramref name="nextId"/> on), the same spot while it stays, none once it goes. True when it changed.
    /// </summary>
    public static bool SyncLessonSpots(FrontRoomsMapWorld map, List<FrontRoomsHideSpot> spots, ref int nextId)
    {
        if (map == null || spots == null) return false;
        var changed = false;
        lessons.RemoveAll(c => c == null);
        for (var i = spots.Count - 1; i >= 0; i--)
        {
            var closet = spots[i].Closet;
            if (closet != null && closet.enabled && closet.gameObject.activeInHierarchy && lessons.Contains(closet)) continue;
            spots.RemoveAt(i);
            changed = true;
        }
        for (var i = 0; i < lessons.Count; i++)
        {
            var closet = lessons[i];
            if (!closet.enabled || !closet.gameObject.activeInHierarchy || !closet.transform.IsChildOf(map.transform) || spots.Exists(s => s.Closet == closet)) continue;
            var spot = ClosetSpotOf(map, closet, nextId, true);
            if (spot == null || !Allowed(map, spot, out _)) continue;
            nextId++;
            spots.Add(spot);
            changed = true;
        }
        return changed;
    }

    // A desk standing up (not a pile's piece on its side).
    static bool Upright(Transform desk) => Vector3.Dot(desk.up, Vector3.up) >= .9f;

    /// <summary>
    /// A built closet's spot: the hidden feet where the closet has them (HideLocal: ClosetPeekBack behind its door plane, at the hidden
    /// view's place across; the eye at ClosetEyeHeight), the stand point ClosetStandOut in front of it (clear of the door's swing),
    /// facing out. Null when its stand point is off the map.
    /// </summary>
    public static FrontRoomsHideSpot ClosetSpotOf(FrontRoomsMapWorld map, FrontRoomsHideCloset closet, int id, bool lesson = false)
    {
        if (map == null || closet == null) return null;
        var frame = closet.transform;
        var outward = frame.forward;
        outward.y = 0f;
        if (outward.sqrMagnitude < 1e-4f) return null;
        outward.Normalize();
        var floorY = frame.position.y;
        var hide = frame.TransformPoint(closet.HideLocal);
        hide.y = floorY;
        // a lesson closet stands where its set piece needs it: its stand point is in front of the door that opens, not of the middle
        var stand = frame.TransformPoint(new Vector3(lesson ? closet.OpeningCentreX : 0f, 0f, ClosetStandOut));
        stand.y = floorY;
        var standCell = map.CellOf(stand);
        if (!map.IsBuilt(standCell)) return null;
        var across = Mathf.Abs(outward.x) > .5f;
        var box = new Bounds(frame.position - outward * (ClosetDepth * .5f) + Vector3.up * (ClosetHeight * .5f),
            new Vector3(across ? ClosetDepth : ClosetWidth, ClosetHeight, across ? ClosetWidth : ClosetDepth));
        return new FrontRoomsHideSpot(id, FrontRoomsHideKind.Closet, map.CellOf(hide), standCell, stand, hide, outward, ClosetEyeHeight, box, lesson ? "lesson closet" : "office closet",
            false, new Pose(frame.position, frame.rotation), closet, lesson);
    }

    /// <summary>The rules: both cells built and none in a stairwell, the start area or the station (a lesson closet may stand in the station); neither cell in a Run! room, neither point in a Run! room's armed area.</summary>
    public static bool Allowed(FrontRoomsMapWorld map, FrontRoomsHideSpot spot, out string why)
    {
        why = null;
        if (map == null || spot == null)
        {
            why = "no map";
            return false;
        }
        if (!CellFine(map, spot.Cell, spot.Lesson, out why) || !CellFine(map, spot.StandCell, spot.Lesson, out why)) return false;
        var runs = map.RunRooms;
        if (runs == null) return true;
        if (map.RunRoomAt(spot.Cell) != null || map.RunRoomAt(spot.StandCell) != null)
        {
            why = "a Run! room";
            return false;
        }
        var hide = map.transform.InverseTransformPoint(spot.HidePoint);
        var stand = map.transform.InverseTransformPoint(spot.StandPoint);
        var rooms = runs.Rooms;
        for (var i = 0; i < rooms.Count; i++)
        {
            var room = rooms[i];
            if (room == null || (!room.InArmedZone(hide.x, hide.z) && !room.InArmedZone(stand.x, stand.z))) continue;
            why = "a Run! room's armed area";
            return false;
        }
        return true;
    }

    static bool CellFine(FrontRoomsMapWorld map, GridCoord cell, bool lesson, out string why)
    {
        why = !map.IsBuilt(cell) ? "unbuilt" : map.InStairwell(cell) ? "a stairwell" : map.InStartArea(cell) ? "the start area"
            : !lesson && map.InStation(cell) ? "the station" : null;
        return why == null;
    }

    // A desk's knee space: the hidden feet inside it, the stand point in front (clear of a chair when one of the tries is), facing out.
    static FrontRoomsHideSpot DeskSpot(FrontRoomsMapWorld map, Transform desk, ref int nextId, Collider ignore)
    {
        var outward = desk.forward;
        outward.y = 0f;
        // A desk on its side (a pile) never hides anyone.
        if (outward.sqrMagnitude < .5f || !Upright(desk)) return null;
        outward.Normalize();
        var across = Vector3.Cross(Vector3.up, outward);
        var floorY = desk.position.y;
        // The knee as 游戏视觉 dressed it (desk-local), else the kit's own numbers.
        var knee = FrontRoomsHideDress.KneeOf(desk) ?? FrontRoomsHideDress.OfficeDeskKnee;
        // The hidden feet under the hidden eye (D-B, Red 2026-12-19 18:37): the body along the knee's width, the head at the desk's
        // open end turned to the room, the eye 0.27 m inside the front edge (FrontRoomsHideDress.OfficeDeskHideEye; until then the
        // knee's middle). The knee still caps the eye under the apron.
        var hideEye = FrontRoomsHideDress.OfficeDeskHideEye;
        var hide = desk.TransformPoint(new Vector3(hideEye.x, 0f, hideEye.z));
        hide.y = floorY;
        var eye = Mathf.Min(DeskEyeHeight, knee.max.y - .12f);
        var front = desk.TransformPoint(new Vector3(DeskKneeX, 0f, DeskFrontZ));
        front.y = floorY;
        var stand = front + outward * DeskStandOut[0];
        var clear = false;
        for (var o = 0; o < DeskStandOut.Length && !clear; o++)
        for (var a = 0; a < DeskStandAcross.Length && !clear; a++)
        {
            var p = front + outward * DeskStandOut[o] + across * DeskStandAcross[a];
            if (!BodyClear(p, ModuleUnits.PlayerHeight, ignore)) continue;
            stand = p;
            clear = true;
        }
        var cell = map.CellOf(hide);
        var standCell = map.CellOf(stand);
        if (!map.IsBuilt(cell) || !map.IsBuilt(standCell) || !Joined(map, cell, standCell)) return null;
        return new FrontRoomsHideSpot(nextId++, FrontRoomsHideKind.Desk, cell, standCell, stand, hide, outward, eye, DeskBox(desk), clear ? DeskKit : DeskKit + ", stand blocked");
    }

    // Kit_OfficeDesk's own box (1.524 x 0.741 x 0.762, pivot at the floor's middle) as a world box: its single collider goes once dressed.
    static Bounds DeskBox(Transform desk)
    {
        var box = new Bounds(desk.TransformPoint(Vector3.zero), Vector3.zero);
        for (var i = 0; i < 8; i++)
            box.Encapsulate(desk.TransformPoint(new Vector3((i & 1) == 0 ? -.762f : .762f, (i & 2) == 0 ? 0f : .741f, (i & 4) == 0 ? -.381f : .381f)));
        return box;
    }

    // The same cell, or two cells side by side with no wall or pane between them.
    static bool Joined(FrontRoomsMapWorld map, GridCoord a, GridCoord b)
    {
        if (a == b) return true;
        if (Mathf.Abs(a.x - b.x) + Mathf.Abs(a.y - b.y) != 1) return false;
        var passage = map.PassageBetween(a, b);
        return passage != FrontRoomsMapWorld.Passage.Wall && passage != FrontRoomsMapWorld.Passage.Glass;
    }

    // Every intact back-of-house room of the chunk: one corner of its back cell.
    static void StorageSpots(FrontRoomsMapWorld map, GridCoord chunkCoord, List<FrontRoomsHideSpot> into, ref int nextId, Collider ignore)
    {
        if (map.Cache == null || !map.Cache.TryGetGenerated(chunkCoord, out var chunk) || chunk == null || chunk.rooms == null) return;
        var origin = chunk.Cell(0, 0);
        for (var r = 0; r < chunk.rooms.Length; r++)
        {
            var module = chunk.ModuleOf(r);
            if (module == null || !module.backOfHouse || !chunk.RoomIntact(r)) continue;
            var rect = chunk.rooms[r];
            roomCells.Clear();
            for (var j = rect.y; j < rect.y + rect.h; j++)
            for (var i = rect.x; i < rect.x + rect.w; i++)
                roomCells.Add(chunk.Cell(i, j));
            // Walking inside the room from its openings (an edge out of it that is not a wall or a pane): the back cells come last.
            roomDepth.Clear();
            roomQueue.Clear();
            for (var k = 0; k < roomCells.Count; k++)
            {
                var c = roomCells[k];
                foreach (var s in Steps)
                {
                    var n = c + s;
                    if (InRoom(rect, origin, n)) continue;
                    var edge = map.EffectiveEdge(c, n);
                    if (edge == EdgeKind.Wall || edge == EdgeKind.Window || roomDepth.ContainsKey(c)) continue;
                    roomDepth[c] = 0;
                    roomQueue.Enqueue(c);
                }
            }
            if (roomQueue.Count == 0) continue;
            while (roomQueue.Count > 0)
            {
                var c = roomQueue.Dequeue();
                foreach (var s in Steps)
                {
                    var n = c + s;
                    if (!InRoom(rect, origin, n) || roomDepth.ContainsKey(n)) continue;
                    var edge = map.EffectiveEdge(c, n);
                    if (edge == EdgeKind.Wall || edge == EdgeKind.Window) continue;
                    roomDepth[n] = roomDepth[c] + 1;
                    roomQueue.Enqueue(n);
                }
            }
            roomCells.Sort(BackFirst);
            FrontRoomsHideSpot spot = null;
            for (var k = 0; k < roomCells.Count && spot == null; k++)
                if (roomDepth.ContainsKey(roomCells[k])) spot = CornerSpot(map, rect, origin, roomCells[k], ref nextId, ignore);
            if (spot != null && Allowed(map, spot, out _)) into.Add(spot);
        }
        roomCells.Clear();
        roomDepth.Clear();
    }

    static int BackFirst(GridCoord a, GridCoord b)
    {
        var da = roomDepth.TryGetValue(a, out var x) ? x : -1;
        var db = roomDepth.TryGetValue(b, out var y) ? y : -1;
        if (da != db) return db.CompareTo(da);
        if (a.x != b.x) return a.x.CompareTo(b.x);
        return a.y.CompareTo(b.y);
    }

    static bool InRoom(CellRect rect, GridCoord origin, GridCoord cell) => rect.Contains(cell.x - origin.x, cell.y - origin.y);

    // A corner of the cell against two of the room's walls, clear for a crouched body, with a clear stand point toward the cell's middle.
    static FrontRoomsHideSpot CornerSpot(FrontRoomsMapWorld map, CellRect rect, GridCoord origin, GridCoord cell, ref int nextId, Collider ignore)
    {
        var center = map.CellCenter(cell);
        var xAxis = map.CellCenter(new GridCoord(cell.x + 1, cell.y)) - center;
        var zAxis = map.CellCenter(new GridCoord(cell.x, cell.y + 1)) - center;
        xAxis.y = zAxis.y = 0f;
        if (xAxis.sqrMagnitude < 1e-4f || zAxis.sqrMagnitude < 1e-4f) return null;
        xAxis.Normalize();
        zAxis.Normalize();
        var reach = MapGrid.CellSize * .5f - CornerInset;
        for (var sx = 1; sx >= -1; sx -= 2)
        for (var sy = 1; sy >= -1; sy -= 2)
        {
            var nx = new GridCoord(cell.x + sx, cell.y);
            var ny = new GridCoord(cell.x, cell.y + sy);
            if (InRoom(rect, origin, nx) || InRoom(rect, origin, ny)) continue;
            if (map.EffectiveEdge(cell, nx) != EdgeKind.Wall || map.EffectiveEdge(cell, ny) != EdgeKind.Wall) continue;
            var hide = center + xAxis * (sx * reach) + zAxis * (sy * reach);
            var toMiddle = center - hide;
            toMiddle.y = 0f;
            toMiddle.Normalize();
            var stand = hide + toMiddle * CornerStand;
            if (!BodyClear(hide, CrouchHeight, ignore) || !BodyClear(stand, ModuleUnits.PlayerHeight, ignore)) continue;
            var box = new Bounds(hide + Vector3.up * .5f, new Vector3(1.1f, 1f, 1.1f));
            return new FrontRoomsHideSpot(nextId++, FrontRoomsHideKind.Closet, cell, map.CellOf(stand), stand, hide, toMiddle, ClosetEyeHeight, box, "storage room corner");
        }
        return null;
    }

    // Office closets: the chunk's Office cells far from its spots get closets against plain walls, the best cover first, until the
    // chunk has MaxClosetsPerChunk (those it has already, built, included).
    static void PlanClosets(FrontRoomsMapWorld map, GridCoord chunkCoord, List<FrontRoomsHideSpot> into, int from, int built, ref int nextId, Collider ignore)
    {
        if (map.Cache == null || map.Cache.Generator == null || !map.Cache.TryGetGenerated(chunkCoord, out var chunk) || chunk == null) return;
        officeCells.Clear();
        for (var j = 0; j < MapGrid.ChunkCells; j++)
        for (var i = 0; i < MapGrid.ChunkCells; i++)
        {
            var c = chunk.Cell(i, j);
            if (!CellFine(map, c, false, out _) || map.RunRoomAt(c) != null) continue;
            if (map.Cache.Generator.ZoneOf(c).theme == ZoneTheme.Office) officeCells.Add(c);
        }
        if (officeCells.Count == 0) return;
        uncovered.Clear();
        for (var k = 0; k < officeCells.Count; k++) uncovered.Add(officeCells[k]);
        for (var k = from; k < into.Count; k++) Cover(map, into[k].StandCell);
        for (var placed = built; placed < MaxClosetsPerChunk && uncovered.Count > 0; placed++)
        {
            // The cells that would cover the most still uncovered, best first (ties in cell order); the first with a closet that fits.
            gainOrder.Clear();
            gainOf.Clear();
            for (var k = 0; k < officeCells.Count; k++)
            {
                var c = officeCells[k];
                if (!PlainCell(map, c)) continue;
                var gain = Reach(map, c, true);
                if (gain <= 0) continue;
                gainOf[c] = gain;
                gainOrder.Add(c);
            }
            if (gainOrder.Count == 0) break;
            gainOrder.Sort(MoreGain);
            FrontRoomsHideSpot closet = null;
            for (var k = 0; k < gainOrder.Count && closet == null; k++)
                foreach (var s in Steps)
                {
                    if (map.EffectiveEdge(gainOrder[k], gainOrder[k] + s) != EdgeKind.Wall) continue;
                    closet = ClosetSpot(map, gainOrder[k], s, nextId, ignore);
                    if (closet != null) break;
                }
            if (closet == null) break;
            nextId++;
            into.Add(closet);
            Cover(map, closet.StandCell);
        }
        officeCells.Clear();
        uncovered.Clear();
        gainOrder.Clear();
        gainOf.Clear();
    }

    static int MoreGain(GridCoord a, GridCoord b)
    {
        var ga = gainOf[a];
        var gb = gainOf[b];
        if (ga != gb) return gb.CompareTo(ga);
        if (a.x != b.x) return a.x.CompareTo(b.x);
        return a.y.CompareTo(b.y);
    }

    // The cells ClosetCoverCells of walking from a cell (open ways, arches and doors; never a wall or a pane), built ones only: counted
    // among the uncovered (count), or taken off them.
    static int Reach(FrontRoomsMapWorld map, GridCoord start, bool count)
    {
        walkDepth.Clear();
        walkQueue.Clear();
        walkDepth[start] = 0;
        walkQueue.Enqueue(start);
        var n = 0;
        while (walkQueue.Count > 0)
        {
            var c = walkQueue.Dequeue();
            if (uncovered.Contains(c))
            {
                if (count) n++;
                else uncovered.Remove(c);
            }
            if (walkDepth[c] >= ClosetCoverCells) continue;
            foreach (var s in Steps)
            {
                var next = c + s;
                if (walkDepth.ContainsKey(next) || !map.IsBuilt(next)) continue;
                var edge = map.EffectiveEdge(c, next);
                if (edge == EdgeKind.Wall || edge == EdgeKind.Window) continue;
                walkDepth[next] = walkDepth[c] + 1;
                walkQueue.Enqueue(next);
            }
        }
        return n;
    }

    static void Cover(FrontRoomsMapWorld map, GridCoord standCell) => Reach(map, standCell, false);

    // No door, arch or window on any of the cell's sides: a closet there never meets a doorway's swing or a window.
    static bool PlainCell(FrontRoomsMapWorld map, GridCoord c)
    {
        foreach (var s in Steps)
        {
            var edge = map.EffectiveEdge(c, c + s);
            if (edge == EdgeKind.Door || edge == EdgeKind.Arch || edge == EdgeKind.Window) return false;
        }
        return true;
    }

    // A closet against the wall on side s of cell c: its volume and its stand point clear of everything (the ignored collider aside).
    static FrontRoomsHideSpot ClosetSpot(FrontRoomsMapWorld map, GridCoord c, GridCoord s, int id, Collider ignore)
    {
        var center = map.CellCenter(c);
        var toWall = map.CellCenter(c + s) - center;
        toWall.y = 0f;
        if (toWall.sqrMagnitude < 1e-4f) return null;
        toWall.Normalize();
        var face = center + toWall * (MapGrid.CellSize * .5f - ModuleUnits.WallHalf);
        var turn = Quaternion.LookRotation(toWall, Vector3.up);
        var box = face - toWall * (ClosetDepth * .5f + .04f) + Vector3.up * (ClosetHeight * .5f + .05f);
        var half = new Vector3(ClosetWidth * .5f, ClosetHeight * .5f - .05f, ClosetDepth * .5f);
        var n = Physics.OverlapBoxNonAlloc(box, half, overlaps, turn, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (overlaps[i] != null && overlaps[i] != ignore) return null;
        var hide = face - toWall * (ClosetDepth * .55f);
        var stand = face - toWall * (ClosetDepth + ClosetStandOut);
        if (!BodyClear(stand, ModuleUnits.PlayerHeight, ignore)) return null;
        var standCell = map.CellOf(stand);
        if (standCell != c) return null;
        var front = face - toWall * ClosetDepth;
        var size = new Vector3(Mathf.Abs(toWall.x) > .5f ? ClosetDepth : ClosetWidth, ClosetHeight, Mathf.Abs(toWall.x) > .5f ? ClosetWidth : ClosetDepth);
        var closet = new FrontRoomsHideSpot(id, FrontRoomsHideKind.Closet, map.CellOf(hide), standCell, stand, hide, -toWall, ClosetEyeHeight, new Bounds(box, size),
            "office closet, to dress", true, new Pose(front, Quaternion.LookRotation(-toWall, Vector3.up)));
        return Allowed(map, closet, out _) ? closet : null;
    }

    // A body of the player's radius standing on the feet, this tall, overlaps nothing but the ignored collider.
    static bool BodyClear(Vector3 feet, float height, Collider ignore)
    {
        var r = ModuleUnits.PlayerRadius;
        var bottom = feet + Vector3.up * (r + .05f);
        var top = feet + Vector3.up * Mathf.Max(r + .05f, height - r);
        var n = Physics.OverlapCapsuleNonAlloc(bottom, top, r * .9f, overlaps, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (overlaps[i] != null && overlaps[i] != ignore) return false;
        return true;
    }

    /// <summary>
    /// Nothing in the player's controller where the end of a hide puts it at <paramref name="feet"/> on the floor, raised by
    /// <paramref name="skinWidth"/> (the controller's, 0.03): its own capsule (PlayerRadius, PlayerHeight), so anything in it would shove the body out
    /// on its first move. Measured 12-19 (clone, six map seeds): a desk's chair standing on the stand point shoved it 0.4-0.5 m; chairs
    /// 0.302 and 0.324 m from its axis, inside the skin but outside the capsule, left it where it was. <paramref name="ignore"/>: the
    /// player's own collider.
    /// </summary>
    public static bool ControllerClear(Vector3 feet, float skinWidth, Collider ignore)
    {
        var r = ModuleUnits.PlayerRadius;
        var bottom = feet + Vector3.up * (skinWidth + r);
        var top = feet + Vector3.up * (skinWidth + ModuleUnits.PlayerHeight - r);
        var n = Physics.OverlapCapsuleNonAlloc(bottom, top, r, overlaps, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (overlaps[i] != null && overlaps[i] != ignore) return false;
        return true;
    }
}

/// <summary>
/// The pull-out's lengths, in every build (12-19): the game's pull-out hook for the Relay's arms (FrontRooms3DGame.cs, 游戏视觉's)
/// reads them, with HidePullSpot and HidePullLeft, outside FRONTROOMS_RELAY_V2.
/// </summary>
public sealed partial class FrontRoomsMapHunter
{
    /// <summary>
    /// A look that found the player: it pulls them out of a closet or a storage corner for this long, still in CheckHide facing the spot,
    /// and the catch comes at the end (游戏视觉's pull-out, 12-19: the caught card waits for it).
    /// </summary>
    public const float HidePullOutClosetSeconds = 1.4f;
    /// <summary>The same from under a desk (the crawl out is longer).</summary>
    public const float HidePullOutDeskSeconds = 1.6f;
    /// <summary>The pull-out's seconds for a spot: HidePullOutDeskSeconds under a desk, else HidePullOutClosetSeconds.</summary>
    public static float HidePullOutSeconds(FrontRoomsHideSpot spot) => spot != null && spot.Kind == FrontRoomsHideKind.Desk ? HidePullOutDeskSeconds : HidePullOutClosetSeconds;
}

#if FRONTROOMS_RELAY_V2
/// <summary>
/// Hiding, the Relay's side (交互设计 · 躲藏, 2026-12-17), compiled only with FRONTROOMS_RELAY_V2:
/// - A player hidden in a spot (SetHiding, phase Hidden) is never seen and never touched (FrontRoomsMapHunter.cs passes it to the sight
///   test and to touch as it passes a sanctuary), whatever the light: the place hides them, never the dark (rule 11).
/// - What it does about an entry turns on how much it saw of the player first (Red 2026-12-19, 「照做，选 B」: how long they stood in its
///   sight before they hid). Seen going in (SeesPlayer for HideSeenSeconds of the entry): it knows the spot, a chase or its hold ends
///   there (LoseTrack), and it walks over and pulls them out. Unseen going in, but its spotting meter at HideSuspectMeter or more during
///   the entry (a chase or the lock-on count as full): it searches the HideSearchSpots spots nearest where it last saw them, the nearest
///   first (after its chase, if it was in one), then leaves. Less, a glimpse at most: it walks on.
/// - Going in and coming out make a small noise at the spot (HideNoise, the game's loudness), heard by the path hearing like any noise
///   (HearV2). Taken (Red's B): it searches the HideSearchSpots spots nearest where it thinks the noise was (its estimate), the nearest
///   first, then leaves; in a chase without sight the spot becomes the last known point, and in a door break the check waits.
/// - A check is HunterState.CheckHide (appended): it stands facing the spot for HideCheckSeconds; the player in that spot then (in,
///   going in or coming out) is found. It pulls them out, still in CheckHide facing the spot, for HidePullOutSeconds (游戏视觉's
///   animation, 12-19: a closet or a storage corner 1.4 s, a desk 1.6 s), deaf and never seeing or touching them meanwhile, and the
///   catch comes at the end (CaughtHow Sight: it looked in and saw them). Empty: a search goes on to its next spot, and after its last
///   it leaves (the give-up beat); after a seen one it searches round the spot; after a lost-chase one its full search goes on.
///   A search ends when it sees the player again in the open (what it sees leads), and it follows a spot read again (the same place).
/// - Never invulnerable: a full search after a lost chase first checks the hide spot nearest where it lost the player (open walking,
///   HideCheckRadiusCells) HideCheckShare of the time. Blind: it never reads where the player is, only where it lost them.
/// - Hiding adds no Attention (the director hears nothing of it). Its rolls use their own sequence (never the run's main one).
/// </summary>
public sealed partial class FrontRoomsMapHunter
{
    /// <summary>The look into a spot, seconds where it stands.</summary>
    public const float HideCheckSeconds = 1.4f;
    /// <summary>After a lost chase, how often the full search first checks the hide spot nearest where it lost the player (Red to decide; 0 never, 1 always).</summary>
    public const float HideCheckShare = .35f;
    /// <summary>That spot's stand cell lies within this many cells of open walking from where it lost the player.</summary>
    public const int HideCheckRadiusCells = 5;
    /// <summary>A check it means to make is dropped this long after (seconds on its own clock).</summary>
    public const float HideCheckValidSeconds = 30f;
    /// <summary>Seen going in: SeesPlayer for this long of the entry (one stray tick is no sighting).</summary>
    public const float HideSeenSeconds = .1f;
    /// <summary>
    /// Unseen going in: its spotting meter (0 to 1; a chase or the lock-on count as full) at this share or more during the entry, it
    /// searches the spots nearest where it last saw the player; less, a glimpse at most, it walks on (Red 12-19).
    /// </summary>
    public const float HideSuspectMeter = .3f;
    /// <summary>A search (unseen going in but suspected, or heard) checks this many spots, the nearest first, then it leaves (Red 12-19).</summary>
    public const int HideSearchSpots = 3;
    // A hunt that ends this close (cells, Chebyshev) to the spot's stand cell has arrived to check it.
    const int HideArriveCells = 1;

    enum HideCheckKind : byte { None, Heard, Seen, Lost, Suspect }

    readonly List<FrontRoomsHideSpot> hideSpotsV2 = new List<FrontRoomsHideSpot>();
    // The player's spot and phase (the game's), and how long it saw them during this entry.
    FrontRoomsHideSpot hideSpotV2;
    FrontRoomsHidePhase hidePhaseV2;
    float hideSeenForV2;
    // The check it means to make, or is making: the spot, why, until when, where a lost-chase search goes on, the placement it belongs to.
    FrontRoomsHideSpot hideCheckSpotV2;
    HideCheckKind hideCheckKindV2;
    float hideCheckUntilV2;
    GridCoord hideResumeV2;
    int hideRelaysV2;
    uint hideRngV2;
    // A search (Suspect, Heard): the spots still to check after the current one, the nearest first; whether the walk to the current spot
    // has begun (a hunt that ends elsewhere then passes it by); the spotting meter's peak during this entry.
    readonly List<FrontRoomsHideSpot> hidePlanV2 = new List<FrontRoomsHideSpot>();
    readonly List<HideRankV2> hideRankV2 = new List<HideRankV2>();
    bool hideWalkingV2;
    float hideMeterV2;
    // The pull-out (a look found the player): the spot, why it looked, and the StateTime of the catch.
    FrontRoomsHideSpot hidePullSpotV2;
    HideCheckKind hidePullKindV2;
    float hidePullUntilV2;

    struct HideRankV2
    {
        public FrontRoomsHideSpot spot;
        public int cells;
        public float metres;
    }

    /// <summary>The floor's hide spots (SetHideSpots).</summary>
    public IReadOnlyList<FrontRoomsHideSpot> HideSpots => hideSpotsV2;
    /// <summary>The spot the player is in, going into or coming out of (null: none).</summary>
    public FrontRoomsHideSpot HidingIn => hidePhaseV2 == FrontRoomsHidePhase.None ? null : hideSpotV2;
    public FrontRoomsHidePhase HidePhase => hidePhaseV2;
    /// <summary>
    /// The game, every frame: the player's phone is up. Its light shows them: a spot hides nothing while it is up (they are seen and
    /// touched as anywhere, through whatever the place leaves open). Red to decide (the phone while hidden).
    /// </summary>
    public bool HidePhoneUp { get; set; }
    /// <summary>
    /// The player is hidden in a spot, the phone down: never seen, never touched. So too while it pulls them out of one (HidePullSpot),
    /// whatever their phase or phone: the pull-out's catch is the only one.
    /// </summary>
    public bool PlayerHidden => (hidePhaseV2 == FrontRoomsHidePhase.Hidden && hideSpotV2 != null && !HidePhoneUp) || PullingV2;
    /// <summary>The spot it means to check or is checking (null: none).</summary>
    public FrontRoomsHideSpot HideCheckSpot => hideCheckSpotV2;
    /// <summary>Why: "heard", "seen", "lost" (after a lost chase) or "suspect" (unseen going in after it saw them); "" for none.</summary>
    public string HideCheckWhy => hideCheckKindV2 == HideCheckKind.None ? "" : hideCheckKindV2.ToString().ToLowerInvariant();
    /// <summary>This run's checks begun, catches in a spot, hide noises taken, lost-chase checks.</summary>
    public int HideChecks { get; private set; }
    public int HideCatches { get; private set; }
    public int HideNoisesTaken { get; private set; }
    public int HideLostChecks { get; private set; }
    /// <summary>What the last hiding event did, for the game's log.</summary>
    public string LastHideReport { get; private set; } = "";
    /// <summary>Tools and tests: the lost-chase share (0 to 1) in place of HideCheckShare; negative: HideCheckShare.</summary>
    public float HideCheckShareForTools { get; set; } = -1f;
    /// <summary>This run's searches begun (suspected or heard entries, Red 12-19).</summary>
    public int HideSearches { get; private set; }
    /// <summary>The search under way: the spot it means to check now, then the rest in order (empty: none). A copy.</summary>
    public List<FrontRoomsHideSpot> HideSearchPlan
    {
        get
        {
            var plan = new List<FrontRoomsHideSpot>();
            if (hideCheckSpotV2 != null && Searching(hideCheckKindV2)) plan.Add(hideCheckSpotV2);
            plan.AddRange(hidePlanV2);
            return plan;
        }
    }
    /// <summary>Tools and tests: the spotting meter as an entry reads it (0 to 1) in place of its own; negative: its own.</summary>
    public float HideEntryMeterForTools { get; set; } = -1f;
    /// <summary>Tools and tests: where it last saw the player (a suspected entry's search starts there), as if it had just seen them.</summary>
    public void DebugLastSeenForTools(Vector3 feet)
    {
        lastSeen = feet;
        lastSeenTime = clock;
    }
    /// <summary>Sound and rig: a look into a spot began (the spot, the opening).</summary>
    public event Action<FrontRoomsHideSpot> HideCheckBegan;
    /// <summary>
    /// Sound and rig: the look ended (the spot; true: the player was there, and the pull-out begins now: HidePullSpot, HidePullLeft;
    /// the catch, Caught, comes at its end).
    /// </summary>
    public event Action<FrontRoomsHideSpot, bool> HideCheckEnded;
    /// <summary>A look found the player and it is pulling them out of this spot (CheckHide, until the catch; null: none).</summary>
    public FrontRoomsHideSpot HidePullSpot => PullingV2 ? hidePullSpotV2 : null;
    /// <summary>Seconds of the pull-out left before the catch (0: none).</summary>
    public float HidePullLeft => PullingV2 ? Mathf.Max(0f, hidePullUntilV2 - StateTime) : 0f;
    // The pull-out under way: it holds CheckHide to the catch, deaf meanwhile (HearV2, FrontRoomsMapHunter.V4a.cs).
    bool PullingV2 => hidePullSpotV2 != null && State == HunterState.CheckHide && !caught;

    /// <summary>
    /// The floor's hide spots (the game, as chunks are read; null or empty: none). The player's spot and phase stay (the game sets them);
    /// a check whose spot is no longer listed is dropped.
    /// </summary>
    public void SetHideSpots(IReadOnlyList<FrontRoomsHideSpot> spots)
    {
        hideSpotsV2.Clear();
        if (spots != null)
            for (var i = 0; i < spots.Count; i++)
                if (spots[i] != null) hideSpotsV2.Add(spots[i]);
        // A spot read again (its chunk dressed out of sight) is the same place: the check and the search follow it.
        for (var i = hidePlanV2.Count - 1; i >= 0; i--)
        {
            var same = SameSpotV2(hidePlanV2[i]);
            if (same != null) hidePlanV2[i] = same;
            else hidePlanV2.RemoveAt(i);
        }
        if (hideCheckSpotV2 == null || hideSpotsV2.Contains(hideCheckSpotV2)) return;
        var now = SameSpotV2(hideCheckSpotV2);
        if (now != null)
        {
            hideCheckSpotV2 = now;
            return;
        }
        if (State == HunterState.CheckHide) return;
        if (Searching(hideCheckKindV2) && hidePlanV2.Count > 0)
        {
            var walking = hideWalkingV2;
            PendNextPlannedV2(hideCheckKindV2);
            if (walking) GoCheckV2(hideCheckSpotV2);
            return;
        }
        DropHideCheckV2("its spot is gone");
    }

    /// <summary>
    /// The game, every frame before Tick: the spot the player is in and the phase. Going in begins a fresh sighting count; the moment
    /// they are in, an entry it saw sends it to check the spot.
    /// </summary>
    public void SetHiding(FrontRoomsHideSpot spot, FrontRoomsHidePhase phase)
    {
        if (spot == null) phase = FrontRoomsHidePhase.None;
        if (phase == FrontRoomsHidePhase.None) spot = null;
        var wasPhase = hidePhaseV2;
        var wasSpot = hideSpotV2;
        hideSpotV2 = spot;
        hidePhaseV2 = phase;
        if (phase == FrontRoomsHidePhase.Entering && (wasPhase != FrontRoomsHidePhase.Entering || wasSpot != spot))
        {
            hideSeenForV2 = 0f;
            hideMeterV2 = EntryMeterV2();
        }
        if (phase == FrontRoomsHidePhase.Hidden && wasPhase == FrontRoomsHidePhase.Entering && wasSpot == spot)
        {
            // Red 12-19: how much it saw of them decides. Seen going in, it pulls them out; suspected, it searches; a glimpse, it walks on.
            var seen = hideSeenForV2 + TimeSlack >= HideSeenSeconds;
            var meter = Mathf.Max(hideMeterV2, EntryMeterV2());
            hideSeenForV2 = 0f;
            hideMeterV2 = 0f;
            // In already when its look found them going in: it is pulling them out, nothing more to decide.
            if (PullingV2) return;
            if (seen) SawHideV2(spot);
            else if (meter + 1e-4f >= HideSuspectMeter) SuspectHideV2(spot, meter);
            else if (OnMap && hideCheckSpotV2 == null)
                LastHideReport = "the player went into " + spot + " unseen, a glimpse at most (meter " + meter.ToString("0.00", CultureInfo.InvariantCulture) + "): it walks on";
        }
    }

    /// <summary>
    /// A hide spot's noise (going in or coming out), at the game's loudness, through the path hearing (HearV2). Taken, it is heard AT the
    /// spot: true, and the Relay comes to check that spot (in a chase without sight the spot becomes the last known point; in a door
    /// break the check waits for the hunt that follows it). False: not heard, or lost to a louder link.
    /// </summary>
    public bool HideNoise(FrontRoomsHideSpot spot, float loudness)
    {
        if (spot == null || world == null) return false;
        HearV2(spot.Opening, loudness);
        var heard = LastHeard;
        var taken = heard == FrontRoomsRelayHeard.Linked || heard == FrontRoomsRelayHeard.Retargeted || heard == FrontRoomsRelayHeard.Repeat
            || heard == FrontRoomsRelayHeard.RepeatHeld || heard == FrontRoomsRelayHeard.Queued;
        if (!taken)
        {
            LastHideReport = "the noise at " + spot + " not taken (" + heard + ")";
            return false;
        }
        HideNoisesTaken++;
        // A spot it saw the player go into keeps its reason: it comes for that spot already.
        if (hideCheckSpotV2 == spot && hideCheckKindV2 == HideCheckKind.Seen)
        {
            LastHideReport = "the noise at " + spot + " heard: it comes for that spot already (seen going in)";
            return true;
        }
        if (heard == FrontRoomsRelayHeard.Queued)
        {
            hidePlanV2.Clear();
            PendHideCheckV2(spot, HideCheckKind.Heard);
            LastHideReport = "the noise at " + spot + " queued in a door break: the check waits for the hunt after it";
            return true;
        }
        if (State == HunterState.Chase)
        {
            hidePlanV2.Clear();
            PendHideCheckV2(spot, HideCheckKind.Heard);
            lastSeen = spot.StandPoint;
            LastHideReport = "the noise at " + spot + " heard in a chase without sight: the spot is the last known point";
            return true;
        }
        // Red's B (12-19): it searches the spots nearest where it thinks the noise was (its estimate), the nearest first, then leaves.
        var how = "heard (" + heard + ", " + LastHeardMetres.ToString("0.0", CultureInfo.InvariantCulture) + " m of "
            + LastHeardRange.ToString("0.0", CultureInfo.InvariantCulture) + ")";
        var around = hasEstimateV2 ? estimateCellV2 : world.CellOf(spot.Opening);
        if (!PlanHideSearchV2(around, HideCheckKind.Heard))
        {
            PendHideCheckV2(spot, HideCheckKind.Heard);
            GoCheckV2(spot);
            LastHideReport = "the noise at " + spot + " " + how + ", no spot near its estimate " + around + ": it comes to check the spot";
            return true;
        }
        GoCheckV2(hideCheckSpotV2);
        LastHideReport = "the noise at " + spot + " " + how + ": it searches the " + (hidePlanV2.Count + 1) + " spots nearest its estimate " + around
            + ", from " + hideCheckSpotV2;
        return true;
    }

    // ---------- Hooks (FrontRoomsMapHunter.cs) ----------

    /// <summary>
    /// Each on-map tick, after the sight test: a pull-out it left, or a check from an older placement or too old, goes; an entry it sees
    /// is counted.
    /// </summary>
    void TickHideSightV2(float dt)
    {
        // A pull-out cut short (it left CheckHide some other way): no catch comes of it.
        if (hidePullSpotV2 != null && State != HunterState.CheckHide)
        {
            LastHideReport = "the pull-out of " + hidePullSpotV2 + " was cut short (" + State + "): no catch";
            hidePullSpotV2 = null;
        }
        if (hideCheckSpotV2 != null && State != HunterState.CheckHide)
        {
            if (Relays != hideRelaysV2) DropHideCheckV2("it was placed again");
            else if (clock > hideCheckUntilV2) DropHideCheckV2("too old");
        }
        if (hidePhaseV2 == FrontRoomsHidePhase.Entering)
        {
            if (SeesPlayer) hideSeenForV2 += dt;
            hideMeterV2 = Mathf.Max(hideMeterV2, EntryMeterV2());
        }
        // A search ends when it sees the player again in the open: what it sees now leads (its sight, its chase).
        if (SeesPlayer && !PlayerHidden && State != HunterState.CheckHide && Searching(hideCheckKindV2)) DropHideCheckV2("it sees the player again");
    }

    /// <summary>
    /// BeginSearch's first word (after A97's show stop): a hunt that ended at the spot it means to check begins the check (true); one
    /// that ended elsewhere drops that check. Then, after a lost chase, now and then: the hide spot nearest where it lost the player.
    /// </summary>
    bool HideCheckBeginsV2(GridCoord around)
    {
        var spot = hideCheckSpotV2;
        if (spot != null)
        {
            if (CellsApartV2(around, spot.StandCell) <= HideArriveCells || CellsApartV2(world.CellOf(position), spot.StandCell) <= HideArriveCells)
            {
                BeginHideCheckV2(spot);
                return true;
            }
            if (Searching(hideCheckKindV2))
            {
                // A search: its chase ended (now to its first spot), or its walk to a spot ended elsewhere (no way there: the next one).
                if (!hideWalkingV2)
                {
                    GoCheckV2(spot);
                    LastHideReport = "searches (" + HideCheckWhy + "): walks to " + spot;
                    return true;
                }
                if (hidePlanV2.Count > 0)
                {
                    PendNextPlannedV2(hideCheckKindV2);
                    GoCheckV2(hideCheckSpotV2);
                    LastHideReport = "no way to " + spot + ": on to " + hideCheckSpotV2;
                    return true;
                }
            }
            DropHideCheckV2("its hunt ended at " + around + ", not at the spot");
        }
        if (hideSpotsV2.Count == 0 || !sightSearchV2 || cautiousLookV2 || fadingV2) return false;
        var share = HideCheckShareForTools >= 0f ? Mathf.Clamp01(HideCheckShareForTools) : HideCheckShare;
        if (share <= 0f) return false;
        var pick = NearestHideSpotV2(around);
        if (pick == null) return false;
        if (share < 1f && HideRollV2() % 1000u >= (uint)Mathf.RoundToInt(share * 1000f))
        {
            LastHideReport = "lost the player at " + around + ": searches without checking " + pick;
            return false;
        }
        HideLostChecks++;
        PendHideCheckV2(pick, HideCheckKind.Lost);
        hideResumeV2 = around;
        GoCheckV2(pick);
        LastHideReport = "lost the player at " + around + ": checks " + pick + " first";
        return true;
    }

    /// <summary>
    /// The look (HunterState.CheckHide): it faces the spot; at HideCheckSeconds the player in it is found, and it pulls them out, facing
    /// the spot, to the catch HidePullOutSeconds later.
    /// </summary>
    void TickHideCheckV2()
    {
        if (hidePullSpotV2 != null)
        {
            var pull = Flat(hidePullSpotV2.HidePoint - position);
            if (pull.sqrMagnitude > 1e-4f) Heading = pull.normalized;
            if (StateTime + TimeSlack >= hidePullUntilV2) EndPullV2();
            return;
        }
        var spot = hideCheckSpotV2;
        if (spot == null)
        {
            BeginGiveUpV2(true);
            return;
        }
        var into = Flat(spot.HidePoint - position);
        if (into.sqrMagnitude > 1e-4f) Heading = into.normalized;
        if (StateTime + TimeSlack < HideCheckSeconds) return;
        EndHideCheckV2(spot);
    }

    // ---------- The check ----------

    void PendHideCheckV2(FrontRoomsHideSpot spot, HideCheckKind kind)
    {
        hideCheckSpotV2 = spot;
        hideCheckKindV2 = kind;
        hideCheckUntilV2 = clock + HideCheckValidSeconds;
        hideRelaysV2 = Relays;
        hideWalkingV2 = false;
    }

    // keepPlan: a search's next spots stay (its check ended, the search goes on).
    void DropHideCheckV2(string why, bool keepPlan = false)
    {
        if (hideCheckSpotV2 != null && why != null) LastHideReport = "dropped the check of " + hideCheckSpotV2 + ": " + why;
        hideCheckSpotV2 = null;
        hideCheckKindV2 = HideCheckKind.None;
        hideWalkingV2 = false;
        if (!keepPlan) hidePlanV2.Clear();
    }

    // It walks to the spot's stand point itself, the shut doors on its way licensed as for a heard noise (RELAY 5).
    void GoCheckV2(FrontRoomsHideSpot spot)
    {
        LicenseRouteV2(RouteCell(world.CellOf(position)), spot.StandCell);
        ListenPoint = spot.Opening;
        lastContactTime = clock;
        hideWalkingV2 = true;
        HuntToward(spot.StandCell, spot.StandPoint);
    }

    // Seen going in: a chase or its hold ends at the spot (LoseTrack) and it walks over to check it. In a door break it only knows the spot.
    void SawHideV2(FrontRoomsHideSpot spot)
    {
        if (caught || world == null || !OnMap) return;
        hidePlanV2.Clear();
        PendHideCheckV2(spot, HideCheckKind.Seen);
        lastSeen = spot.StandPoint;
        if (State == HunterState.BreakDoor)
        {
            LastHideReport = "saw the player go into " + spot + " during a door break: checks it after";
            return;
        }
        if (InChase || LockingOn) LoseTrack();
        sightSearchV2 = true;
        cautiousLookV2 = false;
        GoCheckV2(spot);
        LastHideReport = "saw the player go into " + spot + ": comes to check it";
    }

    void BeginHideCheckV2(FrontRoomsHideSpot spot)
    {
        hidePullSpotV2 = null;
        ResetSteering();
        path.Clear();
        pathIndex = 0;
        sweep.Clear();
        sweepIndex = 0;
        sweepPlanned = -1;
        lookTimer = 0f;
        HideChecks++;
        var into = Flat(spot.HidePoint - position);
        if (into.sqrMagnitude > 1e-4f) Heading = into.normalized;
        ListenPoint = spot.Opening;
        SetState(HunterState.CheckHide);
        LastHideReport = "checks " + spot + " (" + HideCheckWhy + ")";
        HideCheckBegan?.Invoke(spot);
    }

    void EndHideCheckV2(FrontRoomsHideSpot spot)
    {
        var kind = hideCheckKindV2;
        var resume = hideResumeV2;
        // In it, going in or coming out of it: the look finds them.
        var found = hidePhaseV2 != FrontRoomsHidePhase.None && hideSpotV2 == spot;
        DropHideCheckV2(null, true);
        if (found)
        {
            // 游戏视觉 (12-19): it pulls them out, still in CheckHide facing the spot; the catch comes at the end (EndPullV2).
            hidePlanV2.Clear();
            hidePullSpotV2 = spot;
            hidePullKindV2 = kind;
            hidePullUntilV2 = StateTime + HidePullOutSeconds(spot);
            LastHideReport = "found the player in " + spot + " (" + kind.ToString().ToLowerInvariant() + " check): pulls them out, "
                + HidePullOutSeconds(spot).ToString("0.0", CultureInfo.InvariantCulture) + " s";
            HideCheckEnded?.Invoke(spot, true);
            return;
        }
        HideCheckEnded?.Invoke(spot, false);
        LastHideReport = "checked " + spot + ": empty (" + kind.ToString().ToLowerInvariant() + " check)";
        if (Searching(kind) && hidePlanV2.Count > 0)
        {
            // A search: on to its next spot, the nearest of those left.
            PendNextPlannedV2(kind);
            GoCheckV2(hideCheckSpotV2);
            LastHideReport += "; on to " + hideCheckSpotV2 + " (" + hidePlanV2.Count + " more)";
            return;
        }
        hidePlanV2.Clear();
        if (kind == HideCheckKind.Lost)
        {
            // The full search goes on from where it lost the player (no second check).
            sightSearchV2 = true;
            cautiousLookV2 = false;
            BeginSearchV2(resume);
            return;
        }
        if (kind == HideCheckKind.Seen)
        {
            sightSearchV2 = true;
            cautiousLookV2 = false;
            BeginSearchV2(spot.StandCell);
            return;
        }
        // Heard or suspected, and every spot of its search empty: it leaves (the give-up beat, then a patrol from tier 3, then Withdraw).
        BeginGiveUpV2(true);
    }

    // The pull-out's end: the catch. CaughtHow Sight (it looked in and saw them), or HeardGoingIn when the check began because it
    // heard the player go in (TW10, 教程设计 12-19 §3d H3; Red 「全部按推荐」 19:1x in 教程设计's chat; 关卡设计's card line
    // LOCATED: HEARD GOING IN, FrontRoomsCaughtCause): the caught card then says why the hide failed.
    void EndPullV2()
    {
        var spot = hidePullSpotV2;
        var kind = hidePullKindV2;
        hidePullSpotV2 = null;
        HideCatches++;
        LastHideReport = "pulled the player out of " + spot + " (" + kind.ToString().ToLowerInvariant() + " check): caught";
        caught = true;
        CaughtHow = kind == HideCheckKind.Heard ? FrontRoomsCaughtHow.HeardGoingIn : FrontRoomsCaughtHow.Sight;
        Caught?.Invoke();
    }

    static bool Searching(HideCheckKind kind) => kind == HideCheckKind.Suspect || kind == HideCheckKind.Heard;

    // The spotting meter as an entry reads it: a chase or the lock-on count as full (tools may set it).
    float EntryMeterV2()
    {
        if (HideEntryMeterForTools >= 0f) return Mathf.Clamp01(HideEntryMeterForTools);
        if (!OnMap) return 0f;
        if (InChase || LockingOn) return 1f;
        return Mathf.Clamp01(spotMeterV2);
    }

    // Unseen going in, but it had seen them (the meter at HideSuspectMeter or more): it searches the spots nearest where it last saw them.
    void SuspectHideV2(FrontRoomsHideSpot spot, float meter)
    {
        if (caught || world == null || !OnMap) return;
        var m = meter.ToString("0.00", CultureInfo.InvariantCulture);
        if (hideCheckSpotV2 != null && hideCheckKindV2 != HideCheckKind.Lost)
        {
            LastHideReport = "the player went into " + spot + " unseen (meter " + m + "): it is coming already (" + HideCheckWhy + ")";
            return;
        }
        var around = world.CellOf(lastSeen);
        if (!PlanHideSearchV2(around, HideCheckKind.Suspect))
        {
            LastHideReport = "the player went into " + spot + " unseen (meter " + m + "): no spot near where it last saw them (" + around + ")";
            return;
        }
        var count = hidePlanV2.Count + 1;
        if (InChase || LockingOn)
        {
            // Its chase goes on to where it last saw them; when that ends, the search begins (HideCheckBeginsV2).
            LastHideReport = "the player went into " + spot + " unseen in its chase (meter " + m + "): then it searches the " + count + " spots nearest " + around;
            return;
        }
        GoCheckV2(hideCheckSpotV2);
        LastHideReport = "the player went into " + spot + " unseen (meter " + m + "): it searches the " + count + " spots nearest where it last saw them ("
            + around + "), from " + hideCheckSpotV2;
    }

    // A search: the HideSearchSpots spots nearest `around` (open walking, then metres), the first pended, the rest kept in order. False: none.
    bool PlanHideSearchV2(GridCoord around, HideCheckKind kind)
    {
        hidePlanV2.Clear();
        NearestHideSpotsV2(around, HideSearchSpots, hidePlanV2);
        if (hidePlanV2.Count == 0) return false;
        HideSearches++;
        PendNextPlannedV2(kind);
        return true;
    }

    void PendNextPlannedV2(HideCheckKind kind)
    {
        var next = hidePlanV2[0];
        hidePlanV2.RemoveAt(0);
        PendHideCheckV2(next, kind);
    }

    // The listed spot at the same place (a spot read again after its chunk was dressed is a new object at the same hidden feet).
    FrontRoomsHideSpot SameSpotV2(FrontRoomsHideSpot old)
    {
        if (old == null) return null;
        if (hideSpotsV2.Contains(old)) return old;
        for (var i = 0; i < hideSpotsV2.Count; i++)
            if ((hideSpotsV2[i].HidePoint - old.HidePoint).sqrMagnitude < .0025f) return hideSpotsV2[i];
        return null;
    }

    // The spots whose stand cells lie within HideCheckRadiusCells of open walking from `around`, the nearest first (cells, then metres), up to count.
    void NearestHideSpotsV2(GridCoord around, int count, List<FrontRoomsHideSpot> into)
    {
        Search(around, HideCheckRadiusCells, false);
        var from = world.CellCenter(around);
        hideRankV2.Clear();
        for (var i = 0; i < hideSpotsV2.Count; i++)
        {
            var s = hideSpotsV2[i];
            if (!depth.TryGetValue(s.StandCell, out var cells)) continue;
            hideRankV2.Add(new HideRankV2 { spot = s, cells = cells, metres = Flat(s.StandPoint - from).magnitude });
        }
        hideRankV2.Sort(NearerV2);
        for (var i = 0; i < hideRankV2.Count && into.Count < count; i++) into.Add(hideRankV2[i].spot);
        hideRankV2.Clear();
    }

    static int NearerV2(HideRankV2 a, HideRankV2 b) =>
        a.cells != b.cells ? a.cells.CompareTo(b.cells) : a.metres != b.metres ? a.metres.CompareTo(b.metres) : a.spot.Id.CompareTo(b.spot.Id);

    // The spot whose stand cell is nearest where it lost the player, in cells of open walking (no shut door), then straight metres.
    FrontRoomsHideSpot NearestHideSpotV2(GridCoord around)
    {
        Search(around, HideCheckRadiusCells, false);
        var from = world.CellCenter(around);
        FrontRoomsHideSpot best = null;
        var bestCells = int.MaxValue;
        var bestMetres = float.MaxValue;
        for (var i = 0; i < hideSpotsV2.Count; i++)
        {
            var s = hideSpotsV2[i];
            if (!depth.TryGetValue(s.StandCell, out var cells)) continue;
            var metres = Flat(s.StandPoint - from).magnitude;
            if (cells < bestCells || (cells == bestCells && metres < bestMetres))
            {
                best = s;
                bestCells = cells;
                bestMetres = metres;
            }
        }
        return best;
    }

    // Its own sequence, so a roll never moves the run's main one; seeded once from it.
    uint HideRollV2()
    {
        if (hideRngV2 == 0u) hideRngV2 = (rng ^ 0x9E3779B9u) | 1u;
        hideRngV2 ^= hideRngV2 << 13;
        hideRngV2 ^= hideRngV2 >> 17;
        hideRngV2 ^= hideRngV2 << 5;
        return hideRngV2;
    }
}
#endif

#if !FRONTROOMS_RELAY_V2
/// <summary>
/// Without FRONTROOMS_RELAY_V2 (Android, visionOS, tvOS and the consoles today) the Relay has no hiding side and never pulls anyone out:
/// the game's pull-out hook (FrontRooms3DGame.cs) reads no spot, and the rig's arms stay off (12-19).
/// </summary>
public sealed partial class FrontRoomsMapHunter
{
    /// <summary>Never a pull-out without V2.</summary>
    public FrontRoomsHideSpot HidePullSpot => null;
    /// <summary>Never a pull-out without V2.</summary>
    public float HidePullLeft => 0f;
}
#endif
