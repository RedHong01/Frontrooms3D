using System;
using System.Collections.Generic;
using System.Globalization;
using System.Linq;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The floor-1 set piece's map half and the guard's memos, headless (2026-12-17; MAP_GENERATION.md "The floor-1 set piece",
/// "The last guard's memos"). For seeds x title door rows, with the level profile's own station module and generation:
/// - the gallery never costs a plan: Plan with the gallery on and off (FrontRoomsStartGroup.GalleryOn) give the same Ready, root,
///   leads-on and EXIT; where no gallery fits the carve's hash is the plain one's;
/// - a planned gallery is what the set piece needs on the carved cache: the glass a Window in the station's wall at its row, the
///   gallery Open inside, Standard height, its sides and far end walled but one Arch on the far cell, every cell's lamp Steady, no
///   room rect over it, its arch leading on into the maze, none of it in the EXIT's 5 x 5;
/// - its cost: the plan's ms with and without (p95 and max, the title's budget);
/// - the guard's memo floors (GuardSetFor) and FrontRoomsTerminalContent's TokenSource (a known token's words; an unknown one left
///   as written; the hook cleared);
/// - the hide lesson's window (FrontRooms3DGame.LessonWindowOpen / HideTeaches): open exactly from Stand to Leave; with the Relay
///   on the map a hide teaches at every stage, without it only in the window;
/// - S3's charge (CS1, 12-19): the branch at the stand's end both ways (seen and not hiding: charged; hiding or unseen: never), the
///   charge's stages between Stand and Ring (they play and open the lesson window), and the "seen" line (through a marked seal,
///   not through an unmarked one or a wall, not barred by the player's own body; no range, a show exception);
/// - OP8 (12-19): the beat starts at the take (armed and in play, no view asked), and the reception's warning runs from its
///   coming within 30 m to its reaching the phone, only with the player in the reception.
/// Prints SETPIECE lines and PASS / FAIL; throws on FAIL. Headless: -executeMethod FrontRoomsSetPieceTests.RunBatch -quit
/// (-setPieceSeeds N, default 40). Editor script: ASCII only, no tuples.
/// </summary>
public static class FrontRoomsSetPieceTests
{
    const int FirstSeed = 20261217;
    static readonly int[] DoorRows = { 1, 3 };
    static readonly CultureInfo Inv = CultureInfo.InvariantCulture;
    static readonly List<string> fails = new List<string>();
    static int checks;

    public static void RunBatch()
    {
        var summary = Run();
        Debug.Log("[FrontRoomsMap] SETPIECE " + (fails.Count == 0 ? "PASS" : "FAIL") + " - " + summary);
        if (fails.Count > 0) throw new Exception("[FrontRoomsSetPieceTests] FAIL: " + string.Join(" | ", fails.Take(12).ToArray()));
    }

    static void Check(string name, bool ok, string detail = null)
    {
        checks++;
        if (ok) return;
        var line = name + (string.IsNullOrEmpty(detail) ? "" : " (" + detail + ")");
        fails.Add(line);
        Debug.LogError("[FrontRoomsMap] SETPIECE FAIL " + line);
    }

    static int Arg(string name, int fallback)
    {
        var args = Environment.GetCommandLineArgs();
        for (var i = 0; i < args.Length - 1; i++)
            if (args[i] == name && int.TryParse(args[i + 1], out var v)) return v;
        return fallback;
    }

    static GridCoord DoorCell(int t) => new GridCoord(
        Mathf.FloorToInt(FrontRooms3DGame.TitleCenterX / MapGrid.CellSize),
        Mathf.FloorToInt((FrontRoomsRoomStream.RoomLength * (t + .5f) + MapGrid.CellSize * .5f) / MapGrid.CellSize));

    // TR14: FrontRoomsSightLine sees through a marked collider and nothing else (the set piece's seal in its pane).
    static void SightLine()
    {
        var seal = GameObject.CreatePrimitive(PrimitiveType.Cube);
        var wall = GameObject.CreatePrimitive(PrimitiveType.Cube);
        var sealCollider = seal.GetComponent<Collider>();
        try
        {
            seal.transform.position = new Vector3(5000f, 50f, 5000f);
            wall.transform.position = new Vector3(5000f, 50f, 5004f);
            Physics.SyncTransforms();
            var from = new Vector3(5000f, 50f, 4997f);
            var beforeWall = new Vector3(5000f, 50f, 5002f);
            var pastWall = new Vector3(5000f, 50f, 5007f);
            var blocked = !FrontRoomsSightLine.Clear(from, beforeWall);
            FrontRoomsSightLine.SetSeeThrough(sealCollider, true);
            var through = FrontRoomsSightLine.Clear(from, beforeWall);
            var wallStill = !FrontRoomsSightLine.Clear(from, pastWall);
            FrontRoomsSightLine.SetSeeThrough(sealCollider, false);
            var again = !FrontRoomsSightLine.Clear(from, beforeWall);
            Check("sight line: a marked seal is seen through, an unmarked wall is not, and unmarked it blocks again", blocked && through && wallStill && again,
                "blocked " + blocked + ", through " + through + ", the wall " + wallStill + ", again " + again);
        }
        finally
        {
            FrontRoomsSightLine.SetSeeThrough(sealCollider, false);
            UnityEngine.Object.DestroyImmediate(seal);
            UnityEngine.Object.DestroyImmediate(wall);
        }
    }

    // TR14's option: set 21's 6th item is Call hall desk with {LINE_214} in every language; the token's two rows are in each
    // table; each CJK copy carries them as tokenWords (the terminal's face cut reads only the content sets).
    static void DialItem()
    {
        var codes = new[] { "en", "de", "es", "fr", "pt-BR", "ru", "ja", "ko", "zh-Hans", "zh-Hant" };
        var bad = new List<string>();
        foreach (var code in codes)
        {
            var path = code == "en" ? "Terminal/Content/terminal_21" : "WorldText/" + code + "/Terminal/Content/terminal_21";
            var asset = Resources.Load<TextAsset>(path);
            if (asset == null) { bad.Add(code + ": no set 21"); continue; }
            var text = asset.text;
            var memo = FrontRoomsTerminalContent.Parse(text);
            if (memo == null || memo.memos.Length != FrontRooms3DGame.SetPieceDialMemo + 1) { bad.Add(code + ": " + (memo == null ? "unparsed" : memo.memos.Length + " memos")); continue; }
            var item = memo.memos[FrontRooms3DGame.SetPieceDialMemo];
            var hasToken = item.head.Any(f => f.value != null && f.value.Contains("{LINE_214}"));
            if (!hasToken || string.IsNullOrEmpty(item.index) || string.IsNullOrEmpty(item.message)) bad.Add(code + ": the 6th item is not the call");
            if (code == "en") continue;
            var table = Resources.Load<TextAsset>("Language/" + code);
            if (table == null) { bad.Add(code + ": no table"); continue; }
            string ring = null, none = null;
            foreach (var line in table.text.Split('\n'))
            {
                var cols = line.Split('\t');
                if (cols.Length < 2) continue;
                if (cols[0] == "Ringing.") ring = cols[1];
                if (cols[0] == "No answer.") none = cols[1];
            }
            if (string.IsNullOrEmpty(ring) || string.IsNullOrEmpty(none)) { bad.Add(code + ": the token's rows are missing"); continue; }
            if ((code == "ja" || code == "ko" || code == "zh-Hans" || code == "zh-Hant") && !(text.Contains(ring) && text.Contains(none)))
                bad.Add(code + ": tokenWords miss the token's rows");
        }
        Check("the call: set 21's 6th item is Call hall desk with {LINE_214} in 10 languages, the token's rows in 9 tables, the CJK tokenWords",
            bad.Count == 0, string.Join("; ", bad.ToArray()));
    }

    // The hide lesson's window (land_hide_lesson_window, 12-19; the tutorial's OP4): without the Relay on the map the lesson
    // closet is offered, and a hide teaches HIDE WHEN IT COMES, only while the set piece is on stage, Stand to Leave. The window
    // is written out stage by stage, not as a range, so a stage added inside the enum fails this row until someone decides
    // whether it belongs in the window. 12-19 (CS1): S3's Charge and AtGlass are in it, so the closet is offered through the charge.
    static void LessonWindow()
    {
        var open = new[] {
            FrontRooms3DGame.SetPieceStage.Stand, FrontRooms3DGame.SetPieceStage.Charge, FrontRooms3DGame.SetPieceStage.AtGlass,
            FrontRooms3DGame.SetPieceStage.Ring, FrontRooms3DGame.SetPieceStage.Turn, FrontRooms3DGame.SetPieceStage.ToPhone,
            FrontRooms3DGame.SetPieceStage.Answer, FrontRooms3DGame.SetPieceStage.Leave };
        var stages = (FrontRooms3DGame.SetPieceStage[])Enum.GetValues(typeof(FrontRooms3DGame.SetPieceStage));
        var bad = new List<string>();
        foreach (var s in stages)
        {
            var want = Array.IndexOf(open, s) >= 0;
            var window = FrontRooms3DGame.LessonWindowOpen(s);
            var offMap = FrontRooms3DGame.HideTeaches(false, s);
            if (window != want) bad.Add(s + ": window " + window);
            if (!FrontRooms3DGame.HideTeaches(true, s)) bad.Add(s + ": the Relay on the map does not teach");
            if (offMap != want) bad.Add(s + ": off the map teaches " + offMap);
        }
        Check("hide lesson window: open exactly Stand..Leave over all " + stages.Length + " stages; a hide teaches with the Relay on the map"
            + " at every stage, without it only in the window", bad.Count == 0, string.Join("; ", bad.ToArray()));
    }

    // S3's charge (CS1, 12-19): the branch at the stand's end both ways, and the charge's stages inside the beat: Charge and
    // AtGlass sit between Stand and Ring, so they play (the first send's hold and the release hold wait on them) and open the
    // lesson window (the closet offered through the charge).
    static void Charge()
    {
        var seen = FrontRooms3DGame.SetPieceCharges(false, true);
        var hiding = FrontRooms3DGame.SetPieceCharges(true, true);
        var unseen = FrontRooms3DGame.SetPieceCharges(false, false);
        var both = FrontRooms3DGame.SetPieceCharges(true, false);
        Check("charge: a player seen through the pane and not hiding is charged; a hiding one never; an unseen one never",
            seen && !hiding && !unseen && !both, "seen " + seen + ", hiding " + hiding + ", unseen " + unseen + ", both " + both);
        var bad = new List<string>();
        var plays = new List<string>();
        foreach (FrontRooms3DGame.SetPieceStage s in Enum.GetValues(typeof(FrontRooms3DGame.SetPieceStage)))
            if (FrontRooms3DGame.SetPieceStagePlays(s)) plays.Add(s.ToString());
        var playing = string.Join(",", plays.ToArray());
        if (playing != "Walk,Stand,Charge,AtGlass,Ring,Turn,ToPhone,Answer,Leave") bad.Add("playing " + playing);
        foreach (var s in new[] { FrontRooms3DGame.SetPieceStage.Charge, FrontRooms3DGame.SetPieceStage.AtGlass })
        {
            if (!(s > FrontRooms3DGame.SetPieceStage.Stand && s < FrontRooms3DGame.SetPieceStage.Ring)) bad.Add(s + " not between Stand and Ring");
            if (!FrontRooms3DGame.LessonWindowOpen(s)) bad.Add(s + " outside the lesson window");
        }
        Check("charge: Charge and AtGlass sit between Stand and Ring, play (the holds wait on them) and open the lesson window",
            bad.Count == 0, string.Join("; ", bad.ToArray()));
    }

    // S3's "seen" line (FrontRooms3DGame.SetPieceSightClear): from the Relay's eye to a player's eye 20 m off (past its 12 m calm
    // sight: no range, a show exception) it sees through a marked seal, not through an unmarked one or a wall, and the player's own body
    // round the eye does not bar it.
    static void ChargeSight()
    {
        var seal = GameObject.CreatePrimitive(PrimitiveType.Cube);
        var wall = GameObject.CreatePrimitive(PrimitiveType.Cube);
        var body = GameObject.CreatePrimitive(PrimitiveType.Capsule);
        var sealCollider = seal.GetComponent<Collider>();
        try
        {
            var feet = new Vector3(6000f, 50f, 6000f);
            var eye = new Vector3(6000f, 50f + ModuleUnits.PlayerEye, 6020f);
            seal.transform.position = new Vector3(6000f, 51.4f, 6014f);
            seal.transform.localScale = new Vector3(1.4f, 1.6f, .08f);
            body.transform.position = new Vector3(6000f, 50f + ModuleUnits.PlayerHeight * .5f, 6020f);
            body.transform.localScale = new Vector3(ModuleUnits.PlayerRadius * 2f, ModuleUnits.PlayerHeight * .5f, ModuleUnits.PlayerRadius * 2f);
            wall.transform.position = new Vector3(6010f, 51.4f, 6008f);
            Physics.SyncTransforms();
            FrontRoomsSightLine.SetSeeThrough(sealCollider, true);
            var through = FrontRooms3DGame.SetPieceSightClear(feet, eye);
            FrontRoomsSightLine.SetSeeThrough(sealCollider, false);
            var unmarked = !FrontRooms3DGame.SetPieceSightClear(feet, eye);
            FrontRoomsSightLine.SetSeeThrough(sealCollider, true);
            wall.transform.position = new Vector3(6000f, 51.4f, 6008f);
            wall.transform.localScale = new Vector3(3f, 3f, .2f);
            Physics.SyncTransforms();
            var walled = !FrontRooms3DGame.SetPieceSightClear(feet, eye);
            Check("charge sight: 20 m through a marked seal it sees (the player's own body no bar), not through an unmarked seal or a wall",
                through && unmarked && walled, "through " + through + ", unmarked blocks " + unmarked + ", the wall blocks " + walled);
        }
        finally
        {
            FrontRoomsSightLine.SetSeeThrough(sealCollider, false);
            UnityEngine.Object.DestroyImmediate(seal);
            UnityEngine.Object.DestroyImmediate(wall);
            UnityEngine.Object.DestroyImmediate(body);
        }
    }

    // OP8 (12-19): the beat starts at the take (armed and in play; the pane's view no longer asked), and the reception's warning
    // runs from its coming within the real warning's 30 m to its reaching the phone, only with the player in the reception.
    static void StartAndWarn()
    {
        var start = FrontRooms3DGame.SetPieceStartsAtTake(true, true);
        var unarmed = FrontRooms3DGame.SetPieceStartsAtTake(false, true);
        var outOfPlay = FrontRooms3DGame.SetPieceStartsAtTake(true, false);
        Check("op8: armed and in play starts the beat with no view asked; unarmed or out of play does not",
            start && !unarmed && !outOfPlay, "start " + start + ", unarmed " + unarmed + ", out of play " + outOfPlay);
        var bad = new List<string>();
        foreach (FrontRooms3DGame.SetPieceStage s in Enum.GetValues(typeof(FrontRooms3DGame.SetPieceStage)))
        {
            var want = s >= FrontRooms3DGame.SetPieceStage.Walk && s <= FrontRooms3DGame.SetPieceStage.ToPhone;
            if (FrontRooms3DGame.SetPieceWarns(s, true, true) != want) bad.Add(s + ": warns " + !want);
            if (FrontRooms3DGame.SetPieceWarns(s, false, true)) bad.Add(s + ": warns before it comes near");
            if (FrontRooms3DGame.SetPieceWarns(s, true, false)) bad.Add(s + ": warns with the player out of the reception");
        }
        if (Mathf.Abs(FrontRooms3DGame.SetPieceWarnMetres - 30f) > 1e-4f) bad.Add("warn metres " + FrontRooms3DGame.SetPieceWarnMetres.ToString("0.0", Inv));
        Check("op8: the reception's warning from 30 m to the phone (Walk..ToPhone), never before it comes near or with the player outside",
            bad.Count == 0, string.Join("; ", bad.ToArray()));
    }

    static string Run()
    {
        fails.Clear();
        checks = 0;
        var wasOn = FrontRoomsStartGroup.GalleryOn;
        try
        {
            Tokens();
            Floors();
            SightLine();
            DialItem();
            LessonWindow();
            Charge();
            ChargeSight();
            StartAndWarn();
            return Plans() + " - " + checks + " checks, " + fails.Count + " failed";
        }
        finally
        {
            FrontRoomsStartGroup.GalleryOn = wasOn;
            FrontRoomsTerminalContent.TokenSource = null;
        }
    }

    static void Tokens()
    {
        var c = new FrontRoomsTerminalContent();
        FrontRoomsTerminalContent.TokenSource = (token, language) => token == "GUARD_HINT" ? "hint (" + language + ")" : null;
        Check("token: a known token's words", c.Expand("a {GUARD_HINT} b") == "a hint (" + c.Language + ") b", c.Expand("a {GUARD_HINT} b"));
        Check("token: an unknown token left as written", c.Expand("{NOT_A_TOKEN}") == "{NOT_A_TOKEN}", c.Expand("{NOT_A_TOKEN}"));
        Check("token: the built-in tokens still win", c.Expand("{N} of {M}", 0, 2, 3) == "2 of 3", c.Expand("{N} of {M}", 0, 2, 3));
        FrontRoomsTerminalContent.TokenSource = null;
        Check("token: with no hook, left as written", c.Expand("{GUARD_HINT}") == "{GUARD_HINT}");
    }

    static void Floors()
    {
        Check("memo floors: none on floor 1", FrontRooms3DGame.GuardSetFor(1) == -1);
        Check("memo floors: B1 is terminal_30", FrontRooms3DGame.GuardSetFor(2) == FrontRoomsMapWorld.GuardSetFirst);
        Check("memo floors: B6 is the last", FrontRooms3DGame.GuardSetFor(7) == FrontRoomsMapWorld.GuardSetFirst + FrontRoomsMapWorld.GuardSetCount - 1);
        Check("memo floors: none below B6", FrontRooms3DGame.GuardSetFor(8) == -1);
        // The ringing phone's rarity: one roll a floor (the floor's seed), RingerChance; its device id names the caught card's cause.
        var rung = 0;
        for (var f = 0; f < 200; f++)
            if (MapHash.Unit(MapHash.Hash(FirstSeed + f * 7919, 2 + f % 6, 0, 5113)) < FrontRooms3DGame.RingerChance) rung++;
        Check("ringer rarity: about RingerChance of 200 floors", Mathf.Abs(rung / 200f - FrontRooms3DGame.RingerChance) < .1f, rung + " of 200");
        Check("ringer: its device id reads PHONE RANG", FrontRoomsCaughtCause.WhyOfDevice(FrontRoomsCaughtCause.PhoneDeviceTag + ":2:3,4") == FrontRoomsCaughtWhy.PhoneRang
            && FrontRoomsCaughtCause.WhyLine(FrontRoomsCaughtWhy.PhoneRang) == "ALARM: PHONE RANG");
        for (var k = 0; k < FrontRoomsMapWorld.GuardSetCount; k++)
        {
            var set = FrontRoomsTerminalContent.LoadSet(FrontRoomsWorldText.English, "terminal_" + (FrontRoomsMapWorld.GuardSetFirst + k).ToString(Inv));
            var ok = set != null && set.memos != null && set.memos.Length == 1 && set.memos[0].body.Length > 3 && set.memos[0].body[3] == "{GUARD_HINT}";
            Check("memo set terminal_" + (FrontRoomsMapWorld.GuardSetFirst + k) + ": one memo, body line 3 the hint", ok);
        }
    }

    static string Plans()
    {
        var profile = FrontRoomsLevelProfiles.Resolve();
        var modules = profile.ModuleData();
        var settings = profile.generation;
        var module = profile.StationData();
        var template = StartGroupTemplate.From(module, FrontRoomsMapWorld.KitFootprint, out var why);
        Check("the profile's station module makes a template", template != null, why);
        if (template == null) return "no template";
        var seeds = Arg("-setPieceSeeds", 40);
        int plans = 0, fits = 0;
        var walls = new Dictionary<string, int>();
        var lengths = new Dictionary<int, int>();
        var whyNone = new Dictionary<string, int>();
        var msOn = new List<float>();
        var msOff = new List<float>();
        foreach (var t in DoorRows)
        for (var s = 0; s < seeds; s++)
        {
            var seed = FirstSeed + s;
            var door = DoorCell(t);
            FrontRoomsStartGroup.GalleryOn = false;
            var offCache = FrontRoomsExitPlanner.CacheFor(settings, modules, seed, 1);
            var off = FrontRoomsStartGroup.Plan(offCache, template, door);
            FrontRoomsStartGroup.GalleryOn = true;
            var cache = FrontRoomsExitPlanner.CacheFor(settings, modules, seed, 1);
            var on = FrontRoomsStartGroup.Plan(cache, template, door);
            var tag = "seed " + seed + " t " + t;
            plans++;
            msOn.Add(on.planMs);
            msOff.Add(off.planMs);
            Check(tag + ": the same Ready", on.Ready == off.Ready, on.error + " / " + off.error);
            if (!on.Ready || !off.Ready) continue;
            Check(tag + ": the same root", on.root == off.root && on.rootIndex == off.rootIndex);
            Check(tag + ": the same leads-on", on.leadsOnE2 == off.leadsOnE2 && on.leadsOnC1 == off.leadsOnC1);
            Check(tag + ": the same EXIT", on.exit.found && on.layout.exit == off.layout.exit && on.layout.front == off.layout.front);
            if (on.gallery == null)
            {
                var reason = on.galleryWhy ?? "?";
                whyNone[reason] = whyNone.TryGetValue(reason, out var n) ? n + 1 : 1;
                Check(tag + ": no gallery, the plain carve", on.mapCarve.Hash == off.mapCarve.Hash);
                continue;
            }
            fits++;
            var l = on.layout;
            var wall = (l.gallerySide < 0 ? "west" : "east") + " row " + l.galleryRow;
            walls[wall] = walls.TryGetValue(wall, out var w) ? w + 1 : 1;
            lengths[l.galleryLength] = lengths.TryGetValue(l.galleryLength, out var g) ? g + 1 : 1;
            Gallery(tag, cache, l);
        }
        msOn.Sort();
        msOff.Sort();
        var p95On = msOn.Count > 0 ? msOn[Mathf.Min(msOn.Count - 1, Mathf.CeilToInt(msOn.Count * .95f) - 1)] : 0f;
        var p95Off = msOff.Count > 0 ? msOff[Mathf.Min(msOff.Count - 1, Mathf.CeilToInt(msOff.Count * .95f) - 1)] : 0f;
        var maxOn = msOn.Count > 0 ? msOn[msOn.Count - 1] : 0f;
        // Relative since 12-19: a loaded machine (another clone's build, an encode) slows both sides alike, and an absolute margin
        // then measures the load (stage 2's run at load 127: 191.8 vs 164.9 ms). At normal speed it is the old bar: 44.6 ms plain
        // allows 68.9 ms (it was 69.6).
        Check("plan ms with the gallery: p95 within 1.5 x (+2 ms) of without", p95On <= p95Off * 1.5f + 2f, p95On.ToString("0.0", Inv) + " vs " + p95Off.ToString("0.0", Inv));
        var line = "plans " + plans + ", gallery " + fits + " (" + (plans > 0 ? (100f * fits / plans).ToString("0", Inv) : "0") + " %)"
            + ", walls " + string.Join(", ", walls.Select(kv => kv.Key + " " + kv.Value).ToArray())
            + ", lengths " + string.Join(", ", lengths.OrderByDescending(kv => kv.Key).Select(kv => kv.Key + " cells " + kv.Value).ToArray())
            + ", none: " + string.Join("; ", whyNone.OrderByDescending(kv => kv.Value).Select(kv => kv.Key + " " + kv.Value).ToArray())
            + " - plan ms p95 " + p95On.ToString("0.0", Inv) + " (plain " + p95Off.ToString("0.0", Inv) + "), max " + maxOn.ToString("0.0", Inv);
        Debug.Log("[FrontRoomsMap] SETPIECE - " + line);
        Check("a gallery fits at least half the plans", plans > 0 && fits * 2 >= plans, fits + " of " + plans);
        return line;
    }

    // One planned gallery on the carved cache.
    static void Gallery(string tag, FrontRoomsMapCache cache, StartGroupLayout l)
    {
        var n = l.galleryLength;
        Check(tag + ": the glass is a Window", cache.Edge(l.GalleryWindowIn, l.Gallery(0)) == EdgeKind.Window, cache.Edge(l.GalleryWindowIn, l.Gallery(0)).ToString());
        Check(tag + ": the glass is in the station's wall", l.InStation(l.GalleryWindowIn) && !l.InStation(l.Gallery(0)));
        for (var i = 0; i < n; i++)
        {
            var g = l.Gallery(i);
            var zone = cache.ZoneOf(g);
            Check(tag + ": G" + i + " Standard", zone.height == ZoneHeight.Standard, zone.height.ToString());
            Check(tag + ": G" + i + " off the EXIT's 5 x 5", Mathf.Abs(g.x - l.exit.x) > 2 || Mathf.Abs(g.y - l.exit.y) > 2);
            if (i + 1 < n) Check(tag + ": G" + i + "-G" + (i + 1) + " Open", cache.Edge(g, l.Gallery(i + 1)) == EdgeKind.Open);
            var north = cache.Edge(g, new GridCoord(g.x, g.y + 1));
            var south = cache.Edge(new GridCoord(g.x, g.y - 1), g);
            var archNorth = i == n - 1 && l.galleryArchSide > 0;
            var archSouth = i == n - 1 && l.galleryArchSide < 0;
            Check(tag + ": G" + i + " north " + (archNorth ? "Arch" : "Wall"), north == (archNorth ? EdgeKind.Arch : EdgeKind.Wall), north.ToString());
            Check(tag + ": G" + i + " south " + (archSouth ? "Arch" : "Wall"), south == (archSouth ? EdgeKind.Arch : EdgeKind.Wall), south.ToString());
            var chunk = cache.Get(MapGrid.ChunkOf(g));
            var o = chunk.Origin;
            Check(tag + ": G" + i + " lamp Steady", chunk.lamp[MapGrid.LocalIndex(g.x - o.x, g.y - o.y)] == ModuleLamp.Steady, chunk.lamp[MapGrid.LocalIndex(g.x - o.x, g.y - o.y)].ToString());
            var inRoom = false;
            foreach (var r in chunk.rooms) if (r.Contains(g.x - o.x, g.y - o.y)) inRoom = true;
            Check(tag + ": G" + i + " in no room", !inRoom);
        }
        var last = l.Gallery(n - 1);
        Check(tag + ": the far end walled", cache.Edge(last, new GridCoord(last.x + l.gallerySide, last.y)) == EdgeKind.Wall);
        Check(tag + ": the arch leads on", FrontRoomsStartGroup.GalleryLeadsOn(cache, new StartGroupCarve(), l));
    }
}
