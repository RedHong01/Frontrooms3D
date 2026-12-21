using FMOD.Studio;
using FrontRooms.Map;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// The sound of the black and white round the Relay (游戏视觉's FrontRoomsWarnLook; Red 2026-12-20: 「甲 翻牌」, then 「不只是翻牌而是你当前阶段性做的
    /// 所有声音设计都放进项目里」). Every pixel of the look changes four times: it takes the place's own colours, red, green or blue, black or white,
    /// then it is still. Both sounds go through the same four steps, at the look's own times, so they follow any tuning and run back as it does.
    ///
    /// The walls: what is read is the look's own number at each place (NumberAt against FrontRoomsWarnTuning.reach): where it crosses one of
    /// the four steps a patch of small relays and cards (Relay/TurnPatch) plays right there, on the wall face, the floor or the ceiling of that
    /// square. Near the player four places a square, farther one; farther still the squares feed one dull, roomy loop per direction
    /// (Relay/TurnFar); a resting edge in a doorway ticks now and then (Relay/TurnEdge). Everything is heard by the way one walks to it: a square
    /// round a corner is heard from the opening its way comes in by, at that walking distance, duller for each door (as the Relay's steps are), so
    /// it never says more than the picture and the steps do. Never in the stairwell.
    ///
    /// The screen: as the picture ages from the bottom up (AgeClock), the same flips on the glass (Screen/PictureTurns), low and dull while the
    /// bottom rows turn, high at the top; the old set at rest (Screen/OldSet); the room through its small speaker (the global OldTube: the AMB
    /// and Foley buses lose their lows, then their highs; the Relay, the doors and the screens stay whole); the pane creaking as it bulges
    /// (Screen/PaneCreak, PaneGroan).
    ///
    /// Off on WebGL (the look draws nothing there), without the look, and from a catch until the next run. The director adds this to itself.
    /// The spreading's layout (how many sources, where) is being redone by its own chat (声音设计 · 黑白蔓延的 3D 声音); this is its first form.
    /// </summary>
    public sealed class FrontRoomsWarnSound : MonoBehaviour
    {
        // A turning pixel's strip: from the place's own colour at -W to black and white at +W, metres of the look's number (FrontRoomsWarnSurface.shader
        // widens its strip to 2.4 m while a square turns); the shares of the steps are the tuning's.
        const float W = 2.4f, Jump = 3f;
        // Metres of walking: four places a square within NearDesk (NearHand on a phone or tablet), one place within PatchWithin, the far loops out to InSight (out of sight OutOfSight or OutQuiet).
        // 甲 层层 (Red 2026-12-20 in 声音设计 · 黑白蔓延的 3D 声音: 「甲 层层」): heard as far as it is seen (InSight), out of sight only along the way one walks and
        // only within the Relay steps' own horizon (WarnStage >= 1: OutOfSight, else OutQuiet), so it never says more than the picture and the steps.
        const float NearDesk = 6f, NearHand = 4.5f, PatchWithin = 12f, InSight = 40f, OutOfSight = 30f, OutQuiet = 12f, FarFrom = 3f, EdgeWithin = 9f;
        // Patches a second at most (a patch is half a second), and how many may come at once.
        const float RateDesk = 12f, RateHand = 8f, BurstDesk = 6f, BurstHand = 4f;      // 6 rows at once at most (4 on a phone): more than three of a kind fuse into a group anyway (Murch; Returnal's fewer than 5)
        const int Ring = 13, Side = 32, Slots = Side * Side, Quads = 4, Edges = 3;
        static readonly Vector2[] Quarter = { new Vector2(-.75f, -.75f), new Vector2(.75f, -.75f), new Vector2(-.75f, .75f), new Vector2(.75f, .75f) };
        static readonly int[] DX = { 1, -1, 0, 0 }, DY = { 0, 0, 1, -1 };
        // The ageing screen: a pixel at height h (0 bottom .. 1 top) starts .27 s + climb h in (FrontRoomsWarnLook.Screen.cs, its luminance lag
        // taken at its mean) and takes its four steps at these shares of its life (FrontRoomsWarnScreen.shader).
        static readonly float[] Life = { .015f, .235f, .535f, .80f };
        static readonly string[] StepParam = { SoundIds.Param.Paper, SoundIds.Param.Colour, SoundIds.Param.Contact, SoundIds.Param.Still };

        FrontRoomsSoundDirector director;
        readonly FrontRoomsMapPathField ways = new FrontRoomsMapPathField(45f);
        FrontRoomsMapWorld waysMap;
        GridCoord waysRoot;
        int waysRevision = -1;
        float waysAt = -9f;

        // the squares round the player: one slot per square (toroidal), its number at its middle [0] and at four quarters [1..4] when last read
        readonly GridCoord[] slotCell = new GridCoord[Slots];
        readonly bool[] slotUsed = new bool[Slots];
        readonly float[] lastX = new float[Slots * 5];
        readonly bool[] lastOk = new bool[Slots * 5];
        readonly float[] lastT = new float[Slots];
        readonly float[] X = new float[4];

        // the far loop, one a direction (world quarters round the player)
        readonly EventInstance[] far = new EventInstance[Quads];
        readonly float[] farAmount = new float[Quads], farWeight = new float[Quads], farMuffle = new float[Quads], farQuiet = new float[Quads];
        readonly Vector3[] farAt = new Vector3[Quads], farSum = new Vector3[Quads];
        readonly float[] farMuffleSum = new float[Quads], farQ = new float[Quads], farQr = new float[Quads], farQ2 = new float[Quads], farWant = new float[Quads];
        float[] bWeight = new float[Quads], bMuffle = new float[Quads], bQ = new float[Quads], bQr = new float[Quads], bQ2 = new float[Quads], bLoss = new float[Quads];
        Vector3[] bSum = new Vector3[Quads];
        readonly float[] farLoss = new float[Quads];
        int farPhase;
        bool farFresh;
        const int Slices = 6;                                // the far squares are read a sixth a frame: the whole round every six frames, no spike
        readonly float[] rowEnds = new float[6];             // rows still sounding: at most 6 (4 on a phone), whatever the rate
        readonly System.Collections.Generic.Dictionary<GridCoord, bool> seenCells = new System.Collections.Generic.Dictionary<GridCoord, bool>();
        static FrontRoomsMapHunter hunter;

        [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
        static void Boot() { hunter = null; FrontRooms3DGame.MapRunStarted -= OnRun; FrontRooms3DGame.MapRunStarted += OnRun; }
        static void OnRun(FrontRoomsMapWorld world, FrontRoomsMapHunter h) => hunter = h;

        // the resting edges in doorways near the player
        readonly Vector3[] edgeAt = new Vector3[Edges];
        readonly float[] edgeMuffle = new float[Edges];
        int edges;
        float edgesAt, nextEdge;

        // the screen
        EventInstance picture, oldSet;
        readonly float[] glass = new float[4];
        float lastAge = -1f, height, oldTube, pictureQuiet, lastTube, nextCreak;
        bool groaned;

        readonly System.Random rnd = new System.Random();   // a private generator: a sound never moves the game's random sequence
        float clock, tokens, activeAt = -99f, captionAt = -99f;
        FrontRoomsWarnLook lastLook;

        void Awake() => director = GetComponent<FrontRoomsSoundDirector>();

        void OnDisable() => Quiet(true);

        void Update()
        {
            var dt = Time.deltaTime;
            clock += Time.unscaledDeltaTime;
#if UNITY_WEBGL && !UNITY_EDITOR
            return;
#else
            var look = FrontRoomsWarnLook.Current;
            var map = director != null ? director.Map : null;
            var ears = director != null ? director.Ears : null;
            if (look == null || map == null || ears == null || !FrontRoomsFmod.Ready || director.Caught)
            {
                Quiet(director != null && director.Caught);
                return;
            }
            if (look != lastLook) { Forget(); lastLook = look; }
            if (dt <= 0f) { HoldScreen(true); PauseFar(true); return; }   // paused, or a close-up holding the world: nothing turns, the glass holds, the far loops wait
            HoldScreen(false);
            PauseFar(false);
            var hand = FrontRoomsHandheld.Active;
            tokens = Mathf.Min(hand ? BurstHand : BurstDesk, tokens + (hand ? RateHand : RateDesk) * dt);
            if (!director.InSafeZone) Walls(look, map, ears, hand, dt);
            else StopFar(false);
            AgeingScreen(look, dt);
#endif
        }

        // ---------------------------------------------------------------- the walls
        void Walls(FrontRoomsWarnLook look, FrontRoomsMapWorld map, Transform ears, bool hand, float dt)
        {
            var tune = FrontRoomsWarnTuning.Active;
            // nothing of it turning for a while: no reading (the look itself rests then too)
            if (look.Squares == 0 && clock - activeAt > 8f) { StopFar(false); edges = 0; return; }
            var reach = tune.reach;
            X[0] = -W;
            X[1] = (2f * tune.ownShare - 1f) * W;
            X[2] = (2f * (tune.ownShare + tune.colourShare) - 1f) * W;
            X[3] = W;
            var feet = ears.position;
            var root = map.CellOf(feet);
            if (map != waysMap || root != waysRoot || map.PassageRevision != waysRevision || clock - waysAt > 1f)
            {
                ways.Build(map, root);
                waysMap = map; waysRoot = root; waysRevision = map.PassageRevision; waysAt = clock;
                seenCells.Clear();
            }
            var nearWithin = hand ? NearHand : NearDesk;
            // a fast turn (Red's numbers of 12-20: 1 s a square, 16 m/s) puts its patches close together: two places a near square then, not four
            var corners = tune.squareSeconds < 1.4f ? 2 : 4;
            // the far loops read every square once in six frames (one row in six a frame); the patches every frame, the near ones only
            if (farPhase == 0) for (var q = 0; q < Quads; q++) { bWeight[q] = bMuffle[q] = bQ[q] = bQr[q] = bQ2[q] = bLoss[q] = 0f; bSum[q] = Vector3.zero; }
            var horizon = hunter != null && hunter.WarnStage >= 1 ? OutOfSight : OutQuiet;
            var edgeScan = clock >= edgesAt;
            if (edgeScan) { edgesAt = clock + .5f; edges = 0; }
            for (var y = -Ring; y <= Ring; y++)
                for (var x = -Ring; x <= Ring; x++)
                {
                    var c = new GridCoord(root.x + x, root.y + y);
                    var d = ways.DistanceTo(c);
                    if (float.IsInfinity(d)) continue;
                    var cost = ways.OpeningCostTo(c);
                    var walk = d - cost;
                    var mine = (y + Ring) % Slices == farPhase;
                    if (walk > InSight || walk > PatchWithin && !mine) continue;
                    var s = ((c.x % Side) + Side) % Side + (((c.y % Side) + Side) % Side) * Side;
                    if (!slotUsed[s] || slotCell[s] != c)
                    {
                        slotUsed[s] = true;
                        slotCell[s] = c;
                        for (var k = 0; k < 5; k++) lastOk[s * 5 + k] = false;
                    }
                    var middle = map.CellCenter(c);
                    var xm = reach - look.NumberAt(middle);
                    var moved = lastOk[s * 5] ? Mathf.Abs(xm - lastX[s * 5]) / Mathf.Max(dt, clock - lastT[s]) : 0f;
                    if (walk <= nearWithin)
                    {
                        for (var k = 0; k < 4; k++)
                        {
                            if (corners == 2 && (k == 1 || k == 2)) { lastOk[s * 5 + 1 + k] = false; continue; }   // the two diagonal corners only
                            var p = middle + new Vector3(Quarter[k].x, 0f, Quarter[k].y);
                            Cross(map, look, c, s * 5 + 1 + k, reach - look.NumberAt(p), p, Quarter[k], walk, cost, true);
                        }
                        lastX[s * 5] = xm; lastOk[s * 5] = true;
                    }
                    else
                    {
                        Cross(map, look, c, s * 5, xm, middle, Vector2.zero, walk, cost, walk <= PatchWithin);
                        for (var k = 1; k < 5; k++) lastOk[s * 5 + k] = false;     // its quarters are read again when it comes near
                    }
                    lastT[s] = clock;
                    // the far loop: every square that is turning out there, by its direction
                    if (mine && walk >= FarFrom && moved > .5f && xm > -5f && xm < 5f)
                    {
                        // truth: in sight (a real line of sight on the grid) as far as it is seen; else only along the way one walks, within the steps' horizon
                        var seen = cost <= 0f && SeesCell(map, feet, c);
                        if (seen || walk <= horizon)
                        {
                            var heard = Heard(map, c, middle, walk, cost, feet, out var muffle, out var doors);
                            // how much of it there is (its turn, the fade at the edge of hearing), and how near: the near ones lead the place and the level, many only
                            // thicken it; the doors cost level apart (DoorLoss), distance only dulls (Occlusion on the loop is its low-pass)
                            var w0 = Mathf.Exp(-xm * xm / 9f) * (seen ? Mathf.Clamp01((InSight - walk) / 8f) : Mathf.Clamp01((horizon - walk) / (horizon * .2f)));
                            var r = Mathf.Max(walk, 1.5f);
                            var w = w0 / (r * r);
                            var q = Quarter4(heard - feet);
                            bWeight[q] += w;
                            bSum[q] += heard * w;
                            bMuffle[q] += muffle * w;
                            bLoss[q] += w * DoorLoss(seen ? 0f : doors);
                            bQ[q] += w0; bQr[q] += w; bQ2[q] += w0 * w0;
                            activeAt = clock;
                        }
                    }
                    if (edgeScan && walk <= EdgeWithin && xm >= W + 2f) FindEdges(map, look, c, middle, reach, walk, cost, feet);
                }
            if (farPhase == Slices - 1)
            {
                // a whole round read: it becomes what the loops follow
                for (var q = 0; q < Quads; q++)
                {
                    farWeight[q] = bWeight[q]; farSum[q] = bSum[q]; farMuffleSum[q] = bMuffle[q]; farQ[q] = bQ[q]; farQr[q] = bQr[q]; farQ2[q] = bQ2[q]; farLoss[q] = bLoss[q];
                }
                farFresh = true;
            }
            farPhase = (farPhase + 1) % Slices;
            Far(dt);
            Edge(feet);
        }

        // a place's number crossed a step since the last frame: that step plays there
        void Cross(FrontRoomsMapWorld map, FrontRoomsWarnLook look, GridCoord c, int i, float x, Vector3 at, Vector2 quarter, float walk, float cost, bool patch)
        {
            if (!lastOk[i]) { lastX[i] = x; lastOk[i] = true; return; }
            var was = lastX[i];
            lastX[i] = x;
            if (Mathf.Abs(x - was) > Jump) return;        // a new floor, a place read for the first time: no turn heard
            for (var k = 0; k < 4; k++)
            {
                var up = was < X[k] && x >= X[k];
                var down = was > X[k] && x <= X[k];
                if (!up && !down) continue;
                activeAt = clock;
                if (patch) Patch(map, c, k, at, quarter, walk, cost, down);
            }
        }

        void Patch(FrontRoomsMapWorld map, GridCoord c, int step, Vector3 at, Vector2 quarter, float walk, float cost, bool back)
        {
            // the nearest first when patches come faster than the budget
            var need = walk < 4f ? 1f : 2.5f;
            if (tokens < need) return;
            var cap = FrontRoomsHandheld.Active ? 4 : rowEnds.Length; var free = -1;
            for (var i = 0; i < cap; i++) if (rowEnds[i] <= clock) { free = i; break; }
            if (free < 0) return;                         // as many rows as one can tell apart already sound (more fuse into one group: Murch, Returnal)
            rowEnds[free] = clock + .62f;                 // the longest take
            tokens -= 1f;
            var ears = director.Ears;
            var place = Surface(map, c, at, quarter);
            var heard = Heard(map, c, place, walk, cost, ears.position, out var muffle, out var doors);
            FrontRoomsFmod.OneShot(SoundIds.TurnPatch, heard, SoundIds.Param.TurnStep, step, SoundIds.Param.Occlusion, doors,
                volumeDb: back ? -3f : 0f);
            if (walk < 7f && clock >= captionAt)
            {
                captionAt = clock + 20f;
                FrontRoomsFmod.Caption("[CLATTER RUNS OVER THE WALLS]", heard, 2.5f);
            }
        }

        // where on the square: the wall face on that side if there is one, else the floor or the ceiling
        Vector3 Surface(FrontRoomsMapWorld map, GridCoord c, Vector3 at, Vector2 quarter)
        {
            var floor = at.y;
            var ceiling = floor + MapGrid.CeilingHeight(map.ZoneOf(c).height);
            var k = quarter == Vector2.zero ? rnd.Next(4) : Mathf.Abs(quarter.x) >= Mathf.Abs(quarter.y) == (rnd.Next(2) == 0) ? (quarter.x > 0f ? 0 : 1) : (quarter.y > 0f ? 2 : 3);
            var n = new GridCoord(c.x + DX[k], c.y + DY[k]);
            var e = map.IsBuilt(n) ? map.EffectiveEdge(c, n) : EdgeKind.Wall;
            var middle = map.CellCenter(c);
            if ((e == EdgeKind.Wall || e == EdgeKind.Window) && rnd.Next(10) < 6)
            {
                var along = ((float)rnd.NextDouble() - .5f) * 1.6f;
                var face = middle + new Vector3(DX[k] * 1.45f + (DX[k] == 0 ? along : 0f), 0f, DY[k] * 1.45f + (DY[k] == 0 ? along : 0f));
                face.y = floor + .3f + (float)rnd.NextDouble() * (ceiling - floor - .6f);
                return face;
            }
            var p = at + new Vector3(((float)rnd.NextDouble() - .5f) * .8f, 0f, ((float)rnd.NextDouble() - .5f) * .8f);
            p.y = rnd.Next(10) < 6 ? floor + .05f : ceiling - .05f;
            return p;
        }

        // Heard by the way one walks to it: in the open, where it is; round a corner or behind a door, from the opening its way comes in by, at
        // that walking distance (as the Relay's steps), duller for each door and with distance.
        // muffle: the doors and distance together (the far loops' low-pass); doors: the doors and the corner alone (the level, as TURN_OCCLUSION_DB has it)
        Vector3 Heard(FrontRoomsMapWorld map, GridCoord c, Vector3 place, float walk, float cost, Vector3 feet, out float muffle, out float doors)
        {
            doors = MuffleOf(cost);
            muffle = Mathf.Max(doors, .55f * Mathf.Clamp01((walk - 2f) / 16f));
            if (cost <= 0f && SeesCell(map, feet, c)) return place;
            var q = c;
            for (var n = 0; n < 24; n++)
            {
                var dq = ways.DistanceTo(q);
                if (ways.OpeningCostTo(q) <= 0f && SeesCell(map, feet, q)) break;
                var best = q;
                for (var k = 0; k < 4; k++)
                {
                    var m = new GridCoord(q.x + DX[k], q.y + DY[k]);
                    if (!Walkable(map, q, m)) continue;          // the way back to the opening never crosses a wall
                    var dm = ways.DistanceTo(m);
                    if (dm < dq - .01f) { dq = dm; best = m; }
                }
                if (best == q) break;
                q = best;
            }
            var way = map.CellCenter(q) - feet;
            way.y = 0f;
            if (way.sqrMagnitude < .01f) return place;
            var heard = feet + way.normalized * Mathf.Max(walk, 1.5f);
            heard.y = place.y;
            muffle = Mathf.Max(muffle, .3f);
            doors = Mathf.Max(doors, .3f);
            return heard;
        }

        // a real line of sight on the grid, from the player's feet to a square's middle: walls, windows and shut doors stop it (cached until the ways are rebuilt)
        bool SeesCell(FrontRoomsMapWorld map, Vector3 feet, GridCoord to)
        {
            if (seenCells.TryGetValue(to, out var known)) return known;
            var target = map.CellCenter(to);
            var steps = Mathf.Max(2, Mathf.CeilToInt(Flat(feet, target) / .5f));
            var c = map.CellOf(feet);
            var ok = true;
            for (var i = 1; i <= steps && ok; i++)
            {
                var b = map.CellOf(Vector3.Lerp(feet, target, (float)i / steps));
                if (b == c) continue;
                if (Mathf.Abs(b.x - c.x) + Mathf.Abs(b.y - c.y) == 1) ok = !Blocks(map, c, b);
                else
                {
                    var m1 = new GridCoord(b.x, c.y); var m2 = new GridCoord(c.x, b.y);
                    ok = !(Blocks(map, c, m1) || Blocks(map, m1, b)) || !(Blocks(map, c, m2) || Blocks(map, m2, b));
                }
                c = b;
            }
            seenCells[to] = ok;
            return ok;
        }

        static bool Blocks(FrontRoomsMapWorld map, GridCoord a, GridCoord b)
        {
            if (!map.IsBuilt(b)) return true;
            var e = map.EffectiveEdge(a, b);
            if (e == EdgeKind.Wall || e == EdgeKind.Window) return true;
            if (e != EdgeKind.Door) return false;
            var d = map.DoorBetween(a, b);
            return d != null && !d.open && !d.broken;
        }

        static bool Walkable(FrontRoomsMapWorld map, GridCoord a, GridCoord b)
        {
            if (!map.IsBuilt(b)) return false;
            var e = map.EffectiveEdge(a, b);
            return e != EdgeKind.Wall && e != EdgeKind.Window;
        }

        static float MuffleOf(float cost)
        {
            if (float.IsInfinity(cost) || float.IsNaN(cost)) return .85f;
            if (cost <= 0f) return 0f;
            if (cost <= 4f) return .3f * cost / 4f;
            if (cost <= 9f) return .3f + .25f * (cost - 4f) / 5f;
            return Mathf.Min(.85f, .55f + .3f * (cost - 9f) / 9f);
        }

        // the doors' cost to a flip, as Relay/TurnPatch's own curve (fmod_frontrooms.py TURN_OCCLUSION_DB): an open doorway 6 dB, a shut office door 20, two 34
        static readonly float[] LossAt = { 0f, .3f, .55f, .85f, 1f }, LossDb = { 0f, -6f, -20f, -34f, -40f };
        static float DoorLoss(float muffle)
        {
            muffle = Mathf.Clamp01(muffle);
            for (var i = 1; i < LossAt.Length; i++)
                if (muffle <= LossAt[i]) return Mathf.Pow(10f, Mathf.Lerp(LossDb[i - 1], LossDb[i], (muffle - LossAt[i - 1]) / (LossAt[i] - LossAt[i - 1])) / 20f);
            return Mathf.Pow(10f, LossDb[LossDb.Length - 1] / 20f);
        }

        static float Flat(Vector3 a, Vector3 b) { a.y = 0f; b.y = 0f; return Vector3.Distance(a, b); }

        static int Quarter4(Vector3 v) => Mathf.Abs(v.x) >= Mathf.Abs(v.z) ? (v.x >= 0f ? 0 : 1) : (v.z >= 0f ? 2 : 3);

        void Far(float dt)
        {
            for (var q = 0; q < Quads; q++)
            {
                // the level follows the front's nearest part, not the sum of its squares: a real rise from far to near (about -5 dB a doubling of distance)
                if (farFresh)
                {
                    var near = farQr[q] > 0f ? Mathf.Sqrt(farQ[q] / farQr[q]) : 99f;
                    var many = farQ2[q] > 0f ? Mathf.Clamp(Mathf.Pow(farQ[q] * farQ[q] / farQ2[q] / 3f, .15f), .85f, 1.25f) : 1f;
                    var doorsAvg = farQr[q] > 0f ? farLoss[q] / farQr[q] : 1f;          // the near-weighted doors' cost: a shut office door 20 dB, as the rows
                    farWant[q] = farQ[q] > 1e-4f ? Mathf.Clamp01(Mathf.Pow(3f / Mathf.Max(near, 2f), .85f) * many * Mathf.Sqrt(Mathf.Min(1f, farQ[q])) * doorsAvg) : 0f;
                }
                var want = farWant[q];
                farAmount[q] = Mathf.MoveTowards(farAmount[q], want, dt * (want > farAmount[q] ? 1.5f : .8f));
                if (farWeight[q] > 0f)                    // any weight gives a true place: a loop never starts where the last one was
                {
                    var at = farSum[q] / farWeight[q];
                    farAt[q] = far[q].isValid() ? Vector3.Lerp(farAt[q], at, 1f - Mathf.Exp(-dt / .25f)) : at;
                    farMuffle[q] = farMuffleSum[q] / farWeight[q];
                }
                if (farAmount[q] > .02f)
                {
                    farQuiet[q] = 0f;
                    if (!far[q].isValid())
                    {
                        far[q] = FrontRoomsFmod.Create(SoundIds.TurnFar, farAt[q]);
                        if (!far[q].isValid()) continue;
                        far[q].setParameterByName(SoundIds.Param.Amount, farAmount[q]);
                        far[q].start();
                    }
                }
                else if (far[q].isValid() && (farQuiet[q] += dt) > .6f) { FrontRoomsFmod.Stop(ref far[q]); continue; }
                if (!far[q].isValid()) continue;
                far[q].setParameterByName(SoundIds.Param.Amount, farAmount[q]);
                far[q].setParameterByName(SoundIds.Param.Occlusion, farMuffle[q]);
                FrontRoomsFmod.Move(far[q], farAt[q]);
            }
            farFresh = false;
        }

        // the game paused or a close-up holding the world: the far loops hold where they are (声音设计's ask, 12-20)
        bool farPaused;
        void PauseFar(bool hold)
        {
            if (hold == farPaused) return;
            farPaused = hold;
            for (var q = 0; q < Quads; q++) if (far[q].isValid()) far[q].setPaused(hold);
        }

        void StopFar(bool now)
        {
            var hard = now || farPaused;
            for (var q = 0; q < Quads; q++)
            {
                if (farPaused && far[q].isValid()) far[q].setPaused(false);
                FrontRoomsFmod.Stop(ref far[q], hard);
                farAmount[q] = 0f;
            }
            farPaused = false;
        }

        // a resting square beside one that is its real self through an opening: the edge lies in that opening
        void FindEdges(FrontRoomsMapWorld map, FrontRoomsWarnLook look, GridCoord c, Vector3 middle, float reach, float walk, float cost, Vector3 feet)
        {
            for (var k = 0; k < 4; k++)
            {
                var n = new GridCoord(c.x + DX[k], c.y + DY[k]);
                if (!map.IsBuilt(n)) continue;
                var e = map.EffectiveEdge(c, n);
                if (e == EdgeKind.Wall || e == EdgeKind.Window) continue;
                var other = map.CellCenter(n);
                if (reach - look.NumberAt(other) > 0f) continue;
                var at = (middle + other) * .5f;
                var heard = Heard(map, c, at, walk, cost, feet, out _, out var muffle);
                var slot = edges < Edges ? edges++ : -1;
                if (slot < 0)
                {
                    slot = 0;
                    for (var i = 1; i < Edges; i++) if (Flat(edgeAt[i], feet) > Flat(edgeAt[slot], feet)) slot = i;
                    if (Flat(edgeAt[slot], feet) <= Flat(heard, feet)) continue;
                }
                edgeAt[slot] = heard;
                edgeMuffle[slot] = muffle;
            }
        }

        void Edge(Vector3 feet)
        {
            if (edges == 0 || clock < nextEdge) return;
            nextEdge = clock + .12f + (float)rnd.NextDouble() * .5f;
            var i = rnd.Next(edges);
            var at = edgeAt[i] + new Vector3(((float)rnd.NextDouble() - .5f), 0f, ((float)rnd.NextDouble() - .5f));
            at.y += .2f + (float)rnd.NextDouble() * 2.1f;
            FrontRoomsFmod.OneShot(SoundIds.TurnEdge, at, SoundIds.Param.Occlusion, edgeMuffle[i]);
        }

        // ---------------------------------------------------------------- the screen
        void AgeingScreen(FrontRoomsWarnLook look, float dt)
        {
            var tune = FrontRoomsWarnTuning.Active;
            var calm = FrontRoomsSettings.ReduceFlashing;
            float climb = calm ? .6f : tune.ageClimb, life = calm ? 1.6f : tune.ageLife;     // FrontRoomsWarnLook's Calm set
            var age = look.AgeClock;
            var total = Mathf.Max(.1f, look.AgeSeconds);
            var rate = lastAge < 0f ? 0f : (age - lastAge) / dt;
            lastAge = age;
            float sum = 0f, weighted = 0f;
            for (var i = 0; i < 4; i++)
            {
                var h = (age - .27f - Life[i] * life) / Mathf.Max(.05f, climb);
                var inside = Mathf.Clamp01((h + .07f) / .07f) * Mathf.Clamp01((1.07f - h) / .07f);
                var want = Mathf.Abs(rate) > .05f ? inside * (rate > 0f ? 1f : .6f) : 0f;
                glass[i] = Mathf.MoveTowards(glass[i], want, dt * 8f);
                sum += glass[i];
                weighted += glass[i] * Mathf.Clamp01(h);
            }
            if (sum > 1e-3f) height = Mathf.MoveTowards(height, weighted / sum, dt * 3f);
            if (sum > .01f)
            {
                pictureQuiet = 0f;
                if (!picture.isValid()) { picture = FrontRoomsFmod.Create2D(SoundIds.PictureTurns); if (picture.isValid()) { Glass(); picture.start(); } }
            }
            else if (picture.isValid() && (pictureQuiet += dt) > .4f) FrontRoomsFmod.Stop(ref picture);
            if (picture.isValid()) Glass();
            var u = Mathf.Clamp01(age / total);
            if (u > .01f && !oldSet.isValid()) { oldSet = FrontRoomsFmod.Create2D(SoundIds.OldSet); if (oldSet.isValid()) { oldSet.setParameterByName(SoundIds.Param.Age, u); oldSet.start(); } }
            else if (u <= 0f && oldSet.isValid()) FrontRoomsFmod.Stop(ref oldSet);
            if (oldSet.isValid()) oldSet.setParameterByName(SoundIds.Param.Age, u);
            oldTube = Mathf.MoveTowards(oldTube, u, dt * 3f);
            SendTube();
            // the pane bulging toward the player as it comes near
            var tube = look.Tube * (1f - Mathf.SmoothStep(0f, 1f, FrontRoomsPhone.Lift));   // the pane as drawn: the phone up flattens it (audit pkg-7)
            var moving = Mathf.Abs(tube - lastTube) / dt;
            lastTube = tube;
            if (tube > .05f && moving > .04f && clock >= nextCreak)
            {
                nextCreak = clock + .35f + (float)rnd.NextDouble() * .45f;
                FrontRoomsFmod.OneShot2D(SoundIds.PaneCreak, SoundIds.Param.Bulge, tube);
            }
            if (tube >= .45f && !groaned) { groaned = true; FrontRoomsFmod.OneShot2D(SoundIds.PaneGroan, SoundIds.Param.Bulge, tube); }
            else if (tube < .2f) groaned = false;
        }

        void Glass()
        {
            for (var i = 0; i < 4; i++) picture.setParameterByName(StepParam[i], glass[i]);
            picture.setParameterByName(SoundIds.Param.Height, height);
        }

        // ---------------------------------------------------------------- quiet
        void Forget()
        {
            for (var i = 0; i < Slots; i++) slotUsed[i] = false;
            waysMap = null;
            edges = 0;
            lastAge = -1f;
        }

        // A frozen close-up (EXAMINE) or the phone reader holds the picture, so its flips and the old set's static hold with it; the
        // Screen bus itself plays on, as the inspected TV does (audit mix-2, pkg-4: the screen's part; the far loops are the walls').
        bool screenHeld;

        void HoldScreen(bool hold)
        {
            if (hold == screenHeld) return;
            screenHeld = hold;
            if (picture.isValid()) picture.setPaused(hold);
            if (oldSet.isValid()) oldSet.setPaused(hold);
        }

        void Quiet(bool now)
        {
            StopFar(now);
            FrontRoomsFmod.Stop(ref picture, now);
            FrontRoomsFmod.Stop(ref oldSet, now);
            screenHeld = false;
            for (var i = 0; i < 4; i++) glass[i] = 0f;
            edges = 0;
            lastAge = -1f;
            groaned = false;
            if (lastLook != null) { Forget(); lastLook = null; }
            // the room comes back from the old set's speaker as the picture does; at once after a catch
            oldTube = now ? 0f : Mathf.MoveTowards(oldTube, 0f, Time.unscaledDeltaTime * 2f);
            SendTube();
        }

        float tubeSent = -1f;

        void SendTube()
        {
            if (Mathf.Abs(oldTube - tubeSent) < 1e-4f) return;
            tubeSent = oldTube;
            FrontRoomsFmod.SetGlobal(SoundIds.Param.OldTube, oldTube);
        }
    }
}
