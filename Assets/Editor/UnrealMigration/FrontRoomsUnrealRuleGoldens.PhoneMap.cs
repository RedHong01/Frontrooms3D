#if FRONTROOMS_RELAY_V2
using System;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Text;
using FrontRooms.Map;
using UnityEngine;
using Object = UnityEngine.Object;

// The phone's Map page as the glass shows it: what the phone holds of a floor, filed step by step as the game files it, and the dots
// drawn from it with the legend, the arrow and the floor switcher. The game's own records and screens, without a phone in the hand.
public static partial class FrontRoomsUnrealRuleGoldens
{
    /// <summary>One phone's records of floor 1 and its glass. Every step goes into the text, so the other side can file the same.</summary>
    sealed class MapPage
    {
        public readonly StringBuilder text = Header("phone-map",
            "N record | E roomX roomY name cells(x y enws) | P stored continues you(x y) cells(x y roomX roomY enws) route exits stairs | M kind x y | " +
            "S roomX roomY stamp | F what the phone holds then | D type language legend zoom follow centre8X centre8Y here garble arrow arrowOff setting touch armed warn : " +
            "under top name originX originY centreX centreY tags(x y w h roomX roomY stamp) head legend map foot");
        readonly FrontRoomsPhoneScreens screens = new FrontRoomsPhoneScreens();
        readonly FrontRoomsPhoneCanvas canvas = new FrontRoomsPhoneCanvas();
        readonly BinaryWriter pictures;
        FrontRoomsPhoneRecords records;
        public int drawn;

        public MapPage(string file) => pictures = file == "" ? null : new BinaryWriter(File.Create(file));
        public void Close() => pictures?.Dispose();
        public FrontRoomsPhoneFloorRecord Floor => records.FloorOrNew(1);

        public void Begin(int number)
        {
            records = new FrontRoomsPhoneRecords();
            text.Append("N ").Append(Line(number)).Append('\n');
        }

        static int Edges(FrontRoomsPhoneCell c) => (int)c.east * 1000 + (int)c.north * 100 + (int)c.west * 10 + (int)c.south;

        void Points(IList<GridCoord> points)
        {
            text.Append(' ').Append(Line(points == null ? 0 : points.Count));
            if (points != null) foreach (var p in points) text.Append(' ').Append(Line(p.x, p.y));
        }

        /// <summary>A room entered; null cells for one the phone was given before.</summary>
        public void Enter(GridCoord room, string name, FrontRoomsPhoneCell[] cells)
        {
            text.Append("E ").Append(Line(room.x, room.y)).Append(' ').Append(name.Replace(' ', '_')).Append(' ').Append(Line(cells == null ? -1 : cells.Length));
            if (cells != null) foreach (var c in cells) text.Append(' ').Append(Line(c.cell.x, c.cell.y, Edges(c)));
            text.Append('\n');
            records.EnterRoom(1, room, name, cells);
        }

        public void Plan(FrontRoomsPhonePlan p)
        {
            p.floor = 1;
            text.Append("P ").Append(Line(p.stored ? 1 : 0, p.routeContinues ? 1 : 0, p.hasYouAreHere ? 1 : 0, p.youAreHere.x, p.youAreHere.y, p.cells == null ? 0 : p.cells.Length));
            if (p.cells != null) foreach (var c in p.cells) text.Append(' ').Append(Line(c.cell.x, c.cell.y, c.room.x, c.room.y, Edges(c)));
            Points(p.route);
            Points(p.exits);
            Points(p.stairs);
            text.Append('\n');
            records.StorePlan(p);
        }

        public void Mark(FrontRoomsPhoneMark kind, GridCoord cell)
        {
            text.Append("M ").Append(Line((int)kind, cell.x, cell.y)).Append('\n');
            records.AddMark(1, kind, cell);
        }

        public void Stamp(GridCoord room, FrontRoomsPhoneStamp stamp)
        {
            text.Append("S ").Append(Line(room.x, room.y, (int)stamp)).Append('\n');
            records.ToggleStamp(1, room, stamp);
        }

        /// <summary>Everything the phone holds of the floor now, its cells in the order the drawing meets them.</summary>
        public void State()
        {
            var f = Floor;
            var rooms = new List<GridCoord>();
            foreach (var pair in f.Cells) if (!rooms.Contains(pair.Value.room)) rooms.Add(pair.Value.room);
            text.Append("F ").Append(Line(f.HasPlan ? 1 : 0, f.RouteContinues ? 1 : 0, f.HasCurrent ? 1 : 0, f.CurrentRoom.x, f.CurrentRoom.y,
                f.HasYouAreHere ? 1 : 0, f.YouAreHere.x, f.YouAreHere.y, f.YouAreHereStored ? 1 : 0, f.Cells.Count));
            foreach (var room in rooms)
                foreach (var at in f.CellsOfRoom(room))
                {
                    var c = f.Cells[at];
                    text.Append(' ').Append(Line(at.x, at.y, c.room.x, c.room.y, Edges(c), f.WalkedCells.Contains(at) ? 1 : 0));
                }
            Points(new List<GridCoord>(f.WalkedRooms));
            Points(f.Trail);
            Points(f.Route);
            Points(f.Exits);
            Points(f.Stairs);
            text.Append(' ').Append(Line(f.Marks.Count));
            foreach (var m in f.Marks) text.Append(' ').Append(Line((int)m.kind, m.cell.x, m.cell.y));
            text.Append(' ').Append(Line(f.Stamps.Count));
            foreach (var pair in f.Stamps) text.Append(' ').Append(Line(pair.Key.x, pair.Key.y, pair.Value));
            text.Append('\n');
        }

        public struct Look
        {
            public int type, legend, zoom, arrow, armed, warn;
            public string language;
            public bool follow, here, garble, arrowOff, setting, touch;
            public Vector2Int centre8;
        }

        static readonly int[] Zooms = { 5, 8, 12 };

        public void Draw(Look look)
        {
            if (FrontRoomsLanguage.Current.Code != look.language) FrontRoomsLanguage.PreviewForTest(FrontRoomsLanguage.Find(look.language));
            FrontRoomsPhoneAssets.EnsureLanguage(look.language);
            FrontRoomsPhoneSettings.Set(100, 100, false, false, false, look.setting);
            canvas.Reset(FrontRoomsPhoneCanvas.DensityFor(look.language), look.language, look.type);
            screens.Draw(canvas, new FrontRoomsPhoneScreens.State
            {
                Records = records, Page = FrontRoomsPhonePage.Map, MapFloor = 1, FloorLabel = FrontRoomsLanguage.T("LEVEL 0"), FloorAlone = "0",
                Warn = look.warn == 1 ? FrontRoomsLanguage.T("LOW BATTERY") : look.warn == 2 ? FrontRoomsLanguage.T("RECHARGE") : null,
                Here = look.here, Follow = look.follow, Centre = new Vector2(look.centre8.x / 8f, look.centre8.y / 8f), Cell = Zooms[look.zoom], Garble = look.garble,
                Arrow = look.arrow, ArrowOff = look.arrowOff, Legend = look.legend, Touch = look.touch, StampArmed = look.armed,
            });
            canvas.Finish();
            var under = FrontRoomsPhoneCanvas.MatrixTop + canvas.Lp * (look.warn > 0 ? 2 : 1);
            var name = FrontRoomsPhoneCanvas.H - canvas.Sk - (look.type == 1 ? 11 : 18) - 3 - (look.type == 1 ? canvas.Lp : 0);
            var top = screens.MapDrawn ? screens.Areas[0].Y0 : under;
            var map = screens.Map;
            text.Append("D ").Append(Line(look.type)).Append(' ').Append(look.language).Append(' ').Append(Line(look.legend, look.zoom, look.follow ? 1 : 0, look.centre8.x, look.centre8.y,
                look.here ? 1 : 0, look.garble ? 1 : 0, look.arrow, look.arrowOff ? 1 : 0, look.setting ? 1 : 0, look.touch ? 1 : 0, look.armed, look.warn)).Append(" : ");
            if (!screens.MapDrawn) text.Append(Line(under, top, name, 0, 0, 0, 0, 0));
            else
            {
                text.Append(Line(under, top, name, map.Ox, map.Oy, Mathf.RoundToInt(map.Centre.x * 1000f), Mathf.RoundToInt(map.Centre.y * 1000f), map.Tags.Count));
                foreach (var t in map.Tags) text.Append(' ').Append(Line(t.X, t.Y, t.W, t.H, t.Room.x, t.Room.y, (int)t.Stamp));
            }
            text.Append(' ').Append(Rows(FrontRoomsPhoneCanvas.MatrixTop, under)).Append(' ').Append(Rows(under, top)).Append(' ').Append(Rows(top, name - 1))
                .Append(' ').Append(Rows(name - 1, FrontRoomsPhoneCanvas.H)).Append('\n');
            if (pictures != null)
            {
                pictures.Write(canvas.Mw);
                pictures.Write(canvas.Mh);
                pictures.Write(canvas.A, 0, canvas.Mw * canvas.Mh);
            }
            drawn++;
        }

        /// <summary>FNV-1a, 64 bits, over the values of these rows: 0 clear, 1 ink, 2 a walked room's dot.</summary>
        string Rows(int from, int to)
        {
            var hash = 14695981039346656037UL;
            var row = canvas.Mw * canvas.Density;
            for (var i = from * row; i < to * row; i++) hash = unchecked((hash ^ canvas.A[i]) * 1099511628211UL);
            return hash.ToString("x16", CultureInfo.InvariantCulture);
        }
    }

    static FrontRoomsPhoneCell[] PhoneCells(FrontRoomsPhoneLink.Cell[] cells) =>
        Array.ConvertAll(cells, c => new FrontRoomsPhoneCell(c.cell, c.room, c.east, c.north, c.west, c.south));

    // As the map gives them to the phone. Round the EXIT it also asks for the wallpaper, which a floor without art does not have.
    static FrontRoomsPhoneCell[] PhoneCells(FrontRoomsMapWorld world, List<GridCoord> cells, GridCoord room)
    {
        EdgeKind Edge(GridCoord a, GridCoord b) => world.InExitArea(a) || world.InExitArea(b)
            ? (EdgeKind)Call(world, "ExitKind", a, b, world.Cache.Edge(a, b)) : (EdgeKind)Call(world, "PhoneEdge", a, b);
        return Array.ConvertAll(cells.ToArray(), c => new FrontRoomsPhoneCell(c, room, Edge(c, new GridCoord(c.x + 1, c.y)), Edge(c, new GridCoord(c.x, c.y + 1)),
            Edge(new GridCoord(c.x - 1, c.y), c), Edge(new GridCoord(c.x, c.y - 1), c)));
    }

    static MapPage.Look RandomLook(Rolls roll, string language, MapPage page)
    {
        var type = roll.Roll(3) == 0 ? 2 : 1;
        var any = new List<GridCoord>(page.Floor.Cells.Keys);
        var at = any.Count == 0 ? default : any[roll.Roll(any.Count)];
        return new MapPage.Look
        {
            type = type, language = language, legend = roll.Roll(3) == 0 ? -1 : type == 1 ? 3 : roll.Roll(3), zoom = roll.Roll(3), follow = roll.Roll(3) != 0,
            centre8 = new Vector2Int(at.x * 8 + roll.Roll(9), at.y * 8 + roll.Roll(9)), here = roll.Roll(6) != 0, garble = roll.Roll(9) == 0,
            arrow = roll.Roll(5) == 0 ? -1 : roll.Roll(8), arrowOff = roll.Roll(7) == 0, setting = roll.Roll(5) != 0, touch = roll.Roll(3) == 0,
            armed = roll.Roll(5) - 1, warn = roll.Roll(6) == 0 ? 1 + roll.Roll(2) : 0,
        };
    }

    static readonly string[] GlassLanguages = { "en", "de", "es", "fr", "ja", "ko", "pt-BR", "ru", "zh-Hans", "zh-Hant" };

    /// <summary>
    /// phone-map.txt: eight real floors, from the reception through its sign-in and the first door into the halls, then seventy made-up ones with
    /// every kind of edge, L-shaped rooms, plans that disagree with what was walked, marks beside each other and EXITs off the glass. The first
    /// two states of the first floor in every language, with each of the legend's rows. -frontRoomsPhonePictures FILE keeps every picture.
    /// </summary>
    static void ExportPhoneMap()
    {
        var page = new MapPage(Argument("-frontRoomsPhonePictures", ""));
        var english = FrontRoomsLanguage.Current;
        var roots = new List<GameObject>();
        try
        {
            var seeds = new List<int> { PoseSeed, 20656955 };
            seeds.AddRange(OfficialSeeds(6));
            var record = 0;
            foreach (var seed in seeds) RealFloor(page, roots, record++, seed);
            for (var i = 0; i < 70; i++) MadeUpFloor(page, record++, 4001 + i * 131);
        }
        finally
        {
            foreach (var root in roots) if (root != null) Object.DestroyImmediate(root);
            FrontRoomsLanguage.PreviewForTest(english);
            FrontRoomsPhoneSettings.ResetToDefaults();
            page.Close();
        }
        Write("phone-map.txt", page.text);
        Debug.Log("[FrontRoomsMigration] Phone map: " + page.drawn + " pictures.");
    }

    static void RealFloor(MapPage page, List<GameObject> roots, int record, int seed)
    {
        var ground = Level0(roots, seed, true, 3);
        if (ground == null) return;
        OneDoor(ground, true);
        for (var y = ground.low.y; y <= ground.high.y; y++)
        for (var x = ground.low.x; x <= ground.high.x; x++) Show(ground, new GridCoord(x, y), true);
        var world = ground.world;
        SetField(world, "stationModule", profile.StationData());   // Where the plan hangs.
        var station = world.StationLayout;
        var roll = new Rolls(seed);
        page.Begin(record);
        var known = new HashSet<GridCoord>();
        var cells = new List<GridCoord>();
        var room = new GridCoord(int.MinValue, 0);
        void Step(GridCoord cell)
        {
            if (!world.PhoneSpaceAt(cell, cells, out var id, out var name, out _) || id == room) return;
            room = id;
            page.Enter(id, name, known.Add(id) || roll.Roll(4) == 0 ? PhoneCells(world, cells, id) : null);
        }
        void Looks(int count)
        {
            page.State();
            for (var i = 0; i < count; i++) page.Draw(RandomLook(roll, "en", page));
            if (record != 0 || page.drawn > 200) return;
            foreach (var language in GlassLanguages)
                foreach (var (type, legend) in new[] { (1, -1), (1, 3), (2, -1), (2, 0), (2, 1), (2, 2) })
                    page.Draw(new MapPage.Look { type = type, language = language, legend = legend, zoom = 1, follow = true, here = true, arrow = 1, setting = true, touch = legend == 3, armed = -1 });
        }
        Step(station.e1In);
        Looks(6);
        var plan = world.PhoneStationPlan(1, "placard_station_room");
        page.Plan(new FrontRoomsPhonePlan
        {
            cells = PhoneCells(plan.cells), route = plan.route, routeContinues = plan.routeContinues, exits = plan.exits, stairs = plan.stairs,
            youAreHere = plan.youAreHere, hasYouAreHere = plan.hasYouAreHere, source = plan.source, stored = true,
        });
        page.Mark(FrontRoomsPhoneMark.Station, room);
        Looks(6);
        Step(station.e1Out);
        Looks(5);
        // On through the halls, mostly straight, trying a door now and then.
        var at = station.e1Out;
        var heading = roll.Roll(4);
        var entered = 0;
        for (var step = 0; step < 900 && entered < 16; step++)
        {
            var here = PhoneCells(world, new List<GridCoord> { at }, at)[0];
            if (roll.Roll(6) == 0) heading = roll.Roll(4);
            var edge = heading == 0 ? here.east : heading == 1 ? here.north : heading == 2 ? here.west : here.south;
            var next = new GridCoord(at.x + (heading == 0 ? 1 : heading == 2 ? -1 : 0), at.y + (heading == 1 ? 1 : heading == 3 ? -1 : 0));
            if (edge == EdgeKind.Door && roll.Roll(3) == 0) page.Mark(FrontRoomsPhoneMark.LockedDoor, at);
            if (edge == EdgeKind.Wall || edge == EdgeKind.Window || !world.PhoneSpaceAt(next, cells, out _, out _, out _)) { heading = roll.Roll(4); continue; }
            at = next;
            var before = room;
            Step(at);
            if (room == before) continue;
            entered++;
            if (roll.Roll(4) == 0) page.Stamp(room, (FrontRoomsPhoneStamp)roll.Roll(4));
            if (roll.Roll(7) == 0) page.Mark(FrontRoomsPhoneMark.DocumentSource, room);
            if (entered == 9) page.Mark(FrontRoomsPhoneMark.Exit, new GridCoord(at.x + roll.Roll(40) - 20, at.y + roll.Roll(40) - 20));
            if (entered == 5 || entered == 10 || entered == 16) Looks(5);
        }
    }

    static void MadeUpFloor(MapPage page, int record, int seed)
    {
        var roll = new Rolls(seed);
        int wide = 4 + roll.Roll(11), high = 3 + roll.Roll(9);
        var origin = new GridCoord(roll.Roll(60) - 30, roll.Roll(60) - 30);
        var area = new int[wide, high];
        // Rooms laid over each other, so that some are L-shaped or cut in two by a later one.
        for (var i = 1; i <= wide * high / 7 + 2; i++)
        {
            int x0 = roll.Roll(wide), y0 = roll.Roll(high), w = 1 + roll.Roll(5), h = 1 + roll.Roll(4);
            for (var y = y0; y < Math.Min(high, y0 + h); y++)
            for (var x = x0; x < Math.Min(wide, x0 + w); x++) area[x, y] = i;
        }
        var ids = new Dictionary<int, GridCoord>();
        var members = new Dictionary<int, List<GridCoord>>();
        for (var y = 0; y < high; y++)
        for (var x = 0; x < wide; x++)
        {
            var cell = new GridCoord(origin.x + x, origin.y + y);
            if (!ids.ContainsKey(area[x, y])) { ids[area[x, y]] = cell; members[area[x, y]] = new List<GridCoord>(); }
            members[area[x, y]].Add(cell);
        }
        EdgeKind Between(int a, int b, bool inside)
        {
            if (!inside) return roll.Roll(5) == 0 ? EdgeKind.Window : EdgeKind.Wall;
            if (a == b) return roll.Roll(18) == 0 ? EdgeKind.Wall : roll.Roll(25) == 0 ? EdgeKind.Arch : EdgeKind.Open;
            var n = roll.Roll(20);
            return n < 8 ? EdgeKind.Wall : n < 12 ? EdgeKind.Door : n < 15 ? EdgeKind.Arch : n < 17 ? EdgeKind.Window : EdgeKind.Open;
        }
        var east = new EdgeKind[wide + 1, high];
        var north = new EdgeKind[wide, high + 1];
        for (var y = 0; y < high; y++)
        for (var x = 0; x <= wide; x++) east[x, y] = Between(x > 0 ? area[x - 1, y] : -1, x < wide ? area[x, y] : -2, x > 0 && x < wide);
        for (var y = 0; y <= high; y++)
        for (var x = 0; x < wide; x++) north[x, y] = Between(y > 0 ? area[x, y - 1] : -1, y < high ? area[x, y] : -2, y > 0 && y < high);
        // Now and then the two sides of an edge disagree, as a plan and a walk can.
        EdgeKind Seen(EdgeKind kind) => roll.Roll(30) == 0 ? (EdgeKind)roll.Roll(5) : kind;
        FrontRoomsPhoneCell Cell(GridCoord at, GridCoord room)
        {
            int x = at.x - origin.x, y = at.y - origin.y;
            return new FrontRoomsPhoneCell(at, room, Seen(east[x + 1, y]), Seen(north[x, y + 1]), Seen(east[x, y]), Seen(north[x, y]));
        }
        int Area(GridCoord at) => area[at.x - origin.x, at.y - origin.y];
        GridCoord Anywhere() => new GridCoord(origin.x + roll.Roll(wide), origin.y + roll.Roll(high));
        void Plan()
        {
            var paper = new List<FrontRoomsPhoneCell>();
            int x0 = roll.Roll(wide), y0 = roll.Roll(high), w = 1 + roll.Roll(wide), h = 1 + roll.Roll(high);
            for (var y = y0; y < Math.Min(high, y0 + h); y++)
            for (var x = x0; x < Math.Min(wide, x0 + w); x++)
            {
                var at = new GridCoord(origin.x + x, origin.y + y);
                paper.Add(Cell(at, seed % 3 == 0 ? at : ids[area[x, y]]));
            }
            var route = new List<GridCoord>();
            if (roll.Roll(4) != 0)
            {
                route.Add(Anywhere());
                var level = roll.Roll(2);
                for (var i = roll.Roll(5); i >= 0; i--)
                {
                    var last = route[route.Count - 1];
                    var far = roll.Roll(7) - 3;
                    if (far == 0) far = 1;
                    route.Add(i % 2 == level ? new GridCoord(last.x + far, last.y) : new GridCoord(last.x, last.y + far));
                }
            }
            var exits = new List<GridCoord>();
            var stairs = new List<GridCoord>();
            if (roll.Roll(3) == 0) exits.Add(new GridCoord(origin.x + roll.Roll(60) - 20, origin.y + roll.Roll(60) - 20));
            if (roll.Roll(3) == 0) exits.Add(Anywhere());
            if (roll.Roll(3) == 0) stairs.Add(Anywhere());
            var schematic = roll.Roll(6) == 0;
            page.Plan(new FrontRoomsPhonePlan
            {
                cells = schematic ? null : paper.ToArray(), route = schematic ? null : route.ToArray(), routeContinues = roll.Roll(2) == 0, exits = exits.ToArray(), stairs = stairs.ToArray(),
                youAreHere = Anywhere(), hasYouAreHere = roll.Roll(3) != 0, stored = roll.Roll(2) == 0,
            });
        }
        page.Begin(record);
        if (roll.Roll(3) == 0) Plan();
        // A mark waits for its room: a lost sheet names the desk before the player has seen it.
        for (var i = roll.Roll(3); i > 0; i--) page.Mark((FrontRoomsPhoneMark)(3 + roll.Roll(2)), ids[Area(Anywhere())]);
        var known = new HashSet<int>();
        var cellNow = Anywhere();
        for (var part = 0; part < 2; part++)
        {
            for (var step = 2 + roll.Roll(12); step > 0; step--)
            {
                var now = Area(cellNow);
                // A room given again may have lost a cell or taken one from its neighbour.
                var list = new List<GridCoord>(members[now]);
                if (known.Contains(now) && list.Count > 2 && roll.Roll(3) == 0) list.RemoveAt(1 + roll.Roll(list.Count - 1));
                if (roll.Roll(12) == 0) { var taken = Anywhere(); if (!list.Contains(taken)) list.Add(taken); }
                page.Enter(ids[now], roll.Roll(2) == 0 ? "HALL" : "SECURITY DESK", known.Add(now) || roll.Roll(3) == 0 ? Array.ConvertAll(list.ToArray(), c => Cell(c, ids[now])) : null);
                if (roll.Roll(5) == 0) page.Stamp(ids[now], (FrontRoomsPhoneStamp)roll.Roll(4));
                if (roll.Roll(4) == 0) page.Mark((FrontRoomsPhoneMark)(3 + roll.Roll(2)), ids[now]);
                if (roll.Roll(3) == 0) page.Mark((FrontRoomsPhoneMark)roll.Roll(3), members[now][roll.Roll(members[now].Count)]);
                // Next door, or anywhere: the trail breaks there.
                var from = members[now][roll.Roll(members[now].Count)];
                var to = roll.Roll(8) == 0 ? Anywhere() : new GridCoord(from.x + roll.Roll(3) - 1, from.y + roll.Roll(3) - 1);
                if (to.x >= origin.x && to.x < origin.x + wide && to.y >= origin.y && to.y < origin.y + high) cellNow = to;
            }
            if (roll.Roll(2) == 0) Plan();
            page.State();
            for (var i = 0; i < 5; i++) page.Draw(RandomLook(roll, "en", page));
        }
    }
}
#endif
