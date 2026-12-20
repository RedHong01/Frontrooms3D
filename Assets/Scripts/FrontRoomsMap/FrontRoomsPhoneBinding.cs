using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The player phone's binding (关卡设计, 2026-12-03): the map's side (FrontRoomsPhoneLink, FrontRoomsMapWorld.Phone.cs,
/// FrontRooms3DGame.Phone.cs) meets 交互设计's phone (FrontRoomsPhone, Assets/Scripts/Input/Phone; research/interaction/phone/
/// CONTRACT.md; the core landed 12-03 23:05). Before the first scene loads it
/// - turns the phone on for map runs (FrontRoomsPhone.Enabled, off until this binding: a phone that nothing could charge, file
///   or store to would drain to dead with nothing to show; desktop -phoneOff still wins, and a test that clears it before a
///   run starts gets a run with no phone),
/// - makes FrontRoomsPhone the bridge's phone (FrontRoomsPhoneLink.Phone; Present follows FrontRoomsPhone.Active),
/// - sets A75's start charge (FrontRoomsPhoneLink.StartCharge01: 105 raised seconds; 10_spec.md sec. 10.1),
/// - hands A67's gate to the phone (FrontRoomsPhone.ReaderMayOpen: the game's standing-still answer) and takes its hold
///   (FrontRoomsPhone.HostHoldsWorld: the game holds the world while the reader is open, FrontRooms3DGame.Phone.cs),
/// - raises the phone's events on the bridge, where the map side hears them (the noises, marks, events and playtest rows).
/// The bridge's types become the phone's here: one cell, plan, mark, document or event at a time, nothing kept.
/// Rule 11: nothing here reads the Relay.
/// </summary>
public sealed class FrontRoomsPhoneBinding : FrontRoomsPhoneLink.IPhone
{
    static FrontRoomsPhoneBinding bound;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void Bind()
    {
        FrontRoomsPhone.Enabled = true;
        FrontRoomsPhone.StartCharge01 = FrontRoomsPhoneLink.StartCharge01;
        FrontRoomsPhone.ReaderMayOpen = ReaderMayOpen;
        FrontRoomsPhone.HostHoldsWorld = true;
        if (bound == null) bound = new FrontRoomsPhoneBinding();
        FrontRoomsPhoneLink.Phone = bound;
        // Removed first, so a second load (the editor without a domain reload) never hears an event twice.
        FrontRoomsPhone.RaiseStarted -= FrontRoomsPhoneLink.OnRaiseStarted;
        FrontRoomsPhone.RaiseStarted += FrontRoomsPhoneLink.OnRaiseStarted;
        FrontRoomsPhone.SegmentLost -= FrontRoomsPhoneLink.OnSegmentLost;
        FrontRoomsPhone.SegmentLost += FrontRoomsPhoneLink.OnSegmentLost;
        FrontRoomsPhone.LowWarning -= FrontRoomsPhoneLink.OnLowWarning;
        FrontRoomsPhone.LowWarning += FrontRoomsPhoneLink.OnLowWarning;
        FrontRoomsPhone.Died -= FrontRoomsPhoneLink.OnDied;
        FrontRoomsPhone.Died += FrontRoomsPhoneLink.OnDied;
        FrontRoomsPhone.DockedAt -= FrontRoomsPhoneLink.OnDocked;
        FrontRoomsPhone.DockedAt += FrontRoomsPhoneLink.OnDocked;
        FrontRoomsPhone.Undocked -= FrontRoomsPhoneLink.OnUndocked;
        FrontRoomsPhone.Undocked += FrontRoomsPhoneLink.OnUndocked;
        FrontRoomsPhone.ChargeFull -= FrontRoomsPhoneLink.OnChargeFull;
        FrontRoomsPhone.ChargeFull += FrontRoomsPhoneLink.OnChargeFull;
        FrontRoomsPhone.ReaderChanged -= FrontRoomsPhoneLink.OnReaderChanged;
        FrontRoomsPhone.ReaderChanged += FrontRoomsPhoneLink.OnReaderChanged;
        FrontRoomsPhone.ScreenChanged -= OnScreenChanged;
        FrontRoomsPhone.ScreenChanged += OnScreenChanged;
        FrontRoomsPhone.Filed -= FrontRoomsPhoneLink.OnFiled;
        FrontRoomsPhone.Filed += FrontRoomsPhoneLink.OnFiled;
    }

    static bool ReaderMayOpen() => FrontRoomsPhoneLink.ReaderMayOpen;

    /// <summary>The page shown, "Map", "Notes" or "Documents", on the bridge (交互设计 12-03: the page enum is FrontRoomsPhonePage;
    /// FrontRoomsPhoneScreen is 游戏视觉's in-world screen panel).</summary>
    static void OnScreenChanged(FrontRoomsPhonePage page) => FrontRoomsPhoneLink.OnScreenChanged(page.ToString());

    // ---------- State (CONTRACT sec. 2) ----------

    public bool Active => FrontRoomsPhone.Active;
    public bool Raised => FrontRoomsPhone.Raised;
    public bool Up => FrontRoomsPhone.Current == FrontRoomsPhone.Pose.Up;
    public bool Docked => FrontRoomsPhone.Docked;
    public bool HasCharger => FrontRoomsPhone.HasCharger;
    public bool CanDock => FrontRoomsPhone.CanDock;
    public bool Dead => FrontRoomsPhone.Dead;
    public bool ReaderOpen => FrontRoomsPhone.ReaderOpen;
    public float Charge01 => FrontRoomsPhone.Charge01;
    public Vector3 DockPoint => FrontRoomsPhone.DockPoint;
    public Vector3 DockNormal => FrontRoomsPhone.DockNormal;
    public float Lift => FrontRoomsPhone.Lift;
    public Rect BodyRect => FrontRoomsPhone.BodyRect;
    public string KeyName => FrontRoomsPhone.KeyName;
    public string PadName => FrontRoomsPhone.PadName;

    // ---------- Calls (CONTRACT sec. 4) ----------

    public void GiveCharger() => FrontRoomsPhone.GiveCharger();
    public void Dock(Vector3 point, Vector3 normal) => FrontRoomsPhone.Dock(point, normal);
    public void Grab() => FrontRoomsPhone.Grab();

    /// <summary>PH3: the phone's input in a stored plan's close-up (the game has ended the close-up first).</summary>
    public void RaiseOnMap(int floor) => FrontRoomsPhone.RaiseOnMap(floor);

    /// <summary>
    /// A plan read. The phone's Records gather the papers of a floor (交互设计 12-03): cells, exits and stairs add up; the route
    /// (and whether it runs on) and YOU ARE HERE are the latest paper's that prints one; a field a paper does not have (null or
    /// empty) leaves what earlier papers showed. So a landing copy (schematic: no cells, route or EXIT) adds only its YOU ARE
    /// HERE and STAIR A.
    /// </summary>
    public void StorePlan(FrontRoomsPhoneLink.Plan p)
    {
        FrontRoomsPhone.Records.StorePlan(new FrontRoomsPhonePlan
        {
            floor = p.floor,
            cells = Cells(p.cells),
            route = p.route,
            routeContinues = p.routeContinues,
            exits = p.exits,
            stairs = p.stairs,
            youAreHere = p.youAreHere,
            hasYouAreHere = p.hasYouAreHere,
            source = p.source,
            // TW5 (交互设计, 2026-12-19, on 关卡设计's OK): a terminal stored it, so the legend says PLAN STORED, not PLAN YOU READ
            stored = p.kind == FrontRoomsPhoneLink.PlanKind.Terminal || p.kind == FrontRoomsPhoneLink.PlanKind.Reception,
        });
    }

    public void EnterRoom(int floor, GridCoord room, string name, FrontRoomsPhoneLink.Cell[] cells) =>
        FrontRoomsPhone.Records.EnterRoom(floor, room, name, Cells(cells));

    public void AddMark(int floor, FrontRoomsPhoneLink.Mark kind, GridCoord cell) => FrontRoomsPhone.Records.AddMark(floor, MarkOf(kind), cell);

    public void FileDocument(FrontRoomsPhoneLink.Document d)
    {
        FrontRoomsPhone.Records.FileDocument(new FrontRoomsPhoneDocument
        {
            id = d.id,
            kind = d.kind == FrontRoomsPhoneLink.DocumentKind.Plan ? FrontRoomsPhoneDocKind.Plan
                : d.kind == FrontRoomsPhoneLink.DocumentKind.Terminal ? FrontRoomsPhoneDocKind.Terminal : FrontRoomsPhoneDocKind.Memo,
            title = d.title,
            body = d.body,
            floor = d.floor,
            room = d.room,
            roomName = d.roomName,
            note = d.note,
            noteUse = d.noteUse,
        });
    }

    public void Happened(string condition) => FrontRoomsPhone.Records.Happened(condition);

    /// <summary>信息设计's A/B look (PHONE_SCREEN_SPEC.md sec. 2.2): the room the phone is in is dark by its lamps' modes
    /// (交互设计 kept the name, 12-03 23:12).</summary>
    public void SetRoomDark(bool dark) => FrontRoomsPhone.RoomDark = dark;

    public void PlayEvent(FrontRoomsPhoneLink.PhoneEvent e, float seconds, string text) =>
        FrontRoomsPhone.PlayEvent(e == FrontRoomsPhoneLink.PhoneEvent.DateWrong ? FrontRoomsPhoneEvent.DateWrong
            : e == FrontRoomsPhoneLink.PhoneEvent.PlanGarbled ? FrontRoomsPhoneEvent.PlanGarbled : FrontRoomsPhoneEvent.ForeignNote, seconds, text);

    // ---------- Types ----------

    static FrontRoomsPhoneCell[] Cells(FrontRoomsPhoneLink.Cell[] cells)
    {
        if (cells == null) return null;
        var o = new FrontRoomsPhoneCell[cells.Length];
        for (var i = 0; i < cells.Length; i++)
        {
            var c = cells[i];
            o[i] = new FrontRoomsPhoneCell(c.cell, c.room, c.east, c.north, c.west, c.south);
        }
        return o;
    }

    static FrontRoomsPhoneMark MarkOf(FrontRoomsPhoneLink.Mark kind)
    {
        switch (kind)
        {
            case FrontRoomsPhoneLink.Mark.LockedDoor: return FrontRoomsPhoneMark.LockedDoor;
            case FrontRoomsPhoneLink.Mark.Exit: return FrontRoomsPhoneMark.Exit;
            case FrontRoomsPhoneLink.Mark.StairDoor: return FrontRoomsPhoneMark.StairDoor;
            case FrontRoomsPhoneLink.Mark.Station: return FrontRoomsPhoneMark.Station;
            default: return FrontRoomsPhoneMark.DocumentSource;
        }
    }
}
