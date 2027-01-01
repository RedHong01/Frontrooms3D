using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// I3 and N5, the map's half (Red 2026-12-09, chat 墙纸箭头引导机制: "目前办公室的引路逻辑只有电脑", then "开始让对应对话推进这两个";
/// contract research/interaction/wayfinding/20_design.md section 11; placement rules research/computer_ui/20_design.md section 3.2;
/// MAP_GENERATION.md "Office terminals"). QA's second pass of the 12-06 playtest found 21 % of a lost player's frames in Office
/// rooms, where neither the Relay's wall arrows nor the lean show: the office computers are the office's guidance.
/// - Which room: one readable terminal per Office zone, in a room of the zone in the chunk that holds its site (the host chunk,
///   so a zone never gets two and no chunk is generated or built for it), the room nearest the site first. A room qualifies as
///   the Office fill dresses it (Furnish's test: intact, one height and theme, not reserved, no pool; Auto fill in an Office
///   zone) and is the zone's as Dress reads it (its first cell in the zone), with no module (an authored room keeps its own
///   props), no cell the transition kit leaves alone (the start area, X, the EXIT's approach, the station's group and strip, the
///   start stairwell's door) and no Run! room, never the room the start door opens onto or the spawn's. In it, the place on a
///   plain wall nearest the site where the desk and its reading stand fit: along each wall edge the middle, a quarter cell
///   either way, or straddling the joint with the next edge of the same straight wall, every edge behind the desk a wall as
///   built (EffectiveEdge) and as the fill reads it (ExitKind); the desk clear of every keep-clear strip by 0.1 m and of the
///   columns, the stand (1.4 x 1.15 m in front of the desk) inside the room's floor and clear of the columns, the reader's cell
///   in the room. A pure function of the seed, the chunk and its revision (OfficeTerminalSpotOf): rebuilds agree, a revisit
///   shift of the host chunk may move it inside the zone, a neighbour's shift never does. A zone whose host chunk has no such
///   room has no terminal (computer_ui P12's 90 % aim: MIT measures the share).
/// - What stands there (Dress, before the Office fill, which is handed the desk as an obstacle and the stand as kept clear): a
///   Kit_OfficeDesk against the wall, a Kit_PCDesktop on its monitor anchor with the Kit_CRTMonitor on the case (Setup A: the
///   screen's centre at 1.128 m), the keyboard and the mouse; no chair. The monitor gets FrontRoomsScreenVideo.AttachDesk and
///   游戏视觉's FrontRoomsTerminalScreen.Attach with one of the four OFFICE MEMO sets (contentKey 0-3: interoffice, terminal_1-3), as
///   the reception attaches its own. Nothing takeable lies on the desk (its collider is a solid 0.74 m box). Play only: in the
///   Editor's previews and tests the desk set stands without a terminal.
/// - The deal (computer_ui 20_design section 8.5): a zone's set is dealt the first time its terminal is live or read
///   (OfficeTerminalsTick: the ACTIVE state), without a repeat until the four are out; its first pick is a seed-keyed one, so most
///   terminals never change set; when they do, the swap is an Attach before anyone can read a memo line. Kept per floor and zone
///   for the run (OfficeTerminalsRunBegin), so a rebuilt chunk's terminal shows the same set.
/// - The reader (the hook's input, FrontRooms3DGame.OfficeTerminals.cs): the cell OfficeTerminalReaderMetres in front of the
///   terminal's READ face and the way they face the screen (TerminalReader); the phone's copy of a FLOOR PLAN page as it showed
///   (PhoneTerminalPlan).
/// The same on desktop, iPhone, iPad and WebGL. -officeTerminalsOff (Editor and desktop players) or OfficeTerminals = false is the
/// rollback: no office desk, no terminal, every Office room dressed as before.
/// </summary>
public sealed partial class FrontRoomsMapWorld
{
    /// <summary>ON on every platform; -officeTerminalsOff (Editor and desktop players) turns the office terminals off.</summary>
    public static bool OfficeTerminals = OfficeTerminalsDefault();

    static bool OfficeTerminalsDefault()
    {
#if UNITY_EDITOR || UNITY_STANDALONE
        return Array.IndexOf(Environment.GetCommandLineArgs(), "-officeTerminalsOff") < 0;
#else
        return true;
#endif
    }

    /// <summary>The desk set's kits (the Office kit's own: FrontRoomsOfficeKit's names).</summary>
    public const string OfficeTerminalDeskKit = "Kit_OfficeDesk", OfficeTerminalPcKit = "Kit_PCDesktop", OfficeTerminalMonitorKit = "Kit_CRTMonitor",
        OfficeTerminalKeyboardKit = "Kit_Keyboard", OfficeTerminalMouseKit = "Kit_Mouse";

    /// <summary>The OFFICE MEMO sets dealt to office terminals: content keys 0-3 (0 reads interoffice.json, 1-3 terminal_1-3.json).</summary>
    public const int OfficeTerminalSets = 4;

    /// <summary>The reader stands this far in front of the screen (the hook's YOU ARE HERE is that cell).</summary>
    public const float OfficeTerminalReaderMetres = .75f;

    /// <summary>The desk's back off the wall face; the stand's width (along the wall, centred on the monitor) and depth (from the
    /// desk's front); the keep-off between the desk and a keep-clear strip.</summary>
    public const float OfficeTerminalWallGap = .03f, OfficeTerminalStandWidth = 1.4f, OfficeTerminalStandDepth = 1.15f, OfficeTerminalStripGap = .1f;

    const float OfficeDeskWidthDefault = 1.524f, OfficeDeskDepthDefault = .762f, OfficeDeskTopDefault = .74f, OfficePcTopDefault = .14f;

    /// <summary>Setup A on the desk (desk-local metres from its centre): the case and the CRT 0.13 m behind the centre, so the
    /// keyboard 0.27 m in front clears the case; the mouse 0.36 m right of the keyboard.</summary>
    const float OfficeCaseZ = -.13f, OfficeKeyboardZ = .27f, OfficeMouseX = .36f;

    /// <summary>Where along a plain wall edge the desk is tried (metres from the edge's middle, the set's +X): the middle, a
    /// quarter cell either way, and straddling the joint with the next edge of the same straight wall (both edges plain).</summary>
    static readonly float[] OfficeAlong = { 0f, -.75f, .75f, -1.5f, 1.5f };

    /// <summary>
    /// Where a zone's office terminal stands, in its host chunk (chunk-local metres): the room, the reader's cell and the wall's
    /// side of it (0 E, 1 N, 2 W, 3 S: the reader faces it), the set's frame (origin on the wall face, +Z into the room), the
    /// desk's footprint and the stand. valid false: no terminal, and why.
    /// </summary>
    public struct OfficeTerminalSpot
    {
        public bool valid;
        public GridCoord zone;
        public int room;
        public GridCoord cell;
        public int dir;
        public Vector3 origin;
        public float yaw;
        public Rect desk, stand;
        public string why;
    }

    /// <summary>A placed office terminal (Play only): its screen, its zone and floor, the reader's cell and facing, its set.</summary>
    public sealed class OfficeTerminal
    {
        public FrontRoomsTerminalScreen screen;
        public GameObject root;
        public GridCoord zone;
        public int seed;
        public GridCoord cell;
        public int dir;
        public int set;
        public bool dealt;
    }

    readonly List<OfficeTerminal> officeTerminals = new List<OfficeTerminal>();

    // ---------- The last guard's memos (2026-12-17; MAP_GENERATION.md "The last guard's memos") ----------

    /// <summary>The guard's memo sets: content keys GuardSetFirst.. (terminal_30.json is B1's, terminal_35.json B6's).</summary>
    public const int GuardSetFirst = 30, GuardSetCount = 6;
    public static bool IsGuardSet(int set) => set >= GuardSetFirst && set < GuardSetFirst + GuardSetCount;

    /// <summary>
    /// This floor's guard memo set, asked at each placement (the game's: GuardSetFirst + floor - 2 on B1..B6, else -1; asked then,
    /// so a terminal placed during a floor change gets the new floor's). The first terminal placed on a floor takes it instead of
    /// its first pick, once a floor, and keeps it as the zone's deal (rebuilds show it again; the round of four never deals it).
    /// </summary>
    public Func<int> OfficeGuardSetNow;
    readonly HashSet<int> officeGuardSeeds = new HashSet<int>();

    /// <summary>A point on an office terminal's desk top in its root's frame: <paramref name="x"/> across the desk (0 its centre, the
    /// monitor's side +), <paramref name="fromFront"/> metres back from the desk's front edge.</summary>
    public static Vector3 OfficeDeskTopLocal(float x, float fromFront)
    {
        OfficeDeskSize(out _, out var deskD, out var top, out _);
        return new Vector3(x, top, OfficeTerminalWallGap + deskD - fromFront);
    }

    /// <summary>The office terminal standing for a zone of this floor (null: none built now).</summary>
    public OfficeTerminal OfficeTerminalIn(GridCoord zone)
    {
        PruneOfficeTerminals();
        var seed = Cache != null ? Cache.Generator.Seed : 0;
        foreach (var t in officeTerminals)
            if (t != null && t.zone == zone && t.seed == seed) return t;
        return null;
    }
    // The run's deal (computer_ui section 8.5): the set of each floor and zone met so far, the sets used in this round of four.
    readonly Dictionary<long, int> officeDealt = new Dictionary<long, int>();
    readonly bool[] officeUsed = new bool[OfficeTerminalSets];
    int officeDealSeed;

    /// <summary>The office terminals standing now (built chunks; Play only). Tools and tests.</summary>
    public IReadOnlyList<OfficeTerminal> OfficeTerminalsNow
    {
        get
        {
            PruneOfficeTerminals();
            return officeTerminals;
        }
    }

    /// <summary>Raised when an office terminal is placed (Play only), after its Attach: tools and the run's event log.</summary>
    public event Action<OfficeTerminal> OfficeTerminalPlaced;

    /// <summary>The office terminal of a screen, or null (the reception's and any other terminal are not).</summary>
    public OfficeTerminal OfficeTerminalOf(FrontRoomsTerminalScreen screen)
    {
        if (screen == null) return null;
        for (var i = 0; i < officeTerminals.Count; i++)
            if (officeTerminals[i].screen == screen) return officeTerminals[i];
        return null;
    }

    void PruneOfficeTerminals()
    {
        for (var i = officeTerminals.Count - 1; i >= 0; i--)
            if (officeTerminals[i].screen == null || officeTerminals[i].root == null) officeTerminals.RemoveAt(i);
    }

    // ---------- Which room, which wall (pure in the seed, the chunk and its revision) ----------

    /// <summary>
    /// The office terminal of the zone whose site lies in this chunk (its host chunk), or why it has none: not an Office zone,
    /// no room of the zone the Office fill dresses here, or no plain wall in them where the desk and its stand fit. Pure.
    /// </summary>
    public OfficeTerminalSpot OfficeTerminalSpotOf(MapChunk data)
    {
        var spot = new OfficeTerminalSpot { room = -1 };
        if (Cache == null || data == null || data.rooms == null) { spot.why = "no map"; return spot; }
        var zone = Cache.Generator.Zone(data.coord);
        spot.zone = zone.id;
        if (zone.theme != ZoneTheme.Office) { spot.why = "not an Office zone"; return spot; }
        var cs = MapGrid.CellSize;
        var o = data.Origin;
        var site = new Vector2(zone.siteX - o.x * cs, zone.siteZ - o.y * cs);
        var rooms = new List<int>();
        var near = new List<float>();
        for (var r = 0; r < data.rooms.Length; r++)
        {
            if (!OfficeTerminalRoomOk(data, r)) continue;
            var room = data.rooms[r];
            var centre = new Vector2((room.x + room.w * .5f) * cs, (room.y + room.h * .5f) * cs);
            // Nearest the site first; ties by room order (insertion keeps the earlier room first).
            var d = (centre - site).sqrMagnitude;
            var at = 0;
            while (at < near.Count && near[at] <= d) at++;
            rooms.Insert(at, r);
            near.Insert(at, d);
        }
        if (rooms.Count == 0) { spot.why = "no room of the zone that the Office fill dresses in its site's chunk"; return spot; }
        foreach (var r in rooms)
            if (OfficeTerminalWall(data, r, site, ref spot)) return spot;
        spot.why = "no plain wall with room for the desk and a clear stand in the zone's " + rooms.Count + " Office room(s)";
        return spot;
    }

    // Furnish's own test (an Office room the fill dresses), the zone's own Office room, and the places a terminal never stands.
    bool OfficeTerminalRoomOk(MapChunk data, int r)
    {
        var room = data.rooms[r];
        if (!data.RoomIntact(r) || !Cache.Generator.Uniform(data, room) || RoomInReserved(data, room) || (Cache.HasPool && PoolRoomAny(data, room))) return false;
        if (data.ModuleOf(r) != null) return false;
        var o = data.Origin;
        if (hasStartArea && room.Contains(startDoorCell.x - o.x, startDoorCell.y - o.y)) return false;
        var mid = MapGrid.ChunkCells / 2;
        if (!hasStartArea && data.coord.x == 0 && data.coord.y == 0 && room.Contains(mid, mid)) return false;
        var cs = MapGrid.CellSize;
        var roomRect = new Rect(room.x * cs, room.y * cs, room.w * cs, room.h * cs);
        // The zone's room as Dress reads it (its first cell's zone; Uniform keeps every cell Office and Standard): only this
        // zone's spot can pick it, so a room never holds two zones' terminals.
        var first = Cache.ZoneOf(data.Cell(room.x, room.y));
        if (first.id != data.coord || first.theme != ZoneTheme.Office) return false;
        for (var y = room.y; y < room.y + room.h; y++)
            for (var x = room.x; x < room.x + room.w; x++)
            {
                var cell = data.Cell(x, y);
                if (TransitionExcluded(cell) || RunRoomAt(cell) != null) return false;
            }
        // The stream rooms' own keep-clear (world rects round the start area, as Dress reads them): no desk there. A chunk's root
        // stands at its coord times the chunk size in the map's space, so this needs no built chunk.
        if (hasStartArea && startKeepClear.Count > 0)
        {
            var chunkOrigin = new Vector3(data.coord.x * MapGrid.ChunkSize, 0f, data.coord.y * MapGrid.ChunkSize);
            foreach (var w in startKeepClear)
            {
                var a = transform.InverseTransformPoint(new Vector3(w.xMin, 0f, w.yMin)) - chunkOrigin;
                var b = transform.InverseTransformPoint(new Vector3(w.xMax, 0f, w.yMax)) - chunkOrigin;
                if (Rect.MinMaxRect(Mathf.Min(a.x, b.x), Mathf.Min(a.z, b.z), Mathf.Max(a.x, b.x), Mathf.Max(a.z, b.z)).Overlaps(roomRect)) return false;
            }
        }
        return true;
    }

    // The plain wall of room r nearest the site whose desk and stand fit; fills the spot and returns true, or false.
    bool OfficeTerminalWall(MapChunk data, int r, Vector2 site, ref OfficeTerminalSpot spot)
    {
        var cs = MapGrid.CellSize;
        var room = data.rooms[r];
        var o = data.Origin;
        var clear = new List<Rect>(KeepClear(data, room));
        // The zone key on the floor keeps a metre round it clear, as Dress keeps it for the fill.
        if (data.hasKey && room.Contains(data.keyCell.x - o.x, data.keyCell.y - o.y))
        {
            var kx = data.keySpot ? data.keyX : (data.keyCell.x - o.x + .5f) * cs;
            var kz = data.keySpot ? data.keyZ : (data.keyCell.y - o.y + .5f) * cs;
            clear.Add(new Rect(kx - .5f, kz - .5f, 1f, 1f));
        }
        var columns = Columns(data, room);
        var floor = new Rect(room.x * cs + ModuleUnits.WallHalf, room.y * cs + ModuleUnits.WallHalf, room.w * cs - ModuleUnits.WallThickness, room.h * cs - ModuleUnits.WallThickness);
        OfficeDeskSize(out var deskW, out var deskD, out _, out _);
        var monitorX = OfficeMonitorX();
        // The reader's depth off the wall face: the screen's (the CRT's screen anchor over the case), then the reading distance.
        var readerZ = OfficeScreenDepth(deskD) + OfficeTerminalReaderMetres;
        var found = false;
        var bestD = float.MaxValue;
        for (var y = room.y; y < room.y + room.h; y++)
            for (var x = room.x; x < room.x + room.w; x++)
                for (var dir = 0; dir < 4; dir++)
                {
                    if (!OfficePlainWall(data, room, x, y, dir)) continue;
                    OfficeSetFrame(x, y, dir, out var middle, out var yaw);
                    var turn = Quaternion.Euler(0f, yaw, 0f);
                    var right = turn * Vector3.right;
                    var into = turn * Vector3.forward;
                    foreach (var along in OfficeAlong)
                    {
                        // Every edge the desk's back spans along the wall is a plain wall of the room.
                        if (!OfficeWallRun(data, room, x, y, dir, along - deskW * .5f, along + deskW * .5f)) continue;
                        var origin = middle + right * along;
                        var desk = OfficeSetRect(origin, yaw, -deskW * .5f, deskW * .5f, 0f, OfficeTerminalWallGap + deskD);
                        var stand = OfficeSetRect(origin, yaw, monitorX - OfficeTerminalStandWidth * .5f, monitorX + OfficeTerminalStandWidth * .5f,
                            OfficeTerminalWallGap + deskD, OfficeTerminalWallGap + deskD + OfficeTerminalStandDepth);
                        if (!Within(floor, desk) || !Within(floor, stand)) continue;
                        var padded = new Rect(desk.x - OfficeTerminalStripGap, desk.y - OfficeTerminalStripGap, desk.width + 2f * OfficeTerminalStripGap, desk.height + 2f * OfficeTerminalStripGap);
                        if (clear.Exists(c => c.Overlaps(padded)) || columns.Exists(c => c.Overlaps(desk) || c.Overlaps(stand))) continue;
                        // The reader's cell: the one OfficeTerminalReaderMetres in front of the screen (what the hook reads), in this room.
                        var reader = origin + right * monitorX + into * readerZ;
                        var rx = Mathf.FloorToInt(reader.x / cs);
                        var ry = Mathf.FloorToInt(reader.z / cs);
                        if (!room.Contains(rx, ry)) continue;
                        var d = (desk.center - site).sqrMagnitude;
                        if (found && d >= bestD - 1e-4f) continue;
                        found = true;
                        bestD = d;
                        spot.valid = true;
                        spot.room = r;
                        spot.cell = data.Cell(rx, ry);
                        spot.dir = dir;
                        spot.origin = origin;
                        spot.yaw = yaw;
                        spot.desk = desk;
                        spot.stand = stand;
                        spot.why = null;
                    }
                }
        return found;
    }

    // Side dir of the room's local cell (x, y) is on the room's edge and a plain wall: a wall as built (EffectiveEdge) and as the
    // fill reads it (ExitKind), the far cell not reserved.
    bool OfficePlainWall(MapChunk data, CellRect room, int x, int y, int dir)
    {
        if (!room.Contains(x, y)) return false;
        var nx = x + FrontRoomsWayfinding.DirX[dir & 3];
        var ny = y + FrontRoomsWayfinding.DirY[dir & 3];
        if (room.Contains(nx, ny)) return false;
        var cell = data.Cell(x, y);
        var other = data.Cell(nx, ny);
        return !IsReserved(other) && ExitKind(cell, other, Cache.Edge(cell, other)) == EdgeKind.Wall && EffectiveEdge(cell, other) == EdgeKind.Wall;
    }

    // The span [from, to] along the wall on side dir of (x, y) (metres from that edge's middle, the set's +X: the next cell
    // (dir + 1) & 3) lies on plain wall edges of the room only.
    bool OfficeWallRun(MapChunk data, CellRect room, int x, int y, int dir, float from, float to)
    {
        var cs = MapGrid.CellSize;
        var step = (dir + 1) & 3;
        for (var k = -1; k <= 1; k++)
        {
            var lo = k * cs - cs * .5f;
            var hi = k * cs + cs * .5f;
            if (Mathf.Min(to, hi) - Mathf.Max(from, lo) <= .01f) continue;
            if (!OfficePlainWall(data, room, x + FrontRoomsWayfinding.DirX[step] * k, y + FrontRoomsWayfinding.DirY[step] * k, dir)) return false;
        }
        return true;
    }

    // The screen's depth off the wall face: the desk's centre, the case's offset, the CRT on the case and its screen anchor.
    static float OfficeScreenDepth(float deskDepth)
    {
        var crt = FrontRoomsKitLibrary.GetInfo(OfficeTerminalMonitorKit);
        var anchor = crt != null && crt.TryAnchor("screen", out var a) ? a.z : .19f;
        return OfficeTerminalWallGap + deskDepth * .5f + OfficeCaseZ + .01f + anchor;
    }

    static bool Within(Rect outer, Rect inner) =>
        inner.xMin >= outer.xMin - 1e-4f && inner.yMin >= outer.yMin - 1e-4f && inner.xMax <= outer.xMax + 1e-4f && inner.yMax <= outer.yMax + 1e-4f;

    /// <summary>The set's frame on side dir of local cell (x, y): its origin on the wall face at the edge's middle (chunk-local
    /// metres) and its yaw (+Z into the room: E wall -90, N 180, W 90, S 0).</summary>
    static void OfficeSetFrame(int x, int y, int dir, out Vector3 origin, out float yaw)
    {
        var cs = MapGrid.CellSize;
        var h = ModuleUnits.WallHalf;
        switch (dir & 3)
        {
            case 0: origin = new Vector3((x + 1) * cs - h, 0f, (y + .5f) * cs); yaw = -90f; break;
            case 1: origin = new Vector3((x + .5f) * cs, 0f, (y + 1) * cs - h); yaw = 180f; break;
            case 2: origin = new Vector3(x * cs + h, 0f, (y + .5f) * cs); yaw = 90f; break;
            default: origin = new Vector3((x + .5f) * cs, 0f, y * cs + h); yaw = 0f; break;
        }
    }

    // A rect given in the set's frame (x along the wall, z into the room) as an axis-aligned chunk-local rect.
    static Rect OfficeSetRect(Vector3 origin, float yaw, float x0, float x1, float z0, float z1)
    {
        var q = Quaternion.Euler(0f, yaw, 0f);
        var a = origin + q * new Vector3(x0, 0f, z0);
        var b = origin + q * new Vector3(x1, 0f, z1);
        return Rect.MinMaxRect(Mathf.Min(a.x, b.x), Mathf.Min(a.z, b.z), Mathf.Max(a.x, b.x), Mathf.Max(a.z, b.z));
    }

    static void OfficeDeskSize(out float width, out float depth, out float top, out float pcTop)
    {
        var desk = FrontRoomsKitLibrary.GetInfo(OfficeTerminalDeskKit);
        width = desk != null && desk.Size.x > .1f ? desk.Size.x : OfficeDeskWidthDefault;
        depth = desk != null && desk.Size.z > .1f ? desk.Size.z : OfficeDeskDepthDefault;
        top = OfficeDeskTopDefault;
        if (desk != null && desk.TrySupport("top", out var centre, out _)) top = centre.y;
        pcTop = OfficePcTopDefault;
        var pc = FrontRoomsKitLibrary.GetInfo(OfficeTerminalPcKit);
        if (pc != null && pc.TrySupport("top", out var pcCentre, out _)) pcTop = pcCentre.y;
    }

    // The monitor's place across the desk: the desk kit's own monitor anchor (0.2 m right of its centre).
    static float OfficeMonitorX()
    {
        var desk = FrontRoomsKitLibrary.GetInfo(OfficeTerminalDeskKit);
        return desk != null && desk.TryAnchor("monitor", out var at) ? at.x : .2f;
    }

    // ---------- The desk set (Dress, before the Office fill) ----------

    /// <summary>
    /// Dress's call for an Office room: when it is this chunk's zone terminal's room, the desk set is placed and its desk goes to
    /// the fill's obstacles, its stand to the kept-clear strips. False with nothing placed.
    /// </summary>
    bool DressOfficeTerminal(BuiltChunk chunk, MapChunk data, int r, List<Rect> clear, List<Rect> obstacles)
    {
        if (!OfficeTerminals || chunk == null || chunk.root == null) return false;
        var spot = OfficeTerminalSpotOf(data);
        if (!spot.valid || spot.room != r) return false;
        PlaceOfficeTerminal(chunk, spot);
        obstacles.Add(spot.desk);
        clear.Add(spot.stand);
        return true;
    }

    void PlaceOfficeTerminal(BuiltChunk chunk, in OfficeTerminalSpot spot)
    {
        var root = new GameObject("office terminal").transform;
        root.SetParent(chunk.root.transform, false);
        root.localPosition = spot.origin;
        root.localRotation = Quaternion.Euler(0f, spot.yaw, 0f);
        OfficeDeskSize(out _, out var deskD, out var top, out var pcTop);
        var deskZ = OfficeTerminalWallGap + deskD * .5f;
        var mx = OfficeMonitorX();
        // Setup A (computer_ui 20_design section 2.2): the PC case on the desk's monitor anchor, the CRT on its top (screen centre
        // 1.128 m); the case and the CRT stand OfficeCaseZ behind the desk's centre so the keyboard clears the case's front.
        FrontRoomsKitLibrary.Spawn(OfficeTerminalDeskKit, root, new Vector3(0f, 0f, deskZ), 0f, null, true, OfficeTerminalDeskKit, false, true);
        var onCase = FrontRoomsKitLibrary.Has(OfficeTerminalPcKit);
        var monitorY = top;
        if (onCase)
        {
            FrontRoomsKitLibrary.Spawn(OfficeTerminalPcKit, root, new Vector3(mx, top, deskZ + OfficeCaseZ), 0f, null, true, OfficeTerminalPcKit, false, true);
            monitorY += pcTop;
        }
        var monitor = FrontRoomsKitLibrary.Spawn(OfficeTerminalMonitorKit, root, new Vector3(mx, monitorY, deskZ + OfficeCaseZ + .01f), 0f, null, true, "Office terminal", false);
        FrontRoomsKitLibrary.Spawn(OfficeTerminalKeyboardKit, root, new Vector3(mx, top, deskZ + OfficeKeyboardZ), 0f, null, false, OfficeTerminalKeyboardKit, false, true);
        FrontRoomsKitLibrary.Spawn(OfficeTerminalMouseKit, root, new Vector3(mx + OfficeMouseX, top, deskZ + OfficeKeyboardZ), 0f, null, false, OfficeTerminalMouseKit, false, true);
        // The terminal is a play object (its screen surface, picture pool and READ target come up in Awake / Start).
        if (!Application.isPlaying || monitor == null || FrontRoomsScreenVideo.AttachDesk(monitor) == null) return;
        var seed = Cache.Generator.Seed;
        var key = OfficeDealKey(seed, spot.zone);
        var dealt = officeDealt.TryGetValue(key, out var set);
        var guard = !dealt && OfficeGuardSetNow != null ? OfficeGuardSetNow() : -1;
        if (guard >= 0 && !officeGuardSeeds.Contains(seed))
        {
            // The last guard's memo for this floor (2026-12-17): the floor's first terminal placed, dealt for good.
            set = guard;
            officeDealt[key] = set;
            officeGuardSeeds.Add(seed);
            dealt = true;
        }
        else if (!dealt) set = OfficeFirstPick(seed, spot.zone);
        var screen = FrontRoomsTerminalScreen.Attach(monitor, set);
        if (screen == null) return;
        var entry = new OfficeTerminal { screen = screen, root = root.gameObject, zone = spot.zone, seed = seed, cell = spot.cell, dir = spot.dir, set = set, dealt = dealt };
        PruneOfficeTerminals();
        officeTerminals.Add(entry);
        try { OfficeTerminalPlaced?.Invoke(entry); } catch (Exception e) { Debug.LogException(e); }
    }

    // ---------- The deal (computer_ui 20_design section 8.5) ----------

    /// <summary>The run's start (the game): every floor's deal forgotten, a new round of the four sets.</summary>
    public void OfficeTerminalsRunBegin(int runSeed)
    {
        officeDealt.Clear();
        officeGuardSeeds.Clear();
        for (var i = 0; i < officeUsed.Length; i++) officeUsed[i] = false;
        officeDealSeed = runSeed;
        for (var i = 0; i < officeTerminals.Count; i++) if (officeTerminals[i] != null) officeTerminals[i].dealt = false;
    }

    static long OfficeDealKey(int seed, GridCoord zone) => ((long)seed << 32) ^ ((long)(zone.x & 0xFFFF) << 16) ^ (long)(zone.y & 0xFFFF);

    // A zone's first pick, keyed by the floor's seed and the run's (the floor seed alone would repeat floor 1's picks every run).
    int OfficeFirstPick(int seed, GridCoord zone) =>
        Mathf.Clamp((int)(MapHash.Unit(MapHash.Hash(seed, zone.x, zone.y, 4231, officeDealSeed)) * OfficeTerminalSets), 0, OfficeTerminalSets - 1);

    // The round's next set from a pick: the pick unless this round dealt it, else the next one it has not (a new round once all
    // four are out).
    int OfficeRoundSet(int pick)
    {
        var all = true;
        for (var k = 0; k < OfficeTerminalSets; k++) all &= officeUsed[k];
        if (all) for (var k = 0; k < OfficeTerminalSets; k++) officeUsed[k] = false;
        var set = pick;
        for (var step = 0; step < OfficeTerminalSets && officeUsed[set]; step++) set = (set + 1) % OfficeTerminalSets;
        return set;
    }

    /// <summary>Raised when a terminal's zone gets its set at the terminal's first ACTIVE (or read) frame: the terminal (its set
    /// now) and its first pick. Tools and the run's log.</summary>
    public event Action<OfficeTerminal, int> OfficeTerminalDealt;

    /// <summary>
    /// Each frame of a map run (the game): a terminal live (ACTIVE) or read for the first time gets its zone's set: the one the
    /// zone already has this run, else its first pick unless this round dealt it, else the next set the round has not dealt (a
    /// new round once all four are out). A set other than the one shown is attached now; under an open close-up (read before it
    /// was ever live) the set shown is the zone's, so nothing read is ever swapped.
    /// </summary>
    public void OfficeTerminalsTick()
    {
        for (var i = officeTerminals.Count - 1; i >= 0; i--)
        {
            var t = officeTerminals[i];
            if (t == null || t.screen == null || t.root == null) { officeTerminals.RemoveAt(i); continue; }
            if (t.dealt || !(t.screen.Live || t.screen.Reading)) continue;
            var key = OfficeDealKey(t.seed, t.zone);
            var pick = OfficeFirstPick(t.seed, t.zone);
            if (!officeDealt.TryGetValue(key, out var set))
            {
                set = t.screen.Reading ? t.screen.ContentKey : OfficeRoundSet(pick);
                if (set >= 0 && set < OfficeTerminalSets) officeUsed[set] = true;
                officeDealt[key] = set;
            }
            t.dealt = true;
            if (t.screen.ContentKey != set && !t.screen.Reading)
                t.screen = FrontRoomsTerminalScreen.Attach(t.screen.gameObject, set) ?? t.screen;
            t.set = t.screen.ContentKey;
            try { OfficeTerminalDealt?.Invoke(t, pick); } catch (Exception e) { Debug.LogException(e); }
        }
    }

    // ---------- The reader (the hook's input) and the phone's copy ----------

    /// <summary>
    /// The reader of a terminal: the map cell OfficeTerminalReaderMetres in front of its READ face (the screen), and the way the
    /// reader faces the screen in map terms (0 E, 1 N, 2 W, 3 S). An office terminal without its READ target yet reads its spot.
    /// False with neither.
    /// </summary>
    public bool TerminalReader(FrontRoomsTerminalScreen terminal, out GridCoord cell, out int facing)
    {
        cell = default;
        facing = 0;
        if (terminal == null || Cache == null) return false;
        var target = terminal.ReadTarget;
        if (target == null)
        {
            var office = OfficeTerminalOf(terminal);
            if (office == null) return false;
            cell = office.cell;
            facing = office.dir;
            return true;
        }
        var face = target.Face;
        var normal = face.rotation * Vector3.forward;
        cell = CellOf(face.position + normal * OfficeTerminalReaderMetres);
        var toScreen = transform.InverseTransformDirection(-normal);
        facing = Mathf.Abs(toScreen.x) >= Mathf.Abs(toScreen.z) ? (toScreen.x >= 0f ? 0 : 2) : (toScreen.z >= 0f ? 1 : 3);
        return true;
    }

    /// <summary>
    /// A FLOOR PLAN page as it showed (FrontRoomsTerminalPlan's snapshot, 13 x 8 cells round the reader) for the phone's records
    /// (20_design section 11 item 3): the cells the page shows with their edges as drawn (a cell's room is the cell itself: the
    /// page draws walls, not rooms), the route as far as the page draws it (it runs on when it leaves the page short of the goal),
    /// YOU ARE HERE at the reader, the EXIT where the page shows it, the station when the route leads there (as the lost sheet's).
    /// </summary>
    public FrontRoomsPhoneLink.Plan PhoneTerminalPlan(int floor, FrontRoomsTerminalPlan page, string id)
    {
        if (page == null) return null;
        var cells = new List<FrontRoomsPhoneLink.Cell>(FrontRoomsTerminalPlan.PageCols * FrontRoomsTerminalPlan.PageRows);
        for (var j = 0; j < FrontRoomsTerminalPlan.PageRows; j++)
            for (var i = 0; i < FrontRoomsTerminalPlan.PageCols; i++)
            {
                var c = page.MapCell(i, j);
                if (!page.Shown(c)) continue;
                cells.Add(new FrontRoomsPhoneLink.Cell { cell = c, room = c, east = page.Side(c, 0), north = page.Side(c, 1), west = page.Side(c, 2), south = page.Side(c, 3) });
            }
        var route = new List<GridCoord>(16);
        var count = page.route != null ? Mathf.Clamp(page.routeCount, 0, page.route.Length) : 0;
        for (var k = 0; k < count; k++)
        {
            var c = page.route[k];
            if (!page.PageCell(c, out _, out _)) break;
            if (k > 0 && Mathf.Abs(c.x - page.route[k - 1].x) + Mathf.Abs(c.y - page.route[k - 1].y) != 1) break;
            route.Add(c);
            if (page.goal != FrontRoomsTerminalPlan.GoalKind.None && c == page.goalCell) break;
        }
        var exitShown = hasExitArea && page.PageCell(ExitCell, out _, out _);
        return new FrontRoomsPhoneLink.Plan
        {
            floor = floor,
            kind = FrontRoomsPhoneLink.PlanKind.Terminal,
            cells = cells.ToArray(),
            route = route.ToArray(),
            routeContinues = route.Count > 0 && page.goal != FrontRoomsTerminalPlan.GoalKind.None && route[route.Count - 1] != page.goalCell,
            exits = exitShown ? new[] { ExitCell } : new GridCoord[0],
            stairs = new GridCoord[0],
            youAreHere = page.here,
            hasYouAreHere = true,
            stationShown = FloorHasStation && ExitLocked && page.goal == FrontRoomsTerminalPlan.GoalKind.Station,
            id = id,
            source = "an office terminal's FLOOR PLAN (" + id + ")",
        };
    }
}
