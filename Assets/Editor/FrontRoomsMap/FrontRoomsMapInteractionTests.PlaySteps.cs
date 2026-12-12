using System;
using System.Collections.Generic;
using System.Reflection;
using FrontRooms.Map;
using UnityEngine;

// ---------- H6, stepped chunk builds in play on handhelds (50_handheld.md section 3 row H6; FrontRoomsMapWorld.PlaySteps.cs) ----------
// PlayStepRows walks the streaming centre (the map's player) east across three chunk lines at walk (3.2 m/s) and run (5.5 m/s)
// speed, 30 frames a second, a phone-shaped camera at the eye looking along the walk, through StreamFrameForTools (UpdateBody's
// streaming, run in edit mode), then stands still until the map settles:
// - a forced handheld (FrontRoomsHandheld.Force, restored after): Begin's build-all still builds the window whole; then chunks are
//   built in steps (one in flight) and the prefetch row ahead is built; a chunk under the player is never missing; at most one chunk
//   goes a frame; no chunk is ever left half built (the map root's chunk roots are the built chunks plus at most the one in flight;
//   the lamps of a chunk still building are dark, those of a chunk registered as BuildSteps leaves them); standing still after the
//   walk every chunk within the radius gets built (no permanent hole), nothing stays in flight and nothing has failed; a chunk built
//   in steps is the chunk RebuildChunk builds at once (its shell renderers, its collision, its lamps, its colliders).
// - drop records (forced): a chunk the player saw and left, let go part way on the way back, keeps the drop record it had (not
//   gone); the prefetch row's chunks, never within the radius, leave no drop record when the walk turns and they go (gone).
// - the desktop path (not forced): StreamFrameForTools is today's Stream (chunksPerFrame) frame by frame: the same chunks as Stream
//   itself builds on a twin world (reflection), nothing ever in flight, nothing kept past the radius, a whole row dropped at a crossing.
// Editor script: ASCII only, no tuples.
public static partial class FrontRoomsMapInteractionTests
{
    // The frame (s), the walk (chunk lengths, from the middle of chunk (0, 0): three chunk lines) and the most frames standing still
    // after it before the map must have settled.
    const float PlayStepDt = 1f / 30f;
    const float PlayStepWalkChunks = 2.6f;
    const int PlayStepSettleFrames = 6000;

    static void PlayStepRows(List<GameObject> roots)
    {
        var wasForced = FrontRoomsHandheld.Forced;
        var wasProfile = FrontRoomsHandheld.ForcedProfile;
        GameObject camGo = null;
        try
        {
            camGo = new GameObject("MAP INTERACTION TEST / play steps camera") { hideFlags = HideFlags.DontSave };
            var cam = camGo.AddComponent<Camera>();
            cam.enabled = false;
            cam.fieldOfView = 76f;
            cam.nearClipPlane = .06f;
            var points = FrontRoomsHandheld.IPhonePro.Points;
            cam.aspect = points.x / points.y;
            FrontRoomsHandheld.Force(FrontRoomsHandheld.IPhonePro);
            PlayStepWalk(roots, cam, 3.2f, "walk", -261f);
            PlayStepWalk(roots, cam, 5.5f, "run", -263f);
            PlayStepLetGoRecord(roots, cam);
            PlayStepTurnRecord(roots, cam);
            FrontRoomsHandheld.ClearForce();
            PlayStepDesktop(roots);
        }
        catch (Exception e)
        {
            Check(false, "play steps: exception " + e.GetType().Name + " " + e.Message + "\n" + e.StackTrace);
        }
        finally
        {
            if (wasForced) FrontRoomsHandheld.Force(wasProfile);
            else FrontRoomsHandheld.ClearForce();
            if (camGo != null) UnityEngine.Object.DestroyImmediate(camGo);
        }
    }

    // The forced handheld's walk at one speed.
    static void PlayStepWalk(List<GameObject> roots, Camera cam, float speed, string label, float period)
    {
        var tag = "play steps (" + label + ", " + speed.ToString("0.0") + " m/s): ";
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), period, "MAP INTERACTION TEST / play steps " + label);
        world.BuildForCapture();
        var eye = world.Player;
        GridCoord flight;
        GameObject flightRoot;
        var flyingAtStart = world.PlayChunkInFlightForTools(out flight, out flightRoot);
        Check(FrontRoomsMapWorld.PlayStepsPlatform && world.BuiltChunkCount == 25 && !flyingAtStart && world.PlayChunksStepped == 0,
            tag + "the forced handheld switches the stepped streaming on, and Begin's build-all still builds the window whole ("
            + world.BuiltChunkCount + " chunks, in flight " + flyingAtStart + ")");
        world.SightCamera = cam;
        cam.farClipPlane = world.SightDistance;
        var r = world.BuildRadius;
        var start = eye.position;
        var walkFrames = Mathf.CeilToInt(PlayStepWalkChunks * MapGrid.ChunkSize / (speed * PlayStepDt));
        var list = new List<GridCoord>();
        var before = new HashSet<GridCoord>();
        var now = new HashSet<GridCoord>();
        var stepped = new List<GridCoord>();
        var missingFor = new Dictionary<GridCoord, int>();
        int maxDrops = 0, underMissing = 0, rootsBad = 0, litBuilding = 0, darkBuilt = 0, lampsChecked = 0, prefetchFrames = 0, longestHole = 0;
        int aheadBad = 0, settledAfter = -1, shotsOnly = 0, shotsBad = 0;
        var lastFlying = false;
        var lastFlight = default(GridCoord);
        var steppedBefore = 0;
        var rootsExample = "";
        for (var f = 0; f < walkFrames + PlayStepSettleFrames; f++)
        {
            var walking = f < walkFrames;
            if (walking) eye.position = start + Vector3.right * (speed * PlayStepDt * (f + 1));
            cam.transform.SetPositionAndRotation(eye.position + Vector3.up * ModuleUnits.PlayerEye, Quaternion.LookRotation(Vector3.right));
            world.BuiltChunks(list);
            before.Clear();
            foreach (var c in list) before.Add(c);
            world.StreamFrameForTools(PlayStepDt);
            world.BuiltChunks(list);
            now.Clear();
            foreach (var c in list) now.Add(c);
            var drops = 0;
            foreach (var c in before)
                if (!now.Contains(c)) drops++;
            maxDrops = Mathf.Max(maxDrops, drops);
            var centre = MapGrid.ChunkOf(world.CellOf(eye.position));
            if (!now.Contains(centre)) underMissing++;
            // SettledForShots (tech art 12-11, parity): never settled for a shot while a chunk under or next to the player is missing; counted
            // when the stepped work alone keeps the map from Settled.
            if (world.SettledForShots)
            {
                if (!world.Settled) shotsOnly++;
                for (var dy = -1; dy <= 1; dy++)
                for (var dx = -1; dx <= 1; dx++)
                    if (!now.Contains(new GridCoord(centre.x + dx, centre.y + dy))) shotsBad++;
            }
            var flying = world.PlayChunkInFlightForTools(out flight, out flightRoot);
            // No chunk half built: every chunk root under the map is a built chunk's, or the one in flight's.
            var chunkRoots = 0;
            foreach (Transform t in world.transform)
                if (t.name.StartsWith("Chunk (", StringComparison.Ordinal)) chunkRoots++;
            var expected = world.BuiltChunkCount + (flying && flightRoot != null && !now.Contains(flight) ? 1 : 0);
            if (chunkRoots != expected)
            {
                rootsBad++;
                if (rootsExample.Length == 0) rootsExample = " (frame " + f + ": " + chunkRoots + " roots, " + expected + " expected)";
            }
            // The lamps of the chunk in flight: dark while it builds, as BuildSteps leaves them once registered.
            if (flying && flightRoot != null)
            {
                int lit;
                var lamps = PlayFixtureLights(flightRoot, out lit);
                lampsChecked += lamps;
                if (now.Contains(flight)) darkBuilt += lamps - lit;
                else litBuilding += lit;
            }
            // A chunk whose steps ended this frame (built in steps or finished at once, not let go) has its lamps as BuildSteps left them.
            if (lastFlying && (!flying || flight != lastFlight) && now.Contains(lastFlight))
            {
                int lit;
                var lamps = PlayFixtureLights(world.ChunkRoot(lastFlight), out lit);
                lampsChecked += lamps;
                darkBuilt += lamps - lit;
                if (world.PlayChunksStepped > steppedBefore) stepped.Add(lastFlight);
            }
            steppedBefore = world.PlayChunksStepped;
            lastFlying = flying;
            lastFlight = flight;
            // The prefetch row: a chunk one ring past the radius ahead (east) is built.
            foreach (var c in now)
                if (c.x == centre.x + r + 1 && Mathf.Abs(c.y - centre.y) <= r) { prefetchFrames++; break; }
            if (walking && f > 30 && world.PlayPrefetchStep != new GridCoord(1, 0)) aheadBad++;
            // Holes: how many frames in a row a chunk within the radius has been missing.
            var missing = 0;
            for (var dy = -r; dy <= r; dy++)
            for (var dx = -r; dx <= r; dx++)
            {
                var c = new GridCoord(centre.x + dx, centre.y + dy);
                if (now.Contains(c)) { missingFor.Remove(c); continue; }
                missing++;
                int n;
                missingFor.TryGetValue(c, out n);
                missingFor[c] = n + 1;
                longestHole = Mathf.Max(longestHole, n + 1);
            }
            if (!walking && missing == 0 && !flying)
            {
                settledAfter = f - walkFrames + 1;
                break;
            }
        }
        var endCentre = MapGrid.ChunkOf(world.CellOf(eye.position));
        var inWindow = 0;
        for (var dy = -r; dy <= r; dy++)
        for (var dx = -r; dx <= r; dx++)
            if (world.ChunkBuilt(new GridCoord(endCentre.x + dx, endCentre.y + dy))) inWindow++;
        var flyingAtEnd = world.PlayChunkInFlightForTools(out flight, out flightRoot);
        var endRoots = 0;
        foreach (Transform t in world.transform)
            if (t.name.StartsWith("Chunk (", StringComparison.Ordinal)) endRoots++;
        var counts = " (" + world.PlayChunksStepped + " built in steps, " + world.PlayChunksAtOnce + " at once, " + world.PlayChunksFinishedNow
            + " finished at once, " + world.PlayChunksLetGo + " let go, " + world.PlayDrops + " dropped one a frame; " + walkFrames + " walking frames)";
        Check(world.PlayChunksStepped > 0 && prefetchFrames > 0 && aheadBad == 0,
            tag + "chunks are built in steps and the prefetch row ahead is built while walking (" + prefetchFrames + " frames with a prefetched chunk, "
            + aheadBad + " walking frames with another row)" + counts);
        Check(underMissing == 0, tag + "the chunk under the player is never missing (" + underMissing + " frames without it)");
        Check(shotsBad == 0, tag + "SettledForShots is never true with a chunk under or next to the player missing (" + shotsBad
            + " misses; " + shotsOnly + " frames settled for a shot while the stepped work kept Settled false)");
        Check(maxDrops <= 1, tag + "at most one chunk goes a frame (most " + maxDrops + ")");
        Check(rootsBad == 0 && endRoots == world.BuiltChunkCount, tag + "no chunk is left half built: the chunk roots are the built chunks plus the one in flight every frame ("
            + rootsBad + " frames off" + rootsExample + "; " + endRoots + " roots for " + world.BuiltChunkCount + " chunks at the end)");
        Check(lampsChecked > 0 && litBuilding == 0 && darkBuilt == 0, tag + "a chunk in flight keeps its lamps dark until it is registered, then as built ("
            + lampsChecked + " lamps checked, " + litBuilding + " lit while building, " + darkBuilt + " dark once registered)");
        Check(settledAfter >= 0 && inWindow == (2 * r + 1) * (2 * r + 1) && !flyingAtEnd && world.FailedChunkCount == 0,
            tag + "standing still, every chunk within the radius gets built, nothing in flight, nothing failed (settled after " + settledAfter
            + " frames, " + inWindow + " of " + (2 * r + 1) * (2 * r + 1) + " built, the longest hole " + longestHole + " frames)");
        // A chunk built in steps is the chunk RebuildChunk builds at once (the rooms still queued furnished first, as RebuildChunk
        // furnishes its own at once: StreamForTools streams as Begin's build-all does, the window already standing).
        world.StreamForTools(eye.position, 0f);
        var compared = "";
        var same = false;
        foreach (var c in stepped)
        {
            if (!world.ChunkBuilt(c)) continue;
            var steppedShape = PlayChunkShape(world, c);
            world.RebuildChunk(c);
            var atOnceShape = PlayChunkShape(world, c);
            same = steppedShape == atOnceShape && steppedShape.Length > 0;
            compared = "chunk " + c + (same ? "" : ": in steps " + steppedShape + " / at once " + atOnceShape);
            break;
        }
        Check(compared.Length > 0 && same, tag + "a chunk built in steps is the chunk RebuildChunk builds at once (its shell renderers, collision, lamps and colliders; "
            + (compared.Length > 0 ? compared : "no chunk built in steps still standing") + ")");
    }

    // A chunk in flight let go keeps the drop record it had: the window's west column, behind a camera looking east, is dropped (seen,
    // then left: each with a drop record) and built again in steps, one at a time; while one of them is in flight the player is taken
    // one chunk east (too fast to count as a walk: no prefetch row), so it lies past the radius and is let go. It is still remembered
    // as left, so not gone within shiftAfterSeconds, as on the desktop (built, then dropped).
    static void PlayStepLetGoRecord(List<GameObject> roots, Camera cam)
    {
        const string tag = "play steps (drop records, let go): ";
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), -269f, "MAP INTERACTION TEST / play steps let go");
        world.BuildForCapture();
        world.SightCamera = cam;
        cam.farClipPlane = world.SightDistance;
        var eye = world.Player;
        var r = world.BuildRadius;
        var centre = MapGrid.ChunkOf(world.CellOf(eye.position));
        var look = Quaternion.LookRotation(Vector3.right);
        var west = new List<GridCoord>();
        for (var dy = -r; dy <= r; dy++) west.Add(new GridCoord(centre.x - r, centre.y + dy));
        foreach (var c in west) world.DropChunkForTools(c);
        var flight = default(GridCoord);
        var flying = false;
        var frames = 0;
        while (frames < 600)
        {
            cam.transform.SetPositionAndRotation(eye.position + Vector3.up * ModuleUnits.PlayerEye, look);
            world.StreamFrameForTools(PlayStepDt);
            frames++;
            flying = world.PlayChunkInFlightForTools(out flight, out _) && west.Contains(flight);
            if (flying) break;
            // Every one of them built again within single frames: nothing left to let go.
            var all = true;
            foreach (var c in west) all &= world.ChunkBuilt(c);
            if (all) break;
        }
        var letGo = world.PlayChunksLetGo;
        eye.position += Vector3.right * MapGrid.ChunkSize;
        cam.transform.SetPositionAndRotation(eye.position + Vector3.up * ModuleUnits.PlayerEye, look);
        world.StreamFrameForTools(PlayStepDt);
        var ago = 0f;
        var remembered = flying && world.ChunkDropped(flight, out ago);
        var gone = flying && world.ChunkGone(flight);
        Check(flying && world.PlayChunksLetGo == letGo + 1 && !world.ChunkBuilt(flight) && remembered && gone == (ago >= world.ShiftAfterSeconds),
            tag + "a chunk seen and left, let go part way on its way back, keeps the drop record it had ("
            + (flying ? "chunk " + flight : "no west chunk in flight after " + frames + " frames") + ": let go " + (world.PlayChunksLetGo - letGo)
            + ", remembered " + remembered + " (left " + ago.ToString("0.0") + " s ago), gone " + gone + ")");
    }

    // The prefetch row's chunks nobody has seen leave no drop record when they go: a run east inside the start chunk has the prefetch
    // row one ring past the radius built in steps; the run turns north (the row turns with it) for a chunk and a half, then stands
    // still: every chunk built past the radius and never within it goes with no drop record (gone), as TrimToWindow forgets the
    // drops nobody saw (the desktop never builds them). The row ahead at the end is the one exception: the map keeps it until the
    // walk turns (FrontRoomsMapWorld.PlaySteps.cs, by design: a pause does not throw away the lead), so its chunks built during the
    // north run may still stand; they are counted apart and never fail the row. (12-11 10:1x combined test: 2 north-row chunks stood
    // after 600 still frames. Whether any of that row is built before the stop depends on the frame budget, wall clock, so the
    // old check passed or failed by machine load.)
    static void PlayStepTurnRecord(List<GameObject> roots, Camera cam)
    {
        const string tag = "play steps (drop records, prefetch row turned): ";
        var world = World(roots, FrontRoomsLevelProfiles.Resolve(), -271f, "MAP INTERACTION TEST / play steps turn");
        world.BuildForCapture();
        world.SightCamera = cam;
        cam.farClipPlane = world.SightDistance;
        var eye = world.Player;
        var r = world.BuildRadius;
        var startChunk = MapGrid.ChunkOf(world.CellOf(eye.position));
        // The walk east starts at the start chunk's west side and goes slowly (over PlayPrefetchSpeed), so the prefetch row east is
        // built before the turn (12-11 combined test: a 46-frame walk from the spawn turned north before any east chunk stood, so
        // no unseen chunk was ever dropped and the row's check had nothing to read). The jump there is no walk (PlayTeleportSpeed).
        var westCell = new GridCoord(MapGrid.ChunkOrigin(startChunk).x, world.CellOf(eye.position).y);
        eye.position = new Vector3(world.CellCenter(westCell).x, eye.position.y, eye.position.z);
        const float speed = 5.5f, eastSpeed = FrontRoomsMapWorld.PlayPrefetchSpeed * 1.6f;
        var step = speed * PlayStepDt;
        var eastStep = eastSpeed * PlayStepDt;
        var northFrames = Mathf.CeilToInt(1.5f * MapGrid.ChunkSize / step);
        const int settleFrames = 30;
        var settle = 0;
        var eastBuilt = 0;
        var list = new List<GridCoord>();
        var before = new HashSet<GridCoord>();
        var now = new HashSet<GridCoord>();
        var unseen = new HashSet<GridCoord>();
        var seen = new HashSet<GridCoord>();
        int east = 0, north = 0, still = 0, prefetched = 0, went = 0, remembered = 0, keptAhead = 0;
        var example = "";
        for (var f = 0; f < 3000; f++)
        {
            // Still a moment after the jump, then east (slowly) while the next step keeps the player 2 m inside the start chunk,
            // then north, then still.
            var dir = Vector3.zero;
            var stride = step;
            if (settle < settleFrames) settle++;
            else if (north == 0 && MapGrid.ChunkOf(world.CellOf(eye.position + Vector3.right * (eastStep + 2f))) == startChunk)
            {
                dir = Vector3.right;
                stride = eastStep;
                east++;
            }
            else if (north < northFrames)
            {
                dir = Vector3.forward;
                north++;
            }
            else still++;
            eye.position += dir * stride;
            cam.transform.SetPositionAndRotation(eye.position + Vector3.up * ModuleUnits.PlayerEye,
                Quaternion.LookRotation(dir == Vector3.zero ? Vector3.forward : dir));
            world.BuiltChunks(list);
            before.Clear();
            foreach (var c in list) before.Add(c);
            world.StreamFrameForTools(PlayStepDt);
            world.BuiltChunks(list);
            now.Clear();
            foreach (var c in list) now.Add(c);
            var centre = MapGrid.ChunkOf(world.CellOf(eye.position));
            foreach (var c in now)
            {
                if (Mathf.Abs(c.x - centre.x) <= r && Mathf.Abs(c.y - centre.y) <= r)
                {
                    seen.Add(c);
                    unseen.Remove(c);
                }
                else if (!before.Contains(c) && !seen.Contains(c) && unseen.Add(c))
                {
                    prefetched++;
                    if (north == 0) eastBuilt++;
                }
            }
            foreach (var c in before)
            {
                if (now.Contains(c) || !unseen.Remove(c)) continue;
                went++;
                float ago;
                if (world.ChunkDropped(c, out ago) || !world.ChunkGone(c))
                {
                    remembered++;
                    if (example.Length == 0) example = ", first chunk " + c + " left " + ago.ToString("0.0") + " s ago";
                }
            }
            if ((still > 0 && PlayStepStrays(unseen, centre, world.PlayPrefetchStep, r, out keptAhead) == 0) || still > 600) break;
        }
        var strays = PlayStepStrays(unseen, MapGrid.ChunkOf(world.CellOf(eye.position)), world.PlayPrefetchStep, r, out keptAhead);
        Check(eastBuilt > 0 && prefetched > 0 && went > 0 && remembered == 0 && strays == 0,
            tag + "the prefetch row's chunks, never within the radius, go with no drop record (" + prefetched + " built past the radius, "
            + eastBuilt + " of them east before the turn, " + went
            + " gone, " + remembered + " remembered as left" + example + ", " + strays + " still standing outside the row kept ahead ("
            + keptAhead + " in it, step " + world.PlayPrefetchStep + "); " + east + " frames east, " + north + " north, " + still + " still)");
    }

    // The unseen chunks still standing outside the prefetch row the map keeps ahead (one ring past the radius along the step, as wide
    // as the radius's square: FrontRoomsMapWorld.InPrefetchRow round the streaming centre, here the player's chunk); kept: those in it.
    static int PlayStepStrays(HashSet<GridCoord> unseen, GridCoord centre, GridCoord ahead, int r, out int kept)
    {
        kept = 0;
        var strays = 0;
        var rr = r + 1;
        foreach (var c in unseen)
        {
            int dx = c.x - centre.x, dy = c.y - centre.y;
            var inRow = ahead.x != 0 ? dx == ahead.x * rr && Mathf.Abs(dy) <= r
                : ahead.y != 0 && dy == ahead.y * rr && Mathf.Abs(dx) <= r;
            if (inRow) kept++;
            else strays++;
        }
        return strays;
    }

    // The desktop path (not forced): StreamFrameForTools against Stream itself on a twin world, frame by frame.
    static void PlayStepDesktop(List<GameObject> roots)
    {
        const string tag = "play steps (desktop, not forced): ";
        var a = World(roots, FrontRoomsLevelProfiles.Resolve(), -265f, "MAP INTERACTION TEST / play steps desktop");
        var b = World(roots, FrontRoomsLevelProfiles.Resolve(), -267f, "MAP INTERACTION TEST / play steps desktop twin");
        a.BuildForCapture();
        b.BuildForCapture();
        var flags = BindingFlags.NonPublic | BindingFlags.Instance;
        var stream = typeof(FrontRoomsMapWorld).GetMethod("Stream", flags);
        var perFrameField = typeof(FrontRoomsMapWorld).GetField("chunksPerFrame", flags);
        if (stream == null || perFrameField == null)
        {
            Check(false, tag + "Stream or chunksPerFrame not found by reflection");
            return;
        }
        var perFrame = (int)perFrameField.GetValue(b);
        var eyeA = a.Player;
        var eyeB = b.Player;
        var startA = eyeA.position;
        var startB = eyeB.position;
        var r = a.BuildRadius;
        const float speed = 5.5f;
        var walkFrames = Mathf.CeilToInt(PlayStepWalkChunks * MapGrid.ChunkSize / (speed * PlayStepDt));
        var la = new List<GridCoord>();
        var lb = new List<GridCoord>();
        var before = new HashSet<GridCoord>();
        int differ = 0, flyingFrames = 0, beyond = 0, maxDrops = 0, shotsDiffer = 0;
        var firstDiffer = "";
        for (var f = 0; f < walkFrames + 40; f++)
        {
            var step = Vector3.right * (speed * PlayStepDt * Mathf.Min(f + 1, walkFrames));
            eyeA.position = startA + step;
            eyeB.position = startB + step;
            a.BuiltChunks(la);
            before.Clear();
            foreach (var c in la) before.Add(c);
            a.StreamFrameForTools(PlayStepDt);
            stream.Invoke(b, new object[] { MapGrid.ChunkOf(b.CellOf(eyeB.position)), perFrame });
            a.BuiltChunks(la);
            b.BuiltChunks(lb);
            la.Sort(PlayStepOrder);
            lb.Sort(PlayStepOrder);
            var equal = la.Count == lb.Count;
            for (var i = 0; equal && i < la.Count; i++) equal = la[i] == lb[i];
            if (!equal)
            {
                differ++;
                if (firstDiffer.Length == 0) firstDiffer = " (first at frame " + f + ": " + la.Count + " against " + lb.Count + " chunks)";
            }
            GridCoord flight;
            GameObject flightRoot;
            if (a.PlayChunkInFlightForTools(out flight, out flightRoot)) flyingFrames++;
            if (a.SettledForShots != a.Settled) shotsDiffer++;
            var centre = MapGrid.ChunkOf(a.CellOf(eyeA.position));
            var drops = 0;
            foreach (var c in la)
                if (Mathf.Abs(c.x - centre.x) > r || Mathf.Abs(c.y - centre.y) > r) beyond++;
            foreach (var c in before)
                if (!la.Contains(c)) drops++;
            maxDrops = Mathf.Max(maxDrops, drops);
        }
        Check(!FrontRoomsMapWorld.PlayStepsPlatform && differ == 0 && flyingFrames == 0 && beyond == 0 && a.PlayChunksStepped == 0 && a.PlayDrops == 0
            && a.PlayChunksAtOnce == 0 && maxDrops >= 2 * r + 1 && shotsDiffer == 0,
            tag + "StreamFrameForTools is today's Stream frame by frame: " + differ + " frames differ from Stream on the twin" + firstDiffer + ", "
            + flyingFrames + " frames with a chunk in flight, " + beyond + " chunks kept past the radius, the most dropped in a frame " + maxDrops
            + " (a whole row at a crossing), " + a.BuiltChunkCount + " chunks at the end; SettledForShots differs from Settled on " + shotsDiffer + " frames");
    }

    static int PlayStepOrder(GridCoord p, GridCoord q) => p.x != q.x ? p.x.CompareTo(q.x) : p.y.CompareTo(q.y);

    // The lamps' Lights under a chunk root (a fixture's "Light" child), and how many are on.
    static int PlayFixtureLights(GameObject root, out int lit)
    {
        lit = 0;
        if (root == null) return 0;
        var n = 0;
        foreach (var l in root.GetComponentsInChildren<Light>(true))
        {
            var parent = l.transform.parent;
            if (parent == null || !parent.name.StartsWith("Fixture ", StringComparison.Ordinal)) continue;
            n++;
            if (l.enabled) lit++;
        }
        return n;
    }

    // A chunk's own make, as text: each shell renderer under its blocks (block, material, vertices), its collision's vertices, its
    // lamps and its colliders.
    static string PlayChunkShape(FrontRoomsMapWorld w, GridCoord c)
    {
        var root = w.ChunkRoot(c);
        if (root == null) return "";
        var parts = new List<string>();
        foreach (Transform child in root.transform)
        {
            if (child.name == "Collision")
            {
                var mc = child.GetComponent<MeshCollider>();
                parts.Add("collision " + (mc != null && mc.sharedMesh != null ? mc.sharedMesh.vertexCount : -1));
                continue;
            }
            if (!child.name.StartsWith("Block ", StringComparison.Ordinal)) continue;
            foreach (Transform renderer in child)
            {
                var mf = renderer.GetComponent<MeshFilter>();
                parts.Add(child.name + " / " + renderer.name + " " + (mf != null && mf.sharedMesh != null ? mf.sharedMesh.vertexCount : -1));
            }
        }
        int lit;
        parts.Add("lamps " + PlayFixtureLights(root, out lit));
        parts.Add("colliders " + root.GetComponentsInChildren<Collider>(true).Length);
        parts.Sort(StringComparer.Ordinal);
        return string.Join(", ", parts.ToArray());
    }
}
