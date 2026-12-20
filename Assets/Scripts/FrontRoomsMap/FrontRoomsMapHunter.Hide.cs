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
    /// <summary>
    /// A desk's front (the plane of Kit_OfficeDesk's front edge, the knee's mouth): this many metres out of HidePoint along Out (12-19,
    /// the clip review: the crawl's duck point, FrontRoomsHideSpots.DuckEye, stands in front of it; 0.3555 m with the knee's middle as
    /// the hidden feet, 0.271 m with D-B's). 0 for other spots.
    /// </summary>
    public readonly float FrontOut;
    /// <summary>
    /// F7 (D4 i), 12-19: a desk read undressed (its chunk in the camera's view) with something drawn that is not the desk's own in its
    /// knee (a bin, a carton, a chair pushed in: render-only things no clearance test sees), named for the logs; null when clear. It
    /// is a spot all the same (a chunk's desks are the same spots in view and out of it), but HIDE is not offered there
    /// (FrontRooms3DGame.HideSpotOffered) until the chunk is read again, dressed, out of sight. r6's D4 option i, Red's call (not made
    /// yet): every hunk tagged "F7 (D4 i)" goes together if Red picks otherwise.
    /// </summary>
    public string KneeHeld { get; internal set; }

    public FrontRoomsHideSpot(int id, FrontRoomsHideKind kind, GridCoord cell, GridCoord standCell, Vector3 standPoint, Vector3 hidePoint, Vector3 outward, float eyeHeight, Bounds aimBox, string source)
        : this(id, kind, cell, standCell, standPoint, hidePoint, outward, eyeHeight, aimBox, source, false, Pose.identity)
    {
    }

    public FrontRoomsHideSpot(int id, FrontRoomsHideKind kind, GridCoord cell, GridCoord standCell, Vector3 standPoint, Vector3 hidePoint, Vector3 outward, float eyeHeight, Bounds aimBox, string source,
        bool planned, Pose doorway, FrontRoomsHideCloset closet = null, bool lesson = false, float frontOut = 0f)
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
        FrontOut = frontOut;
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
///   F7 (D4 i), 12-19: read undressed, a desk's colliders are opened all the same (FrontRoomsHideDress.OpenColliders: the kit's box
///   swapped for its parts, colliders only, nothing drawn moves), and a desk whose knee holds something drawn that is not its own is
///   marked (FrontRoomsHideSpot.KneeHeld): still a spot, not offered until its dressed read.
/// - Lesson closets (MarkLesson; 12-18, floor 1's reception, 教程设计 S3): a closet built anywhere and marked is a spot while it
///   stands, read at once (it needs no dressing); the station takes it; it counts toward no chunk's closets.
/// - Never in a stairwell, the start area, the station, a Run! room or a Run! room's armed area (Allowed; the game asks again when it
///   offers HIDE, as Run! rooms are planned when their zones are first met).
/// - The crawl's eye path (12-19, the clip review; Red 「确保任何情况下都不能穿模」): a desk's stand point is the first try whose body
///   AND eye path (EyePathClear: the standing eye, down to DuckEye in front of the desk, under to the hidden eye) are clear, among the
///   tries that keep the spot as the body test alone would (the same desks are spots whatever stands in front of them, so a chunk
///   read in view and read dressed give the same desks); none: the body test's stand point, kept, and the game offers no HIDE there
///   until a walk-in end is clear (FrontRooms3DGame.HideEntryFeet).
/// </summary>
public static class FrontRoomsHideSpots
{
    public const string DeskKit = "Kit_OfficeDesk";
    /// <summary>The camera over the hidden feet: under a desk's apron (0.665 m), and crouched in a closet (between two of its louvres' blades) or a storage corner.</summary>
    public const float DeskEyeHeight = .5f, ClosetEyeHeight = FrontRoomsHideCloset.HideEye, CornerEyeHeight = .95f;
    // Kit_OfficeDesk's knee space, kit-local: the middle across and the front edge, where the stand tries start (the hidden feet:
    // FrontRoomsHideDress.OfficeDeskHideEye since D-B, 12-19).
    const float DeskKneeX = .2f, DeskFrontZ = .381f;
    /// <summary>The nearest a stand point comes to a desk's front (m), the least of DeskStandOut: the dressing keeps chairs off it.</summary>
    public const float DeskStandOutMin = .6f;
    // Where the stand point may go out from the desk's front and across it, tried in order (a chair may stand in the first).
    static readonly float[] DeskStandOut = { .75f, 1f, DeskStandOutMin, 1.25f };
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
    /// F7 (D4 i), 12-19: with dress false the desks' colliders are opened all the same (colliders only: nothing drawn moves).
    /// TW9 (D2, Red 12-19 19:1x 「全部按推荐」): with dress false and <paramref name="unseen"/> given, the closets are planned too, and those
    /// whose box it says nobody sees now are built, so the floor a player arrives on has closets behind them from the first read; the
    /// ones in sight are left out (planned again by the dressed read): none is seen to appear.
    /// </summary>
    public static int Read(FrontRoomsMapWorld map, GridCoord chunk, GameObject root, List<FrontRoomsHideSpot> into, ref int nextId, Collider ignore = null,
        bool dress = true, Func<Bounds, bool> unseen = null)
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
            // F7 (D4 i), 12-19: read in view, the kit's one box in the knee is swapped for the desk's parts all the same (colliders only,
            // nothing drawn moves: 12-18's rule holds), so the crawl's eye path and the hide camera meet the desk's real parts.
            else
            {
                FrontRoomsHideDress.OpenColliders(t.gameObject);
                Physics.SyncTransforms();
            }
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
        // In the camera's view no closet is built where it would be seen to appear: the game reads the chunk again out of sight.
        if (!dress && unseen == null) return into.Count - before;
        var planned = into.Count;
        PlanClosets(map, chunk, into, before, closetsHere, ref nextId, ignore);
        for (var i = planned; i < into.Count; i++)
        {
            var plan = into[i];
            if (!dress && !unseen(plan.AimBox))
            {
                into.RemoveAt(i--);
                continue;
            }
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
        // 12-19, the clip review (Red 「确保任何情况下都不能穿模」): the crawl's eye path (EyePathClear) from the stand point chosen so
        // far may meet a chair; then the first try whose body AND eye path are clear takes it, among those that keep the spot as this
        // one is (built, joined, allowed: a desk is a spot or not whatever stands in front of it, so a chunk read in view and read
        // dressed give the same desks, RunHideBatch's check 0). None: this stand point, and the game offers no HIDE until a walk-in
        // end is clear (FrontRooms3DGame.HideEntryFeet). FrontOut: the desk's front out of the hidden feet, for DuckEye.
        var frontOut = Vector3.Dot(front - hide, outward);
        var spot = new FrontRoomsHideSpot(nextId, FrontRoomsHideKind.Desk, cell, standCell, stand, hide, outward, eye, DeskBox(desk),
            clear ? DeskKit : DeskKit + ", stand blocked", false, Pose.identity, frontOut: frontOut);
        var settled = !clear || EyePathClear(spot, StandEye(stand), ignore) || !Allowed(map, spot, out _);
        for (var o = 0; o < DeskStandOut.Length && !settled; o++)
        for (var a = 0; a < DeskStandAcross.Length && !settled; a++)
        {
            var p = front + outward * DeskStandOut[o] + across * DeskStandAcross[a];
            var pCell = map.CellOf(p);
            if (p == stand || !map.IsBuilt(pCell) || !Joined(map, cell, pCell) || !BodyClear(p, ModuleUnits.PlayerHeight, ignore)) continue;
            var tried = new FrontRoomsHideSpot(nextId, FrontRoomsHideKind.Desk, cell, pCell, p, hide, outward, eye, spot.AimBox, DeskKit, false, Pose.identity,
                frontOut: frontOut);
            if (!Allowed(map, tried, out _) || !EyePathClear(tried, StandEye(p), ignore)) continue;
            spot = tried;
            settled = true;
        }
        nextId++;
        // F7 (D4 i), 12-19: read undressed, something drawn in the knee that is not the desk's own marks the spot (not offered).
        if (!FrontRoomsHideDress.KneeOf(desk).HasValue) spot.KneeHeld = KneeHeldBy(desk, knee);
        return spot;
    }

    // The standing eye over a stand point: the feet raised by the player's skin (0.03, FrontRooms3DGame.cs:1134; HideStandFeet),
    // then PlayerEye (the rig's eye; its StanceDrop is the window climb's duck only, 0 whenever HIDE is offered).
    static Vector3 StandEye(Vector3 stand) => stand + Vector3.up * (StandSkin + ModuleUnits.PlayerEye);

    const float StandSkin = .03f;

    // F7 (D4 i), 12-19: the first renderer that is not the desk's own and meets its knee (desk-local, from 3 cm over the floor, so the
    // floor's own never counts), named; null when none. The desk's station is searched (its parent's renderers, as DeskKnee does):
    // the bin a station puts in the knee half the time (Kit_TrashBin, render-only), a carton, a chair pushed in.
    static readonly List<Renderer> kneeRenderers = new List<Renderer>();

    static string KneeHeldBy(Transform desk, Bounds knee)
    {
        var station = desk.parent;
        if (station == null) return null;
        var test = new Bounds(knee.center + Vector3.up * .015f, knee.size - Vector3.up * .03f);
        string held = null;
        kneeRenderers.Clear();
        station.GetComponentsInChildren(false, kneeRenderers);
        for (var i = 0; i < kneeRenderers.Count && held == null; i++)
        {
            var r = kneeRenderers[i];
            if (r == null || !r.enabled || r.transform.IsChildOf(desk)) continue;
            // A caster chair is pushed aside on the way in (FrontRooms3DGame.HideChairPlan; Red 12-19 19:38): it holds no knee.
            if (r.GetComponentInParent<FrontRoomsCasterChair>() != null) continue;
            if (Meets(r.bounds, desk, test)) held = r.name;
        }
        kneeRenderers.Clear();
        return held;
    }

    // F7 (D4 i): a world box meets a box in a frame's own space (separating axes: the world's three and the frame's three; boxes apart
    // only along an edge pair count as meeting, the safe side).
    static bool Meets(Bounds world, Transform frame, Bounds local)
    {
        var centre = frame.TransformPoint(local.center);
        var ax = frame.TransformVector(new Vector3(local.extents.x, 0f, 0f));
        var ay = frame.TransformVector(new Vector3(0f, local.extents.y, 0f));
        var az = frame.TransformVector(new Vector3(0f, 0f, local.extents.z));
        var d = world.center - centre;
        var e = world.extents;
        for (var i = 0; i < 6; i++)
        {
            var n = i == 0 ? Vector3.right : i == 1 ? Vector3.up : i == 2 ? Vector3.forward : (i == 3 ? ax : i == 4 ? ay : az).normalized;
            var reach = Mathf.Abs(Vector3.Dot(ax, n)) + Mathf.Abs(Vector3.Dot(ay, n)) + Mathf.Abs(Vector3.Dot(az, n))
                + Mathf.Abs(n.x) * e.x + Mathf.Abs(n.y) * e.y + Mathf.Abs(n.z) * e.z;
            if (Mathf.Abs(Vector3.Dot(d, n)) > reach) return false;
        }
        return true;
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
            return new FrontRoomsHideSpot(nextId++, FrontRoomsHideKind.Closet, cell, map.CellOf(stand), stand, hide, toMiddle, CornerEyeHeight, box, "storage room corner");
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

    /// <summary>
    /// Where the Relay may stand to look into a spot and pull someone out of it (12-19, the clip review's F9; Red 「确保任何情况下都不能
    /// 穿模」, and 「全部按推荐」 21:04 for the hands that come to the opening): (out of the spot's front, to the side), metres, the first
    /// that its body fits. Measured on its new arms (游戏视觉's FK on the pose file and the LOD0 skin, W/structures_assets/relay_clip/fk/
    /// anchor_grid.txt, anchor_grid_closet.txt; both ceiling heights): from each of these both gloves reach HidePullTargetFor with no
    /// part of it in the desk, the door or the frame and no glove within 0.30 m of the hidden eye. Nearer than 1.00 m, or square in
    /// front of a closet, an arm stands 1-5 cm in the desk's top or the open door. A desk's: to either side of the hidden eye's line. A
    /// closet's: off the middle of its way in (ClosetOpening), away from the door's hinge, out from the planned front. The wardrobe's, in
    /// the order of the same study on it as it is built, the body's own arm guard with it (I/clip/land_hide_ha/work/anchors_ha.txt): from
    /// 0.60 m off both hands make the whole reach (0.91 of it at least), 4.5 cm clear of the open door, and the door it yanks open swings
    /// clear of its hood and gloves whichever way it faces (5 cm at least; from 1.00 m out, which takes 0.75 m off, 3 cm).
    /// </summary>
    static readonly Vector2[] DeskAnchors =
    {
        new Vector2(1f, 0f), new Vector2(1f, .2f), new Vector2(1f, -.2f), new Vector2(1.15f, 0f), new Vector2(1f, .4f), new Vector2(1f, -.4f),
        new Vector2(1.15f, .2f), new Vector2(1.15f, -.2f), new Vector2(1f, .6f), new Vector2(1f, -.6f), new Vector2(1.15f, .4f), new Vector2(1.15f, -.4f),
        new Vector2(1.15f, .6f), new Vector2(1.15f, -.6f), new Vector2(1.3f, 0f), new Vector2(1.3f, .2f), new Vector2(1.3f, -.2f), new Vector2(1.3f, .4f),
        new Vector2(1.3f, -.4f), new Vector2(1.3f, .6f), new Vector2(1.3f, -.6f),
    };
    static readonly Vector2[] ClosetAnchors =
    {
        new Vector2(1.3f, .6f), new Vector2(1.3f, .75f), new Vector2(1.15f, .75f), new Vector2(1.15f, .6f), new Vector2(1.45f, .6f), new Vector2(1.3f, .9f),
        new Vector2(1.15f, .9f), new Vector2(1f, .9f), new Vector2(1f, .75f),
    };
    // The wardrobe's last ones, where those and their finer steps all have something solid in them: nothing meets anything here either, but
    // the hand on the hinge's side stops short of the opening (0.86 to 0.47 of the reach in a 2.4 m room). Nearer in on that side the door
    // it yanks meets its gloves there: in no list.
    static readonly Vector2[] ClosetShort = { new Vector2(1.45f, .45f), new Vector2(1.3f, .45f), new Vector2(1.45f, .3f), new Vector2(1.3f, .3f) };
    // The same ground in finer steps, nearest the first place first, for a spot where none of the places above is free (a panel and a
    // neighbour's desk to either side: the probe, 12-20, its boot 3 cm in the panel at one desk of 51).
    // A closet's from 1.15 m out and 0.60 m off on: all of that ground is clean, and 7 cm to either side of it (RelayToMiddle) nothing meets
    // anything either.
    static readonly Vector2[] DeskFine = FineSteps(1f, -.6f, .6f, .1f, new Vector2(1f, 0f)), ClosetFine = FineSteps(1.15f, .6f, .9f, .05f, new Vector2(1.3f, .6f));
    static Vector2[] FineSteps(float nearest, float from, float to, float step, Vector2 first)
    {
        var at = new List<Vector2>();
        for (var o = nearest; o < nearest + .31f; o += .075f)
            for (var a = from; a < to + .01f; a += step) at.Add(new Vector2(o, a));
        at.Sort((a, b) => (a - first).sqrMagnitude.CompareTo((b - first).sqrMagnitude));
        return at.ToArray();
    }
    // Its body as its walk tests it (FrontRoomsMapHunter: Radius, ProbeBottom, ProbeTop), and the way its hands go in, to either side of
    // its line to the opening.
    const float RelayProbeBottom = .4f, RelayProbeTop = 1.95f, RelayHandsWay = .40f;
    // What it takes standing there (12-19 23:2x: fk/footprint.py, its skin in the 2.4 m and the 2.9 m pose; the thinner walk's body let a
    // shin stand in a divider panel): boots and shins, trunk and hanging arms, the hood and hands ahead of it, behind it its last
    // stride in, and its knees, which stand out 0.82 m in the squat of the look and the pull (the probe's panel at one desk, 12-20;
    // review_0020/scratch/desk/knees.py). Each a box in its own frame (x across, y up from the floor, z along its facing): centre, half
    // size; and what a solid thing in it counts (RelayInTheWay).
    static readonly Vector3[] RelayStandAt = { new Vector3(0f, .35f, -.03f), new Vector3(0f, 1.26f, -.02f), new Vector3(0f, 1.48f, .64f), new Vector3(0f, .35f, -.80f), new Vector3(0f, .63f, .08f) };
    static readonly Vector3[] RelayStandHalf = { new Vector3(.64f, .28f, .53f), new Vector3(.67f, .64f, .40f), new Vector3(.50f, .44f, .28f), new Vector3(.50f, .28f, .25f), new Vector3(.82f, .34f, .38f) };
    static readonly int[] RelayStandCounts = { 10, 10, 10, 1, 10 };
    const float RelayDeskFar = 1.2f;
    // Its stance this much narrower still has its boots and shins clear (their boxes are the widest of both rooms' poses).
    const float RelayNarrow = .88f;

    /// <summary>
    /// Where the Relay stands to look into <paramref name="s"/> and pull someone out of it: of DeskAnchors (a desk) or ClosetAnchors (a
    /// built closet) on built floor in the stand point's cell, or joined to it, that its walk's body fits, the one where the least is in
    /// its stance (RelayInTheWay; the first of equals); where each has something solid in it, of the same ground in finer steps, then with
    /// a slightly narrower stance, then (a closet) of ClosetShort. A storage corner's is its stand point. None: the stand point, as
    /// before. With no <paramref name="map"/> the first, untested.
    /// <paramref name="ignore"/>: a collider to pass by (the player's). Public for the clip probe and the tests.
    /// </summary>
    public static Vector3 RelayAnchor(FrontRoomsHideSpot s, FrontRoomsMapWorld map = null, Collider ignore = null)
    {
        Vector3 front, side;
        Vector2[] tries, fine;
        if (s.Kind == FrontRoomsHideKind.Desk)
        {
            front = s.HidePoint + s.Out * s.FrontOut;
            side = Vector3.Cross(Vector3.up, s.Out);
            tries = DeskAnchors;
            fine = DeskFine;
        }
        else if (s.Closet != null)
        {
            ClosetOpening(s, out front, out side);
            tries = ClosetAnchors;
            fine = ClosetFine;
        }
        else return s.StandPoint;
        front.y = s.StandPoint.y;
        if (map == null) return front + s.Out * tries[0].x + side * tries[0].y;
        var best = s.StandPoint;
        var least = RelayTry(s, map, ignore, front, side, tries, 1f, int.MaxValue, ref best);
        if (least >= 10) least = RelayTry(s, map, ignore, front, side, fine, 1f, least, ref best);
        if (least >= 10 && (least = RelayTry(s, map, ignore, front, side, fine, RelayNarrow, least, ref best)) < 10) best += RelayToMiddle(s, best, ignore);
        if (least >= 10 && s.Closet != null) RelayTry(s, map, ignore, front, side, ClosetShort, 1f, least, ref best);
        return best;
    }

    // In a gap hardly wider than its stance: from this place to the gap's middle (m, flat, at most 7 cm), by the room the narrower stance has to
    // either side.
    static Vector3 RelayToMiddle(FrontRoomsHideSpot s, Vector3 p, Collider ignore)
    {
        var f = s.HidePoint - p;
        f.y = 0f;
        if (f.sqrMagnitude < 1e-6f) return Vector3.zero;
        var turn = Quaternion.LookRotation(f, Vector3.up);
        var across = turn * Vector3.right;
        return across * (.5f * (RelayRoom(s, p, turn, across, ignore) - RelayRoom(s, p, turn, -across, ignore)));
    }

    // How far its boots, shins, knees, trunk and arms could go that way before something solid (up to 0.14 m; a chair rolls off).
    static float RelayRoom(FrontRoomsHideSpot s, Vector3 p, Quaternion turn, Vector3 way, Collider ignore)
    {
        var room = .14f;
        for (var k = 0; k < RelayStandAt.Length; k++)
        {
            if (k == 2 || k == 3) continue;   // the hood and the last stride have room
            var half = RelayStandHalf[k];
            half.x *= RelayNarrow;
            var n = Physics.BoxCastNonAlloc(p + turn * RelayStandAt[k], half, way, eyeHits, turn, room, ~0, QueryTriggerInteraction.Ignore);
            for (var i = 0; i < n; i++)
            {
                var c = eyeHits[i].collider;
                if (c == null || c == ignore || c is CharacterController || s.Closet != null && c.transform.IsChildOf(s.Closet.transform)) continue;
                if (c.GetComponentInParent<FrontRoomsCasterChair>() != null) continue;
                room = Mathf.Min(room, eyeHits[i].distance);
            }
        }
        return room;
    }

    // The place of these with the least in its stance, when that is less than least; returns the least.
    static int RelayTry(FrontRoomsHideSpot s, FrontRoomsMapWorld map, Collider ignore, Vector3 front, Vector3 side, Vector2[] tries, float stance, int least, ref Vector3 best)
    {
        var r = ModuleUnits.RelayRadius;
        for (var i = 0; i < tries.Length && least > 0; i++)
        {
            var p = front + s.Out * tries[i].x + side * tries[i].y;
            var cell = map.CellOf(p);
            if (!map.IsBuilt(cell) || !Joined(map, s.StandCell, cell)) continue;
            var n = Physics.OverlapCapsuleNonAlloc(p + Vector3.up * (RelayProbeBottom + r), p + Vector3.up * (RelayProbeTop - r), r, overlaps, ~0, QueryTriggerInteraction.Ignore);
            if (InItsWay(n, s, ignore, out _) > 0) continue;
            // from further out under a desk its hands stop well short of the opening (the film, 12-20): only where nearer has more in the way
            var way = RelayInTheWay(s, p, front, ignore, stance) + (s.Kind == FrontRoomsHideKind.Desk && tries[i].x > RelayDeskFar ? 2 : 0);
            if (way >= least) continue;
            least = way;
            best = p;
        }
        return least;
    }

    // What stands in its stance there (RelayStandAt), facing the hidden feet: 10 for each wall, panel or piece of furniture a box meets (1
    // in its last stride's), as much for a task chair with no room to roll away from it, 3 for one that has (its legs push it on the way
    // in) and for one before the opening (its boot shoves it).
    static int RelayInTheWay(FrontRoomsHideSpot s, Vector3 p, Vector3 front, Collider ignore, float stance = 1f)
    {
        var f = s.HidePoint - p;
        f.y = 0f;
        var turn = f.sqrMagnitude > 1e-6f ? Quaternion.LookRotation(f, Vector3.up) : Quaternion.LookRotation(-s.Out, Vector3.up);
        var way = FrontRoomsCasterChair.Blocking(p, front, RelayHandsWay) != null ? 3 : 0;
        for (var k = 0; k < RelayStandAt.Length; k++)
        {
            var half = RelayStandHalf[k];
            half.x *= stance;
            var n = Physics.OverlapBoxNonAlloc(p + turn * RelayStandAt[k], half, overlaps, turn, ~0, QueryTriggerInteraction.Ignore);
            way += RelayStandCounts[k] * InItsWay(n, s, ignore, out var chairs);
            if (chairs > 0 && RelayStandCounts[k] > 1) way += ChairsInItsWay(n, p);
        }
        return way;
    }

    // The task chairs among the first n of overlaps, as they count beside its place p.
    static int ChairsInItsWay(int n, Vector3 p)
    {
        var way = 0;
        for (var k = 0; k < n; k++)
        {
            var chair = overlaps[k] != null ? overlaps[k].GetComponentInParent<FrontRoomsCasterChair>() : null;
            if (chair == null) continue;
            var off = chair.transform.position - p;
            off.y = 0f;
            way += off.sqrMagnitude > 1e-4f && chair.FreeDistance(off, .6f) >= .55f ? 3 : 10;
        }
        return way;
    }

    // How many of the first n of overlaps stand in its way, the task chairs counted apart; the player and the spot's own closet are none
    // (nor the floor: the boxes begin 7 cm over it).
    static int InItsWay(int n, FrontRoomsHideSpot s, Collider ignore, out int chairs)
    {
        chairs = 0;
        var solid = 0;
        for (var k = 0; k < n; k++)
        {
            var c = overlaps[k];
            if (c == null || c == ignore || c is CharacterController || s.Closet != null && c.transform.IsChildOf(s.Closet.transform)) continue;
            if (c.GetComponentInParent<FrontRoomsCasterChair>() != null) chairs++;
            else solid++;
        }
        return solid;
    }

    /// <summary>
    /// A built closet's way in, for what stands or reaches in front of it: its middle on the floor (FrontRoomsHideCloset.OpeningWorld: the
    /// moving door's half of the wardrobe), brought out from the door plane to the planned front (Doorway's: 0.075 m before the wardrobe's
    /// doors), and the flat way along the front away from the door's hinge. A closet that tells none (not built yet): the doorway's middle.
    /// </summary>
    public static void ClosetOpening(FrontRoomsHideSpot s, out Vector3 middle, out Vector3 awayFromHinge)
    {
        middle = s.Doorway.position;
        var right = s.Doorway.rotation * Vector3.right;
        var hinge = s.Closet != null && s.Closet.Hinge != null ? s.Closet.Hinge.localPosition.x : -1f;
        awayFromHinge = hinge <= 0f ? right : -right;
        if (s.Closet == null || !s.Closet.OpeningWorld(out var centre, out _, out _, out _, out _)) return;
        middle = centre + s.Out * Vector3.Dot(s.Doorway.position - centre, s.Out);
        awayFromHinge = Vector3.Dot(centre - s.Closet.Hinge.position, right) >= 0f ? right : -right;
    }

    /// <summary>
    /// The crawl's duck point under a desk (12-19, the clip review): DeskDuckOut in front of the desk's front, DeskDuckEye over the
    /// floor. From each of the 12 stand tries the path then passes the desk's parts at 0.1338 m or more (the apron, from the 0.75 m try
    /// 0.4 m across; the brace 0.159, the top 0.174; with D-B's feet 0.137 / 0.261 / 0.177), and within 0.097 m of the front it is at
    /// most 0.545 m up (0.568 clears the apron's underside 0.6655 by the 32:9 reach 0.0916 + 5 mm): r6 Appendix A, the T row "desk path".
    /// </summary>
    public const float DeskDuckOut = .15f, DeskDuckEye = .55f;
    /// <summary>
    /// How near nothing may come to the eye's path into a spot (EyePathClear): the near plane's corners reach 0.0916 m from the eye at
    /// 32:9 with the hide's near clip (FrontRooms3DGame.HideClosetNearClip 0.03), and a little more.
    /// </summary>
    public const float EyePathRadius = .1f;
    static readonly RaycastHit[] eyeHits = new RaycastHit[16];

    /// <summary>
    /// Where the eye ducks on its way under a desk (12-19, the clip review; Red 「确保任何情况下都不能穿模」): in front of the desk's
    /// front (FrontRoomsHideSpot.FrontOut) by DeskDuckOut, at the hidden eye's place across, DeskDuckEye over the floor. Going in, the
    /// eye drops there from the standing eye, then slides under to the hidden eye (FrontRooms3DGame.HideEyeAt); the way out runs it
    /// back. Taken from the spot itself, so it follows the hidden feet wherever the desk's read puts them (the knee's middle, 0.3555 m
    /// inside the front; D-B's, 0.271 m). Public for the clip probe and the tests.
    /// </summary>
    public static Vector3 DuckEye(FrontRoomsHideSpot s) => s.HidePoint + s.Out * (s.FrontOut + DeskDuckOut) + Vector3.up * DeskDuckEye;

    /// <summary>
    /// Nothing within EyePathRadius of the eye's path into <paramref name="s"/> from the standing eye <paramref name="standEye"/>, the
    /// path FrontRooms3DGame.HideEyeAt draws (a desk: down to DuckEye, then under to the hidden eye; another kind: the straight line;
    /// this package asks it for desks only). An overlap at the start first (a sweep that starts inside something does not see it),
    /// then a sphere swept along each leg; every layer, triggers ignored. Passed by: <paramref name="ignore"/> (the player's own
    /// collider) and a Kit_OfficeDesk's own box with the hidden eye inside it (the kit's one box: an undressed desk's, or the one
    /// OpenColliders destroys only at the frame's end in Play). Colliders only: the desk's render-only cross brace is cleared by the
    /// path itself (0.159 m from the nearest stand try; 0.261 m with D-B's feet).
    /// </summary>
    public static bool EyePathClear(FrontRoomsHideSpot s, Vector3 standEye, Collider ignore)
    {
        if (s == null) return false;
        var hideEye = s.HidePoint + Vector3.up * s.EyeHeight;
        var n = Physics.OverlapSphereNonAlloc(standEye, EyePathRadius, overlaps, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (!EyePathPasses(overlaps[i], ignore, hideEye)) return false;
        if (s.Kind != FrontRoomsHideKind.Desk) return EyeLegClear(standEye, hideEye, ignore, hideEye);
        var duck = DuckEye(s);
        return EyeLegClear(standEye, duck, ignore, hideEye) && EyeLegClear(duck, hideEye, ignore, hideEye);
    }

    static bool EyeLegClear(Vector3 from, Vector3 to, Collider ignore, Vector3 hideEye)
    {
        var leg = to - from;
        var length = leg.magnitude;
        if (length < 1e-4f) return true;
        var n = Physics.SphereCastNonAlloc(from, EyePathRadius, leg / length, eyeHits, length, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (!EyePathPasses(eyeHits[i].collider, ignore, hideEye)) return false;
        return true;
    }

    // The player's own collider, or a Kit_OfficeDesk's own box with the hidden eye inside it (that desk's, never a neighbour's).
    static bool EyePathPasses(Collider c, Collider ignore, Vector3 hideEye)
    {
        if (c == null || c == ignore) return true;
        var box = c as BoxCollider;
        if (box == null || c.name != DeskKit) return false;
        var local = box.transform.InverseTransformPoint(hideEye) - box.center;
        var half = box.size * .5f;
        return Mathf.Abs(local.x) <= half.x && Mathf.Abs(local.y) <= half.y && Mathf.Abs(local.z) <= half.z;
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
    /// <summary>A hide spot this near (m, flat, to its stand point) is within reach (TW9, OfferedHideSpotNear).</summary>
    public const float HideNearMetres = 6f;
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
    // The walk to the current spot began again once, when it ended short of its place there (F8, 12-19); the place it walks to (chosen as
    // the walk begins: the chairs it pushes on the way in must not change it).
    bool hideWalkedTwiceV2;
    Vector3 hidePlaceV2;
    // A look begins this near its place in front of the spot (m, flat), or where the second walk ends.
    const float HideAnchorSlack = .3f;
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

    /// <summary>
    /// The hide spots HIDE is offered at within <paramref name="reach"/> m (flat, to the stand point) of <paramref name="feet"/> on this
    /// floor, the nearest first, into a caller's array; returns how many (TW9: 关卡设计's guarantee asks on its tick, so a first meeting on
    /// a floor can wait until the player has somewhere to hide). Left out: the spot it is checking or pulling someone out of, one a Run!
    /// room took since (FrontRoomsHideSpots.Allowed), and a desk whose way in is blocked (FrontRooms3DGame.HideSpotOffered: a few
    /// overlap tests, only for the ones that near). No allocation.
    /// </summary>
    public int OfferedHideSpotsNear(Vector3 feet, float reach, FrontRoomsHideSpot[] into)
    {
        if (into == null || into.Length == 0 || world == null) return 0;
        var skin = playerCollider is CharacterController body ? body.skinWidth : .03f;
        var count = 0;
        var past = -1f;
        var pastId = -1;
        while (count < into.Length)
        {
            FrontRoomsHideSpot best = null;
            var least = reach * reach;
            for (var i = 0; i < hideSpotsV2.Count; i++)
            {
                var s = hideSpotsV2[i];
                if (Mathf.Abs(s.StandPoint.y - feet.y) > 1.5f) continue;
                var d = Flat(s.StandPoint - feet).sqrMagnitude;
                if (d > least || d < past || d == past && s.Id <= pastId || best != null && d == least && s.Id > best.Id) continue;
                best = s;
                least = d;
            }
            if (best == null) break;
            past = least;
            pastId = best.Id;
            if (best == hideCheckSpotV2 || best == hidePullSpotV2 || best.Planned || !FrontRoomsHideSpots.Allowed(world, best, out _)
                || !FrontRooms3DGame.HideSpotOffered(best, skin, playerCollider, world, out _)) continue;
            into[count++] = best;
        }
        return count;
    }

    readonly FrontRoomsHideSpot[] hideNearOneV2 = new FrontRoomsHideSpot[1];

    /// <summary>The nearest such spot (OfferedHideSpotsNear), within HideNearMetres unless told otherwise.</summary>
    public bool OfferedHideSpotNear(Vector3 feet, out FrontRoomsHideSpot spot, float reach = HideNearMetres)
    {
        hideNearOneV2[0] = null;
        var any = OfferedHideSpotsNear(feet, reach, hideNearOneV2) > 0;
        spot = hideNearOneV2[0];
        return any;
    }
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
                // F8 (12-19): the look begins at its own place in front of the spot (a hunt could end a cell off, and the look and the
                // pull-out then reached in from there); it walks on once, then looks from where it got to.
                var place = hideWalkingV2 ? hidePlaceV2 : FrontRoomsHideSpots.RelayAnchor(spot, world, playerCollider);
                if (!hideWalkedTwiceV2 && Flat(place - position).sqrMagnitude > HideAnchorSlack * HideAnchorSlack)
                {
                    hideWalkedTwiceV2 = true;
                    GoCheckV2(spot);
                    LastHideReport = "walks up to " + spot;
                    return true;
                }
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
        hideWalkedTwiceV2 = false;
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

    // It walks to its own place in front of the spot (FrontRoomsHideSpots.RelayAnchor, 12-19: where its arms reach in without meeting
    // the desk, the door or the frame), the shut doors on its way licensed as for a heard noise (RELAY 5).
    void GoCheckV2(FrontRoomsHideSpot spot)
    {
        var at = hidePlaceV2 = FrontRoomsHideSpots.RelayAnchor(spot, world, playerCollider);
        var cell = world.CellOf(at);
        LicenseRouteV2(RouteCell(world.CellOf(position)), cell);
        ListenPoint = spot.Opening;
        lastContactTime = clock;
        hideWalkingV2 = true;
        HuntToward(cell, at);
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
    /// <summary>No spot is offered without V2 (FrontRooms3DGame.HideAim).</summary>
    public int OfferedHideSpotsNear(Vector3 feet, float reach, FrontRoomsHideSpot[] into) => 0;
    /// <summary>No spot is offered without V2.</summary>
    public bool OfferedHideSpotNear(Vector3 feet, out FrontRoomsHideSpot spot, float reach = HideNearMetres)
    {
        spot = null;
        return false;
    }
    /// <summary>Never a look into a spot without V2: callers (声音设计's FrontRoomsHideSound, 20:05) still subscribe; nothing fires
    /// (12-19 20:4x: without these, builds without FRONTROOMS_RELAY_V2 failed with CS1061).</summary>
    public event Action<FrontRoomsHideSpot> HideCheckBegan { add { } remove { } }
    /// <summary>Never a look into a spot without V2.</summary>
    public event Action<FrontRoomsHideSpot, bool> HideCheckEnded { add { } remove { } }
}
#endif
