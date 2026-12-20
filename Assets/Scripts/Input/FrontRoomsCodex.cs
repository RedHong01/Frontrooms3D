using System;
using System.Collections.Generic;
using System.Globalization;
using System.Text;
using UnityEngine;

// What a player keeps from run to run (交互设计, 2026-12-17). Red in 总控's chat, 12-17 00:1x, quoting the proposal
// "加跨局保留的东西。最深纪录、手机里的规则图鉴。一个无尽往下走的游戏需要这个。" and then "就这么改": the rules the player
// has learned, which the phone lists on its RULES page, and the deepest floor reached, which the title, the phone and the
// stairwell landings show. Everything else of a run still goes with it.
//
// Saved in PlayerPrefs at each change, under FrontRooms.Codex.* and FrontRooms.Record.*. A clone that enters Play mode
// carries a private productName (RULES 18), so its prefs never touch Red's. Tests call UseMemoryForTests first: nothing is
// read from or written to PlayerPrefs then.
//
// Rule 11: a rule is learned once, from something the player lived through. Nothing here reads or shows the Relay.
//
// TR15 (教程设计's 12-17 review, P0; 总控's chat 12-17 10:0x, Red: "开子对话做最急的 5 条"): each rule is named at the next safe
// moment, never at the moment of the Relay event that taught it. Learn stores a rule at once but holds it from every screen;
// Release lets the held rules out at the next landing, the caught card or the next run's start (FrontRoomsCodexLines says
// them there). The phone's RULES page, its count and its dots show only released rules (ShownCount, UnreadShown).
//
// TW11 and TW13 (教程设计's 12-19 plan, section 3d W2 and D4 as Red ruled it, 19:27 in the zone-look chat 「指向怪物」): the
// two signs of the black and white round the Relay (FrontRoomsWarnLook), each a rule: the flicker means it is near; in the gray
// the wall arrows point to it. FrontRoomsCodexWatch files both from what the look shows.
//
// CS6 (教程设计's row, 12-19; Red: 「暗电路交给 W1 的痕迹」, 「确认 (c)，关掉 territoryShed」): rule 2 moved from the lamps to the
// walls, its words with it. The words say what the walls mean since Red's 12-20 ruling (systems.json A115:
// 「如果是怪物巡逻过的地方的话，可能再回去就没有什么好处了」, then 「只用墙纸提示」): torn walls, it has been through; bare walls,
// nothing left for you. Rules are saved by number, so a machine that learned it shows the new words; Revise gives such a
// machine the rule's dot once, so the player reads them.
//
// TW10 (教程设计's 12-19 plan, section 3d H3; Red 12-19 19:15 「全部按推荐」 in its chat): the hide rule says how hiding works,
// TR22's words signed by 叙事设计 in ten languages (HIDE WHEN IT COMES. named a moment that is already too late). Rules are
// saved by number, so a machine that learned it shows the new words; Revise gives such a machine the rule's dot once.

/// <summary>A rule the player can learn (the phone's RULES page). Saved by number: append only, never renumber or reuse.</summary>
public enum FrontRoomsRule
{
    /// <summary>It comes to sound: the Relay turned toward a noise the player made.</summary>
    ComesToSound = 0,
    /// <summary>Where the walls are torn, it has been; bare walls have nothing left for you: a wall that came down where it
    /// lingered, seen, or a stripped room walked into (CS6, 2026-12-19; its words and signs 2026-12-20, A115; before, where the
    /// lights are out: a room it darkened by lingering, seen). The name stays: rules are saved by number.</summary>
    DarknessWhereItWas = 1,
    /// <summary>Close doors behind you: a door the player shut held it.</summary>
    CloseDoors = 2,
    /// <summary>An alarm zone trips the alarm: the first Run! trip.</summary>
    RunRoomRingsAlarm = 3,
    /// <summary>Hide before it sees you; if it hears you go in, it looks in: the first hide with the Relay on the map or in
    /// floor 1's lesson window (TW10, 2026-12-19; before, hide when it comes). The name stays: rules are saved by number.</summary>
    HideWhenItComes = 4,
    /// <summary>It goes to a ringing phone: the floor-1 set piece or a ringing-phone anomaly.</summary>
    GoesToRingingPhone = 5,
    /// <summary>It makes its rounds; noise brings it straight to you: a sweep the player perceived (TR19, 2026-12-17; the
    /// director's line calls Learn).</summary>
    MakesItsRounds = 6,
    /// <summary>When the lights flicker, it is near: the lamp over the player flickered because of it, then it was in their sight
    /// (TW11, 2026-12-19; S3's staged one counts).</summary>
    FlickerMeansNear = 7,
    /// <summary>In the gray, the wall arrows point to it, not the way out: the player stood in its black and white with the arrows
    /// round them pointing at it (TW13, 2026-12-19; Red's D4, 「指向怪物」).</summary>
    GrayArrowsPointToIt = 8,
}

/// <summary>
/// The rules the player has learned, kept across runs. Any line calls <see cref="Learn"/> once its event happens: one line,
/// safe in any frame, idempotent. The phone's RULES page lists them in the order they were learned.
/// </summary>
public static class FrontRoomsCodex
{
    /// <summary>How many rules there are (the page's "n OF 9"). TR19 (2026-12-17) added the seventh, TW11 and TW13 (2026-12-19)
    /// the eighth and the ninth.</summary>
    public const int RuleCount = 9;

    const string LearnedKey = "FrontRooms.Codex.Learned";   // the rules learned, in order, as numbers: "4,0,3"
    const string UnreadKey = "FrontRooms.Codex.Unread";     // a bit for each rule learned since the RULES page was last opened
    const string WordsKey = "FrontRooms.Codex.Words";       // the word changes this machine has shown, a bit each

    // A learned rule whose words changed gets its dot back once (Revise), so the player reads the new words. One bit a
    // change, fixed by the change and never reused: 1 << 0 CS6 (rule 2 moved from the lamps to the walls' fresh traces),
    // 1 << 1 TW10 (the hide rule says how hiding works, TR22's words). WordsChanges holds the changes this build's words carry.
    const int WordsChanges = 1 << 0 | 1 << 1;

    static FrontRoomsRule WordsChangeRule(int bit) => bit == 0 ? FrontRoomsRule.DarknessWhereItWas : FrontRoomsRule.HideWhenItComes;

    static readonly List<FrontRoomsRule> order = new List<FrontRoomsRule>(RuleCount);
    static int known, unread, held, heldCount;   // held: learned since the last Release (this session only, never saved)
    static bool loaded, memoryOnly;

    /// <summary>A rule was learned for the first time (it stays learned in every later run). Held: no screen shows it yet.</summary>
    public static event Action<FrontRoomsRule> Learned;

    /// <summary>Held rules came out (Release): the screens may show them now. The phone's RULES page is dealt in on it.</summary>
    public static event Action Released;

    /// <summary>Bumped at every change the screens show (rules released, the page read); a learn alone leaves it, as the
    /// learned rule is held. The phone redraws on it.</summary>
    public static int Version { get; private set; }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        order.Clear();
        known = unread = held = heldCount = 0;
        loaded = memoryOnly = false;
        Learned = null;
        Released = null;
        Version++;
    }

    /// <summary>The player has learned <paramref name="rule"/>. True only the first time ever; later calls do nothing. Stored
    /// at once and held from every screen until the next Release (TR15).</summary>
    public static bool Learn(FrontRoomsRule rule)
    {
        var i = (int)rule;
        if (i < 0 || i >= RuleCount) return false;
        Load();
        if ((known & (1 << i)) != 0) return false;
        known |= 1 << i;
        unread |= 1 << i;
        held |= 1 << i;
        heldCount++;
        order.Add(rule);
        Save();
        var e = Learned;
        if (e != null)
        {
            try { e(rule); }
            catch (Exception x) { Debug.LogException(x); }
        }
        return true;
    }

    public static bool Known(FrontRoomsRule rule)
    {
        var i = (int)rule;
        if (i < 0 || i >= RuleCount) return false;
        Load();
        return (known & (1 << i)) != 0;
    }

    /// <summary>How many rules are learned.</summary>
    public static int KnownCount
    {
        get
        {
            Load();
            return order.Count;
        }
    }

    /// <summary>The <paramref name="index"/>th rule learned, oldest first.</summary>
    public static FrontRoomsRule LearnedAt(int index)
    {
        Load();
        return order[index];
    }

    /// <summary>A rule was learned since the RULES page was last opened, a held one included (the screens read UnreadShown).</summary>
    public static bool Unread
    {
        get
        {
            Load();
            return unread != 0;
        }
    }

    /// <summary>Rules learned since the last Release: no screen shows them yet. They are the last HeldCount of the learned
    /// order (LearnedAt).</summary>
    public static int HeldCount
    {
        get
        {
            Load();
            return heldCount;
        }
    }

    /// <summary>The <paramref name="index"/>th held rule, oldest first.</summary>
    public static FrontRoomsRule HeldAt(int index)
    {
        Load();
        return order[order.Count - heldCount + index];
    }

    /// <summary>The rules the screens show: learned and released, LearnedAt(0) to LearnedAt(ShownCount - 1).</summary>
    public static int ShownCount
    {
        get
        {
            Load();
            return order.Count - heldCount;
        }
    }

    /// <summary>A shown rule is unread: the RULES row's dot and the DOCS key's, in every run until the page is opened.</summary>
    public static bool UnreadShown
    {
        get
        {
            Load();
            return (unread & ~held) != 0;
        }
    }

    /// <summary>
    /// The next safe moment (a landing, the caught card, a run's start): the held rules come out, oldest first, added to
    /// <paramref name="into"/> when given, and the screens may show them (unread until the RULES page is opened). Returns how
    /// many came out; with none, nothing changes.
    /// </summary>
    public static int Release(List<FrontRoomsRule> into = null)
    {
        Load();
        var n = heldCount;
        if (n == 0) return 0;
        if (into != null)
            for (var k = order.Count - n; k < order.Count; k++) into.Add(order[k]);
        held = heldCount = 0;
        Version++;
        var e = Released;
        if (e != null)
        {
            try { e(); }
            catch (Exception x) { Debug.LogException(x); }
        }
        return n;
    }

    /// <summary>The RULES page was opened: the shown rules' unread dot goes (a held rule stays unread until it is shown).</summary>
    public static void MarkRead()
    {
        Load();
        var keep = unread & held;
        if (unread == keep) return;
        unread = keep;
        Version++;
        Save();
    }

    /// <summary>The rule's words in the current language (the English is the table's key).</summary>
    public static string Words(FrontRoomsRule rule)
    {
        switch (rule)
        {
            case FrontRoomsRule.ComesToSound: return FrontRoomsLanguage.T("IT COMES TO SOUND.");
            case FrontRoomsRule.DarknessWhereItWas: return FrontRoomsLanguage.T("WHERE THE WALLS ARE TORN, IT HAS BEEN. BARE WALLS HAVE NOTHING LEFT FOR YOU.");
            case FrontRoomsRule.CloseDoors: return FrontRoomsLanguage.T("CLOSE DOORS BEHIND YOU.");
            case FrontRoomsRule.RunRoomRingsAlarm: return FrontRoomsLanguage.T("AN ALARM ZONE TRIPS THE ALARM. MAKE FOR THE LIT DOOR.");
            case FrontRoomsRule.HideWhenItComes: return FrontRoomsLanguage.T("HIDE BEFORE IT SEES YOU. IF IT HEARS YOU GO IN, IT LOOKS IN.");
            case FrontRoomsRule.GoesToRingingPhone: return FrontRoomsLanguage.T("IT GOES TO A RINGING PHONE.");
            case FrontRoomsRule.MakesItsRounds: return FrontRoomsLanguage.T("IT MAKES ITS ROUNDS. NOISE BRINGS IT STRAIGHT TO YOU.");
            case FrontRoomsRule.FlickerMeansNear: return FrontRoomsLanguage.T("WHEN THE LIGHTS FLICKER, IT IS NEAR.");
            case FrontRoomsRule.GrayArrowsPointToIt: return FrontRoomsLanguage.T("IN THE GRAY, THE WALL ARROWS POINT TO IT, NOT THE WAY OUT.");
        }
        return string.Empty;
    }

    /// <summary>Tests: start empty and never touch PlayerPrefs (until the next domain reload).</summary>
    public static void UseMemoryForTests()
    {
        order.Clear();
        known = unread = held = heldCount = 0;
        loaded = memoryOnly = true;
        Version++;
    }

    static void Load()
    {
        if (loaded) return;
        loaded = true;
        order.Clear();
        known = unread = held = heldCount = 0;
        string saved;
        try
        {
            saved = PlayerPrefs.GetString(LearnedKey, string.Empty);
            unread = PlayerPrefs.GetInt(UnreadKey, 0);
        }
        catch (Exception x)
        {
            Debug.LogWarning("[Codex] the saved rules were not read: " + x.Message);
            return;
        }
        var parts = saved.Split(',');
        for (var p = 0; p < parts.Length; p++)
        {
            int i;
            if (!int.TryParse(parts[p], NumberStyles.Integer, CultureInfo.InvariantCulture, out i)) continue;
            if (i < 0 || i >= RuleCount || (known & (1 << i)) != 0) continue;
            known |= 1 << i;
            order.Add((FrontRoomsRule)i);
        }
        unread &= known;
        Version++;
        Revise();
    }

    // A machine that learned a rule whose words changed since it last ran gets that rule's dot back once, so the player reads
    // the new words; one that never learned it only notes the change. Never in tests (UseMemoryForTests skips Load).
    static void Revise()
    {
        int seen;
        try { seen = PlayerPrefs.GetInt(WordsKey, 0); }
        catch (Exception) { return; }
        var fresh = WordsChanges & ~seen;
        if (fresh == 0) return;
        for (var b = 0; b < 2; b++)
        {
            if ((fresh & (1 << b)) == 0) continue;
            var r = 1 << (int)WordsChangeRule(b);
            if ((known & r) == 0 || (unread & r) != 0) continue;
            unread |= r;
            Version++;
        }
        try { PlayerPrefs.SetInt(WordsKey, seen | fresh); }
        catch (Exception x) { Debug.LogWarning("[Codex] the words' changes were not saved: " + x.Message); }
        Save();
    }

    static void Save()
    {
        if (memoryOnly) return;
        var sb = new StringBuilder(2 * RuleCount);
        for (var k = 0; k < order.Count; k++)
        {
            if (k > 0) sb.Append(',');
            sb.Append(((int)order[k]).ToString(CultureInfo.InvariantCulture));
        }
        try
        {
            PlayerPrefs.SetString(LearnedKey, sb.ToString());
            PlayerPrefs.SetInt(UnreadKey, unread);
            PlayerPrefs.Save();
        }
        catch (Exception x)
        {
            Debug.LogWarning("[Codex] the rules were not saved: " + x.Message);
        }
    }
}

/// <summary>
/// The deepest floor any run has reached, kept across runs, in the phone's numbering (1 = LEVEL 0, 2 = LEVEL B1 ...).
/// The phone's host calls <see cref="Reach"/> at every floor change; the title, the phone and the landings read it.
/// </summary>
public static class FrontRoomsRecord
{
    const string DeepestKey = "FrontRooms.Record.Deepest";

    static int deepest, atRunStart;
    static bool loaded, memoryOnly;

    /// <summary>A run went deeper than any before it (the new deepest floor).</summary>
    public static event Action<int> NewRecord;

    /// <summary>Bumped at every change: readers redraw on it.</summary>
    public static int Version { get; private set; }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        deepest = atRunStart = 0;
        loaded = memoryOnly = false;
        NewRecord = null;
        Version++;
    }

    /// <summary>The deepest floor reached, 0 before any run reached a floor.</summary>
    public static int Deepest
    {
        get
        {
            Load();
            return deepest;
        }
    }

    /// <summary>The record as the current run found it (BeginRun): the floor a landing's RECORD line names.</summary>
    public static int AtRunStart
    {
        get
        {
            Load();
            return atRunStart;
        }
    }

    /// <summary>There is a record worth showing: some run got below LEVEL 0.</summary>
    public static bool Shown => Deepest >= 2;

    /// <summary>A run begins: the record it has to beat is the one standing now.</summary>
    public static void BeginRun()
    {
        Load();
        if (atRunStart == deepest) return;
        atRunStart = deepest;
        Version++;
    }

    /// <summary>The player is on <paramref name="floor"/> (1 = LEVEL 0). True when that is deeper than any run before.</summary>
    public static bool Reach(int floor)
    {
        Load();
        if (floor <= deepest) return false;
        deepest = floor;
        Version++;
        Save();
        var e = NewRecord;
        if (e != null)
        {
            try { e(floor); }
            catch (Exception x) { Debug.LogException(x); }
        }
        return true;
    }

    /// <summary>A floor's short form as the phone's switcher shows it alone: 0, B1, B2 ... (not translated).</summary>
    public static string Short(int floor) =>
        floor <= 1 ? "0" : "B" + (floor - 1).ToString(CultureInfo.InvariantCulture);

    /// <summary>"RECORD B4" in the current language, or empty while no run has got below LEVEL 0.</summary>
    public static string Line(int floor) => floor >= 2 ? FrontRoomsLanguage.F("RECORD {0}", Short(floor)) : string.Empty;

    /// <summary>The flash line on reaching <paramref name="floor"/>'s landing: "B3 · RECORD B4" up to the record this run
    /// started with, "B5 · NEW RECORD" past it; empty while no run before this one got below LEVEL 0.</summary>
    public static string LandingLine(int floor)
    {
        var before = AtRunStart;
        if (before < 2 || floor < 2) return string.Empty;
        return Short(floor) + " \u00B7 " + (floor > before ? FrontRoomsLanguage.T("NEW RECORD") : Line(before));
    }

    /// <summary>Tests: start at <paramref name="floor"/> (0 for none) and never touch PlayerPrefs (until the next domain reload).</summary>
    public static void UseMemoryForTests(int floor = 0)
    {
        deepest = atRunStart = Mathf.Max(0, floor);
        loaded = memoryOnly = true;
        Version++;
    }

    static void Load()
    {
        if (loaded) return;
        loaded = true;
        try { deepest = Mathf.Max(0, PlayerPrefs.GetInt(DeepestKey, 0)); }
        catch (Exception x)
        {
            Debug.LogWarning("[Record] the record was not read: " + x.Message);
            deepest = 0;
        }
        atRunStart = deepest;
        Version++;
    }

    static void Save()
    {
        if (memoryOnly) return;
        try
        {
            PlayerPrefs.SetInt(DeepestKey, deepest);
            PlayerPrefs.Save();
        }
        catch (Exception x)
        {
            Debug.LogWarning("[Record] the record was not saved: " + x.Message);
        }
    }
}
