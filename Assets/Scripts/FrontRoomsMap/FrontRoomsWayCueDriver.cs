using System.Collections.Generic;
using FrontRooms.Map;
using Unity.Collections;
using UnityEngine;

/// <summary>
/// The wallpaper cue's writer (A + M4 + V1; Documentation/research/cue_driver/CUE_DRIVER_INTERFACE.md v0.2.4, the
/// pursuit rules of RELAY_PURSUIT_REDESIGN.md 9.6 and G7): a state machine per map cell that turns the arrows of the
/// walls along the route (FrontRoomsWayfinding) and steps their rows, written to the shader as globals:
///   _FR_WayCells  64 x 64 RGBA8, one texel per cell, toroidal (cell.x &amp; 63, cell.y &amp; 63): R from-state, G
///                 to-state, B the cross-fade (0..255), A route dir + 4 x message
///   _FR_WayOrigin xy the world x/z of the map root (cell 0's corner; whole 192 m periods from any other), z 3 m, w 1
/// States: 0 the live print, 1-3 the three 30-degree turn clicks (3 fitted), 4-8 the flow clicks (6 a loop).
/// - Stage 1 (WarnStageChanged 0 to 1 or 2): the room set's cells (FrontRoomsWayfinding.RoomSet, the warning lamps'
///   own) turn on the calm route, clicks at +0.20 / +0.50 / +0.80 s, no stepping; never a cell within 2 cells of the
///   Relay or in its room, tested once, as a cell starts to turn (a turned cell holds when it comes near; one held
///   back is not tried again while it stays in the set, so its turning never reads out the Relay leaving). The set
///   follows the player: cells it leaves turn back, cells it gains turn. 2 to 1 changes nothing; 0 turns back every
///   cell that is not retracting (0.15 s clicks).
/// - Chase (StateChanged(Chase); idempotent, BreakDoor inside it changes nothing): a wave leaves the room set at
///   8 m/s over open ways (cells no open way reaches: 1.4 x their straight distance). A cell turns as it arrives
///   (0.12 s clicks) on the pressure route where it reaches while a door qualifies, else the calm one
///   (FrontRoomsWayfinding.ChaseRoute), then steps 4 clicks a second. No Relay exclusion: in a chase the player has
///   seen it. A row steps only where FrontRoomsWayfinding.StepAllowed says so (系统设计's 9.6 ruling, 2026-10-22: a
///   stepping row never urges the player toward the Relay): with no door that qualifies the room set keeps its calm
///   turn and no row steps, though the wave still turns the cells; a row whose way on comes to lead toward the Relay
///   as it moves stops on its fitted state while the wave runs (the pressure route is kept current through the wave).
///   Through the retract a row finishes its loop unasked (interface 3; review m3 is open with 平面视觉 and 系统设计).
/// - Any exit from {Chase, BreakDoor}: the wave retracts outside-in over 2 s; each cell finishes its loop, then
///   turns back (0.15 s clicks), except the room set while the stage is 1 or 2, which lands
///   turned on the calm route (turning back first when the pressure dir differs; a wave turn waiting on a turn-back
///   starts one back-click after it, so the last fade to the print finishes). Cells the wave had not reached stay put.
/// - Lamps first, arrows second (A97 / A98, Red 2026-12-09 "全部按推荐"; 50_lamp_territory.md §3.1): with the run's W1 lamps
///   handed over (RunWarnLamps), an entry from stage 0 waits until the episode's first burst has ended (its sag, or the
///   length of an audio-only one, so after the sound), at most FirstBurstWaitCap s when no burst comes; meanwhile the driver's
///   stage stays 0, so nothing of the stage turns. 0 cancels the wait, 1 <-> 2 is kept, a chase ends it at once (the wave over
///   the stage). Room-set changes inside an episode, stage 2, the wave and the lean are as before. Tools and tests (no lamps
///   handed over) turn at once.
/// - Precedence: Caught (freeze: no new clicks, a cross-fade under way finishes) over the wave over the stage over the
///   lean; the stage seen during a wave is applied as the retract lands.
/// - Lean (Red 2026-12-09 in 交互设计's chat 墙纸箭头引导机制, all as recommended, after the 12-06 playtest; 20_design.md
///   section 3 A): while the Relay is at stage 0 with no wave, the lost watch's stage (FrontRoomsLostWatch.Stage, read each
///   step) leans the room set's cells on the calm route and holds them there: stage 1 one click (30 degrees, state 1), stage
///   2 and 3 two clicks (60 degrees, state 2). The full arrow and the stepping stay the Relay's: a warning raises the leaning
///   cells to 3 from where they stand, its end lowers them back to the lean (not to the print), a wave's retract lands them
///   on it. A rise sweeps out from the player (LeanFirstAt plus LeanRipple per cell of distance), so the first turn reads as a
///   change, not as the print. The lean follows the player as the stage turn does; a new leg (stage 0) turns it back.
///   Turn only everywhere, so the same on desktop, phones and WebGL. ArrowsTurned says "lean 1" or "lean 2".
/// - Reduce Motion (CAMERA MOTION off, FrontRoomsPrintDriver's switch), the WebGL tier and phones (C34): turn only, no flow clicks,
///   the wave a one-time turn as it passes. Same states, same timing.
/// - T0 motion (Red 2026-12-19, Documentation/Course/CHASE_SIGNALS_RESEARCH.md 2.2 T0 and 6 item 4, "全部按推荐"; T0Motion, on):
///   the same 30-degree slices, timed after 2.2's springs. A stage turn clicks at +0.07 / +0.14 / +0.21 s (the 2 Hz spring crosses
///   the slices' half-way angles within 0.15 s; each click is held to one cross-fade, so every fade ends before the next), each cell
///   0-80 ms late by its hash and the episode (+-40 ms round the mean). The wave's turn clicks 0.07 s apart; it leaves the room set
///   at 8-12 m/s, drawn per chase from the map seed and the wave's number, each cell +-40 ms by its hash (never before the start).
///   The third click is followed by a bounce, 3 -> 2 -> 3 as a cross-fade toward the 60-degree slice: a stage turn 0.3 of the
///   slice (about 9 degrees, the spring's 10 % overshoot) out 0.09 s and back 0.10 s, the wave the whole slice (its 30 %) out
///   0.06 s and back 0.07 s, then the rows step. A cell held on the full arrow jitters by the stage only, never by the Relay:
///   12 degrees x 0.2 (stage 1), 0.5 (stage 2), 1 (the chase), drawn as the same cross-fade toward the 60-degree slice (at most
///   0.4 of it, under half a slice) on smooth noise at 3.5 Hz, so the arrow always settles back on the route and its direction
///   always reads. Turn-backs, the lean and the retract keep their timing (no overshoot). No bounce and no jitter under Reduce
///   Motion, on phones or on WebGL (PlainMotion). The tools read the states unchanged (StateOf); only the texel carries the
///   bounce and the jitter. A chase still points the doors away from it, the look unchanged (2.3).
/// - T2 motion (Red 2026-12-19 18:24 in the sub-chat 关卡设计 · 第一间房与追逐信号, after the T0 film: 「做 T2」; T2Motion, on): each
///   cell's arrows also turn continuously, written as a second global, _FR_WayTurn (RHalf 64 x 64, the same toroidal texel as
///   _FR_WayCells, read with LOAD): the turn as a fraction of the full one (0 the print, 1 fitted along the route; the overshoot
///   and the jitter are in the angle only, the shader clamps the fit scale to saturate(turn / (1 - 12/90))), and _FR_WayTurnOn 1 while any cell
///   is active (0: every turn is exactly 0, the print). FrontRooms/Surface's CueInk draws every arrow group of the face at that turn
///   behind a uniform branch on it (游戏视觉's T2 path, no new keyword or variant); _FR_WayCells is unchanged, so the T0 slices stay
///   the look wherever the shader does not read the turn, and its flow states still step the rows. The turn follows 2.2's second-order springs, solved exactly per step (frame-rate free): a
///   movement's first click sets its goal (an Up its top, a Back its bottom) with a velocity kick of r x zeta x omega x the jump;
///   a stage turn 2 Hz, zeta 0.6, r 0.5 (peak about 1.10, settled about 0.45 s), the wave 3.5 Hz, zeta 0.35, r 2 (peak about 1.40
///   at 0.12 s, settled about 0.48 s), the lean 2 Hz critically damped, every move down (turn-backs, the retract, down to the
///   lean) 1.2 Hz critically damped; the spring is chosen by where the arrow is (above the new goal: the move down) and the kick
///   is given only toward the goal. On the full arrow it jitters by the stage only, never by the Relay: 12 degrees x the T0 share
///   (0.2 stage 1, 0.5 stage 2, 1 the chase) on smooth noise at 3.5 Hz centred on the route, faded in over the turn's last 12
///   degrees, so once the spring is past 1 - 12/90 (the shader's fit point) the shown turn never drops below it; caught, the
///   noise holds its phase. Under PlainMotion every spring is critically damped at its own frequency and nothing jitters
///   (switched on mid-turn, the springs in flight stop overshooting). A machine turning back to the print rests only once its
///   arrow is within T2SettleTurn (0.005, about 0.45 degrees) of it, a turn waiting on it or not (Red 2026-12-19 about 20:30 in the
///   T2 shader's chat: 「这几帧是不行的，我希望它的变化是没有这种模糊帧的」: no frame of an arrow change mixes two pictures, so the
///   shader switches hard at 0.005 and the drop must be invisible), so the texel keeps its message and dir while the arrow still
///   turns (the old dir's faces never cut to the print) and a turn asked meanwhile waits (never starting another dir on a
///   leftover); a cell stays active, its texel's message on, until its turn has settled, and its slot reads exactly 0 from then on.
///   Forged sets turn on the same springs (the shader draws their hollow glyphs from _FR_WayTurn too). None of these waits where T2
///   cannot show (T2Visible: no RHalf). T2 switched on at run time resyncs every slot (TurnResync).
/// - Reset to all 0 on a run start, a floor change (FloorChanged: the new floor's EXIT, its station only if one was
///   set for that EXIT, the key not taken, no tie memory), the Relay parked or not yet out (StateChanged(Dormant): its
///   warning metrics reset) and a dropped or re-windowed cell (a field rebuild after streaming). Game time in
///   LateUpdate (after the map and the Relay have ticked; nothing while paused); TickForTools(dt) runs the same step.
///   Started from FrontRooms3DGame.MapRunStarted by a static hook (no game-file edit, registered at
///   SubsystemRegistration, so it binds before any listener subscribed later in the play), on the map's object, so it
///   goes with the map.
/// - M5 (tutorial 20_requests.md; MAP_ROUTE_SPEC 1, 5; A20): while the map holds a station (FloorHasStation and
///   HasStation: A26's floor-1 start group) the field's station target is its TV, StationBeaconCell on the edge
///   StationBeaconEdge, so the arrows and BeaconPath lead to the TV; the map's StationKeyTaken (its StationKeyIsTaken
///   read each step as a net) turns the key taken, and the route to the EXIT's N. Taken up at Bind and whenever the map
///   takes a station; dropped when it lets it go (ClearStation, NextFloor). A station sent by SetStationTarget (tools,
///   a later floor's M4) is left alone. No station on the map: nothing changes.
/// It reads no lamp levels (the full and near-only fixture paths behave the same) and never times a click by the
/// Relay's speed or distance. While any cell is off 0 it holds the ambient print on K00 (FrontRoomsPrintDriver
/// SetHold "cue"), since the cue slices are authored on K00. Past FrontRoomsWayfinding.MaxBuildRadius the cue is off
/// (_FR_WayOrigin.w 0): the 64-cell window no longer holds every built cell.
/// A cue starts on K00 only (Red 2026-12-05, option A): while cells are claimed but none has clicked and the ambient print
/// still shows another frame (its hold toward K00 begins with the warning or the chase itself, a 1.2 s fade), the cue's
/// clock waits, so the old frame fades out under the hold and the first click changes only the arrows (WaitForK00, capped
/// at WallSettleCapSeconds).
/// - Forged sets (C29 reopened: Red 2026-12-17 in 总控's chat, quoting "深层再出现"不完全可信"的箭头。老师很喜欢这一点。" then
///   "就这么改", and Red's own "同时不可信的箭头应该不一样"): from <see cref="ForgedFromFloor"/> (B2) down, a share of the room set's
///   turn episodes (a lean's rise from 0 or a stage-1 entry; never a stage-2 entry and never the chase wave) starts a forgery: a dead
///   end 3-12 cells off whose way out does not begin with the true route's first step, and a field toward it over a window round the
///   player. While it holds, room-set cells on the way down to it turn along the forged field with message 2 (A = dir + 8): the
///   shader draws them from the forged array (_FR_CueForged, FrontRoomsCueInk.BindForged), the same arrows as outlines without the
///   print's ink layers, so a player can learn to tell them from the building's filled ones. Turn only (states 1-3, never a flow
///   click); the Relay exclusion as for any turn; never glowing (A24: the same paper and inks). It ends when the player reaches the
///   dead end (the room set then turns true: the building's arrows point back out), walks back up past where it began, after
///   ForgedMaxSeconds, at the chase wave (which takes the walls) and at a floor change; then ForgedCooldownSeconds pass before the
///   next, at most ForgedPerFloor a floor. Deterministic per map seed, floor and episode. The forged array loads when a floor at or
///   past ForgedFromFloor begins; no forgery starts before it is ready. ArrowsTurned reports "... forged".
/// - Toward it (A112): inside the black and white round the Relay the arrows point at it, over everything above: FrontRoomsWayCueDriver.Toward.cs.
/// </summary>
public sealed partial class FrontRoomsWayCueDriver : MonoBehaviour
{
    public const int Side = FrontRoomsWayfinding.Side, Slots = FrontRoomsWayfinding.Slots;
    /// <summary>SP: while a chase runs, the pressure route is rebuilt at most this often as the Relay moves; cells take it as the wave reaches them.</summary>
    public const float PressureRefreshSeconds = .25f;
    /// <summary>The wave's step count for a cell no open way reaches from the room set: its straight distance in cells times this (the preview's rule).</summary>
    public const float UnreachedWaveFactor = 1.4f;
    /// <summary>Stage turns keep this far (cells, Chebyshev) from the Relay, as the warning lamps do.</summary>
    public const int RelayClearCells = 2;
    /// <summary>The lean (Red 2026-12-09): its first click after a rise, the delay per cell of Manhattan distance from the
    /// player (the sweep that makes the first turn read as a change), and the gap to its second click.</summary>
    public const float LeanFirstAt = .20f, LeanRipple = .12f, LeanClickGap = .30f;
    /// <summary>Forged sets (C29 reopened 2026-12-17): the first floor that has them (3 = B2), the share of turn episodes that start
    /// one, the dead end's path length from the player (cells), the search window (cells, Chebyshev), the most a floor, the rest
    /// after one ends, the longest one holds, and the slack (m) round where it began past which the player has walked back out.</summary>
    public const int ForgedFromFloor = 3, ForgedMinCells = 3, ForgedMaxCells = 12, ForgedWindow = 14, ForgedPerFloor = 3;
    public const float ForgedShare = .35f, ForgedCooldownSeconds = 75f, ForgedMaxSeconds = 150f, ForgedRegionSlack = 3f, ForgedLeaveSlack = 6f;
    /// <summary>Forged sets on (default) or off (tools, a quick A/B).</summary>
    public static bool ForgedSets { get; set; } = true;
    /// <summary>Tools: the floor the forged sets read (null: the run's).</summary>
    public static int? FloorForTools { get; set; }
    /// <summary>Tools: every turn episode on a forged floor starts a forgery (the share is skipped; the cooldown and the cap too).</summary>
    public static bool ForgeEveryEpisodeForTools { get; set; }

    const byte Idle = 0, Up = 1, Held = 2, Flow = 3, Back = 4;
    const byte StageTurn = 0, WaveTurn = 1, LeanTurn = 2;
    const byte RetractNone = 0, RetractBack = 1, RetractStage = 2;
    const float Never = float.PositiveInfinity;

    static readonly int CellsId = Shader.PropertyToID("_FR_WayCells");
    static readonly int OriginId = Shader.PropertyToID("_FR_WayOrigin");
    static readonly int TurnId = Shader.PropertyToID("_FR_WayTurn");
    static readonly int TurnOnId = Shader.PropertyToID("_FR_WayTurnOn");

    /// <summary>The run's driver (null outside a map run): M4/M6 set the station on its Way, M5 reads BeaconPath there.</summary>
    public static FrontRoomsWayCueDriver Current { get; private set; }
    /// <summary>Tests: force Reduce Motion on or off (null: the setting).</summary>
    public static bool? ReduceMotionForTools { get; set; }
    /// <summary>The chase's pressure route (on); off, a chase keeps the calm route.</summary>
    public static bool UsePressureRoute { get; set; } = true;
    /// <summary>Tools: the lost stage the lean answers (null: the lost watch's own, FrontRoomsLostWatch.Current).</summary>
    public static int? LostStageForTools { get; set; }

#if UNITY_WEBGL && !UNITY_EDITOR
    static bool WebGLTier => true;
#else
    static bool WebGLTier => false;
#endif

    /// <summary>False lets a phone run the flow clicks, to measure full arrows (C34: turn-only first, then measure).</summary>
    public static bool HandheldTurnOnly { get; set; } = true;

    /// <summary>The walls' arrows turned with the cue on (a stage, or the chase wave). The events CSV reads it (PT1).</summary>
    public static event System.Action<string> ArrowsTurned;

    /// <summary>Turn only: Reduce Motion (the same switch as FrontRoomsPrintDriver.ReduceMotion), the WebGL tier or a phone.</summary>
    public static bool TurnOnly => (ReduceMotionForTools ?? FrontRoomsSettings.CameraMotionPercent == 0) || WebGLTier
        || (HandheldTurnOnly && FrontRoomsHandheld.Active);

    // ---------- T0 motion (CHASE_SIGNALS_RESEARCH.md 2.2; Red 2026-12-19) ----------

    /// <summary>T0 on (default): the springs' timing on the existing slices (see the class notes); off: the timing before T0, as FrontRoomsCueTiming gives it.</summary>
    public static bool T0Motion { get; set; } = true;
    /// <summary>No bounce and no jitter: Reduce Motion, the WebGL tier or a phone (2.2: "Reduce Motion、手机、WebGL：不过冲、不抖").</summary>
    public static bool PlainMotion => TurnOnly || FrontRoomsHandheld.Active;
    /// <summary>T0: a stage turn's three clicks after its start (s), and the wave turn's click spacing (s): one cross-fade each.</summary>
    public static readonly float[] T0StageAt = { .07f, .14f, .21f };
    public const float T0WaveStep = .07f;
    /// <summary>T0: a stage turn's cell starts up to this late (s), by its cell hash and the episode.</summary>
    public const float T0StageSpread = .08f;
    /// <summary>T0: the wave's speed range (m/s), one draw per chase; each cell's own delay, +- this (s).</summary>
    public const float T0WaveSpeedMin = 8f, T0WaveSpeedMax = 12f, T0WaveJitter = .04f;
    /// <summary>T0 bounce (3 -> 2 -> 3, from the third click's fade end): its depth toward the 60-degree slice (1 = the whole slice), out and back (s).</summary>
    public const float T0StageBounce = .3f, T0StageBounceOut = .09f, T0StageBounceBack = .10f;
    public const float T0WaveBounce = 1f, T0WaveBounceOut = .06f, T0WaveBounceBack = .07f;
    /// <summary>T0 jitter: at most this many degrees (under half of a 30-degree slice) times the stage's share, on smooth noise at T0JitterHz.</summary>
    public const float T0JitterDegrees = 12f, T0JitterHz = 3.5f;
    /// <summary>T0 jitter's share by the driver's stage (0, 1, 2); the chase is 1. Never by the Relay's position or distance.</summary>
    public static readonly float[] T0JitterShare = { 0f, .2f, .5f };

    // ---------- T2 motion (CHASE_SIGNALS_RESEARCH.md 2.2 T2; Red 2026-12-19 18:24 「做 T2」) ----------

    /// <summary>T2 on (default): each cell's continuous turn goes to the shader as _FR_WayTurn (see the class notes); off: _FR_WayTurnOn 0, nothing else changes.</summary>
    public static bool T2Motion { get; set; } = true;
    /// <summary>T2 springs (2.2's table): frequency (Hz), damping (zeta) and response (r) of a stage turn, the wave's turn, the lean and every move down.</summary>
    public const float T2StageHz = 2f, T2StageZeta = .6f, T2StageR = .5f;
    public const float T2WaveHz = 3.5f, T2WaveZeta = .35f, T2WaveR = 2f;
    public const float T2LeanHz = 2f, T2LeanZeta = 1f, T2LeanR = 0f;
    public const float T2BackHz = 1.2f, T2BackZeta = 1f, T2BackR = 0f;
    /// <summary>T2 jitter on the full arrow: at most this many degrees times the stage's share (T0JitterShare; the chase 1), on smooth noise at T2JitterHz.</summary>
    public const float T2JitterDegrees = 12f, T2JitterHz = 3.5f;
    /// <summary>T2: a turn this close to its goal, and this slow (per second), has settled (fractions of the full turn).</summary>
    public const float T2SettleTurn = .005f, T2SettleSpeed = .02f;
    /// <summary>T2: the jitter's share eases toward the stage's (the chase's 1) with this time constant (s).</summary>
    public const float T2ShareEase = .25f;
    /// <summary>What Unity's Mathf.PerlinNoise reads where the gradient noise is 0 (its value at whole coordinates): the jitter's centre, so it sits on the route on average.</summary>
    public const float PerlinZero = .4652731f;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Boot()
    {
        // Once per Play (with or without a domain reload): one subscription.
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        Current = null;
        RunWarnLamps = null;
    }

    /// <summary>A97 §3.1: the run's W1 lamps, handed over by the game when it makes them; the bound driver's turn at an entry from
    /// stage 0 waits for their first burst of the episode. Null (tools, tests, no lamps): it turns at once, as before.</summary>
    public static FrontRoomsWarnLamps RunWarnLamps
    {
        get => runWarnLamps;
        set
        {
            if (runWarnLamps != null) runWarnLamps.WarnBurst -= OnRunWarnBurst;
            runWarnLamps = value;
            if (runWarnLamps != null) runWarnLamps.WarnBurst += OnRunWarnBurst;
        }
    }
    static FrontRoomsWarnLamps runWarnLamps;

    static void OnRunWarnBurst(Vector3 centre, int lamps) => Current?.HeardBurst();

    /// <summary>A97 §3.1: the longest an entry from stage 0 waits for its first burst (the first comes 0.3-1.0 s into the stage, M1's
    /// held lamps may put it off by their settle), so a stage with no burst (a lock-on at once) still turns.</summary>
    public const float FirstBurstWaitCap = 2.5f;
    // The wait: on, the stage it will enter, until when (the driver's clock: the cap, then the burst's end once it began), heard.
    bool burstWait, burstWaitHeard;
    int burstWaitStage;
    float burstWaitUntil;

    /// <summary>A97 §3.1, tools and tests: true while an entry from stage 0 waits for the episode's first burst.</summary>
    public bool WaitingForFirstBurst => burstWait;

    void HeardBurst()
    {
        if (!burstWait || burstWaitHeard || runWarnLamps == null) return;
        burstWaitHeard = true;
        burstWaitUntil = clock + runWarnLamps.BurstEndsIn;
    }

    static void OnMapRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        if (map == null) return;
        var driver = map.GetComponent<FrontRoomsWayCueDriver>();
        if (driver == null) driver = map.gameObject.AddComponent<FrontRoomsWayCueDriver>();
        driver.Bind(map, relay);
    }

    FrontRoomsMapWorld world;
    FrontRoomsMapHunter hunter;
    Texture2D tex;
    NativeArray<Color32> px;
    bool texDirty, originSet, holdSet, bound, tooWide;
    // T2: the turn texture (_FR_WayTurn, one half per slot), its pending upload, and the _FR_WayTurnOn last set (-1: not yet).
    Texture2D turnTex;
    NativeArray<ushort> tpx;
    bool turnDirty;
    int turnOnSet = -1;
    // T2: the jitter's noise clock (stands while caught, so the arrows hold their last angle) and its eased share; the switches
    // as the last step saw them (TurnSwitches).
    float noiseClock, jitterShare;
    bool t2Was, plainWas;
    Vector3 origin;
    float clock, nextLog;
    int stage, waveId;
    // The lean: 0 none, 1 or 2 the state the room set holds at the Relay's stage 0 (SyncLean).
    int lean;
    bool wave, frozen, paused;
    // The EXIT the station was set under (M4 may set it from a FloorChanged handler that runs before the driver's).
    GridCoord? stationExit;
    // M5: the field's station is the map's own (SyncMapStation), not one sent by SetStationTarget.
    bool mapStation;
    // D: the map's StationRevision the field's station was taken at (a re-plan's new station on the same floor is taken up again).
    int mapStationRevision = -1;

    // Per slot (cell & 63): the cell it holds and that cell's machine.
    readonly GridCoord[] cell = new GridCoord[Slots];
    readonly bool[] used = new bool[Slots], isActive = new bool[Slots], flowAfter = new bool[Slots], pending = new bool[Slots], pflow = new bool[Slots];
    readonly byte[] from = new byte[Slots], to = new byte[Slots], mode = new byte[Slots], kind = new byte[Slots], cdir = new byte[Slots];
    readonly byte[] clicks = new byte[Slots], retractMode = new byte[Slots], pdir = new byte[Slots], pkind = new byte[Slots];
    // Per slot: the state an Up stops at (TurnStates, or the lean), and the state a Back stops at (0, or the lean).
    readonly byte[] top = new byte[Slots], bottom = new byte[Slots];
    readonly float[] fadeAt = new float[Slots], baseAt = new float[Slots], next = new float[Slots], arrive = new float[Slots], retractAt = new float[Slots];
    // T0: when a cell's bounce begins (+inf: none), and whether it is the wave's (deeper and quicker) or a stage turn's.
    readonly float[] bounceAt = new float[Slots];
    readonly bool[] bounceWave = new bool[Slots];
    // T2: each slot's spring: its turn and speed (fractions of the full turn, per second), its goal, the clock it was solved to,
    // its omega (rad/s) and zeta; and the shown turn last written (the spring plus the jitter).
    readonly float[] turnY = new float[Slots], turnV = new float[Slots], turnX = new float[Slots], turnT = new float[Slots];
    readonly float[] turnW = new float[Slots], turnZ = new float[Slots], turnShown = new float[Slots];
    // T0: the turn episode (a stage entry or a chase) the stage spread is drawn for, and this chase's wave speed (m/s).
    int t0Episode;
    float waveSpeed = FrontRoomsCueTiming.WaveSpeed;
    readonly int[] flowClicks = new int[Slots], waveTag = new int[Slots], waveDist = new int[Slots];
    readonly int[] active = new int[Slots];
    int activeCount;
    // Room-set cells the Relay exclusion held back at their turn start: not tried again while they stay in the set
    // (cleared on a stage entry or turn-back, a retract's landing, and when the cell leaves the set).
    readonly bool[] excluded = new bool[Slots];
    readonly GridCoord[] excludedCell = new GridCoord[Slots];

    // The room set, and which slots are in it.
    List<GridCoord> room = new List<GridCoord>(64), oldRoom = new List<GridCoord>(64);
    readonly int[] roomMark = new int[Slots];
    readonly GridCoord[] roomMarkCell = new GridCoord[Slots];
    GridCoord roomFor;
    bool roomValid;
    int roomBuild, roomStamp;

    // The wave's walk from the room set.
    readonly int[] bfsQueue = new int[Slots], bfsStamp = new int[Slots], bfsDist = new int[Slots];
    int bfsId;

    // The Relay as a stage turn reads it (once per step), and the pressure route's last build.
    float relayAt = -1f;
    GridCoord relayCell;
    int relayRoomX, relayRoomY, relayRoomW, relayRoomH;
    bool relayOn;
    float pressureAt = float.NegativeInfinity;
    GridCoord pressureRelay, pressurePlayer;
    int pressureRevision = -1;

    readonly System.Diagnostics.Stopwatch stepWatch = new System.Diagnostics.Stopwatch();

    // Forged sets: the floor, the map as the field reads it, the forgery (its dead end, where it began, its field per slot), the
    // floor's count and the rest before the next.
    int floorNow = 1, forgeEpisode, forgedThisFloor, forgeStamp;
    FrontRoomsWayfinding.WorldMap forgeMap;
    bool forgeryOn;
    GridCoord forgeEnd, forgeFrom;
    float forgeEntry, forgeStartedAt, forgeCooldownUntil;
    readonly float[] fField = new float[Slots];
    readonly int[] fStamp = new int[Slots];
    readonly GridCoord[] fCell = new GridCoord[Slots];
    readonly int[] fFirst = new int[Slots];
    readonly int[] heapSlot = new int[Slots * 4];
    readonly float[] heapKey = new float[Slots * 4];
    int heapCount;

    public FrontRoomsWayfinding Way { get; private set; }
    public FrontRoomsMapWorld World => world;
    public int Stage => stage;
    /// <summary>The lean the room set holds at the Relay's stage 0: 0 none, 1 (30 degrees), 2 (60 degrees).</summary>
    public int Lean => lean;
    public bool WaveActive => wave;
    public bool Frozen => frozen;
    public float Clock => clock;
    public int ActiveCells => activeCount;
    public IReadOnlyList<GridCoord> Room => room;
    public Texture2D CellsTexture => tex;
    /// <summary>The slowest Step so far (field rebuilds included), in ms.</summary>
    public float MaxStepMs { get; private set; }
    /// <summary>A forgery holds now (its dead end in ForgeryEnd).</summary>
    public bool ForgeryOn => forgeryOn;
    public GridCoord? ForgeryEnd => forgeryOn ? forgeEnd : (GridCoord?)null;
    /// <summary>Forgeries started on this floor.</summary>
    public int ForgedThisFloor => forgedThisFloor;

    /// <summary>
    /// M4/M6 (A20): the floor's station, the TV's cell and the cell edge it hangs on (-1: none); the arrows then lead to
    /// the TV until StationKeyTaken, then to the EXIT. Set it once the floor's EXIT is planned: at MapRunStarted (the
    /// driver is bound by then) or from FloorChanged, in either order with the driver's own handler: the station is
    /// kept by the EXIT it was set under, so a floor change drops only one left from the floor before (review m6).
    /// Sending it again on the same floor never un-takes the key (m5).
    /// </summary>
    public void SetStationTarget(GridCoord? tvCell, int tvEdgeDir)
    {
        if (Way == null) return;
        stationExit = ExitNow;
        Way.SetStationTarget(tvCell, tvEdgeDir);
    }

    GridCoord? ExitNow => world != null && world.HasExitArea ? world.ExitCell : (GridCoord?)null;

    /// <summary>M6: the floor key is taken (A20): the field switches to the EXIT on the next step, and the room set re-points.</summary>
    public void StationKeyTaken()
    {
        if (Way != null) Way.SetStationKeyTaken(true);
    }

    /// <summary>M5: the field's station target is the map's station (SyncMapStation), set from FloorHasStation and HasStation.</summary>
    public bool StationFromMap => mapStation;

    // M5: follow the map's station. It takes one (Bind, SetStation): the TV's cell and edge, under the EXIT now; it lets it
    // go (ClearStation, NextFloor): no station, the key untaken. The key from the map's take, raised (OnStationKeyTaken) or
    // read (StationKeyIsTaken, each step: a take before the driver heard it). Cheap: two bools a step while nothing moves.
    void SyncMapStation()
    {
        if (Way == null || world == null) return;
        var has = world.FloorHasStation && world.HasStation;
        // D (MAP_GENERATION.md "Lost-player help"): a station replaced on the same floor (has stays true) is taken up again.
        var replaced = has && mapStation && world.StationRevision != mapStationRevision;
        if (has != mapStation || replaced)
        {
            mapStation = has;
            mapStationRevision = has ? world.StationRevision : -1;
            if (has)
            {
                stationExit = ExitNow;
                var tv = world.StationBeaconCell;
                var edge = world.StationBeaconEdge;
                Way.SetStationTarget(tv, edge);
                Debug.Log("[FrontRoomsWayCue] station (M5): the route leads to the TV in " + tv + (edge >= 0 ? ", on its " + "+x+z-x-z".Substring(edge * 2, 2) + " wall" : ", on no wall")
                    + " until the floor key is taken, then to the EXIT's N");
            }
            else
            {
                Way.ClearStation();
                stationExit = null;
            }
        }
        if (has && world.StationKeyIsTaken && !Way.StationKeyTaken)
        {
            Way.SetStationKeyTaken(true);
            Debug.Log("[FrontRoomsWayCue] station key taken (M5, A20): the route leads to the EXIT's N, the beacon is off");
        }
    }

    void OnStationKeyTaken(Vector3 at) => SyncMapStation();

    /// <summary>
    /// D (MAP_GENERATION.md "Lost-player help"): the game planned the goal again (FrontRooms3DGame.GoalReplanned). The station is taken
    /// up again if it changed (SyncMapStation), the EXIT is the map's now, and the field's tie memory goes with the old goal, so the
    /// next step rebuilds the field, the arrows and the beacon path toward the new goal. Nothing else of the cue changes.
    /// </summary>
    public void Replanned()
    {
        if (!bound || world == null || Way == null) return;
        SyncMapStation();
        stationExit = mapStation ? ExitNow : stationExit;
        Way.SetExit(ExitNow);
        Way.ResetHysteresis();
        Way.Invalidate();
        Debug.Log("[FrontRoomsWayCue] goal planned again (D): the route leads to " + (Way.TryGetTarget(out var t, out var isStation) ? (isStation ? "the TV in " : "the EXIT's N ") + t : "nothing"));
    }

    /// <summary>Bind to a map run: the field, the texture and the globals, the Relay's events, the game's floor and pause events.</summary>
    public void Bind(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        Unbind();
        world = map;
        hunter = relay;
        bound = true;
        Way = new FrontRoomsWayfinding(new FrontRoomsWayfinding.WorldMap(map));
        forgeMap = new FrontRoomsWayfinding.WorldMap(map);
        floorNow = Mathf.Max(1, FrontRoomsStationPresence.Floor);
        forgedThisFloor = 0;
        forgeEpisode = 0;
        forgeCooldownUntil = 0f;
        if (ForgedSets && (FloorForTools ?? floorNow) >= ForgedFromFloor) FrontRoomsCueInk.BindForged();
        if (relay != null) Way.RelayDistance = relay.PathDistanceFromRelay;
        tex = new Texture2D(Side, Side, TextureFormat.RGBA32, false, true)
        {
            name = "FR_WayCells", filterMode = FilterMode.Point, wrapMode = TextureWrapMode.Repeat, hideFlags = HideFlags.DontSave,
        };
        px = tex.GetPixelData<Color32>(0);
        // T2: the turn texture, one half per slot (0 the print, 1 fitted); none where the device has no RHalf (T2 then stays off).
        if (SystemInfo.SupportsTextureFormat(TextureFormat.RHalf))
        {
            turnTex = new Texture2D(Side, Side, TextureFormat.RHalf, false, true)
            {
                name = "FR_WayTurn", filterMode = FilterMode.Point, wrapMode = TextureWrapMode.Repeat, hideFlags = HideFlags.DontSave,
            };
            tpx = turnTex.GetPixelData<ushort>(0);
        }
        turnOnSet = -1;
        noiseClock = jitterShare = 0f;
        t2Was = T2Motion;
        plainWas = PlainMotion;
        if (relay != null)
        {
            relay.WarnStageChanged += OnWarnStage;
            relay.StateChanged += OnHunterState;
            relay.Caught += OnCaught;
        }
        FrontRooms3DGame.FloorChanged += OnFloorChanged;
        FrontRooms3DGame.Paused += OnPaused;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
        map.StationKeyTaken += OnStationKeyTaken;
        Current = this;
        clock = 0f;
        nextLog = 60f;
        frozen = paused = tooWide = false;
        stationExit = null;
        mapStation = false;
        SyncMapStation();
        ResetCells();
        stage = relay != null && relay.Released ? relay.WarnStage : 0;
        Shader.SetGlobalTexture(CellsId, tex);
        Shader.SetGlobalTexture(TurnId, turnTex != null ? turnTex : Texture2D.blackTexture);
        // The cue array (_FR_Cue) and its switch (_FR_CueReady) are the visual half's (Scripts/Rendering/FrontRoomsCueInk.cs):
        // it loads in the background and the walls follow the cells from the frame it is bound. False (WebGL, no print driver)
        // keeps every wall on the plain print; the cells, the hold and the beacon path run the same either way.
        FrontRoomsCueInk.Bind();
        originSet = false;
        if (map.transform.rotation != Quaternion.identity)
            Debug.LogWarning("[FrontRoomsWayCue] the map root is rotated (" + map.transform.eulerAngles + "): _FR_WayOrigin assumes world x/z = map x/z, as the game places it");
        Debug.Log("[FrontRoomsWayCue] on: map seed " + map.Seed + ", " + Side + " x " + Side + " toroidal cells, turn only " + TurnOnly + ", pressure route " + UsePressureRoute
            + ", T0 " + T0Motion + (T0Motion && PlainMotion ? " (plain: no bounce, no jitter)" : "")
            + ", T2 " + (T2Motion && turnTex != null) + (turnTex == null ? " (no RHalf)" : T2Motion && PlainMotion ? " (plain: no overshoot, no jitter)" : ""));
    }

    /// <summary>Let go of the run: events, the print hold, the texture; the shader's w goes to 0 (the plain print).</summary>
    public void Unbind()
    {
        if (!bound) return;
        bound = false;
        if (hunter != null)
        {
            hunter.WarnStageChanged -= OnWarnStage;
            hunter.StateChanged -= OnHunterState;
            hunter.Caught -= OnCaught;
        }
        FrontRooms3DGame.FloorChanged -= OnFloorChanged;
        FrontRooms3DGame.Paused -= OnPaused;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        if (world != null) world.StationKeyTaken -= OnStationKeyTaken;
        mapStation = false;
        if (Way != null) LogStats("off");
        if (holdSet)
        {
            var print = FrontRoomsPrintDriver.Instance;
            if (print != null) print.SetHold("cue", false);
            holdSet = false;
        }
        if (Current == this)
        {
            Current = null;
            Shader.SetGlobalVector(OriginId, Vector4.zero);
            Shader.SetGlobalTexture(CellsId, Texture2D.blackTexture);
            Shader.SetGlobalFloat(TurnOnId, 0f);
            Shader.SetGlobalTexture(TurnId, Texture2D.blackTexture);
            FrontRoomsCueInk.Unbind();   // _FR_CueReady 0; the array stays loaded for the next run
        }
        if (tex != null)
        {
            if (Application.isPlaying) Destroy(tex); else DestroyImmediate(tex);
            tex = null;
        }
        if (turnTex != null)
        {
            if (Application.isPlaying) Destroy(turnTex); else DestroyImmediate(turnTex);
            turnTex = null;
        }
        turnOnSet = -1;
        world = null;
        hunter = null;
        Way = null;
        forgeMap = null;
        forgeryOn = false;
    }

    void OnDestroy() => Unbind();

    void OnRunEnded() => Unbind();

    void OnPaused(bool on) => paused = on;

    void OnWarnStage(int s) => SetStage(s);

    void OnHunterState(HunterState s) => SetHunterState(s);

    void OnCaught() => frozen = true;

    void OnFloorChanged(FrontRoomsMapWorld map, FrontRoomsMapHunter relay, int floor)
    {
        if (map != world) return;
        LogStats("floor " + floor);
        floorNow = Mathf.Max(1, floor);
        forgedThisFloor = 0;
        forgeEpisode = 0;
        forgeCooldownUntil = 0f;
        ResetForFloor(false);
        // forged sets: their array loads as the first floor that has them begins (no forgery starts before it is ready)
        if (ForgedSets && (FloorForTools ?? floorNow) >= ForgedFromFloor) FrontRoomsCueInk.BindForged();
        // M5: the new floor's station, if the map holds one by now (else the next step takes it up).
        SyncMapStation();
    }

    void LateUpdate()
    {
        if (!bound || paused) return;
        Step(Mathf.Min(Time.deltaTime, .1f));
    }

    // ---------- Tools (the same paths as the events and the frame) ----------

    /// <summary>Tools and captures: one step of dt seconds, exactly as LateUpdate runs it.</summary>
    public void TickForTools(float dt) => Step(dt);
    public void WarnStageForTools(int s) => SetStage(s);
    public void HunterStateForTools(HunterState s) => SetHunterState(s);
    public void CaughtForTools() => frozen = true;
    /// <summary>Tools: what a floor change does (every cell to 0, no station, the key not taken, no tie memory, the field rebuilt for the map's EXIT).</summary>
    public void ResetForTools() => ResetForFloor(true);
    /// <summary>Tools and captures: start a forgery from where the player stands now (true when one holds after the call).</summary>
    public bool ForgeNowForTools()
    {
        if (!bound || Way == null || world == null) return false;
        if (!forgeryOn) BuildForgery();
        if (forgeryOn) RefreshRoomTurns();
        return forgeryOn;
    }
    /// <summary>Tools: this cell is turned on a forged set (message 2).</summary>
    public bool ForgedForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c && mode[s] != Idle && (cdir[s] & 4) != 0;
    }

    /// <summary>Tools: the current wave's number (a new chase counts one up; BreakDoor and a repeated Chase do not).</summary>
    public int WaveIdForTools => waveId;

    /// <summary>A cell's to-state (0 when no machine holds it; the full turn where its arrows point at the Relay, FrontRoomsWayCueDriver.Toward.cs). Tools, and the walls' wear: no mark over a turned arrow.</summary>
    public int StateOf(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        if (lay[s] && layCell[s] == c) return FrontRoomsCueTiming.TurnStates;
        return used[s] && cell[s] == c ? to[s] : 0;
    }

    /// <summary>Tools: the texel written for a cell's slot (what the shader reads after the next Apply).</summary>
    public Color32 TexelOf(GridCoord c) => tex != null ? px[FrontRoomsWayfinding.Slot(c)] : default;

    /// <summary>Tools: when a cell's retract is due (+inf: none), and whether its machine is stepping its rows.</summary>
    public float RetractAtForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c ? retractAt[s] : Never;
    }

    public bool SteppingForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c && mode[s] == Flow;
    }

    /// <summary>Tools: the wave's step count to a cell from the room set (its arrival is that many cells at 8 m/s), or -1 when this wave took no machine there.</summary>
    public int WaveStepsForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c && waveTag[s] == waveId && waveId > 0 ? waveDist[s] : -1;
    }

    /// <summary>Tools: this chase's wave speed (m/s): T0 draws it in 8-12 per chase; before T0, FrontRoomsCueTiming.WaveSpeed.</summary>
    public float WaveSpeedForTools => waveSpeed;

    /// <summary>Tools: when the wave reaches a cell (+inf: not due).</summary>
    public float ArriveAtForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c ? arrive[s] : Never;
    }

    /// <summary>Tools: T0's cross-fade toward the 60-degree slice a cell shows now (the bounce or the jitter; 0: none).</summary>
    public float WobbleForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c ? Wobble(s) : 0f;
    }

    /// <summary>Tools: T2's turn a cell shows now, the spring plus the jitter (fractions of the full turn; 0 when no machine holds it).</summary>
    public float TurnForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c ? turnShown[s] : 0f;
    }

    /// <summary>Tools: T2's spring alone (no jitter), and the goal it heads for.</summary>
    public float TurnSpringForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c ? turnY[s] : 0f;
    }

    public float TurnGoalForTools(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c ? turnX[s] : 0f;
    }

    /// <summary>Tools: the half written to _FR_WayTurn for a cell's slot (what the shader reads after the next Apply; NaN without the texture).</summary>
    public float TurnTexelOf(GridCoord c) => turnTex != null ? Mathf.HalfToFloat(tpx[FrontRoomsWayfinding.Slot(c)]) : float.NaN;

    /// <summary>Tools: the driver has a turn texture (the device has RHalf).</summary>
    public bool HasTurnTexture => turnTex != null;

    /// <summary>Tools: the dir a cell's machine is turned to (-1 while it is at rest).</summary>
    public int TurnedDir(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return used[s] && cell[s] == c && mode[s] != Idle ? cdir[s] & 3 : -1;
    }

    // ---------- Option A: a cue starts on K00 (Red 2026-12-05) ----------

    /// <summary>The longest the cue's clock waits for the ambient print to reach K00 (its hold fades over 1.2 s), in game
    /// seconds; past it the cue starts on the frame the wall shows, as before (logged once).</summary>
    public const float WallSettleCapSeconds = 2f;

    float k00Wait;
    bool k00CapLogged;

    /// <summary>Tools: the last step held the cue's clock while the ambient print went to K00.</summary>
    public bool WaitingForK00 { get; private set; }

    /// <summary>
    /// The ambient print shows K00 exactly: no print driver (WebGL, no array), or its frame is 0 (a run's start, the cut that ends
    /// a hold's fade, a full cycle of jumps). While a hold fades toward K00 the frame is still the old one; the print driver cuts it
    /// to 0 in the Update the fade ends, before this LateUpdate.
    /// </summary>
    public static bool WallOnK00
    {
        get
        {
            var print = FrontRoomsPrintDriver.Instance;
            return print == null || print.Frame == 0.0;
        }
    }

    // Every claimed cell still shows the live print (from = to = 0): holding the cue's clock now changes nothing on the walls.
    bool CueAtRest()
    {
        for (var i = 0; i < activeCount; i++)
        {
            var s = active[i];
            if (from[s] != 0 || to[s] != 0) return false;
            // T2: an arrow still turning back is not at rest (holding the clock would stop it mid-turn).
            if (T2Visible(s) && Mathf.Abs(turnShown[s]) >= T2SettleTurn) return false;
        }
        return true;
    }

    // Red 2026-12-05 ("按 A 修"): the turn slices are authored on K00 (CUE_DRIVER_INTERFACE.md 5, item 14), but the print's hold toward K00
    // starts with the warning or the chase itself (a 1.2 s fade) while the first click came 0.2 s in (a chase's room set at
    // once), so that 0.07 s click cut the whole face from the ambient frame to K00 ("整面墙的纹路都刷新一下"). Now, while cells
    // are claimed, none has clicked and the wall is not on K00, the cue's clock stands still: every time already set (the stage
    // turn's +0.20 / +0.50 / +0.80 s, the wave's arrivals and its ripple, a turn-back) runs from the step the wall is on K00, so
    // the old frame fades out smoothly under the hold and the first click changes only the arrows. When the wall is already on
    // K00 (the first jump comes 45-90 s into a run; Reduce Motion; WebGL) nothing waits. Capped at WallSettleCapSeconds.
    bool WaitForK00(float dt)
    {
        WaitingForK00 = false;
        if (activeCount == 0 || tooWide || frozen || WallOnK00 || !CueAtRest())
        {
            k00Wait = 0f;
            return false;
        }
        if (k00Wait >= WallSettleCapSeconds)
        {
            if (!k00CapLogged)
            {
                k00CapLogged = true;
                Debug.LogWarning("[FrontRoomsWayCue] the ambient print did not reach K00 within " + WallSettleCapSeconds.ToString("0.#", System.Globalization.CultureInfo.InvariantCulture)
                    + " s: the cue starts on the frame it shows");
            }
            return false;
        }
        k00Wait += Mathf.Max(0f, dt);
        WaitingForK00 = true;
        return true;
    }

    // ---------- The step ----------

    void Step(float dt)
    {
        if (!bound || world == null || world.Cache == null || Way == null) return;
        stepWatch.Restart();
        TurnSwitches();
        // Option A: nothing of the cue starts before the wall is on K00 (WaitForK00).
        if (!WaitForK00(dt))
        {
            clock += Mathf.Max(0f, dt);
            // T2: the jitter's noise runs with the clock but stands while caught (the arrows hold their angle), and its share
            // eases to the stage's (the chase's 1) over about T2ShareEase, so a wave's end or a stage change never snaps an arrow.
            if (!frozen)
            {
                noiseClock += Mathf.Max(0f, dt);
                var shareGoal = wave ? 1f : T0JitterShare[Mathf.Clamp(stage, 0, 2)];
                jitterShare += (shareGoal - jitterShare) * (1f - Mathf.Exp(-Mathf.Max(0f, dt) / T2ShareEase));
            }
        }
        // Past MaxBuildRadius built cells 64 apart would share a texel (wrong arrows on far walls): the cue is off.
        var wide = world.BuildRadius > FrontRoomsWayfinding.MaxBuildRadius;
        if (wide != tooWide)
        {
            tooWide = wide;
            originSet = false;
            if (wide) Debug.LogWarning("[FrontRoomsWayCue] buildRadius " + world.BuildRadius + " is past the cue window's " + FrontRoomsWayfinding.MaxBuildRadius + ": the cue is off until it comes back");
        }
        SyncMapStation();
        Way.SetExit(ExitNow);
        if (Way.Refresh()) FieldRebuilt();
        if (!frozen)
        {
            // A97: the entry from stage 0 lands once the episode's first burst has ended (or at the cap).
            if (burstWait && !wave && clock >= burstWaitUntil)
            {
                burstWait = false;
                EnterStage(burstWaitStage);
            }
            UpdateRoom();
            if (wave) UpdatePressure(false);
            SyncLean();
            UpdateForgery();
        }
        Advance();
        TowardStep(dt);
        Flush();
        var ms = (float)stepWatch.Elapsed.TotalMilliseconds;
        if (ms > MaxStepMs) MaxStepMs = ms;
        if (clock >= nextLog)
        {
            nextLog = clock + 60f;
            LogStats("t " + clock.ToString("0", System.Globalization.CultureInfo.InvariantCulture) + " s");
        }
    }

    void SetStage(int value)
    {
        value = Mathf.Clamp(value, 0, 2);
        // A97: while an entry from stage 0 waits for its first burst the driver's stage stays 0; 0 cancels it (nothing has turned).
        if (burstWait)
        {
            if (value >= 1) burstWaitStage = value;
            else burstWait = false;
            return;
        }
        if (stage == 0 && value >= 1 && runWarnLamps != null && bound && !frozen && !wave)
        {
            burstWait = true;
            burstWaitHeard = false;
            burstWaitStage = value;
            burstWaitUntil = clock + FirstBurstWaitCap;
            return;
        }
        var was = stage;
        stage = value;
        // Caught over the wave over the stage: a stage seen during a wave is applied as the retract lands.
        if (!bound || frozen || wave) return;
        if (was == 0 && value >= 1) EnterStage(value);
        else if (was >= 1 && value == 0)
        {
            System.Array.Clear(excluded, 0, Slots);
            BackAll();
            // The lean outlasts the warning: the room set comes back down to it, not to the print.
            if (lean >= 1) LeanRoom(false);
        }
    }

    // The room set's stage turn from stage 0 (at once, or once A97's wait for the first burst ends).
    void EnterStage(int value)
    {
        stage = value;
        t0Episode++;
        System.Array.Clear(excluded, 0, Slots);
        UpdateRoom();
        if (value == 1) MaybeForge();
        for (var i = 0; i < room.Count; i++) TryTurn(room[i], false);
        if (FrontRoomsCueInk.Ready) ArrowsTurned?.Invoke("stage " + value + (forgeryOn ? " forged" : ""));
    }

    // ---------- The lean (Red 2026-12-09) ----------

    // Each step: the lost watch's stage as a lean (0, 1, 2). A rise turns the room set with the sweep, a fall lowers it; under
    // the Relay's stage or a wave nothing turns now (their end lands on the lean as it stands then).
    void SyncLean()
    {
        var w = FrontRoomsLostWatch.Current;
        var want = LostStageForTools ?? (w != null && w.HasGoal ? w.Stage : 0);
        want = Mathf.Clamp(want, 0, FrontRoomsCueTiming.TurnStates - 1);
        if (want == lean) return;
        var was = lean;
        lean = want;
        if (frozen || wave || stage >= 1) return;
        if (want > was)
        {
            if (was == 0)
            {
                System.Array.Clear(excluded, 0, Slots);
                UpdateRoom();
                MaybeForge();
            }
            LeanRoom(true);
            if (FrontRoomsCueInk.Ready) ArrowsTurned?.Invoke("lean " + want + (forgeryOn ? " forged" : ""));
        }
        else if (want == 0) BackAll();
        else LeanRoom(false);
    }

    // The room set to the lean as it stands: cells at rest turn, turned ones go up or down to it from where they stand.
    void LeanRoom(bool sweep)
    {
        UpdateRoom();
        for (var i = 0; i < room.Count; i++) TryLean(room[i], false, sweep);
    }

    // A lean turn of one room-set cell (TryTurn's rules: on a route, never near the Relay, tested as it starts).
    void TryLean(GridCoord c, bool retry, bool sweep)
    {
        if (lean < 1) return;
        var e = FrontRoomsWayfinding.Slot(c);
        if (retry && excluded[e] && excludedCell[e] == c) return;
        if (!RoomRoute(c, out var dir)) return;
        if (NearRelay(c))
        {
            excluded[e] = true;
            excludedCell[e] = c;
            return;
        }
        var s = Claim(c);
        if (s < 0 || retractAt[s] < Never) return;
        var t = clock + LeanFirstAt;
        if (sweep && world.Player != null)
        {
            var p = world.CellOf(world.Player.position);
            t += (Mathf.Abs(c.x - p.x) + Mathf.Abs(c.y - p.y)) * LeanRipple;
        }
        Order(s, dir, LeanTurn, t, false);
    }

    // The room set's turn now: the stage's full turn, else the lean.
    byte RoomTurn => stage >= 1 ? StageTurn : LeanTurn;

    void SetHunterState(HunterState s)
    {
        if (!bound || frozen) return;
        // Parked (a floor change) or placed back before its release: its warning metrics were reset, so are the walls.
        if (s == HunterState.Dormant)
        {
            ResetCells();
            stage = 0;
            // ResetCells dropped the lean's cells: the next step leans the room set again (with the sweep).
            return;
        }
        if (s == HunterState.Chase) StartWave();
        // A door broken inside a chase is still the chase; one broken on a hunt moves nothing.
        else if (s == HunterState.BreakDoor) return;
        else if (wave) EndWave();
    }

    // ---------- Cells: claiming, the machine, the texel ----------

    void ResetCells()
    {
        TowardDrop();
        for (var s = 0; s < Slots; s++)
        {
            ResetSlot(s);
            isActive[s] = false;
            // Every cell back on the live print; its A channel keeps the route the field holds now.
            used[s] = Way != null;
            if (Way != null) cell[s] = Way.CellAtSlot(s);
            if (tex != null) px[s] = new Color32(0, 0, 0, Way != null ? Way.TexelA(s) : (byte)0);
            if (turnTex != null) tpx[s] = 0;
        }
        activeCount = 0;
        turnDirty = turnTex != null;
        System.Array.Clear(excluded, 0, Slots);
        wave = false;
        burstWait = false;
        forgeryOn = false;
        // Every cell is back on the print: the lean is taken up again from the watch on the next step.
        lean = 0;
        roomValid = false;
        room.Clear();
        oldRoom.Clear();
        pressureRevision = -1;
        pressureAt = float.NegativeInfinity;
        texDirty = tex != null;
    }

    // A new floor. A station belongs to its floor: one set under the new floor's EXIT stays (M4 answered FloorChanged
    // before the driver did), any other goes (clearStation: always, for tools). The key starts untaken either way,
    // and the tie memory goes with the old floor (R8: a floor's arrows are a fresh build's).
    void ResetForFloor(bool clearStation)
    {
        ResetCells();
        frozen = false;
        stage = hunter != null && hunter.Released ? hunter.WarnStage : 0;
        if (Way != null)
        {
            if (clearStation || !Way.Station.HasValue || stationExit != ExitNow)
            {
                Way.ClearStation();
                stationExit = null;
                // M5: a map's station is taken up again from the map (SyncMapStation), never kept from the floor before.
                mapStation = false;
            }
            else Way.SetStationKeyTaken(false);
            Way.ResetHysteresis();
            Way.Invalidate();
        }
    }

    void ResetSlot(int s)
    {
        from[s] = to[s] = 0;
        mode[s] = Idle;
        clicks[s] = 0;
        top[s] = FrontRoomsCueTiming.TurnStates;
        bottom[s] = 0;
        flowClicks[s] = 0;
        flowAfter[s] = pending[s] = false;
        arrive[s] = retractAt[s] = Never;
        retractMode[s] = RetractNone;
        fadeAt[s] = float.NegativeInfinity;
        waveTag[s] = 0;
        bounceAt[s] = Never;
        // T2: the spring at rest on the print (a new cell in the slot starts from 0).
        turnY[s] = turnV[s] = turnX[s] = turnShown[s] = 0f;
        turnW[s] = 0f;
        turnZ[s] = 1f;
        turnT[s] = clock;
        if (lay[s]) ownTurn[s] = 0;
        else if (turnTex != null && tpx[s] != 0)
        {
            tpx[s] = 0;
            turnDirty = true;
        }
    }

    // The slot of a cell, taken over when it holds another cell at rest; -1 while another cell's machine runs there
    // (only past buildRadius 3, when the built map is wider than the 64-cell window).
    int Claim(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        if (used[s] && cell[s] == c) return s;
        if (used[s] && (mode[s] != Idle || arrive[s] < Never || retractAt[s] < Never)) return -1;
        ResetSlot(s);
        used[s] = true;
        cell[s] = c;
        return s;
    }

    void Activate(int s)
    {
        if (isActive[s]) return;
        isActive[s] = true;
        active[activeCount++] = s;
    }

    void Click(int s, int state, float t)
    {
        from[s] = to[s];
        to[s] = (byte)state;
        fadeAt[s] = t;
        bounceAt[s] = Never;
        // T2: a movement's first click gives the spring its goal (later clicks of the same movement leave it as it is).
        if (T2Motion) TurnTo(s, t);
    }

    // ---------- T2: the continuous turn (CHASE_SIGNALS_RESEARCH.md 2.2) ----------

    // The goal a cell's machine heads for, as a fraction of the full turn: an Up its top, a Back its bottom, else where it stands
    // (a flow click is the full arrow).
    float TurnGoal(int s)
    {
        var st = mode[s] == Up ? top[s] : mode[s] == Back ? bottom[s] : to[s];
        return Mathf.Min((int)st, FrontRoomsCueTiming.TurnStates) / (float)FrontRoomsCueTiming.TurnStates;
    }

    // Solve a slot's spring from the time it was solved to up to t, toward its goal: y'' = omega^2 (x - y) - 2 zeta omega y'
    // with x constant inside the interval, solved exactly (a damped oscillator), so the turn does not depend on the frame rate.
    void TurnSolve(int s, float t)
    {
        var h = t - turnT[s];
        if (h <= 0f) return;
        turnT[s] = t;
        var w = turnW[s];
        var e0 = turnY[s] - turnX[s];
        var v0 = turnV[s];
        if (w <= 0f || (Mathf.Abs(e0) < 1e-6f && Mathf.Abs(v0) < 1e-6f))
        {
            turnY[s] = turnX[s];
            turnV[s] = 0f;
            return;
        }
        var z = turnZ[s];
        float e, v;
        if (z < .999f)
        {
            var a = z * w;
            var wd = w * Mathf.Sqrt(1f - z * z);
            var ex = Mathf.Exp(-a * h);
            var c = Mathf.Cos(wd * h);
            var sn = Mathf.Sin(wd * h);
            e = ex * (e0 * c + (v0 + a * e0) / wd * sn);
            v = ex * (v0 * c - (a * v0 + w * w * e0) / wd * sn);
        }
        else
        {
            var ex = Mathf.Exp(-w * h);
            var b = v0 + w * e0;
            e = ex * (e0 + b * h);
            v = ex * (v0 - w * b * h);
        }
        turnY[s] = turnX[s] + e;
        turnV[s] = v;
    }

    // A new goal at t: the spring is solved up to t under the old one, then takes the movement's spring (2.2's table) and the
    // kick of its response r (the zero of the second-order filter: the speed jumps by r x zeta x omega x the goal's jump).
    // The spring is chosen by where the arrow is, not by the old goal: below the new goal it takes the turn's own (stage, wave or
    // lean), above it the critically damped move down (turn-backs, the retract, down to the lean); the kick is given only toward
    // the goal from where the arrow is. Under PlainMotion every spring is critically damped, with no kick.
    void TurnTo(int s, float t)
    {
        var goal = TurnGoal(s);
        var jump = goal - turnX[s];
        if (Mathf.Abs(jump) < 1e-4f) return;
        TurnSolve(s, Mathf.Max(t, turnT[s]));
        var toward = goal - turnY[s];
        float hz, z, r;
        if (toward < 0f) { hz = T2BackHz; z = T2BackZeta; r = T2BackR; }
        else if (kind[s] == WaveTurn) { hz = T2WaveHz; z = T2WaveZeta; r = T2WaveR; }
        else if (kind[s] == LeanTurn) { hz = T2LeanHz; z = T2LeanZeta; r = T2LeanR; }
        else { hz = T2StageHz; z = T2StageZeta; r = T2StageR; }
        if (PlainMotion) { z = 1f; r = 0f; }
        var w = 2f * Mathf.PI * hz;
        turnW[s] = w;
        turnZ[s] = z;
        turnX[s] = goal;
        var kick = r * z * w * jump;
        if (kick * toward > 0f) turnV[s] += kick;
    }

    // The jitter a slot shows: 12 degrees x the eased share (the stage's, the chase 1), both ways round the route on smooth noise
    // centred on the route (Unity's PerlinNoise reads PerlinZero where the noise is 0), faded in over the turn's last 12 degrees:
    // with J = 12/90, env = (turn - (1 - J)) / J, so the jitter never takes the shown turn below 1 - J (the shader's fit point,
    // 0.8667) once the spring is past it: overshoot and jitter move the angle only, never the arrow's fit scale. None at the lean
    // or on the print. Never under PlainMotion; never by the Relay.
    float TurnJitter(int s)
    {
        if (PlainMotion || jitterShare <= 1e-4f) return 0f;
        var j = T2JitterDegrees / 90f;
        var env = Mathf.Clamp01((turnY[s] - (1f - j)) / j);
        if (env <= 0f) return 0f;
        var c = cell[s];
        var n = Mathf.Clamp((Mathf.PerlinNoise(noiseClock * T2JitterHz + 97f * Hash01(c.x, c.y, 5501), 13f + 61f * Hash01(c.x, c.y, 5507)) - PerlinZero) * 2.5f, -1f, 1f);
        return env * jitterShare * j * n;
    }

    // Each step, for an active slot: a goal the machine reached without a click (a Held, Flow or Idle that a retarget left where
    // it stands) is taken at once; then the spring is solved to the clock and the shown turn is written as a half.
    void WriteTurn(int s)
    {
        if (mode[s] != Up && mode[s] != Back && Mathf.Abs(TurnGoal(s) - turnX[s]) >= 1e-4f) TurnTo(s, clock);
        TurnSolve(s, clock);
        var shown = turnY[s] + TurnJitter(s);
        turnShown[s] = shown;
        if (turnTex == null) return;
        var hv = Mathf.FloatToHalf(shown);
        if (lay[s]) { ownTurn[s] = hv; return; }
        if (tpx[s] == hv) return;
        tpx[s] = hv;
        turnDirty = true;
    }

    // T2's run-time switches: T2 turned on (tools) resyncs the turns (TurnResync); Reduce Motion turned on (or a phone) stops the
    // springs in flight from overshooting (the solver goes on exactly from where they are; the jitter stops at once, as before).
    void TurnSwitches()
    {
        if (T2Motion != t2Was)
        {
            t2Was = T2Motion;
            if (T2Motion) TurnResync();
        }
        var plain = PlainMotion;
        if (plain == plainWas) return;
        plainWas = plain;
        if (!plain || !T2Motion) return;
        for (var i = 0; i < activeCount; i++)
        {
            var s = active[i];
            TurnSolve(s, clock);
            turnZ[s] = 1f;
        }
    }

    // T2 switched on at run time: every active slot's turn snaps to the state its machine shows (its next click turns on from
    // there), every other slot reads exactly 0.
    void TurnResync()
    {
        for (var s = 0; s < Slots; s++)
        {
            if (!isActive[s])
            {
                TurnRest(s, clock);
                continue;
            }
            var g = Mathf.Min((int)to[s], FrontRoomsCueTiming.TurnStates) / (float)FrontRoomsCueTiming.TurnStates;
            turnY[s] = turnX[s] = turnShown[s] = g;
            turnV[s] = turnW[s] = 0f;
            turnZ[s] = 1f;
            turnT[s] = clock;
        }
        turnDirty = turnTex != null;
    }

    // T2 shows for this slot: T2 on and a turn texture (the device has RHalf); forged sets too (message 2: the shader turns their
    // hollow glyphs on the same turn). Where it does not show, no T2 wait holds the machine (the spring still runs for the tools and
    // rests with the slot).
    bool T2Visible(int s) => T2Motion && turnTex != null;

    // The spring is back on the print and still (a slot may go inactive), or T2 does not show for the slot.
    bool TurnSettled(int s) => !T2Visible(s) || (Mathf.Abs(turnX[s]) < 1e-4f && Mathf.Abs(turnY[s]) < T2SettleTurn
        && Mathf.Abs(turnV[s]) < T2SettleSpeed && Mathf.Abs(turnShown[s]) < T2SettleTurn);

    // The spring let go on the print at t: exactly 0 in the texture (a slot going inactive, or a machine coming to rest).
    void TurnRest(int s, float t)
    {
        turnY[s] = turnV[s] = turnX[s] = turnShown[s] = 0f;
        turnT[s] = Mathf.Max(t, turnT[s]);
        if (lay[s]) { ownTurn[s] = 0; return; }
        if (turnTex == null || tpx[s] == 0) return;
        tpx[s] = 0;
        turnDirty = true;
    }

    // T2: a machine turning back to the print rests only once its arrow is nearly there too: within T2SettleTurn (0.005), a turn
    // waiting on it or not (no blurred frame: the shader switches hard, so the drop must be invisible). Until then it stays in Back, so the texel keeps its message and dir (the
    // old dir's faces never cut to the print while the arrow is still turning) and a turn asked meanwhile waits as pending (it
    // never starts another dir's faces on a leftover). The rest is dropped to exactly 0 as it rests. t is the rest's time on
    // return (the clock, when it had to wait). Where T2 does not show for the slot (T2Visible): at once, the spring dropped too.
    bool TurnBackDone(int s, ref float t)
    {
        if (!T2Visible(s))
        {
            TurnRest(s, t);
            return true;
        }
        var gate = T2SettleTurn;
        TurnSolve(s, Mathf.Max(t, turnT[s]));
        if (Mathf.Abs(turnY[s]) >= gate)
        {
            TurnSolve(s, clock);
            if (Mathf.Abs(turnY[s]) >= gate) return false;
            t = clock;
        }
        TurnRest(s, t);
        return true;
    }

    static int FlowState(int q)
    {
        var k = q % FrontRoomsCueTiming.FlowLoop;
        return k == 0 ? FrontRoomsCueTiming.TurnStates : FrontRoomsCueTiming.TurnStates + k;
    }

    // A lean turn's clicks: its first at baseAt (LeanFirstAt and the sweep already in it), then LeanClickGap apart.
    float UpTime(int s, int i) => kind[s] == StageTurn
        ? baseAt[s] + StageAt(Mathf.Min(i, FrontRoomsCueTiming.TurnStates - 1))
        : kind[s] == LeanTurn
            ? baseAt[s] + i * LeanClickGap
            : baseAt[s] + i * WaveStep;

    // A stage turn's click times and the wave turn's spacing: T0's, or FrontRoomsCueTiming's.
    static float StageAt(int i) => T0Motion ? T0StageAt[i] : FrontRoomsCueTiming.StageTurnAt[i];
    static float WaveStep => T0Motion ? T0WaveStep : FrontRoomsCueTiming.WaveTurnStep;

    // T0: a stage turn's cell starts 0..T0StageSpread late, by its cell hash and the episode (nothing before T0, or for a wave or a lean).
    float Spread(int s, byte turn) => T0Motion && turn == StageTurn ? T0StageSpread * Hash01(cell[s].x, cell[s].y, 7703 + t0Episode) : 0f;

    // T0: the turn that just reached the full arrow bounces (a stage turn or the wave's; never the lean, never under PlainMotion).
    bool Bounces(int s) => T0Motion && !PlainMotion && (kind[s] == StageTurn || kind[s] == WaveTurn) && top[s] >= FrontRoomsCueTiming.TurnStates;

    // T0: the bounce's length after the third click's fade ends (out and back).
    static float BounceLength(bool waveTurn) => waveTurn ? T0WaveBounceOut + T0WaveBounceBack : T0StageBounceOut + T0StageBounceBack;

    // T0: the cross-fade toward the 60-degree slice a cell held on the full arrow shows now: its bounce while it runs, then the
    // stage's jitter (Held only). 0 before T0, under PlainMotion, while caught, mid-click, or off the full arrow.
    float Wobble(int s)
    {
        if (!T0Motion || PlainMotion || frozen || to[s] != FrontRoomsCueTiming.TurnStates || clock - fadeAt[s] < FrontRoomsCueTiming.CrossFade) return 0f;
        var held = mode[s] == Held;
        if (!held && !(mode[s] == Flow && flowClicks[s] == 0)) return 0f;
        var w = 0f;
        var b = clock - bounceAt[s];
        var settled = true;
        if (b >= 0f)
        {
            float depth, outS, backS;
            if (bounceWave[s]) { depth = T0WaveBounce; outS = T0WaveBounceOut; backS = T0WaveBounceBack; }
            else { depth = T0StageBounce; outS = T0StageBounceOut; backS = T0StageBounceBack; }
            if (b < outS) { w = depth * Mathf.Sin(.5f * Mathf.PI * b / outS); settled = false; }
            else if (b < outS + backS) { w = depth * Mathf.Cos(.5f * Mathf.PI * (b - outS) / backS); settled = false; }
        }
        if (!held || !settled) return Mathf.Clamp01(w);
        var share = wave ? 1f : T0JitterShare[Mathf.Clamp(stage, 0, 2)];
        if (share <= 0f) return 0f;
        var c = cell[s];
        var n = Mathf.Clamp((Mathf.PerlinNoise(clock * T0JitterHz + 97f * Hash01(c.x, c.y, 5501), 13f + 61f * Hash01(c.x, c.y, 5507)) - .5f) * 2.5f, -1f, 1f);
        // One-sided: the slices hold nothing past the route, so the arrow leans back toward 60 degrees and returns.
        return Mathf.Clamp01(share * T0JitterDegrees / 30f * Mathf.Max(0f, -n));
    }

    // The state a turn of this kind goes to: the full arrow, or the lean.
    byte TurnTop(byte turn) => turn == LeanTurn ? (byte)Mathf.Max(1, lean) : (byte)FrontRoomsCueTiming.TurnStates;

    void StartUp(int s, int dir, byte turn, float t, bool flow)
    {
        mode[s] = Up;
        cdir[s] = (byte)dir;
        kind[s] = turn;
        baseAt[s] = t + Spread(s, turn);
        clicks[s] = 0;
        top[s] = TurnTop(turn);
        bottom[s] = 0;
        flowAfter[s] = flow;
        Activate(s);
    }

    // Turn back from where the cell is: a stepping cell first finishes its loop (as a retract does).
    void StartBack(int s, float t)
    {
        pending[s] = false;
        bottom[s] = 0;
        switch (mode[s])
        {
            case Idle:
            case Back:
                return;
            case Flow:
                retractAt[s] = Mathf.Min(retractAt[s], t);
                retractMode[s] = RetractBack;
                return;
            default:
                flowAfter[s] = false;
                // Not clicked yet: nothing to turn back.
                if (to[s] == 0) { mode[s] = Idle; return; }
                mode[s] = Back;
                next[s] = t;
                return;
        }
    }

    // A cell turned on its dir goes to another state of the same turn from where it stands: up to the full arrow (a warning
    // or a wave over the lean), up from 30 to 60 degrees, or down to the lean (the warning's end, a wave's retract). Only
    // for the lean's moves; before the lean the stage and the wave never met a cell turned short of the full arrow.
    void Retarget(int s, byte turn, float t)
    {
        var want = TurnTop(turn);
        pending[s] = false;
        if (to[s] == want)
        {
            if (mode[s] == Up || mode[s] == Back)
            {
                mode[s] = Held;
                next[s] = t;
            }
            top[s] = want;
            bottom[s] = 0;
            // T2: the spring's goal sync (WriteTurn) takes this turn's spring; T0 reads kind only as an Up starts or ends, and every
            // Up sets it, so T0's timing does not change.
            kind[s] = turn;
            return;
        }
        if (to[s] < want)
        {
            var c = to[s];
            mode[s] = Up;
            kind[s] = turn;
            top[s] = want;
            bottom[s] = 0;
            clicks[s] = c;
            // The next click at t (a stage turn's at t + its first beat), the rest at the turn's own spacing.
            baseAt[s] = turn == StageTurn ? t + Spread(s, turn) + StageAt(0) - StageAt(c)
                : turn == LeanTurn ? t - c * LeanClickGap
                : t - c * WaveStep;
        }
        else
        {
            // Already on its way down to it: keep its clicks' times.
            if (mode[s] == Back && bottom[s] == want) return;
            flowAfter[s] = false;
            mode[s] = Back;
            bottom[s] = want;
            next[s] = t;
        }
        Activate(s);
    }

    // Turn the cell to a dir: from rest at once; turned another way, back first; turning back, after it. The same dir and
    // another state (the lean met by the stage or the wave, or the other way) goes there from where it stands (Retarget).
    void Order(int s, int dir, byte turn, float t, bool flow)
    {
        if (mode[s] != Idle && mode[s] != Back)
        {
            if (cdir[s] == dir)
            {
                if (flow) flowAfter[s] = true;
                // Bound for another state (the lean met by the stage or the wave, or the other way): there from where it
                // stands. Bound for the same one it keeps its clicks' times (a recomputed room set asks every cell again).
                if (mode[s] != Flow && top[s] != TurnTop(turn)) Retarget(s, turn, t);
                return;
            }
            StartBack(s, t);
        }
        else if (mode[s] == Back && cdir[s] == dir && to[s] > 0 && !pending[s] && (bottom[s] > 0 || turn == LeanTurn))
        {
            // On its way down to the lean (or, for a lean, down to the print) on the same dir: from where it stands.
            Retarget(s, turn, t);
            return;
        }
        if (mode[s] == Idle)
        {
            StartUp(s, dir, turn, t, flow);
            return;
        }
        pending[s] = true;
        pdir[s] = (byte)dir;
        pkind[s] = turn;
        pflow[s] = flow;
        Activate(s);
    }

    // A stage turn of one room-set cell: only on a route, and never near the Relay (tested here, as it starts, once:
    // on a retry, a recompute of the set, a cell held back stays at 0 while it stays in the set; review m7).
    void TryTurn(GridCoord c, bool retry)
    {
        var e = FrontRoomsWayfinding.Slot(c);
        if (retry && excluded[e] && excludedCell[e] == c) return;
        if (!RoomRoute(c, out var dir)) return;
        if (NearRelay(c))
        {
            excluded[e] = true;
            excludedCell[e] = c;
            return;
        }
        var s = Claim(c);
        if (s < 0 || retractAt[s] < Never) return;
        Order(s, dir, StageTurn, clock, false);
    }

    // Stage 0: every cell that is not retracting turns back (G7: at stage 0 with no chase, every cell is 0 or retracting).
    void BackAll()
    {
        for (var i = 0; i < activeCount; i++)
        {
            var s = active[i];
            if (retractAt[s] < Never) continue;
            StartBack(s, clock);
        }
    }

    void Advance()
    {
        for (var i = 0; i < activeCount;)
        {
            var s = active[i];
            AdvanceCell(s);
            // T2: the turn first, so the texel below sees where the spring is this step.
            if (T2Motion) WriteTurn(s);
            WriteTexel(s);
            // T2: a slot stays active until its turn has settled on the print too.
            if (mode[s] == Idle && arrive[s] == Never && retractAt[s] == Never
                && (from[s] == to[s] || clock - fadeAt[s] >= FrontRoomsCueTiming.CrossFade) && TurnSettled(s))
            {
                TurnRest(s, clock);
                isActive[s] = false;
                active[i] = active[--activeCount];
            }
            else i++;
        }
    }

    void AdvanceCell(int s)
    {
        for (var guard = 0; guard < 64; guard++)
        {
            if (frozen) return;
            if (arrive[s] <= clock)
            {
                var ta = arrive[s];
                arrive[s] = Never;
                WaveArrive(s, ta);
                continue;
            }
            float t;
            switch (mode[s])
            {
                case Up:
                    t = UpTime(s, clicks[s]);
                    if (t > clock) return;
                    clicks[s]++;
                    Click(s, clicks[s], t);
                    if (clicks[s] < top[s]) continue;
                    // T0: the full arrow bounces once its third click's fade is done (3 -> 2 -> 3); the rows step after it.
                    var bounce = Bounces(s);
                    if (bounce)
                    {
                        bounceAt[s] = t + FrontRoomsCueTiming.CrossFade;
                        bounceWave[s] = kind[s] == WaveTurn;
                    }
                    // Stepping starts only inside the wave (a turn finishing during the retract just holds), and only from
                    // the full arrow (a lean holds short of it).
                    if (top[s] >= FrontRoomsCueTiming.TurnStates && flowAfter[s] && wave && StepOk(s))
                    {
                        mode[s] = Flow;
                        flowClicks[s] = 0;
                        next[s] = t + (bounce ? FrontRoomsCueTiming.CrossFade + BounceLength(bounceWave[s])
                            : T0Motion ? T0WaveStep : FrontRoomsCueTiming.WaveTurnStep);
                    }
                    else
                    {
                        mode[s] = Held;
                        next[s] = t;
                    }
                    continue;
                case Held:
                    if (retractAt[s] > clock) return;
                    Resolve(s, Mathf.Max(retractAt[s], next[s]));
                    continue;
                case Flow:
                    t = next[s];
                    if (t > clock) return;
                    if (flowClicks[s] % FrontRoomsCueTiming.FlowLoop == 0 && t >= retractAt[s])
                    {
                        Resolve(s, t);
                        continue;
                    }
                    if (TurnOnly || (wave && !StepOk(s)))
                    {
                        // Reduce Motion switched on mid-step, or, inside the wave, the way on now leads toward the Relay
                        // (9.6): settle on the fitted state, one click; a retract then turns it back at its time. Through
                        // the retract a row finishes its loop unasked (interface 3; review m3, left open).
                        if (to[s] != FrontRoomsCueTiming.TurnStates) Click(s, FrontRoomsCueTiming.TurnStates, t);
                        flowClicks[s] = 0;
                        mode[s] = Held;
                        next[s] = t;
                        continue;
                    }
                    flowClicks[s]++;
                    Click(s, FlowState(flowClicks[s]), t);
                    next[s] = t + FrontRoomsCueTiming.FlowClick;
                    continue;
                case Back:
                    t = next[s];
                    if (t > clock) return;
                    if (to[s] <= bottom[s])
                    {
                        // Down to the lean it holds there; down to the print it rests.
                        if (bottom[s] > 0) { mode[s] = Held; top[s] = to[s]; bottom[s] = 0; next[s] = t; continue; }
                        // T2: it rests once its arrow is nearly back too (TurnBackDone); until then it stays in Back.
                        if (!TurnBackDone(s, ref t)) return;
                        mode[s] = Idle;
                        if (pending[s]) StartPending(s, t);
                        continue;
                    }
                    Click(s, to[s] - 1, t);
                    next[s] = t + FrontRoomsCueTiming.TurnBackStep;
                    if (to[s] > bottom[s]) continue;
                    if (bottom[s] > 0) { mode[s] = Held; top[s] = to[s]; bottom[s] = 0; next[s] = t; continue; }
                    // A wave turn waiting on this turn-back starts one back-click later, so the last cross-fade to the
                    // print finishes under the old dir first (review m2; a stage turn's first click is 0.20 s on already).
                    if (pending[s] && pkind[s] == WaveTurn) continue;
                    // T2: the branch above lets it rest (one back-click later at the soonest) once its arrow is nearly back.
                    if (T2Visible(s)) continue;
                    mode[s] = Idle;
                    if (pending[s]) StartPending(s, t);
                    continue;
                default:
                    return;
            }
        }
    }

    // After a turn back: the turn it was waiting for, if it still holds. A stage turn is a new turn start: it needs
    // the stage, no wave, the cell's route now, and no Relay near; a wave turn needs the wave.
    void StartPending(int s, float t)
    {
        pending[s] = false;
        if (pkind[s] == StageTurn || pkind[s] == LeanTurn)
        {
            // The room set's turn as it stands now: the stage's full turn, else the lean, else none.
            if ((stage == 0 && lean == 0) || wave || !RoomRoute(cell[s], out var dir)) return;
            if (NearRelay(cell[s]))
            {
                excluded[s] = true;
                excludedCell[s] = cell[s];
                return;
            }
            if (stage >= 1) StartUp(s, dir, StageTurn, t, false);
            else StartUp(s, dir, LeanTurn, t + LeanFirstAt, false);
        }
        else if (wave) StartUp(s, pdir[s], WaveTurn, t, pflow[s]);
    }

    // The wave reaches a cell: it turns on the pressure route where that reaches, else the calm one, then steps.
    void WaveArrive(int s, float ta)
    {
        if (!WaveDir(cell[s], out var dir)) return;
        // Rows step only where 9.6 allows it (StepOk is asked again at every click).
        var flow = !TurnOnly && Way.StepAllowed(cell[s], dir);
        // A leaning cell on this dir goes up to the full arrow from where it stands first; it steps from there.
        if ((mode[s] == Held || mode[s] == Up) && cdir[s] == dir && top[s] < FrontRoomsCueTiming.TurnStates)
        {
            Retarget(s, WaveTurn, ta);
            flowAfter[s] = flow;
            return;
        }
        switch (mode[s])
        {
            case Idle:
                StartUp(s, dir, WaveTurn, ta, flow);
                return;
            case Held:
                if (cdir[s] != dir) break;
                if (flow)
                {
                    mode[s] = Flow;
                    flowClicks[s] = 0;
                    next[s] = ta;
                }
                flowAfter[s] = flow;
                return;
            case Up:
                if (cdir[s] != dir) break;
                flowAfter[s] = flow;
                return;
            case Flow:
                return;
        }
        Order(s, dir, WaveTurn, ta, flow);
    }

    // The pressure dir only while a door qualifies for the player, else the calm one (9.6; review M1).
    bool WaveDir(GridCoord c, out int dir) => UsePressureRoute ? Way.ChaseRoute(c, out dir) : Way.Route(c, out dir);

    // A cell may step now: not turn only, and its turned dir is one 9.6 lets step (in the wave and through its retract).
    bool StepOk(int s) => !TurnOnly && (cdir[s] & 4) == 0 && Way.StepAllowed(cell[s], cdir[s] & 3);

    // A cell's retract moment (the end of its loop at or after its time): the room set lands on the stage, on the
    // calm route; everything else turns back.
    void Resolve(int s, float t)
    {
        var how = retractMode[s];
        retractMode[s] = RetractNone;
        retractAt[s] = Never;
        flowAfter[s] = false;
        flowClicks[s] = 0;
        bottom[s] = 0;
        if (how == RetractStage && (stage >= 1 || lean >= 1) && !wave && InRoom(cell[s]) && RoomRoute(cell[s], out var dir))
        {
            var turn = RoomTurn;
            if (dir == cdir[s])
            {
                // The stage holds the full arrow; the lean comes down to its state from where the loop ended.
                var want = TurnTop(turn);
                top[s] = want;
                if (to[s] <= want)
                {
                    mode[s] = Held;
                    next[s] = t;
                    return;
                }
                mode[s] = Back;
                bottom[s] = want;
                next[s] = t;
                pending[s] = false;
                return;
            }
            mode[s] = Back;
            next[s] = t;
            pending[s] = true;
            pkind[s] = turn;
            pdir[s] = (byte)dir;
            pflow[s] = false;
            return;
        }
        mode[s] = Back;
        next[s] = t;
        pending[s] = false;
    }

    void WriteTexel(int s)
    {
        var k = from[s] == to[s] ? 1f : Mathf.Clamp01((clock - fadeAt[s]) / FrontRoomsCueTiming.CrossFade);
        // The turned dir until the last fade back to the print is done: else that fade would run under another dir's
        // faces, or pop where the route is message 0 (review m1).
        // A forged set (cdir's bit 2) is message 2: A = dir + 8 (FrontRooms/Surface's CueInk draws it from the forged array).
        // T2: and until the turn has settled on the print (TurnSettled; always true with T2 off).
        var a = mode[s] == Idle && to[s] == 0 && (from[s] == 0 || k >= 1f) && TurnSettled(s) ? Way.TexelA(s) : (byte)((cdir[s] & 3) + ((cdir[s] & 4) != 0 ? 8 : 4));
        var v = to[s] == 0 && k >= 1f ? new Color32(0, 0, 0, a) : new Color32(from[s], to[s], (byte)Mathf.RoundToInt(k * 255f), a);
        // T0: a cell held on the full arrow shows its bounce or jitter as a cross-fade from it toward the 60-degree slice.
        if (k >= 1f && to[s] == FrontRoomsCueTiming.TurnStates)
        {
            var w = Wobble(s);
            if (w > .002f) v = new Color32((byte)FrontRoomsCueTiming.TurnStates, (byte)(FrontRoomsCueTiming.TurnStates - 1), (byte)Mathf.RoundToInt(w * 255f), a);
        }
        if (lay[s]) { ownTexel[s] = v; return; }
        var old = px[s];
        if (old.r == v.r && old.g == v.g && old.b == v.b && old.a == v.a) return;
        px[s] = v;
        texDirty = true;
    }

    // ---------- Field rebuilds: dropped cells, new dirs, the A channel ----------

    void FieldRebuilt()
    {
        for (var s = 0; s < Slots; s++)
        {
            var c = Way.CellAtSlot(s);
            if (isActive[s] || mode[s] != Idle)
            {
                // A chunk dropped (or the window moved past the cell): its texel goes back to the print at once.
                if (cell[s] != c || !world.IsBuilt(c))
                {
                    ResetSlot(s);
                    cell[s] = c;
                    used[s] = true;
                }
            }
            else
            {
                used[s] = true;
                cell[s] = c;
            }
            if (!isActive[s]) WriteTexel(s);
        }
        roomValid = false;
        RefreshRoomTurns();
    }

    // At stage 1-2 (or under the lean) the room set follows the route: a turned cell whose dir changed turns back and turns
    // again (R5: within one rebuild); one that lost its route turns back. A forged set's dir code carries its look (+4), so a
    // cell going from forged to true (or back) on the same dir also turns back first: the look never changes under a turn.
    void RefreshRoomTurns()
    {
        if (wave || (stage == 0 && lean == 0) || frozen) return;
        var turn = RoomTurn;
        for (var i = 0; i < room.Count; i++)
        {
            var c = room[i];
            var s = FrontRoomsWayfinding.Slot(c);
            if (!used[s] || cell[s] != c || retractAt[s] < Never || (mode[s] != Up && mode[s] != Held)) continue;
            if (!RoomRoute(c, out var dir)) StartBack(s, clock);
            else if (dir != cdir[s]) Order(s, dir, turn, turn == LeanTurn ? clock + LeanFirstAt : clock, false);
        }
    }

    // ---------- Forged sets (C29 reopened, 2026-12-17) ----------

    // The room set's route: the forged field where a forgery holds over the cell (dir + 4), else the calm route. While one holds,
    // a cell of its window off the forged way (uphill of where it began, or the dead end itself) turns not at all, so a room never
    // shows forged and true arrows together.
    bool RoomRoute(GridCoord c, out int dir)
    {
        if (forgeryOn)
        {
            if (ForgedDir(c, out dir)) { dir |= 4; return true; }
            if (InForgeWindow(c)) { dir = -1; return false; }
        }
        return Way.Route(c, out dir);
    }

    bool InForgeWindow(GridCoord c) => Mathf.Abs(c.x - forgeFrom.x) <= ForgedWindow + 2 && Mathf.Abs(c.y - forgeFrom.y) <= ForgedWindow + 2;

    bool ForgeField(GridCoord c, out float v)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        v = fField[s];
        return fStamp[s] == forgeStamp && fCell[s] == c;
    }

    // The way down the forged field from a cell of its region (never the dead end itself: there the forgery ends).
    bool ForgedDir(GridCoord c, out int dir)
    {
        dir = -1;
        if (c == forgeEnd || !ForgeField(c, out var here) || here > forgeEntry + ForgedRegionSlack) return false;
        var best = here - 1e-3f;
        for (var k = 0; k < 4; k++)
        {
            var n = new GridCoord(c.x + FrontRoomsWayfinding.DirX[k], c.y + FrontRoomsWayfinding.DirY[k]);
            if (!ForgeField(n, out var v)) continue;
            var cost = StepCost(c, n);
            if (float.IsInfinity(cost)) continue;
            if (v + cost <= here + 1e-3f && v < best) { best = v; dir = k; }
        }
        return dir >= 0;
    }

    // A step between side-by-side built cells: the cell (3 m) plus the opening's cost; infinite through walls, glass and locked doors.
    float StepCost(GridCoord a, GridCoord b)
    {
        if (!world.IsBuilt(a) || !world.IsBuilt(b)) return float.PositiveInfinity;
        var x = forgeMap.Crossing(a, b, out _);
        return float.IsInfinity(x) ? x : MapGrid.CellSize + x;
    }

    static float Hash01(int a, int b, int c)
    {
        unchecked
        {
            var h = (uint)a * 0x9E3779B1u ^ (uint)b * 0x85EBCA77u ^ (uint)c * 0xC2B2AE3Du;
            h ^= h >> 15; h *= 0x2C1B3C6Du; h ^= h >> 12; h *= 0x297A2D39u; h ^= h >> 15;
            return (h & 0xFFFFFFu) / 16777216f;
        }
    }

    // A turn episode begins (a stage-1 entry, a lean's rise from 0): on a forged floor, a share of them start a forgery.
    void MaybeForge()
    {
        if (!ForgedSets || forgeryOn || wave || frozen || world == null || Way == null) return;
        var fl = FloorForTools ?? floorNow;
        if (fl < ForgedFromFloor) return;
        if (!FrontRoomsCueInk.ForgedReady)
        {
            FrontRoomsCueInk.BindForged();
            return;
        }
        forgeEpisode++;
        if (!ForgeEveryEpisodeForTools)
        {
            if (clock < forgeCooldownUntil || forgedThisFloor >= ForgedPerFloor) return;
            if (Hash01(world.Seed, fl, forgeEpisode) >= ForgedShare) return;
        }
        BuildForgery();
    }

    void HeapPush(int slot, float key)
    {
        if (heapCount >= heapSlot.Length) return;
        var i = heapCount++;
        while (i > 0)
        {
            var p = (i - 1) >> 1;
            if (heapKey[p] <= key) break;
            heapSlot[i] = heapSlot[p];
            heapKey[i] = heapKey[p];
            i = p;
        }
        heapSlot[i] = slot;
        heapKey[i] = key;
    }

    int HeapPop(out float key)
    {
        var top = heapSlot[0];
        key = heapKey[0];
        var lastSlot = heapSlot[--heapCount];
        var lastKey = heapKey[heapCount];
        var i = 0;
        while (true)
        {
            var l = 2 * i + 1;
            if (l >= heapCount) break;
            var r = l + 1;
            var m = r < heapCount && heapKey[r] < heapKey[l] ? r : l;
            if (heapKey[m] >= lastKey) break;
            heapSlot[i] = heapSlot[m];
            heapKey[i] = heapKey[m];
            i = m;
        }
        if (heapCount > 0)
        {
            heapSlot[i] = lastSlot;
            heapKey[i] = lastKey;
        }
        return top;
    }

    // From the player's cell: a dead end (one walkable side) 3-12 cells off whose way does not begin with the true route's first
    // step, chosen by the map seed, the floor and the episode; then the field toward it over the window. False when none fits.
    bool BuildForgery()
    {
        var player = world.Player;
        if (player == null || forgeMap == null) return false;
        var p = world.CellOf(player.position);
        if (!world.IsBuilt(p)) return false;
        Way.Route(p, out var trueFirst);
        // the walk out from the player (bfsQueue / bfsStamp / bfsDist are the wave's, idle at an episode's start)
        bfsId++;
        var ps = FrontRoomsWayfinding.Slot(p);
        var head = 0;
        var tail = 0;
        bfsQueue[tail++] = ps;
        bfsStamp[ps] = bfsId;
        bfsDist[ps] = 0;
        fFirst[ps] = -1;
        fCell[ps] = p;
        var pick = -1;
        var pickKey = float.PositiveInfinity;
        var fl = FloorForTools ?? floorNow;
        GridCoord? exit = ExitNow;
        while (head < tail)
        {
            var s = bfsQueue[head++];
            var c = fCell[s];
            var d = bfsDist[s];
            var open = 0;
            for (var k = 0; k < 4; k++)
            {
                var n = new GridCoord(c.x + FrontRoomsWayfinding.DirX[k], c.y + FrontRoomsWayfinding.DirY[k]);
                if (Mathf.Abs(n.x - p.x) > ForgedWindow || Mathf.Abs(n.y - p.y) > ForgedWindow) continue;
                if (float.IsInfinity(StepCost(c, n))) continue;
                open++;
                var ns = FrontRoomsWayfinding.Slot(n);
                if (bfsStamp[ns] == bfsId || d + 1 > ForgedMaxCells) continue;
                bfsStamp[ns] = bfsId;
                bfsDist[ns] = d + 1;
                fFirst[ns] = d == 0 ? k : fFirst[s];
                fCell[ns] = n;
                bfsQueue[tail++] = ns;
            }
            // a dead end: one walkable side, far enough, not the EXIT's front, not a station, its way out not the truth's
            if (open == 1 && d >= ForgedMinCells && (!exit.HasValue || exit.Value != c) && (!Way.Station.HasValue || Way.Station.Value != c)
                && fFirst[s] >= 0 && fFirst[s] != trueFirst)
            {
                var key = Hash01(c.x * 73856093 ^ c.y * 19349663, fl, forgeEpisode + 7919);
                if (key < pickKey) { pickKey = key; pick = s; }
            }
        }
        if (pick < 0) return false;
        forgeEnd = fCell[pick];
        forgeFrom = p;
        // the field toward the dead end over the window (Dijkstra, a cell plus the opening's cost a step)
        forgeStamp++;
        heapCount = 0;
        var es = FrontRoomsWayfinding.Slot(forgeEnd);
        fStamp[es] = forgeStamp;
        fCell[es] = forgeEnd;
        fField[es] = 0f;
        HeapPush(es, 0f);
        while (heapCount > 0)
        {
            var s = HeapPop(out var dist);
            var c = fCell[s];
            if (fStamp[s] != forgeStamp || fField[s] < dist - 1e-3f) continue;
            for (var k = 0; k < 4; k++)
            {
                var n = new GridCoord(c.x + FrontRoomsWayfinding.DirX[k], c.y + FrontRoomsWayfinding.DirY[k]);
                if (!InForgeWindow(n)) continue;
                var cost = StepCost(n, c);
                if (float.IsInfinity(cost)) continue;
                var ns = FrontRoomsWayfinding.Slot(n);
                var nd = dist + cost;
                if (fStamp[ns] == forgeStamp && fCell[ns] == n && fField[ns] <= nd) continue;
                fStamp[ns] = forgeStamp;
                fCell[ns] = n;
                fField[ns] = nd;
                HeapPush(ns, nd);
            }
        }
        if (!ForgeField(p, out var entry)) return false;
        // where it began: the room set's highest value (the whole room turns with it), never more than the player's + two cells
        forgeEntry = entry;
        for (var i = 0; i < room.Count; i++)
            if (ForgeField(room[i], out var v) && v > forgeEntry && v <= entry + 2f * MapGrid.CellSize) forgeEntry = v;
        forgeryOn = true;
        forgeStartedAt = clock;
        forgedThisFloor++;
        Debug.Log("[FrontRoomsWayCue] forged set " + forgedThisFloor + " on floor " + fl + ": from " + p + " to the dead end " + forgeEnd
            + " (" + entry.ToString("0.#", System.Globalization.CultureInfo.InvariantCulture) + " m; the true first step " + trueFirst + ")");
        return true;
    }

    // Each step while one holds: it ends at the dead end (the room set then turns true), when the player walks back up out of it,
    // and after ForgedMaxSeconds.
    void UpdateForgery()
    {
        if (!forgeryOn || world == null || world.Player == null) return;
        var p = world.CellOf(world.Player.position);
        var reached = Mathf.Abs(p.x - forgeEnd.x) <= 1 && Mathf.Abs(p.y - forgeEnd.y) <= 1;
        var left = !InForgeWindow(p) || !ForgeField(p, out var v) || v > forgeEntry + ForgedLeaveSlack;
        if (reached || left || clock - forgeStartedAt > ForgedMaxSeconds) EndForgery(true);
    }

    void EndForgery(bool turnTrue)
    {
        if (!forgeryOn) return;
        forgeryOn = false;
        forgeCooldownUntil = clock + ForgedCooldownSeconds;
        if (turnTrue) RefreshRoomTurns();
    }

    // ---------- The room set ----------

    bool InRoom(GridCoord c)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        return roomMark[s] == roomStamp && roomMarkCell[s] == c;
    }

    void UpdateRoom()
    {
        var player = world.Player;
        if (player == null) return;
        var p = world.CellOf(player.position);
        if (roomValid && p == roomFor && roomBuild == Way.Revision) return;
        roomValid = true;
        roomFor = p;
        roomBuild = Way.Revision;
        var swap = oldRoom;
        oldRoom = room;
        room = swap;
        FrontRoomsWayfinding.RoomSet(world, p, room);
        roomStamp++;
        for (var i = 0; i < room.Count; i++)
        {
            var s = FrontRoomsWayfinding.Slot(room[i]);
            roomMark[s] = roomStamp;
            roomMarkCell[s] = room[i];
        }
        // A cell that leaves the set is tested afresh if it joins again (a new turn start).
        for (var i = 0; i < oldRoom.Count; i++)
        {
            var c = oldRoom[i];
            var e = FrontRoomsWayfinding.Slot(c);
            if (!InRoom(c) && excludedCell[e] == c) excluded[e] = false;
        }
        if (frozen || wave || (stage == 0 && lean == 0)) return;
        // At stage 1-2 (or under the lean) the set follows the player: cells left behind turn back, cells gained turn.
        for (var i = 0; i < oldRoom.Count; i++)
        {
            var c = oldRoom[i];
            if (InRoom(c)) continue;
            var s = FrontRoomsWayfinding.Slot(c);
            if (used[s] && cell[s] == c && retractAt[s] == Never) StartBack(s, clock);
        }
        if (stage >= 1) for (var i = 0; i < room.Count; i++) TryTurn(room[i], true);
        else for (var i = 0; i < room.Count; i++) TryLean(room[i], true, false);
    }

    // ---------- The Relay (stage turns' exclusion; the pressure route) ----------

    bool NearRelay(GridCoord c)
    {
        if (relayAt != clock)
        {
            relayAt = clock;
            relayOn = hunter != null && hunter.Released;
            relayRoomW = 0;
            if (relayOn)
            {
                relayCell = world.CellOf(hunter.Position);
                var chunk = MapGrid.ChunkOf(relayCell);
                if (world.Cache.TryGetGenerated(chunk, out var data))
                {
                    var o = MapGrid.ChunkOrigin(chunk);
                    for (var r = data.rooms.Length - 1; r >= 0; r--)
                    {
                        var rect = data.rooms[r];
                        if (!rect.Contains(relayCell.x - o.x, relayCell.y - o.y)) continue;
                        relayRoomX = o.x + rect.x;
                        relayRoomY = o.y + rect.y;
                        relayRoomW = rect.w;
                        relayRoomH = rect.h;
                        break;
                    }
                }
            }
        }
        if (!relayOn) return false;
        if (Mathf.Max(Mathf.Abs(c.x - relayCell.x), Mathf.Abs(c.y - relayCell.y)) <= RelayClearCells) return true;
        return relayRoomW > 0 && c.x >= relayRoomX && c.x < relayRoomX + relayRoomW && c.y >= relayRoomY && c.y < relayRoomY + relayRoomH;
    }

    /// <summary>Tools: the Relay cell's exclusion as a stage turn reads it now.</summary>
    public bool NearRelayForTools(GridCoord c)
    {
        relayAt = -1f;
        return NearRelay(c);
    }

    void UpdatePressure(bool force)
    {
        if (!UsePressureRoute || hunter == null || !hunter.Released) return;
        // A calm rebuild drops the pressure route: build it again at once, or every row would stop stepping.
        if (!Way.PressureValid) force = true;
        if (!force && clock - pressureAt < PressureRefreshSeconds) return;
        var rc = world.CellOf(hunter.Position);
        var pc = world.Player != null ? world.CellOf(world.Player.position) : rc;
        if (!force && Way.PressureValid && rc == pressureRelay && pc == pressurePlayer && Way.Revision == pressureRevision) return;
        Way.BuildPressure(rc, pc);
        pressureAt = clock;
        pressureRelay = rc;
        pressurePlayer = pc;
        pressureRevision = Way.Revision;
    }

    // ---------- The wave ----------

    void StartWave()
    {
        EndForgery(false);
        if (wave) return;
        // A97: a chase ends the first-burst wait at once (the wave over the stage): its retract lands on the stage as it stands.
        if (burstWait)
        {
            burstWait = false;
            stage = burstWaitStage;
        }
        wave = true;
        waveId++;
        t0Episode++;
        // T0: this chase's wave speed, 8-12 m/s from the map seed and the wave's number (before T0: 8 m/s).
        waveSpeed = T0Motion ? Mathf.Lerp(T0WaveSpeedMin, T0WaveSpeedMax, Hash01(world.Seed, waveId, 7717)) : FrontRoomsCueTiming.WaveSpeed;
        if (FrontRoomsCueInk.Ready) ArrowsTurned?.Invoke("chase");
        UpdateRoom();
        UpdatePressure(true);
        var t0 = clock;
        // Steps from the room set over open ways (PassageBetween Open), inside the window.
        bfsId++;
        int head = 0, tail = 0;
        var player = world.Player != null ? world.CellOf(world.Player.position) : default;
        if (room.Count > 0)
        {
            for (var i = 0; i < room.Count; i++)
                if (Way.InWindow(room[i])) Enqueue(room[i], 0, ref tail);
        }
        else if (Way.InWindow(player) && world.IsBuilt(player)) Enqueue(player, 0, ref tail);
        while (head < tail)
        {
            var s = bfsQueue[head++];
            var c = Way.CellAtSlot(s);
            for (var k = 0; k < 4; k++)
            {
                var n = new GridCoord(c.x + FrontRoomsWayfinding.DirX[k], c.y + FrontRoomsWayfinding.DirY[k]);
                if (!Way.InWindow(n)) continue;
                var ns = FrontRoomsWayfinding.Slot(n);
                if (bfsStamp[ns] == bfsId || !world.IsBuilt(n) || world.PassageBetween(c, n) != FrontRoomsMapWorld.Passage.Open) continue;
                Enqueue(n, bfsDist[s] + 1, ref tail);
            }
        }
        for (var s = 0; s < Slots; s++)
        {
            var c = Way.CellAtSlot(s);
            if (!WaveDir(c, out _)) continue;
            int d;
            if (bfsStamp[s] == bfsId) d = bfsDist[s];
            else
            {
                float dx = c.x - player.x, dy = c.y - player.y;
                d = Mathf.RoundToInt(Mathf.Sqrt(dx * dx + dy * dy) * UnreachedWaveFactor);
            }
            var slot = Claim(c);
            if (slot < 0) continue;
            waveTag[slot] = waveId;
            waveDist[slot] = d;
            var at = t0 + d * MapGrid.CellSize / waveSpeed;
            // T0: each cell +-40 ms by its hash and the wave, never before the wave's start.
            if (T0Motion) at = Mathf.Max(t0, at + T0WaveJitter * (2f * Hash01(c.x, c.y, 7727 + waveId) - 1f));
            arrive[slot] = at;
            // A new chase takes over a retract still running.
            retractAt[slot] = Never;
            retractMode[slot] = RetractNone;
            Activate(slot);
        }
    }

    void Enqueue(GridCoord c, int d, ref int tail)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        if (bfsStamp[s] == bfsId) return;
        bfsStamp[s] = bfsId;
        bfsDist[s] = d;
        bfsQueue[tail++] = s;
    }

    // Outside-in over RetractWindow: the furthest cell the wave reached first, the room set (step 0) last.
    void EndWave()
    {
        wave = false;
        var t = clock;
        var dmax = 1;
        for (var i = 0; i < activeCount; i++)
        {
            var s = active[i];
            if (waveTag[s] == waveId && arrive[s] == Never && mode[s] != Idle && waveDist[s] > dmax) dmax = waveDist[s];
        }
        for (var i = 0; i < activeCount; i++)
        {
            var s = active[i];
            if (waveTag[s] != waveId) continue;
            if (arrive[s] < Never) { arrive[s] = Never; continue; }
            if (mode[s] == Idle) continue;
            if (mode[s] == Back)
            {
                // Turning back to take the wave's turn: the wave is over, so it just turns back.
                if (pending[s] && pkind[s] == WaveTurn) pending[s] = false;
                continue;
            }
            retractAt[s] = t + (1f - waveDist[s] / (float)dmax) * FrontRoomsCueTiming.RetractWindow;
            retractMode[s] = RetractStage;
        }
        // A cell the wave never took (its route went during the chase) answers to the stage (or the lean) as it stands now.
        for (var i = 0; i < activeCount; i++)
        {
            var s = active[i];
            if (waveTag[s] == waveId || retractAt[s] < Never) continue;
            if ((stage == 0 && lean == 0) || !InRoom(cell[s])) StartBack(s, t);
        }
        // A stage that began during the wave: the room set's cells at rest make the stage turn now (a new turn start).
        if (stage >= 1)
        {
            System.Array.Clear(excluded, 0, Slots);
            UpdateRoom();
            for (var i = 0; i < room.Count; i++) TryTurn(room[i], false);
        }
        // Else the lean: the cells the wave took land on it as their retract ends (Resolve); the rest of the set leans now.
        else if (lean >= 1)
        {
            System.Array.Clear(excluded, 0, Slots);
            LeanRoom(false);
        }
    }

    // ---------- Out to the shader ----------

    void Flush()
    {
        if (tex == null) return;
        var root = world.transform.position;
        if (!originSet || root != origin)
        {
            origin = root;
            originSet = true;
            Shader.SetGlobalVector(OriginId, new Vector4(root.x, root.z, MapGrid.CellSize, tooWide ? 0f : 1f));
        }
        if (texDirty)
        {
            tex.Apply(false);
            texDirty = false;
        }
        // T2: the turns, and the switch the shader's T2 path reads (on while the driver is bound with a turn texture).
        if (turnTex != null && turnDirty)
        {
            turnTex.Apply(false);
            turnDirty = false;
        }
        // 0 while no cell is active (every turn is then exactly 0: the print), so the shader's T2 branch is skipped.
        var turnOn = T2Motion && turnTex != null && (activeCount > 0 || layCount > 0) && !tooWide ? 1 : 0;
        if (turnOn != turnOnSet)
        {
            turnOnSet = turnOn;
            Shader.SetGlobalFloat(TurnOnId, turnOn);
        }
        // The cue slices are authored on K00: the ambient print holds there while any cell is off 0.
        var any = (activeCount > 0 || layCount > 0) && !tooWide;
        if (any != holdSet && Application.isPlaying)
        {
            var print = FrontRoomsPrintDriver.Instance;
            if (print != null) print.SetHold("cue", any);
            holdSet = any;
        }
    }

    void LogStats(string when)
    {
        if (Way == null) return;
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        Debug.Log("[FrontRoomsWayCue] " + when + ": field " + Way.Builds + " rebuilds, max " + Way.MaxBuildMs.ToString("0.00", inv) + " ms, mean "
            + (Way.Builds > 0 ? Way.TotalBuildMs / Way.Builds : 0f).ToString("0.00", inv) + " ms, last " + Way.LastBuildMs.ToString("0.00", inv) + " ms ("
            + Way.FrontierBuilds + " with the frontier rule, " + Way.CapBuilds + " past the cap); target "
            + (Way.HasTarget ? (Way.TargetIsStation ? "station " : "N ") + Way.Target : "none") + ", " + Way.RoutedCells + " cells routed; pressure "
            + Way.PressureBuilds + " builds, max " + Way.MaxPressureMs.ToString("0.00", inv) + " ms" + (Way.PressureValid ? (Way.PressureReachesPlayer ? ", a door qualifies" : ", no door qualifies") : "")
            + "; " + Way.FrontierCells + " frontier-routed of " + Way.BuiltCells + " built; driver max step " + MaxStepMs.ToString("0.00", inv)
            + " ms, " + activeCount + " cells active, stage " + stage + (wave ? ", wave" : "") + (frozen ? ", frozen" : ""));
    }
}
