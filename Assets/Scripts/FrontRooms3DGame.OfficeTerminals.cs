using System;
using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// N5, the office terminals' FLOOR PLAN page, the game's half (Red 2026-12-09, chat 墙纸箭头引导机制: "目前办公室的引路逻辑只有电脑",
/// then "开始让对应对话推进这两个"; contract research/interaction/wayfinding/20_design.md section 11; 游戏视觉's page:
/// FrontRoomsTerminalPlan, FrontRoomsTerminal's PLAN panel; MAP_GENERATION.md "Office terminals"). The map places one terminal per
/// Office zone (FrontRoomsMapWorld.OfficeTerminals.cs); this file:
/// - the hook: FrontRoomsTerminalPlan.Source, set with the run (StartRunInPlace, after the phone) and cleared at its end (OnDestroy;
///   only if it is still this game's): for a terminal, the lost sheet's input (FrontRoomsMapWorld.EgressInput, with the sheet's own
///   way and floor: FrontRoomsWayCueDriver.Current.Way and this run's floor) made from the reader's cell, the cell
///   FrontRoomsMapWorld.OfficeTerminalReaderMetres in front of its READ face, facing the screen (0 E, 1 N, 2 W, 3 S). The reception's
///   VISITOR REGISTER keeps the item off (教程设计's R1, 12-09: FrontRoomsMapWorld.ReceptionNoFloorPlan);
/// - into the phone (20_design section 11 item 3, with 教程设计's PH2 / R1 of 12-09: one rule for every plan): a FLOOR PLAN page counts
///   in UpdatePhonePlans as a placard's close-up does, PlanReadSeconds (5 s) in all of it open, per plan and floor, never at the
///   opening; then PhoneStorePlan stores the page as it shows (FrontRoomsMapWorld.PhoneTerminalPlan: its cells, the route as drawn,
///   YOU ARE HERE), marks the station when the route leads there and posts FrontRoomsPhoneLink.Happen("plan:n"), so PH3's offer
///   (TAB / Y / the PHONE chip: the phone up on this floor's map) follows the store as on a placard;
/// - the events row "terminal" for each page opened (FrontRoomsTerminalScreen.FloorPlanOpened), and one OFFICE line per terminal
///   placed;
/// - the content deal at each terminal's first ACTIVE frame (FrontRoomsMapWorld.OfficeTerminalsTick).
/// Editor only: the autopilot's rows for every office terminal it sees built (the hook's plan with YOU ARE HERE and a route, the
/// page drawn, the item offered, READ from the stand; the reception's MAIN without it), and with -autopilotOfficeTerminal the whole
/// read once a run: the walker placed by tools at the first ready terminal's stand, READ found and opened, FLOOR PLAN chosen on MAIN,
/// nothing stored at the opening, stored at 5 s with PH3 offered and the phone's records holding YOU ARE HERE and the route, the
/// close-up shut and the walker put back where it was. Editor script parts: ASCII only, no tuples.
/// </summary>
public sealed partial class FrontRooms3DGame
{
    // The hook this game set, so OnDestroy clears only its own.
    TerminalPlanSource officePlanSource;
    // The FLOOR PLAN page being counted: its snapshot and its key (made once per opening, not every frame).
    FrontRoomsTerminalPlan terminalPlanShown;
    string terminalPlanKey;
    FrontRoomsMapWorld officeHookedMap;

    // The run's start (StartRunInPlace, after PhoneRunBegin): the hook, the opening's events row, the map's deal.
    void OfficeTerminalsRunBegin()
    {
        FrontRoomsTerminalScreen.FloorPlanOpened -= OnFloorPlanOpened;
        FrontRoomsTerminalScreen.FloorPlanOpened += OnFloorPlanOpened;
        if (officeHookedMap != null)
        {
            officeHookedMap.OfficeTerminalPlaced -= OnOfficeTerminalPlaced;
            officeHookedMap.OfficeTerminalDealt -= OnOfficeTerminalDealt;
        }
        officeHookedMap = map;
        if (map != null)
        {
            map.OfficeTerminalPlaced += OnOfficeTerminalPlaced;
            map.OfficeTerminalDealt += OnOfficeTerminalDealt;
        }
        if (officePlanSource == null) officePlanSource = TerminalPlanFor;
        FrontRoomsTerminalPlan.Source = map != null && FrontRoomsMapWorld.OfficeTerminals ? officePlanSource : null;
        terminalPlanShown = null;
        terminalPlanKey = null;
        if (map != null) map.OfficeTerminalsRunBegin(runSeed);
        // The anomalies and the last guard's memos (FrontRooms3DGame.Anomalies.cs).
        AnomaliesRunBegin();
        Log("OFFICE · terminals " + (FrontRoomsMapWorld.OfficeTerminals ? "on: one per Office zone, FLOOR PLAN on MAIN (stored on the phone at "
            + FrontRoomsPhoneLink.PlanReadSeconds.ToString("0", CultureInfo.InvariantCulture) + " s of the page open); the reception's VISITOR REGISTER keeps it off" : "off (-officeTerminalsOff)"));
    }

    // The game goes (OnDestroy): the hook cleared if it is still ours, the listeners off.
    void OfficeTerminalsOff()
    {
        FrontRoomsTerminalScreen.FloorPlanOpened -= OnFloorPlanOpened;
        if (officeHookedMap != null)
        {
            officeHookedMap.OfficeTerminalPlaced -= OnOfficeTerminalPlaced;
            officeHookedMap.OfficeTerminalDealt -= OnOfficeTerminalDealt;
        }
        officeHookedMap = null;
        if (officePlanSource != null && FrontRoomsTerminalPlan.Source == officePlanSource) FrontRoomsTerminalPlan.Source = null;
        // The guard's tokens: cleared if they are still this game's.
        if (FrontRoomsTerminalContent.TokenSource == (System.Func<string, string, string>)GuardToken) FrontRoomsTerminalContent.TokenSource = null;
        terminalPlanShown = null;
        terminalPlanKey = null;
    }

    // Each frame of a map run (the play update, before the phone's plans): the deal; the autopilot's rows in the Editor.
    void UpdateOfficeTerminals()
    {
        if (map == null) return;
        // The anomalies first: this floor's guard memo set and ringing phone are known to the deal below.
        UpdateAnomalies();
        map.OfficeTerminalsTick();
#if UNITY_EDITOR
        if (autopilot) AutoTerminalTick();
#endif
    }

    /// <summary>
    /// The map's hook (FrontRoomsTerminalPlan.Source): the plan for a terminal as its FLOOR PLAN page opens or wakes. The lost sheet's
    /// input from the reader's cell (the cell in front of the READ face), facing the screen, with the sheet's way and floor; null
    /// outside a map run or for a terminal with no reader.
    /// </summary>
    FrontRoomsTerminalPlan TerminalPlanFor(FrontRoomsTerminalScreen terminal)
    {
        if (terminal == null || map == null || !mapPlay) return null;
        if (!map.TerminalReader(terminal, out var cell, out var facing)) return null;
        var driver = FrontRoomsWayCueDriver.Current;
        return FrontRoomsTerminalPlan.FromEgress(map.EgressInput(cell, facing, 0f, driver != null ? driver.Way : null, floor));
    }

    // A FLOOR PLAN page opened in a close-up (from MAIN, or E on a woken glance): the run's events row.
    void OnFloorPlanOpened(FrontRoomsTerminalScreen terminal, FrontRoomsTerminalPlan plan)
    {
        if (!mapPlay || map == null) return;
        var office = map.OfficeTerminalOf(terminal);
        Event("terminal", "FLOOR PLAN opened" + (office != null ? " on the office terminal of zone " + office.zone + " (set " + office.set + ")" : "")
            + (plan == null ? ": no plan on file" : ": YOU ARE HERE " + plan.here + " facing " + TerminalFacingName(plan.facing) + ", route " + plan.routeCount
            + " cells, goal " + plan.goal + (plan.goal != FrontRoomsTerminalPlan.GoalKind.None ? " " + plan.goalCell : "")));
    }

    void OnOfficeTerminalPlaced(FrontRoomsMapWorld.OfficeTerminal t)
    {
        if (t == null) return;
        Log("OFFICE · " + FloorLabel(floor) + " (floor " + floor + ") · a terminal in zone " + t.zone + ": reader's cell " + t.cell + " facing "
            + TerminalFacingName(t.dir) + ", set " + t.set + (t.dealt ? " (dealt before)" : " (first pick)"));
        AnomalyTerminalPlaced(t);
    }

    // The deal (computer_ui 8.5): a terminal's first ACTIVE or read frame gave its zone a set.
    void OnOfficeTerminalDealt(FrontRoomsMapWorld.OfficeTerminal t, int pick)
    {
        if (t == null) return;
        Log("OFFICE · " + FloorLabel(floor) + " (floor " + floor + ") · zone " + t.zone + " dealt set " + t.set + " at its terminal's first ACTIVE frame (first pick "
            + pick + (t.set == pick ? ", kept)" : FrontRoomsMapWorld.IsGuardSet(t.set) ? ": the last guard's memo for this floor)" : ", the round had it: swapped)"));
        if (FrontRoomsMapWorld.IsGuardSet(t.set)) Event("anomaly", "guard memo on terminal " + t.zone);
    }

    static string TerminalFacingName(int dir)
    {
        switch (dir & 3)
        {
            case 0: return "E";
            case 1: return "N";
            case 2: return "W";
            default: return "S";
        }
    }

    // ---------- Into the phone (FrontRooms3DGame.Phone.cs's UpdatePhonePlans and PhoneStorePlan) ----------

    /// <summary>
    /// UpdatePhonePlans' terminal branch: true for a terminal's close-up (it is counted here and nowhere else), false for any other.
    /// While its FLOOR PLAN page shows a plan the page's time counts per plan and floor, PlanReadSeconds in all (PH2: the
    /// placard's rule), then PhoneStorePlan stores it; PH3's offer follows the store.
    /// </summary>
    bool TerminalPlanCounts(FrontRoomsInspectable target)
    {
        var terminal = target != null ? FrontRoomsTerminalScreen.Of(target) : null;
        if (terminal == null)
        {
            terminalPlanShown = null;
            terminalPlanKey = null;
            return false;
        }
        var machine = terminal.Machine;
        var page = machine != null && terminal.Reading && machine.Panel == TerminalPanel.Plan ? machine.Plan : null;
        if (page == null || !FrontRoomsPhoneLink.Present) return true;
        if (page != terminalPlanShown || terminalPlanKey == null)
        {
            terminalPlanShown = page;
            terminalPlanKey = TerminalPlanKey(page);
        }
        var key = terminalPlanKey;
        phonePlanOpen.TryGetValue(key, out var seconds);
        seconds += FrontRoomsInspect.Dt;
        phonePlanOpen[key] = seconds;
        if (seconds >= FrontRoomsPhoneLink.PlanReadSeconds) PhoneStorePlan("terminal", target, key);
        PhoneChipOffered = phonePlanStored.Contains(key) && !FrontRoomsPhoneLink.Dead;
        return true;
    }

    /// <summary>The page's plan id (97 sec. 4.3's shape): plan:n:terminal:x_y:goal, the reader's cell; a new goal is a new plan.</summary>
    string TerminalPlanKey(FrontRoomsTerminalPlan page) =>
        "plan:" + floor.ToString(CultureInfo.InvariantCulture) + ":terminal:" + page.here.x.ToString(CultureInfo.InvariantCulture) + "_"
        + page.here.y.ToString(CultureInfo.InvariantCulture) + ":"
        + (page.goal == FrontRoomsTerminalPlan.GoalKind.Station ? "station" : page.goal == FrontRoomsTerminalPlan.GoalKind.Exit ? "exit" : "none");

    // PhoneStorePlan's "terminal": the page open now in the close-up, as it shows.
    FrontRoomsPhoneLink.Plan TerminalPhonePlan(FrontRoomsInspectable target, string key)
    {
        var terminal = target != null ? FrontRoomsTerminalScreen.Of(target) : null;
        var page = terminal != null && terminal.Machine != null ? terminal.Machine.Plan : null;
        return page != null && map != null ? map.PhoneTerminalPlan(floor, page, key) : null;
    }

#if UNITY_EDITOR
    // ---------- The autopilot (Editor only) ----------

    // Terminals whose rows are in; the reception's row; how many terminals were checked a floor (at most AutoTerminalRowsPerFloor).
    readonly HashSet<FrontRoomsTerminalScreen> autoTermChecked = new HashSet<FrontRoomsTerminalScreen>();
    bool autoTermReceptionRow, autoTermArgsRead, autoTermReadWanted, autoTermReadDone;
    int autoTermFloor = -1, autoTermFloorRows;
    const int AutoTerminalRowsPerFloor = 4;

    // -autopilotOfficeTerminal: the whole read, once a run.
    enum AutoTermRead { Wait, Placed, Opening, Menu, Page, Closing }
    AutoTermRead autoTermStep;
    float autoTermClock, autoTermPageSeconds, autoTermPressAt;
    FrontRoomsMapWorld.OfficeTerminal autoTermTarget;
    Vector3 autoTermBackFeet;
    float autoTermBackYaw, autoTermBackPitch;
    bool autoTermHeldRelay, autoTermEarlyStore;
    string autoTermKey;

    void AutoTerminalTick()
    {
        if (!autoTermArgsRead)
        {
            autoTermArgsRead = true;
            autoTermReadWanted = Array.IndexOf(Environment.GetCommandLineArgs(), "-autopilotOfficeTerminal") >= 0;
            if (autoTermReadWanted) Log("AUTOPILOT OFFICE TERMINAL on · after floor 1's reception, one terminal's FLOOR PLAN read through the close-up (the walker placed at its stand by tools)");
        }
        if (autoFinished || map == null || playerRoot == null) return;
        if (floor != autoTermFloor)
        {
            autoTermFloor = floor;
            autoTermFloorRows = 0;
        }
        AutoTerminalReceptionRow();
        if (phase == Phase.Playing && autoTermStep == AutoTermRead.Wait) AutoTerminalRows();
        if (autoTermReadWanted && !autoTermReadDone) AutoTerminalRead();
    }

    // Floor 1's reception: its VISITOR REGISTER never offers FLOOR PLAN while the hook is set (教程设计's R1).
    void AutoTerminalReceptionRow()
    {
        if (autoTermReceptionRow || floor != 1 || FrontRoomsTerminalPlan.Source == null) return;
        var t = map.ReceptionTerminal;
        if (t == null || t.Machine == null) return;
        autoTermReceptionRow = true;
        AutoStationCheck(!t.OffersFloorPlan && !t.Machine.PlanOffered && t.Machine.PlanItem < 0,
            "office terminal: the reception's VISITOR REGISTER offers no FLOOR PLAN with the hook set (OffersFloorPlan " + t.OffersFloorPlan + ", MAIN's item " + t.Machine.PlanItem
            + ", " + t.Machine.ItemCount + " items; 教程设计's R1)");
    }

    // Every office terminal the run sees ready (its READ target made, readable), up to AutoTerminalRowsPerFloor a floor.
    void AutoTerminalRows()
    {
        if (autoTermFloorRows >= AutoTerminalRowsPerFloor) return;
        var list = map.OfficeTerminalsNow;
        for (var i = 0; i < list.Count && autoTermFloorRows < AutoTerminalRowsPerFloor; i++)
        {
            var o = list[i];
            if (o == null || o.screen == null || autoTermChecked.Contains(o.screen) || o.screen.ReadTarget == null || !o.screen.Readable) continue;
            autoTermChecked.Add(o.screen);
            autoTermFloorRows++;
            AutoTerminalRow(o);
        }
    }

    // One terminal's row: MAIN offers FLOOR PLAN; the hook's plan (YOU ARE HERE at the reader's cell, facing the screen, a route
    // from it); the page drawn (YOU ARE HERE's mark, the goal's word on the page or the arrow and word at the edge the route leaves
    // by); READ from the stand (the registry's Find on the ray from a standing eye there, the glass in line of sight).
    void AutoTerminalRow(FrontRoomsMapWorld.OfficeTerminal o)
    {
        var t = o.screen;
        var why = new List<string>();
        var offered = t.OffersFloorPlan && t.Machine != null && t.Machine.PlanOffered && t.Machine.PlanItem >= 0;
        if (!offered) why.Add("MAIN does not offer FLOOR PLAN");
        var plan = TerminalPlanFor(t);
        string planText = "no plan";
        var facts = default(FrontRoomsTerminalPlan.PageFacts);
        if (plan == null) why.Add("the hook gave no plan");
        else
        {
            if (plan.here != o.cell) why.Add("YOU ARE HERE " + plan.here + " is not the reader's cell " + o.cell);
            if (plan.facing != o.dir) why.Add("facing " + TerminalFacingName(plan.facing) + ", the screen is to the " + TerminalFacingName(o.dir));
            if (!plan.Shown(plan.here)) why.Add("YOU ARE HERE's cell not shown");
            if (plan.routeCount < 1 || plan.route[0] != plan.here) why.Add("the route does not start at YOU ARE HERE");
            if (plan.goal == FrontRoomsTerminalPlan.GoalKind.None) why.Add("no goal (no route field)");
            else if (plan.routeCount < 2 && plan.goalCell != plan.here) why.Add("a route of " + plan.routeCount + " cell(s)");
            var g = new FrontRoomsTerminalGrid(FrontRoomsTerminalFace.Current);
            g.Clear(0);
            facts = plan.DrawPage(g, plan.goal == FrontRoomsTerminalPlan.GoalKind.Station ? "DESK" : "EXIT", 1, 2, null);
            var hereMark = g.Glyph(FrontRoomsTerminalPlan.MarkCol(FrontRoomsTerminalPlan.HereCol), FrontRoomsTerminalPlan.InsideRow(FrontRoomsTerminalPlan.HereRow));
            if (hereMark != 0xFE && !(facts.goalOnPage && plan.goalCell == plan.here)) why.Add("no YOU ARE HERE mark on the page");
            if (plan.goal != FrontRoomsTerminalPlan.GoalKind.None && !facts.goalOnPage && facts.edge < 0) why.Add("neither the goal's word nor the edge's arrow on the page");
            planText = "YOU ARE HERE " + plan.here + " facing " + TerminalFacingName(plan.facing) + ", route " + plan.routeCount + " cells to the " + plan.goal + " " + plan.goalCell
                + (facts.goalOnPage ? " (on the page" : " (leaves the page by " + (facts.edge >= 0 ? new[] { "the top", "the right", "the bottom", "the left" }[facts.edge] : "no edge"))
                + (facts.routed ? ", routed)" : ", not routed)");
        }
        var read = AutoTerminalReadFrom(t, out var readText);
        if (!read) why.Add(readText);
        AutoStationCheck(why.Count == 0, "office terminal in zone " + o.zone + " (set " + t.ContentKey + (o.dealt ? ", dealt" : ", its first pick: not live yet") + "): FLOOR PLAN on MAIN (item "
            + (t.Machine != null ? t.Machine.PlanItem : -1) + "); "
            + planText + "; " + readText + (why.Count > 0 ? " - " + string.Join("; ", why.ToArray()) : ""));
    }

    // READ from the reading stand: a standing eye OfficeTerminalReaderMetres in front of the glass finds the terminal's READ target on
    // the ray to the screen's centre within its reach and angle, and nothing but the monitor stands between them.
    bool AutoTerminalReadFrom(FrontRoomsTerminalScreen t, out string text)
    {
        var target = t.ReadTarget;
        if (target == null) { text = "no READ target"; return false; }
        var face = target.Face;
        var normal = face.rotation * Vector3.forward;
        var feet = face.position + normal * FrontRoomsMapWorld.OfficeTerminalReaderMetres;
        feet.y = map.CellCenter(map.CellOf(feet)).y;
        var eye = feet + Vector3.up * EyeHeight;
        var to = face.position - eye;
        var ray = new Ray(eye, to.normalized);
        var found = FrontRoomsInspect.Find(ray, to.magnitude + .5f, out var hit) && hit == target;
        var blocked = "";
        var hits = Physics.RaycastAll(ray, to.magnitude - .02f, ~0, QueryTriggerInteraction.Ignore);
        foreach (var h in hits)
            if (h.collider != null && !h.collider.transform.IsChildOf(t.transform) && (playerRoot == null || !h.collider.transform.IsChildOf(playerRoot))
                && (hunter == null || !h.collider.transform.IsChildOf(hunter)))
                blocked = h.collider.name;
        var angle = Vector3.Angle(normal, eye - face.position);
        text = "READ from the stand (eye " + AutoF(to.magnitude) + " m from the glass, " + AutoF(angle, "0") + " deg off its normal): " + (found ? "found" : "not found")
            + (blocked.Length > 0 ? ", blocked by " + blocked : ", the glass in sight");
        return found && blocked.Length == 0;
    }

    // -autopilotOfficeTerminal: the whole read through the close-up, once, on the first ready office terminal after floor 1's reception.
    void AutoTerminalRead()
    {
        autoTermClock += Time.unscaledDeltaTime;
        switch (autoTermStep)
        {
            case AutoTermRead.Wait:
                {
                    if (phase != Phase.Playing || !FrontRoomsPhoneLink.Present || (map.ReceptionSignInOn && !map.ReceptionSignedIn) || FrontRoomsTerminalPlan.Source == null) return;
                    if (relay != null && (relay.State == HunterState.Chase || relay.WarnStage > 0)) return;
                    var list = map.OfficeTerminalsNow;
                    for (var i = 0; i < list.Count; i++)
                    {
                        var o = list[i];
                        if (o == null || o.screen == null || o.screen.ReadTarget == null || !o.screen.Readable) continue;
                        autoTermTarget = o;
                        break;
                    }
                    if (autoTermTarget == null) return;
                    var face = autoTermTarget.screen.ReadTarget.Face;
                    var normal = face.rotation * Vector3.forward;
                    var feet = face.position + normal * FrontRoomsMapWorld.OfficeTerminalReaderMetres;
                    feet.y = map.CellCenter(map.CellOf(feet)).y;
                    autoTermBackFeet = playerRoot.position;
                    autoTermBackYaw = yaw;
                    autoTermBackPitch = pitch;
                    if (relay != null && !relay.HeldForTools) { relay.HeldForTools = true; autoTermHeldRelay = true; }
                    playerBody.enabled = false;
                    playerRoot.position = feet;
                    playerBody.enabled = true;
                    Physics.SyncTransforms();
                    var flat = -normal;
                    flat.y = 0f;
                    yaw = Mathf.Atan2(flat.x, flat.z) * Mathf.Rad2Deg;
                    var eye = feet + Vector3.up * EyeHeight;
                    pitch = Mathf.Atan2(eye.y - face.position.y, Mathf.Max(.05f, Vector3.Distance(new Vector3(eye.x, 0f, eye.z), new Vector3(face.position.x, 0f, face.position.z)))) * Mathf.Rad2Deg;
                    Log("AUTOPILOT OFFICE TERMINAL the walker placed by tools at the stand of zone " + autoTermTarget.zone + "'s terminal (" + AutoF(Vector3.Distance(autoTermBackFeet, feet), "0.0") + " m from where it walked)");
                    AutoTermNext(AutoTermRead.Placed);
                    return;
                }
            case AutoTermRead.Placed:
                {
                    if (autoTermClock < .1f) return;
                    var t = autoTermTarget != null ? autoTermTarget.screen : null;
                    if (t == null || t.ReadTarget == null) { AutoTermFail("the terminal went before its read"); return; }
                    var read = AutoTerminalReadFrom(t, out var readText);
                    var can = FrontRoomsInspect.CanOpen(t.ReadTarget, rig);
                    if (!read || !can) { AutoTermFail("READ at the stand: " + readText + ", the close-up " + (can ? "solves" : "does not solve") + " from the eye"); return; }
                    BeginInspect(t.ReadTarget);
                    if (!InspectingNow) { AutoTermFail("E on READ opened no close-up (" + readText + ")"); return; }
                    AutoStationCheck(true, "office terminal read (-autopilotOfficeTerminal): " + readText + "; E opened the close-up");
                    AutoTermNext(AutoTermRead.Opening);
                    return;
                }
            case AutoTermRead.Opening:
                {
                    var t = autoTermTarget != null ? autoTermTarget.screen : null;
                    if (t == null) { AutoTermFail("the terminal went in its close-up"); return; }
                    if (t.Reading && t.Machine != null && t.Machine.IsOpen && autoTermClock > FrontRoomsTerminal.OpenLockout + .3f)
                    {
                        autoTermPressAt = 0f;
                        AutoTermNext(AutoTermRead.Menu);
                    }
                    else if (autoTermClock > 6f) AutoTermFail("the terminal's close-up never opened its program (reading " + t.Reading + ")");
                    return;
                }
            case AutoTermRead.Menu:
                {
                    var t = autoTermTarget != null ? autoTermTarget.screen : null;
                    var m = t != null ? t.Machine : null;
                    if (m == null || !t.Reading) { AutoTermFail("the close-up shut on MAIN"); return; }
                    if (m.Panel == TerminalPanel.Plan)
                    {
                        autoTermPageSeconds = 0f;
                        autoTermEarlyStore = false;
                        autoTermKey = m.Plan != null ? TerminalPlanKey(m.Plan) : null;
                        var p = m.Plan;
                        AutoStationCheck(p != null && p.here == autoTermTarget.cell && p.routeCount >= 1 && phonePlanStored.Contains(autoTermKey ?? "") == false,
                            "office terminal read: FLOOR PLAN opened from MAIN (item " + m.PlanItem + ") with " + (p == null ? "no plan" : "YOU ARE HERE " + p.here + " (the reader's cell "
                            + autoTermTarget.cell + "), a route of " + p.routeCount + " cells to the " + p.goal + " " + p.goalCell) + "; not on the phone at the opening");
                        AutoTermNext(AutoTermRead.Page);
                        return;
                    }
                    if (autoTermClock > 8f) { AutoTermFail("MAIN's bar never reached FLOOR PLAN (bar " + m.Bar + ", its item " + m.PlanItem + ", panel " + m.Panel + ")"); return; }
                    if (autoTermClock < autoTermPressAt) return;
                    autoTermPressAt = autoTermClock + .45f;
                    if (m.Panel != TerminalPanel.Main) t.Press(TerminalVerb.Cancel);
                    else if (m.PlanItem < 0) AutoTermFail("MAIN offers no FLOOR PLAN");
                    else if (m.Bar < m.PlanItem) t.Press(TerminalVerb.Down);
                    else if (m.Bar > m.PlanItem) t.Press(TerminalVerb.Up);
                    else t.Press(TerminalVerb.Select);
                    return;
                }
            case AutoTermRead.Page:
                {
                    var t = autoTermTarget != null ? autoTermTarget.screen : null;
                    var m = t != null ? t.Machine : null;
                    if (m == null || !t.Reading || m.Panel != TerminalPanel.Plan) { AutoTermFail("the FLOOR PLAN page shut after " + AutoF(autoTermPageSeconds, "0.0") + " s"); return; }
                    autoTermPageSeconds += FrontRoomsInspect.Dt;
                    var stored = autoTermKey != null && phonePlanStored.Contains(autoTermKey);
                    if (stored && autoTermPageSeconds < FrontRoomsPhoneLink.PlanReadSeconds - .1f) autoTermEarlyStore = true;
                    if (autoTermPageSeconds < FrontRoomsPhoneLink.PlanReadSeconds + .5f) return;
                    var rec = FrontRoomsPhone.Records.Floor(floor);
                    var page = m.Plan;
                    var held = rec != null && rec.HasPlan && rec.HasYouAreHere && page != null && rec.YouAreHere == page.here && rec.Route.Count > 0 && rec.Route[0] == page.here;
                    var happened = FrontRoomsPhone.Records.HasHappened("plan:" + floor.ToString(CultureInfo.InvariantCulture));
                    AutoStationCheck(stored && !autoTermEarlyStore && held && happened && PhoneChipOffered,
                        "office terminal read: stored on the phone at " + FrontRoomsPhoneLink.PlanReadSeconds.ToString("0", CultureInfo.InvariantCulture) + " s of the page open, not before ("
                        + (autoTermEarlyStore ? "stored EARLY" : "not before") + "; " + (stored ? "stored" : "NOT stored") + " by " + AutoF(autoTermPageSeconds, "0.0") + " s); the phone's floor "
                        + floor + " holds YOU ARE HERE " + (rec != null && rec.HasYouAreHere ? rec.YouAreHere.ToString() : "-") + " and a route of " + (rec != null ? rec.Route.Count : 0)
                        + " cells; plan:" + floor + " happened " + happened + "; PH3 offered " + PhoneChipOffered);
                    EndInspect(false);
                    AutoTermNext(AutoTermRead.Closing);
                    return;
                }
            case AutoTermRead.Closing:
                {
                    if (phase != Phase.Playing && autoTermClock < 3f) return;
                    var t = autoTermTarget != null ? autoTermTarget.screen : null;
                    AutoStationCheck(phase == Phase.Playing && (t == null || !t.Reading), "office terminal read: the close-up shut (phase " + phase + ", reading " + (t != null && t.Reading) + ")");
                    AutoTermDone();
                    return;
                }
        }
    }

    void AutoTermNext(AutoTermRead step)
    {
        autoTermStep = step;
        autoTermClock = 0f;
    }

    void AutoTermFail(string why)
    {
        AutoStationCheck(false, "office terminal read (-autopilotOfficeTerminal): " + why);
        if (InspectingNow) EndInspect(false);
        AutoTermDone();
    }

    // The walker back where it walked, the Relay let go if this check held it; a run with no other scenario ends here.
    void AutoTermDone()
    {
        autoTermReadDone = true;
        autoTermStep = AutoTermRead.Wait;
        if (playerRoot != null && playerBody != null && autoTermTarget != null)
        {
            playerBody.enabled = false;
            playerRoot.position = autoTermBackFeet;
            playerBody.enabled = true;
            Physics.SyncTransforms();
            yaw = autoTermBackYaw;
            pitch = autoTermBackPitch;
            autoLastPosition = autoTermBackFeet;
        }
        if (autoTermHeldRelay && relay != null) relay.HeldForTools = false;
        autoTermHeldRelay = false;
        if (!autoExitWanted && !toolRouteOn && !autoBaseline) AutopilotFinish("the office terminal's read is done (-autopilotOfficeTerminal)");
    }
#endif
}
