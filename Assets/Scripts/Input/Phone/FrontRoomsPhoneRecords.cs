using System;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

// The player phone's memory and the types its hosts hand it (交互设计, CONTRACT.md section 4, 2026-12-03; spec
// player_phone.md sections 7 and 8, A66 and A71). Kept at zero charge, per floor, cleared at each run's start and end.
// Nothing here reads, shows or varies with the Relay (rule 11).

/// <summary>One map cell as a plan or a walked room shows it: the cell, the room it belongs to, its four edges.</summary>
[Serializable]
public struct FrontRoomsPhoneCell
{
    public GridCoord cell;
    public GridCoord room;
    public EdgeKind east, north, west, south;

    public FrontRoomsPhoneCell(GridCoord cell, GridCoord room, EdgeKind east, EdgeKind north, EdgeKind west, EdgeKind south)
    {
        this.cell = cell;
        this.room = room;
        this.east = east;
        this.north = north;
        this.west = west;
        this.south = south;
    }

    /// <summary>The edge on side 0 east, 1 north, 2 west, 3 south.</summary>
    public EdgeKind Edge(int side) => side == 0 ? east : side == 1 ? north : side == 2 ? west : south;
}

/// <summary>An evacuation plan as read on paper (the forced first-room read, the lost-player sheet, a stairwell copy).</summary>
public sealed class FrontRoomsPhonePlan
{
    public int floor = 1;
    /// <summary>What the paper shows: rooms and their walls, doors and windows.</summary>
    public FrontRoomsPhoneCell[] cells;
    /// <summary>The printed red route, cells in order.</summary>
    public GridCoord[] route;
    /// <summary>The printed route runs on past the paper's edge: the map draws an arrowhead at its end.</summary>
    public bool routeContinues;
    public GridCoord[] exits;
    public GridCoord[] stairs;
    /// <summary>The plan's YOU ARE HERE star (where the paper hangs), when it has one.</summary>
    public GridCoord youAreHere;
    public bool hasYouAreHere;
    /// <summary>Where it was read, for the log.</summary>
    public string source;
    /// <summary>A terminal stored it (the reception's sign-in, an office terminal's FLOOR PLAN): the player read no paper.
    /// TW5 (2026-12-19): the map legend's plan row reads PLAN STORED for its YOU ARE HERE, PLAN YOU READ otherwise.</summary>
    public bool stored;
}

/// <summary>Marks the game adds, only for things the player saw (spec section 7).</summary>
public enum FrontRoomsPhoneMark { LockedDoor, Exit, StairDoor, Station, DocumentSource }

/// <summary>What a filed document is.</summary>
public enum FrontRoomsPhoneDocKind { Plan, Memo, Terminal }

/// <summary>The player's own stamps (spec section 7): door, key, note, question.</summary>
public enum FrontRoomsPhoneStamp { Door, Key, Note, Question }

/// <summary>The phone's three screens, in the soft keys' order.</summary>
public enum FrontRoomsPhonePage { Map, Notes, Documents }

/// <summary>叙事设计's rare phone events (A73): seen only while raised, never tied to the Relay.</summary>
public enum FrontRoomsPhoneEvent { DateWrong, PlanGarbled, ForeignNote }

/// <summary>A plan, memo or terminal page the player read (A71). 叙事设计 writes <see cref="note"/> and <see cref="noteUse"/>.</summary>
public sealed class FrontRoomsPhoneDocument
{
    /// <summary>Stable: a second filing of the same id only refreshes the text.</summary>
    public string id;
    public FrontRoomsPhoneDocKind kind = FrontRoomsPhoneDocKind.Memo;
    public string title;
    public string body;
    public int floor = 1;
    public GridCoord room;
    public string roomName;
    /// <summary>One line for Notes, or null.</summary>
    public string note;
    /// <summary>The condition that strikes the note (FrontRoomsPhoneRecords.Happened), e.g. "key:door" or "door:E1".</summary>
    public string noteUse;
    /// <summary>Not null: the line the list and the reader show in place of where the page was found (the RULES page's
    /// count and record, 交互设计 2026-12-17).</summary>
    public string place;

    /// <summary>Opened on the phone at least once (the unread dot goes).</summary>
    public bool Opened { get; internal set; }
    /// <summary>The note's use happened: Notes strikes it through.</summary>
    public bool NoteUsed { get; internal set; }
    /// <summary>Filing order, 1 for the first: newest first is the highest.</summary>
    public int FiledOrder { get; internal set; }
    /// <summary>An earlier document on the same floor has the same note text: Notes lists that one only (叙事设计 97 section 4).
    /// The document itself is still filed and listed in Documents.</summary>
    public bool NoteRepeats { get; internal set; }
}

/// <summary>One floor's map memory: plan cells, walked rooms, the current room, the trail, marks and stamps.</summary>
public sealed class FrontRoomsPhoneFloorRecord
{
    public struct MarkAt
    {
        public FrontRoomsPhoneMark kind;
        public GridCoord cell;
    }

    public readonly int Number;
    /// <summary>A plan of this floor was read.</summary>
    public bool HasPlan { get; internal set; }
    /// <summary>Every known cell, from a plan or a walked room.</summary>
    public readonly Dictionary<GridCoord, FrontRoomsPhoneCell> Cells = new Dictionary<GridCoord, FrontRoomsPhoneCell>();
    /// <summary>Cells a read plan shows.</summary>
    public readonly HashSet<GridCoord> PlanCells = new HashSet<GridCoord>();
    /// <summary>Cells of walked rooms (all of a room's cells when the host names them; the cells stepped on in the phone's own
    /// room tracking).</summary>
    public readonly HashSet<GridCoord> WalkedCells = new HashSet<GridCoord>();
    public readonly HashSet<GridCoord> WalkedRooms = new HashSet<GridCoord>();
    public readonly Dictionary<GridCoord, string> RoomNames = new Dictionary<GridCoord, string>();
    /// <summary>Rooms walked, in order (capped at FrontRoomsPhoneRecords.TrailCap).</summary>
    public readonly List<GridCoord> Trail = new List<GridCoord>();
    public bool HasCurrent { get; internal set; }
    public GridCoord CurrentRoom { get; internal set; }
    public readonly List<GridCoord> Route = new List<GridCoord>();
    /// <summary>The stored route runs on past its paper (FrontRoomsPhonePlan.routeContinues).</summary>
    public bool RouteContinues { get; internal set; }
    public readonly List<GridCoord> Exits = new List<GridCoord>();
    public readonly List<GridCoord> Stairs = new List<GridCoord>();
    public bool HasYouAreHere { get; internal set; }
    public GridCoord YouAreHere { get; internal set; }
    /// <summary>The plan that set YOU ARE HERE was stored by a terminal (FrontRoomsPhonePlan.stored; TW5's legend word).</summary>
    public bool YouAreHereStored { get; internal set; }
    public readonly List<MarkAt> Marks = new List<MarkAt>();
    /// <summary>Stamps per room, one bit per FrontRoomsPhoneStamp.</summary>
    public readonly Dictionary<GridCoord, int> Stamps = new Dictionary<GridCoord, int>();
    /// <summary>Bumped on every change to this floor (the map redraws).</summary>
    public int Version { get; internal set; }

    readonly Dictionary<GridCoord, List<GridCoord>> roomCells = new Dictionary<GridCoord, List<GridCoord>>();
    // What the paper shows for each plan cell, to fall back on when a walked room gives a cell up.
    readonly Dictionary<GridCoord, FrontRoomsPhoneCell> planCopy = new Dictionary<GridCoord, FrontRoomsPhoneCell>();

    internal FrontRoomsPhoneFloorRecord(int number) { Number = number; }

    /// <summary>Nothing to draw yet.</summary>
    public bool Empty => Cells.Count == 0;

    internal void PutCell(FrontRoomsPhoneCell c)
    {
        FrontRoomsPhoneCell old;
        if (Cells.TryGetValue(c.cell, out old) && old.room != c.room)
        {
            List<GridCoord> was;
            if (roomCells.TryGetValue(old.room, out was)) was.Remove(c.cell);
        }
        var known = Cells.ContainsKey(c.cell) && old.room == c.room;
        Cells[c.cell] = c;
        if (known) return;
        List<GridCoord> list;
        if (!roomCells.TryGetValue(c.room, out list)) { list = new List<GridCoord>(); roomCells[c.room] = list; }
        list.Add(c.cell);
    }

    internal void PutPlanCell(FrontRoomsPhoneCell c)
    {
        planCopy[c.cell] = c;
        PlanCells.Add(c.cell);
    }

    /// <summary>A walked cell given up: back to what a read plan shows there, or gone.</summary>
    internal void ForgetWalkedCell(GridCoord cell)
    {
        WalkedCells.Remove(cell);
        FrontRoomsPhoneCell paper;
        if (planCopy.TryGetValue(cell, out paper)) PutCell(paper);
        else RemoveCell(cell);
    }

    internal void RemoveCell(GridCoord cell)
    {
        FrontRoomsPhoneCell old;
        if (!Cells.TryGetValue(cell, out old)) return;
        Cells.Remove(cell);
        List<GridCoord> list;
        if (roomCells.TryGetValue(old.room, out list)) list.Remove(cell);
    }

    /// <summary>The cells known for a room (empty when none).</summary>
    public List<GridCoord> CellsOfRoom(GridCoord room)
    {
        List<GridCoord> list;
        return roomCells.TryGetValue(room, out list) ? list : NoCells;
    }

    static readonly List<GridCoord> NoCells = new List<GridCoord>();

    /// <summary>The middle of a room's known cells, in cells (a cell's centre is x + 0.5, y + 0.5).</summary>
    public bool TryRoomCentre(GridCoord room, out Vector2 centre)
    {
        var cells = CellsOfRoom(room);
        centre = Vector2.zero;
        if (cells.Count == 0) return false;
        for (var i = 0; i < cells.Count; i++) centre += new Vector2(cells[i].x + .5f, cells[i].y + .5f);
        centre /= cells.Count;
        // A room shaped like an L can have its mean outside it: the nearest of its own cells then.
        var inside = new GridCoord(Mathf.FloorToInt(centre.x), Mathf.FloorToInt(centre.y));
        FrontRoomsPhoneCell c;
        if (Cells.TryGetValue(inside, out c) && c.room == room) return true;
        var best = cells[0];
        var bestDistance = float.MaxValue;
        for (var i = 0; i < cells.Count; i++)
        {
            var d = (new Vector2(cells[i].x + .5f, cells[i].y + .5f) - centre).sqrMagnitude;
            if (d < bestDistance) { bestDistance = d; best = cells[i]; }
        }
        centre = new Vector2(best.x + .5f, best.y + .5f);
        return true;
    }

    /// <summary>The bounds of everything known, in cells (xMax and yMax exclusive).</summary>
    public bool TryBounds(out RectInt bounds)
    {
        bounds = default(RectInt);
        if (Cells.Count == 0) return false;
        int x0 = int.MaxValue, y0 = int.MaxValue, x1 = int.MinValue, y1 = int.MinValue;
        foreach (var c in Cells.Keys)
        {
            if (c.x < x0) x0 = c.x;
            if (c.y < y0) y0 = c.y;
            if (c.x > x1) x1 = c.x;
            if (c.y > y1) y1 = c.y;
        }
        bounds = new RectInt(x0, y0, x1 - x0 + 1, y1 - y0 + 1);
        return true;
    }

    public bool HasStamp(GridCoord room, FrontRoomsPhoneStamp stamp)
    {
        int mask;
        return Stamps.TryGetValue(room, out mask) && (mask & (1 << (int)stamp)) != 0;
    }

    internal void Clear()
    {
        HasPlan = false;
        Cells.Clear();
        PlanCells.Clear();
        WalkedCells.Clear();
        WalkedRooms.Clear();
        RoomNames.Clear();
        Trail.Clear();
        HasCurrent = false;
        Route.Clear();
        RouteContinues = false;
        Exits.Clear();
        Stairs.Clear();
        HasYouAreHere = false;
        YouAreHereStored = false;
        Marks.Clear();
        Stamps.Clear();
        roomCells.Clear();
        planCopy.Clear();
        Version++;
    }
}

/// <summary>
/// The phone's memory (FrontRoomsPhone.Records): plans, walked rooms, marks and stamps per floor; every document read and
/// its note. Hosts call it whether the phone is up, down, docked or dead. Until 关卡设计 names rooms with
/// <see cref="EnterRoom"/>, the phone records the cells the player walks itself, grouped by the map's zone (the building's
/// ceiling sensors of the fiction, at room level); the first EnterRoom ends that and drops what it recorded.
/// </summary>
public sealed class FrontRoomsPhoneRecords
{
    /// <summary>How many rooms the trail keeps (信息设计 sets it; start value).</summary>
    public int TrailCap = 24;
    /// <summary>Bumped on every change (lists and the map redraw).</summary>
    public int Version { get; private set; }
    /// <summary>Bumped only when the documents change (filed or refreshed, a use that strikes notes, opened, cleared).
    /// Notes and Documents redraw on it, not on Version, which every walked cell and room also bumps.</summary>
    public int DocumentsVersion { get; private set; }
    /// <summary>The floor the player is on (1 = LEVEL 0); FrontRooms3DGame.FloorChanged sets it.</summary>
    public int CurrentFloor { get; internal set; } = 1;
    /// <summary>The phone tracks walked rooms itself (until a host calls EnterRoom).</summary>
    public bool AutoRooms { get; private set; } = true;

    readonly Dictionary<int, FrontRoomsPhoneFloorRecord> floors = new Dictionary<int, FrontRoomsPhoneFloorRecord>();
    readonly List<FrontRoomsPhoneDocument> documents = new List<FrontRoomsPhoneDocument>();
    // Every condition posted this run (叙事设计 97 section 4): a note filed after its use already happened is filed struck.
    readonly HashSet<string> happened = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    readonly HashSet<string> noteSeen = new HashSet<string>(StringComparer.Ordinal);
    int filed;

    // The live phone's events (FrontRoomsPhone wires them on its own records; a preview's sample records have none).
    internal Action<int> PlanStoredHook;
    internal Action<string> FiledHook;

    /// <summary>Every document filed, in filing order (the screens show the newest first).</summary>
    public IList<FrontRoomsPhoneDocument> Documents => documents.AsReadOnly();

    public FrontRoomsPhoneFloorRecord Floor(int floor)
    {
        FrontRoomsPhoneFloorRecord f;
        return floors.TryGetValue(floor, out f) ? f : null;
    }

    public FrontRoomsPhoneFloorRecord FloorOrNew(int floor)
    {
        FrontRoomsPhoneFloorRecord f;
        if (!floors.TryGetValue(floor, out f)) { f = new FrontRoomsPhoneFloorRecord(floor); floors[floor] = f; }
        return f;
    }

    /// <summary>The floors the switcher offers, ascending: the current one and every floor with something on it.</summary>
    public void FloorsShown(List<int> into)
    {
        into.Clear();
        foreach (var pair in floors) if (!pair.Value.Empty) into.Add(pair.Key);
        if (!into.Contains(CurrentFloor)) into.Add(CurrentFloor);
        into.Sort();
    }

    void Changed(FrontRoomsPhoneFloorRecord f)
    {
        if (f != null) f.Version++;
        Version++;
    }

    /// <summary>A plan of <c>p.floor</c> was read: what the paper shows joins what the phone holds of the floor. What a paper
    /// does not show (null or empty) leaves what earlier papers showed: a landing copy is a schematic, with no cells, route
    /// or EXIT (关卡设计 12-03). Cells gather under what was walked; exits and stairs gather; the route (and whether it runs on)
    /// is the latest paper's that prints one; YOU ARE HERE the latest paper's that marks one.</summary>
    public void StorePlan(FrontRoomsPhonePlan p)
    {
        if (p == null) return;
        var f = FloorOrNew(p.floor);
        f.HasPlan = true;
        if (p.cells != null)
            for (var i = 0; i < p.cells.Length; i++)
            {
                var c = p.cells[i];
                f.PutPlanCell(c);
                // A walked cell keeps what the player saw there; the paper adds what they have not.
                if (!f.WalkedCells.Contains(c.cell) || !f.Cells.ContainsKey(c.cell)) f.PutCell(c);
            }
        if (p.route != null && p.route.Length > 0)
        {
            f.Route.Clear();
            f.Route.AddRange(p.route);
            f.RouteContinues = p.routeContinues;
        }
        AddNew(f.Exits, p.exits);
        AddNew(f.Stairs, p.stairs);
        if (p.hasYouAreHere)
        {
            f.HasYouAreHere = true;
            f.YouAreHere = p.youAreHere;
            f.YouAreHereStored = p.stored;
        }
        Changed(f);
        if (PlanStoredHook != null) PlanStoredHook(p.floor);
    }

    static void AddNew(List<GridCoord> into, GridCoord[] from)
    {
        if (from == null) return;
        for (var i = 0; i < from.Length; i++)
            if (!into.Contains(from[i])) into.Add(from[i]);
    }

    /// <summary>The player stepped into a room (the host's room: a zone, or what 关卡设计 calls a room). <paramref name="cells"/>
    /// on its first entry, null after. Sets the current room, the walked set and the trail. Cells given again for a room the
    /// phone holds replace that room's cells (a cell left out goes back to what a read plan shows, or goes); a cell a newer
    /// room claims leaves the older room.</summary>
    public void EnterRoom(int floor, GridCoord room, string name, FrontRoomsPhoneCell[] cells)
    {
        if (AutoRooms) StopAutoRooms();
        var f = FloorOrNew(floor);
        if (cells != null)
        {
            var keep = new HashSet<GridCoord>();
            for (var i = 0; i < cells.Length; i++) keep.Add(cells[i].cell);
            var held = f.CellsOfRoom(room);
            List<GridCoord> drop = null;
            for (var i = 0; i < held.Count; i++)
                if (!keep.Contains(held[i]) && f.WalkedCells.Contains(held[i])) (drop ?? (drop = new List<GridCoord>())).Add(held[i]);
            if (drop != null) for (var i = 0; i < drop.Count; i++) f.ForgetWalkedCell(drop[i]);
            for (var i = 0; i < cells.Length; i++)
            {
                var c = cells[i];
                c.room = room;
                f.PutCell(c);
                f.WalkedCells.Add(c.cell);
            }
            Changed(f);
        }
        Enter(f, room, name);
    }

    /// <summary>The phone's own room tracking (until EnterRoom): one walked cell, its room being its zone.</summary>
    internal void WalkCell(int floor, FrontRoomsPhoneCell c, string roomName)
    {
        if (!AutoRooms) return;
        var f = FloorOrNew(floor);
        var isNew = !f.WalkedCells.Contains(c.cell);
        FrontRoomsPhoneCell old;
        if (isNew || !f.Cells.TryGetValue(c.cell, out old) || old.room != c.room || old.east != c.east || old.north != c.north || old.west != c.west || old.south != c.south)
        {
            f.PutCell(c);
            f.WalkedCells.Add(c.cell);
            Changed(f);
        }
        Enter(f, c.room, roomName);
    }

    void Enter(FrontRoomsPhoneFloorRecord f, GridCoord room, string name)
    {
        var changed = !f.HasCurrent || f.CurrentRoom != room || !f.WalkedRooms.Contains(room);
        f.WalkedRooms.Add(room);
        if (!string.IsNullOrEmpty(name)) f.RoomNames[room] = name;
        f.HasCurrent = true;
        f.CurrentRoom = room;
        if (f.Trail.Count == 0 || f.Trail[f.Trail.Count - 1] != room)
        {
            f.Trail.Add(room);
            while (f.Trail.Count > Mathf.Max(2, TrailCap)) f.Trail.RemoveAt(0);
            changed = true;
        }
        if (changed) Changed(f);
    }

    void StopAutoRooms()
    {
        AutoRooms = false;
        var drop = new List<GridCoord>();
        foreach (var pair in floors)
        {
            var f = pair.Value;
            drop.Clear();
            foreach (var cell in f.WalkedCells) drop.Add(cell);
            for (var i = 0; i < drop.Count; i++) f.ForgetWalkedCell(drop[i]);
            f.WalkedCells.Clear();
            f.WalkedRooms.Clear();
            f.Trail.Clear();
            f.HasCurrent = false;
            Changed(f);
        }
    }

    /// <summary>A mark for a thing the player saw (only then). LockedDoor (a door tried), Exit and StairDoor take the cell;
    /// Station and DocumentSource (the room a read memo or page came from) take the room, by the id EnterRoom gives it, and
    /// stand in its middle once the room is known.</summary>
    public void AddMark(int floor, FrontRoomsPhoneMark kind, GridCoord cell)
    {
        var f = FloorOrNew(floor);
        for (var i = 0; i < f.Marks.Count; i++) if (f.Marks[i].kind == kind && f.Marks[i].cell == cell) return;
        f.Marks.Add(new FrontRoomsPhoneFloorRecord.MarkAt { kind = kind, cell = cell });
        Changed(f);
    }

    /// <summary>Files a read document (a second filing of the same id refreshes its text and keeps its read state).</summary>
    public void FileDocument(FrontRoomsPhoneDocument d)
    {
        if (d == null) return;
        if (string.IsNullOrEmpty(d.id)) d.id = "doc:" + (filed + 1);
        for (var i = 0; i < documents.Count; i++)
        {
            var old = documents[i];
            if (old.id != d.id) continue;
            if (!ReferenceEquals(old, d))
            {
                old.kind = d.kind;
                old.title = d.title;
                old.body = d.body;
                old.floor = d.floor;
                old.room = d.room;
                old.roomName = d.roomName;
                old.note = d.note;
                old.noteUse = d.noteUse;
            }
            old.NoteUsed = UseHappened(old.noteUse);
            CountRepeats();
            Version++;
            DocumentsVersion++;
            return;
        }
        d.FiledOrder = ++filed;
        d.Opened = false;
        d.NoteUsed = UseHappened(d.noteUse);
        documents.Add(d);
        CountRepeats();
        Version++;
        DocumentsVersion++;
        if (FiledHook != null) FiledHook(d.id);
    }

    bool UseHappened(string noteUse) => !string.IsNullOrEmpty(noteUse) && happened.Contains(noteUse);

    static string NoteKey(FrontRoomsPhoneDocument d) => d.floor + "\n" + d.note.Trim();

    // The first filing of a note text on a floor is the one Notes lists.
    void CountRepeats()
    {
        noteSeen.Clear();
        for (var i = 0; i < documents.Count; i++)
        {
            var d = documents[i];
            d.NoteRepeats = !string.IsNullOrEmpty(d.note) && !noteSeen.Add(NoteKey(d));
        }
    }

    /// <summary>Notes strikes a listed note when its own use or the use of a repeat of it (same floor, same text) happened.</summary>
    public bool NoteStruck(FrontRoomsPhoneDocument d)
    {
        if (d == null) return false;
        if (d.NoteUsed) return true;
        if (string.IsNullOrEmpty(d.note)) return false;
        var key = NoteKey(d);
        for (var i = 0; i < documents.Count; i++)
        {
            var o = documents[i];
            if (o != d && o.NoteUsed && !string.IsNullOrEmpty(o.note) && NoteKey(o) == key) return true;
        }
        return false;
    }

    /// <summary>Whether <paramref name="condition"/> was posted this run.</summary>
    public bool HasHappened(string condition) => !string.IsNullOrEmpty(condition) && happened.Contains(condition);

    /// <summary>A note's use happened (a key taken, a door opened, a code entered, "dock"): every note whose noteUse matches is
    /// struck through, and a note filed later with that use is filed struck (the condition is kept for the run).</summary>
    public void Happened(string condition)
    {
        if (string.IsNullOrEmpty(condition)) return;
        var any = happened.Add(condition);
        var struck = false;
        for (var i = 0; i < documents.Count; i++)
        {
            var d = documents[i];
            if (d.NoteUsed || string.IsNullOrEmpty(d.noteUse)) continue;
            if (!string.Equals(d.noteUse, condition, StringComparison.OrdinalIgnoreCase)) continue;
            d.NoteUsed = true;
            struck = true;
        }
        if (any || struck) Version++;
        // A condition that strikes nothing changes no document: a note filed later is filed struck, and filing bumps.
        if (struck) DocumentsVersion++;
    }

    /// <summary>Places a stamp on a room, or takes it off when the room has it. Returns whether it is on now.</summary>
    public bool ToggleStamp(int floor, GridCoord room, FrontRoomsPhoneStamp stamp)
    {
        var f = FloorOrNew(floor);
        int mask;
        f.Stamps.TryGetValue(room, out mask);
        var bit = 1 << (int)stamp;
        mask ^= bit;
        if (mask == 0) f.Stamps.Remove(room); else f.Stamps[room] = mask;
        Changed(f);
        return (mask & bit) != 0;
    }

    internal void MarkOpened(FrontRoomsPhoneDocument d)
    {
        if (d == null || d.Opened) return;
        d.Opened = true;
        Version++;
        DocumentsVersion++;
    }

    public int UnreadCount
    {
        get
        {
            var n = 0;
            for (var i = 0; i < documents.Count; i++) if (!documents[i].Opened) n++;
            return n;
        }
    }

    /// <summary>Forgets everything (a run's start and end).</summary>
    public void Clear()
    {
        foreach (var pair in floors) pair.Value.Clear();
        floors.Clear();
        documents.Clear();
        happened.Clear();
        noteSeen.Clear();
        filed = 0;
        CurrentFloor = 1;
        AutoRooms = true;
        Version++;
        DocumentsVersion++;
    }
}
