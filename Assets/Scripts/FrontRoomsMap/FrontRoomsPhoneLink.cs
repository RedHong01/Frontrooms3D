using System;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The map's side of the player phone (system_design/player_phone.md, A64-A75; 交互设计's research/interaction/phone/CONTRACT.md,
/// 16de381d; 叙事设计's research/narrative/97_player_phone.md sec. 4-6; 关卡设计's part: research/outlets/10_spec.md sec. 10 and
/// MAP_GENERATION.md "The player phone on the map").
/// The phone is 交互设计's (FrontRoomsPhone: state, battery, dock, memory, screen). The map tells it what the player found (rooms
/// entered, plans read and filed, marks for things seen, conditions that happened, the five phone events) and hosts its world
/// pieces (outlets as docks, the charging set as a pick-up, the three noises, the reading pause). This bridge is the one place
/// the two meet, so the map side lands and plays before the phone's code: until a binding sets <see cref="Phone"/>, every read
/// here is false or zero and every call does nothing, and the game plays as before. The binding (FrontRoomsPhoneBinding, landed
/// after FrontRoomsPhone) adapts FrontRoomsPhone to <see cref="IPhone"/>, raises the phone's events below and hands the phone
/// A75's start charge and A67's gate and hold.
/// Rule 11: nothing here reads, shows or varies with the Relay; the noises go out to it, nothing comes back.
/// </summary>
public static class FrontRoomsPhoneLink
{
    /// <summary>What the map reads of the phone (CONTRACT sec. 2) and the calls it makes (sec. 4), in the contract's names.</summary>
    public interface IPhone
    {
        /// <summary>The phone runs in this map run (made at MapRunStarted, gone at MapRunEnded; off with -phoneOff).</summary>
        bool Active { get; }
        bool Raised { get; }
        /// <summary>Pose Up: fully raised (not Raising).</summary>
        bool Up { get; }
        bool Docked { get; }
        bool HasCharger { get; }
        bool CanDock { get; }
        bool Dead { get; }
        bool ReaderOpen { get; }
        float Charge01 { get; }
        Vector3 DockPoint { get; }
        Vector3 DockNormal { get; }
        /// <summary>0..1, the drawn phone's rise (0.35 s up, 0.15 s down).</summary>
        float Lift { get; }
        /// <summary>Where the raised phone's whole body draws at Lift 1: screen pixels, bottom-left origin.</summary>
        Rect BodyRect { get; }
        /// <summary>The raise input's names for a prompt that names it (CONTRACT: the key, TAB; the pad's button, RB).</summary>
        string KeyName { get; }
        string PadName { get; }
        void GiveCharger();
        void Dock(Vector3 point, Vector3 normal);
        void Grab();
        void StorePlan(Plan p);
        void EnterRoom(int floor, GridCoord room, string name, Cell[] cells);
        void AddMark(int floor, Mark kind, GridCoord cell);
        void FileDocument(Document d);
        void Happened(string condition);
        void PlayEvent(PhoneEvent e, float seconds, string text);
        /// <summary>The room the phone is in is dark (信息设计's look B) or lit (look A): see <see cref="SetRoomDark"/>.</summary>
        void SetRoomDark(bool dark);
        /// <summary>PH3: the phone rises on the Map at <paramref name="floor"/> (see <see cref="RaiseOnMap"/>).</summary>
        void RaiseOnMap(int floor);
    }

    /// <summary>The phone: set by the binding before the first scene loads; <see cref="Present"/> says whether it runs now.</summary>
    public static IPhone Phone;

    // ---------- The issue (Red 2026-12-09: the phone is handed out at the reception's terminal, never carried in) ----------

    /// <summary>
    /// The run's phone waits in the reception's cradle (Red 2026-12-09, chat 钥匙箱逻辑设计: the terminal at the security desk is
    /// "最开始获得手机的station"; MAP_GENERATION.md "Reception gate"). Set by the game before MapRunStarted (HoldIssue) when
    /// floor 1's reception issues the phone; while it is set the phone's host is not made at MapRunStarted (FrontRoomsPhoneHost
    /// waits for <see cref="IssueReleased"/>), so <see cref="Present"/> stays false and every call here does nothing, as in a
    /// build without the phone. The take from the cradle (FrontRoomsMapWorld.TakeIssuedPhone) releases it.
    /// </summary>
    public static bool IssueHeld { get; private set; }

    /// <summary>The phone was taken from the reception's cradle: the host is made now (FrontRoomsPhoneHost), so Present is true from here on.</summary>
    public static event Action IssueReleased;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetIssue()
    {
        IssueHeld = false;
        IssueReleased = null;
    }

    /// <summary>The game, at each run's start before MapRunStarted: true when the reception will hand the phone out (floor 1 with
    /// the reception doors and the sign-in), false for every other run. Held, a new run never inherits an old release.</summary>
    public static void HoldIssue(bool held) => IssueHeld = held;

    /// <summary>The phone leaves its cradle: the hold ends and IssueReleased is raised once (nothing when it was not held).</summary>
    public static void ReleaseIssue()
    {
        if (!IssueHeld) return;
        IssueHeld = false;
        IssueReleased?.Invoke();
    }

    /// <summary>The phone is in this build and runs in this map run.</summary>
    public static bool Present => Phone != null && Phone.Active;
    public static bool Raised => Present && Phone.Raised;
    public static bool Up => Present && Phone.Up;
    public static bool Docked => Present && Phone.Docked;
    public static bool HasCharger => Present && Phone.HasCharger;
    public static bool CanDock => Present && Phone.CanDock;
    public static bool Dead => Present && Phone.Dead;
    public static bool ReaderOpen => Present && Phone.ReaderOpen;
    public static float Charge01 => Present ? Phone.Charge01 : 0f;
    public static Vector3 DockPoint => Present ? Phone.DockPoint : Vector3.zero;
    public static Vector3 DockNormal => Present ? Phone.DockNormal : Vector3.forward;
    public static float Lift => Present ? Mathf.Clamp01(Phone.Lift) : 0f;
    public static Rect BodyRect => Present ? Phone.BodyRect : default(Rect);
    /// <summary>The raise input as the phone names it, the key (TAB) and the pad's button (RB, by pad family); null with no phone.</summary>
    public static string KeyName => Present ? Phone.KeyName : null;
    public static string PadName => Present ? Phone.PadName : null;

    // ---------- Numbers (A70, A75; spec sec. 9 and 12; 10_spec.md sec. 10) ----------

    /// <summary>A full phone: 240 s of raised time (CONTRACT sec. 5).</summary>
    public const float FullSeconds = 240f;
    /// <summary>A75 (关卡设计, 2026-12-03, after 教程设计's 40_phone_teaching.md sec. 3.2): half on the gauge, 105 s of raised time.</summary>
    public const float StartSeconds = 105f;
    /// <summary>The binding sets FrontRoomsPhone.StartCharge01 to this before the first scene loads: 0.4375 (4 of 8 segments lit, the
    /// fourth half spent).</summary>
    public const float StartCharge01 = StartSeconds / FullSeconds;
    /// <summary>A70: the dock's click (+1 Attention), the hum while docked (0), the low-battery beep (+1). Metres before the tier's hearing.</summary>
    public const float DockClickMetres = 3f, HumMetres = 3f, LowBeepMetres = 6f;
    /// <summary>The hum is heard as one noise every HumEverySeconds of running world while docked.</summary>
    public const float HumEverySeconds = 2f;
    /// <summary>A plan is stored once its close-up has been open this long in all on the floor (the reception gate's count, Red's D1).</summary>
    public const float PlanReadSeconds = 5f;
    /// <summary>A plan's close-up open at least this long files its document when it shuts (shorter is a glance).</summary>
    public const float DocumentReadSeconds = 1f;
    /// <summary>A67: a full-screen document opens only while the player stands still: under StillSpeed m/s for StillSeconds.</summary>
    public const float StillSpeed = .25f, StillSeconds = .15f;
    /// <summary>An outlet docks when it lies within the USE reach, at most DockRayOff metres off the look ray.</summary>
    public const float DockRayOff = .35f;

    /// <summary>
    /// PH6 (教程设计's 40_phone_teaching.md sec. 5; 叙事设计 signed the words, 97 sec. 3.2): an outlet aimed without the charging set
    /// says NO CHARGER, from the same aim as CHARGE PHONE: the dot and the words, no glyph and no touch USE; E does nothing and
    /// posts no noise (FrontRoomsMapWorld.Phone.cs). On since 系统设计 ruled its grammar row (12-04,
    /// research/computer_ui/30_crosshair_grammar.md sec. 2); false brings back the outlet that says nothing.
    /// </summary>
    public static bool NoChargerRefusal = true;

    /// <summary>
    /// A67: whether a full-screen document may open now (the game sets it every frame: a map run in play, no shot or climb, the
    /// player standing still). The binding hands it to the phone (FrontRoomsPhone.ReaderMayOpen), which asks it before it opens
    /// the reader and shows STAND STILL TO READ when false; the game holds the world while <see cref="ReaderOpen"/>
    /// (FrontRooms3DGame.Phone.cs; the binding sets FrontRoomsPhone.HostHoldsWorld).
    /// </summary>
    public static bool ReaderMayOpen { get; private set; }

    /// <summary>The game's per-frame answer to <see cref="ReaderMayOpen"/>.</summary>
    public static void SetReaderMayOpen(bool may) => ReaderMayOpen = may;

    // ---------- What the map gives the phone (CONTRACT sec. 4's records, in the bridge's own types) ----------

    /// <summary>One cell as the phone draws it: the cell, the room it belongs to (that room's id) and its four edges.</summary>
    public struct Cell
    {
        public GridCoord cell, room;
        public EdgeKind east, north, west, south;
    }

    /// <summary>CONTRACT sec. 4's marks. Only for things the player saw.</summary>
    public enum Mark { LockedDoor, Exit, StairDoor, Station, DocumentSource }

    /// <summary>Which plan was read (Terminal: an office terminal's FLOOR PLAN page, N5; FrontRoomsMapWorld.PhoneTerminalPlan).</summary>
    public enum PlanKind { Reception, Station, LostSheet, Landing, Terminal }

    /// <summary>An evacuation plan as read (CONTRACT's FrontRoomsPhonePlan, plus what the binding may use).</summary>
    public sealed class Plan
    {
        public int floor;
        public PlanKind kind;
        /// <summary>What the paper shows, as cells (none for a landing copy: its sheet is a schematic).</summary>
        public Cell[] cells;
        /// <summary>The printed red route, cells in order; routeContinues when it runs on past the paper.</summary>
        public GridCoord[] route;
        public bool routeContinues;
        public GridCoord[] exits, stairs;
        public GridCoord youAreHere;
        public bool hasYouAreHere;
        /// <summary>The plan shows the floor's station (its room, or the route's goal): a plan drawn to scale marks it (Mark.Station).</summary>
        public bool stationShown;
        /// <summary>A schematic sheet (the landing copies): its drawing is not this floor's cells. It carries no cells, route or
        /// EXIT, and the phone's Records keep what earlier papers of the floor showed (an empty field leaves them).</summary>
        public bool schematic;
        /// <summary>The document's id (97 sec. 4.3: plan:n:station, plan:n:landing, plan:n:sheet:k).</summary>
        public string id;
        /// <summary>Log text.</summary>
        public string source;
    }

    /// <summary>CONTRACT's FrontRoomsPhoneDocument kinds.</summary>
    public enum DocumentKind { Plan, Memo, Terminal }

    /// <summary>A page filed into the phone's DOCS and Notes (CONTRACT sec. 4, 叙事设计's 97 sec. 4.3).</summary>
    public struct Document
    {
        public string id;
        public DocumentKind kind;
        public string title, body;
        public int floor;
        public GridCoord room;
        public string roomName;
        /// <summary>One line for Notes, or null; noteUse the condition that strikes it (key:stair:n, stairdoor:n, dock), or null.</summary>
        public string note, noteUse;
    }

    /// <summary>CONTRACT's FrontRoomsPhoneEvent (A73).</summary>
    public enum PhoneEvent { DateWrong, PlanGarbled, ForeignNote }

    public static void StorePlan(Plan p)
    {
        if (p != null && Present) Phone.StorePlan(p);
    }

    public static void EnterRoom(int floor, GridCoord room, string name, Cell[] cells)
    {
        if (Present) Phone.EnterRoom(floor, room, name, cells);
    }

    public static void AddMark(int floor, Mark kind, GridCoord cell)
    {
        if (Present) Phone.AddMark(floor, kind, cell);
    }

    public static void FileDocument(Document d)
    {
        if (Present) Phone.FileDocument(d);
    }

    public static void Happen(string condition)
    {
        if (Present && !string.IsNullOrEmpty(condition)) Phone.Happened(condition);
    }

    public static void PlayEvent(PhoneEvent e, float seconds, string text)
    {
        if (Present) Phone.PlayEvent(e, seconds, text);
    }

    /// <summary>
    /// The room the phone is in is dark by its lamps' modes (信息设计's research/info_type/PHONE_SCREEN_SPEC.md sec. 2.2: the screen
    /// shows look B, lit dots on black; A in a lit room). The game tells it at every room entry, at a dock and an undock (the
    /// docked phone follows its dock's room) and within a second of a lamp mode change (FrontRoomsMapWorld.PhoneRoomDark). Modes
    /// only, never the lamps' levels, so the Relay's dimming never switches the look (rule 11).
    /// </summary>
    public static void SetRoomDark(bool dark)
    {
        if (Present) Phone.SetRoomDark(dark);
    }

    /// <summary>
    /// PH3 (教程设计's research/tutorial/40_phone_teaching.md beat 1.2; CONTRACT sec. 4): the phone's input in a stored plan's
    /// close-up. The game ends the close-up, then calls this: the phone rises (out of the cradle when docked) on the Map at
    /// <paramref name="floor"/>, and a HOLD phone stays up until the input's next press (FrontRooms3DGame.Phone.cs).
    /// </summary>
    public static void RaiseOnMap(int floor)
    {
        if (Present) Phone.RaiseOnMap(floor);
    }

    // ---------- The phone's events (raised by the binding from FrontRoomsPhone's own, CONTRACT sec. 3) ----------

    public static event Action<Vector3, Vector3> PhoneDocked;
    public static event Action<bool> PhoneUndocked;
    public static event Action PhoneLowWarning;
    public static event Action PhoneDied;
    public static event Action PhoneRaiseStarted;
    public static event Action<int> PhoneSegmentLost;
    public static event Action PhoneChargeFull;
    public static event Action<bool> PhoneReaderChanged;
    /// <summary>The page shown: "Map", "Notes" or "Documents" (FrontRoomsPhonePage's names).</summary>
    public static event Action<string> PhoneScreenChanged;
    /// <summary>A document was filed (any filer: the map's plans, 游戏视觉's terminal memos): its id.</summary>
    public static event Action<string> PhoneFiled;

    public static void OnDocked(Vector3 point, Vector3 normal) => PhoneDocked?.Invoke(point, normal);
    public static void OnUndocked(bool walkedAway) => PhoneUndocked?.Invoke(walkedAway);
    public static void OnLowWarning() => PhoneLowWarning?.Invoke();
    public static void OnDied() => PhoneDied?.Invoke();
    public static void OnRaiseStarted() => PhoneRaiseStarted?.Invoke();
    public static void OnSegmentLost(int left) => PhoneSegmentLost?.Invoke(left);
    public static void OnChargeFull() => PhoneChargeFull?.Invoke();
    public static void OnReaderChanged(bool open) => PhoneReaderChanged?.Invoke(open);
    public static void OnScreenChanged(string screen) => PhoneScreenChanged?.Invoke(screen);
    public static void OnFiled(string id) => PhoneFiled?.Invoke(id);
}
