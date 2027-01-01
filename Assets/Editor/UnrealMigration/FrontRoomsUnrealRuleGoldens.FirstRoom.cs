#if FRONTROOMS_RELAY_V2
using System;
using System.Collections.Generic;
using System.Text;
using FrontRooms.Map;
using UnityEngine;
using Object = UnityEngine.Object;

// Floor 1's first room: its one door and the places of the scene behind the glass, the scene itself frame by frame, and the desk
// (the guard's phone, the sign-in, the lobby door that waits for the scene). The game's own classes, without art and without a hunter.
public static partial class FrontRoomsUnrealRuleGoldens
{
    static void ExportRoom()
    {
        var roots = new List<GameObject>();
        try
        {
            ExportRoomPlaces(roots);
            ExportScene(roots);
            ExportDesk(roots);
        }
        finally
        {
            foreach (var root in roots) if (root != null) Object.DestroyImmediate(root);
        }
    }

    static int[] Places(params Vector3[] points)
    {
        var values = new int[points.Length * 2];
        for (var i = 0; i < points.Length; i++) { values[i * 2] = Millimetres(points[i].x); values[i * 2 + 1] = Millimetres(points[i].z); }
        return values;
    }

    static FrontRooms3DGame Game(List<GameObject> roots, FrontRoomsMapWorld world)
    {
        var root = new GameObject("golden game") { hideFlags = HideFlags.DontSave };
        roots.Add(root);
        var game = root.AddComponent<FrontRooms3DGame>();
        SetField(game, "map", world);
        SetField(game, "setPieceLayout", world.StationLayout);
        SetField(game, "floor", 1);
        SetField(game, "phase", Enum.Parse(Field<object>(game, "phase").GetType(), "Playing"));
        return game;
    }

    // The two edges become the one door and the wall, on a floor that is not built: nothing has to be made anew.
    static bool OneDoor(Ground ground, bool signIn)
    {
        ground.built.Clear();
        return ground.world.SetReception(true, true, signIn, false, true, true);
    }

    /// <summary>
    /// first-room.txt: a line a seed: the hall behind the glass, what E1 and E2 are once the first room has one door, the chunks
    /// round the room and the hall, and the scene's places in millimetres (x and z): the pane, the stand, the stop at the glass, the
    /// phone, then outside the arch, inside it, on the hall's line, and where it goes out of sight.
    /// </summary>
    static void ExportRoomPlaces(List<GameObject> roots)
    {
        const int Seeds = 60;
        var text = Header("first-room", "seed side row length arch e1 e2 digest paneX paneZ standX standZ stopX stopZ phoneX phoneZ outsideX outsideZ insideX insideZ lineX lineZ goneX goneZ");
        var seeds = new List<int> { PoseSeed };
        seeds.AddRange(OfficialSeeds(Seeds));
        foreach (var seed in seeds)
        {
            var ground = Level0(roots, seed, true, 1);
            if (ground == null) { text.Append(Line(seed, 0)).Append('\n'); continue; }
            OneDoor(ground, true);
            var cache = ground.world.Cache;
            var l = ground.world.StationLayout;
            var hash = new Digest();
            var chunks = new List<GridCoord>();
            var cells = new List<GridCoord> { l.e1In, l.e1Out, l.e2In, l.e2Out };
            if (l.HasGallery) for (var i = 0; i < l.galleryLength; i++) cells.Add(l.Gallery(i));
            foreach (var cell in cells) if (!chunks.Contains(MapGrid.ChunkOf(cell))) chunks.Add(MapGrid.ChunkOf(cell));
            foreach (var chunk in chunks) AddChunk(hash, cache.Get(chunk));
            text.Append(Line(seed, l.gallerySide, l.galleryRow, l.galleryLength, l.galleryArchSide, (int)cache.Edge(l.e1In, l.e1Out), (int)cache.Edge(l.e2In, l.e2Out)))
                .Append(' ').Append(hash);
            if (l.HasGallery)
            {
                var game = Game(roots, ground.world);
                var arch = new object[4];
                typeof(FrontRooms3DGame).GetMethod("SetPieceArch", Private).Invoke(game, arch);
                Vector3 On(float metres) => (Vector3)Call(game, "SetPieceLine", metres);
                var answer = (float)typeof(FrontRooms3DGame).GetProperty("SetPieceAnswerMetres", Private).GetValue(game);
                text.Append(' ').Append(Line(Places((Vector3)Call(game, "SetPiecePaneCentre"), On(FrontRooms3DGame.SetPieceStandMetres), On(.8f), On(answer),
                    (Vector3)arch[0], (Vector3)arch[1], (Vector3)arch[2], (Vector3)arch[3])));
            }
            text.Append('\n');
        }
        Write("first-room.txt", text);
    }

    // What a run of the scene is given: signed in or not, whether the Relay can see the player, when the hall desk is called
    // (a stage and a leg of the walk, or -1), whether a phone stands on the far desk, and the chase speed of the run's tier.
    struct SceneCase { public bool signedIn, seen, phone; public int callStage, callLeg, chase, step; }

    static SceneCase[] SceneCases() => new[]
    {
        new SceneCase { seen = true, phone = true, callStage = -1, chase = 4200, step = 0 },
        new SceneCase { seen = false, phone = true, callStage = -1, chase = 4200, step = 1 },
        new SceneCase { signedIn = true, seen = true, phone = true, callStage = -1, chase = 4400, step = 2 },
        new SceneCase { signedIn = true, seen = false, phone = true, callStage = -1, chase = 4200, step = 2 },
        new SceneCase { signedIn = true, seen = true, phone = true, callStage = 2, callLeg = 0, chase = 4200, step = 0 },
        new SceneCase { signedIn = true, seen = true, phone = true, callStage = 2, callLeg = 3, chase = 4200, step = 2 },
        new SceneCase { signedIn = true, seen = true, phone = true, callStage = 3, chase = 4300, step = 1 },
        new SceneCase { signedIn = true, seen = false, phone = true, callStage = 3, chase = 4200, step = 2 },
        new SceneCase { signedIn = true, seen = true, phone = true, callStage = 4, chase = 4200, step = 2 },
        new SceneCase { signedIn = true, seen = true, phone = true, callStage = 5, chase = 4200, step = 0 },
        new SceneCase { signedIn = true, seen = true, phone = true, callStage = 8, chase = 4200, step = 2 },
        new SceneCase { signedIn = true, seen = true, phone = true, callStage = 11, chase = 4200, step = 1 },
        new SceneCase { signedIn = true, seen = true, phone = false, callStage = -1, chase = 4200, step = 2 },
    };

    /// <summary>
    /// first-room-scene.txt: the scene for eight seeds in thirteen cases. First a line of frame -1 with what the case is given, then a
    /// line at every change of stage and every 15th frame, then a line of frame -2: how many frames, and the digest of them all.
    /// The steps are 1/60 s, 1/30 s, or rolled between 5 and 40 ms.
    /// </summary>
    static void ExportScene(List<GameObject> roots)
    {
        const int Floors = 8;
        var text = Header("first-room-scene", "seed case frame milliseconds stage leg feetX feetZ yawCentidegrees moving near charged rang ringing line seen sawToPhone");
        var done = 0;
        foreach (var seed in OfficialSeeds(40))
        {
            if (done == Floors) break;
            var ground = Level0(roots, seed, true, 1);
            if (ground == null || !ground.world.StationLayout.HasGallery) continue;
            done++;
            OneDoor(ground, true);
            var cases = SceneCases();
            for (var k = 0; k < cases.Length; k++) PlayScene(roots, text, ground.world, seed, k, cases[k]);
        }
        Write("first-room-scene.txt", text);
    }

    static void PlayScene(List<GameObject> roots, StringBuilder text, FrontRoomsMapWorld world, int seed, int index, SceneCase given)
    {
        var game = Game(roots, world);
        var l = world.StationLayout;
        var cs = MapGrid.CellSize;
        // At the key's plate, or out through the door, where the Relay cannot see anybody.
        var feet = given.seen ? new Vector3(l.station.x * cs + 9.6f, 0f, l.station.y * cs + 10.4f) : new Vector3((l.e1Out.x + .5f) * cs, 0f, (l.e1Out.y + .5f) * cs);
        var player = new GameObject("golden player") { hideFlags = HideFlags.DontSave };
        player.transform.SetParent(game.transform, false);
        player.transform.position = feet;
        var eye = new GameObject("golden eye") { hideFlags = HideFlags.DontSave }.AddComponent<Camera>();
        eye.transform.SetParent(player.transform, false);
        eye.transform.position = feet + Vector3.up * ModuleUnits.PlayerEye;
        eye.aspect = 16f / 9f;
        eye.fieldOfView = 76f;
        var pane = (Vector3)Call(game, "SetPiecePaneCentre");
        eye.transform.rotation = Quaternion.LookRotation(pane - eye.transform.position, Vector3.up);
        SetField(game, "playerRoot", player.transform);
        SetField(game, "cam", eye);
        SetField(game, "elapsed", 37.5f);
        Field<FrontRoomsHunterTuning>(game, "hunterTuning").chaseSpeed = given.chase / 1000f;
        SetField(world, "receptionSignedIn", given.signedIn);
        SetField(world, "stationKeyTaken", true);
        if (given.phone)
        {
            var phone = new GameObject("Kit_DeskPhone_Corded") { hideFlags = HideFlags.DontSave };
            phone.transform.SetParent(game.transform, false);
            SetField(game, "setPiecePhone", phone.AddComponent<FrontRoomsDeskPhoneRing>());
        }
        Stage(game, FrontRooms3DGame.SetPieceStage.Armed);
        SetField(game, "setPieceArmedAt", -1f);
        text.Append(Line(seed, index, -1, given.signedIn ? 1 : 0, given.seen ? 1 : 0, given.phone ? 1 : 0, given.callStage, given.callLeg, given.chase, given.step,
            Millimetres(feet.x), Millimetres(feet.z))).Append('\n');

        var roll = new Rolls(seed + index);
        var hash = new Digest();
        var last = -1;
        var called = false;
        var after = 0;
        for (var frame = 0; frame < 20000 && after < 20; frame++)
        {
            var milliseconds = given.step == 0 ? 0 : given.step == 1 ? 0 : 5 + roll.Roll(36);
            var dt = given.step == 0 ? 1f / 60f : given.step == 1 ? 1f / 30f : milliseconds / 1000f;
            SetField(game, "elapsed", Field<float>(game, "elapsed") + dt);
            if (game.SetPieceNow == FrontRooms3DGame.SetPieceStage.Armed) Call(game, "UpdateSetPieceArmed");
            else if (game.SetPieceNow < FrontRooms3DGame.SetPieceStage.Done)
            {
                Call(game, "AdvanceSetPiece", dt);
                Call(game, "NoteSetPieceSeen");
            }
            else after++;
            var stage = (int)game.SetPieceNow;
            if (!called && stage == given.callStage && (stage != 2 || Field<int>(game, "setPieceLeg") >= given.callLeg))
            {
                called = true;
                Call(game, "SetPieceDial");
                stage = (int)game.SetPieceNow;
            }
            var at = Field<Vector3>(game, "setPieceFeet");
            var facing = Field<Vector3>(game, "setPieceFacing");
            var ring = Field<FrontRoomsDeskPhoneRing>(game, "setPiecePhone");
            var flags = new[]
            {
                Field<bool>(game, "setPieceMoving") ? 1 : 0, Field<bool>(game, "setPieceNear") ? 1 : 0, Field<bool>(game, "setPieceCharged") ? 1 : 0,
                Field<bool>(game, "setPieceRang") ? 1 : 0, ring != null && ring.Ringing ? 1 : 0, game.SetPieceLineWord == "Ringing." ? 1 : 0,
                Field<float>(game, "setPieceSeenAt") >= 0f ? 1 : 0, Field<bool>(game, "setPieceSawToPhone") ? 1 : 0,
            };
            var leg = Field<int>(game, "setPieceLeg");
            hash.Add(stage, leg, Millimetres(at.x), Millimetres(at.z));
            hash.Add(flags);
            if (stage != last || frame % 15 == 0)
            {
                text.Append(Line(seed, index, frame, Millimetres(Field<float>(game, "elapsed") - 37.5f), stage, leg, Millimetres(at.x), Millimetres(at.z),
                    (int)Math.Floor(Mathf.Atan2(facing.x, facing.z) * Mathf.Rad2Deg * 100.0 + .5))).Append(' ').Append(Line(flags)).Append('\n');
                last = stage;
            }
            if (after == 20) text.Append(Line(seed, index, -2, frame)).Append(' ').Append(hash).Append('\n');
        }
        SetField(game, "map", null);
        Object.DestroyImmediate(game.gameObject);
    }

    static void Stage(FrontRooms3DGame game, FrontRooms3DGame.SetPieceStage stage) => SetField(game, "setPieceStage", stage);

    // Eyes round the desk, in the station's metres: the reader's stand, the edges of the reach and of the guard's side, and beyond them.
    static readonly Vector3[] DeskEyes =
    {
        new Vector3(10.44f, 1.62f, 9.02f), new Vector3(10.44f, 1.62f, 9.76f), new Vector3(10.44f, 1.62f, 9.78f), new Vector3(11.85f, 1.62f, 8.72f), new Vector3(11.95f, 1.62f, 8.9f),
        new Vector3(9.2f, 1.62f, 9.1f), new Vector3(8.91f, 1.62f, 8.4f), new Vector3(8.89f, 1.62f, 8.4f), new Vector3(10.44f, 1.62f, 7.7f), new Vector3(9.6f, 1.62f, 10.4f), new Vector3(7.5f, 1.62f, 3f),
    };

    /// <summary>
    /// first-room-desk.txt: first a line of run -1 a seed: the terminal's glass, then for every eye whether it stands on the guard's side
    /// and whether a phone held up there reaches the reader. Then 60 runs of 1400 frames of rolled play at the desk: the phone taken,
    /// raised and lowered, the stair key taken, the pages opened, the scene begun and ended. A line has the frame of each first time
    /// (-1: never), the counts, and the digest of the state after every frame.
    /// </summary>
    static void ExportDesk(List<GameObject> roots)
    {
        const int Runs = 60, Frames = 1400;
        var text = Header("first-room-desk", "run raiseSignsIn taken signedIn keyTaken refused held unlocked byCap raisedSignIn refusals holds unlocks digest");
        var ground = Level0(roots, PoseSeed, true, 1);
        var world = ground.world;
        for (var run = -1; run < Runs; run++)
        {
            OneDoor(ground, true);
            var turn = Quaternion.Euler(0f, FrontRoomsMapWorld.TerminalSpotYaw, 0f);
            var monitor = new GameObject("golden monitor") { hideFlags = HideFlags.DontSave };
            var phone = new GameObject("golden phone") { hideFlags = HideFlags.DontSave };
            roots.Add(monitor);
            roots.Add(phone);
            monitor.transform.SetPositionAndRotation((Vector3)Call(world, "StationPoint", FrontRoomsMapWorld.TerminalSpotLocal), turn);
            SetField(world, "receptionMonitor", monitor);
            SetField(world, "loosePhone", phone);
            // The stand-in for a terminal that cannot be read does not play here: the pages open by the script.
            SetField(world, "deskKeyHooked", false);
            Field<HashSet<GridCoord>>(world, "keysHeld").Clear();
            if (run < 0)
            {
                world.ReceptionTerminalPoint(out var glass, out _);
                var corner = (Vector3)Call(world, "StationPoint", Vector3.zero);
                text.Append(Line(-1, Millimetres(glass.x - corner.x), Millimetres(glass.y), Millimetres(glass.z - corner.z)));
                foreach (var eye in DeskEyes)
                {
                    var at = (Vector3)Call(world, "StationPoint", eye);
                    text.Append(' ').Append(Line(world.OnGuardSide(at) ? 1 : 0, world.RaiseReaches(at) ? 1 : 0));
                }
                text.Append('\n');
                continue;
            }
            PlayDesk(text, world, run, Frames);
        }
        Write("first-room-desk.txt", text);
    }

    static void PlayDesk(StringBuilder text, FrontRoomsMapWorld world, int run, int frames)
    {
        var raiseSignsIn = run % 4 != 3;
        int taken = -1, signed = -1, key = -1, refused = -1, held = -1, unlocked = -1, byCap = -1, refusals = 0, holds = 0, unlocks = 0, now = 0;
        Action onSigned = () => signed = now;
        Action onRefused = () => { refusals++; if (refused < 0) refused = now; };
        Action onHeld = () => { holds++; if (held < 0) held = now; };
        Action<bool> onEnded = cap => byCap = cap ? 1 : 0;
        Action<FrontRoomsMapWorld.Door> onUnlocked = d => { unlocks++; unlocked = now; };
        world.ReceptionSignedInSet += onSigned;
        world.ReceptionReleaseRefused += onRefused;
        world.ReceptionReleaseHeldSet += onHeld;
        world.ReceptionHoldEnded += onEnded;
        world.ReceptionUnlockedBy += onUnlocked;
        var roll = new Rolls(run * 977 + 5);
        var hash = new Digest();
        bool raised = false, check = false, coming = false;
        var eye = 0;
        for (now = 0; now < frames; now++)
        {
            var dt = (5 + roll.Roll(150)) / 1000f;
            if (roll.Roll(30) == 0) raised = !raised;
            if (roll.Roll(25) == 0) eye = roll.Roll(DeskEyes.Length);
            if (roll.Roll(run % 3 == 0 ? 700 : 160) == 0) check = !check;
            var act = roll.Roll(60);
            if (act == 0 && world.LoosePhoneWaiting) { coming = roll.Roll(2) == 0; world.TakeLoosePhone(); taken = now; }
            else if (act == 1 && key < 0) { world.GiveKeyForTools(FrontRoomsMapWorld.FloorKeyZone); key = now; }
            else if (act == 2 && world.TerminalSetNow == FrontRoomsMapWorld.TerminalSetUnlock) world.SignInForTools();
            else if (act == 3 && world.TerminalSetNow == FrontRoomsMapWorld.TerminalSetUnlock) world.ReleaseReceptionForTools(true);
            // As the game's frame has it (FrontRooms3DGame.UpdateReception).
            world.SetReceptionRaiseGate(raiseSignsIn && !world.LoosePhoneWaiting);
            world.TickTakeRaise(raised, coming);
            if (raised) coming = false;
            if (world.ReceptionRaiseGate) world.TickRaiseSignIn(raised, (Vector3)Call(world, "StationPoint", DeskEyes[eye]), dt);
            world.SetReceptionFloorCheck(check, dt);
            hash.Add(world.LoosePhoneWaiting ? 1 : 0, world.ReceptionSignedIn ? 1 : 0, world.ReceptionUnlocked ? 1 : 0, world.ReceptionReleaseHeld ? 1 : 0,
                world.ReceptionTakeRaise ? 1 : 0, world.ReceptionNeedsRaise ? 1 : 0, world.ReceptionRaisedSignIn ? 1 : 0, world.TerminalSetNow,
                Millimetres(world.RaiseSignInProgress), world.LobbyDoorWord == FrontRoomsMapWorld.LobbyDoorUnlockedWord ? 2 : world.LobbyDoorWord == FrontRoomsMapWorld.LobbyDoorHeldWord ? 1 : 0);
        }
        text.Append(Line(run, raiseSignsIn ? 1 : 0, taken, signed, key, refused, held, unlocked, byCap, world.ReceptionRaisedSignIn ? 1 : 0, refusals, holds, unlocks)).Append(' ').Append(hash).Append('\n');
        world.ReceptionSignedInSet -= onSigned;
        world.ReceptionReleaseRefused -= onRefused;
        world.ReceptionReleaseHeldSet -= onHeld;
        world.ReceptionHoldEnded -= onEnded;
        world.ReceptionUnlockedBy -= onUnlocked;
    }

    // One round through the machine: along the menu, every page of every memo, the list with its refusal, the keys' help.
    static readonly TerminalVerb[] PageKeys =
    {
        TerminalVerb.Down, TerminalVerb.Down, TerminalVerb.Down, TerminalVerb.Down, TerminalVerb.Down, TerminalVerb.Down, TerminalVerb.Down, TerminalVerb.Down,
        TerminalVerb.First, TerminalVerb.Select, TerminalVerb.Next, TerminalVerb.Next, TerminalVerb.Next, TerminalVerb.Next, TerminalVerb.Next, TerminalVerb.Next,
        TerminalVerb.Next, TerminalVerb.Next, TerminalVerb.Cancel, TerminalVerb.Last, TerminalVerb.Up, TerminalVerb.Select, TerminalVerb.Down, TerminalVerb.Down,
        TerminalVerb.Select, TerminalVerb.Cancel, TerminalVerb.Help, TerminalVerb.Next, TerminalVerb.Cancel
    };

    // Touch: every row twice, so that it is lit and then opened, and the bottom row's first key after it; then all along the two rows of keys.
    static List<Vector2Int> PageTaps()
    {
        var taps = new List<Vector2Int>();
        for (var row = 3; row <= 22; row++) { taps.Add(new Vector2Int(20, row)); taps.Add(new Vector2Int(20, row)); taps.Add(new Vector2Int(2, 24)); }
        for (var col = 0; col <= 36; col += 3) taps.Add(new Vector2Int(col, 23 + col % 2));
        return taps;
    }

    /// <summary>
    /// first-room-pages.txt: the reception's terminal, a line a round, language and set: a digest of the picture (720 x 400) of the menu
    /// and of what stands on the screen after each step. Four rounds go along PageKeys, each with the names of another device's keys; the
    /// round by touch goes along PageTaps. -frontRoomsPagePictures DIR also keeps the pictures (blue, green, red, 255), and with them the
    /// first page of the offices' sets and the memos as the phone files them.
    /// </summary>
    static void ExportPages()
    {
        var text = Header("first-room-pages", "round language set, then the picture's digest for the menu and after each step");
        var memos = new StringBuilder();
        var folder = Argument("-frontRoomsPagePictures", "");
        var taps = PageTaps();
        var run = 9000;
        foreach (var language in new[] { "en", "de", "es", "fr", "ja", "ko", "pt-BR", "ru", "zh-Hans", "zh-Hant" })
        {
            var table = language == "en" ? "" : Resources.Load<TextAsset>("Language/" + language).text.Replace("\r", "");
            string Word(string key)
            {
                var at = table.IndexOf("\n" + key + "\t", StringComparison.Ordinal);
                if (at < 0) return key;
                var from = at + key.Length + 2;
                return table.Substring(from, table.IndexOf('\n', from) - from).Split('\t')[0];
            }
            FrontRoomsTerminalContent.TokenSource = (token, _) =>
                token == "LOBBY_DOOR" ? Word("Locked. Take the stair key first.") : token == "LINE_214" ? Word("No answer.") : null;
            FrontRoomsTerminalContent.ClockOverride = new DateTime(2026, 12, 24, 23, 10, 0);
            foreach (var set in new[] { 20, 21 })
            {
                foreach (var names in new[] { FrontRoomsInspectTerminal.Names.Pc, FrontRoomsInspectTerminal.Names.Mac,
                    FrontRoomsInspectTerminal.Names.Pad, FrontRoomsInspectTerminal.Names.PadPlayStation, FrontRoomsInspectTerminal.Names.Web })
                {
                    var machine = PageMachine(language, "terminal_" + set, run++, out var grid);
                    machine.Namer = FrontRoomsInspectTerminal.NamerFor(names);
                    PageRound(text, names.ToString().ToLowerInvariant(), language, set, folder, grid, PageKeys.Length, step =>
                    {
                        machine.Tick(1f);
                        machine.Press(PageKeys[step]);
                        machine.Tick(1f);
                    });
                }
                var touched = PageMachine(language, "terminal_" + set, run++, out var touchGrid);
                touched.Namer = action => action == TerminalAction.Exit ? Word("BACK") : null;
                touched.SoftKeys = true;
                PageRound(text, "touch", language, set, folder, touchGrid, taps.Count, step =>
                {
                    touched.Tick(1f);
                    touched.Tap(taps[step].x, taps[step].y);
                    touched.Tick(1f);
                });
            }
            if (folder == "") continue;
            FrontRoomsTerminalContent.ClockOverride = new DateTime(2026, 12, 5, 1, 23, 0);
            for (var set = 0; set < 4; set++)
            {
                var name = set == 0 ? "interoffice" : "terminal_" + set;
                PageMachine(language, name, run++, out var grid);
                PageRound(new StringBuilder(), "office", language, set, folder, grid, 0, null);
                var words = FrontRoomsTerminalContent.LoadSet(language, name);
                for (var memo = 0; memo < words.memos.Length; memo++)
                {
                    var page = FrontRoomsTerminalPhoneFiling.Build(words, name, memo);
                    using var sha = System.Security.Cryptography.SHA1.Create();
                    memos.Append(language).Append('\t').Append(page.id).Append('\t').Append(page.title).Append('\t').Append(page.note).Append('\t')
                        .Append(BitConverter.ToString(sha.ComputeHash(new UTF8Encoding(false).GetBytes(page.body))).Replace("-", "")).Append('\n');
                }
            }
        }
        FrontRoomsTerminalContent.ClockOverride = null;
        FrontRoomsTerminalContent.TokenSource = null;
        Write("first-room-pages.txt", text);
        if (folder != "") System.IO.File.WriteAllText(System.IO.Path.Combine(folder, "memos.txt"), memos.ToString());
    }

    static FrontRoomsTerminal PageMachine(string language, string set, int run, out FrontRoomsTerminalGrid grid)
    {
        grid = new FrontRoomsTerminalGrid(FrontRoomsTerminalFace.ForLanguage(language));
        var machine = new FrontRoomsTerminal(FrontRoomsTerminalContent.LoadSet(language, set), grid, run);
        machine.Open(0f);
        return machine;
    }

    static void PageRound(StringBuilder text, string round, string language, int set, string folder, FrontRoomsTerminalGrid grid, int steps, Action<int> act)
    {
        if (folder != "") System.IO.Directory.CreateDirectory(folder);
        var pixels = new Color32[FrontRoomsTerminalRaster.Width * FrontRoomsTerminalRaster.Height];
        text.Append(round).Append(' ').Append(language).Append(' ').Append(set);
        for (var step = 0; step <= steps; step++)
        {
            if (step > 0) act(step - 1);
            FrontRoomsTerminalRaster.RasterCpu(grid, grid.Face, pixels);
            var hash = 14695981039346656037UL;
            var picture = folder == "" ? null : new byte[720 * 400 * 4];
            for (var i = 0; i < 720 * 400; i++)
            {
                var c = pixels[(FrontRoomsTerminalRaster.Height - 1 - i / 720 * 2) * FrontRoomsTerminalRaster.Width + i % 720 * 2];
                hash = unchecked((hash ^ (uint)(c.r << 16 | c.g << 8 | c.b)) * 1099511628211UL);
                if (picture == null) continue;
                picture[i * 4] = c.b; picture[i * 4 + 1] = c.g; picture[i * 4 + 2] = c.r; picture[i * 4 + 3] = 255;
            }
            text.Append(' ').Append(hash.ToString("x16", System.Globalization.CultureInfo.InvariantCulture));
            if (picture != null) System.IO.File.WriteAllBytes(System.IO.Path.Combine(folder, $"{round}-{set}-{language}-{step:00}.bgra"), picture);
        }
        text.Append('\n');
    }
}
#endif
