using System;
using System.Collections.Generic;
using System.Globalization;
using UnityEngine;

/// <summary>
/// I7 (system_design/player_phone.md sec. 2 and 8; narrative design's research/narrative/97_player_phone.md sec. 4.3, M1-M8;
/// the interaction line's research/interaction/phone/CONTRACT.md sec. 4, "whoever files a read"): an office terminal files
/// each memo into the player phone when it opens in Read Memo (FrontRoomsTerminal.MemoOpened, through FrontRoomsTerminalScreen).
///   id     memo:&lt;set&gt;:&lt;k&gt;, the set's resource name (interoffice, terminal_1 ...) and the memo's index in it
///   kind   Terminal
///   title  FROM and RE: head[0].value, the joiner, head[3].value
///   body   the head lines ("FROM: R.M., Facilities"), an empty line, the body entries (an empty one stays empty), an empty
///          line and the sign: the terminal's DOC page without its two rules, in the phone reader's grammar (head fields hang)
///   note   the sign, the joiner, body[i] with i from NoteLine (97 sec. 4.3); noteUse null (memo lines never strike)
///   place  the floor and room the phone is in (its records: the room the level line's EnterRoom gave it, kept as the
///          signed English word the phone translates when it draws), at the first opening in a run; a later opening keeps
///          that place and files only new words
/// The words are the set's in the player's language (FrontRoomsLanguage.Current): the terminal's own set when it is in that
/// language, else the same set's WorldText copy (CJK terminals show English until their face lands; the phone already
/// draws CJK). Tokens are expanded by the set (US dates, the drill in its language). Nothing goes through the language
/// tables: the memos have no rows there and need none.
/// No phone in this run (FrontRoomsPhoneLink.Present false: the title, the museum, -phoneOff): nothing, and nothing is kept
/// for later. A dead or docked phone still files (its memory is kept at zero charge; plans are filed the same way).
/// Nothing here reads the Relay (rule 11), posts a sound (rule 24) or draws.
/// </summary>
public static class FrontRoomsTerminalPhoneFiling
{
    /// <summary>97 sec. 4.3: the body entry each memo's note copies, by set, memo 0 then memo 1 (M1-M8).</summary>
    // 关卡设计 (2026-12-17): the last guard's memos, terminal_30-35, one memo each, its note the floor's hint (body line 3).
    static readonly string[] NoteSets = { "interoffice", "terminal_1", "terminal_2", "terminal_3", "terminal_30", "terminal_31", "terminal_32", "terminal_33", "terminal_34", "terminal_35" };
    static readonly int[][] NoteEntries = { new[] { 3, 0 }, new[] { 4, 1 }, new[] { 3, 0 }, new[] { 3, 0 }, new[] { 3 }, new[] { 3 }, new[] { 3 }, new[] { 3 }, new[] { 3 }, new[] { 3 } };
    /// <summary>The phone's own joiner (FrontRoomsPhoneScreens.MiddleJoin): a space, U+00B7, a space.</summary>
    public const string Join = " \u00B7 ";

    static readonly List<string> lines = new List<string>(16);
    static readonly HashSet<string> warned = new HashSet<string>(StringComparer.Ordinal);

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics() => warned.Clear();

    public static string Id(string set, int memo) => "memo:" + set + ":" + memo.ToString(CultureInfo.InvariantCulture);

    /// <summary>The body entry memo <paramref name="memo"/> of set <paramref name="set"/> copies into Notes, or -1 (none).</summary>
    public static int NoteLine(string set, int memo)
    {
        for (var i = 0; i < NoteSets.Length; i++)
            if (NoteSets[i] == set) return memo >= 0 && memo < NoteEntries[i].Length ? NoteEntries[i][memo] : -1;
        return -1;
    }

    /// <summary>
    /// The page for memo <paramref name="memo"/> of <paramref name="words"/> (the set in the language to file in), under the id
    /// of set <paramref name="set"/>; no place yet. Pure apart from one warning per set without a note: the harness builds
    /// its expectations through it too.
    /// </summary>
    public static FrontRoomsPhoneLink.Document Build(FrontRoomsTerminalContent words, string set, int memo)
    {
        var m = words.memos[memo];
        var d = new FrontRoomsPhoneLink.Document { id = Id(set, memo), kind = FrontRoomsPhoneLink.DocumentKind.Terminal };
        var from = m.head.Length > 0 ? words.Expand(m.head[0].value) : string.Empty;
        var re = m.head.Length > 3 ? words.Expand(m.head[3].value) : string.Empty;
        d.title = from.Length > 0 && re.Length > 0 ? from + Join + re : from + re;
        lines.Clear();
        for (var i = 0; i < m.head.Length; i++) lines.Add(words.Expand(m.head[i].label) + " " + words.Expand(m.head[i].value));
        lines.Add(string.Empty);
        for (var i = 0; i < m.body.Length; i++) lines.Add(string.IsNullOrEmpty(m.body[i]) ? string.Empty : words.Expand(m.body[i]));
        var sign = string.IsNullOrEmpty(m.sign) ? string.Empty : words.Expand(m.sign);
        if (sign.Length > 0)
        {
            lines.Add(string.Empty);
            lines.Add(sign);
        }
        d.body = string.Join("\n", lines);
        var k = NoteLine(set, memo);
        if (k >= 0 && k < m.body.Length && !string.IsNullOrEmpty(m.body[k]))
            d.note = (sign.Length > 0 ? sign + Join : string.Empty) + words.Expand(m.body[k]);
        else if (warned.Add(set))
            Debug.LogWarning("[FrontRoomsTerminalPhoneFiling] no note line for " + Id(set, memo) + " (97 sec. 4.3); its page files without one.");
        d.noteUse = null;
        return d;
    }

    /// <summary>Memo <paramref name="memo"/> of the set a terminal shows opened in Read Memo: file it into the player phone.</summary>
    public static void File(FrontRoomsTerminalContent shown, int memo)
    {
        if (!FrontRoomsPhoneLink.Present || shown == null || shown.memos == null || memo < 0 || memo >= shown.memos.Length) return;
        var code = FrontRoomsLanguage.Current != null ? FrontRoomsLanguage.Current.Code : FrontRoomsWorldText.English;
        var words = code == shown.Language ? shown : FrontRoomsTerminalContent.LoadSet(code, shown.Source);
        if (words == null || words.memos == null || memo >= words.memos.Length) words = shown;
        var d = Build(words, shown.Source, memo);
        var records = FrontRoomsPhone.Records;
        var docs = records.Documents;
        FrontRoomsPhoneDocument held = null;
        for (var i = 0; i < docs.Count; i++)
            if (docs[i].id == d.id) { held = docs[i]; break; }
        if (held != null)
        {
            // Filed earlier this run: its first place stays, so the place line, the list order and the map's mark agree.
            // Only new words (another language, the date past midnight) are filed again.
            if (held.title == d.title && held.body == d.body && held.note == d.note) return;
            d.floor = held.floor;
            d.room = held.room;
            d.roomName = held.roomName;
        }
        else
        {
            d.floor = records.CurrentFloor;
            var f = records.Floor(d.floor);
            if (f != null && f.HasCurrent)
            {
                d.room = f.CurrentRoom;
                string name;
                d.roomName = f.RoomNames.TryGetValue(f.CurrentRoom, out name) ? name : null;
            }
        }
        FrontRoomsPhoneLink.FileDocument(d);
    }
}
