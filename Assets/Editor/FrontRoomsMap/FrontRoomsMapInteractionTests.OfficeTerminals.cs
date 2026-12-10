using System;
using System.Collections.Generic;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

// ---------- I3 and N5: the office terminals and their FLOOR PLAN page (Red 2026-12-09, chat of wayfinding: the office's guidance is
// its computers; research/interaction/wayfinding/20_design.md section 11; MAP_GENERATION.md "Office terminals") ----------
// The map's half (FrontRoomsMapWorld.OfficeTerminals.cs; the hook and the phone count in FrontRooms3DGame.OfficeTerminals.cs).
// OfficeTerminalRows runs:
// OfficeTerminalPlacement (8 seeds, Level 0 worlds built for capture: every built chunk against its spot, OfficeTerminalSpotOf - one
// desk set where the spot is valid, none elsewhere, at the spot's pose; the spot asked twice the same; its room an Office room of the
// zone holding the reader's cell; the kits; the desk off every keep-clear strip the fill was handed but the stand, and off the
// columns; the stand empty of colliders from 0.1 to 1.8 m; READ from a standing eye at the stand: the glass within 1.6 m and 70 deg,
// the ray to it clear but for the monitor; the reader's cell and facing read from the screen as the hook reads them; the coverage of
// built Office zones and why the others have none),
// OfficeTerminalOff (the switch off: no desk set anywhere),
// OfficeTerminalPlan (held B floors with their station and route field: at each terminal the hook's plan, the lost sheet's input
// from the reader's cell - YOU ARE HERE there, facing the screen, the route from it to the goal or past the window, the page drawn
// with YOU ARE HERE's mark and the goal's word or the edge's arrow and word; the phone's copy - the page's cells only, the route as
// the page draws it, YOU ARE HERE, whether it runs on). Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    static readonly int[] OfficeTerminalSeeds = { 2554, 516574485, 20261001, 42, 1990, 31337, 7, 99 };
    const float OfficeTerminalPeriod = -517f;

    static void OfficeTerminalRows(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles, FrontRoomsLevelProfile profile, List<BsFloor> floors,
        FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        OfficeTerminalPlacement(roots, profiles);
        OfficeTerminalOff(roots, profiles);
        OfficeTerminalPlan(roots, profile, floors, waiting, desk);
    }

    static Transform OfficeChunkRoot(FrontRoomsMapWorld w, GridCoord coord)
    {
        var head = "Chunk " + coord + " ";
        foreach (Transform t in w.transform)
            if (t.name.StartsWith(head, StringComparison.Ordinal)) return t;
        return null;
    }

    static List<Transform> OfficeHolders(Transform root)
    {
        var list = new List<Transform>();
        if (root == null) return list;
        foreach (Transform t in root)
            if (t.name == "office terminal") list.Add(t);
        return list;
    }

    static bool OfficeSameSpot(FrontRoomsMapWorld.OfficeTerminalSpot a, FrontRoomsMapWorld.OfficeTerminalSpot b) =>
        a.valid == b.valid && a.room == b.room && a.cell == b.cell && a.dir == b.dir && a.zone == b.zone && (a.origin - b.origin).sqrMagnitude < 1e-8f
        && Mathf.Abs(a.yaw - b.yaw) < 1e-4f && a.desk == b.desk && a.stand == b.stand;

    // The built chunks, read from the chunk roots' names ("Chunk (x, y)" and the revision), wherever the map was built round.
    static List<GridCoord> OfficeBuiltChunks(FrontRoomsMapWorld w)
    {
        var list = new List<GridCoord>();
        foreach (Transform t in w.transform)
        {
            var n = t.name;
            if (!n.StartsWith("Chunk (", StringComparison.Ordinal)) continue;
            var close = n.IndexOf(')');
            var comma = n.IndexOf(',');
            if (close < 0 || comma < 0 || comma > close) continue;
            if (!int.TryParse(n.Substring(7, comma - 7).Trim(), out var x) || !int.TryParse(n.Substring(comma + 1, close - comma - 1).Trim(), out var y)) continue;
            var coord = new GridCoord(x, y);
            if (w.IsChunkBuiltAt(MapGrid.ChunkOrigin(coord)) && !list.Contains(coord)) list.Add(coord);
        }
        return list;
    }

    // The monitor's screen centre (its kit's "screen" anchor) and outward normal.
    static bool OfficeScreen(Transform monitor, out Vector3 screen, out Vector3 normal)
    {
        screen = normal = Vector3.zero;
        if (monitor == null) return false;
        var info = FrontRoomsKitLibrary.GetInfo(FrontRoomsMapWorld.OfficeTerminalMonitorKit);
        var anchor = info != null && info.TryAnchor("screen", out var a) ? a : new Vector3(0f, .248f, .19f);
        screen = monitor.TransformPoint(anchor);
        normal = monitor.forward;
        return true;
    }

    static int OfficeFacing(FrontRoomsMapWorld w, Vector3 normal)
    {
        var to = w.transform.InverseTransformDirection(-normal);
        return Mathf.Abs(to.x) >= Mathf.Abs(to.z) ? (to.x >= 0f ? 0 : 2) : (to.z >= 0f ? 1 : 3);
    }

    // READ from a standing eye at the stand: the distance and angle to the glass, and what (besides the monitor) the ray to it meets.
    static string OfficeReadFrom(FrontRoomsMapWorld w, Transform monitor, Vector3 screen, Vector3 normal, GridCoord readerCell, out float distance, out float angle)
    {
        var feet = screen + normal * FrontRoomsMapWorld.OfficeTerminalReaderMetres;
        feet.y = w.CellCenter(readerCell).y;
        var eye = feet + Vector3.up * ModuleUnits.PlayerEye;
        var to = screen - eye;
        distance = to.magnitude;
        angle = Vector3.Angle(normal, eye - screen);
        foreach (var h in Physics.RaycastAll(new Ray(eye, to / distance), distance - .02f, ~0, QueryTriggerInteraction.Ignore))
            if (h.collider != null && !h.collider.transform.IsChildOf(monitor)) return h.collider.name;
        return null;
    }

    static void OfficeTerminalPlacement(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        const string label = "office terminals: ";
        Check(FrontRoomsMapWorld.OfficeTerminals, label + "the switch FrontRoomsMapWorld.OfficeTerminals is on by default (no -officeTerminalsOff)");
        int chunks = 0, zones = 0, placed = 0, notPure = 0;
        float readMax = 0f, angleMax = 0f;
        var whyNone = new SortedDictionary<string, int>();
        var bad = new List<string>();
        var period = OfficeTerminalPeriod;
        foreach (var seed in OfficeTerminalSeeds)
        {
            var shots = new List<OfficeRoomShot>();
            var w = RecordsWorld(roots, profiles, seed, true, period, shots);
            period -= 2f;
            try
            {
                foreach (var coord in OfficeBuiltChunks(w))
                {
                    chunks++;
                    var data = w.Cache.Get(coord);
                    var spot = w.OfficeTerminalSpotOf(data);
                    if (!OfficeSameSpot(spot, w.OfficeTerminalSpotOf(data))) notPure++;
                    var root = OfficeChunkRoot(w, coord);
                    var holders = OfficeHolders(root);
                    var tag = "seed " + seed + " chunk " + coord;
                    if (w.Cache.Generator.Zone(coord).theme == ZoneTheme.Office)
                    {
                        zones++;
                        if (!spot.valid)
                        {
                            var why = spot.why ?? "-";
                            whyNone.TryGetValue(why, out var n);
                            whyNone[why] = n + 1;
                        }
                    }
                    if (!spot.valid)
                    {
                        if (holders.Count > 0) bad.Add(tag + ": a desk set where the spot says none (" + spot.why + ")");
                        continue;
                    }
                    if (holders.Count != 1) { bad.Add(tag + ": " + holders.Count + " desk sets for one spot"); continue; }
                    placed++;
                    var h = holders[0];
                    if ((h.localPosition - spot.origin).sqrMagnitude > 1e-6f || Mathf.Abs(Mathf.DeltaAngle(h.localEulerAngles.y, spot.yaw)) > .01f)
                        bad.Add(tag + ": the set is not at its spot");
                    var room = data.rooms[spot.room];
                    var o = data.Origin;
                    if (!room.Contains(spot.cell.x - o.x, spot.cell.y - o.y)) bad.Add(tag + ": the reader's cell " + spot.cell + " is not in room " + spot.room);
                    // The zone's room as Dress reads it: its first cell in this chunk's site zone, an Office one.
                    var zone = w.Cache.ZoneOf(data.Cell(room.x, room.y));
                    if (zone.id != coord || zone.theme != ZoneTheme.Office) bad.Add(tag + ": the room's first cell is in zone " + zone.id + " (" + zone.theme + ")");
                    var monitor = h.Find("Office terminal");
                    if (h.Find(FrontRoomsMapWorld.OfficeTerminalDeskKit) == null || monitor == null || h.Find(FrontRoomsMapWorld.OfficeTerminalKeyboardKit) == null
                        || h.Find(FrontRoomsMapWorld.OfficeTerminalMouseKit) == null || (FrontRoomsKitLibrary.Has(FrontRoomsMapWorld.OfficeTerminalPcKit) && h.Find(FrontRoomsMapWorld.OfficeTerminalPcKit) == null))
                        bad.Add(tag + ": a kit is missing (" + string.Join(", ", h.Cast<Transform>().Select(c => c.name).ToArray()) + ")");
                    // The fill was handed the desk as an obstacle and the stand as kept clear: the desk keeps 0.1 m off every other strip.
                    OfficeRoomShot shot = null;
                    foreach (var s in shots)
                        if (s.dressing != null && s.dressing.parent == root && s.floor.Contains(spot.desk.center)) shot = s;
                    if (shot == null) bad.Add(tag + ": no Office dressing call for the terminal's room");
                    else
                    {
                        if (!shot.obstacles.Contains(spot.desk) || !shot.clear.Contains(spot.stand)) bad.Add(tag + ": the fill was not handed the desk and the stand");
                        var pad = new Rect(spot.desk.x - .099f, spot.desk.y - .099f, spot.desk.width + .198f, spot.desk.height + .198f);
                        foreach (var c in shot.clear)
                            if (c != spot.stand && c.Overlaps(pad)) bad.Add(tag + ": the desk within 0.1 m of a keep-clear strip " + c.ToString("F2"));
                        foreach (var c in shot.obstacles)
                            if (c != spot.desk && (c.Overlaps(spot.desk) || c.Overlaps(spot.stand))) bad.Add(tag + ": the desk or the stand over an obstacle " + c.ToString("F2"));
                    }
                    // The stand: no collider from 0.1 m to 1.8 m.
                    var cs = new Vector3(spot.stand.center.x, .95f, spot.stand.center.y);
                    var half = new Vector3(spot.stand.width * .5f - .01f, .85f, spot.stand.height * .5f - .01f);
                    foreach (var c in Physics.OverlapBox(root.TransformPoint(cs), half, root.rotation, ~0, QueryTriggerInteraction.Ignore))
                        bad.Add(tag + ": the stand holds " + c.name);
                    // READ from the stand, and the reader as the hook reads it from the screen.
                    if (OfficeScreen(monitor, out var screen, out var normal))
                    {
                        var readerCell = w.CellOf(screen + normal * FrontRoomsMapWorld.OfficeTerminalReaderMetres);
                        if (readerCell != spot.cell) bad.Add(tag + ": the screen's reader cell " + readerCell + " is not the spot's " + spot.cell);
                        if (OfficeFacing(w, normal) != spot.dir) bad.Add(tag + ": facing " + OfficeFacing(w, normal) + " from the screen, the spot's wall " + spot.dir);
                        var blocked = OfficeReadFrom(w, monitor, screen, normal, readerCell, out var distance, out var angle);
                        readMax = Mathf.Max(readMax, distance);
                        angleMax = Mathf.Max(angleMax, angle);
                        if (blocked != null) bad.Add(tag + ": the eye's ray to the glass meets " + blocked);
                        if (distance > InspectDef.DefaultReach || angle > FrontRoomsTerminalScreen.ReadApproachAngle)
                            bad.Add(tag + ": the glass " + distance.ToString("0.00") + " m and " + angle.ToString("0") + " deg from the stand's eye");
                    }
                }
            }
            finally { DropWorld(roots, w); }
        }
        var share = zones > 0 ? (float)placed / zones : 0f;
        Check(bad.Count == 0 && notPure == 0 && placed > 0,
            label + OfficeTerminalSeeds.Length + " seeds, " + chunks + " built chunks: " + placed + " terminals, each at its spot (pure: " + notPure + " differ asked twice), in an Office room of its zone, "
            + "desk, PC, CRT, keyboard and mouse, the desk 0.1 m off every keep-clear strip and the columns, the stand empty from 0.1 to 1.8 m, READ from a standing eye "
            + readMax.ToString("0.00") + " m and " + angleMax.ToString("0") + " deg at most, the ray clear but for the monitor, the reader's cell and facing read from the screen as the spot's"
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(6).ToArray()) + (bad.Count > 6 ? " (+" + (bad.Count - 6) + ")" : "") : ""));
        Check(share >= .75f,
            label + "coverage: " + placed + " of " + zones + " built Office zones have their terminal (" + (share * 100f).ToString("0") + " %; computer_ui P12 aims at 90 %); none in "
            + string.Join(", ", whyNone.Select(p => p.Value + " x " + p.Key).ToArray()));
    }

    static void OfficeTerminalOff(List<GameObject> roots, List<FrontRoomsLevelProfile> profiles)
    {
        const string label = "office terminals off: ";
        var keep = FrontRoomsMapWorld.OfficeTerminals;
        FrontRoomsMapWorld.OfficeTerminals = false;
        var sets = 0;
        try
        {
            var w = RecordsWorld(roots, profiles, OfficeTerminalSeeds[0], true, OfficeTerminalPeriod - 40f, new List<OfficeRoomShot>());
            try
            {
                foreach (Transform chunk in w.transform) sets += OfficeHolders(chunk).Count;
            }
            finally { DropWorld(roots, w); }
        }
        finally { FrontRoomsMapWorld.OfficeTerminals = keep; }
        Check(sets == 0, label + "seed " + OfficeTerminalSeeds[0] + " built with OfficeTerminals false: " + sets + " desk sets (none)");
    }

    // The hook's plan and the phone's copy, on held B floors with their station and field (the lost sheet's own set-up, SheetWorld).
    static void OfficeTerminalPlan(List<GameObject> roots, FrontRoomsLevelProfile profile, List<BsFloor> floors, FloorStationTemplate waiting, FloorStationTemplate desk)
    {
        const string label = "office terminal plan: ";
        var period = 781f;
        int terminals = 0, worlds = 0, routedOff = 0, onPage = 0;
        var bad = new List<string>();
        var examples = new List<string>();
        foreach (var f in floors)
        {
            if (worlds >= 3 || period > 800f) break;
            var w = BsWorld(roots, profile, f, waiting, desk, period, "office terminal " + f.Tag, out _, out var set, out _, out _);
            period += 2f;
            if (!set) { DropWorld(roots, w); continue; }
            var driver = w.gameObject.AddComponent<FrontRoomsWayCueDriver>();
            try
            {
                driver.Bind(w, null);
                driver.TickForTools(Dt);
                var way = driver.Way;
                var any = false;
                foreach (var coord in OfficeBuiltChunks(w))
                {
                    var holders = OfficeHolders(OfficeChunkRoot(w, coord));
                    if (holders.Count == 0) continue;
                    var spot = w.OfficeTerminalSpotOf(w.Cache.Get(coord));
                    if (!spot.valid) continue;
                    any = true;
                    terminals++;
                    var tag = f.Tag + " chunk " + coord;
                    var plan = FrontRoomsTerminalPlan.FromEgress(w.EgressInput(spot.cell, spot.dir, 0f, way, f.floor));
                    if (plan == null) { bad.Add(tag + ": no plan"); continue; }
                    var why = new List<string>();
                    if (plan.here != spot.cell) why.Add("YOU ARE HERE " + plan.here);
                    if (plan.facing != spot.dir) why.Add("facing " + plan.facing);
                    if (!plan.Shown(plan.here)) why.Add("YOU ARE HERE not shown");
                    if (plan.routeCount < 1 || plan.route[0] != plan.here) why.Add("the route not from YOU ARE HERE");
                    if (plan.goal == FrontRoomsTerminalPlan.GoalKind.None) why.Add("no goal");
                    else if (plan.routeCount < 2 && plan.goalCell != plan.here) why.Add("a route of " + plan.routeCount);
                    for (var k = 1; k < plan.routeCount; k++)
                        if (Mathf.Abs(plan.route[k].x - plan.route[k - 1].x) + Mathf.Abs(plan.route[k].y - plan.route[k - 1].y) != 1) { why.Add("a route step that is no 4-neighbour step at " + k); break; }
                    var g = new FrontRoomsTerminalGrid(FrontRoomsTerminalFace.Current);
                    g.Clear(0);
                    var facts = plan.DrawPage(g, plan.goal == FrontRoomsTerminalPlan.GoalKind.Station ? "DESK" : "EXIT", 1, 2, null);
                    var mark = g.Glyph(FrontRoomsTerminalPlan.MarkCol(FrontRoomsTerminalPlan.HereCol), FrontRoomsTerminalPlan.InsideRow(FrontRoomsTerminalPlan.HereRow));
                    if (mark != 0xFE && !(facts.goalOnPage && plan.goalCell == plan.here)) why.Add("no YOU ARE HERE mark");
                    if (!facts.goalOnPage && facts.edge < 0 && plan.goal != FrontRoomsTerminalPlan.GoalKind.None) why.Add("neither the goal's word nor the edge's arrow");
                    if (facts.goalOnPage) onPage++; else if (facts.edge >= 0) routedOff++;
                    // The phone's copy: the page's cells only, the route as drawn, YOU ARE HERE, runs on when it leaves short of the goal.
                    var phone = w.PhoneTerminalPlan(f.floor, plan, "plan:" + f.floor + ":terminal:test");
                    if (phone == null) why.Add("no phone copy");
                    else
                    {
                        if (phone.kind != FrontRoomsPhoneLink.PlanKind.Terminal || !phone.hasYouAreHere || phone.youAreHere != plan.here) why.Add("the phone's YOU ARE HERE");
                        if (phone.cells.Any(c => !plan.PageCell(c.cell, out _, out _) || !plan.Shown(c.cell))) why.Add("a phone cell off the page");
                        if (phone.route.Length == 0 || phone.route[0] != plan.here || phone.route.Any(c => !plan.PageCell(c, out _, out _))) why.Add("the phone's route not the page's");
                        var reached = phone.route.Length > 0 && phone.route[phone.route.Length - 1] == plan.goalCell;
                        if (plan.goal != FrontRoomsTerminalPlan.GoalKind.None && phone.routeContinues == reached) why.Add("routeContinues " + phone.routeContinues);
                    }
                    if (why.Count > 0) bad.Add(tag + ": " + string.Join(", ", why.ToArray()));
                    else if (examples.Count < 2)
                        examples.Add(tag + " YOU ARE HERE " + plan.here + " facing " + plan.facing + ", " + plan.routeCount + " cells to the " + plan.goal + (facts.goalOnPage ? " on the page" : " past edge " + facts.edge)
                            + "; the phone " + phone.cells.Length + " cells, route " + phone.route.Length + (phone.routeContinues ? " and on" : ""));
                }
                if (any) worlds++;
            }
            finally
            {
                driver.Unbind();
                DropWorld(roots, w);
            }
        }
        Check(terminals > 0 && bad.Count == 0,
            label + terminals + " terminals on " + worlds + " held B floors: the hook's plan (the lost sheet's input from the reader's cell, facing the screen) has YOU ARE HERE at the reader's cell, "
            + "a 4-neighbour route from it to the goal (" + onPage + " on the page, " + routedOff + " past its edge with the arrow and word), the page drawn with YOU ARE HERE's mark; the phone's copy "
            + "the page's cells, the route as drawn, YOU ARE HERE" + (examples.Count > 0 ? " (" + string.Join("; ", examples.ToArray()) + ")" : "")
            + (bad.Count > 0 ? ": " + string.Join("; ", bad.Take(5).ToArray()) : ""));
    }
}
