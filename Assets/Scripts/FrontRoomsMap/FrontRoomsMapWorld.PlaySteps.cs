using System;
using System.Collections;
using System.Collections.Generic;
using FrontRooms.Map;
using Unity.Jobs;
using UnityEngine;

/// <summary>
/// H6, stepped chunk builds in play on handhelds (Documentation/research/tech_art/50_handheld.md section 3, row H6; Red 2026-12-10
/// 16:00:40, all as recommended; the game visual line's asks, structures_assets/handheld/loading_queues_asks.md, map line, H6).
/// Stream builds a missing chunk whole in one frame (BuildSteps run through, its announcements too: Mac Editor median 22.7 ms, max
/// 135.7 ms) and drops every chunk out of range in one frame. On an iPhone or iPad (<see cref="PlayStepsPlatform"/>; in the Editor
/// only under a harness's FrontRoomsHandheld.Force), while the map streams round the walking player (begun, not a prebuilt slot, no
/// StreamFocus: never the title's slot, Begin's build-all, a floor change or a start door that holds the player), it streams in
/// steps instead:
/// <list type="bullet">
/// <item><description>One budget a frame, <see cref="PlayBudgetMs"/>, shared: the map's chunk work first (its drop or the let-go of
/// the chunk in flight, a chunk built at once, the steps of the chunk in flight), then the game visual line's stair queue
/// (FrontRoomsStairWork's PlayAllow, PlaySpend and PlayIdle, asked in its LateUpdate after the map's Update: less than its unit is
/// refused, and the unit is given after StarveFrames - 1 refusals in a row, TitleBudget's rule).</description></item>
/// <item><description>A missing chunk is built through the title slot's stepped path (BuildSteps with stepped: its meshes uploaded at
/// once, its collision cooked on a worker), one chunk in flight, in Stream's order, under what the frame's budget has left; then its
/// announcements, a step each. A missing chunk needed now (under the player or next to it, or in sight: its bounds grown by
/// <see cref="PlaySightMarginMetres"/> meet the camera's frustum, whose far plane is the map's SightDistance in play) is built at
/// once by today's path, and the chunk in flight is finished at once when it is needed now. X's chunk built or finished at once
/// has its EXIT dress pieces finished at once too (FrontRoomsStairWork.FinishAttachedNow), as on any frame the EXIT leaf is in
/// view while pieces still hang (AttachedPending).</description></item>
/// <item><description>One chunk goes a frame: the farthest out of the kept set, never the player's chunk or the one in flight.
/// </description></item>
/// <item><description>Prefetch: while the player walks faster than <see cref="PlayPrefetchSpeed"/>, the next row of chunks ahead along
/// the walk's main axis (one ring out, five chunks: about 24 m of lead) is built too, after the radius; it is kept until the walk
/// turns.</description></item>
/// <item><description>The stair queue's hooks are set once, the first time a map steps in Play: PlayDeferral reads true exactly while
/// a map steps (the EXIT pieces built in play queue under the budget), false for the title, Begin's build-all, a floor change and a
/// held start door. NextFloor finishes the pieces that hang (FinishAttachedNow) before the next floor's first frame.</description></item>
/// <item><description>A chunk in flight that leaves the kept set, is rebuilt, or is cut by a floor change, a Begin, a rebase, the start
/// area's return or the map's release ends clean: its collision job completed, everything it made undone (Unregister), no
/// announcement for it once it is gone. Its lamps stay dark until it is registered (TickFixtures then takes them up), so a chunk part
/// way never lights the frame.</description></item>
/// <item><description>Nobody sees a chunk part way, nor the prefetch row (past the far plane): a chunk let go part way, and a
/// prefetched chunk dropped before it ever lay within the radius, keep the drop record they had before their build (the player
/// last saw them then), or none when they had none (TrimToWindow's rule for a drop nobody saw), so the revisit shift and the
/// re-plan's gone test and band holds read the map as on the desktop.</description></item>
/// <item><description>Development builds: a play frame over <see cref="PlaySlowFrameMs"/> logs the map's work in it (WorkInFrame).
/// </description></item>
/// </list>
/// Desktop, WebGL and the Editor without a forced handheld run today's code exactly: PlayFrameBegin finds the switch off, and every
/// hook in Stream reads playStepping, false there.
/// </summary>
public sealed partial class FrontRoomsMapWorld
{
    /// <summary>H6: the play-time budget a frame (ms): the map's chunk work first, then the stair queue (technical art's 3-4 ms).</summary>
    public const float PlayBudgetMs = 3.5f;

    /// <summary>H6: a missing chunk this many rings or fewer from the player's chunk is built at once (the chunk under the player and
    /// those next to it: the player could reach them before their steps end).</summary>
    public const int PlayNearRings = 1;

    /// <summary>H6, "in sight" (m): a missing chunk whose bounds, grown this much on every side, meet the camera's frustum is built at
    /// once (the far plane plus this margin; one cell, more than a frame's walk or turn moves the view by at 30 m).</summary>
    public const float PlaySightMarginMetres = 3f;

    /// <summary>H6: over this walking speed (m/s, smoothed) the row ahead is built too (the prefetch row, about 24 m of lead).</summary>
    public const float PlayPrefetchSpeed = 1f;

    /// <summary>H6, development builds: a play frame at least this long (ms) logs the map's work in it.</summary>
    public const float PlaySlowFrameMs = 50f;

    // The walk's smoothing (s); the fastest move a frame that still counts as a walk (m/s: a teleport, a rebase or a stair's move is
    // not one); how far the other axis must lead before the prefetch row turns to it (a diagonal walk keeps its row); the least of the
    // frame's budget left (ms) for the chunk in flight to take a step (a sliver after a drop starts no step that may run long).
    const float PlayVelocitySmoothSeconds = .25f, PlayTeleportSpeed = 20f, PlayAxisLead = 1.25f, PlayStepFloorMs = .5f;
    // A chunk's height for its bounds (m, map space): below the floor slabs and a pool's basin, above a Tall ceiling.
    const float PlayChunkLow = -2f, PlayChunkHigh = 7f;
    // The stair queue's starvation rule: TitleBudget's.
    const int PlayStarveFrames = FrontRooms3DGame.TitleBudget.StarveFrames;

    // The chunk in flight: whether its first step ran, its chunk, its build steps (BuildSteps, stepped) until it is registered, then
    // its announcements (AnnounceSteps); the Lights its steps made (dark until it is registered) and how they were; its frames and
    // milliseconds so far.
    bool playInFlight, playStarted;
    GridCoord playCoord;
    BuiltChunk playChunk;
    IEnumerator playBuild, playAnnounce;
    readonly List<Light> playLights = new List<Light>();
    readonly List<bool> playLightsWere = new List<bool>();
    int playFixturesSeen, playFrames;
    double playMs;
    // The chunk in flight's drop record as Stream took it off at its start (the player last saw the chunk then), kept unless its
    // revisit shift was taken: a let-go puts it back. What PlayStepFor saw of the next chunk in flight before Stream's shift: its
    // chunk, its record and the shifts so far.
    bool playHadDrop, playNextHadDrop;
    float playDropAt, playNextDropAt;
    GridCoord playNextCoord;
    int playNextShifts;
    // Prefetched chunks registered past the radius and not within it since (nobody has seen them: the row lies past the far plane),
    // with the drop record each had before its build (NaN: none, or its revisit shift was taken).
    readonly Dictionary<GridCoord, float> playUnseen = new Dictionary<GridCoord, float>();
    // The last Update found the stepped streaming wanted, and no Begin or NextFloor came since (what the stair queue's PlayDeferral
    // reads with the switch). This frame, between PlayFrameBegin and PlayFrameEnd only (so Begin's build-all and the tools' own
    // Stream calls never step): stepping, whether a chunk already went, whether a camera says what is in sight, the prefetch ring
    // Stream's loop reaches (1 while the row is built, else 0), the centre and the player's chunk, the frustum and a chunk's half
    // axes in world space.
    bool playArmed, playStepping, playDropped, playSight;
    int playPrefetchRing;
    GridCoord playCenter, playPlayerChunk;
    readonly Plane[] playPlanes = new Plane[6];
    Vector3 playHalfX, playHalfY, playHalfZ;
    // The walk: the last position, the smoothed flat velocity (world), the prefetch row's step (map chunks; (0, 0) none yet) and
    // whether the row is built now.
    bool playHavePos, playPrefetchOn;
    Vector3 playLastPos, playVelocity;
    GridCoord playAhead;
    // This floor stepped (NextFloor then finishes the stair queue's hanging pieces); the game whose camera says what is in sight,
    // looked up once; the last frame that stepped (the slow-frame log reads the frame before); failed chunks to forget.
    bool playFloorStepped, playGameLooked;
    FrontRooms3DGame playGame;
    int playLastFrame = int.MinValue;
    readonly List<GridCoord> playScratch = new List<GridCoord>();

    // The map that steps now (one at a time), whether the stair queue's hooks are set, the shared budget's frame key, what was spent
    // in it and the stair queue's refusals in a row; the tools frames' own keys (Time.frameCount stands still in edit mode).
    static FrontRoomsMapWorld playStepsMap;
    static bool playHooksSet;
    static int playBudgetFrame = int.MinValue, playRefused, playToolsKey = -1;
    static float playSpent;

    /// <summary>
    /// H6: the camera whose frustum says a chunk is in sight. Null: the game's camera when the map stands under FrontRooms3DGame (its
    /// BackdropCamera), else Camera.main; with none, only the chunks under and next to the player are needed now. Tools and tests set it.
    /// </summary>
    public Camera SightCamera { get; set; }

    /// <summary>H6 counts since the map was made (tools, tests, logs): chunks built in steps to their end; built at once while stepping
    /// (needed now); finished at once part way (needed now); let go part way; dropped by the one-a-frame rule.</summary>
    public int PlayChunksStepped { get; private set; }
    public int PlayChunksAtOnce { get; private set; }
    public int PlayChunksFinishedNow { get; private set; }
    public int PlayChunksLetGo { get; private set; }
    public int PlayDrops { get; private set; }

    /// <summary>H6: the prefetch row's step in map chunks ((1, 0), (-1, 0), (0, 1) or (0, -1); (0, 0) none), tools and tests.</summary>
    public GridCoord PlayPrefetchStep => playAhead;

    /// <summary>
    /// H6's platform switch: iOS and Android players (FrontRoomsHandheld.Active), and in the Editor only under a harness's
    /// FrontRoomsHandheld.Force (as FrontRoomsMemoryRelease.On: the interactive touch preview keeps today's streaming). Never on the
    /// desktop or in WebGL.
    /// </summary>
    public static bool PlayStepsPlatform
    {
        get
        {
#if UNITY_EDITOR
            return FrontRoomsHandheld.Forced && FrontRoomsHandheld.Active;
#elif UNITY_WEBGL
            return false;
#else
            return FrontRoomsHandheld.Active;
#endif
        }
    }

    // The stepped streaming is wanted on this map now (the platform, begun round a player, not a prebuilt slot, no StreamFocus); in
    // Play, it is live once an Update armed it (what the stair queue's PlayDeferral reads: false inside Begin, NextFloor and the title).
    bool PlayStepsWanted => PlayStepsPlatform && begun && !Prebuilding && player != null && !StreamFocus.HasValue;
    bool PlayStepsLive => playArmed && PlayStepsWanted && Application.isPlaying && isActiveAndEnabled;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void PlayStepsResetStatics()
    {
        playStepsMap = null;
        playHooksSet = false;
        playBudgetFrame = int.MinValue;
        playSpent = 0f;
        playRefused = 0;
        playToolsKey = -1;
    }

    // Once, the first time a map steps in Play (handhelds only: the desktop never sets them, so the stair queue's play path stays as
    // it was there). They read this class's statics; FrontRoomsStairWork keeps them (not reset at SubsystemRegistration).
    static void SetPlayHooks()
    {
        if (playHooksSet) return;
        playHooksSet = true;
        FrontRoomsStairWork.PlayDeferral = () => playStepsMap != null && playStepsMap.PlayStepsLive;
        FrontRoomsStairWork.PlayAllow = PlayBudgetAllow;
        FrontRoomsStairWork.PlaySpend = PlayBudgetSpend;
        FrontRoomsStairWork.PlayIdle = PlayBudgetIdle;
    }

    // The shared budget's frame: a new key starts it empty. The map's Update and the stair queue's LateUpdate share Time.frameCount;
    // a tools frame has a key of its own.
    static void PlayBudgetFrame(int key)
    {
        if (key == playBudgetFrame) return;
        playBudgetFrame = key;
        playSpent = 0f;
    }

    static float PlayBudgetLeft => PlayBudgetMs - playSpent;

    // FrontRoomsStairWork.PlayAllow: what the map's work left of this frame's budget, at most what the queue wants; less than its unit
    // is refused (0), except after PlayStarveFrames - 1 refusals in a row, when the unit is given (a slice may overrun by one unit).
    static float PlayBudgetAllow(float wantMs, float unitMs)
    {
        PlayBudgetFrame(Time.frameCount);
        var allow = Mathf.Min(Mathf.Max(0f, wantMs), PlayBudgetLeft);
        var unit = Mathf.Max(unitMs, .01f);
        if (allow < unit)
        {
            if (++playRefused < PlayStarveFrames) return 0f;
            allow = unit;
        }
        playRefused = 0;
        return allow;
    }

    // FrontRoomsStairWork.PlaySpend: what the slice it was allowed took.
    static void PlayBudgetSpend(float ms)
    {
        PlayBudgetFrame(Time.frameCount);
        playSpent += Mathf.Max(0f, ms);
    }

    // FrontRoomsStairWork.PlayIdle: the queue has nothing left for this budget; its refusals start again.
    static void PlayBudgetIdle() => playRefused = 0;

    // UpdateBody, before Stream (and StreamFrameForTools): whether this frame steps. First, either way, the prefetched chunks nobody has
    // seen are brought up to date (PlayUnseenTrack). Not: a chunk left in flight goes and the walk is forgotten, nothing else.
    // Stepping: the hooks (once, in Play), the budget's frame, the slow-frame log, the walk and its prefetch row, the centre, the
    // camera's frustum; then the chunk in flight goes once out of the kept set (the frame's one teardown), or is finished at once when
    // it is needed now.
    void PlayFrameBegin(float dt, bool tools = false)
    {
        PlayUnseenTrack();
        playStepping = false;
        playPrefetchRing = 0;
        playDropped = false;
        if (!PlayStepsWanted || (!tools && !(Application.isPlaying && isActiveAndEnabled)))
        {
            playArmed = false;
            if (playInFlight) LetGoPlayChunk("the stepped streaming went off");
            playHavePos = false;
            playPrefetchOn = false;
            playAhead = default(GridCoord);
            return;
        }
        playArmed = true;
        if (tools)
        {
            playToolsKey = playToolsKey > int.MinValue + 2 ? playToolsKey - 1 : -1;
            PlayBudgetFrame(playToolsKey);
        }
        else
        {
            SetPlayHooks();
            playStepsMap = this;
            LogSlowPlayFrame();
            playLastFrame = Time.frameCount;
            PlayBudgetFrame(Time.frameCount);
        }
        playStepping = true;
        playFloorStepped = true;
        PlayWalk(dt);
        playPrefetchRing = playPrefetchOn ? 1 : 0;
        playCenter = ChunkOf(StreamCenter);
        playPlayerChunk = ChunkOf(player.position);
        PlayFrustum();
        if (!playInFlight) return;
        if (!InPlayKeep(playCoord)) LetGoPlayChunk("out of range");
        else if (PlayNeededNow(playCoord)) FinishPlayChunkNow("needed now");
    }

    // UpdateBody, after Stream: the chunk in flight steps on under what the frame's budget has left; the EXIT is dressed whole when
    // its leaf is in view with pieces still hanging; the stepping window closes.
    void PlayFrameEnd()
    {
        if (!playStepping) return;
        StepPlayChunk();
        PlayExitInView();
        playStepping = false;
        playPrefetchRing = 0;
    }

    // Development builds (the Editor too, under a forced handheld): the frame before, when it also stepped and took over
    // PlaySlowFrameMs, with the map's work in it (technical art's hitch rows against chunk-line crossings).
    void LogSlowPlayFrame()
    {
        if (!Debug.isDebugBuild || playLastFrame != Time.frameCount - 1) return;
        var ms = Time.unscaledDeltaTime * 1000f;
        if (ms <= PlaySlowFrameMs) return;
        var work = WorkInFrame(Time.frameCount - 1);
        Debug.Log("[FrontRoomsMap] H6 play frame " + (Time.frameCount - 1) + " took " + ms.ToString("0.0") + " ms; the map's work: "
            + (work.Length > 0 ? work : "none") + (playInFlight ? "; chunk " + playCoord + " in flight" : ""));
    }

    // The walk the prefetch reads: the player's flat velocity, smoothed (a move faster than PlayTeleportSpeed is no walk and is left
    // out), and the row ahead along its main axis in map space, turned to the other axis only once that one leads by PlayAxisLead.
    void PlayWalk(float dt)
    {
        var p = player.position;
        if (!playHavePos) playVelocity = Vector3.zero;
        else if (dt > 0f)
        {
            var v = (p - playLastPos) / dt;
            v.y = 0f;
            if (v.sqrMagnitude <= PlayTeleportSpeed * PlayTeleportSpeed)
                playVelocity = Vector3.Lerp(playVelocity, v, 1f - Mathf.Exp(-dt / PlayVelocitySmoothSeconds));
        }
        playLastPos = p;
        playHavePos = true;
        playPrefetchOn = playVelocity.sqrMagnitude > PlayPrefetchSpeed * PlayPrefetchSpeed;
        if (!playPrefetchOn) return;
        var local = transform.InverseTransformDirection(playVelocity);
        float ax = Mathf.Abs(local.x), az = Mathf.Abs(local.z);
        var alongX = playAhead.x != 0 ? az <= ax * PlayAxisLead : playAhead.y != 0 ? ax > az * PlayAxisLead : ax >= az;
        playAhead = alongX ? new GridCoord(local.x >= 0f ? 1 : -1, 0) : new GridCoord(0, local.z >= 0f ? 1 : -1);
    }

    // The camera's frustum this frame (its far plane the map's SightDistance in play) and a chunk's half axes in world space.
    void PlayFrustum()
    {
        var cam = PlaySightCam();
        playSight = cam != null;
        if (!playSight) return;
        GeometryUtility.CalculateFrustumPlanes(cam, playPlanes);
        var half = MapGrid.ChunkSize * .5f;
        playHalfX = transform.TransformVector(new Vector3(half, 0f, 0f));
        playHalfY = transform.TransformVector(new Vector3(0f, (PlayChunkHigh - PlayChunkLow) * .5f, 0f));
        playHalfZ = transform.TransformVector(new Vector3(0f, 0f, half));
    }

    Camera PlaySightCam()
    {
        if (SightCamera != null) return SightCamera;
        if (!playGameLooked)
        {
            playGameLooked = true;
            playGame = GetComponentInParent<FrontRooms3DGame>();
        }
        var cam = playGame != null ? playGame.BackdropCamera : null;
        return cam != null ? cam : Camera.main;
    }

    // In sight: the chunk's bounds (its square, PlayChunkLow to PlayChunkHigh), grown by PlaySightMarginMetres, meet the frustum.
    bool PlayInSight(GridCoord c)
    {
        if (!playSight) return false;
        var center = transform.TransformPoint(new Vector3((c.x + .5f) * MapGrid.ChunkSize, (PlayChunkLow + PlayChunkHigh) * .5f, (c.y + .5f) * MapGrid.ChunkSize));
        var m = PlaySightMarginMetres;
        var extents = new Vector3(
            Mathf.Abs(playHalfX.x) + Mathf.Abs(playHalfY.x) + Mathf.Abs(playHalfZ.x) + m,
            Mathf.Abs(playHalfX.y) + Mathf.Abs(playHalfY.y) + Mathf.Abs(playHalfZ.y) + m,
            Mathf.Abs(playHalfX.z) + Mathf.Abs(playHalfY.z) + Mathf.Abs(playHalfZ.z) + m);
        return GeometryUtility.TestPlanesAABB(playPlanes, new Bounds(center, extents * 2f));
    }

    /// <summary>
    /// Settled as far as a shot can see (技术美术 2026-12-11, Red's three-platform rule of 2026-10-30: a stepped build is an
    /// optimisation and must not change what the player sees). On a handheld that steps its play (H6), a chunk of the build
    /// radius still missing or in flight counts only when it is needed now (PlayNeededNow: under the player, next to it, or in
    /// sight), and a queued or running furnishing only in a chunk needed now; the prefetch row never counts. Everywhere else it
    /// is Settled exactly. BeginUnlock's in-place choice reads it (the shot's own view lies in chunks needed now), and so may
    /// any shot that follows the unlock's rule.
    /// </summary>
    public bool SettledForShots
    {
        get
        {
            if (!playStepping) return Settled;
            if (!begun || player == null) return false;
            if (currentJob != null && PlayNeededNow(currentRoom.data.coord)) return false;
            foreach (var job in dressQueue)
                if (PlayNeededNow(job.data.coord)) return false;
            var center = ChunkOf(StreamCenter);
            for (var dy = -buildRadius; dy <= buildRadius; dy++)
            for (var dx = -buildRadius; dx <= buildRadius; dx++)
            {
                var c = new GridCoord(center.x + dx, center.y + dy);
                if (!BuiltOrFailed(c) && PlayNeededNow(c)) return false;
            }
            return true;
        }
    }

    // Needed now: under the player or next to it (PlayNearRings), or in sight.
    bool PlayNeededNow(GridCoord c) =>
        Mathf.Max(Mathf.Abs(c.x - playPlayerChunk.x), Mathf.Abs(c.y - playPlayerChunk.y)) <= PlayNearRings || PlayInSight(c);

    // Kept while stepping: the build radius round the centre, and the prefetch row ahead while one is set.
    bool InPlayKeep(GridCoord c) => InPlayRadius(c) || InPrefetchRow(c);

    // Within the build radius round this frame's centre (what the desktop builds round it), or round another centre.
    bool InPlayRadius(GridCoord c) => InRadiusOf(c, playCenter);

    bool InRadiusOf(GridCoord c, GridCoord center) => Mathf.Abs(c.x - center.x) <= buildRadius && Mathf.Abs(c.y - center.y) <= buildRadius;

    // The prefetch row: one ring past the radius, ahead, as wide as the radius's square.
    bool InPrefetchRow(GridCoord c)
    {
        int dx = c.x - playCenter.x, dy = c.y - playCenter.y, r = buildRadius + 1;
        if (playAhead.x != 0) return dx == playAhead.x * r && Mathf.Abs(dy) <= buildRadius;
        if (playAhead.y != 0) return dy == playAhead.y * r && Mathf.Abs(dx) <= buildRadius;
        return false;
    }

    // Stream's loop while stepping, for a missing chunk at this ring: -1 it waits (it is the chunk in flight, another one is, or it lies
    // past the radius outside the prefetch row or while the row is not built); 0 it is built at once (needed now; a chunk in flight
    // part way through its build goes first: every build shares the build state); 1 it becomes the chunk in flight (Stream takes its
    // revisit shift first, when one is due).
    int PlayStepFor(GridCoord coord, int ring)
    {
        if (playInFlight && coord == playCoord) return -1;
        if (ring > buildRadius) return playPrefetchOn && !playInFlight && InPrefetchRow(coord) ? PlayNext(coord) : -1;
        if (PlayNeededNow(coord))
        {
            if (playInFlight && playBuild != null) LetGoPlayChunk("chunk " + coord + " is needed now");
            return 0;
        }
        return playInFlight ? -1 : PlayNext(coord);
    }

    // coord becomes the chunk in flight: its drop record before Stream takes it off (taking the revisit shift first when one is due),
    // and the shifts so far, for PlayBegin.
    int PlayNext(GridCoord coord)
    {
        playNextCoord = coord;
        playNextHadDrop = droppedAt.TryGetValue(coord, out playNextDropAt);
        playNextShifts = ShiftedChunks;
        return 1;
    }

    // Stream: coord becomes the chunk in flight (its steps run in PlayFrameEnd, under what the frame's budget has left). It keeps the
    // drop record Stream took off, unless Stream took its revisit shift (ShiftedChunks moved on): nobody has seen it as it is now.
    void PlayBegin(GridCoord coord)
    {
        ClearPlayChunk();
        playInFlight = true;
        playCoord = coord;
        playHadDrop = playNextHadDrop && playNextCoord == coord && ShiftedChunks == playNextShifts;
        playDropAt = playHadDrop ? playNextDropAt : 0f;
        playChunk = new BuiltChunk();
        playBuild = BuildSteps(coord, playChunk, true);
    }

    // Stream built coord at once while stepping (needed now): X's chunk has its EXIT dress pieces finished now, and the time counts
    // against the frame's budget.
    void PlayBuiltAtOnce(GridCoord coord)
    {
        PlayChunksAtOnce++;
        if (IsExitChunk(coord)) FrontRoomsStairWork.FinishAttachedNow();
        playSpent += (float)stepWatch.Elapsed.TotalMilliseconds;
    }

    // Stream while stepping, in place of dropping every chunk out of range: one goes a frame, the farthest from the centre out of the
    // kept set, never the player's chunk or the one in flight, and none once the chunk in flight went this frame; a prefetched chunk
    // nobody has seen keeps the drop record it had before (PlayUnseenGone). Failed chunks out of the kept set are forgotten (tried
    // again on their way back in), as Stream forgets them past the radius.
    void PlayDrop()
    {
        if (!playDropped)
        {
            var found = false;
            var far = default(GridCoord);
            var farD = 0;
            foreach (var coord in built.Keys)
            {
                if (InPlayKeep(coord) || coord == playPlayerChunk || (playInFlight && coord == playCoord)) continue;
                int dx = coord.x - playCenter.x, dy = coord.y - playCenter.y;
                var d = dx * dx + dy * dy;
                if (found && (d < farD || (d == farD && (coord.x > far.x || (coord.x == far.x && coord.y > far.y))))) continue;
                far = coord;
                farD = d;
                found = true;
            }
            if (found)
            {
                stepWatch.Restart();
                Drop(far);
                PlayUnseenGone(far);
                PlayDrops++;
                playDropped = true;
                playSpent += (float)stepWatch.Elapsed.TotalMilliseconds;
                NoteWork("drop " + far);
            }
        }
        if (failedChunks.Count == 0) return;
        playScratch.Clear();
        foreach (var c in failedChunks)
            if (!InPlayKeep(c)) playScratch.Add(c);
        foreach (var c in playScratch) failedChunks.Remove(c);
    }

    // The chunk in flight's share of this frame: steps while the budget lasts (one at least when PlayStepFloorMs or more is left), its
    // collision job's frame end closing the share; the time counted against the budget and noted.
    void StepPlayChunk()
    {
        if (!playInFlight) return;
        var left = PlayBudgetLeft;
        if (left < PlayStepFloorMs) return;
        var coord = playCoord;
        stepWatch.Restart();
        var state = 1;
        var steps = 0;
        while (state == 1 && (steps == 0 || stepWatch.Elapsed.TotalMilliseconds < left))
        {
            state = PlayChunkStep();
            steps++;
        }
        var ms = stepWatch.Elapsed.TotalMilliseconds;
        playSpent += (float)ms;
        if (state < 0) return;
        playFrames++;
        playMs += ms;
        if (state != 0)
        {
            NoteWork("chunk " + coord + " steps");
            return;
        }
        PlayChunksStepped++;
        NoteWork("chunk " + coord + " stepped to its end (" + playFrames + " frames, " + playMs.ToString("0.0") + " ms in all), its last steps");
        ClearPlayChunk();
    }

    // One step of the chunk in flight: 1 a step ran and more remain; 2 the same, and this frame's share ends (its collision is cooked
    // on a worker); 0 it is done (registered and announced; the caller lets the state go); -1 it ended otherwise (its build threw: undone
    // and left out until it leaves range, as Build leaves a chunk that throws; or an announcement's handler let it go).
    int PlayChunkStep()
    {
        if (playBuild != null)
        {
            playStarted = true;
            bool more;
            try { more = playBuild.MoveNext(); }
            catch (Exception e)
            {
                var coord = playCoord;
                var chunk = playChunk;
                EndPlayBuild();
                ClearPlayChunk();
                FailBuild(coord, chunk, e);
                return -1;
            }
            HidePlayLights();
            if (more)
            {
                if (playBuild.Current != EndFrame) return 1;
                JobHandle.ScheduleBatchedJobs();
                return 2;
            }
            // Registered (BuildSteps' last step): its lamps as BuildSteps leaves them, for TickFixtures to take up this frame; then its
            // announcements, a step each. Registered past the radius (the prefetch row): nobody has seen it until it lies within the
            // radius (PlayUnseenTrack).
            ShowPlayLights();
            playBuild = null;
            if (!InPlayRadius(playCoord)) playUnseen[playCoord] = playHadDrop ? playDropAt : float.NaN;
            playAnnounce = AnnounceSteps(playCoord, playChunk);
            return 1;
        }
        if (playAnnounce == null) return 0;
        var more2 = false;
        try { more2 = playAnnounce.MoveNext(); }
        catch (Exception e) { Debug.LogException(e); }
        if (!playInFlight) return -1;
        if (more2) return 1;
        playAnnounce = null;
        return 0;
    }

    // The lamps the chunk in flight has made so far stay dark until it is registered: TickFixtures walks the built chunks only, and a
    // Light as BuildFixture makes it shines (up to 64 of them, past the light radius, in the frame's light count).
    void HidePlayLights()
    {
        var fixtures = playChunk.fixtures;
        for (var i = playFixturesSeen; i < fixtures.Count; i++)
        {
            var light = fixtures[i].light;
            if (light == null) continue;
            playLights.Add(light);
            playLightsWere.Add(light.enabled);
            light.enabled = false;
        }
        playFixturesSeen = fixtures.Count;
    }

    void ShowPlayLights()
    {
        for (var i = 0; i < playLights.Count; i++)
            if (playLights[i] != null) playLights[i].enabled = playLightsWere[i];
        playLights.Clear();
        playLightsWere.Clear();
        playFixturesSeen = 0;
    }

    // The chunk in flight is needed now: the rest of it at once, without a budget (its collision job completed first); X's chunk has its
    // EXIT dress pieces finished now too. The time counts against the frame's budget.
    void FinishPlayChunkNow(string why)
    {
        var coord = playCoord;
        stepWatch.Restart();
        var state = 1;
        var guard = 0;
        while (state > 0 && guard++ < 1000000)
        {
            if (stepBaking) stepBake.Complete();
            state = PlayChunkStep();
        }
        if (state == 0)
        {
            PlayChunksFinishedNow++;
            ClearPlayChunk();
            if (IsExitChunk(coord)) FrontRoomsStairWork.FinishAttachedNow();
        }
        playSpent += (float)stepWatch.Elapsed.TotalMilliseconds;
        NoteWork("chunk " + coord + (state == 0 ? " finished at once (" : " ended (") + why + ")");
    }

    // The chunk in flight ends part way (out of the kept set, a chunk needed now, a rebuild, a floor change, Begin, a rebase, the start
    // area's return, the map's release, the stepped streaming off): its collision job completed, everything it made undone (Unregister:
    // no lamp, door, window, key or collider of it stays registered, its meshes freed, its root destroyed) and, once registered,
    // forgotten as Drop forgets a chunk: its announcements still to come never go out. Nobody saw it part way, so it gets no new drop
    // record: the one Stream took off at its start goes back (the player last saw it then), none for a first build or once its revisit
    // shift was taken (a shift taken stays taken). RebuildChunk's own chunk (rebuiltNow) is built again at once instead: no record, as
    // Stream's build leaves none. It is the frame's one teardown, its time counted against the frame's budget.
    void LetGoPlayChunk(string why, bool rebuiltNow = false)
    {
        if (!playInFlight) return;
        var coord = playCoord;
        var hadDrop = playHadDrop;
        var dropAt = playDropAt;
        // Begun this frame and not stepped yet: nothing made, nothing to undo (Stream begins it again when its turn comes).
        if (!playStarted)
        {
            ClearPlayChunk();
            PlayLetGoRecord(coord, hadDrop, dropAt, rebuiltNow);
            return;
        }
        // Timed apart from stepWatch, which Stream and StepPlayChunk restart round this.
        var from = System.Diagnostics.Stopwatch.GetTimestamp();
        var chunk = playChunk;
        var registered = playBuild == null;
        EndPlayBuild();
        ClearPlayChunk();
        Unregister(chunk);
        if (registered && built.TryGetValue(coord, out var standing) && standing == chunk)
        {
            built.Remove(coord);
            TouchPassageRevision();
            UpdateStationVisibility();
            if (Cache != null && Cache.Run != null) DropRunRooms(coord);
        }
        PlayLetGoRecord(coord, hadDrop, dropAt, rebuiltNow);
        var ms = (System.Diagnostics.Stopwatch.GetTimestamp() - from) * 1000d / System.Diagnostics.Stopwatch.Frequency;
        if (playStepping) playSpent += (float)ms;
        PlayChunksLetGo++;
        playDropped = true;
        if (frameWork.Length > 0) frameWork.Append(", ");
        frameWork.Append("chunk ").Append(coord.ToString()).Append(" let go (").Append(why).Append(") ").Append(ms.ToString("0.0")).Append(" ms");
    }

    // A let-go's drop record: put back (PlayRecordBack); for RebuildChunk's own chunk none, and past the radius it stays one nobody
    // has seen (with the record it had before its build).
    void PlayLetGoRecord(GridCoord coord, bool hadDrop, float dropAt, bool rebuiltNow)
    {
        playUnseen.Remove(coord);
        if (!rebuiltNow) PlayRecordBack(coord, hadDrop, dropAt);
        else if (!InPlayRadius(coord)) playUnseen[coord] = hadDrop ? dropAt : float.NaN;
    }

    // A chunk that went before anyone saw it as built (a let-go part way; a prefetched chunk dropped before it lay within the radius):
    // the drop record it had before its build goes back (the player last saw it then: its revisit shift and the re-plan's gone test
    // read it as on the desktop); none when it had none, as TrimToWindow forgets a drop nobody saw, and a retired band's hold on it
    // ends as for a chunk gone (RetiredBandsShifted: it is not built, so no lamp turns in view).
    void PlayRecordBack(GridCoord coord, bool had, float at)
    {
        if (had)
        {
            droppedAt[coord] = at;
            return;
        }
        droppedAt.Remove(coord);
        RetiredBandsShifted(coord);
    }

    // A prefetched chunk nobody has seen went (PlayDrop, or the desktop path's drop once the stepped streaming went off): its drop
    // record goes back to the one it had before its build.
    void PlayUnseenGone(GridCoord coord)
    {
        if (!playUnseen.TryGetValue(coord, out var was)) return;
        playUnseen.Remove(coord);
        PlayRecordBack(coord, !float.IsNaN(was), was);
    }

    // Every frame before Stream: a prefetched chunk nobody has seen is one no longer once it lies within the radius round the centre (a
    // built chunk like any other from then on: its drop is recorded); one a drop took by another way than PlayDrop (the desktop path's,
    // the frame the stepped streaming went off) has its record put back; one gone with no drop recorded (a rebuild that threw) is
    // forgotten.
    void PlayUnseenTrack()
    {
        if (playUnseen.Count == 0 || player == null) return;
        var center = ChunkOf(StreamCenter);
        playScratch.Clear();
        foreach (var c in playUnseen.Keys)
            if (!built.ContainsKey(c) || InRadiusOf(c, center)) playScratch.Add(c);
        foreach (var c in playScratch)
        {
            if (!built.ContainsKey(c) && droppedAt.ContainsKey(c)) PlayUnseenGone(c);
            else playUnseen.Remove(c);
        }
    }

    // RetireFloorBands (FrontRoomsMapWorld.Replan.cs): the chunk in flight, not built yet, is held as a chunk dropped with the record it
    // had before its build would be (the player left it less than shiftAfterSeconds ago: its lamps and piles as the player saw them on
    // a quick return), not otherwise (nobody has seen it as it is).
    void PlayStepsBandHolds(HashSet<GridCoord> held)
    {
        if (playInFlight && playHadDrop && Time.time - playDropAt < shiftAfterSeconds) held.Add(playCoord);
    }

    // A build left part way: its collision job completed (its mesh may go now), the transition kits' chunk state dropped.
    void EndPlayBuild()
    {
        if (playBuild == null) return;
        if (stepBaking)
        {
            stepBake.Complete();
            stepBaking = false;
        }
        transition = null;
    }

    void ClearPlayChunk()
    {
        playInFlight = false;
        playStarted = false;
        playChunk = null;
        playBuild = null;
        playAnnounce = null;
        playHadDrop = false;
        playDropAt = 0f;
        playLights.Clear();
        playLightsWere.Clear();
        playFixturesSeen = 0;
        playFrames = 0;
        playMs = 0d;
    }

    // Any stepping frame the EXIT leaf is in view while the stair queue still holds pieces that hang on a renderer: all of them now.
    void PlayExitInView()
    {
        if (!hasExitArea || !playSight || FrontRoomsStairWork.AttachedPending == 0) return;
        if (!built.TryGetValue(MapGrid.ChunkOf(exitCell), out var x) || x.exitDoor == null) return;
        var leaf = new Bounds(x.exitDoor.position + Vector3.up * (DoorHeight * .5f), new Vector3(2.5f, DoorHeight + .5f, 2.5f));
        leaf.Expand(PlaySightMarginMetres * 2f);
        if (!GeometryUtility.TestPlanesAABB(playPlanes, leaf)) return;
        stepWatch.Restart();
        FrontRoomsStairWork.FinishAttachedNow();
        playSpent += (float)stepWatch.Elapsed.TotalMilliseconds;
        NoteWork("EXIT dressed whole (its leaf in view)");
    }

    // RebuildChunk, first: a chunk in flight part way through its build goes (every build shares the build state); one waiting only
    // for its announcements goes when it is the chunk rebuilt (the rebuild announces it anew, and builds it at once: rebuiltNow).
    void PlayStepsBeforeRebuild(GridCoord coord)
    {
        if (playInFlight && (playBuild != null || coord == playCoord)) LetGoPlayChunk("chunk " + coord + " rebuilt", coord == playCoord);
    }

    // RebuildChunk, last: rebuilt now, so while a handheld steps X's chunk has its EXIT dress pieces (queued) finished now too.
    void PlayStepsAfterRebuild(GridCoord coord)
    {
        if (PlayStepsLive && IsExitChunk(coord)) FrontRoomsStairWork.FinishAttachedNow();
    }

    // NextFloor, first: the chunk in flight goes; a floor that stepped has the stair queue's pieces that hang on a renderer finished now
    // (the old EXIT's: its stairwell is the next floor's start), before the next floor's first frame; the walk starts again, and the
    // prefetched chunks nobody has seen go with the floor (NextFloor forgets every drop).
    void PlayStepsFloorEnds()
    {
        LetGoPlayChunk("the floor changes");
        playUnseen.Clear();
        if (playFloorStepped) FrontRoomsStairWork.FinishAttachedNow();
        playFloorStepped = false;
        playArmed = false;
        playHavePos = false;
        playPrefetchOn = false;
        playAhead = default(GridCoord);
    }

    // Begin, first: the chunk in flight goes, and nothing steps (nor does the stair queue defer for this map) until the next Update
    // finds the stepped streaming wanted, so Begin's build-all builds whole with the EXIT dressed inline as before.
    void PlayStepsBegin()
    {
        LetGoPlayChunk("Begin");
        playArmed = false;
    }

    // ChunkGone (FrontRoomsMapWorld.Replan.cs): the chunk is the one in flight.
    bool PlayChunkInFlight(GridCoord chunk) => playInFlight && chunk == playCoord;

    /// <summary>H6, tools and tests: the chunk in flight (a handheld's stepped build part way: its build, or its announcements once
    /// registered), with its root (null before its first step); false when none.</summary>
    public bool PlayChunkInFlightForTools(out GridCoord chunk, out GameObject root)
    {
        chunk = playCoord;
        root = playInFlight && playChunk != null ? playChunk.root : null;
        return playInFlight;
    }

    /// <summary>
    /// Tools and tests in edit mode, where Update does not run: one frame of the map's streaming round its player as UpdateBody runs it.
    /// On a handheld (PlayStepsPlatform: in the Editor a harness's FrontRoomsHandheld.Force) H6's stepped streaming round Stream,
    /// elsewhere today's Stream (chunksPerFrame) exactly; then the station's props or a room's furnishing step. <paramref name="dt"/>
    /// is the frame's seconds (the walk the prefetch reads); the budget's frame is this call's own, and the stair queue never defers
    /// outside Play. Returns the frame's work, as WorkInFrame gives it.
    /// </summary>
    public string StreamFrameForTools(float dt)
    {
        if (!begun || player == null || Prebuilding) return "";
        frameWork.Clear();
        workWatch.Restart();
        PlayFrameBegin(dt, true);
        Stream(ChunkOf(StreamCenter), chunksPerFrame);
        PlayFrameEnd();
        if (StreamFocus == null || workWatch.Elapsed.TotalMilliseconds < FocusFrameBudgetMs)
            if (!StepStation()) DressNext();
        return frameWork.ToString();
    }
}
