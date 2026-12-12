using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The player phone on the map (关卡设计, 2026-12-03; system_design/player_phone.md, CONTRACT sec. 4; research/outlets/10_spec.md
/// sec. 10; MAP_GENERATION.md "The player phone on the map"). The map's world pieces for the phone, all inert until
/// FrontRoomsPhoneLink.Present:
/// - the phone's USE targets: the receptacle aimed at (E  ·  CHARGE PHONE, only while the phone can dock), the phone in its cradle
///   (E  ·  TAKE PHONE) and the charging set (E  ·  TAKE CHARGER). They answer through the map's Describe, Kind and Use like any
///   target (one proxy collider the game aims, never enabled, never in physics), so the desktop's E, a pad's A, the touch USE
///   button and the key HUD work as for a key. Kind TakeKey: the USE look, "Take" on touch. While the phone is raised nothing
///   is offered (the game clears its aim).
/// - the charging set (A75): 游戏视觉's found set (PhoneSetKit) lies on the desk or counter of a floor station (below LEVEL 0),
///   placed only while the player has none (PhoneSetWanted); taking it removes it and gives the phone its charger. One per run
///   (once taken, later stations are built without it).
///   The launch's first take is shown before it goes (PhoneSetPresenter: 游戏视觉's reading close-up of the set and its card,
///   教程设计's beat 3.3); the game files the card when it is read (PhoneSetCardRead).
/// - outlets as docks: FrontRoomsPhoneDocks (the planner's receptacles and the module props registered in PlaceProp).
/// - rooms at room level for the phone's map (PhoneSpaceAt), and the plans as read (PhoneStationPlan, PhoneLandingPlan,
///   PhoneSheetPlan). Nothing here reads the Relay (rule 11).
/// </summary>
public sealed partial class FrontRoomsMapWorld
{
    /// <summary>The phone's world target under the look (PhoneTargetOnRay).</summary>
    public enum PhoneTarget { None, Outlet, DockedPhone, Set, Refused }

    public const string PhoneDockPrompt = "E  ·  CHARGE PHONE";
    public const string PhoneGrabPrompt = "E  ·  TAKE PHONE";
    public const string PhoneSetPrompt = "E  ·  TAKE CHARGER";
    /// <summary>PH6, while FrontRoomsPhoneLink.NoChargerRefusal (on since 系统设计's ruling, 12-04).</summary>
    public const string PhoneNoChargerPrompt = "NO CHARGER";

    /// <summary>
    /// The charging set as found (A75): 游戏视觉's model (FrontRoomsPhoneCharger.SetModel: the empty cradle, the transformer, the
    /// lead coiled; research/player_phone/20_design.md D7), one prop entry of its own in each floor station's module
    /// (Station_Desk_3x3: the back of the desk, beside the radio charger; Station_Waiting_3x2: the counter's high top, at its
    /// south end). Floor 1's reception has none; the radio chargers are props everywhere.
    /// </summary>
    public static string PhoneSetKit = "Kit_PhoneChargeSet";

    /// <summary>USE on a phone target, after the map made its call (Dock, Grab, GiveCharger; Refused makes none): what and where.</summary>
    public event Action<PhoneTarget, Vector3, Vector3> PhoneTargetUsed;

    /// <summary>
    /// Who shows the charging set at its take (教程设计's beat 3.3, research/tutorial/40_phone_teaching.md: the hand-off close-up,
    /// the grammar of the first key's EXAMINE hold, DECISIONS #18): 游戏视觉's shot, a reading close-up of the set and its card
    /// (transcript paper_charger_card), the world paused. Called at the take, after GiveCharger and PhoneTargetUsed, with the set's
    /// object and what to call once that close-up has shut (call it once, also when the shot is cut short; the card is filed then).
    /// The object is moved under the map before the call (it goes with the map if the run ends, never with the station's room).
    /// True: the shot takes it over (shows it, then destroys it). False (no model or no shot in this build) or no presenter: the
    /// plain take, the set goes at once and the card is filed at the take. Offered only until a presenter has taken one in this
    /// launch: later takes (after a lost run) are plain, as later keys skip the EXAMINE hold. Set and cleared by whoever builds
    /// the shot, as the game does KeyPresenter.
    /// </summary>
    public Func<Transform, Action, bool> PhoneSetPresenter { get; set; }

    /// <summary>
    /// The set's card is read: true when its close-up shut (a presented take), false at a plain take. The game files the card then
    /// (Documents G1, its note in Notes, noteUse dock: research/narrative/97_player_phone.md sec. 5). Once a take.
    /// </summary>
    public event Action<bool> PhoneSetCardRead;

    // A presenter has shown the set in this launch (only the first take is presented).
    static bool phoneSetPresented;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void PhoneStaticsReset() => phoneSetPresented = false;

    BoxCollider phoneProxy;
    PhoneTarget phoneAim;
    Vector3 phoneAimPoint, phoneAimNormal;
    GameObject phoneSet;
    Vector3 phoneSetPoint;

    /// <summary>The charging set lying on this floor's station (null when none, or taken).</summary>
    public GameObject PhoneSetObject => phoneSet;
    /// <summary>The target PhoneTargetOnRay found last (None when none).</summary>
    public PhoneTarget PhoneAim => phoneAim;
    public Vector3 PhoneAimPoint => phoneAimPoint;

    /// <summary>The collider the game aims for a phone target (never enabled).</summary>
    public bool IsPhoneTarget(Collider c) => c != null && phoneProxy != null && c == phoneProxy;

    BoxCollider PhoneProxy()
    {
        if (phoneProxy != null) return phoneProxy;
        var go = new GameObject("Phone target");
        go.transform.SetParent(transform, false);
        phoneProxy = go.AddComponent<BoxCollider>();
        phoneProxy.size = new Vector3(.1f, .1f, .1f);
        phoneProxy.isTrigger = true;
        phoneProxy.enabled = false;
        return phoneProxy;
    }

    /// <summary>
    /// The phone's world target on the look ray, or null: the docked phone (while docked, nothing else), else the charging set
    /// (while the player has none), else the receptacle aimed at (while the phone can dock; or, with NoChargerRefusal, while the
    /// player has no set: Refused). The game asks only when nothing else holds the aim and the phone is lowered.
    /// </summary>
    public Collider PhoneTargetOnRay(Ray ray, float reach, Transform self)
    {
        phoneAim = PhoneTarget.None;
        if (!FrontRoomsPhoneLink.Present || FrontRoomsPhoneLink.Raised) return null;
        var eye = ray.origin;
        var dir = ray.direction.sqrMagnitude > 1e-8f ? ray.direction.normalized : Vector3.forward;
        if (FrontRoomsPhoneLink.Docked)
        {
            var p = FrontRoomsPhoneLink.DockPoint;
            var n = FrontRoomsPhoneLink.DockNormal;
            if (FrontRoomsPhoneDocks.Better(eye, dir, reach, p, n, FrontRoomsPhoneLink.DockRayOff, out _) && FrontRoomsPhoneDocks.Clear(eye, p + n * .03f, self))
                Aim(PhoneTarget.DockedPhone, p, n);
        }
        else if (!FrontRoomsPhoneLink.HasCharger)
        {
            if (phoneSet != null && FrontRoomsPhoneDocks.Better(eye, dir, reach, phoneSetPoint, Vector3.zero, FrontRoomsPhoneLink.DockRayOff, out _)
                && FrontRoomsPhoneDocks.Clear(eye, phoneSetPoint, self))
                Aim(PhoneTarget.Set, phoneSetPoint, Vector3.up);
            else if (FrontRoomsPhoneLink.NoChargerRefusal && FrontRoomsPhoneDocks.Find(ray, reach, self, out var p, out var n))
                Aim(PhoneTarget.Refused, p, n);
        }
        else if (FrontRoomsPhoneLink.CanDock && FrontRoomsPhoneDocks.Find(ray, reach, self, out var p, out var n))
            Aim(PhoneTarget.Outlet, p, n);
        if (phoneAim == PhoneTarget.None) return null;
        var proxy = PhoneProxy();
        proxy.transform.position = phoneAimPoint;
        return proxy;
    }

    void Aim(PhoneTarget target, Vector3 point, Vector3 normal)
    {
        phoneAim = target;
        phoneAimPoint = point;
        phoneAimNormal = normal;
    }

    string PhoneDescribe()
    {
        switch (phoneAim)
        {
            case PhoneTarget.Outlet: return PhoneDockPrompt;
            case PhoneTarget.DockedPhone: return PhoneGrabPrompt;
            case PhoneTarget.Set: return PhoneSetPrompt;
            case PhoneTarget.Refused: return PhoneNoChargerPrompt;
            default: return null;
        }
    }

    // A refusal draws the dot and its words alone (no padlock: no key opens it).
    AimKind PhoneKind() => phoneAim == PhoneTarget.None || phoneAim == PhoneTarget.Refused ? AimKind.None : AimKind.TakeKey;

    UseResult PhoneUse()
    {
        var phone = FrontRoomsPhoneLink.Present ? FrontRoomsPhoneLink.Phone : null;
        var target = phoneAim;
        if (phone == null || target == PhoneTarget.None) return UseResult.None;
        GameObject taken = null;
        switch (target)
        {
            case PhoneTarget.Outlet:
                if (!phone.CanDock) return UseResult.None;
                phone.Dock(phoneAimPoint, phoneAimNormal);
                break;
            case PhoneTarget.DockedPhone:
                if (!phone.Docked) return UseResult.None;
                phone.Grab();
                break;
            case PhoneTarget.Set:
                if (phone.HasCharger || phoneSet == null) return UseResult.None;
                taken = phoneSet;
                phoneSet = null;
                phone.GiveCharger();
                break;
        }
        phoneAim = PhoneTarget.None;
        PhoneTargetUsed?.Invoke(target, phoneAimPoint, phoneAimNormal);
        if (taken != null) PhoneTakeSet(taken);
        return UseResult.None;
    }

    // The set's take after GiveCharger: shown by the presenter (the launch's first take) or gone at once; the card is read either way.
    void PhoneTakeSet(GameObject set)
    {
        var read = false;
        Action closed = () =>
        {
            if (read || this == null) return;
            read = true;
            PhoneSetCardRead?.Invoke(true);
        };
        if (!phoneSetPresented && PhoneSetPresenter != null)
        {
            // Under the map before the shot sees it (a close-up keeps the parent it finds): it never goes with the station's room.
            set.transform.SetParent(transform, true);
            if (PhoneSetPresenter(set.transform, closed))
            {
                phoneSetPresented = true;
                return;
            }
        }
        if (set != null) Destroy(set);
        if (read) return;
        read = true;
        PhoneSetCardRead?.Invoke(false);
    }

    /// <summary>A module prop just spawned (PlaceProp): a receptacle docks (FrontRoomsPhoneDocks).</summary>
    void PhoneDockProp(string kit, GameObject spawned)
    {
        if (spawned != null && FrontRoomsPhoneDocks.KindOfKit(kit, out var kind)) FrontRoomsPhoneDocks.Register(spawned.transform, kind);
    }

    /// <summary>
    /// Whether the station places a prop of <paramref name="kit"/> (FrontRoomsStationSet, before PlaceProp): every prop but the
    /// set; the set (PhoneSetKit) only on a floor station (<paramref name="floorStation"/>, below LEVEL 0) while the player has
    /// none (FrontRoomsPhoneLink.HasCharger; false with no phone in the build, where the set lies as a prop), one per station.
    /// Floors are built as the player goes down (ChangeFloor), and a moved station is built again (ForgetStation clears the
    /// set), so a set taken keeps every later station free of it.
    /// </summary>
    internal bool PhoneSetWanted(string kit, bool floorStation) =>
        kit != PhoneSetKit || (floorStation && !FrontRoomsPhoneLink.HasCharger && phoneSet == null);

    /// <summary>
    /// A station prop just spawned (FrontRoomsStationSet): on a floor station (<paramref name="floorStation"/>, below LEVEL 0)
    /// the set's entry (PhoneSetKit) is the charging set (A75).
    /// </summary>
    internal void PhoneSetProp(string kit, GameObject spawned, bool floorStation)
    {
        if (spawned == null || !floorStation || phoneSet != null || kit != PhoneSetKit) return;
        phoneSet = spawned;
        var found = false;
        var b = new Bounds();
        foreach (var r in spawned.GetComponentsInChildren<Renderer>(true))
        {
            if (r.bounds.size.sqrMagnitude < 1e-8f) continue;
            if (!found) b = r.bounds;
            else b.Encapsulate(r.bounds);
            found = true;
        }
        phoneSetPoint = found ? b.center : spawned.transform.position + Vector3.up * .06f;
    }

    // ---------- Rooms at room level (the phone's map; MAP_GENERATION.md "The player phone on the map") ----------

    /// <summary>
    /// The rooms' names, signed by 叙事设计 (research/narrative/97_player_phone.md sec. 3.1, 12-03): the station SECURITY DESK (the
    /// plans' word), the exit stairwell STAIR A (printed under EXIT; the stair key's fob), the stairwell a later floor began in
    /// LANDING (the plans name only the exit stair, so STAIR A or STAIRWELL there would point at a way down that is not there).
    /// English here: the phone draws them through the language tables (交互设计; 设置菜单 adds the rows).
    /// </summary>
    public const string PhoneStationName = "SECURITY DESK", PhoneStairName = "STAIR A", PhoneLandingName = "LANDING",
        PhoneOfficeName = "OFFICE", PhoneRoomName = "ROOM", PhonePoolName = "POOL", PhoneCorridorName = "CORRIDOR", PhoneHallName = "HALL";

    readonly Queue<GridCoord> phoneQueue = new Queue<GridCoord>(64);
    readonly HashSet<GridCoord> phoneSeen = new HashSet<GridCoord>();

    /// <summary>
    /// The space <paramref name="cell"/> lies in, as the phone names rooms: the station (one room, SECURITY DESK), a stairwell (the
    /// exit's, STAIR A, or on later floors the one the floor began in, LANDING), a carved room (the topmost of its chunk's room rects; OFFICE, ROOM or POOL by
    /// its zone), else the open run of hall cells around it within its chunk, joined by open edges and arches, never through a
    /// door (CORRIDOR in an Office zone, else HALL). <paramref name="cells"/> gets the space's cells (cleared first);
    /// <paramref name="id"/> is its south-west-most cell (the lowest row, then the lowest column); <paramref name="stamp"/>
    /// changes when its layout may have changed (the chunk's revision; -1 for the station and stairwells). False where the
    /// phone shows no room: floor 1's start strip, a cell whose chunk was never generated.
    /// </summary>
    public bool PhoneSpaceAt(GridCoord cell, List<GridCoord> cells, out GridCoord id, out string name, out int stamp)
    {
        cells.Clear();
        id = cell;
        name = null;
        stamp = -1;
        if (Cache == null) return false;
        if (InStation(cell))
        {
            var s = station.station;
            for (var y = s.y; y < s.y + s.h; y++)
                for (var x = s.x; x < s.x + s.w; x++)
                    if (InStation(new GridCoord(x, y))) cells.Add(new GridCoord(x, y));
            name = PhoneStationName;
        }
        else if (InStairwell(cell))
        {
            if (InExitArea(cell))
            {
                var r = ExitRect;
                for (var y = r.yMin; y < r.yMax; y++)
                    for (var x = r.xMin; x < r.xMax; x++) cells.Add(new GridCoord(x, y));
                name = PhoneStairName;
            }
            else
            {
                for (var y = startArea.yMin; y < startArea.yMax; y++)
                    for (var x = startArea.xMin; x < startArea.xMax; x++) cells.Add(new GridCoord(x, y));
                name = PhoneLandingName;
            }
        }
        else if (InStartArea(cell)) return false;
        else
        {
            var chunkCoord = MapGrid.ChunkOf(cell);
            if (!Cache.TryGetGenerated(chunkCoord, out var chunk) || chunk == null) return false;
            stamp = chunk.revision;
            var origin = chunk.Origin;
            var theme = ZoneOf(cell).theme;
            var pool = theme == ZoneTheme.PoolClub || theme == ZoneTheme.PoolLevel || theme == ZoneTheme.PoolDark;
            var room = TopRoom(chunk, cell.x - origin.x, cell.y - origin.y);
            if (room >= 0)
            {
                var rect = chunk.rooms[room];
                for (var y = rect.y; y < rect.y + rect.h; y++)
                    for (var x = rect.x; x < rect.x + rect.w; x++)
                    {
                        var c = new GridCoord(origin.x + x, origin.y + y);
                        if (PhoneLeftOut(c) || TopRoom(chunk, x, y) != room) continue;
                        cells.Add(c);
                    }
                name = pool ? PhonePoolName : theme == ZoneTheme.Office ? PhoneOfficeName : PhoneRoomName;
            }
            else
            {
                phoneQueue.Clear();
                phoneSeen.Clear();
                phoneQueue.Enqueue(cell);
                phoneSeen.Add(cell);
                while (phoneQueue.Count > 0)
                {
                    var c = phoneQueue.Dequeue();
                    cells.Add(c);
                    HallStep(chunk, chunkCoord, c, new GridCoord(c.x + 1, c.y));
                    HallStep(chunk, chunkCoord, c, new GridCoord(c.x - 1, c.y));
                    HallStep(chunk, chunkCoord, c, new GridCoord(c.x, c.y + 1));
                    HallStep(chunk, chunkCoord, c, new GridCoord(c.x, c.y - 1));
                }
                name = pool ? PhonePoolName : theme == ZoneTheme.Office ? PhoneCorridorName : PhoneHallName;
            }
        }
        if (cells.Count == 0) cells.Add(cell);
        id = cells[0];
        for (var i = 1; i < cells.Count; i++)
        {
            var c = cells[i];
            if (c.y < id.y || (c.y == id.y && c.x < id.x)) id = c;
        }
        return true;
    }

    void HallStep(MapChunk chunk, GridCoord chunkCoord, GridCoord from, GridCoord to)
    {
        if (phoneSeen.Contains(to) || MapGrid.ChunkOf(to) != chunkCoord || PhoneLeftOut(to)) return;
        var origin = chunk.Origin;
        if (TopRoom(chunk, to.x - origin.x, to.y - origin.y) >= 0) return;
        var edge = EffectiveEdge(from, to);
        if (edge != EdgeKind.Open && edge != EdgeKind.Arch) return;
        phoneSeen.Add(to);
        phoneQueue.Enqueue(to);
    }

    static int TopRoom(MapChunk chunk, int lx, int ly)
    {
        var rooms = chunk.rooms;
        if (rooms == null) return -1;
        for (var r = rooms.Length - 1; r >= 0; r--)
            if (rooms[r].Contains(lx, ly)) return r;
        return -1;
    }

    // Cells that belong to a space of their own (the station, a stairwell) or to none (the start strip).
    bool PhoneLeftOut(GridCoord c) => InStation(c) || InStairwell(c) || InStartArea(c) || InExitArea(c);

    /// <summary>
    /// The phone's cells for <paramref name="cells"/>, all of room <paramref name="room"/>: each with its four edges as the map
    /// builds them (EffectiveEdge), the doors the map draws without a door record named Door: floor 1's start door on the
    /// station's south side, and on later floors the start stairwell's north door.
    /// </summary>
    public FrontRoomsPhoneLink.Cell[] PhoneCells(List<GridCoord> cells, GridCoord room)
    {
        var a = new FrontRoomsPhoneLink.Cell[cells.Count];
        for (var i = 0; i < cells.Count; i++)
        {
            var c = cells[i];
            var east = new GridCoord(c.x + 1, c.y);
            var north = new GridCoord(c.x, c.y + 1);
            var west = new GridCoord(c.x - 1, c.y);
            var south = new GridCoord(c.x, c.y - 1);
            a[i] = new FrontRoomsPhoneLink.Cell
            {
                cell = c,
                room = room,
                east = PhoneEdge(c, east),
                north = PhoneEdge(c, north),
                west = PhoneEdge(west, c),
                south = PhoneEdge(south, c),
            };
        }
        return a;
    }

    EdgeKind PhoneEdge(GridCoord a, GridCoord b)
    {
        if (hasStation && !station.floorStation && InStartArea(a) && b == station.door) return EdgeKind.Door;
        if (StartAreaIsStairwell && ((InStartArea(a) && b == startDoorCell) || (InStartArea(b) && a == startDoorCell))) return EdgeKind.Door;
        return EffectiveEdge(a, b);
    }

    // ---------- The plans as read (FrontRoomsPhoneLink.Plan) ----------

    /// <summary>
    /// The station placard's plan (placard_station_room[_phase0]): the station room to scale with YOU ARE HERE at the placard,
    /// the way out through E1 (the placard's cell, E1's inside and outside cells; it runs on beyond the paper's break), SECURITY
    /// DESK. The EXIT and STAIR A lie beyond the break, not to scale, so the phone gets no cell for them. Null without a station.
    /// </summary>
    public FrontRoomsPhoneLink.Plan PhoneStationPlan(int floor, string id)
    {
        if (!hasStation) return null;
        var cells = new List<GridCoord>(16);
        if (!PhoneSpaceAt(station.e1In, cells, out var room, out _, out _)) return null;
        var plan = new FrontRoomsPhoneLink.Plan
        {
            floor = floor,
            kind = station.floorStation ? FrontRoomsPhoneLink.PlanKind.Station : FrontRoomsPhoneLink.PlanKind.Reception,
            cells = PhoneCells(cells, room),
            exits = new GridCoord[0],
            stairs = new GridCoord[0],
            stationShown = true,
            id = id,
        };
        var route = new List<GridCoord>(3);
        if (StationAnchor(ModuleMarkerKind.Placard, out _, out _, out var placard) && InStation(placard))
        {
            plan.youAreHere = placard;
            plan.hasYouAreHere = true;
            if (placard != station.e1In) route.Add(placard);
        }
        route.Add(station.e1In);
        route.Add(station.e1Out);
        plan.route = route.ToArray();
        plan.routeContinues = true;
        plan.source = (station.floorStation ? "the station placard" : "the reception placard") + " (" + id + ")";
        return plan;
    }

    /// <summary>
    /// A landing copy's plan (placard_landing_B*): a typical floor, not to scale, so no cells; YOU ARE HERE where the reader
    /// stands (the copy hangs at the stairwell's door), STAIR A at the stairwell the floor began in, SECURITY DESK on the
    /// locked sheets (a floor with a station and its EXIT locked).
    /// </summary>
    public FrontRoomsPhoneLink.Plan PhoneLandingPlan(int floor, GridCoord reader, string id)
    {
        var stairs = new List<GridCoord>(1);
        if (StartAreaIsStairwell) stairs.Add(new GridCoord(startArea.xMin, startArea.yMin));
        return new FrontRoomsPhoneLink.Plan
        {
            floor = floor,
            kind = FrontRoomsPhoneLink.PlanKind.Landing,
            cells = new FrontRoomsPhoneLink.Cell[0],
            route = new GridCoord[0],
            exits = new GridCoord[0],
            stairs = stairs.ToArray(),
            youAreHere = reader,
            hasYouAreHere = true,
            stationShown = FloorHasStation && ExitLocked,
            schematic = true,
            id = id,
            source = "the landing copy (" + id + ")",
        };
    }

    /// <summary>
    /// A lost-player sheet's plan (placard_live_n): the cells it draws (CellShown) with the edges as drawn (a snapshot, as the
    /// paper), its red route, YOU ARE HERE at the sheet, the EXIT where the window shows it, the station when the route leads
    /// there. A cell's room is the cell itself: the paper draws walls, not rooms.
    /// The route runs on (routeContinues: past the paper) when it ends short of the goal, except where it ends at a key door with the
    /// cell beyond that door still on the paper (Input.endsAtKeyDoor; 20_design.md section 10 item 3): the paper stops it at that door,
    /// so the phone does too (its arrowhead short of the door, no run-on over the paper's own cells). A key door on the window's edge,
    /// its cell beyond off the paper, still runs on, as the route to the MATCH LINE does.
    /// </summary>
    public static FrontRoomsPhoneLink.Plan PhoneSheetPlan(int floor, in FrontRoomsEgressSheet.Input input, string id)
    {
        var cells = new List<FrontRoomsPhoneLink.Cell>(64);
        if (input.cells != null)
        {
            for (var j = 0; j < input.height; j++)
                for (var i = 0; i < input.width; i++)
                {
                    var k = i + j * input.width;
                    if (k >= input.cells.Length) break;
                    var s = input.cells[k];
                    if ((s.flags & FrontRoomsEgressSheet.CellShown) == 0) continue;
                    var c = new GridCoord(input.min.x + i, input.min.y + j);
                    cells.Add(new FrontRoomsPhoneLink.Cell { cell = c, room = c, east = s.east.kind, north = s.north.kind, west = s.west.kind, south = s.south.kind });
                }
        }
        var count = input.route != null ? Mathf.Clamp(input.routeCount, 0, input.route.Length) : 0;
        var route = new GridCoord[count];
        for (var i = 0; i < count; i++) route[i] = input.route[i];
        var e = input.exitCell;
        var exitShown = e.x >= input.min.x && e.x < input.min.x + input.width && e.y >= input.min.y && e.y < input.min.y + input.height;
        return new FrontRoomsPhoneLink.Plan
        {
            floor = floor,
            kind = FrontRoomsPhoneLink.PlanKind.LostSheet,
            cells = cells.ToArray(),
            route = route,
            routeContinues = count > 0 && input.goal != FrontRoomsEgressSheet.GoalKind.None && route[count - 1] != input.goalCell
                && !(input.endsAtKeyDoor && InSheetWindow(input, route[count - 1])),
            exits = exitShown ? new[] { e } : new GridCoord[0],
            stairs = new GridCoord[0],
            youAreHere = input.sheetCell,
            hasYouAreHere = true,
            stationShown = input.stationFloor && input.goal == FrontRoomsEgressSheet.GoalKind.Station,
            id = id,
            source = "a lost-player sheet (" + id + ")",
        };
    }

    // ---------- Marks: where things the player saw stand ----------

    /// <summary>The station's room on the phone (its id, as EnterRoom names it): for Mark.Station. False without a station.</summary>
    public bool PhoneStationRoom(out GridCoord room)
    {
        room = default(GridCoord);
        return hasStation && PhoneSpaceAt(station.e1In, phoneStationCells, out room, out _, out _);
    }

    readonly List<GridCoord> phoneStationCells = new List<GridCoord>(16);

    /// <summary>
    /// Whether the phone counts a room as dark (信息设计's research/info_type/PHONE_SCREEN_SPEC.md sec. 2.2: the screen's look B, lit
    /// dots on black; A in a lit room): every lamp cell of <paramref name="cells"/> has LampModeOf Dead or Off, or it has no lamp
    /// at all. Reserved cells (the start area, X, pool cells: LampModeOf reports Off there) do not count, so a room made only of
    /// them, a stairwell under its own lamp, is lit; so is an empty list. Dim counts as lit. By lamp modes only (the generator's
    /// roll, the module's lamp, the floor bands, the exit hold, a re-plan's), never the lamps' levels, overrides or holds: the
    /// Relay's warning, the chase wave and the floor-change blackout move those, never a mode (rule 11).
    /// </summary>
    public bool PhoneRoomDark(List<GridCoord> cells)
    {
        if (cells == null) return false;
        var counted = false;
        for (var i = 0; i < cells.Count; i++)
        {
            var c = cells[i];
            if (IsReserved(c)) continue;
            counted = true;
            var mode = LampModeOf(c);
            if (mode != ModuleLamp.Dead && mode != ModuleLamp.Off) return false;
        }
        return counted;
    }

    /// <summary>The EXIT door's middle on its line (N to X), 1.2 m up, for the sight test; false without an exit area.</summary>
    public bool PhoneExitSightPoint(out Vector3 point)
    {
        point = Vector3.zero;
        if (!hasExitArea) return false;
        point = CrossingPoint(exitFront, exitCell) + Vector3.up * 1.2f;
        return true;
    }

    /// <summary>The cell in front of the door the floor began through: the start stairwell's north door (floors 2 and on).</summary>
    public bool PhoneStairDoorCell(out GridCoord cell)
    {
        cell = startDoorCell;
        return StartAreaIsStairwell;
    }

    /// <summary>
    /// The cell a tried lock is marked at (FrontRoomsPhoneLink.Mark.LockedDoor, which the phone draws on that cell, known room
    /// or not: 交互设计's D22, 12-04): the cell in front of the door on <paramref name="from"/>'s side. <paramref name="at"/> is
    /// DoorLocked's point: a map door's middle on its cell edge, or a registered door's lock point a few centimetres off its
    /// leaf. Doors stand on cell edges, so the door's line is taken as the side of at's cell that at lies nearest, and a
    /// quarter cell from at across that line toward the trier lies in front of the door wherever along the wall the trier
    /// stands: a USE from the next cell along still marks the door's own cell, and a locked EXIT's lock shares ExitFrontCell
    /// with its EXIT mark (CONTRACT sec. 4: side by side on one cell). Only a lock point almost in its cell's corner could be
    /// read across the wrong side. False in the title's stream rooms (a start area that is no stairwell): the phone draws no
    /// room there (PhoneSpaceAt), so a lock would stand alone in blank dots.
    /// </summary>
    public bool PhoneLockCell(Vector3 at, Vector3 from, out GridCoord cell)
    {
        var p = transform.InverseTransformPoint(at);
        var f = transform.InverseTransformPoint(from);
        var c = CellAt(p);
        var dx = p.x - (c.x + .5f) * MapGrid.CellSize;
        var dz = p.z - (c.y + .5f) * MapGrid.CellSize;
        var step = MapGrid.CellSize * .25f;
        if (Mathf.Abs(dx) >= Mathf.Abs(dz)) p.x += f.x >= p.x ? step : -step;
        else p.z += f.z >= p.z ? step : -step;
        cell = CellAt(p);
        return !InStartArea(cell) || InStairwell(cell);
    }
}
