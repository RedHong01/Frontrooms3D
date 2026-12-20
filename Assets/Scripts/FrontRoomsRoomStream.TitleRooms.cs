using System;
using UnityEngine;

/// <summary>
/// Title rooms (line game visual, title_stream Build, 2026-11-04). Red, 11-04 09:13:40 in this line's chat: "然后我需要你在最开始无限流
/// 房间里，去构思新的房间 Office/run/pool/等已经被设计好了之后我希望你在这个无限流房间的里增加上这些不同的房间作为最开始无限流房间的设计".
/// The title corridor passes through the room families the project has designed, each as a vignette at the stream's own
/// module (FrontRoomsTitleVignettes), placed by a programme:
///   Today    every room a Level 0 replica (the title as it ships; the default until Red picks, so nothing changes).
///   Tour     rooms 0-1 Level 0 (the logo and its relay-S), then OFFICE, L0, RUN! (two slots), L0, WAITING, L0, POOL, L0,
///            COMPUTER, L0, FILES, L0, DOCK, L0, TRAINING, L0, repeat: 17 rooms, 177.4 s (15 rooms, 156.5 s with PoolStopsReady
///            off). The first 94 s are the Tour as it was (the four stops Red picked on 11-04, the pool's place at room 9); the
///            four rooms of scene 4 follow it (title families, 2026-11-13).
///   Drift    rooms 0-1 Level 0, then a seeded shuffle bag of the families with one or two Level 0 rooms between them; every
///            family once a bag, a family never within five rooms of itself (one copy in the bank is enough).
///   Descent  rooms 0-1 Level 0, then OFFICE, TRAINING, COMPUTER, FILES, RUN!, DOCK, LOW, NIGHT POST, (CLUB), POOL, DARK POOL,
///            then WAKE (a Level 0 room lit at once as its door opens), repeat: down from the office floor through its back of
///            house to the pool level.
/// What stays as it is in every programme: RoomRule (title rooms keep Lobby, so the Hunter, the map, the legacy playable
/// cycle and its tests see nothing new), the 12 m module and its door lines, the walnut pairs and their 0.9 s, the 1.15 m/s
/// crawl, rooms 0 and 1, the TV, the logo clock, the handoff in place. New with a programme (never with Today):
///   - one vignette per family, built once at Initialize (the bank) and moved into a slot while it is sealed (MaintainPool);
///     the legacy profile variants are not built (the shipped title stops paying for four hidden variants a slot);
///   - a room behind a shut title door turns its lights off (at most the current room and the next are lit: 24 lights, was up
///     to 48); at Space they come back (the player may walk back);
///   - the start door always opens from a Level 0 room (the "airlock"): Space in a family room hands the player that room and
///     the sealed Level 0 room past it, whose far door is the start door (Descent turns that sealed room to Level 0 unseen);
///   - the title camera takes each family's reflection zone as it crosses into the room (the game sets the start rooms' own
///     once play starts);
///   - the 192 m rebase waits until only a Level 0 room can be seen.
/// WebGL keeps Today (its own track). Nothing here allocates in Tick but the recycle's re-parenting (no room, no mesh).
/// The renovation of 2026-11-05 (title_renovation, line level_space; Red 13:1x "我看了一下，这个瓷砖非常work，因此我需要你在无限流房间里
/// 利用这个瓷砖来做新无限流房间的纹理材质和水光。水色需要最深", 13:3x "我需要你翻新无限流房间然后直接合并到主项目里"), with a programme only:
///   - the pool rooms as scene 4 shows Red's tile: the lamps held in the glaze (the lit pool's box probe, captured once per
///     attach while the room is drawn behind its shut door, its brightness following the room's lamps: TickTitlePools), 游戏视觉's
///     water light at Recommended while a title pool water is on and back to Today when none is and when the title ends, caustic
///     nets from the two lamps that light the water most, the dark pool's niches as wet niches, the deepest water (absorb 12);
///   - the pool rooms' and the waiting room's lamps strike with at most one flick each (photosafety, rule 11: main's pool reveal
///     measured 4.0 flashes in its worst second, the waiting room's 3.0-3.5; StrikeCapped);
///   - the stream's raised rails go from its Level 0 rooms (the game's Level 0 walls have no base); the Office lays the game's
///     0.10 m base at the floor and Low has none (FrontRoomsTitleVignettes).
/// The pool rooms to image 1's standard (STREAM-POOL, 2026-11-12; Documentation/TITLE_SEQUENCE.md, "The stream's pool room to
/// image 1's standard"): a causeway between two deep basins with image 2's own lamps (FrontRoomsTitleVignettes.Pool.cs; the basins'
/// edge guards keep the player on the decks after the handoff). Here: the wall boxes' bounces follow their boxes
/// (SyncVignetteFollower), a lamp may carry its own lens drive, the wet niches are registered by name, the caustic nets come from a
/// bounce each side, the pool's own lamps strike with no flick (PoolLampFlicks), and the glaze's probe sees the boxes' lights.
/// The pool doors (zone doors Part B, live since 2026-11-12, FrontRoomsDoubleDoorKit.PoolDoorsLive): a Level 0 room entered
/// through a pool door reveals with no strike flick, each lamp rising from dark at its own delay and rate (PoolDoorReveal; Red
/// 2026-11-07 21:52:22 in this line's chat, research/double_doors/30_build.md section B16).
/// stream_feedback (Red, 2026-11-12 18:18:31 in this line's chat, item 3: "since the Run room is a straight passage, make it twice
/// as long along its length to stress its depth, as amends for having no width to either side"): the Run! room takes two slots.
/// Its vignette is one 24 m corridor attached to the first slot (the head); the slot after it takes RunTail, a cover with no
/// geometry of its own (its twelve L03 and rails put away, its walls in the Run's upper tone, its far door the Run's exit door),
/// and the door between the two slots is a SEAM: its pair, frame, door wall pieces and reveals are put away and it counts as
/// open for good (RoomSlot.seamOpen: no swing, no sound, no shut behind the camera, no dimming), so the head and the tail are
/// one room for the camera, the culling, the lamps (the head's eight strips light both halves and strike one cell after
/// another over 24 m) and the walk. The slots stay 12 m, every door line and RoomStartZ stay where they were, so the game's
/// handoff maths and every other family are unchanged. The head and its tail attach together or not at all (the tail's cover
/// is reserved when the head attaches, a tail without its head stays Level 0); the seam closes when the head leaves its slot.
/// Title families (2026-11-13; Red in this line's chat at 00:06:36 and 00:06:52, verbatim in Documentation/TITLE_SEQUENCE.md
/// "Four new rooms in the stream": the computer room first, then every room of scene 4 offered joins the stream): four rooms of
/// scene 4 at the stream's module, each in its own file
/// (FrontRoomsTitleVignettes.Computer / .Files / .Training / .Dock): SP3's computer room (the slot's L03, the Office's door look
/// O-1), SP3's file mezzanine as its files floor (the slot's L03, the back-of-house pair B-2), SP3's training room flattened to
/// the slot (its own L03 in a training room's layout, Level 0's walnut pair: SP3 is Level 0's field) and SP5's loading dock (its
/// own strips, dock light and sodium heads with their own deal, DockLampDeal; B-2). They follow the pool in the Tour, take the
/// office floor's and the back of house's places in Descent's way down, and join Drift's bag. Each keeps the stream's rules:
/// the 12 m slot, its doors and their 0.9 s, the lamp logic, the lights off behind a shut door, the airlock handoff (the start
/// door from a Level 0 room), the door culling and the no-pop hold (HoldDetail at attach).
/// </summary>
public sealed partial class FrontRoomsRoomStream
{
    /// <summary>The family a title room stands for. Level 0 is the slot's own room. Appended only, never renumbered (each
    /// family's bank seed is 7919 x its number + 104729): Computer, Files, Training and Dock came with the title families
    /// (2026-11-13).</summary>
    public enum TitleFamily : byte { Level0, Office, Run, Waiting, Pool, Low, Club, DarkPool, RunTail, Computer, Files, Training, Dock }

    /// <summary>The title flows of the concept sheet (TF-1 Tour, TF-2 Drift, TF-3 Descent) and today's.</summary>
    public enum TitleProgramme : byte { Today, Tour, Drift, Descent }

    /// <summary>The switch: which flow the title plays. Today until Red picks (the package is held); tools and tests set it
    /// before the title is built. A running stream keeps the programme it was built with.</summary>
    public static TitleProgramme Programme = TitleProgramme.Tour;   // Red's pick (title_stream_rooms, repack.sh)

    /// <summary>The pool stops (Pool, DarkPool) in the programmes. On since the pool look landed in main (2026-11-04 12:52-13:03:
    /// pool_zone_look, pool_tile, pool_water); off skips them (Tour's loop is then 15 rooms).</summary>
    public static bool PoolStopsReady = true;

    /// <summary>Drift's seed; 0 draws a new one every launch (the film and the tests fix one).</summary>
    public static int DriftSeed = 0;

    /// <summary>Row 4 of 技术美术调研 (research/tech_art/20_ranked_changes.md 3.4; Red 11-04 12:49 "全部按推荐" on that list):
    /// corridor spot shadows by room family. With a programme, Level 0 rooms and the pool rooms cast none (empty rooms: the
    /// measured look is unchanged and their shadow passes go); a dressed family casts only from the lamps over its furniture (at
    /// most <see cref="FamilyShadowLamps"/>), each as a tight cone (<see cref="TightShadowCone"/>, <see cref="TightShadowRange"/>:
    /// URP sizes a spot's shadow texel and bias from its cone and range, so they shrink from about 6 and 9 cm to about 1 and 2 cm
    /// and the contact shadows under desks, seats and shelves land); the other lamps light unshadowed at the family's wide cone.
    /// Run! keeps its rig's strips (F7: every strip shadowed at 172 deg): a tight cone would darken the top of the corridor's
    /// walls, so Run! changes in the rig, for the maze and the title together, or not at all.</summary>
    public static bool FamilyShadows = true;
    /// <summary>Row 4's empty-room rule in today's title as well (its Lobby rooms lose their four shadowed troffers). Off, so this
    /// package changes nothing in Today; the landing may turn it on (Red's 12:49 answer covers row 4).</summary>
    public static bool FamilyShadowsInToday = false;
    public const float TightShadowCone = 120f, TightShadowInner = 90f, TightShadowRange = 7f;
    public const int FamilyShadowLamps = 4;

    /// <summary>The first sequence a programme may change (rooms 0 and 1 stay Level 0: the logo's door; room 1 held the TV until
    /// stream_feedback took it out, and stays Level 0 so the Tour starts where it always did).</summary>
    public const int FirstTitleFamilySequence = 2;

    // stream_feedback: RunTail always follows Run (the Run! room's second slot).
    // Title families (2026-11-13): the Tour keeps its first loop as it was (OFFICE, RUN!, WAITING, POOL: Red's four stops of
    // 11-04, the pool at room 9) and goes on through scene 4's four rooms, the computer room first, a Level 0 room between every
    // two families: the machine room and the files after the pool (front of house, then the records), the dock between the
    // files and the training room (its block walls and sodium break the run of furnished Level 0 rooms), the training room
    // last, so the loop comes back to the Office from an office floor's room. Descent goes down from the office floor (Office,
    // its training room, its machine room, its records) through the back of house (Run!, the dock, the stock room) to the night
    // post and the pool level.
    static readonly TitleFamily[] TourWithPool =
    {
        TitleFamily.Office, TitleFamily.Level0, TitleFamily.Run, TitleFamily.RunTail, TitleFamily.Level0, TitleFamily.Waiting, TitleFamily.Level0, TitleFamily.Pool, TitleFamily.Level0,
        TitleFamily.Computer, TitleFamily.Level0, TitleFamily.Files, TitleFamily.Level0, TitleFamily.Dock, TitleFamily.Level0, TitleFamily.Training, TitleFamily.Level0,
    };
    static readonly TitleFamily[] TourDry =
    {
        TitleFamily.Office, TitleFamily.Level0, TitleFamily.Run, TitleFamily.RunTail, TitleFamily.Level0, TitleFamily.Waiting, TitleFamily.Level0,
        TitleFamily.Computer, TitleFamily.Level0, TitleFamily.Files, TitleFamily.Level0, TitleFamily.Dock, TitleFamily.Level0, TitleFamily.Training, TitleFamily.Level0,
    };
    static readonly TitleFamily[] DescentOrder =
    {
        TitleFamily.Office, TitleFamily.Training, TitleFamily.Computer, TitleFamily.Files, TitleFamily.Run, TitleFamily.RunTail, TitleFamily.Dock, TitleFamily.Low,
        TitleFamily.Waiting, TitleFamily.Club, TitleFamily.Pool, TitleFamily.DarkPool,
    };
    static readonly TitleFamily[] DriftBag =
    {
        TitleFamily.Office, TitleFamily.Run, TitleFamily.Waiting, TitleFamily.Pool, TitleFamily.Low, TitleFamily.Club,
        TitleFamily.Computer, TitleFamily.Files, TitleFamily.Training, TitleFamily.Dock,
    };
    const int DriftLength = 512;
    const int FamilyMinGap = 5;

    TitleProgramme programme;
    bool legacyVariants = true;
    Transform titleBank;
    FrontRoomsTitleVignette[] vignettes;
    TitleFamily[] descentCycle;
    TitleFamily[] driftFamilies;
    int titleLookSequence = int.MinValue;
    int driftSeedUsed;
    string lastBuildReport = "";
    // title_renovation: the water light statics are at Recommended because of this stream; the title has ended (start door shut);
    // the door lines a pool glaze anchors off its probe (this room's far pair and its entry pair).
    bool titleWaterLight, titlePoolsEnded;
    readonly Transform[] titleDoorRoots = new Transform[6];
#if UNITY_EDITOR
    // title_firstdraw (12-05): the family rooms' textures, asked for ahead of their first draw (BeginTitleTextures); per pool slot,
    // the sequence whose room was looked at; the first rooms' count until their line is written, and when they were asked for.
    FrontRoomsFirstDrawTextures titleTextures;
    readonly int[] titleTexturesSequence = new int[MaxRooms];
    int titleTexturesFirst = -1, titleTexturesFrame, titleTexturesRooms;
    float titleTexturesFrom;
    string titleTexturesFamilies = "";
#endif

    /// <summary>The caustic nets' source radius for the pool's troffers (m): the L03 lens, the water light's own MirrorLampRadius
    /// for troffers (scene 4's 0.05 is for its compact lamps).</summary>
    public const float TitleCausticRadius = .25f;

    /// <summary>The most flicks a lamp strikes with in a room whose reveal measured at or over the photosafety limit (rule 11:
    /// StrikeCapped, ConfigureVignetteLamps).</summary>
    public const int CappedStrikeFlicks = 1;

    /// <summary>The families whose reveal strikes with at most CappedStrikeFlicks flick a lamp: the two pool rooms (their white
    /// basin, sills and walls follow every flick under the water light; main's pool reveal measured 4.0 flashes in its worst
    /// second) and the waiting room (its light VCT under twelve striking L03: 3.0 in main's desktop film, 3.5 in a phone film of
    /// this renovation, the limit being 3).</summary>
    public static bool StrikeCapped(TitleFamily family) =>
        family == TitleFamily.Pool || family == TitleFamily.DarkPool || family == TitleFamily.Waiting;

    /// <summary>The flicks a lamp strikes with in a Level 0 room entered through a live pool door (PoolDoorReveal): none.</summary>
    public const int PoolDoorRevealFlicks = 0;

    /// <summary>True for a title room whose lamps reveal with no strike flick: a Level 0 room entered through a door that wears the
    /// pool's look (FrontRoomsDoubleDoorKit.PoolDoorsLive): the Tour's room 9 past door 8, a Drift Level 0 room past a pool room,
    /// Descent's WAKE (lit at once in any case) and an airlock room turned Level 0 behind a pool door at the handoff. Red,
    /// 2026-11-07 21:52:22 in this line's chat ("all as recommended" on the pool doors PD-A): the pool doors go live only after
    /// room 9's strike flicker is removed and door 8 re-measures under 3.0. PD-A's white leaves, at arm's length as the camera
    /// walks between them, carry every flick of the room past them: with room 9 striking as the other Level 0 rooms do, the Tour's
    /// walk through door 8 read 3.0 flashes in its worst second on Build B's frames by Tools/lookdev/flash_check.py's screen rule
    /// (Red's rule A of 2026-11-12: a quarter of the whole screen), 1.0 with one flick a lamp and 0.0 with none
    /// (research/double_doors/30_build.md sections B13.4 and B16; research/stairwell/80_stairwell_a_production.md 6.22 row 23).
    /// Each lamp keeps its own delay (0.4-2.2 s), rise (0.45-1.6 s) and dead or failing roll; only the strike's flicks go. The pool
    /// rooms keep StrikeCapped (one flick a lamp) and every other room strikes as before. The entrance door is the far door of the
    /// room before, as dressed (DressSlotDoor, PrepareTitleHandoff): it is dressed before this room's lamps are dealt
    /// (AssignTitleFamily, then ResetRoomLights, slot by slot in sequence order).</summary>
    bool PoolDoorReveal(RoomSlot room)
    {
        if (!TitleRoomsOn || !FrontRoomsDoubleDoorKit.PoolDoorsLive || FrontRoomsDoubleDoorKit.Today) return false;
        if (room == null || room.family != TitleFamily.Level0) return false;
        var entrance = FindSequence(room.sequence - 1);
        return entrance != null && entrance.doorZone == FrontRoomsDoubleDoorKit.Zone.Pool;
    }

    /// <summary>The last bank build, family by family (tools: the start-up cost).</summary>
    public string TitleBuildReport => lastBuildReport;

    /// <summary>True while this stream plays a title programme other than Today.</summary>
    public bool TitleRoomsOn => programme != TitleProgramme.Today;
    /// <summary>The programme this stream was built with.</summary>
    public TitleProgramme ActiveProgramme => programme;
    /// <summary>Drift's seed in use (0 for other programmes).</summary>
    public int ActiveDriftSeed => programme == TitleProgramme.Drift ? driftSeedUsed : 0;

    /// <summary>The family of any sequence, loaded or not. The Run! room's second slot answers Run (stream_feedback: RunTail is
    /// the stream's own bookkeeping; HUD, reflection and footsteps read one Run room).</summary>
    public TitleFamily FamilyAt(int sequence)
    {
        var room = initialized ? FindSequence(sequence) : null;
        var family = room != null ? room.family : FamilyForSequence(sequence);
        return family == TitleFamily.RunTail ? TitleFamily.Run : family;
    }

    /// <summary>Raised when a title room's door has finished opening and the room is connected (its lamps cue), with its
    /// sequence, family and the door's centre: the sound line's hook for a room tone or a strike per family (the stream plays
    /// nothing, AUDIO_CONTRACT). Only with a programme other than Today.</summary>
    public event Action<int, TitleFamily, Vector3> TitleRoomConnected;

    /// <summary>The family of the stream room at world z (the start rooms after the handoff: HUD, reflection, footsteps;
    /// contracts W/title_stream/contracts/map.md and sound.md).</summary>
    public TitleFamily FamilyAtZ(float z) => initialized ? FamilyAt(SequenceAtZ(z)) : TitleFamily.Level0;

    /// <summary>The reflection zone the room at world z wants (Level 0 for a Level 0 room; the pool's cubes only with the pool
    /// look). For the game's start rooms once it reads per room (contract map.md); the title camera uses it already.</summary>
    public FrontRoomsLook.ReflectionZone ReflectionZoneAtZ(float z)
    {
        var room = initialized ? FindSequence(SequenceAtZ(z)) : null;
        return room == null ? FrontRoomsLook.ReflectionZone.Level0 : ReflectionZoneOf(room);
    }

    /// <summary>True where a title pool room's water stands over world <paramref name="position"/> (over one of its basins:
    /// FrontRoomsTitleVignette.keepOut): footsteps and wading (contract sound.md; the map's WaterAt knows nothing of the stream).
    /// STREAM-POOL (2026-11-12): the basins are deep and fenced by their edge guards, so a player's feet are always dry.</summary>
    public bool InTitleWater(Vector3 position)
    {
        var room = initialized ? FindSequence(SequenceAtZ(position.z)) : null;
        if (room?.vignette == null || (room.family != TitleFamily.Pool && room.family != TitleFamily.DarkPool)) return false;
        var local = new Vector2(position.x - centerX, position.z - room.startZ);
        var basins = room.vignette.keepOut;
        if (basins == null) return false;
        for (var i = 0; i < basins.Length; i++)
            if (basins[i].Contains(local)) return true;
        return false;
    }

    /// <summary>How many family vignettes this stream built (tools).</summary>
    public int VignetteCount
    {
        get
        {
            if (vignettes == null) return 0;
            var n = 0;
            for (var i = 0; i < vignettes.Length; i++) if (vignettes[i] != null) n++;
            return n;
        }
    }

    /// <summary>Lights enabled under the stream's rooms right now (tools: the light budget).</summary>
    public int EnabledLightCount() => CountLights(false);

    /// <summary>Of those, the ones casting shadows (tools: row 4's shadow maps).</summary>
    public int EnabledShadowedLightCount() => CountLights(true);

    int CountLights(bool shadowedOnly)
    {
        var n = 0;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room?.root == null || !room.root.activeInHierarchy || room.roomLights == null) continue;
            for (var k = 0; k < room.roomLights.Length; k++)
            {
                var light = room.roomLights[k];
                if (light == null || !light.enabled || !light.gameObject.activeInHierarchy) continue;
                if (shadowedOnly && light.shadows == LightShadows.None) continue;
                n++;
            }
            // STREAM-POOL: a family lamp's second Light (the pool boxes' bounces) counts too
            var follow = room.vignette?.follow;
            if (follow != null)
                for (var k = 0; k < follow.Length; k++)
                {
                    var light = follow[k];
                    if (light == null || !light.enabled || !light.gameObject.activeInHierarchy) continue;
                    if (shadowedOnly && light.shadows == LightShadows.None) continue;
                    n++;
                }
        }
        return n;
    }

    // ------------------------------------------------------------------------------------------------- setup
    /// <summary>Fixes the programme and builds the bank (Initialize, before the rooms; BuildEditorPreview).</summary>
    void BeginTitleRooms(bool preview)
    {
        programme = Programme;
#if UNITY_WEBGL && !UNITY_EDITOR
        // WebGL is its own track: it keeps today's title unless the WebGL line asks.
        programme = TitleProgramme.Today;
#endif
        legacyVariants = preview || programme == TitleProgramme.Today;
        vignettes = null;
        descentCycle = null;
        driftFamilies = null;
        titleLookSequence = int.MinValue;
        driftSeedUsed = 0;
        // title_renovation: a rebuilt title starts with today's water light and no glaze in flight.
        titlePoolsEnded = false;
        SetTitleWaterLight(false);
        FrontRoomsTitlePoolGlaze.EndAll();
        EndTitleTextures(false);
        if (titleBank != null)
        {
            if (Application.isPlaying) Destroy(titleBank.gameObject);
            else DestroyImmediate(titleBank.gameObject);
            titleBank = null;
        }
        if (programme == TitleProgramme.Today) return;
        var watch = System.Diagnostics.Stopwatch.StartNew();
        titleBank = new GameObject("Title rooms / bank").transform;
        titleBank.SetParent(transform, false);
        vignettes = new FrontRoomsTitleVignette[Enum.GetValues(typeof(TitleFamily)).Length];
        var wanted = WantedFamilies(preview);
        var each = new System.Text.StringBuilder();
        for (var i = 0; i < wanted.Length; i++)
        {
            var family = wanted[i];
            if (vignettes[(int)family] != null) continue;
            var t0 = watch.Elapsed.TotalMilliseconds;
            try { vignettes[(int)family] = FrontRoomsTitleVignettes.Build(family, titleBank, 7919 * (int)family + 104729); }
            catch (Exception e) { Debug.LogError("[FrontRooms3D] title rooms: the " + family + " vignette failed and stays out: " + e); }
            each.Append(each.Length > 0 ? ", " : "").Append(family).Append(' ').Append((watch.Elapsed.TotalMilliseconds - t0).ToString("0.0", System.Globalization.CultureInfo.InvariantCulture)).Append(" ms");
        }
        lastBuildReport = each.ToString();
        if (programme == TitleProgramme.Descent) descentCycle = BuildDescentCycle();
        if (programme == TitleProgramme.Drift) driftFamilies = BuildDrift();
        if (Application.isPlaying)
            Debug.Log("[FrontRooms3D] title rooms: programme " + programme + (programme == TitleProgramme.Drift ? " seed " + driftSeedUsed : "")
                + ", " + VignetteCount + " vignettes built in " + watch.ElapsedMilliseconds + " ms [" + lastBuildReport + "] (pool stops " + (PoolStopsReady ? "on" : "off")
                + ", pool look " + (FrontRoomsTitleVignettes.PoolLookPresent ? "present" : "absent: stand-in tile and water") + ")");
        BeginTitleTextures();
    }

    TitleFamily[] WantedFamilies(bool preview)
    {
        if (preview)
            return new[]
            {
                TitleFamily.Office, TitleFamily.Run, TitleFamily.RunTail, TitleFamily.Waiting, TitleFamily.Pool, TitleFamily.Low, TitleFamily.DarkPool,
                TitleFamily.Computer, TitleFamily.Files, TitleFamily.Training, TitleFamily.Dock,
            };
        var list = new System.Collections.Generic.List<TitleFamily>(8);
        TitleFamily[] source;
        switch (programme)
        {
            case TitleProgramme.Tour: source = PoolStopsReady ? TourWithPool : TourDry; break;
            case TitleProgramme.Descent: source = DescentOrder; break;
            default: source = DriftBag; break;
        }
        for (var i = 0; i < source.Length; i++)
        {
            var f = source[i];
            if (f == TitleFamily.Level0 || list.Contains(f) || !FamilyAllowed(f)) continue;
            list.Add(f);
        }
        // stream_feedback: the Run! room's second slot is built with it (Drift's bag names Run only).
        if (list.Contains(TitleFamily.Run) && !list.Contains(TitleFamily.RunTail)) list.Add(TitleFamily.RunTail);
        return list.ToArray();
    }

    static bool FamilyAllowed(TitleFamily family)
    {
        if ((family == TitleFamily.Pool || family == TitleFamily.DarkPool || family == TitleFamily.Club) && !PoolStopsReady) return false;
        return FrontRoomsTitleVignettes.Available(family == TitleFamily.RunTail ? TitleFamily.Run : family);
    }

    bool Built(TitleFamily family) => family == TitleFamily.Level0 || (vignettes != null && vignettes[(int)family] != null);

    TitleFamily[] BuildDescentCycle()
    {
        var list = new System.Collections.Generic.List<TitleFamily>(8);
        for (var i = 0; i < DescentOrder.Length; i++) if (Built(DescentOrder[i])) list.Add(DescentOrder[i]);
        // WAKE: a Level 0 room, lit at once as its door opens (WakeAt).
        list.Add(TitleFamily.Level0);
        while (list.Count < FamilyMinGap) list.Insert(list.Count - 1, TitleFamily.Level0);
        return list.ToArray();
    }

    TitleFamily[] BuildDrift()
    {
        driftSeedUsed = DriftSeed != 0 ? DriftSeed : (Environment.TickCount & 0x7fffffff) | 1;
        var rng = new System.Random(driftSeedUsed);
        var bag = new System.Collections.Generic.List<TitleFamily>(DriftBag.Length);
        for (var i = 0; i < DriftBag.Length; i++) if (Built(DriftBag[i])) bag.Add(DriftBag[i]);
        var seq = new TitleFamily[DriftLength];
        var last = new int[Enum.GetValues(typeof(TitleFamily)).Length];
        for (var i = 0; i < last.Length; i++) last[i] = int.MinValue / 2;
        var at = FirstTitleFamilySequence;
        var first = true;
        while (at < DriftLength && bag.Count > 0)
        {
            for (var i = bag.Count - 1; i > 0; i--)
            {
                var j = rng.Next(i + 1);
                var swap = bag[i]; bag[i] = bag[j]; bag[j] = swap;
            }
            for (var b = 0; b < bag.Count && at < DriftLength; b++)
            {
                var family = bag[b];
                // One or two Level 0 rooms between families (none before the first, revealed at 12.2 s), more while the family's
                // only copy could still stand in a room of the pool.
                if (!first) at += 1 + rng.Next(2);
                while (at - last[(int)family] < FamilyMinGap) at++;
                // stream_feedback: the Run! room takes two slots, its tail right after it (never cut by the end of the run).
                var two = family == TitleFamily.Run && Built(TitleFamily.RunTail);
                if (at >= DriftLength || (two && at + 1 >= DriftLength)) break;
                seq[at] = family;
                last[(int)family] = at;
                at++;
                if (two)
                {
                    seq[at] = TitleFamily.RunTail;
                    last[(int)TitleFamily.RunTail] = at;
                    at++;
                }
                first = false;
            }
        }
        return seq;
    }

    /// <summary>The programme's family for a sequence (Level 0 where the family is not built).</summary>
    TitleFamily FamilyForSequence(int sequence)
    {
        if (programme == TitleProgramme.Today || sequence < FirstTitleFamilySequence || IsPlayable) return TitleFamily.Level0;
        var k = sequence - FirstTitleFamilySequence;
        TitleFamily family;
        switch (programme)
        {
            case TitleProgramme.Tour:
            {
                var cycle = PoolStopsReady && Built(TitleFamily.Pool) ? TourWithPool : TourDry;
                family = cycle[k % cycle.Length];
                break;
            }
            case TitleProgramme.Descent:
                family = descentCycle == null || descentCycle.Length == 0 ? TitleFamily.Level0 : descentCycle[k % descentCycle.Length];
                break;
            case TitleProgramme.Drift:
            {
                if (driftFamilies == null) return TitleFamily.Level0;
                // Past the precomputed run the bag repeats from a family-free stretch; FamilyMinGap is kept by the attach check.
                var s = sequence < DriftLength ? sequence : FirstTitleFamilySequence + (sequence - FirstTitleFamilySequence) % (DriftLength - FirstTitleFamilySequence);
                family = driftFamilies[s];
                break;
            }
            default: return TitleFamily.Level0;
        }
        return Built(family) ? family : TitleFamily.Level0;
    }

    /// <summary>Descent's WAKE room: the Level 0 room that closes each loop, lit at once as its door opens.</summary>
    bool WakeAt(int sequence)
    {
        if (programme != TitleProgramme.Descent || descentCycle == null || sequence < FirstTitleFamilySequence || IsPlayable) return false;
        return (sequence - FirstTitleFamilySequence) % descentCycle.Length == descentCycle.Length - 1;
    }

    // ------------------------------------------------------------------------------------------------- slots and vignettes
    /// <summary>The slot's own channel targets (its twelve L03), kept so a vignette with lamps of its own can hand them back.</summary>
    void CaptureOwnLamps(RoomSlot room)
    {
        if (room.roomLights == null) return;
        var n = room.roomLights.Length;
        room.ownLights = (Light[])room.roomLights.Clone();
        room.ownBaseIntensity = (float[])room.lightBaseIntensity.Clone();
        room.ownWasEnabled = (bool[])room.lightWasEnabled.Clone();
        room.ownDiffusers = (Renderer[])room.lightDiffusers.Clone();
        room.ownDiffuserKit = (bool[])room.lightDiffuserKit.Clone();
        // Q2: the slot's second L11 per channel and which channels hang L11 (handed back with the rest)
        room.ownDiffusersB = room.lightDiffusersB != null ? (Renderer[])room.lightDiffusersB.Clone() : new Renderer[n];
        room.ownDiffuserSquare = room.lightDiffuserSquare != null ? (bool[])room.lightDiffuserSquare.Clone() : new bool[n];
        room.lightSecond = new Renderer[n];
        room.lightHalo = new Renderer[n];
        room.lightSecondBlocks = new MaterialPropertyBlock[n];
        room.lightHaloBlocks = new MaterialPropertyBlock[n];
        for (var i = 0; i < n; i++)
        {
            room.lightSecondBlocks[i] = new MaterialPropertyBlock();
            room.lightHaloBlocks[i] = new MaterialPropertyBlock();
        }
        var root = room.root.transform;
        room.shellFloor = root.Find("carpet floor")?.gameObject;
        room.shellBaseboards = new[] { root.Find("left baseboard")?.gameObject, root.Find("right baseboard")?.gameObject };
    }

    /// <summary>Gives the slot (sealed, out of sight) the programme's family for <paramref name="sequence"/>. Call before
    /// ResetRoomLights and RefreshRoomMaterials.</summary>
    void AssignTitleFamily(RoomSlot room, int sequence)
    {
        if (!TitleRoomsOn || room == null) return;
        ReleaseVignette(room);
        room.wakeLit = WakeAt(sequence);
        var family = FamilyForSequence(sequence);
        var v = family == TitleFamily.Level0 ? null : vignettes[(int)family];
        // stream_feedback: the Run! room's two slots attach together. The head only with its tail's cover free (it is reserved
        // for the next sequence here); the tail only behind its own head, whose seam is open (else it stays Level 0).
        var tailCover = vignettes != null ? vignettes[(int)TitleFamily.RunTail] : null;
        if (family == TitleFamily.Run && (tailCover == null || tailCover.inSequence >= 0)) v = null;
        if (family == TitleFamily.RunTail)
        {
            var head = FindSequence(sequence - 1);
            var reserved = v != null && v.inSequence == sequence;
            if (v == null || head == null || head.family != TitleFamily.Run || !head.seamOpen || !(reserved || v.inSequence < 0)) v = null;
            else v.inSequence = -1;
        }
        // A Level 0 room, or its family's one copy is still in a room of the pool (FamilyMinGap keeps that from happening): the
        // slot stays Level 0, its shell as a Level 0 room's (title_renovation: no raised rails).
        if (v == null || v.inSequence >= 0)
        {
            ShowSlotShell(room, null);
            DressSlotDoor(room);
            return;
        }
        AttachVignette(room, v, sequence);
        if (family == TitleFamily.Run)
        {
            tailCover.inSequence = sequence + 1;
            OpenSeam(room);
        }
        DressSlotDoor(room);
    }

    // ------------------------------------------------------------------------------------------------- the Run! room's seam
    /// <summary>stream_feedback: the far door of the Run! room's head becomes a seam. Its pair (frame, pivots, leaves, lites), the
    /// door wall's returns and header and the six reveals are put away, and it counts as open for good (doorOpen, progress 0: the
    /// leaves stay at rest, so FrontRoomsDoorSound never hears a swing). Nothing else of the door changes, so CloseSeam gives back
    /// exactly the door it took. The slot past it (the tail) has its rear seal down whenever it stands there (TailSeal).</summary>
    void OpenSeam(RoomSlot room)
    {
        if (room == null || room.seamOpen) return;
        if (room.seamParts == null) room.seamParts = CollectSeamParts(room);
        for (var i = 0; i < room.seamParts.Length; i++)
            if (room.seamParts[i] != null) room.seamParts[i].SetActive(false);
        room.seamOpen = true;
        room.doorOpen = true;
        room.doorOpening = false;
        room.doorClosing = false;
        room.doorProgress = 0f;
        room.doorSoundPlayed = true;
        if (room.doorAudio != null) room.doorAudio.Stop();
        TailSeal(FindSequence(room.sequence + 1));
    }

    /// <summary>The head leaves its slot (ReleaseVignette, before the slot recycles or turns Level 0 at the handoff): its far door is
    /// a door again, shut, as MaintainPool leaves every recycled door.</summary>
    void CloseSeam(RoomSlot room)
    {
        if (room == null || !room.seamOpen) return;
        room.seamOpen = false;
        room.doorOpen = false;
        room.doorOpening = false;
        room.doorClosing = false;
        room.doorProgress = 0f;
        room.doorSoundPlayed = false;
        if (room.seamParts != null)
            for (var i = 0; i < room.seamParts.Length; i++)
                if (room.seamParts[i] != null) room.seamParts[i].SetActive(true);
        ApplyDoorPose(room);
    }

    /// <summary>A Run! tail behind an open seam keeps its rear seal down (the seal stands across the corridor 0.24 m into the slot).
    /// MaintainPool raises a recycled slot's seal after AssignTitleFamily, so it calls this again then.</summary>
    void TailSeal(RoomSlot tail)
    {
        if (tail == null || tail.rearSeal == null || tail.family != TitleFamily.RunTail) return;
        var head = FindSequence(tail.sequence - 1);
        if (head != null && head.seamOpen && tail.rearSeal.activeSelf) tail.rearSeal.SetActive(false);
    }

    /// <summary>The far door's own objects (BuildDoor's names; the pair's frame and both pivots).</summary>
    GameObject[] CollectSeamParts(RoomSlot room)
    {
        var list = new System.Collections.Generic.List<GameObject>(12);
        var root = room.root != null ? room.root.transform : null;
        if (root != null)
        {
            string[] names =
            {
                "door wall return left", "door wall return right", "door wall above",
                "door reveal left", "door reveal right", "door reveal header",
                "door reveal left / far side", "door reveal right / far side", "door reveal header / far side",
            };
            for (var i = 0; i < names.Length; i++)
            {
                var t = root.Find(names[i]);
                if (t != null) list.Add(t.gameObject);
            }
        }
        if (room.doorFrame != null && !list.Contains(room.doorFrame.gameObject)) list.Add(room.doorFrame.gameObject);
        if (room.leftDoor != null && !list.Contains(room.leftDoor.gameObject)) list.Add(room.leftDoor.gameObject);
        if (room.rightDoor != null && !list.Contains(room.rightDoor.gameObject)) list.Add(room.rightDoor.gameObject);
        return list.ToArray();
    }

    void AttachVignette(RoomSlot room, FrontRoomsTitleVignette v, int sequence)
    {
        room.family = v.family;
        room.vignette = v;
        v.inSequence = sequence;
        var t = v.root.transform;
        t.SetParent(room.root.transform, false);
        t.localPosition = Vector3.zero;
        t.localRotation = Quaternion.identity;
        v.root.SetActive(true);
        SetSeenOnly(v, false);
        if (v.ownLamps) SwapToVignetteLamps(room, v);
        ShowSlotShell(room, v);
        TitleVignetteMoved(room, v, true);
    }

    void ReleaseVignette(RoomSlot room)
    {
        var v = room?.vignette;
        if (v == null) return;
        // stream_feedback: a Run! head that leaves closes its seam and gives back its tail's reservation if the tail never came.
        // v.inSequence is the sequence it stood in (MaintainPool has already given the slot its next one).
        if (v.family == TitleFamily.Run && room.seamOpen)
        {
            CloseSeam(room);
            var tailCover = vignettes != null ? vignettes[(int)TitleFamily.RunTail] : null;
            var tail = FindSequence(v.inSequence + 1);
            if (tailCover != null && tailCover.inSequence == v.inSequence + 1 && (tail == null || tail.vignette != tailCover)) tailCover.inSequence = -1;
        }
        // title_renovation: the glaze leaves with its slot (probe off, every anchor it set cleared), the caustic nets keep no lamp
        // of a slot they no longer stand in.
        if (v.glaze != null) v.glaze.Release();
        SetTitleCaustics(null, v);
        if (v.ownLamps) RestoreSlotLamps(room);
        SetSeenOnly(v, false);
        if (v.root != null)
        {
            v.root.SetActive(false);
            v.root.transform.SetParent(titleBank != null ? titleBank : transform, false);
        }
        TitleVignetteMoved(room, v, false);
        v.inSequence = -1;
        room.vignette = null;
        room.family = TitleFamily.Level0;
        ShowSlotShell(room, null);
    }

    /// <summary>Called after a vignette moves into a slot (attached) or out of it (released). The door culling of 技术美术调研 row 1
    /// (W/apply/ta_door_culling, landing separately) implements it beside its portal code in FrontRoomsRoomStream.cs, so a
    /// vignette takes the drawn state of the slot it joins and is drawn again when it leaves (a vignette moves while its slot is
    /// sealed, out of sight). Without an implementation the compiler drops the calls.</summary>
    partial void TitleVignetteMoved(RoomSlot room, FrontRoomsTitleVignette vignette, bool attached);

    /// <summary>The start door is shut for good (CloseTerminalDoor). The game then fades every Light under the stream and destroys
    /// the Light components (FrontRooms3DGame.cs, about l. 2151), which URP's per-light data refuses while it stands
    /// (RequireComponent; 技术美术调研 row 16, contract G2 of ta_lamp_lightdata). The family lamps carry that data (row 16
    /// option D), so it goes first, here, behind the shut door; once G2 is in the game too this finds nothing to do.
    /// title_warm L2: the data is queued here and destroyed a few a frame by StepTeardown (FrontRoomsRoomStream.cs), no longer all
    /// in this frame; an entry the game removed first (before its Light, at the fade's end) or that went with its GameObject is
    /// skipped there.</summary>
    void ReleaseTitleLampData()
    {
        if (!TitleRoomsOn) return;
        // title_renovation: the title has ended: today's water light again (the game's own pool keeps Today until Red picks).
        EndTitlePools();
        for (var i = 0; i < MaxRooms; i++)
        {
            var v = pool[i]?.vignette;
            if (v?.root == null) continue;
            // Into the reused scratch list (no array), then onto the queue.
            v.root.GetComponentsInChildren(true, releaseLightDataScratch);
            for (var k = 0; k < releaseLightDataScratch.Count; k++)
                if (releaseLightDataScratch[k] != null) releaseLightData.Add(releaseLightDataScratch[k]);
            releaseLightDataScratch.Clear();
        }
    }

    void SwapToVignetteLamps(RoomSlot room, FrontRoomsTitleVignette v)
    {
        if (room.roomLights == null || room.ownLights == null) return;
        // The slot's own troffers go dark before the channels move (their Lights off, their lenses at rest), through the L03
        // drive (the vignette is not theirs).
        var keep = room.vignette;
        room.vignette = null;
        for (var i = 0; i < room.roomLights.Length; i++) SetFixtureOutput(room, i, 0f, false);
        room.vignette = keep;
        for (var i = 0; i < room.roomLights.Length; i++)
        {
            var has = i < v.Count && v.lights[i] != null;
            room.roomLights[i] = has ? v.lights[i] : null;
            room.lightBaseIntensity[i] = has ? v.baseIntensity[i] : 0f;
            room.lightWasEnabled[i] = has;
            room.lightDiffusers[i] = i < v.lens.Length ? v.lens[i] : null;
            room.lightDiffuserKit[i] = false;
            // a vignette's own lamps: a second lens rides its 'second' slot (Q2's pair: SecondDrive.LensBlock), never these
            if (room.lightDiffusersB != null && i < room.lightDiffusersB.Length) room.lightDiffusersB[i] = null;
            if (room.lightDiffuserSquare != null && i < room.lightDiffuserSquare.Length) room.lightDiffuserSquare[i] = false;
            room.lightSecond[i] = i < v.second.Length ? v.second[i] : null;
            room.lightHalo[i] = i < v.halo.Length ? v.halo[i] : null;
            if (has) v.lights[i].bounceIntensity = diffuseCoefficient;
        }
        if (!v.keepSlotFixtures && room.fixtures != null)
            for (var i = 0; i < room.fixtures.Length; i++)
                if (room.fixtures[i] != null) room.fixtures[i].gameObject.SetActive(false);
    }

    void RestoreSlotLamps(RoomSlot room)
    {
        if (room.roomLights == null || room.ownLights == null) return;
        for (var i = 0; i < room.roomLights.Length; i++) SetFixtureOutput(room, i, 0f, false);
        for (var i = 0; i < room.roomLights.Length; i++)
        {
            room.roomLights[i] = room.ownLights[i];
            room.lightBaseIntensity[i] = room.ownBaseIntensity[i];
            room.lightWasEnabled[i] = room.ownWasEnabled[i];
            room.lightDiffusers[i] = room.ownDiffusers[i];
            room.lightDiffuserKit[i] = room.ownDiffuserKit[i];
            if (room.lightDiffusersB != null && room.ownDiffusersB != null && i < room.lightDiffusersB.Length && i < room.ownDiffusersB.Length)
                room.lightDiffusersB[i] = room.ownDiffusersB[i];
            if (room.lightDiffuserSquare != null && room.ownDiffuserSquare != null && i < room.lightDiffuserSquare.Length && i < room.ownDiffuserSquare.Length)
                room.lightDiffuserSquare[i] = room.ownDiffuserSquare[i];
            room.lightSecond[i] = null;
            room.lightHalo[i] = null;
        }
        if (room.fixtures != null)
            for (var i = 0; i < room.fixtures.Length; i++)
                if (room.fixtures[i] != null) room.fixtures[i].gameObject.SetActive(true);
    }

    /// <summary>The slot's carpet box and its two raised rails (BuildRoom's "left / right baseboard", a 16 cm band 10 cm over the
    /// floor) for the family standing in it. title_renovation: a Level 0 slot puts the rails away too while a programme plays
    /// (the game's Level 0 walls have no base: MapWorld.AddWallFaces gives the 0.10 m rubber base to Office faces only); Today,
    /// WebGL and the legacy playable cycle keep them.</summary>
    void ShowSlotShell(RoomSlot room, FrontRoomsTitleVignette v)
    {
        if (room.shellFloor != null) room.shellFloor.SetActive(v == null || !v.hideShellFloor);
        var rails = v != null ? !v.hideBaseboards : !TitleRoomsOn || IsPlayable;
        if (room.shellBaseboards != null)
            for (var i = 0; i < room.shellBaseboards.Length; i++)
                if (room.shellBaseboards[i] != null) room.shellBaseboards[i].SetActive(rails);
    }

    /// <summary>The pool's water (and anything else that costs only while seen): on while the room is lit and connected.
    /// title_renovation: the dark pool's four niches are wet niches of its water while it is on (FrontRoomsWaterSubmerged: their
    /// light comes back up out of the basin, half of it spread over the water at the Recommended water light); Play only.</summary>
    static void SetSeenOnly(FrontRoomsTitleVignette v, bool on)
    {
        if (v?.seenOnly == null) return;
        for (var i = 0; i < v.seenOnly.Length; i++)
            if (v.seenOnly[i] != null && v.seenOnly[i].enabled != on) v.seenOnly[i].enabled = on;
        if (!Application.isPlaying || v.lights == null) return;
        // STREAM-POOL: both pool rooms name their wet niches (P2-A in the basins' walls); a vignette that names none and is the dark
        // pool registers every lamp, as before
        var niches = v.niches != null && v.niches.Length > 0 ? v.niches : v.family == TitleFamily.DarkPool ? v.lights : null;
        if (niches == null) return;
        for (var i = 0; i < niches.Length; i++)
        {
            var light = niches[i];
            if (light == null) continue;
            var k = Array.IndexOf(v.lights, light);
            if (on) FrontRoomsWaterSubmerged.RegisterNiche(light, k >= 0 && k < v.baseIntensity.Length ? v.baseIntensity[k] : light.intensity);
            else FrontRoomsWaterSubmerged.UnregisterNiche(light);
        }
    }

    /// <summary>The title pool's water surface (null for any other family or with main's stand-in water).</summary>
    static FrontRoomsWaterSurface TitleWater(FrontRoomsTitleVignette v)
    {
        if (v?.seenOnly == null || (v.family != TitleFamily.Pool && v.family != TitleFamily.DarkPool)) return null;
        for (var i = 0; i < v.seenOnly.Length; i++)
        {
            var w = v.seenOnly[i] as FrontRoomsWaterSurface;
            if (w != null) return w;
        }
        return null;
    }

    /// <summary>title_renovation: the lit pool's caustic nets (FrontRoomsWaterSurface.causticSourceA / B) from the two live lamps of
    /// <paramref name="room"/> that light the water's centre most (scene 4's CausticLamps score, intensity x colour x (dy / r) / r2,
    /// read on the lamps' steady output: at connect they have not struck yet); none for the dark pool (no live lamp above its
    /// water) and none with <paramref name="room"/> null (the vignette leaves its slot).</summary>
    void SetTitleCaustics(RoomSlot room, FrontRoomsTitleVignette v)
    {
        var water = TitleWater(v);
        if (water == null) return;
        Light a = null, b = null;
        if (room != null && v.family == TitleFamily.Pool && room.roomLights != null && v.root != null)
        {
            var c = v.root.transform.TransformPoint(new Vector3(0f, FrontRoomsTitleVignettes.PoolWater, RoomLength * .5f));
            float sa = 0f, sb = 0f;
            // STREAM-POOL: a pool's own lamps light the water through their bounces (P1-A's up-light lights the ceiling); with its
            // basins either side of the causeway, the nets come from the best bounce on each side (one body, two sources)
            var split = v.follow != null && v.follow.Length > 0;
            for (var i = 0; i < room.roomLights.Length; i++)
            {
                var follower = split && i < v.follow.Length ? v.follow[i] : null;
                var l = split ? follower : room.roomLights[i];
                if (l == null || (room.lampDead != null && i < room.lampDead.Length && room.lampDead[i])) continue;
                var intensity = follower != null ? (i < v.followBase.Length ? v.followBase[i] : l.intensity)
                    : room.lightBaseIntensity != null && i < room.lightBaseIntensity.Length ? room.lightBaseIntensity[i] : l.intensity;
                var d = l.transform.position - c;
                if (d.y <= .1f) continue;
                var r2 = d.sqrMagnitude;
                if (r2 >= l.range * l.range) continue;
                var score = intensity * Mathf.Max(l.color.maxColorComponent, .01f) * (d.y / Mathf.Sqrt(r2)) / Mathf.Max(r2, .25f);
                if (split)
                {
                    // side A is -x, side B +x; on a tie the lamp nearer the room's middle (z) wins, then the first
                    var left = l.transform.position.x < c.x;
                    score -= Mathf.Abs(l.transform.position.z - c.z) * 1e-4f;
                    if (left) { if (a == null || score > sa) { a = l; sa = score; } }
                    else if (b == null || score > sb) { b = l; sb = score; }
                    continue;
                }
                if (score > sa) { b = a; sb = sa; a = l; sa = score; }
                else if (score > sb) { b = l; sb = score; }
            }
        }
        var radius = v.causticRadius > 0f ? v.causticRadius : TitleCausticRadius;
        if (water.causticSourceA == a && water.causticSourceB == b && water.causticSourceRadius == radius) return;
        water.causticSourceA = a;
        water.causticSourceB = b;
        water.causticSourceRadius = radius;
        if (water.isActiveAndEnabled) water.RefreshSubmerged();
    }

    /// <summary>After a rebase the water re-registers at its new place (its box is taken in world space when it is enabled).</summary>
    void RefreshSeenOnly()
    {
        for (var i = 0; i < MaxRooms; i++)
        {
            var v = pool[i]?.vignette;
            if (v?.seenOnly == null) continue;
            for (var k = 0; k < v.seenOnly.Length; k++)
            {
                var b = v.seenOnly[k];
                if (b == null || !b.enabled) continue;
                b.enabled = false;
                b.enabled = true;
            }
        }
    }

    // ------------------------------------------------------------------------------------------------- what a family changes
    Material RoomWallMaterial(RoomSlot room) => room?.vignette?.wall != null ? room.vignette.wall : ProfileMaterial(profileWallMaterials, room == null ? RoomRule.Lobby : room.rule, wallMaterial);
    Material RoomFloorMaterial(RoomSlot room) => room?.vignette?.floor != null ? room.vignette.floor : ProfileMaterial(profileFloorMaterials, room.rule, floorMaterial);
    Material RoomCeilingMaterial(RoomSlot room) => room?.vignette?.ceiling != null ? room.vignette.ceiling : ProfileMaterial(profileCeilingMaterials, room.rule, ceilingMaterial);
    static Color RoomLightColor(RoomSlot room) => room.vignette != null ? room.vignette.lampColor : ProfileLightColor(room.rule);
    static float RoomLightIntensity(RoomSlot room) => room.vignette != null ? room.vignette.slotIntensity : ProfileLightIntensity(room.rule);
    static float RoomLightRange(RoomSlot room) => room.vignette != null ? room.vignette.slotRange : ProfileLightRange(room.rule);
    static bool OwnLampsIn(RoomSlot room) => room.vignette != null && room.vignette.ownLamps;

    /// <summary>Row 4 (FamilyShadows) on the slot's own twelve L03, after RefreshRoomMaterials has set the family's range: a Level 0
    /// room and the pool cast none; a family riding them (the waiting room) casts from the lamps over its furniture, tight. A
    /// family with lamps of its own chose them when it was built. Today: untouched unless FamilyShadowsInToday.</summary>
    void ApplyShadowRoles(RoomSlot room)
    {
        if (room?.roomLights == null || room.root == null || OwnLampsIn(room)) return;
        if (TitleRoomsOn ? !FamilyShadows : !FamilyShadowsInToday) return;
        var v = room.vignette;
        int[] picks = null;
        if (v?.occluders != null && v.occluders.Length > 0)
        {
            // Every slot's L03 sit at the same room-space points (12 m rooms on the 1.2 m grid, the 192 m rebase too), so the
            // pick is made once per vignette.
            if (v.slotShadowPicks == null)
            {
                var at = new Vector3[room.roomLights.Length];
                for (var i = 0; i < at.Length; i++)
                    at[i] = room.roomLights[i] != null ? room.root.transform.InverseTransformPoint(room.roomLights[i].transform.position) : new Vector3(0f, -100f, 0f);
                v.slotShadowPicks = FrontRoomsTitleVignettes.PickShadowLamps(at, v.occluders, FamilyShadowLamps);
            }
            picks = v.slotShadowPicks;
        }
        for (var i = 0; i < room.roomLights.Length; i++)
        {
            var light = room.roomLights[i];
            if (light == null || light.type != LightType.Spot) continue;
            var tight = picks != null && Array.IndexOf(picks, i) >= 0;
            FrontRoomsTitleVignettes.SetShadowRole(light, tight, 162f, room.squareLamps ? FrontRooms.Map.ModuleUnits.SquareLightInner : 96f, light.range);
        }
    }

    /// <summary>A family lamp's lens, second renderer and halo at <paramref name="level"/> (the map's drive: the lens colour at the
    /// family's peak; the pendant's ceiling patch takes the lens's block; the red tube its coating; the halo the level).</summary>
    void ApplyVignetteLampVisual(RoomSlot room, int fixtureIndex, float level, bool enabled)
    {
        var v = room.vignette;
        var lit = enabled ? level : 0f;
        // STREAM-POOL: a lamp may carry its own lens colour and peak (the pool's niches beside its wall boxes)
        var lensColor = v.lensColors != null && fixtureIndex < v.lensColors.Length ? v.lensColors[fixtureIndex] : v.lensColor;
        var lensPeak = v.lensPeaks != null && fixtureIndex < v.lensPeaks.Length && v.lensPeaks[fixtureIndex] > 0f ? v.lensPeaks[fixtureIndex] : v.lensPeak;
        var emission = lensColor * Mathf.Lerp(.02f, lensPeak, lit);
        SyncVignetteFollower(room, fixtureIndex);
        if (room.lightDiffusers != null && fixtureIndex < room.lightDiffusers.Length && room.lightDiffusers[fixtureIndex] != null)
        {
            var renderer = room.lightDiffusers[fixtureIndex];
            // Handheld row H5 (iPhone and iPad only): the drive and the level as ApplyFixtureVisual's (LensUserValue); else the block.
            if (!LensUserValue(renderer, lensColor, lensPeak, lit))
            {
                var block = room.lightDiffuserBlocks[fixtureIndex] ?? (room.lightDiffuserBlocks[fixtureIndex] = new MaterialPropertyBlock());
                renderer.GetPropertyBlock(block);
                block.SetColor("_EmissionColor", emission);
                renderer.SetPropertyBlock(block);
            }
        }
        var second = room.lightSecond != null && fixtureIndex < room.lightSecond.Length ? room.lightSecond[fixtureIndex] : null;
        if (second != null && v.secondDrive != FrontRoomsTitleVignette.SecondDrive.None)
        {
            // H5 as the lens, where the second renderer is a FrontRooms/Surface lens: the red tube's drive is its coating at full
            // (x lit, as the block's), the patch's the lens's own; any other shader (the pendant's LampGlow patch) keeps its block
            var redTube = v.secondDrive == FrontRoomsTitleVignette.SecondDrive.RedTube;
            if (!(redTube ? FrontRoomsUserValue.Enabled && LensDrive(second, v.secondColor * 1f, lit) : LensUserValue(second, lensColor, lensPeak, lit)))
            {
                var block = room.lightSecondBlocks[fixtureIndex];
                second.GetPropertyBlock(block);
                block.SetColor("_EmissionColor", v.secondDrive == FrontRoomsTitleVignette.SecondDrive.RedTube ? v.secondColor * lit : emission);
                second.SetPropertyBlock(block);
            }
        }
        var halo = room.lightHalo != null && fixtureIndex < room.lightHalo.Length ? room.lightHalo[fixtureIndex] : null;
        if (halo != null)
        {
            var block = room.lightHaloBlocks[fixtureIndex];
            halo.GetPropertyBlock(block);
            block.SetFloat("_Density", lit);
            halo.SetPropertyBlock(block);
            halo.enabled = lit > .0005f;
        }
    }

    /// <summary>STREAM-POOL (2026-11-12): a family lamp's second Light (FrontRoomsTitleVignette.follow: P1-A's bounce from its lit
    /// ceiling) takes its lamp's state and level as the lamp's own Light has them now (its level, the stream's diffuse scale, the
    /// room's door-culling fade; off while the room is dimmed or the lamp dead): set with the lamp (ApplyVignetteLampVisual) and
    /// again every tick (TickTitlePools: the fades and DimRoom move the lamp's Light without its visual).</summary>
    void SyncVignetteFollower(RoomSlot room, int fixtureIndex)
    {
        var v = room?.vignette;
        if (v?.follow == null || fixtureIndex < 0 || fixtureIndex >= v.follow.Length) return;
        var f = v.follow[fixtureIndex];
        if (f == null) return;
        var lamp = room.roomLights != null && fixtureIndex < room.roomLights.Length ? room.roomLights[fixtureIndex] : null;
        var b = room.lightBaseIntensity != null && fixtureIndex < room.lightBaseIntensity.Length ? room.lightBaseIntensity[fixtureIndex] : 0f;
        var on = lamp != null && lamp.enabled && b > 0f && !room.lightsDimmed;
        var intensity = on && fixtureIndex < v.followBase.Length ? v.followBase[fixtureIndex] * lamp.intensity / b : 0f;
        if (f.enabled != on) f.enabled = on;
        f.intensity = intensity;
    }

    void SyncVignetteFollowers(RoomSlot room)
    {
        var v = room?.vignette;
        if (v?.follow == null) return;
        for (var i = 0; i < v.follow.Length; i++) SyncVignetteFollower(room, i);
    }

    /// <summary>The flicks a pool room's own lamp strikes with (STREAM-POOL): none. P1-A is a metal-halide lamp (it comes up
    /// over its warm-up, never with a flick) and P2-A an incandescent one (filament lag only).</summary>
    public const int PoolLampFlicks = 0;

    /// <summary>The family's lamp odds and, for Run!, the RESET re-strike as the reveal: from the entrance toward the far door,
    /// one cell every 0.15 s from 0.45 s, one flick, then a rise from 0.35 over 0.4 s (FrontRoomsRunRig's resetRiseStart,
    /// resetCellSeconds, resetRise; Red: "一个一个灯光熄灭，一个一个灯光在亮").
    /// title_renovation: in the pool rooms and the waiting room each lamp strikes with at most CappedStrikeFlicks flick (its own
    /// delay, period and rise unchanged): StrikeCapped says why (photosafety, rule 11's limit of 3 flashes in any second).
    /// The pool doors (2026-11-12): a Level 0 room entered through a live pool door strikes with no flick at all (PoolDoorReveal);
    /// its delays, rises, dead and failing lamps stay as dealt.
    /// STREAM-POOL (2026-11-12): a pool room with lamps of its own (P1-A wall boxes, P2-A niches) strikes with none either
    /// (PoolLampFlicks), nothing sways (no fluorescent ballast), and its wet niches are never dealt dead (incandescent lamps on the
    /// pool's own branch: a dead niche is not the pristine pool level's ageing); its boxes keep their dealt dead roll (a dark bay).</summary>
    void ConfigureVignetteLamps(RoomSlot room)
    {
        if (PoolDoorReveal(room))
        {
            if (room.lampFlickerCount != null)
                for (var lamp = 0; lamp < room.lampFlickerCount.Length; lamp++) room.lampFlickerCount[lamp] = PoolDoorRevealFlicks;
            return;
        }
        var v = room.vignette;
        if (v == null) return;
        if (v.ownLamps && (v.family == TitleFamily.Pool || v.family == TitleFamily.DarkPool) && room.lampFlickerCount != null)
        {
            var own = Mathf.Min(v.Count, room.lampFlickerCount.Length);
            for (var lamp = 0; lamp < own; lamp++)
            {
                room.lampFlickerCount[lamp] = PoolLampFlicks;
                room.lampUnstable[lamp] = false;
                if (v.niches != null && Array.IndexOf(v.niches, v.lights[lamp]) >= 0) room.lampDead[lamp] = false;
            }
            return;
        }
        // Title families (2026-11-13): the dock deals its own lamps on top of the stream's (FrontRoomsTitleVignettes.DockLampDeal:
        // its strips strike with at most one flick, the dock light's PAR comes up on its filament, the sodium heads outside are
        // burning when the door shows them, never dealt dead); the other three new rooms keep the stream's deal (their reveals read
        // 0.0 under rule A uncapped).
        if (v.family == TitleFamily.Dock)
        {
            FrontRoomsTitleVignettes.DockLampDeal(v, room.lampFlickerCount, room.lampDelay, room.lampRevealSeconds, room.lampDead, room.lampUnstable);
            return;
        }
        if (StrikeCapped(v.family))
        {
            if (room.lampFlickerCount != null)
                for (var lamp = 0; lamp < room.lampFlickerCount.Length; lamp++)
                    if (room.lampFlickerCount[lamp] > CappedStrikeFlicks) room.lampFlickerCount[lamp] = CappedStrikeFlicks;
            return;
        }
        if (!v.chase) return;
        var n = Mathf.Min(v.Count, room.lampState.Length);
        for (var lamp = 0; lamp < n; lamp++)
        {
            room.lampDelay[lamp] = .45f + .15f * lamp;
            room.lampFlickerCount[lamp] = 1;
            room.lampFlickerPeriod[lamp] = .16f;
            room.lampFlickerOnFraction[lamp] = .5f;
            room.lampFlickerPhase[lamp] = 0f;
            room.lampRevealSeconds[lamp] = .4f;
            room.lampDead[lamp] = false;
            room.lampUnstable[lamp] = false;
        }
    }

    // ------------------------------------------------------------------------------------------------- lights off behind shut doors
    /// <summary>A title door has snapped shut behind the camera: the room behind it goes dark (its lamps keep their state).</summary>
    void DimRoom(RoomSlot room)
    {
        if (!TitleRoomsOn || room == null || room.lightsDimmed) return;
        room.lightsDimmed = true;
        if (room.roomLights != null)
            for (var i = 0; i < room.roomLights.Length; i++)
                if (room.roomLights[i] != null) room.roomLights[i].enabled = false;
        SyncVignetteFollowers(room);
        SetSeenOnly(room.vignette, false);
    }

    void UndimRoom(RoomSlot room)
    {
        if (room == null || !room.lightsDimmed) return;
        room.lightsDimmed = false;
        if (room.roomLights == null) return;
        for (var i = 0; i < room.roomLights.Length; i++)
        {
            var light = room.roomLights[i];
            if (light == null || room.lightOutputEnabled == null || i >= room.lightOutputEnabled.Length) continue;
            light.enabled = room.lightOutputEnabled[i];
        }
        SyncVignetteFollowers(room);
    }

    /// <summary>A door finished opening and connected <paramref name="next"/>: its lamps cue (WAKE: lit at once) and what costs only
    /// while seen comes on.</summary>
    void ConnectTitleRoom(RoomSlot next)
    {
        if (next.wakeLit && TitleRoomsOn) ActivateRoomLightImmediately(next);
        else ScheduleRoomLight(next);
        if (!TitleRoomsOn) return;
        // title_renovation: the pool's caustic nets from this slot's lamps, before its water registers.
        SetTitleCaustics(next, next.vignette);
        SetSeenOnly(next.vignette, true);
        // stream_feedback: the Run! room's tail is part of the room it continues: it connects with its head (its rear seal down,
        // nothing of its own to cue: the head's strips light it) and raises no TitleRoomConnected of its own.
        if (next.family == TitleFamily.RunTail) return;
        TitleRoomConnected?.Invoke(next.sequence, next.family, new Vector3(centerX, RoomHeight * .42f, next.startZ));
        if (!next.seamOpen) return;
        var tail = FindSequence(next.sequence + 1);
        if (tail == null || tail.connected) return;
        tail.connected = true;
        if (tail.rearSeal != null) tail.rearSeal.SetActive(false);
        ConnectTitleRoom(tail);
    }

    // ------------------------------------------------------------------------------------------------- the handoff (airlock)
    /// <summary>The start door always opens from a Level 0 room: when the first shut door is a family room's, the sealed room past
    /// it carries the start door (Tour and Drift build it Level 0; Descent's is turned so by EndStreamAt, unseen).
    /// Zone doors (rule S1, research/double_doors/20_design.md A3.4): the start door is also always a Level 0 DOOR (station D
    /// keeps walnut leaves, D-3), so a Level 0 room whose far door wears a family's look (the preview) hands over the same way:
    /// the sealed room past it is the airlock, and its far door is dressed Level 0 by PrepareTitleHandoff, unseen. The walk after
    /// Space is one room longer in that case only. Today (no zone look) keeps today's rule exactly.</summary>
    int AirlockTerminal(RoomSlot room)
    {
        if (!TitleRoomsOn || (room.family == TitleFamily.Level0 && room.doorZone == FrontRoomsDoubleDoorKit.Zone.Level0)) return room.sequence;
        var next = FindSequence(room.sequence + 1);
        return next != null && !next.connected ? next.sequence : room.sequence;
    }

    /// <summary>EndStreamAt: the terminal room becomes Level 0 if it is a sealed family room (Descent), the rooms behind light up
    /// again (the player may walk back), and their water comes on.</summary>
    void PrepareTitleHandoff(RoomSlot terminal)
    {
        if (!TitleRoomsOn || terminal == null) return;
        if (terminal.family != TitleFamily.Level0 && !terminal.connected)
        {
            ReleaseVignette(terminal);
            terminal.wakeLit = false;
            ResetRoomLights(terminal);
            RefreshRoomMaterials(terminal);
        }
        // Zone doors (rule S1): the start door is a Level 0 door. Here the terminal lies past the first shut door (a sealed room)
        // or is the camera's own Level 0 room whose door is already Level 0, so its far door changes unseen.
        if (terminal.door != null && terminal.doorZone != FrontRoomsDoubleDoorKit.Zone.Level0 && terminal.sequence > currentSequence)
        {
            FrontRoomsDoubleDoorKit.Dress(terminal.door, FrontRoomsDoubleDoorKit.Zone.Level0, 0);
            terminal.doorZone = terminal.door.Zone;
            terminal.doorFamilySide = terminal.door.FamilySide;
        }
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room == null || room.sequence > terminal.sequence) continue;
            UndimRoom(room);
            if (room.connected || room.sequence == currentSequence) SetSeenOnly(room.vignette, true);
        }
    }

    // ------------------------------------------------------------------------------------------------- zone doors
    // research/double_doors/20_design.md A3 (Red 2026-11-05 21:25:37, D-1 = option 2: "整扇门都换成区域的门。* 玩家在 Level 0 房间里
    // 走向下一扇门时，会先看到办公室的门，算是一点预告。"). Door s stands at the far end of room s, between rooms s and s + 1. It wears
    // the look of the room it opens into when that room is a family room (the preview from the Level 0 room before it), else the
    // look of the room it closes (the family room's exit door), else Level 0 (a door between two Level 0 rooms: today's walnut
    // pair, byte for byte). Decided in AssignTitleFamily, while the slot is sealed two shut doors away; the look-ahead never lies
    // in the shipped programmes (FamilyForSequence is fixed in advance and FamilyMinGap 5 = MaxRooms 5), and a door in view is
    // never re-dressed.

    /// <summary>The door look of a title family (Club and the dark pool are the pool's: Part B). Title families (2026-11-13): the
    /// computer room wears the Office's O-1 (an office floor's machine room; B-2's louvre would vent a halon room), the file
    /// mezzanine and the dock the back of house's B-2, the training room none (Level 0's walnut pair: SP3 is Level 0's field, and
    /// Red's 2026-11-05 19:35:21 keeps Level 0's doors).</summary>
    public static FrontRoomsDoubleDoorKit.Zone DoorZoneOf(TitleFamily family)
    {
        switch (family)
        {
            case TitleFamily.Office:
            case TitleFamily.Computer: return FrontRoomsDoubleDoorKit.Zone.Office;
            case TitleFamily.Waiting: return FrontRoomsDoubleDoorKit.Zone.NightPost;
            case TitleFamily.Low:
            case TitleFamily.Files:
            case TitleFamily.Dock: return FrontRoomsDoubleDoorKit.Zone.BackOfHouse;
            case TitleFamily.Run:
            case TitleFamily.RunTail: return FrontRoomsDoubleDoorKit.Zone.Run;
            case TitleFamily.Pool:
            case TitleFamily.DarkPool:
            case TitleFamily.Club: return FrontRoomsDoubleDoorKit.Zone.Pool;
            default: return FrontRoomsDoubleDoorKit.Zone.Level0;
        }
    }

    /// <summary>The look of <paramref name="room"/>'s far door; side +1 when the family room is on its +Z side (it opens into it),
    /// -1 on its -Z side. A family whose look this build does not carry counts as Level 0 (Pool until Build B).</summary>
    FrontRoomsDoubleDoorKit.Zone DoorZoneFor(RoomSlot room, out int side)
    {
        side = 0;
        if (!TitleRoomsOn || FrontRoomsDoubleDoorKit.Today || room == null) return FrontRoomsDoubleDoorKit.Zone.Level0;
        var ahead = DoorZoneOf(FamilyForSequence(room.sequence + 1));
        if (ahead != FrontRoomsDoubleDoorKit.Zone.Level0 && FrontRoomsDoubleDoorKit.ZoneBuilt(ahead)) { side = 1; return ahead; }
        var own = DoorZoneOf(room.family);
        if (own != FrontRoomsDoubleDoorKit.Zone.Level0 && FrontRoomsDoubleDoorKit.ZoneBuilt(own)) { side = -1; return own; }
        return FrontRoomsDoubleDoorKit.Zone.Level0;
    }

    /// <summary>The slot's far door takes its look (the last step of AssignTitleFamily). Development builds log a re-dress of a
    /// door the camera may see (the current room's or the next one's).</summary>
    void DressSlotDoor(RoomSlot room)
    {
        if (room?.door == null) return;
        int side;
        var zone = DoorZoneFor(room, out side);
        if (zone == room.doorZone && side == room.doorFamilySide) return;
        if (initialized && Debug.isDebugBuild && room.sequence <= currentSequence + 1)
            Debug.LogWarning("[FrontRooms3D] zone doors: R" + room.sequence + "'s door re-dressed while it may be seen (" + room.doorZone + " -> " + zone + ")");
        FrontRoomsDoubleDoorKit.Dress(room.door, zone, side);
        room.doorZone = room.door.Zone;
        room.doorFamilySide = room.door.FamilySide;
    }

    /// <summary>BuildDoor: every look this programme's families need, built on the slot's pair once and switched off.</summary>
    void PrepareDoorZones(RoomSlot room)
    {
        if (!TitleRoomsOn || FrontRoomsDoubleDoorKit.Today || room?.door == null) return;
        var families = WantedFamilies(false);
        for (var i = 0; i < families.Length; i++) FrontRoomsDoubleDoorKit.Prepare(room.door, DoorZoneOf(families[i]));
    }

    // ------------------------------------------------------------------------------------------------- title look and rebase
    /// <summary>The title camera takes the family's reflection zone as it crosses into a room (before the handoff only).
    /// title_renovation: first, in every Play tick (after Space too: the player may walk back), the pool rooms (TickTitlePools).
    /// title_firstdraw: then, until Space, the family rooms' textures read ahead of their first draw (TickTitleTextures, Editor only).</summary>
    void UpdateTitleLook()
    {
        TickTitlePools();
        if (!Application.isPlaying || frozen || startRequested) return;
        TickTitleTextures();
        var room = FindSequence(currentSequence);
        if (room == null || room.sequence == titleLookSequence) return;
        var first = titleLookSequence == int.MinValue;
        titleLookSequence = room.sequence;
        if (first && room.family == TitleFamily.Level0) return;   // Initialize already set Level 0
        FrontRoomsLook.SetZoneReflection(ReflectionZoneOf(room), .5f);
    }

    static FrontRoomsLook.ReflectionZone ReflectionZoneOf(RoomSlot room)
    {
        var name = room.vignette != null ? room.vignette.reflectionZone : "Level0";
        FrontRoomsLook.ReflectionZone zone;
        if (!string.IsNullOrEmpty(name) && Enum.TryParse(name, out zone) && Enum.IsDefined(typeof(FrontRoomsLook.ReflectionZone), zone)) return zone;
        // The pool's cubes come with the pool look: until then the dead pool takes the dead-lamp cube, the lit one Level 0's.
        return name == "PoolDead" ? FrontRoomsLook.ReflectionZone.DeadLamp : FrontRoomsLook.ReflectionZone.Level0;
    }

    // ------------------------------------------------------------------------------------------------- the pool rooms (title_renovation)
    /// <summary>Every Play tick (UpdateTitleLook, before its early returns): each pool vignette standing in a slot. The lit pool's
    /// glaze is captured the first tick its room is drawn (door culling, row 1: the room just past the first shut door, so the
    /// camera is still one room back and the room is dark; a room behind two shut doors is not drawn and never captured) and
    /// follows the room's lamps from then on. The water light statics are Recommended while any title pool water is on (its
    /// room connected: the water is the room's visible part), Today when none is and once the title has ended.</summary>
    void TickTitlePools()
    {
        if (!Application.isPlaying || !initialized) return;
        var dt = Mathf.Min(Time.deltaTime, .1f);
        var waterOn = false;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            var v = room?.vignette;
            if (v == null || (v.family != TitleFamily.Pool && v.family != TitleFamily.DarkPool)) continue;
            // STREAM-POOL: the wall boxes' bounces follow their boxes through the door-culling fades and the dimming
            SyncVignetteFollowers(room);
            var water = TitleWater(v);
            if (water != null && water.isActiveAndEnabled) waterOn = true;
            var g = v.glaze;
            if (g == null) continue;
            if (!g.Captured && !g.Capturing && !titlePoolsEnded && room.portalDrawn && !room.lightsDimmed && room.root != null
                && room.root.activeInHierarchy && FrontRoomsTitlePoolGlaze.Supported)
                CaptureTitleGlaze(room, g);
            g.Tick(dt, TitleLampLevel(room));
        }
        SetTitleWaterLight(waterOn && !titlePoolsEnded);
    }

    void CaptureTitleGlaze(RoomSlot room, FrontRoomsTitlePoolGlaze g)
    {
        // Both door lines keep today's cube: this room's far pair and its entry pair (the previous slot's, swinging into it).
        var previous = FindSequence(room.sequence - 1);
        titleDoorRoots[0] = room.leftDoor;
        titleDoorRoots[1] = room.rightDoor;
        titleDoorRoots[2] = room.doorFrame;
        titleDoorRoots[3] = previous?.leftDoor;
        titleDoorRoots[4] = previous?.rightDoor;
        titleDoorRoots[5] = previous?.doorFrame;
        bool ok;
        var v = room.vignette;
        if (v != null && v.ownLamps && v.follow != null && v.follow.Length > 0 && room.roomLights != null)
        {
            // STREAM-POOL: a pool with its own lamps (P1-A, P2-A): the probe's faces see the boxes' up-lights and their bounces at their
            // steady output (the up-light lights the ceiling the glaze holds, the bounce the room), and no lens copy (P1-A's glass is
            // seen only from above; the niches stand under the water, out of a probe that leaves the water out)
            var n = room.roomLights.Length;
            var lights = new Light[n * 2];
            var dead = new bool[n * 2];
            var steady = new float[n * 2];
            for (var i = 0; i < n; i++)
            {
                lights[i] = room.roomLights[i];
                lights[n + i] = i < v.follow.Length ? v.follow[i] : null;
                var d = room.lampDead != null && i < room.lampDead.Length && room.lampDead[i];
                dead[i] = dead[n + i] = d;
                steady[i] = room.lightBaseIntensity != null && i < room.lightBaseIntensity.Length ? room.lightBaseIntensity[i] : 0f;
                steady[n + i] = i < v.followBase.Length ? v.followBase[i] : 0f;
            }
            ok = g.Capture(room.root.transform, null, lights, dead, steady, titleDoorRoots, streamCamera);
        }
        else ok = g.Capture(room.root.transform, room.lightDiffusers, room.lightDiffusersB, room.roomLights, room.lampDead, room.lightBaseIntensity, titleDoorRoots, streamCamera);
        for (var i = 0; i < titleDoorRoots.Length; i++) titleDoorRoots[i] = null;
        if (ok && Debug.isDebugBuild)
            Debug.Log("[FrontRooms3D] title pool glaze: R" + room.sequence + " probe capture " + g.Captures + " (" + g.ProxyCount + " lamp copies at gain "
                + FrontRoomsTitlePoolGlaze.ProxyGain + ", " + g.AnchoredCount + " tile renderers on the probe, " + g.OffAxisCount + " walnut renderers off it), "
                + g.LastCaptureCpuMs.ToString("0.00", System.Globalization.CultureInfo.InvariantCulture) + " ms to ask, connected " + room.connected);
    }

    /// <summary>The room's light now: the mean output of its live lamps over their steady output (0 dark, about 0.9 every live
    /// lamp steady: the stream's diffuse scale), what the glaze's brightness follows.</summary>
    static float TitleLampLevel(RoomSlot room)
    {
        if (room?.roomLights == null) return 0f;
        var sum = 0f;
        var n = 0;
        for (var i = 0; i < room.roomLights.Length; i++)
        {
            var l = room.roomLights[i];
            if (l == null || (room.lampDead != null && i < room.lampDead.Length && room.lampDead[i])) continue;
            var b = room.lightBaseIntensity != null && i < room.lightBaseIntensity.Length ? room.lightBaseIntensity[i] : 0f;
            n++;
            if (b > 0f && l.enabled && l.gameObject.activeInHierarchy) sum += Mathf.Clamp01(l.intensity / b);
        }
        return n > 0 ? sum / n : 0f;
    }

    /// <summary>游戏视觉's water light statics (global; nobody else in the game sets them): Recommended while this title wants it,
    /// Today again when it stops. Only a change this stream made is ever undone.</summary>
    void SetTitleWaterLight(bool on)
    {
        if (on == titleWaterLight) return;
        titleWaterLight = on;
        FrontRoomsWaterSubmerged.SetWaterLight(on ? FrontRoomsWaterSubmerged.WaterLightLook.Recommended : FrontRoomsWaterSubmerged.WaterLightLook.Today);
    }

    /// <summary>The title has ended (the start door shut for good, or the stream goes): Today's water light, no glaze capture in
    /// flight, no camera hook; title_firstdraw: the read-ahead requests go (EndTitleTextures).</summary>
    void EndTitlePools()
    {
        titlePoolsEnded = true;
        SetTitleWaterLight(false);
        FrontRoomsTitlePoolGlaze.EndAll();
        EndTitleTextures(true);
    }

    void OnDestroy()
    {
        if (TitleRoomsOn) EndTitlePools();
        if (stationFaceStream == this) stationFaceStream = null;
    }

    /// <summary>The rebase moves every world-projected print by a multiple of 192 m; a family's print may not divide it (a 12 in
    /// VCT), so it waits until only a Level 0 room can be seen: the camera in a Level 0 room whose far door is shut, the door
    /// behind shut or Level 0 behind it.</summary>
    bool TitleRebaseAllowed()
    {
        var room = FindSequence(currentSequence);
        if (room == null) return true;
        if (room.family != TitleFamily.Level0 || room.doorOpen || room.doorOpening) return false;
        var previous = FindSequence(room.sequence - 1);
        return previous == null || previous.family == TitleFamily.Level0 || (!previous.doorOpen && !previous.doorOpening);
    }

    // ------------------------------------------------------------------------------------------------- first-draw textures
    /// <summary>title_firstdraw (game visual, 2026-12-05; tech_art's final probe 12-05 16:1x, f102 of final_1 / final_2): the Editor
    /// loads a Material without its textures and reads them at its first draw, inside the game camera's render. A family room is first
    /// drawn when door culling shows it past the next shut door (UpdatePortals: the camera 4.75 m from the door before that one): the
    /// Office at the title's 1.25 m read its textures in that frame (160 ms cold, 53 ms warm), the Run! room at 13.25 m (11 ms). So the
    /// rooms Initialize builds next (sequences FirstTitleFamilySequence to MaxRooms - 1: their families' bank vignettes and the slot
    /// surfaces they bring) are asked for here, at the end of the bank's build, under the startup curtain, with Resources.LoadAsync
    /// (FrontRoomsFirstDrawTextures); TickTitleTextures then looks at one pool room a frame that is not drawn yet (each recycle brings
    /// a new one, a room or more ahead of its first draw). What is drawn does not change. Players run none of it: they read a
    /// material's textures with the material.</summary>
    [System.Diagnostics.Conditional("UNITY_EDITOR")]
    void BeginTitleTextures()
    {
#if UNITY_EDITOR
        if (!Application.isPlaying || vignettes == null) return;
        titleTextures = new FrontRoomsFirstDrawTextures();
        for (var i = 0; i < titleTexturesSequence.Length; i++) titleTexturesSequence[i] = int.MinValue;
        var families = new System.Text.StringBuilder();
        for (var s = FirstTitleFamilySequence; s < MaxRooms; s++)
        {
            var family = FamilyForSequence(s);
            var v = family == TitleFamily.Level0 ? null : vignettes[(int)family];
            if (v == null) continue;
            titleTextures.Add(v.root);
            titleTextures.Add(v.wall);
            titleTextures.Add(v.floor);
            titleTextures.Add(v.ceiling);
            families.Append(families.Length > 0 ? ", " : "").Append(family);
        }
        titleTexturesFirst = titleTextures.Requested;
        titleTexturesFamilies = families.ToString();
        titleTexturesFrom = Time.realtimeSinceStartup;
        titleTexturesFrame = Time.frameCount;
#endif
    }

    /// <summary>Each title tick until Space (UpdateTitleLook): the first rooms' line once their textures are read (the stream ticks
    /// from the title's first frame, so the line says by which frame), then at most one pool room ahead of the camera that is not
    /// drawn yet and whose sequence was not looked at. No allocation when there is nothing to ask for.</summary>
    [System.Diagnostics.Conditional("UNITY_EDITOR")]
    void TickTitleTextures()
    {
#if UNITY_EDITOR
        if (titleTextures == null) return;
        if (titleTexturesFirst >= 0 && titleTextures.CountDone() >= titleTexturesFirst)
        {
            var first = FindSequence(FirstTitleFamilySequence);
            Debug.Log("[FrontRooms3D] TITLE TEXTURES - " + titleTexturesFirst + " textures of the first family rooms (" + titleTexturesFamilies
                + "), asked for at frame " + titleTexturesFrame + ", read by frame " + Time.frameCount + " ("
                + ((Time.realtimeSinceStartup - titleTexturesFrom) * 1000f).ToString("0", System.Globalization.CultureInfo.InvariantCulture) + " ms), "
                + (first != null && first.portalDrawn ? "after" : "before") + " room " + FirstTitleFamilySequence
                + "'s first draw (the Editor reads a material's textures at its first draw; players with the material)");
            titleTexturesFirst = -1;
        }
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room?.root == null || room.portalDrawn || room.sequence < currentSequence || titleTexturesSequence[i] == room.sequence) continue;
            titleTexturesSequence[i] = room.sequence;
            titleTextures.Add(room.root);
            titleTexturesRooms++;
            break;
        }
#endif
    }

    /// <summary>The title has ended (EndTitlePools) or is built again (BeginTitleRooms): the requests go; the textures stay loaded
    /// while the rooms' materials refer to them.</summary>
    [System.Diagnostics.Conditional("UNITY_EDITOR")]
    void EndTitleTextures(bool log)
    {
#if UNITY_EDITOR
        if (titleTextures == null) return;
        if (log)
            Debug.Log("[FrontRooms3D] TITLE TEXTURES - " + titleTextures.Requested + " textures asked for ahead of the first draw of "
                + titleTexturesRooms + " title rooms, " + titleTextures.CountDone() + " read when the title ended");
        titleTextures.Release();
        titleTextures = null;
        titleTexturesFirst = -1;
        titleTexturesRooms = 0;
#endif
    }

    // ------------------------------------------------------------------------------------------------- teardown
    /// <summary>DisposeOneRoom: one bank vignette (not standing in a room) a call, then the bank. False when nothing is left.</summary>
    bool DisposeOneTitleBankPiece()
    {
        if (titleBank == null) return false;
        if (vignettes != null)
            for (var i = 0; i < vignettes.Length; i++)
            {
                var v = vignettes[i];
                if (v == null || v.inSequence >= 0) continue;
                vignettes[i] = null;
                if (v.root != null) Destroy(v.root);
                return true;
            }
        Destroy(titleBank.gameObject);
        titleBank = null;
        return true;
    }

    // ------------------------------------------------------------------------------------------------- edit-mode preview
    /// <summary>The edit-mode reference (Red 10-31: every room viewable): after the five profiles, one room per family vignette,
    /// doors open, lamps on. Only while Programme is not Today, so today's preview is unchanged.</summary>
    void BuildTitleFamilyPreview(int firstIndex)
    {
        if (!TitleRoomsOn || vignettes == null) return;
        var index = firstIndex;
        for (var f = 1; f < vignettes.Length; f++)
        {
            var v = vignettes[f];
            // stream_feedback: the tail's cover stands in the slot after the Run! room (below), never on its own.
            if (v == null || (TitleFamily)f == TitleFamily.RunTail) continue;
            var room = new RoomSlot { sequence = index, rule = RoomRule.Lobby, startZ = index * RoomLength };
            room.endZ = room.startZ + RoomLength;
            room.root = new GameObject("Title room " + index + " / " + (TitleFamily)f);
            room.root.transform.SetParent(transform, false);
            room.root.transform.localPosition = new Vector3(0f, 0f, room.startZ);
            BuildRoom(room, index);
            AttachVignette(room, v, index);
            // Zone doors: the family's own door at the far end (its exit door's look).
            FrontRoomsDoubleDoorKit.Dress(room.door, DoorZoneOf(v.family), -1);
            room.doorZone = room.door.Zone;
            room.doorFamilySide = room.door.FamilySide;
            SetSeenOnly(v, true);
            ResetRoomLights(room);
            RefreshRoomMaterials(room);
            room.doorProgress = 1f;
            ApplyDoorPose(room);
            ActivateRoomLightImmediately(room);
            index++;
            if ((TitleFamily)f != TitleFamily.Run) continue;
            // The Run! room's 24 m corridor runs on through the next slot: its seam and the tail's cover there.
            var cover = vignettes[(int)TitleFamily.RunTail];
            if (cover == null) continue;
            var tail = new RoomSlot { sequence = index, rule = RoomRule.Lobby, startZ = index * RoomLength };
            tail.endZ = tail.startZ + RoomLength;
            tail.root = new GameObject("Title room " + index + " / " + TitleFamily.RunTail);
            tail.root.transform.SetParent(transform, false);
            tail.root.transform.localPosition = new Vector3(0f, 0f, tail.startZ);
            BuildRoom(tail, index);
            room.seamParts = CollectSeamParts(room);
            for (var i = 0; i < room.seamParts.Length; i++)
                if (room.seamParts[i] != null) room.seamParts[i].SetActive(false);
            room.seamOpen = true;
            AttachVignette(tail, cover, index);
            FrontRoomsDoubleDoorKit.Dress(tail.door, DoorZoneOf(TitleFamily.RunTail), -1);
            tail.doorZone = tail.door.Zone;
            tail.doorFamilySide = tail.door.FamilySide;
            if (tail.rearSeal != null) tail.rearSeal.SetActive(false);
            ResetRoomLights(tail);
            RefreshRoomMaterials(tail);
            tail.doorProgress = 1f;
            ApplyDoorPose(tail);
            index++;
        }
    }
}
