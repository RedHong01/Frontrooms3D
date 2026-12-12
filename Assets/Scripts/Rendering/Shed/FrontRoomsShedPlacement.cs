using System.Collections;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// A97 item 7, the shed look's placement (游戏视觉; structures_assets/lamp_territory/shed_look/design.md 1; research/relay_pursuit/
/// 50_lamp_territory.md 2.4): where a sheddable lamp circuit hangs its 1980s twin-head emergency unit (the Run! T-A cabinet, a T-B
/// remote plate for a second unreached part) and how each head is aimed. Pure and deterministic (the map's edges, the circuit's
/// cells, the kit's frame): the same circuit gives the same unit on every platform and every build.
/// - Which circuits: those FrontRoomsTerritoryLamps may shed (its NeverSheds rule from the map's public getters; more than
///   FragmentCells cells left; a room or the station holding a cell that never sheds: none).
/// - The opening: FrontRoomsLampCircuits.MainOpening (关卡设计, 2026-12-11). None: the wall face of the circuit nearest its centre.
/// - The mount, first that passes: over the opening (door 2.32 m, arch 2.42 m cabinet centre: the head + trim 0.07 + gap 0.05 +
///   half the cabinet), beside it (2.30 m, Low 2.05 m, 0.54 m past the opening's edge on the side with the longer wall run; past a
///   Low door's leaf), on the wall that ends an open run, on a side wall of the opening's cell, then the fallback. Each candidate
///   is checked: the heads under the ceiling by 0.05 m, its box (0.40 x 0.42 x 0.36 m) clear of every live lamp
///   (FrontRoomsTrofferKit.LampsNear: an Office pendant's end over a north or south door), of every collider, and inside the
///   circuit's cells.
/// - The heads (why inscribed): the desktop spots are unshadowed and FrontRooms/Surface's wall rows stop only the map's own
///   lamps, so a cone that met a wall would light the floor behind it. Every head's cone is solved so its whole floor footprint
///   lies inside a clear walk rectangle of the circuit (no wall, arch or pillar line inside; 0.08 m wall + 0.10 m margin off its
///   faces, 0.30 m more off its far face): no ray meets a wall. Head A along the longest straight walk from the opening's cell,
///   head B along the second (2 cells or more), else a second pool in A's rectangle (A on the walk's side mount with its best aim,
///   B from the other mount on the far side of A's aim: no crossed heads). When A fits nothing on that grid: the steeper, wider
///   grid (pitch to 75 deg, yaw +-85 deg) on every walk; when nothing fits anywhere: the cabinet with its heads lit and no beam
///   (no light, no cone: nothing can reach the far side of a wall). Candidates: yaw =
///   the walk +-40 deg in 5 deg steps, pitch 20-65 deg in 5 deg steps; the half-angle the largest that fits (bisection on the
///   footprint ellipse's closed-form bounds); score = the floor area at or over half the head's own peak (9 x 9 samples of the
///   analytic floor light, URP's attenuation and the cookie's fit) + 0.1 x the reach along the walk; ties to the lower yaw, then
///   the lower pitch; a candidate that would need more than MaxIntensity for its peak loses to any that does not (build step: the
///   unconstrained score sent the corridor's head to a 20 deg far pool that would need I 21, clamped to 12: 6 %, not 11 %; that
///   test keeps the zone's estimate, NormalFloor, so the aims are the build step's).
/// - Intensity (tune step, 12-11, after capture run 2): from the floor the heads actually light, in normal power. The zone table
///   (design 3.1) rated a 2 x 2 room, a Tall corridor or a corridor with a dead lamp as bright as a big lit room (run 2: heads
///   alone 5-32 % of the lit floor, not 5.5-11 %). Now each pool's lit floor is summed from the map's own lamps as the map lights
///   them (FrontRoomsMapWorld.BuildFixture: a 162 / 96 deg spot straight down over each cell's centre, ceiling - 0.06 m, theme
///   intensity, x 1.6 and range 12 in Tall halls; the temperament's level from LampModeOf, pure; URP's spot attenuation), each
///   lamp stopped where Lighting's wall rows stop it (FRWallRowVis: walls, shut doors and reserved cells solid; an arch, a window
///   or a theme portal passes within its span and, the first one crossed, under its head and over its sill), plus the room tone's
///   ambient. Each beam's intensity puts the heads' share of that lit floor at PoolPeak (11 %) at the most lit point of its core
///   (the floor at or over half its own peak), both heads together where their pools meet (the pair is scaled down as one): the
///   core then reads 5.5-11 % of normal. A floor whose lamps are mostly dead counts as at least MinLitFloor.
/// - Time-sliced (tune step): a plan is a Job whose Step runs until a wall-clock budget is spent (the look gives it about a
///   millisecond a frame); the same arithmetic in the same order whatever the budget, so a sliced plan is the plan Make gives.
///   Cheaper probes: a candidate's 81 floor samples are computed once (they were computed twice), and a candidate whose whole
///   footprint could not beat the best so far is skipped before its samples (an exact bound: the score's area term is at most the
///   footprint box's area), so the choice is unchanged.
/// - Finer slices (polish step, 12-11, after capture run 3: slices to 3.4 ms in edit mode and 4.6 ms in play against a 1 ms
///   budget): a deadline check wherever the work could run on, not only between candidates and rows: after the eligibility and
///   the opening, between the mount candidates (the cabinet's and the plate's, their fallback faces too), after each walk, a row at
///   a time in a beam's sunken-floor cut and fine peak, in the plate's reach and floods, a row at a time over the lit floor's cells
///   and a third of a row over its edges and lamps. The same work in the same order: the plan is the one Make gives. A CostTable
///   (tools) times every stretch between two checks by the part it ends in, and what the tune step's checks alone would have let
///   run (Part, CostTable).
/// - The remote plate (tune step): only where a real part of the circuit is out of the cabinet's reach. Reach is every cell the
///   heads could be aimed down (the unit's four walks: their clear rectangles and their straight runs over open edges and arches)
///   and every cell within ReachGrow of a pool; a plate when the largest part left (joined by open edges or arches) has at least 4
///   cells and a quarter of the circuit. The build step counted only the pools' surroundings as reach, so the far end of the same
///   corridor or room drew a plate (S4 in run 2: 443 plates on 859 units). Each pair (the cabinet's, the plate's) aims as one beam:
///   never more than 2 lights a circuit.
/// The map's transform is taken as the map's own (cells on the world axes, as every map reader does). Every plan is worked out in
/// its own frame (origin: the centre of the circuit's first cell, exact in any map root; the opening's point on a 1/1024 m grid),
/// so where the run's map root stands (192 m periods, up to 24 rings out) changes no decision and the float noise of far roots
/// never flips a near tie; the plan keeps world positions for the build and the look.
/// - No allocation (smooth step, 12-11, after capture run 4: its 7 frames of 2.6-3.8 ms sat where a plan allocated; the probe of
///   12-11 14:24 measured it: every slice of 1.5 ms or more had allocated and held the collector's work, a collection or its
///   3 ms incremental step, and no slice that allocated nothing ever held any). A plan from Begin to its last slice allocates
///   nothing once its scratch is prepared: each part of the plan is a worker loop made once per scratch (the job's RunLoop,
///   PlaceMountLoop, SolvePairLoop, SolveLoop, FillLoop, TryPlateLoop, SolveOneLoop, FarWallLoop, LightLoop: the body as it was,
///   inside for (;;), its arguments read from the scratch's request fields, its end a DoneMark), so the code and its order are
///   unchanged; the plan is the caller's (Begin's into, cleared: the look's pool), the remote plate's pair beams the scratch's;
///   the scratch's lists and sets are made at their working size; the note and the mounts' reasons are strings only while the
///   scratch's Notes is on (tools and tests; the look's own plans leave it off and read Plan.outcome). A plan the look drops part
///   way, or one that throws, leaves its loops mid-way: the next Begin makes them again (Scratch.LoopsMade counts it).
/// </summary>
public static class FrontRoomsShedPlacement
{
    // ---------------------------------------------------------------- the kit's frame (Kit_EmergencyTwinHead*.json)
    /// <summary>The cabinet: half its height and width, its depth off the wall (metres; the unit root is the cabinet's base centre on the wall).</summary>
    public const float CabinetHalfHeight = .0955f, CabinetHalfWidth = .17275f, CabinetDepth = .1283f;
    /// <summary>The two head mounts in the cabinet's frame (mount_l at +x, mount_r at -x), the yoke's trunnion over its mount, the lens and the light ahead of the trunnion along the head's aim.</summary>
    public static readonly Vector3 MountL = new Vector3(.112f, .201f, .05928f), MountR = new Vector3(-.112f, .201f, .05928f);
    public const float Trunnion = .085f, LensAhead = .049f, LightAhead = .017f;
    /// <summary>The feed knockout on the cabinet's top (the EMT to the ceiling) and the pilot lamp.</summary>
    public static readonly Vector3 FeedAnchor = new Vector3(0f, .1965f, .030f), PilotAnchor = new Vector3(.1f, .132f, .1245f);
    /// <summary>The heads' top over the cabinet's base, at any aim.</summary>
    public const float HeadsTop = .35f;

    // ---------------------------------------------------------------- the mount
    /// <summary>The unit root sits this far off the wall's inner face.</summary>
    public const float WallGap = .005f;
    /// <summary>Over an opening: its head + the trim face + a gap, to the cabinet's base.</summary>
    public const float OverTrim = .07f, OverGap = .05f;
    /// <summary>Beside an opening: the cabinet's centre height (Low zones: BesideCentreLow), and its centre's distance past the opening's edge (0.30 clear + 0.07 trim + half the cabinet).</summary>
    public const float BesideCentre = 2.30f, BesideCentreLow = 2.05f, BesideOffset = .54f;
    /// <summary>A Low door's leaf swings at the cabinet's height: past it (1.0 m leaf + 0.05) the cabinet's centre is LowDoorOffset past the edge.</summary>
    public const float LowDoorOffset = 1.27f;
    /// <summary>On a side wall of an open run's cell: the cabinet's centre this far in from the opening's line.</summary>
    public const float SideWallIn = .6f;
    /// <summary>The heads stay this far under the ceiling.</summary>
    public const float CeilingMargin = .05f;
    /// <summary>The clearance box in the unit's frame: half its width, its height (from BoxBelow under the base), its depth off the wall.</summary>
    public const float BoxHalfWidth = .20f, BoxHeight = .42f, BoxBelow = .02f, BoxDepth = .36f;
    /// <summary>The lamp check's reach and its height margin.</summary>
    public const float LampReach = 2f, LampMargin = .05f;

    // ---------------------------------------------------------------- the heads
    /// <summary>The walk rectangle's faces come in by the wall's half thickness and this margin; its far face by FarMargin more.</summary>
    public const float RectMargin = .10f, FarMargin = .30f;
    public const float YawSpread = 40f, YawStep = 5f, PitchMin = 20f, PitchMax = 65f, PitchStep = 5f, PitchCap = 75f;
    /// <summary>The steeper, wider grid when nothing fits on the design's (head A only): yaw +-RelaxedYaw off each walk, pitch to
    /// PitchCap. With no beam at all, the heads lit at HeadsOnlyPitch.</summary>
    public const float RelaxedYaw = 85f, HeadsOnlyPitch = 45f;
    /// <summary>A head's cone half-angle at least this (degrees); its spot's inner cone 2 degrees under the outer.</summary>
    public const float MinHalfAngle = 6f, InnerLess = 2f;
    public const int Bisections = 24, ScoreSamples = 9, PeakSamples = 33;
    /// <summary>The pool's peak, a share of the floor's normal level (spec 2.4: 6-12 %), in luminance: the map lamp's (Level 0,
    /// (1, .96, .88): 0.92 linear) over the head's ((1, .84, .64): 0.721 linear).</summary>
    public const float PoolPeak = .11f, LampLuminance = .92f, HeadLuminance = .721f;
    public const float MaxIntensity = 12f, MaxRange = 14f, RangeOverFar = 1.5f;
    /// <summary>The heads' colour (the Run! rig's flood colour) as a Light takes it (gamma; URP lights it as its linear).</summary>
    public static readonly Color HeadColor = new Color(1f, .84f, .64f);

    // ---------------------------------------------------------------- the lit floor (tune step: each pool's normal level from the map's lamps)
    /// <summary>The map's lamp as BuildFixture makes it: a spot of LampOuter / LampInner degrees straight down, LampDrop under the
    /// ceiling over its cell's centre, range LampRange (LampRangeTall and x LampTallGain where the ceiling is over LampTallAbove).</summary>
    public const float LampOuter = 162f, LampInner = 96f, LampRange = 10f, LampRangeTall = 12f, LampTallGain = 1.6f, LampTallAbove = 4f;
    /// <summary>The lamp's level in normal power by its temperament (FrontRoomsMapWorld.Level: Steady .98 + .02 sin, Stutter .97
    /// between its dips, Failing (.25 + .45 x its wave) with dropouts, Dim .42 + .03 sin; Dead and Off: none).</summary>
    public const float LevelSteady = .98f, LevelStutter = .97f, LevelFailing = .45f, LevelDim = .42f;
    /// <summary>A lit floor's ambient (luminance): the scene trilight's up-facing term (0.035) x the room tone's tint (about 0.95) at
    /// its full fill (k = 1 in a lit cell).</summary>
    public const float AmbientFloor = .033f;
    /// <summary>The least normal level a pool is solved against (luminance; a lit corridor is about 0.9): a floor whose lamps are
    /// mostly dead still gets a pool that reads.</summary>
    public const float MinLitFloor = .25f;
    /// <summary>The wall rows' opening rules (FrontRoomsMapWorld.WallRows ComputeEdge): a theme border's portal keeps its pilasters
    /// and a header a bulkhead deep; the soft edge of a head or a sill (m of the ray's height); a lattice post's half size; the
    /// floor point's nudge along its normal (FR_WR_NUDGE).</summary>
    public const float PortalPilaster = .12f, PortalHeader = .35f, OpenSoft = .015f, PostHalf = .08f, FloorNudge = .05f;
    /// <summary>The lit floor's samples over a footprint's bounds (each side; bilinear between them) and the cells the lamp search
    /// reaches past a footprint (the longest lamp range, 12 m, is 4 cells; one more for the lamp's own cell).</summary>
    public const int LitGrid = 7, LitReachCells = 5, LitWindowMax = 48, LampMax = 512;

    // ---------------------------------------------------------------- the plate
    public const int PlateMinCells = 4;
    public const float PlateMinShare = .25f, ReachGrow = 1.5f;

    /// <summary>How a unit (or plate) is mounted.</summary>
    public enum MountKind : byte { None, OverOpening, BesideOpening, OpenRunEnd, SideWall, Fallback, FarWall }

    /// <summary>A mounted cabinet or plate: its root (the cabinet's base centre, WallGap off the wall's face; world), +Z out of the wall.</summary>
    public sealed class Mount
    {
        public MountKind kind;
        public Vector3 root;
        /// <summary>The root in its plan's frame (world minus Plan.origin): where the solver works.</summary>
        public Vector3 rootLocal;
        public Quaternion rotation = Quaternion.identity;
        /// <summary>The cell its walks start from.</summary>
        public GridCoord cell;
        public bool low;

        public Vector3 Right => rotation * Vector3.right;
        public Vector3 Inward => rotation * Vector3.forward;
        /// <summary>A head's trunnion (world) on the mount at <paramref name="mount"/> (MountL or MountR).</summary>
        public Vector3 Pivot(Vector3 mount) => root + rotation * mount + Vector3.up * Trunnion;
        /// <summary>The middle of the two trunnions (a pair's beam).</summary>
        public Vector3 PairPivot => root + rotation * new Vector3(0f, MountL.y, MountL.z) + Vector3.up * Trunnion;
        internal Vector3 PivotLocal(Vector3 mount) => rootLocal + rotation * mount + Vector3.up * Trunnion;
        internal Vector3 PairPivotLocal => rootLocal + rotation * new Vector3(0f, MountL.y, MountL.z) + Vector3.up * Trunnion;

        /// <summary>As made (a pooled plan's).</summary>
        internal void Clear()
        {
            kind = MountKind.None;
            root = rootLocal = Vector3.zero;
            rotation = Quaternion.identity;
            cell = default;
            low = false;
        }
    }

    /// <summary>
    /// One beam = one Light on the desktop (one analytic head on handhelds): a head's own, or a pair's aimed as one. White at I = 1
    /// its floor peak is peak1; it lights the pool at intensity x HeadColor.
    /// </summary>
    public sealed class Beam
    {
        public Vector3 apex, forward, right, up;
        /// <summary>normal: the lit floor (luminance, the lamps' sum + ambient) at the pool's peak in normal power; normalZone: the
        /// zone table's estimate (white, design 3.1) the solver's MaxIntensity test reads; share: the heads' share of the lit floor
        /// at the most lit point of the core, both heads counted (PoolPeak unless the cap holds it lower); legacyIntensity: what the
        /// build step's zone table gave (run 2's), for tools.</summary>
        public float halfAngle, intensity, range, peak1, normal, normalZone, share, legacyIntensity;
        /// <summary>The walk rectangle (world XZ: x, z) and the one the footprint was fitted in (far face in by FarMargin).</summary>
        public Rect rect, test;
        /// <summary>The footprint's bounds (x min, x max, z min, z max).</summary>
        public Vector4 footprint;
        public Vector3 walk;
        public int walkCells, widthCells;
        public float yawOffset, pitch, floorY;
        public bool rangeCut;
        /// <summary>The apex and the footprint in the plan's frame (world minus Plan.origin), as the solver worked them out.</summary>
        internal Vector3 apexLocal;
        internal Vector4 footprintLocal;

        public float CosOuter => Mathf.Cos(halfAngle * Mathf.Deg2Rad);
        public float CosInner => Mathf.Cos(Mathf.Max(.25f, halfAngle - InnerLess * .5f) * Mathf.Deg2Rad);
        /// <summary>The Light's spot angles (degrees): outer = 2 a, inner = 2 a - 2.</summary>
        public float SpotAngle => 2f * halfAngle;
        public float InnerSpotAngle => Mathf.Max(.5f, 2f * halfAngle - InnerLess);

        /// <summary>As made (a pooled plan's, the scratch's pair beams).</summary>
        internal void Clear()
        {
            apex = forward = right = up = Vector3.zero;
            halfAngle = intensity = range = peak1 = normal = normalZone = share = legacyIntensity = 0f;
            rect = test = default;
            footprint = Vector4.zero;
            walk = Vector3.zero;
            walkCells = widthCells = 0;
            yawOffset = pitch = floorY = 0f;
            rangeCut = false;
            apexLocal = Vector3.zero;
            footprintLocal = Vector4.zero;
        }
    }

    /// <summary>How a plan ended (the look reads it; the note is a tool's string): Pending while it is made, NeverSheds (the
    /// circuit never goes dark: no unit), NoMount (no wall can hold the cabinet), Unit (ok: beams, or heads lit with no beam).</summary>
    public enum Outcome : byte { Pending, NeverSheds, NoMount, Unit }

    /// <summary>A circuit's unit, worked out.</summary>
    public sealed class Plan
    {
        public FrontRoomsLampCircuits.Key key;
        public bool ok;
        /// <summary>How the plan ended (the look's test; the note is only written while the scratch's Notes is on).</summary>
        public Outcome outcome;
        public string note = "";
        public int cells;
        public Vector3 openingPoint, inward;
        public float openingWidth;
        public EdgeKind openingKind = EdgeKind.Wall;
        public bool hasOpening;
        public readonly Mount unit = new Mount();
        public readonly Mount plate = new Mount();
        public bool hasPlate;
        /// <summary>One or two beams (lights); none when no inscribed cone fits anywhere (headsOnly).</summary>
        public readonly Beam[] beams = { new Beam(), new Beam() };
        public int beamCount;
        /// <summary>No inscribed cone fits from the mount, on any walk, even on the steeper and wider grid: the cabinet hangs with its
        /// heads lit and no beam (no light, no cone), so nothing can light the far side of a wall.</summary>
        public bool headsOnly;
        /// <summary>Head A came from the steeper and wider grid (pitch to PitchCap, yaw +-RelaxedYaw, every walk), still inscribed.</summary>
        public bool relaxed;
        /// <summary>Tools: the build step's plate rule (reach = the pools' surroundings only) would have hung a plate here.</summary>
        public bool plateByOldRule;
        /// <summary>Tools: the lamps the lit-floor sum read, and the candidates the solver skipped by the exact bound / evaluated.</summary>
        public int litLamps, pruned, evaluated;
        /// <summary>The plan's frame: the centre of the circuit's first cell (y 0). Exact in any map root (whole 192 m periods,
        /// half-cells of 1.5 m), so the solver's arithmetic, done relative to it, is the same wherever the map's root stands.</summary>
        public Vector3 origin;
        /// <summary>Physical heads: 0 on mount_l, 1 on mount_r of the cabinet; 2, 3 on the plate's. Each one's aim (world) and beam.</summary>
        public readonly Vector3[] aim = new Vector3[4];
        public readonly int[] beamOf = new int[4];
        public int heads;
        /// <summary>The chunk the unit hangs in (its cell's).</summary>
        public GridCoord chunk;
        /// <summary>Tools: where each head's trunnion is (world).</summary>
        public readonly Vector3[] pivot = new Vector3[4];

        /// <summary>As new Plan { key = key } makes it: every field, the mounts and both beams (a pooled plan, reused).</summary>
        public void Clear(FrontRoomsLampCircuits.Key key)
        {
            this.key = key;
            ok = false;
            outcome = Outcome.Pending;
            note = "";
            cells = 0;
            openingPoint = inward = Vector3.zero;
            openingWidth = 0f;
            openingKind = EdgeKind.Wall;
            hasOpening = false;
            unit.Clear();
            plate.Clear();
            hasPlate = false;
            beams[0].Clear();
            beams[1].Clear();
            beamCount = 0;
            headsOnly = relaxed = plateByOldRule = false;
            litLamps = pruned = evaluated = 0;
            origin = Vector3.zero;
            heads = 0;
            chunk = default;
            for (var i = 0; i < 4; i++)
            {
                aim[i] = Vector3.zero;
                beamOf[i] = 0;
                pivot[i] = Vector3.zero;
            }
        }
    }

    /// <summary>A circuit's cells and the plan's sets stay under this many (the largest circuit, the station's, a few dozen; a set of
    /// faces tried holds four a cell): the scratch makes its lists and sets this big once, so no plan grows them.</summary>
    public const int ScratchCells = 256;

    /// <summary>Reused lists and tables (one plan at a time per scratch: a sliced plan keeps its scratch until it is done; nothing
    /// here runs per frame). Smooth step: the plan's worker loops (Job) are the scratch's, made once (Prepare, or the first Begin).</summary>
    public sealed class Scratch
    {
        internal readonly List<GridCoord> cells = new List<GridCoord>(ScratchCells), part = new List<GridCoord>(ScratchCells), best = new List<GridCoord>(ScratchCells), queue = new List<GridCoord>(ScratchCells);
        internal readonly HashSet<GridCoord> set = new HashSet<GridCoord>(ScratchCells), reached = new HashSet<GridCoord>(ScratchCells), seen = new HashSet<GridCoord>(ScratchCells), partSet = new HashSet<GridCoord>(ScratchCells);
        internal readonly HashSet<GridCoord> oldReached = new HashSet<GridCoord>(ScratchCells);
        internal readonly FrontRoomsTrofferKit.LiveLamp[] lamps = new FrontRoomsTrofferKit.LiveLamp[24];
        /// <summary>Tools and tests: the plan's note and the mounts' reasons as strings (on by default). The look's own plans leave it
        /// off: a string is an allocation, and an allocation inside a slice is where the collector's work lands.</summary>
        public bool Notes = true;
        /// <summary>The plan's worker loops (made once; again after a plan left part way or one that threw).</summary>
        internal Job job;
        /// <summary>Tools: how many times this scratch's loops were made (1 in a run that never drops a plan part way).</summary>
        public int LoopsMade { get; internal set; }
        /// <summary>Makes the worker loops now (the warm-up), so the first plan allocates nothing.</summary>
        public void Prepare()
        {
            if (job != null) return;
            job = new Job(this);
            LoopsMade++;
        }
        // the requests the loops read (one plan at a time): the plan's ...
        internal FrontRoomsMapWorld map;
        internal FrontRoomsLampCircuits circuits;
        internal FrontRoomsLampCircuits.Key key;
        internal Plan plan;
        // ... PlaceMount's ...
        internal FrontRoomsLampCircuits.Key pmKey;
        internal HashSet<GridCoord> pmSet;
        internal List<GridCoord> pmCells;
        internal bool pmHasOpening;
        internal Vector3 pmPoint, pmInward;
        internal float pmWidth;
        internal EdgeKind pmKind;
        internal GridCoord pmC0;
        internal Mount pmMount;
        internal Part pmPart;
        // ... SolvePair's, Solve's, Fill's, TryPlate's, SolveOne's, FarWall's, Light's
        internal HashSet<GridCoord> spSet;
        internal Mount spMount;
        internal Plan spPlan;
        internal Vector3 svPivot, svWalk;
        internal float svFloorY, svYawLo, svYawHi, svNormal, svPitchMax;
        internal Rect svTest;
        internal Beam svOther;
        internal HashSet<GridCoord> flSet;
        internal Beam flBeam;
        internal Cand flCand;
        internal float flFloorY;
        internal Vector3 flWalk, flO;
        internal Rect flRect, flTest;
        internal int flWalkCells, flWidthCells;
        internal ZoneInfo flZone;
        internal Plan tpPlan;
        internal HashSet<GridCoord> soSet;
        internal Mount soMount;
        internal Beam soInto;
        internal HashSet<GridCoord> fwPart;
        internal List<GridCoord> fwCells;
        internal Vector3 fwFrom;
        internal Mount fwMount;
        internal Plan lgPlan;
        /// <summary>The remote plate's two pairs, each aimed as one beam (the build step made a Plan for each).</summary>
        internal readonly Beam pairUnit = new Beam(), pairPlate = new Beam();

        internal void AskMount(FrontRoomsLampCircuits.Key key, HashSet<GridCoord> set, List<GridCoord> cells, bool hasOpening, Vector3 point, Vector3 inward, float width, EdgeKind kind, GridCoord c0, Mount m, Part part)
        {
            pmKey = key; pmSet = set; pmCells = cells; pmHasOpening = hasOpening; pmPoint = point; pmInward = inward; pmWidth = width; pmKind = kind; pmC0 = c0; pmMount = m; pmPart = part;
        }

        internal void AskSolve(Vector3 pivot, float floorY, Vector3 walk, Rect test, float yawLo, float yawHi, Beam other, float normal, float pitchMax)
        {
            svPivot = pivot; svFloorY = floorY; svWalk = walk; svTest = test; svYawLo = yawLo; svYawHi = yawHi; svOther = other; svNormal = normal; svPitchMax = pitchMax;
        }

        internal void AskFill(HashSet<GridCoord> set, Beam b, Cand c, float floorY, Vector3 walk, Rect rect, Rect test, int walkCells, int widthCells, ZoneInfo zone, Vector3 o)
        {
            flSet = set; flBeam = b; flCand = c; flFloorY = floorY; flWalk = walk; flRect = rect; flTest = test; flWalkCells = walkCells; flWidthCells = widthCells; flZone = zone; flO = o;
        }

        internal void AskFar(HashSet<GridCoord> part, List<GridCoord> cells, Vector3 from, Mount m)
        {
            fwPart = part; fwCells = cells; fwFrom = from; fwMount = m;
        }
        /// <summary>The plan being made's frame (Plan.origin) and the cell at its origin (the circuit's first cell).</summary>
        internal Vector3 origin;
        internal GridCoord originCell;
        /// <summary>The slice's end (Stopwatch ticks; long.MaxValue: no end) and the job's results between its parts.</summary>
        internal long deadline = long.MaxValue;
        internal Cand cand;
        internal bool pairOk, oneOk, mountOk;
        internal string mountWhy = "";
        internal int pruned, evaluated;
        /// <summary>Tools: the plans made with this scratch are timed by part into this table (null: none; the default).</summary>
        public CostTable Cost { get => cost; set => cost = value; }
        internal CostTable cost;
        /// <summary>The cost table's clock: the last check (Stopwatch ticks) and the work since the tune step's last check (ms); its
        /// allocation meter's reading at the last check (CostTable.AllocMeterForTools).</summary>
        internal long mark, allocMark;
        internal float tuneAcc;
        /// <summary>A candidate's 81 score samples (computed once, read twice).</summary>
        internal readonly float[] samples = new float[ScoreSamples * ScoreSamples];
        // the lit floor: the edge table over a window of cells (east and north edge of each), the lamps, each beam's grid
        internal int wx0, wy0, ww, wh;
        internal readonly byte[] eK = new byte[LitWindowMax * LitWindowMax], nK = new byte[LitWindowMax * LitWindowMax];
        internal readonly float[] eLo = new float[LitWindowMax * LitWindowMax], eHi = new float[LitWindowMax * LitWindowMax], eHead = new float[LitWindowMax * LitWindowMax], eSill = new float[LitWindowMax * LitWindowMax];
        internal readonly float[] nLo = new float[LitWindowMax * LitWindowMax], nHi = new float[LitWindowMax * LitWindowMax], nHead = new float[LitWindowMax * LitWindowMax], nSill = new float[LitWindowMax * LitWindowMax];
        internal readonly bool[] reservedCell = new bool[LitWindowMax * LitWindowMax];
        internal int lampCount;
        internal readonly float[] lampX = new float[LampMax], lampY = new float[LampMax], lampZ = new float[LampMax], lampI = new float[LampMax], lampR2 = new float[LampMax];
        internal readonly int[] lampCx = new int[LampMax], lampCy = new int[LampMax];
        internal readonly float[][] litGrid = { new float[LitGrid * LitGrid], new float[LitGrid * LitGrid] };
        internal readonly float[] fineA = new float[PeakSamples * PeakSamples], fineB = new float[PeakSamples * PeakSamples];
    }

    // ---------------------------------------------------------------- the job (time-sliced)
    /// <summary>
    /// A plan being made a slice at a time: Step runs it until the plan is made or the budget (wall clock) is spent, then returns;
    /// the next Step goes on where it stopped. The work and its order never depend on the budget, so the plan is the one Make gives
    /// (FrontRoomsShedLookTests S4 checks it). The mount is chosen in the first slice (the colliders as they stand then).
    /// Smooth step: one job a scratch, its worker loops made once (each never ends: a request in, the body, DoneMark out), so a
    /// plan allocates nothing; Begin hands it the next plan.
    /// </summary>
    public sealed class Job
    {
        /// <summary>The plan being made (the caller's: Begin's into).</summary>
        public Plan plan { get; private set; }
        readonly Scratch s;
        internal readonly IEnumerator run, mount, pair, solve, fill, plate, one, far, light;
        bool started, broken;
        public bool Done { get; private set; }
        public int Slices { get; private set; }
        public float TotalMs { get; private set; }
        public float MaxSliceMs { get; private set; }
        /// <summary>The last Step's own time (ms).</summary>
        public float LastSliceMs { get; private set; }

        internal Job(Scratch s)
        {
            this.s = s;
            run = RunLoop(s);
            mount = PlaceMountLoop(s);
            pair = SolvePairLoop(s);
            solve = SolveLoop(s);
            fill = FillLoop(s);
            plate = TryPlateLoop(s);
            one = SolveOneLoop(s);
            far = FarWallLoop(s);
            light = LightLoop(s);
        }

        /// <summary>Its loops wait at the top of a plan: never started, or the last plan made to its end without a throw.</summary>
        internal bool Ready => !broken && (!started || Done);

        internal void Start(Plan p)
        {
            plan = p;
            started = true;
            Done = false;
            Slices = 0;
            TotalMs = MaxSliceMs = LastSliceMs = 0f;
        }

        /// <summary>Works on the plan for at most about budgetMs (PositiveInfinity: to the end); true while some remains.</summary>
        public bool Step(float budgetMs)
        {
            if (Done) return false;
            var t0 = System.Diagnostics.Stopwatch.GetTimestamp();
            s.deadline = float.IsInfinity(budgetMs) || float.IsNaN(budgetMs) ? long.MaxValue : t0 + (long)(System.Math.Max(0.0, budgetMs) * System.Diagnostics.Stopwatch.Frequency / 1000.0);
            s.mark = t0;
            if (s.cost != null && CostTable.AllocMeterForTools != null) s.allocMark = CostTable.AllocMeterForTools();
            var more = false;
            var clean = false;
            try
            {
                // the run loop never ends: its plan's end is a DoneMark
                run.MoveNext();
                more = !ReferenceEquals(run.Current, DoneMark);
                clean = true;
            }
            finally
            {
                // a throw leaves every loop dead: the next Begin makes them again
                if (!clean) broken = true;
                var t1 = System.Diagnostics.Stopwatch.GetTimestamp();
                var ms = (float)((t1 - t0) * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
                Slices++;
                TotalMs += ms;
                LastSliceMs = ms;
                if (ms > MaxSliceMs) MaxSliceMs = ms;
                s.deadline = long.MaxValue;
                if (!more)
                {
                    Done = true;
                    // the plan's last stretch, from its last check to its end
                    if (s.cost != null) s.cost.Mark(s, Part.End, true, t1);
                }
            }
            return more;
        }
    }

    /// <summary>What a worker loop yields at its request's end (a slice's end yields null).</summary>
    static readonly object DoneMark = new object();

    // One step of a worker loop: true while its request is not done (the caller yields a slice's end).
    static bool Next(IEnumerator loop)
    {
        loop.MoveNext();
        return !ReferenceEquals(loop.Current, DoneMark);
    }

    // The slice is spent. part: the work the check ends (the cost table's); tune: a check the tune step's plan had too.
    static bool Due(Scratch s, Part part, bool tune)
    {
        if (s.cost == null) return s.deadline != long.MaxValue && System.Diagnostics.Stopwatch.GetTimestamp() >= s.deadline;
        var now = System.Diagnostics.Stopwatch.GetTimestamp();
        s.cost.Mark(s, part, tune, now);
        return s.deadline != long.MaxValue && now >= s.deadline;
    }

    // ---------------------------------------------------------------- the cost by part (tools)
    /// <summary>A plan's parts, for the cost table: Start (eligibility, the opening), Mount (the cabinet's mount search), Walks (the
    /// walks from a mount and their rectangles), Solve (the candidates), Fill (a chosen candidate into its beam: the sunken-floor
    /// cut and the fine peak), Plate (the plate's reach and the parts it leaves), PlateMount (the plate's mount search), Reserved,
    /// Edges, Lamps (the lit floor's window: its cells, its edges, its lamps), LitGrid (the lit floor at each beam's grid points),
    /// Peak (each beam's core peak), Share (both heads where their pools meet), End (from the last check to the plan's end).</summary>
    public enum Part { Start, Mount, Walks, Solve, Fill, Plate, PlateMount, Reserved, Edges, Lamps, LitGrid, Peak, Share, End }
    public const int PartCount = (int)Part.End + 1;

    /// <summary>
    /// Tools (the captures and the tests): where a plan's time goes. A stretch is the work between two deadline checks, which no
    /// slice can cut short; each is put to the part whose check ends it (every part ends on a check of its own). MaxMs, SumMs and
    /// Stretches per part; TuneMaxMs: the longest stretch had only the tune step's checks been there (capture run 3's package), the
    /// same work timed, the time between slices left out; Bins: every stretch by its length in BinMs steps (the last bin: longer),
    /// so a long one the code did not cause (the machine took the thread) shows as a lone outlier.
    /// </summary>
    public sealed class CostTable
    {
        public const float BinMs = .05f;
        public readonly float[] MaxMs = new float[PartCount], TuneMaxMs = new float[PartCount];
        public readonly double[] SumMs = new double[PartCount];
        public readonly int[] Stretches = new int[PartCount];
        public readonly int[] Bins = new int[40];
        /// <summary>Smooth step: the managed bytes each part allocated (while AllocMeterForTools is set; the stretch a part's check
        /// ends is put to it, as the time).</summary>
        public readonly long[] AllocBytes = new long[PartCount];
        /// <summary>Tools: a meter of the managed bytes allocated so far (the profiler's "GC Allocated In Frame" counter in the tests and
        /// the capture: Mono's per-thread counter reads 0 in this Unity, probe of 12-11 14:24); null, no allocation column.</summary>
        public static System.Func<long> AllocMeterForTools;

        public void Clear()
        {
            for (var i = 0; i < PartCount; i++)
            {
                MaxMs[i] = TuneMaxMs[i] = 0f;
                SumMs[i] = 0.0;
                Stretches[i] = 0;
                AllocBytes[i] = 0;
            }
            for (var i = 0; i < Bins.Length; i++) Bins[i] = 0;
        }

        internal void Mark(Scratch s, Part part, bool tune, long now)
        {
            var ms = (float)((now - s.mark) * 1000.0 / System.Diagnostics.Stopwatch.Frequency);
            s.mark = now;
            var p = (int)part;
            if (ms > MaxMs[p]) MaxMs[p] = ms;
            SumMs[p] += ms;
            Stretches[p]++;
            Bins[Mathf.Clamp((int)(ms / BinMs), 0, Bins.Length - 1)]++;
            var meter = AllocMeterForTools;
            if (meter != null)
            {
                var b = meter();
                // from the last check, or the slice's start (Job.Step reads the meter there); the frame counter only grows in a slice
                if (b > s.allocMark) AllocBytes[p] += b - s.allocMark;
                s.allocMark = b;
            }
            s.tuneAcc += ms;
            if (!tune) return;
            if (s.tuneAcc > TuneMaxMs[p]) TuneMaxMs[p] = s.tuneAcc;
            s.tuneAcc = 0f;
        }
    }

    /// <summary>A cell's centre in the plan's frame: exact (both terms are whole multiples of 1.5 m).</summary>
    static Vector3 Local(FrontRoomsMapWorld map, GridCoord cell, Vector3 origin)
    {
        var p = map.CellCenter(cell);
        return new Vector3(p.x - origin.x, p.y, p.z - origin.z);
    }

    /// <summary>A world point brought into the plan's frame on a 1/1024 m grid: an arch's centre carries its root's rounding, which
    /// differs from one map root to another; the grid takes it out.</summary>
    static Vector3 Snap(Vector3 worldPoint, Vector3 origin)
    {
        const float G = 1024f;
        return new Vector3(Mathf.Round((worldPoint.x - origin.x) * G) / G, Mathf.Round(worldPoint.y * G) / G, Mathf.Round((worldPoint.z - origin.z) * G) / G);
    }

    static Rect Shift(Rect r, Vector3 o) => Rect.MinMaxRect(r.xMin + o.x, r.yMin + o.z, r.xMax + o.x, r.yMax + o.z);

    static readonly GridCoord[] Steps = { new GridCoord(1, 0), new GridCoord(-1, 0), new GridCoord(0, 1), new GridCoord(0, -1) };

    // ---------------------------------------------------------------- eligibility
    /// <summary>
    /// The cells of the circuit that would go dark (FrontRoomsTerritoryLamps' rule, from the map's public getters) into
    /// <paramref name="into"/>; false when the circuit never sheds (a room or the station holding a cell that never sheds, or
    /// FragmentCells cells or fewer left).
    /// </summary>
    public static bool Sheddable(FrontRoomsMapWorld map, FrontRoomsLampCircuits circuits, FrontRoomsLampCircuits.Key key, List<GridCoord> into, List<GridCoord> scratch)
    {
        into.Clear();
        if (map == null || circuits == null || !key.Valid || map.Cache == null) return false;
        circuits.CellsOf(key, scratch);
        var whole = key.kind != FrontRoomsLampCircuits.Kind.Block;
        for (var i = 0; i < scratch.Count; i++)
        {
            var c = scratch[i];
            if (!NeverSheds(map, c)) { into.Add(c); continue; }
            if (!whole) continue;
            into.Clear();
            return false;
        }
        return into.Count > FrontRoomsLampCircuits.FragmentCells;
    }

    /// <summary>FrontRoomsTerritoryLamps' cells that never shed: the start area, X and pools, the EXIT's 5 x 5, a Run! room.</summary>
    public static bool NeverSheds(FrontRoomsMapWorld map, GridCoord cell) => map.IsReserved(cell) || map.InExitApproach(cell) || map.RunRoomAt(cell) != null;

    // ---------------------------------------------------------------- the plan
    /// <summary>
    /// The unit for a circuit, or a plan with ok false (and its outcome; its note while the scratch's Notes is on) when it gets none.
    /// Reads the map's edges, its colliders (Physics.CheckBox) and the live lamps as they stand: call it once the circuit's chunk is
    /// built. The whole plan at once (tools, tests); the look makes it a slice a frame (Begin, Job.Step): the same plan.
    /// </summary>
    public static Plan Make(FrontRoomsMapWorld map, FrontRoomsLampCircuits circuits, FrontRoomsLampCircuits.Key key, Scratch s) => Make(map, circuits, key, s, null);

    /// <summary>Make into a caller's plan (cleared first; null: a new one).</summary>
    public static Plan Make(FrontRoomsMapWorld map, FrontRoomsLampCircuits circuits, FrontRoomsLampCircuits.Key key, Scratch s, Plan into)
    {
        var job = Begin(map, circuits, key, s, into);
        while (job.Step(float.PositiveInfinity)) { }
        return job.plan;
    }

    /// <summary>A plan to be made a slice at a time (Job.Step), into a new plan. The scratch is the job's until it is done.</summary>
    public static Job Begin(FrontRoomsMapWorld map, FrontRoomsLampCircuits circuits, FrontRoomsLampCircuits.Key key, Scratch s) => Begin(map, circuits, key, s, null);

    /// <summary>
    /// A plan to be made a slice at a time (Job.Step) into <paramref name="into"/> (cleared: as a new plan; null: a new one). The
    /// scratch's job is handed the plan: nothing is allocated once the scratch is prepared and into is the caller's. A job the
    /// caller left part way (or one that threw) has its loops made again here.
    /// </summary>
    public static Job Begin(FrontRoomsMapWorld map, FrontRoomsLampCircuits circuits, FrontRoomsLampCircuits.Key key, Scratch s, Plan into)
    {
        if (s == null) s = new Scratch();
        var plan = into ?? new Plan();
        plan.Clear(key);
        if (s.job == null || !s.job.Ready)
        {
            s.job = new Job(s);
            s.LoopsMade++;
        }
        s.map = map;
        s.circuits = circuits;
        s.key = key;
        s.plan = plan;
        s.deadline = long.MaxValue;
        s.job.Start(plan);
        return s.job;
    }

    /// <summary>Tools: the plan's note as Make writes it with Notes on, from its fields (a plan made with Notes off has none: the
    /// harness's plan lines; a failed mount's reason is not kept).</summary>
    public static string NoteOf(Plan plan)
    {
        if (plan == null) return "";
        if (plan.note.Length > 0) return plan.note;
        switch (plan.outcome)
        {
            case Outcome.NeverSheds: return "never sheds";
            case Outcome.NoMount: return "no mount";
            case Outcome.Unit:
                if (plan.headsOnly) return plan.unit.kind + " at " + plan.unit.cell + ", heads lit, no beam: no inscribed cone fits on any walk from the mount";
                return plan.unit.kind + " at " + plan.unit.cell + (plan.hasPlate ? ", plate " + plan.plate.kind + " at " + plan.plate.cell : "") + ", " + plan.beamCount + " beam(s)"
                    + (plan.relaxed ? " (steeper, wider grid)" : "");
            default: return "";
        }
    }

    // The plan's worker loop (Run as it was, inside for (;;): its request is the scratch's map, circuits, key and plan; its end a
    // DoneMark; every early end a goto Done). Notes on: the note as before; off: no string (the outcome says it).
    static IEnumerator RunLoop(Scratch s)
    {
        for (;;)
        {
            var map = s.map;
            var circuits = s.circuits;
            var key = s.key;
            var plan = s.plan;
            s.pruned = 0;
            s.evaluated = 0;
            s.tuneAcc = 0f;
            if (!Sheddable(map, circuits, key, s.cells, s.part))
            {
                plan.outcome = Outcome.NeverSheds;
                plan.note = "never sheds";
                goto Done;
            }
            plan.cells = s.cells.Count;
            s.set.Clear();
            for (var i = 0; i < s.cells.Count; i++) s.set.Add(s.cells[i]);
            // The plan's frame: every position below is worked out relative to it (world = origin + local).
            var o = map.CellCenter(s.cells[0]);
            o.y = 0f;
            s.origin = o;
            s.originCell = s.cells[0];
            plan.origin = o;
            if (Due(s, Part.Start, false)) yield return null;

            // The opening (关卡设计's MainOpening) and its kind as built.
            plan.hasOpening = circuits.MainOpening(key, out var point, out var inward, out var width);
            var pointL = Vector3.zero;
            if (plan.hasOpening)
            {
                plan.openingPoint = point;
                plan.inward = inward;
                plan.openingWidth = width;
                pointL = Snap(point, o);
                var inner = map.CellOf(point + inward * .75f);
                var outer = map.CellOf(point - inward * .75f);
                plan.openingKind = map.EffectiveEdge(inner, outer);
            }
            var c0 = plan.hasOpening ? NearestCell(map, s.cells, pointL + inward * 1.5f, o) : s.cells[0];
            if (Due(s, Part.Start, false)) yield return null;
            // The mount, a check between its candidates.
            s.AskMount(key, s.set, s.cells, plan.hasOpening, pointL, inward, width, plan.openingKind, c0, plan.unit, Part.Mount);
            while (Next(s.job.mount)) yield return null;
            if (!s.mountOk)
            {
                plan.outcome = Outcome.NoMount;
                if (s.Notes) plan.note = "no mount: " + s.mountWhy;
                goto Done;
            }
            plan.chunk = MapGrid.ChunkOf(plan.unit.cell);
            if (Due(s, Part.Mount, true)) yield return null;

            // The heads: two walks from the unit's cell; none inscribed anywhere: the heads lit, no beam.
            s.spSet = s.set;
            s.spMount = plan.unit;
            s.spPlan = plan;
            while (Next(s.job.pair)) yield return null;
            if (!s.pairOk)
            {
                HeadsOnly(plan);
                plan.ok = true;
                plan.outcome = Outcome.Unit;
                plan.pruned = s.pruned;
                plan.evaluated = s.evaluated;
                if (s.Notes) plan.note = plan.unit.kind + " at " + plan.unit.cell + ", heads lit, no beam: no inscribed cone fits on any walk from the mount";
                goto Done;
            }

            // The remote plate, for a large part of the circuit the heads cannot reach.
            s.tpPlan = plan;
            while (Next(s.job.plate)) yield return null;
            // The intensities, from the floor the heads light as the map's lamps light it in normal power.
            s.lgPlan = plan;
            while (Next(s.job.light)) yield return null;
            plan.ok = true;
            plan.outcome = Outcome.Unit;
            plan.pruned = s.pruned;
            plan.evaluated = s.evaluated;
            if (s.Notes)
                plan.note = plan.unit.kind + " at " + plan.unit.cell + (plan.hasPlate ? ", plate " + plan.plate.kind + " at " + plan.plate.cell : "") + ", " + plan.beamCount + " beam(s)"
                    + (plan.relaxed ? " (steeper, wider grid)" : "");
        Done:
            yield return DoneMark;
        }
    }

    // The cabinet with its heads lit and no beam: both heads aimed down at HeadsOnlyPitch, 15 deg either side of the inward (their
    // lenses glow; there is no light and no cone).
    static void HeadsOnly(Plan plan)
    {
        var m = plan.unit;
        plan.headsOnly = true;
        plan.relaxed = false;
        plan.hasPlate = false;
        plan.beamCount = 0;
        plan.heads = 2;
        var yaw = YawOf(m.Inward);
        Basis(yaw + 15f, HeadsOnlyPitch, out var fl, out _, out _);
        Basis(yaw - 15f, HeadsOnlyPitch, out var fr, out _, out _);
        plan.pivot[0] = m.Pivot(MountL);
        plan.pivot[1] = m.Pivot(MountR);
        plan.aim[0] = fl;
        plan.aim[1] = fr;
        plan.beamOf[0] = plan.beamOf[1] = 0;
    }

    static GridCoord NearestCell(FrontRoomsMapWorld map, List<GridCoord> cells, Vector3 pLocal, Vector3 o)
    {
        var best = cells[0];
        var bestD = float.MaxValue;
        for (var i = 0; i < cells.Count; i++)
        {
            var c = Local(map, cells[i], o);
            var d = (c.x - pLocal.x) * (c.x - pLocal.x) + (c.z - pLocal.z) * (c.z - pLocal.z);
            if (d < bestD - 1e-6f) { bestD = d; best = cells[i]; }
        }
        return best;
    }

    // ---------------------------------------------------------------- mounts
    static float CeilingAt(FrontRoomsMapWorld map, GridCoord cell) => MapGrid.CeilingHeight(map.ZoneOf(cell).height);
    static bool LowAt(FrontRoomsMapWorld map, GridCoord cell) => map.ZoneOf(cell).height == ZoneHeight.Low;

    // point (the opening's centre) and every root here are in the plan's frame (s.origin); TryMount asks the map in world. Sliced
    // (polish step): a check after each candidate (part: the cabinet's Mount or the plate's PlateMount); the answer in s.mountOk and
    // s.mountWhy (why the last candidate failed, or "no wall face").
    // Smooth step: a worker loop (PlaceMount's body as it was, inside for (;;); its request from Scratch.AskMount; every early end a
    // goto Done).
    static IEnumerator PlaceMountLoop(Scratch s)
    {
        for (;;)
        {
            var map = s.map;
            var key = s.pmKey;
            var set = s.pmSet;
            var cells = s.pmCells;
            var hasOpening = s.pmHasOpening;
            var point = s.pmPoint;
            var inward = s.pmInward;
            var width = s.pmWidth;
            var kind = s.pmKind;
            var c0 = s.pmC0;
            var m = s.pmMount;
            var part = s.pmPart;
            s.mountOk = false;
            s.mountWhy = "";
            var why = "";
            var o = s.origin;
            var floorY = map.CellCenter(c0).y;
            var low = LowAt(map, c0);
            var along = new Vector3(inward.z, 0f, -inward.x);
            if (hasOpening)
            {
                // 1. Over the opening (a door or an arch; never the station's reception doors, whose head is 2.438 m).
                if ((kind == EdgeKind.Door || kind == EdgeKind.Arch) && key.kind != FrontRoomsLampCircuits.Kind.Station)
                {
                    var head = kind == EdgeKind.Door ? ModuleUnits.DoorHeight : ModuleUnits.ArchTop;
                    var baseY = head + OverTrim + OverGap;
                    var root = Flat(point, floorY + baseY) + inward * (ModuleUnits.WallHalf + WallGap);
                    if (TryMount(map, set, root, inward, floorY, baseY, MountKind.OverOpening, c0, m, s, ref why)) { s.mountOk = true; goto Done; }
                    if (Due(s, part, false)) yield return null;
                }
                // 2. Beside it, on the side with the longer wall run.
                if (kind == EdgeKind.Door || kind == EdgeKind.Arch)
                {
                    var baseY = (low ? BesideCentreLow : BesideCentre) - CabinetHalfHeight;
                    var offset = low && kind == EdgeKind.Door ? LowDoorOffset : BesideOffset;
                    var need = offset + BoxHalfWidth;
                    var plus = WallRun(map, set, c0, point, inward, along, width, 1f, o);
                    var minus = WallRun(map, set, c0, point, inward, along, width, -1f, o);
                    float first = plus >= minus ? 1f : -1f;
                    if (Mathf.Abs(plus - minus) < 1e-3f)
                        first = RunLength(map, set, c0, StepOf(along), false) >= RunLength(map, set, c0, StepOf(-along), false) ? 1f : -1f;
                    for (var k = 0; k < 2; k++)
                    {
                        var side = k == 0 ? first : -first;
                        if ((side > 0f ? plus : minus) < need) continue;
                        var root = Flat(point, floorY + baseY) + along * (side * (width * .5f + offset)) + inward * (ModuleUnits.WallHalf + WallGap);
                        if (TryMount(map, set, root, inward, floorY, baseY, MountKind.BesideOpening, c0, m, s, ref why)) { s.mountOk = true; goto Done; }
                        if (Due(s, part, false)) yield return null;
                    }
                }
                // 3. An open run: the wall that continues its line past either end, else a side wall of its cell.
                if (kind == EdgeKind.Open)
                {
                    var baseY = (low ? BesideCentreLow : BesideCentre) - CabinetHalfHeight;
                    for (var k = 0; k < 2; k++)
                    {
                        var side = k == 0 ? 1f : -1f;
                        var end = point + along * (side * width * .5f);
                        var nextInner = map.CellOf(o + end + along * (side * 1.5f) + inward * 1.5f);
                        var nextOuter = map.CellOf(o + end + along * (side * 1.5f) - inward * 1.5f);
                        if (!set.Contains(nextInner) || map.EffectiveEdge(nextInner, nextOuter) != EdgeKind.Wall) continue;
                        var root = Flat(end, floorY + baseY) + along * (side * BesideOffset) + inward * (ModuleUnits.WallHalf + WallGap);
                        if (TryMount(map, set, root, inward, floorY, baseY, MountKind.OpenRunEnd, nextInner, m, s, ref why)) { s.mountOk = true; goto Done; }
                        if (Due(s, part, false)) yield return null;
                    }
                    for (var k = 0; k < 2; k++)
                    {
                        var side = k == 0 ? 1f : -1f;
                        var step = StepOf(along * side);
                        if (map.EffectiveEdge(c0, c0 + step) != EdgeKind.Wall) continue;
                        var centre = Local(map, c0, o);
                        // the side wall's inner face, SideWallIn from the opening's line, facing back into the cell
                        var onLine = centre - inward * Vector3.Dot(centre - point, inward);
                        var face = onLine + inward * SideWallIn + along * (side * (MapGrid.CellSize * .5f - ModuleUnits.WallHalf - WallGap));
                        var root = Flat(face, floorY + baseY);
                        if (TryMount(map, set, root, -along * side, floorY, baseY, MountKind.SideWall, c0, m, s, ref why)) { s.mountOk = true; goto Done; }
                        if (Due(s, part, false)) yield return null;
                    }
                }
            }
            // 4. The fallback: the circuit's wall faces nearest its centre (a few tried), facing into their cells.
            {
                var centre = Vector3.zero;
                for (var i = 0; i < cells.Count; i++) centre += Local(map, cells[i], o);
                centre /= Mathf.Max(1, cells.Count);
                var tried = 0;
                var used = s.seen;
                used.Clear();
                while (tried < 8)
                {
                    var found = false;
                    var bestD = float.MaxValue;
                    var bestCell = default(GridCoord);
                    var bestStep = default(GridCoord);
                    for (var i = 0; i < cells.Count; i++)
                    {
                        var c = cells[i];
                        for (var k = 0; k < 4; k++)
                        {
                            var n = c + Steps[k];
                            if (map.EffectiveEdge(c, n) != EdgeKind.Wall) continue;
                            if (used.Contains(new GridCoord(c.x * 8 + k, c.y))) continue;
                            var mid = Local(map, c, o) + new Vector3(Steps[k].x, 0f, Steps[k].y) * (MapGrid.CellSize * .5f);
                            var d = (mid - centre).sqrMagnitude;
                            if (d < bestD - 1e-6f) { bestD = d; bestCell = c; bestStep = Steps[k]; found = true; }
                        }
                    }
                    if (!found) break;
                    tried++;
                    var kk = System.Array.IndexOf(Steps, bestStep);
                    used.Add(new GridCoord(bestCell.x * 8 + kk, bestCell.y));
                    var dirOut = new Vector3(bestStep.x, 0f, bestStep.y);
                    var cLow = LowAt(map, bestCell);
                    var baseY = (cLow ? BesideCentreLow : BesideCentre) - CabinetHalfHeight;
                    var cy = map.CellCenter(bestCell).y;
                    var root = Flat(Local(map, bestCell, o) + dirOut * (MapGrid.CellSize * .5f - ModuleUnits.WallHalf - WallGap), cy + baseY);
                    if (TryMount(map, set, root, -dirOut, cy, baseY, MountKind.Fallback, bestCell, m, s, ref why)) { s.mountOk = true; goto Done; }
                    if (Due(s, part, false)) yield return null;
                }
            }
            if (why.Length == 0) why = "no wall face";
            s.mountWhy = why;
        Done:
            yield return DoneMark;
        }
    }

    static Vector3 Flat(Vector3 p, float y) => new Vector3(p.x, y, p.z);

    static GridCoord StepOf(Vector3 dir) =>
        Mathf.Abs(dir.x) >= Mathf.Abs(dir.z) ? new GridCoord(dir.x >= 0f ? 1 : -1, 0) : new GridCoord(0, dir.z >= 0f ? 1 : -1);

    // The wall's length past the opening's edge on one side along its line (within the opening's cell, and the next cell's when
    // the wall goes on there inside the circuit), less a perpendicular wall's half thickness where it ends at a corner.
    static float WallRun(FrontRoomsMapWorld map, HashSet<GridCoord> set, GridCoord c0, Vector3 point, Vector3 inward, Vector3 along, float width, float side, Vector3 o)
    {
        var centre = Local(map, c0, o);
        var edgeAt = Vector3.Dot(point - centre, along) + side * width * .5f;
        var run = MapGrid.CellSize * .5f - side * edgeAt;
        var step = StepOf(along * side);
        var outStep = StepOf(-inward);
        var next = c0 + step;
        if (set.Contains(next) && map.EffectiveEdge(c0, next) != EdgeKind.Wall && map.EffectiveEdge(next, next + outStep) == EdgeKind.Wall)
        {
            run += MapGrid.CellSize;
            var after = next + step;
            if (map.EffectiveEdge(next, after) == EdgeKind.Wall) run -= ModuleUnits.WallHalf;
        }
        else if (map.EffectiveEdge(c0, next) == EdgeKind.Wall) run -= ModuleUnits.WallHalf;
        return run;
    }

    // One candidate: its heads under the ceiling, its box inside the circuit, clear of live lamps and of every collider. root: in the
    // plan's frame (s.origin); the map, the lamps and the physics are asked in world (origin + local).
    static bool TryMount(FrontRoomsMapWorld map, HashSet<GridCoord> set, Vector3 root, Vector3 inward, float floorY, float baseY, MountKind kind, GridCoord cell, Mount m, Scratch s, ref string why)
    {
        var o = s.origin;
        inward.y = 0f;
        inward.Normalize();
        var own = map.CellOf(o + root + inward * .5f);
        // the reasons are strings only while the scratch's Notes is on (the look's own plans: none)
        if (!set.Contains(own)) { if (s.Notes) why = kind + ": outside the circuit"; return false; }
        if (baseY + HeadsTop > CeilingAt(map, own) - CeilingMargin) { if (s.Notes) why = kind + ": under " + CeilingAt(map, own).ToString("0.0") + " m"; return false; }
        var rot = Quaternion.LookRotation(inward, Vector3.up);
        var right = rot * Vector3.right;
        for (var e = -1; e <= 1; e += 2)
        {
            var p = root + right * (e * BoxHalfWidth) + inward * (BoxDepth * .5f);
            if (!set.Contains(map.CellOf(o + p))) { if (s.Notes) why = kind + ": box leaves the circuit"; return false; }
        }
        var local = new Vector3(0f, BoxHeight * .5f - BoxBelow, WallGap + (BoxDepth - WallGap) * .5f);
        var centre = o + root + rot * local;
        var half = new Vector3(BoxHalfWidth, BoxHeight * .5f, (BoxDepth - WallGap) * .5f);
        // live lamps over the box (an Office pendant's end hangs 0.20 m off a north or south wall at 2.30-2.40 m)
        var a = o + root + right * BoxHalfWidth;
        var b = o + root - right * BoxHalfWidth + inward * BoxDepth;
        var boxRect = Rect.MinMaxRect(Mathf.Min(a.x, b.x), Mathf.Min(a.z, b.z), Mathf.Max(a.x, b.x), Mathf.Max(a.z, b.z));
        var top = root.y - BoxBelow + BoxHeight;
        var n = FrontRoomsTrofferKit.LampsNear(centre, LampReach, s.lamps);
        for (var i = 0; i < n; i++)
            if (s.lamps[i].outer.Overlaps(boxRect) && s.lamps[i].bottom < top + LampMargin) { if (s.Notes) why = kind + ": a lamp hangs there"; return false; }
        if (Physics.CheckBox(centre, half, rot, ~0, QueryTriggerInteraction.Ignore)) { if (s.Notes) why = kind + ": a collider is there"; return false; }
        m.kind = kind;
        m.rootLocal = root;
        m.root = o + root;
        m.rotation = rot;
        m.low = LowAt(map, own);
        // the walks start from the cell in front of the unit
        var front = map.CellOf(o + root + inward * 1f);
        m.cell = set.Contains(front) ? front : set.Contains(cell) ? cell : own;
        return true;
    }

    // ---------------------------------------------------------------- walks and rectangles
    /// <summary>Cells from <paramref name="c"/> along <paramref name="step"/> inside the set, joined by Open (or Arch, unless openOnly) edges; c counts.</summary>
    public static int RunLength(FrontRoomsMapWorld map, HashSet<GridCoord> set, GridCoord c, GridCoord step, bool openOnly)
    {
        var n = 1;
        var cur = c;
        for (var guard = 0; guard < 64; guard++)
        {
            var next = cur + step;
            if (!set.Contains(next)) break;
            var e = map.EffectiveEdge(cur, next);
            if (e != EdgeKind.Open && (openOnly || e != EdgeKind.Arch)) break;
            n++;
            cur = next;
        }
        return n;
    }

    /// <summary>The walk's clear rectangle in cells: the run over Open edges, grown sideways while a whole row is in the set and joined by Open edges with no pillar inside.</summary>
    public static RectInt WalkRect(FrontRoomsMapWorld map, HashSet<GridCoord> set, GridCoord c, GridCoord step, int openCells)
    {
        var end = new GridCoord(c.x + step.x * (openCells - 1), c.y + step.y * (openCells - 1));
        var r = new RectInt(Mathf.Min(c.x, end.x), Mathf.Min(c.y, end.y), Mathf.Abs(end.x - c.x) + 1, Mathf.Abs(end.y - c.y) + 1);
        var perp = step.x != 0 ? new GridCoord(0, 1) : new GridCoord(1, 0);
        for (var guard = 0; guard < 16; guard++)
        {
            var grew = false;
            if (CanGrow(map, set, r, perp)) { r = Grow(r, perp); grew = true; }
            var back = new GridCoord(-perp.x, -perp.y);
            if (CanGrow(map, set, r, back)) { r = Grow(r, back); grew = true; }
            if (!grew) break;
        }
        return r;
    }

    static RectInt Grow(RectInt r, GridCoord side)
    {
        if (side.x > 0) return new RectInt(r.xMin, r.yMin, r.width + 1, r.height);
        if (side.x < 0) return new RectInt(r.xMin - 1, r.yMin, r.width + 1, r.height);
        if (side.y > 0) return new RectInt(r.xMin, r.yMin, r.width, r.height + 1);
        return new RectInt(r.xMin, r.yMin - 1, r.width, r.height + 1);
    }

    static bool CanGrow(FrontRoomsMapWorld map, HashSet<GridCoord> set, RectInt r, GridCoord side)
    {
        if (side.x != 0)
        {
            var x = side.x > 0 ? r.xMax : r.xMin - 1;
            var inner = side.x > 0 ? r.xMax - 1 : r.xMin;
            var line = side.x > 0 ? r.xMax : r.xMin;
            for (var y = r.yMin; y < r.yMax; y++)
            {
                var c = new GridCoord(x, y);
                if (!set.Contains(c) || map.EffectiveEdge(c, new GridCoord(inner, y)) != EdgeKind.Open) return false;
                if (y + 1 < r.yMax && map.EffectiveEdge(c, new GridCoord(x, y + 1)) != EdgeKind.Open) return false;
                if (y > r.yMin && Pillar(map, line, y)) return false;
            }
            return true;
        }
        var yy = side.y > 0 ? r.yMax : r.yMin - 1;
        var innerY = side.y > 0 ? r.yMax - 1 : r.yMin;
        var lineY = side.y > 0 ? r.yMax : r.yMin;
        for (var x = r.xMin; x < r.xMax; x++)
        {
            var c = new GridCoord(x, yy);
            if (!set.Contains(c) || map.EffectiveEdge(c, new GridCoord(x, innerY)) != EdgeKind.Open) return false;
            if (x + 1 < r.xMax && map.EffectiveEdge(c, new GridCoord(x + 1, yy)) != EdgeKind.Open) return false;
            if (x > r.xMin && Pillar(map, x, lineY)) return false;
        }
        return true;
    }

    // A column at the corner (cx, cy): the south-west corner of cell (cx, cy), read from its chunk's data (never generates one).
    static bool Pillar(FrontRoomsMapWorld map, int cx, int cy)
    {
        var cell = new GridCoord(cx, cy);
        var chunk = MapGrid.ChunkOf(cell);
        if (map.Cache == null || !map.Cache.TryGetGenerated(chunk, out var data) || data == null || data.pillar == null) return false;
        var o = MapGrid.ChunkOrigin(chunk);
        var i = (cx - o.x) + (cy - o.y) * (MapGrid.ChunkCells + 1);
        return i >= 0 && i < data.pillar.Length && data.pillar[i];
    }

    /// <summary>The rectangle in world XZ, its faces in by the wall's half thickness and the margin.</summary>
    public static Rect WorldRect(FrontRoomsMapWorld map, RectInt r) => LocalRect(map, r, Vector3.zero);

    /// <summary>WorldRect in a plan's frame (world minus origin).</summary>
    static Rect LocalRect(FrontRoomsMapWorld map, RectInt r, Vector3 o)
    {
        var a = Local(map, new GridCoord(r.xMin, r.yMin), o);
        var b = Local(map, new GridCoord(r.xMax - 1, r.yMax - 1), o);
        var h = MapGrid.CellSize * .5f;
        var m = ModuleUnits.WallHalf + RectMargin;
        return Rect.MinMaxRect(a.x - h + m, a.z - h + m, b.x + h - m, b.z + h - m);
    }

    static Rect FarIn(Rect r, GridCoord step)
    {
        if (step.x > 0) return Rect.MinMaxRect(r.xMin, r.yMin, r.xMax - FarMargin, r.yMax);
        if (step.x < 0) return Rect.MinMaxRect(r.xMin + FarMargin, r.yMin, r.xMax, r.yMax);
        if (step.y > 0) return Rect.MinMaxRect(r.xMin, r.yMin, r.xMax, r.yMax - FarMargin);
        return Rect.MinMaxRect(r.xMin, r.yMin + FarMargin, r.xMax, r.yMax);
    }

    // ---------------------------------------------------------------- the cone: geometry
    /// <summary>A head's frame from its yaw (degrees from +Z toward +X) and pitch (degrees under the horizon): forward, right (horizontal), up.</summary>
    public static void Basis(float yawDeg, float pitchDeg, out Vector3 f, out Vector3 u, out Vector3 v)
    {
        float ya = yawDeg * Mathf.Deg2Rad, th = pitchDeg * Mathf.Deg2Rad;
        float cy = Mathf.Cos(ya), sy = Mathf.Sin(ya), ct = Mathf.Cos(th), st = Mathf.Sin(th);
        f = new Vector3(sy * ct, -st, cy * ct);
        u = new Vector3(cy, 0f, -sy);
        v = Vector3.Cross(f, u);
    }

    /// <summary>
    /// The bounds of a cone's floor footprint (an ellipse while every ray reaches the floor), closed form: for x (and z) the extremes
    /// of h (A + B cos p + C sin p) / (D + E cos p + F sin p) over the boundary rays are the roots of
    /// (A - kD)^2 = (B - kE)^2 + (C - kF)^2. False when a ray of the cone does not reach the floor.
    /// </summary>
    public static bool FootBox(Vector3 apex, float h, Vector3 f, Vector3 u, Vector3 v, float aRad, out Vector4 box)
    {
        float c = Mathf.Cos(aRad), s = Mathf.Sin(aRad);
        float D = -c * f.y, E = -s * u.y, F = -s * v.y;
        if (h <= 0f || D <= Mathf.Sqrt(E * E + F * F) + 2e-3f) { box = default; return false; }
        Extremes(c * f.x, s * u.x, s * v.x, D, E, F, out var x0, out var x1);
        Extremes(c * f.z, s * u.z, s * v.z, D, E, F, out var z0, out var z1);
        box = new Vector4(apex.x + h * x0, apex.x + h * x1, apex.z + h * z0, apex.z + h * z1);
        return true;
    }

    static void Extremes(float A, float B, float C, float D, float E, float F, out float k1, out float k2)
    {
        var a2 = D * D - E * E - F * F;
        var a1 = -2f * (A * D - B * E - C * F);
        var a0 = A * A - B * B - C * C;
        var r = Mathf.Sqrt(Mathf.Max(0f, a1 * a1 - 4f * a2 * a0));
        k1 = (-a1 - r) / (2f * a2);
        k2 = (-a1 + r) / (2f * a2);
    }

    static bool Inside(Vector4 box, Rect r) => box.x >= r.xMin && box.y <= r.xMax && box.z >= r.yMin && box.w <= r.yMax;

    // The farthest floor point of the footprint from the apex (16 boundary rays).
    static float FarDistance(Vector3 apex, float h, Vector3 f, Vector3 u, Vector3 v, float aRad)
    {
        float c = Mathf.Cos(aRad), s = Mathf.Sin(aRad), far = 0f;
        for (var i = 0; i < 16; i++)
        {
            var p = i * (Mathf.PI / 8f);
            var d = c * f + s * (Mathf.Cos(p) * u + Mathf.Sin(p) * v);
            if (d.y >= -1e-4f) return MaxRange;
            far = Mathf.Max(far, h / -d.y);
        }
        return far;
    }

    // ---------------------------------------------------------------- the cone: light (URP's spot, the cookie's fit)
    /// <summary>
    /// Cookie_SealedBeamCore_S (linear) as a function of the light's projected coordinates u (across) and v (along), each -1..1
    /// at the outer cone: a core of 0.98 over a 0.78 plateau, off between 0.72 and 1.0 of an ellipse 0.9 along. The same fit is
    /// FrontRooms/Surface's FRShedCookie.
    /// </summary>
    public static float Cookie(float u, float v)
    {
        var vv = v / .9f;
        var re = Mathf.Sqrt(u * u + vv * vv);
        var r2 = u * u + v * v;
        var core = .78f + .20f * Mathf.Exp(-r2 / (.22f * .22f));
        var t = Mathf.Clamp01((re - .72f) / .28f);
        return core * (1f - t * t * (3f - 2f * t));
    }

    /// <summary>
    /// The floor light (white, I = 1) a cone puts at floor point p: URP's (1/d^2 x its range window x the spot's squared ramp) x the
    /// cookie's fit x the cosine on the floor. As URP computes it for a spot with spotAngle 2a, innerSpotAngle 2a - 2, range r.
    /// </summary>
    public static float FloorLight(Vector3 apex, Vector3 f, Vector3 u, Vector3 v, float cosOuter, float invSpot, float tanA, float invRange2, Vector3 p)
    {
        var d = p - apex;
        var d2 = d.sqrMagnitude;
        if (d2 < 1e-6f) return 0f;
        var dir = d / Mathf.Sqrt(d2);
        var cosA = Vector3.Dot(dir, f);
        if (cosA <= 1e-4f) return 0f;
        var spot = Mathf.Clamp01((cosA - cosOuter) * invSpot);
        spot *= spot;
        if (spot <= 0f) return 0f;
        var inc = -dir.y;
        if (inc <= 0f) return 0f;
        var fr = d2 * invRange2;
        var w = Mathf.Clamp01(1f - fr * fr);
        w *= w;
        var k = 1f / (cosA * tanA);
        return inc / d2 * spot * Cookie(Vector3.Dot(dir, u) * k, Vector3.Dot(dir, v) * k) * w;
    }

    /// <summary>The beam's floor light at p (white, I = 1): tools, tests and the captures' pool points.</summary>
    public static float FloorLight(Beam b, Vector3 p)
    {
        var co = b.CosOuter;
        var inv = 1f / Mathf.Max(b.CosInner - co, 1e-4f);
        return FloorLight(b.apex, b.forward, b.right, b.up, co, inv, Mathf.Tan(b.halfAngle * Mathf.Deg2Rad), 1f / (b.range * b.range), p);
    }

    // The same at a point of the plan's frame (the solver's).
    static float FloorLightLocal(Beam b, Vector3 pLocal)
    {
        var co = b.CosOuter;
        var inv = 1f / Mathf.Max(b.CosInner - co, 1e-4f);
        return FloorLight(b.apexLocal, b.forward, b.right, b.up, co, inv, Mathf.Tan(b.halfAngle * Mathf.Deg2Rad), 1f / (b.range * b.range), pLocal);
    }

    // ---------------------------------------------------------------- the solver
    internal struct Cand
    {
        public bool ok;
        public float yawOff, pitch, a, score;
        public Vector3 apex, f, u, v;
        public Vector4 box;
        public float range;
    }

    static float YawOf(Vector3 dir) => Mathf.Atan2(dir.x, dir.z) * Mathf.Rad2Deg;

    // One beam from the pivot along a walk: the best candidate (or ok false) into s.cand. Everything in the plan's frame (pivot,
    // test). yawLo..yawHi: offsets from the walk's yaw, on the YawStep grid. other: a beam already solved in the same rectangle (its
    // core is not counted again), or null. normal: the zone's floor level (NormalFloor); a candidate that would need more than
    // MaxIntensity for its PoolPeak loses to any that does not (its pool would fall under the target). pitchMax: PitchMax (the
    // design's grid) or PitchCap (the steeper). A slice may end before any candidate (Due); a candidate whose footprint box could
    // not hold a score over the best one's is skipped before its samples: the score is count x dx x dz + 0.1 x reach with count
    // at most 81, the same float operations in the same order, so the bound is never under the score and the choice is the one the
    // full search makes (once a best exists it is returned, whatever bestOver holds).
    // Smooth step: a worker loop (its request from Scratch.AskSolve; the answer in s.cand, then a DoneMark).
    static IEnumerator SolveLoop(Scratch s)
    {
        for (;;)
        {
            var pivot = s.svPivot;
            var floorY = s.svFloorY;
            var walk = s.svWalk;
            var test = s.svTest;
            var yawLo = s.svYawLo;
            var yawHi = s.svYawHi;
            var other = s.svOther;
            var normal = s.svNormal;
            var pitchMax = s.svPitchMax;
            var best = new Cand();
            var bestOver = new Cand();
            var walkYaw = YawOf(walk);
            // the yaw grid stays on whole YawSteps from the walk, whatever the bounds (B's bound is A's offset)
            var yoFirst = Mathf.Ceil(yawLo / YawStep - 1e-3f) * YawStep;
            for (var yo = yoFirst; yo <= yawHi + 1e-3f; yo += YawStep)
            for (var pitch = PitchMin; pitch <= Mathf.Min(pitchMax, PitchCap) + 1e-3f; pitch += PitchStep)
            {
                if (Due(s, Part.Solve, true)) yield return null;
                Basis(walkYaw + yo, pitch, out var f, out var u, out var v);
                var apex = pivot + f * (LensAhead + LightAhead);
                var h = apex.y - floorY;
                var aRad = FitHalfAngle(apex, h, f, u, v, pitch, test);
                if (aRad < MinHalfAngle * Mathf.Deg2Rad) continue;
                if (!FootBox(apex, h, f, u, v, aRad, out var box)) continue;
                var range = Mathf.Min(MaxRange, RangeOverFar * FarDistance(apex, h, f, u, v, aRad));
                if (best.ok)
                {
                    var bdx = (box.y - box.x) / ScoreSamples;
                    var bdz = (box.w - box.z) / ScoreSamples;
                    var bound = ScoreSamples * ScoreSamples * bdx * bdz + .1f * Reach(box, apex, walk);
                    if (bound <= best.score * (1f + 1e-4f)) { s.pruned++; continue; }
                }
                s.evaluated++;
                var score = Score(apex, floorY, f, u, v, aRad, range, box, walk, other, s.samples, out var peak);
                if (peak <= 0f) continue;
                var over = PoolPeak * normal * LampLuminance / HeadLuminance / peak > MaxIntensity;
                var c = new Cand { ok = true, yawOff = yo, pitch = pitch, a = aRad, score = score, apex = apex, f = f, u = u, v = v, box = box, range = range };
                if (over)
                {
                    if (!bestOver.ok || score > bestOver.score * (1f + 1e-4f)) bestOver = c;
                    continue;
                }
                if (best.ok && score <= best.score * (1f + 1e-4f)) continue;
                best = c;
            }
            s.cand = best.ok ? best : bestOver;
            yield return DoneMark;
        }
    }

    // The footprint's reach along the walk (the farthest box corner past the apex): the score's second term.
    static float Reach(Vector4 box, Vector3 apex, Vector3 walk)
    {
        var reach = 0f;
        for (var k = 0; k < 4; k++)
        {
            var cx = (k & 1) == 0 ? box.x : box.y;
            var cz = (k & 2) == 0 ? box.z : box.w;
            reach = Mathf.Max(reach, (cx - apex.x) * walk.x + (cz - apex.z) * walk.z);
        }
        return reach;
    }

    static float FitHalfAngle(Vector3 apex, float h, Vector3 f, Vector3 u, Vector3 v, float pitchDeg, Rect test)
    {
        float lo = 0f, hi = Mathf.Min(60f, pitchDeg - .5f) * Mathf.Deg2Rad;
        if (!FootBox(apex, h, f, u, v, .5f * Mathf.Deg2Rad, out var small) || !Inside(small, test)) return 0f;
        lo = .5f * Mathf.Deg2Rad;
        for (var i = 0; i < Bisections; i++)
        {
            var mid = (lo + hi) * .5f;
            if (FootBox(apex, h, f, u, v, mid, out var box) && Inside(box, test)) lo = mid;
            else hi = mid;
        }
        return lo;
    }

    // The floor area at or over half the head's own peak (9 x 9 samples over the footprint's bounds; a core another beam already
    // lights counts nothing) + 0.1 x the reach along the walk. peak: the samples' largest value. The 81 samples are computed once
    // into samples and read again for the count (the build step computed them twice: the same values).
    static float Score(Vector3 apex, float floorY, Vector3 f, Vector3 u, Vector3 v, float aRad, float range, Vector4 box, Vector3 walk, Beam other, float[] samples, out float peak)
    {
        var n = ScoreSamples;
        var co = Mathf.Cos(aRad);
        var ci = Mathf.Cos(Mathf.Max(.25f * Mathf.Deg2Rad, aRad - InnerLess * .5f * Mathf.Deg2Rad));
        var inv = 1f / Mathf.Max(ci - co, 1e-4f);
        var tanA = Mathf.Tan(aRad);
        var invR2 = 1f / (range * range);
        var dx = (box.y - box.x) / n;
        var dz = (box.w - box.z) / n;
        peak = 0f;
        // the peak over the 81 points, each kept; then the count from the kept values
        for (var j = 0; j < n; j++)
        for (var i = 0; i < n; i++)
        {
            var p = new Vector3(box.x + (i + .5f) * dx, floorY, box.z + (j + .5f) * dz);
            var e = FloorLight(apex, f, u, v, co, inv, tanA, invR2, p);
            samples[j * n + i] = e;
            peak = Mathf.Max(peak, e);
        }
        if (peak <= 0f) return 0f;
        var count = 0;
        var otherPeak = other != null ? other.peak1 : 0f;
        for (var j = 0; j < n; j++)
        for (var i = 0; i < n; i++)
        {
            if (samples[j * n + i] < .5f * peak) continue;
            var p = new Vector3(box.x + (i + .5f) * dx, floorY, box.z + (j + .5f) * dz);
            if (other != null && otherPeak > 0f && FloorLightLocal(other, p) >= .5f * otherPeak) continue;
            count++;
        }
        var reach = Reach(box, apex, walk);
        return count * dx * dz + .1f * reach;
    }

    // The chosen candidate into a beam: its fine peak (33 x 33), the sunken-floor range cut, the intensity. c, rect and test are in
    // the plan's frame (origin o); the beam keeps them in world (apex, footprint, rect, test) and its apex and footprint in the frame.
    // Sliced (polish step): a check a row of the cut and a row of the peak.
    // Smooth step: a worker loop (its request from Scratch.AskFill; a DoneMark at its end).
    static IEnumerator FillLoop(Scratch s)
    {
        for (;;)
        {
            var map = s.map;
            var set = s.flSet;
            var b = s.flBeam;
            var c = s.flCand;
            var floorY = s.flFloorY;
            var walk = s.flWalk;
            var rect = s.flRect;
            var test = s.flTest;
            var walkCells = s.flWalkCells;
            var widthCells = s.flWidthCells;
            var zone = s.flZone;
            var o = s.flO;
            b.apexLocal = c.apex;
            b.footprintLocal = c.box;
            b.apex = o + c.apex;
            b.forward = c.f;
            b.right = c.u;
            b.up = c.v;
            b.halfAngle = c.a * Mathf.Rad2Deg;
            b.range = c.range;
            b.footprint = new Vector4(c.box.x + o.x, c.box.y + o.x, c.box.z + o.z, c.box.w + o.z);
            b.rect = Shift(rect, o);
            b.test = Shift(test, o);
            b.walk = walk;
            b.walkCells = walkCells;
            b.widthCells = widthCells;
            b.yawOffset = c.yawOff;
            b.pitch = c.pitch;
            b.floorY = floorY;
            b.rangeCut = false;
            // A sunken floor (a pool basin, a stairwell) within the range, ahead of the head, would catch the rays that run on below the
            // floor: the range stops at its nearest edge (never short of the footprint's far point x 1.05, so the pool stays whole).
            var h = c.apex.y - floorY;
            var far = FarDistance(c.apex, h, c.f, c.u, c.v, c.a);
            var cells = Mathf.CeilToInt(b.range / MapGrid.CellSize) + 1;
            var at = map.CellOf(o + c.apex);
            var flat = new Vector3(c.f.x, 0f, c.f.z).normalized;
            for (var dy = -cells; dy <= cells; dy++)
            {
                for (var dx = -cells; dx <= cells; dx++)
                {
                    var cell = new GridCoord(at.x + dx, at.y + dy);
                    if (set.Contains(cell) || !(map.IsPoolCell(cell) || map.IsReserved(cell))) continue;
                    var cc = Local(map, cell, o);
                    var hx = MapGrid.CellSize * .5f;
                    var nx = Mathf.Clamp(c.apex.x, cc.x - hx, cc.x + hx);
                    var nz = Mathf.Clamp(c.apex.z, cc.z - hx, cc.z + hx);
                    var to = new Vector3(nx - c.apex.x, 0f, nz - c.apex.z);
                    if (to.sqrMagnitude > 1e-6f && Vector3.Dot(to.normalized, flat) < Mathf.Cos(Mathf.Min(89f, b.halfAngle + 30f) * Mathf.Deg2Rad)) continue;
                    var d = Mathf.Sqrt(to.sqrMagnitude + h * h);
                    var cut = Mathf.Max(d, far * 1.05f);
                    if (cut < b.range) { b.range = cut; b.rangeCut = true; }
                }
                if (Due(s, Part.Fill, false)) yield return null;
            }
            // The fine peak at I = 1.
            var n = PeakSamples;
            var dxs = (c.box.y - c.box.x) / n;
            var dzs = (c.box.w - c.box.z) / n;
            var peak = 0f;
            for (var j = 0; j < n; j++)
            {
                for (var i = 0; i < n; i++)
                    peak = Mathf.Max(peak, FloorLightLocal(b, new Vector3(c.box.x + (i + .5f) * dxs, floorY, c.box.z + (j + .5f) * dzs)));
                if (Due(s, Part.Fill, false)) yield return null;
            }
            b.peak1 = Mathf.Max(peak, 1e-5f);
            // the zone table's intensity (the build step's, run 2's): kept for tools; Light replaces it from the lit floor
            b.normalZone = NormalFloor(zone, widthCells);
            b.legacyIntensity = Mathf.Min(MaxIntensity, PoolPeak * b.normalZone * LampLuminance / HeadLuminance / b.peak1);
            b.intensity = b.legacyIntensity;
            b.normal = 0f;
            b.share = 0f;
            yield return DoneMark;
        }
    }

    /// <summary>
    /// The zone's estimate of the floor's normal level (white units; design.md 3.1, model/levels.py): Level 0 corridor 0.95, room
    /// 1.65; Office room 1.95 (an Office corridor at Level 0's ratio, 1.12); a Tall hall 1.85; Low corridor 1.15, room 1.70. Since
    /// the tune step only the solver's MaxIntensity test reads it (so the aims stay the build step's); the intensity comes from the
    /// lit floor at the pool (Light).
    /// </summary>
    public static float NormalFloor(ZoneInfo zone, int widthCells)
    {
        var room = widthCells >= 2;
        switch (zone.height)
        {
            case ZoneHeight.Tall: return 1.85f;
            case ZoneHeight.Low: return room ? 1.70f : 1.15f;
            default: return zone.theme == ZoneTheme.Office ? (room ? 1.95f : 1.12f) : (room ? 1.65f : .95f);
        }
    }

    // A walk from a mount: its direction, the run over Open | Arch, the open run, the rectangle (cells, and in the plan's frame), its
    // test rectangle.
    struct Walk
    {
        public GridCoord step;
        public int cells, open;
        public RectInt rectCells;
        public Rect rect, test;
        public Vector3 dir;
        public bool ok;
    }

    static Walk WalkOf(FrontRoomsMapWorld map, HashSet<GridCoord> set, GridCoord c, GridCoord step, Vector3 o)
    {
        var w = new Walk { step = step, dir = new Vector3(step.x, 0f, step.y) };
        w.cells = RunLength(map, set, c, step, false);
        w.open = RunLength(map, set, c, step, true);
        w.rectCells = WalkRect(map, set, c, step, w.open);
        w.rect = LocalRect(map, w.rectCells, o);
        w.test = FarIn(w.rect, step);
        w.ok = true;
        return w;
    }

    static int WidthCells(Walk w) => w.step.x != 0 ? w.rectCells.height : w.rectCells.width;

    // The cabinet's two heads: A along the longest walk from the unit's cell, B along the second (2 cells or more), else a second
    // pool in A's rectangle. In a shared rectangle A takes the mount on the walk's side (a walk to the unit's left: mount_r, else
    // mount_l) and its best aim over the whole yaw spread; B, from the other mount, keeps to the far side of A's aim (no crossed
    // heads). The build step split a shared rectangle into fixed halves, right head right of the walk: for a walk along the wall the
    // unit hangs on, one half is the yaws into that wall, and when A drew it nothing fitted (run 1's S4: 176 of 860 circuits "no beam
    // fits", their walks along the mount's wall). Nothing fits for A on the design's grid: the steeper, wider grid on every walk
    // (relaxed); still nothing: s.pairOk false (the heads lit, no beam). Sliced like Solve.
    // Smooth step: a worker loop (its request: s.spSet, s.spMount, s.spPlan; s.pairOk, then a DoneMark).
    static IEnumerator SolvePairLoop(Scratch s)
    {
        for (;;)
        {
            var map = s.map;
            var set = s.spSet;
            var m = s.spMount;
            var plan = s.spPlan;
            s.pairOk = false;
            var o = s.origin;
            var c0 = m.cell;
            var inward = m.Inward;
            var right = m.Right;
            var floorY = map.CellCenter(c0).y;
            var zone = map.ZoneOf(c0);
            // the walks (none back through the unit's own wall), longest first (ties: along inward, then the fixed order)
            Walk a = default, b = default, w2 = default, w3 = default;
            var aScore = -1f;
            var bScore = -1f;
            var score2 = -1f;
            var score3 = -1f;
            for (var k = 0; k < 4; k++)
            {
                var w = WalkOf(map, set, c0, Steps[k], o);
                if (Due(s, Part.Walks, false)) yield return null;
                if (Vector3.Dot(w.dir, inward) < -.5f) continue;
                var sc = w.cells + (Vector3.Dot(w.dir, inward) > .5f ? .5f : 0f);
                if (sc > aScore) { w3 = w2; score3 = score2; w2 = b; score2 = bScore; b = a; bScore = aScore; a = w; aScore = sc; }
                else if (sc > bScore) { w3 = w2; score3 = score2; w2 = b; score2 = bScore; b = w; bScore = sc; }
                else if (sc > score2) { w3 = w2; score3 = score2; w2 = w; score2 = sc; }
                else if (sc > score3) { w3 = w; score3 = sc; }
            }
            if (!a.ok) goto Done;
            plan.relaxed = false;
            var reuse = !b.ok || b.cells < 2;
            // the mounts: the head whose walk lies further to the unit's right takes mount_l (+x); one walk: A on the walk's side
            var aRight = reuse ? Vector3.Dot(a.dir, right) >= -.5f : Vector3.Dot(a.dir, right) >= Vector3.Dot(b.dir, right);
            var pivotA = m.PivotLocal(aRight ? MountL : MountR);
            var pivotB = m.PivotLocal(aRight ? MountR : MountL);
            s.AskSolve(pivotA, floorY, a.dir, a.test, -YawSpread, YawSpread, null, NormalFloor(zone, WidthCells(a)), PitchMax);
            while (Next(s.job.solve)) yield return null;
            var ca = s.cand;
            if (!ca.ok)
            {
                // the steeper, wider grid, every walk in turn (a shared rectangle then: B with A on its walk)
                for (var k = 0; k < 4 && !ca.ok; k++)
                {
                    var w = k == 0 ? a : k == 1 ? b : k == 2 ? w2 : w3;
                    if (!w.ok) continue;
                    var wRight = Vector3.Dot(w.dir, right) >= -.5f;
                    var pw = m.PivotLocal(wRight ? MountL : MountR);
                    s.AskSolve(pw, floorY, w.dir, w.test, -RelaxedYaw, RelaxedYaw, null, NormalFloor(zone, WidthCells(w)), PitchCap);
                    while (Next(s.job.solve)) yield return null;
                    var cw = s.cand;
                    if (!cw.ok) continue;
                    ca = cw;
                    a = w;
                    reuse = true;
                    aRight = wRight;
                    pivotA = pw;
                    pivotB = m.PivotLocal(aRight ? MountR : MountL);
                    plan.relaxed = true;
                }
                if (!ca.ok) goto Done;
            }
            var beamA = plan.beams[0];
            s.AskFill(set, beamA, ca, floorY, a.dir, a.rect, a.test, a.cells, WidthCells(a), zone, o);
            while (Next(s.job.fill)) yield return null;
            if (Due(s, Part.Fill, true)) yield return null;
            var wb = reuse ? a : b;
            float bLo = plan.relaxed ? -RelaxedYaw : -YawSpread, bHi = plan.relaxed ? RelaxedYaw : YawSpread;
            if (reuse)
            {
                // B on the far side of A's aim: A on mount_l (the unit's right) keeps the yaws right of B's (+yaw turns right)
                if (aRight) bHi = ca.yawOff;
                else bLo = ca.yawOff;
            }
            s.AskSolve(pivotB, floorY, wb.dir, wb.test, bLo, bHi, reuse ? beamA : null, NormalFloor(zone, WidthCells(wb)), plan.relaxed ? PitchCap : PitchMax);
            while (Next(s.job.solve)) yield return null;
            var cb = s.cand;
            var headA = aRight ? 0 : 1;
            var headB = 1 - headA;
            plan.heads = 2;
            plan.pivot[headA] = o + pivotA;
            plan.pivot[headB] = o + pivotB;
            if (cb.ok)
            {
                s.AskFill(set, plan.beams[1], cb, floorY, wb.dir, wb.rect, wb.test, wb.cells, WidthCells(wb), zone, o);
                while (Next(s.job.fill)) yield return null;
                plan.beamCount = 2;
                plan.aim[headA] = beamA.forward;
                plan.beamOf[headA] = 0;
                plan.aim[headB] = plan.beams[1].forward;
                plan.beamOf[headB] = 1;
            }
            else
            {
                // one beam only: both heads aim it (its light stays the first head's)
                plan.beamCount = 1;
                plan.aim[headA] = plan.aim[headB] = beamA.forward;
                plan.beamOf[headA] = plan.beamOf[headB] = 0;
            }
            s.pairOk = true;
        Done:
            yield return DoneMark;
        }
    }

    // ---------------------------------------------------------------- the remote plate
    // A plate only for a real part of the circuit out of the cabinet's reach (tune step): reach = the cells the heads could be aimed
    // down (each of the unit's four walks: its clear rectangle and its straight run over open edges and arches) and the cells whose
    // centre lies within ReachGrow of a pool. The build step's reach (the pools' surroundings alone) is kept for tools
    // (plan.plateByOldRule). Sliced (polish step): a check after the pools' reach, after each walk, after each flood, after the
    // part's own flood and its opening, inside the plate's mount search, and in each pair's walks and fill. Smooth step: a worker
    // loop (its request: s.tpPlan; a DoneMark at its end, every early end a goto Done); the two pairs' beams are the scratch's.
    static IEnumerator TryPlateLoop(Scratch s)
    {
        for (;;)
        {
            var map = s.map;
            var plan = s.tpPlan;
            plan.hasPlate = false;
            plan.plateByOldRule = false;
            var set = s.set;
            s.reached.Clear();
            s.oldReached.Clear();
            var o = s.origin;
            for (var bi = 0; bi < plan.beamCount; bi++)
            {
                var box = plan.beams[bi].footprintLocal;
                foreach (var c in s.cells)
                {
                    var cc = Local(map, c, o);
                    if (cc.x >= box.x - ReachGrow && cc.x <= box.y + ReachGrow && cc.z >= box.z - ReachGrow && cc.z <= box.w + ReachGrow) { s.reached.Add(c); s.oldReached.Add(c); }
                }
            }
            if (Due(s, Part.Plate, false)) yield return null;
            var c0 = plan.unit.cell;
            for (var k = 0; k < 4; k++)
            {
                var w = WalkOf(map, set, c0, Steps[k], o);
                for (var y = w.rectCells.yMin; y < w.rectCells.yMax; y++)
                for (var x = w.rectCells.xMin; x < w.rectCells.xMax; x++)
                {
                    var cell = new GridCoord(x, y);
                    if (set.Contains(cell)) s.reached.Add(cell);
                }
                var run = c0;
                for (var i = 0; i < w.cells; i++)
                {
                    if (set.Contains(run)) s.reached.Add(run);
                    run = run + Steps[k];
                }
                if (Due(s, Part.Plate, false)) yield return null;
            }
            // the build step's rule, for tools: the largest part its reach left
            s.seen.Clear();
            var oldBest = 0;
            for (var si = 0; si < s.cells.Count; si++)
            {
                var start = s.cells[si];
                if (s.oldReached.Contains(start) || s.seen.Contains(start)) continue;
                Flood(map, set, s.oldReached, start, s.part, s.seen, s.queue);
                oldBest = Mathf.Max(oldBest, s.part.Count);
                if (Due(s, Part.Plate, false)) yield return null;
            }
            plan.plateByOldRule = oldBest >= PlateMinCells && oldBest >= PlateMinShare * s.cells.Count;
            // the largest part left (4-connected over Open or Arch edges)
            s.seen.Clear();
            s.best.Clear();
            for (var si = 0; si < s.cells.Count; si++)
            {
                var start = s.cells[si];
                if (s.reached.Contains(start) || s.seen.Contains(start)) continue;
                Flood(map, set, s.reached, start, s.part, s.seen, s.queue);
                if (s.part.Count > s.best.Count)
                {
                    // a copy, element by element (List.AddRange makes a temporary array)
                    s.best.Clear();
                    for (var pi = 0; pi < s.part.Count; pi++) s.best.Add(s.part[pi]);
                }
                if (Due(s, Part.Plate, false)) yield return null;
            }
            if (s.best.Count < PlateMinCells || s.best.Count < PlateMinShare * s.cells.Count) goto Done;
            if (Due(s, Part.Plate, true)) yield return null;
            // the part's own component of the circuit, or another one (a block crossed by corridors of other circuits)
            s.seen.Clear();
            Flood(map, set, null, plan.unit.cell, s.part, s.seen, s.queue);
            var own = s.seen.Contains(s.best[0]);
            s.partSet.Clear();
            foreach (var c in s.best) s.partSet.Add(c);
            if (Due(s, Part.PlateMount, false)) yield return null;
            IEnumerator mount;
            if (!own)
            {
                // its own widest boundary opening (MainOpening's rules over the part's cells), then the mounts as for the cabinet
                if (PartOpening(map, s.partSet, s.best, o, out var point, out var inward, out var width, out var kind))
                {
                    var pc0 = NearestCell(map, s.best, point + inward * 1.5f, o);
                    s.AskMount(plan.key, s.partSet, s.best, true, point, inward, width, kind, pc0, plan.plate, Part.PlateMount);
                }
                else s.AskMount(plan.key, s.partSet, s.best, false, Vector3.zero, Vector3.forward, 0f, EdgeKind.Wall, s.best[0], plan.plate, Part.PlateMount);
                mount = s.job.mount;
                if (Due(s, Part.PlateMount, false)) yield return null;
            }
            else
            {
                s.AskFar(s.partSet, s.best, plan.unit.rootLocal, plan.plate);
                mount = s.job.far;
            }
            while (Next(mount)) yield return null;
            if (!s.mountOk) goto Done;
            plan.plate.kind = own ? MountKind.FarWall : plan.plate.kind;
            // each pair as one beam: the cabinet's along its longest walk, the plate's along its own (the scratch's two beams: the build
            // step made a new Plan for each)
            var unitPair = s.pairUnit;
            var platePair = s.pairPlate;
            s.soSet = set;
            s.soMount = plan.unit;
            s.soInto = unitPair;
            while (Next(s.job.one)) yield return null;
            if (!s.oneOk) goto Done;
            s.soSet = s.partSet;
            s.soMount = plan.plate;
            s.soInto = platePair;
            while (Next(s.job.one)) yield return null;
            if (!s.oneOk) goto Done;
            Copy(unitPair, plan.beams[0]);
            Copy(platePair, plan.beams[1]);
            plan.beamCount = 2;
            plan.hasPlate = true;
            plan.heads = 4;
            plan.pivot[0] = plan.unit.Pivot(MountL);
            plan.pivot[1] = plan.unit.Pivot(MountR);
            plan.pivot[2] = plan.plate.Pivot(MountL);
            plan.pivot[3] = plan.plate.Pivot(MountR);
            plan.aim[0] = plan.aim[1] = plan.beams[0].forward;
            plan.aim[2] = plan.aim[3] = plan.beams[1].forward;
            plan.beamOf[0] = plan.beamOf[1] = 0;
            plan.beamOf[2] = plan.beamOf[3] = 1;
        Done:
            yield return DoneMark;
        }
    }

    // A pair aimed as one beam (its apex between the two heads) along the mount's longest walk (in the plan's frame): s.oneOk.
    // Smooth step: a worker loop (its request: s.soSet, s.soMount, s.soInto, the beam it fills; a DoneMark at its end).
    static IEnumerator SolveOneLoop(Scratch s)
    {
        for (;;)
        {
            var map = s.map;
            var set = s.soSet;
            var m = s.soMount;
            var into = s.soInto;
            s.oneOk = false;
            var o = s.origin;
            var c0 = m.cell;
            var floorY = map.CellCenter(c0).y;
            Walk best = default;
            var bestScore = -1f;
            for (var k = 0; k < 4; k++)
            {
                var w = WalkOf(map, set, c0, Steps[k], o);
                if (Due(s, Part.Walks, false)) yield return null;
                if (Vector3.Dot(w.dir, m.Inward) < -.5f) continue;
                var sc = w.cells + (Vector3.Dot(w.dir, m.Inward) > .5f ? .5f : 0f);
                if (sc > bestScore) { best = w; bestScore = sc; }
            }
            if (!best.ok) goto Done;
            s.AskSolve(m.PairPivotLocal, floorY, best.dir, best.test, -YawSpread, YawSpread, null, NormalFloor(map.ZoneOf(c0), WidthCells(best)), PitchMax);
            while (Next(s.job.solve)) yield return null;
            var c = s.cand;
            if (!c.ok) goto Done;
            s.AskFill(set, into, c, floorY, best.dir, best.rect, best.test, best.cells, WidthCells(best), map.ZoneOf(c0), o);
            while (Next(s.job.fill)) yield return null;
            s.oneOk = true;
        Done:
            yield return DoneMark;
        }
    }

    static void Copy(Beam from, Beam to)
    {
        to.apex = from.apex; to.forward = from.forward; to.right = from.right; to.up = from.up;
        to.halfAngle = from.halfAngle; to.intensity = from.intensity; to.range = from.range; to.peak1 = from.peak1; to.normal = from.normal;
        to.normalZone = from.normalZone; to.share = from.share; to.legacyIntensity = from.legacyIntensity;
        to.rect = from.rect; to.test = from.test; to.footprint = from.footprint; to.walk = from.walk;
        to.walkCells = from.walkCells; to.widthCells = from.widthCells; to.yawOffset = from.yawOffset; to.pitch = from.pitch;
        to.floorY = from.floorY; to.rangeCut = from.rangeCut;
        to.apexLocal = from.apexLocal; to.footprintLocal = from.footprintLocal;
    }

    // Cells joined to start over Open or Arch edges inside set and outside skip into part (and seen).
    static void Flood(FrontRoomsMapWorld map, HashSet<GridCoord> set, HashSet<GridCoord> skip, GridCoord start, List<GridCoord> part, HashSet<GridCoord> seen, List<GridCoord> queue)
    {
        part.Clear();
        queue.Clear();
        if (!set.Contains(start) || (skip != null && skip.Contains(start)) || seen.Contains(start)) return;
        queue.Add(start);
        seen.Add(start);
        for (var qi = 0; qi < queue.Count; qi++)
        {
            var c = queue[qi];
            part.Add(c);
            for (var k = 0; k < 4; k++)
            {
                var n = c + Steps[k];
                if (!set.Contains(n) || seen.Contains(n) || (skip != null && skip.Contains(n))) continue;
                var e = map.EffectiveEdge(c, n);
                if (e != EdgeKind.Open && e != EdgeKind.Arch) continue;
                seen.Add(n);
                queue.Add(n);
            }
        }
    }

    // A part's widest boundary opening (a door 1.0 m, an arch its span, an open edge its cell; never a reserved cell's), ties by
    // the part's cell order and the sides east, west, north, south. point: in the plan's frame (origin o).
    static bool PartOpening(FrontRoomsMapWorld map, HashSet<GridCoord> part, List<GridCoord> cells, Vector3 o, out Vector3 point, out Vector3 inward, out float width, out EdgeKind kind)
    {
        point = Vector3.zero;
        inward = Vector3.forward;
        width = 0f;
        kind = EdgeKind.Wall;
        foreach (var c in cells)
            for (var k = 0; k < 4; k++)
            {
                var n = c + Steps[k];
                if (part.Contains(n) || map.IsReserved(n) || map.IsReserved(c)) continue;
                var e = map.EffectiveEdge(c, n);
                var w = e == EdgeKind.Door ? ModuleUnits.DoorWidth : e == EdgeKind.Arch ? map.ArchWidthBetween(c, n) : e == EdgeKind.Open ? MapGrid.CellSize : 0f;
                if (w <= width + 1e-4f) continue;
                width = w;
                kind = e;
                point = Snap(map.CrossingPoint(c, n), o);
                var into = Local(map, c, o) - Local(map, n, o);
                into.y = 0f;
                inward = into.normalized;
            }
        return width > 0f;
    }

    // The plate on the wall face of the part farthest from the unit (from: the unit's root, in the plan's frame), facing back into
    // its cell (a few tried). Sliced (polish step): a check after each face tried; the answer in s.mountOk and s.mountWhy. Smooth
    // step: a worker loop (its request from Scratch.AskFar; a DoneMark at its end, the early end a goto Done).
    static IEnumerator FarWallLoop(Scratch s)
    {
        for (;;)
        {
            var map = s.map;
            var part = s.fwPart;
            var cells = s.fwCells;
            var from = s.fwFrom;
            var m = s.fwMount;
            s.mountOk = false;
            s.mountWhy = "";
            var why = "";
            var o = s.origin;
            var used = s.seen;
            used.Clear();
            for (var tries = 0; tries < 8; tries++)
            {
                var found = false;
                var bestD = -1f;
                var bestCell = default(GridCoord);
                var bestK = 0;
                foreach (var c in cells)
                    for (var k = 0; k < 4; k++)
                    {
                        var n = c + Steps[k];
                        if (map.EffectiveEdge(c, n) != EdgeKind.Wall || used.Contains(new GridCoord(c.x * 8 + k, c.y))) continue;
                        var mid = Local(map, c, o) + new Vector3(Steps[k].x, 0f, Steps[k].y) * (MapGrid.CellSize * .5f);
                        var d = (mid - from).sqrMagnitude;
                        if (d > bestD + 1e-6f) { bestD = d; bestCell = c; bestK = k; found = true; }
                    }
                if (!found) break;
                used.Add(new GridCoord(bestCell.x * 8 + bestK, bestCell.y));
                var dirOut = new Vector3(Steps[bestK].x, 0f, Steps[bestK].y);
                var baseY = (LowAt(map, bestCell) ? BesideCentreLow : BesideCentre) - CabinetHalfHeight;
                var cy = map.CellCenter(bestCell).y;
                var root = Flat(Local(map, bestCell, o) + dirOut * (MapGrid.CellSize * .5f - ModuleUnits.WallHalf - WallGap), cy + baseY);
                if (TryMount(map, part, root, -dirOut, cy, baseY, MountKind.FarWall, bestCell, m, s, ref why)) { s.mountOk = true; goto Done; }
                if (Due(s, Part.PlateMount, false)) yield return null;
            }
            if (why.Length == 0) why = "no far wall";
            s.mountWhy = why;
        Done:
            yield return DoneMark;
        }
    }

    // ---------------------------------------------------------------- the lit floor and the intensities (tune step)
    const byte EdgeOpen = 0, EdgeOpening = 1, EdgeSolid = 2;
    static readonly float LampCosOuter = Mathf.Cos(LampOuter * .5f * Mathf.Deg2Rad);
    static readonly float LampInvSpot = 1f / Mathf.Max(Mathf.Cos(LampInner * .5f * Mathf.Deg2Rad) - Mathf.Cos(LampOuter * .5f * Mathf.Deg2Rad), 1e-4f);
    /// <summary>The map's Level 0 lamp colour without the light lead (ThemeMaterials' default).</summary>
    static readonly Color PlainLampColor = new Color(1f, .96f, .88f);

    static float Luminance(Color c)
    {
        var l = c.linear;
        return .2126f * l.r + .7152f * l.g + .0722f * l.b;
    }

    /// <summary>A map lamp's light by its zone theme, as FrontRoomsMapWorld's themes set it (the light lead's Level 0 5 and Office 6
    /// with its colours; without it 5 and 5.5, one colour): intensity and its colour's luminance (linear).</summary>
    public static void LampOfTheme(ZoneTheme theme, out float intensity, out float luminance)
    {
        var lead = FrontRoomsTransitionLightLead.On;
        if (theme == ZoneTheme.Office)
        {
            intensity = lead ? FrontRoomsTransitionLightLead.OfficeIntensity : 5.5f;
            luminance = Luminance(lead ? FrontRoomsTransitionLightLead.OfficeColor : PlainLampColor);
        }
        else
        {
            intensity = lead ? FrontRoomsTransitionLightLead.Level0Intensity : 5f;
            luminance = Luminance(lead ? FrontRoomsTransitionLightLead.Level0Color : PlainLampColor);
        }
    }

    /// <summary>A lamp's level in normal power by its temperament (0: no light).</summary>
    public static float LevelOf(ModuleLamp mode)
    {
        switch (mode)
        {
            case ModuleLamp.Steady: return LevelSteady;
            case ModuleLamp.Stutter: return LevelStutter;
            case ModuleLamp.Failing: return LevelFailing;
            case ModuleLamp.Dim: return LevelDim;
            default: return 0f;
        }
    }

    static GridCoord CellOfLocal(Scratch s, float x, float z) =>
        new GridCoord(s.originCell.x + Mathf.FloorToInt((x + MapGrid.CellSize * .5f) / MapGrid.CellSize), s.originCell.y + Mathf.FloorToInt((z + MapGrid.CellSize * .5f) / MapGrid.CellSize));

    // The window of cells the lit floor reads: x0..x1, y0..y1 grown by LitReachCells, at most LitWindowMax a side (centred).
    static void Window(Scratch s, int x0, int y0, int x1, int y1)
    {
        x0 -= LitReachCells; y0 -= LitReachCells; x1 += LitReachCells; y1 += LitReachCells;
        if (x1 - x0 + 1 > LitWindowMax) { var mid = (x0 + x1) / 2; x0 = mid - LitWindowMax / 2; x1 = x0 + LitWindowMax - 1; }
        if (y1 - y0 + 1 > LitWindowMax) { var mid = (y0 + y1) / 2; y0 = mid - LitWindowMax / 2; y1 = y0 + LitWindowMax - 1; }
        s.wx0 = x0;
        s.wy0 = y0;
        s.ww = x1 - x0 + 1;
        s.wh = y1 - y0 + 1;
    }

    // A cell whose chunk the cache holds (the lit floor reads no other: it never generates a chunk, and never meets a zone the map
    // has not met, since the cache's ZoneOf records a zone's tier and its Run! room at the first meeting).
    static bool Generated(FrontRoomsMapWorld map, GridCoord cell) => map.Cache.TryGetGenerated(MapGrid.ChunkOf(cell), out _);

    // One row of the window: each cell's solid flag (reserved, or in a chunk not generated: no lamp, every edge solid), or (second
    // pass) the east and north edges of its cells i0..i1 - 1 as the wall rows see them.
    static void ReservedRow(FrontRoomsMapWorld map, Scratch s, int j)
    {
        for (var i = 0; i < s.ww; i++)
        {
            var cell = new GridCoord(s.wx0 + i, s.wy0 + j);
            s.reservedCell[j * s.ww + i] = !Generated(map, cell) || map.IsReserved(cell);
        }
    }

    static void EdgeRow(FrontRoomsMapWorld map, Scratch s, int j, int i0, int i1)
    {
        for (var i = i0; i < i1; i++)
        {
            var idx = j * s.ww + i;
            EdgeRecord(map, s, i, j, false, out s.eK[idx], out s.eLo[idx], out s.eHi[idx], out s.eHead[idx], out s.eSill[idx]);
            EdgeRecord(map, s, i, j, true, out s.nK[idx], out s.nLo[idx], out s.nHi[idx], out s.nHead[idx], out s.nSill[idx]);
        }
    }

    // The east (north false) or north edge of the window's cell (i, j), as FrontRoomsMapWorld.WallRows' ComputeEdge sees it: a
    // reserved cell's edge, a wall and a shut door solid (every door is taken as shut); an open edge open, but a portal (pilasters
    // and a bulkhead header) between two themes; an arch its built span under min(ArchTop, the higher ceiling - ArchHeaderMin); a
    // window its 1.4 m span between WindowSill and WindowTop. lo, hi: metres along the edge from its west or south end; head,
    // sill: heights in the plan's frame.
    static void EdgeRecord(FrontRoomsMapWorld map, Scratch s, int i, int j, bool north, out byte kind, out float lo, out float hi, out float head, out float sill)
    {
        lo = 0f; hi = MapGrid.CellSize; head = 0f; sill = 0f;
        kind = EdgeSolid;
        var bi = north ? i : i + 1;
        var bj = north ? j + 1 : j;
        if (bi >= s.ww || bj >= s.wh) return;
        if (s.reservedCell[j * s.ww + i] || s.reservedCell[bj * s.ww + bi]) return;
        var a = new GridCoord(s.wx0 + i, s.wy0 + j);
        var b = new GridCoord(s.wx0 + bi, s.wy0 + bj);
        var floor = map.CellCenter(a).y;
        var za = map.ZoneOf(a);
        var zb = map.ZoneOf(b);
        var ca = MapGrid.CeilingHeight(za.height);
        var cb = MapGrid.CeilingHeight(zb.height);
        switch (map.EffectiveEdge(a, b))
        {
            case EdgeKind.Open:
                if (za.theme != zb.theme)
                {
                    kind = EdgeOpening;
                    lo = PortalPilaster;
                    hi = MapGrid.CellSize - PortalPilaster;
                    head = floor + Mathf.Min(ca, cb) - PortalHeader;
                    sill = floor;
                }
                else kind = EdgeOpen;
                return;
            case EdgeKind.Arch:
            {
                var w = map.ArchWidthBetween(a, b);
                if (w <= .05f) return;
                var at = Snap(map.CrossingPoint(a, b), s.origin);
                var start = north ? (a.x - s.originCell.x) * MapGrid.CellSize - MapGrid.CellSize * .5f : (a.y - s.originCell.y) * MapGrid.CellSize - MapGrid.CellSize * .5f;
                var centre = (north ? at.x : at.z) - start;
                kind = EdgeOpening;
                lo = centre - w * .5f;
                hi = centre + w * .5f;
                head = floor + Mathf.Min(ModuleUnits.ArchTop, Mathf.Max(ca, cb) - ModuleUnits.ArchHeaderMin);
                sill = floor;
                return;
            }
            case EdgeKind.Window:
                kind = EdgeOpening;
                lo = (MapGrid.CellSize - ModuleUnits.WindowWidth) * .5f;
                hi = lo + ModuleUnits.WindowWidth;
                head = floor + ModuleUnits.WindowTop;
                sill = floor + ModuleUnits.WindowSill;
                return;
            default:
                return;
        }
    }

    // The window's edge record (false outside it: solid).
    static bool EdgeAt(Scratch s, bool north, int cx, int cy, out byte kind, out float lo, out float hi, out float head, out float sill)
    {
        var i = cx - s.wx0;
        var j = cy - s.wy0;
        kind = EdgeSolid; lo = 0f; hi = 0f; head = 0f; sill = 0f;
        if (i < 0 || j < 0 || i >= s.ww || j >= s.wh) return false;
        var idx = j * s.ww + i;
        if (north) { kind = s.nK[idx]; lo = s.nLo[idx]; hi = s.nHi[idx]; head = s.nHead[idx]; sill = s.nSill[idx]; }
        else { kind = s.eK[idx]; lo = s.eLo[idx]; hi = s.eHi[idx]; head = s.eHead[idx]; sill = s.eSill[idx]; }
        return true;
    }

    // A lattice point (the south-west corner of cell (li, lj)) is a post where any edge meeting it is not open (the wall rows'
    // 0.16 m squares).
    static bool Post(Scratch s, int li, int lj)
    {
        byte k; float lo, hi, hd, sl;
        if (!EdgeAt(s, false, li - 1, lj, out k, out lo, out hi, out hd, out sl) || k != EdgeOpen) return true;
        if (!EdgeAt(s, false, li - 1, lj - 1, out k, out lo, out hi, out hd, out sl) || k != EdgeOpen) return true;
        if (!EdgeAt(s, true, li, lj - 1, out k, out lo, out hi, out hd, out sl) || k != EdgeOpen) return true;
        if (!EdgeAt(s, true, li - 1, lj - 1, out k, out lo, out hi, out hd, out sl) || k != EdgeOpen) return true;
        return false;
    }

    static float Smooth(float a, float b, float x)
    {
        var t = Mathf.Clamp01((x - a) / Mathf.Max(b - a, 1e-6f));
        return t * t * (3f - 2f * t);
    }

    // How much of lamp li's light reaches the floor point p (the plan's frame) past the maze's edges, as FRWallRowVis decides it:
    // the horizontal ray from the lamp to p walked cell by cell (Amanatides-Woo); a solid edge, a post or an opening's wall part
    // stops it; the first opening it crosses must pass it between its sill and its head (the ray's height there, linear from the
    // lamp to p nudged FloorNudge up).
    static float Vis(Scratch s, int li, Vector3 p, GridCoord pc)
    {
        int cx = s.lampCx[li], cy = s.lampCy[li];
        if (cx == pc.x && cy == pc.y) return 1f;
        const float C = MapGrid.CellSize, H = MapGrid.CellSize * .5f;
        float ax = s.lampX[li], az = s.lampZ[li], ay = s.lampY[li];
        float dx = p.x - ax, dz = p.z - az;
        int sx = dx > 0f ? 1 : dx < 0f ? -1 : 0, sz = dz > 0f ? 1 : dz < 0f ? -1 : 0;
        // the lamp hangs over its cell's centre: its first lines are half a cell away
        var tMaxX = sx != 0 ? H / Mathf.Abs(dx) : float.PositiveInfinity;
        var tMaxZ = sz != 0 ? H / Mathf.Abs(dz) : float.PositiveInfinity;
        var tDeltaX = sx != 0 ? C / Mathf.Abs(dx) : float.PositiveInfinity;
        var tDeltaZ = sz != 0 ? C / Mathf.Abs(dz) : float.PositiveInfinity;
        var py = p.y + FloorNudge;
        var vis = 1f;
        var first = true;
        int ox = s.originCell.x, oy = s.originCell.y;
        for (var guard = 0; guard < 64; guard++)
        {
            if (cx == pc.x && cy == pc.y) return vis;
            byte kind; float lo, hi, head, sill;
            if (Mathf.Abs(tMaxX - tMaxZ) < 1e-5f)
            {
                // through a lattice point: a post there, or no way round it, stops the ray
                var li2 = sx > 0 ? cx + 1 : cx;
                var lj2 = sz > 0 ? cy + 1 : cy;
                if (Post(s, li2, lj2)) return 0f;
                cx += sx;
                cy += sz;
                tMaxX += tDeltaX;
                tMaxZ += tDeltaZ;
                continue;
            }
            var acrossX = tMaxX < tMaxZ;
            var t = acrossX ? tMaxX : tMaxZ;
            if (t > 1f + 1e-4f) return vis;
            var nx = acrossX ? cx + sx : cx;
            var ny = acrossX ? cy : cy + sz;
            // an east edge belongs to the west cell, a north edge to the south one
            var ex = acrossX ? Mathf.Min(cx, nx) : cx;
            var ey = acrossX ? cy : Mathf.Min(cy, ny);
            if (!EdgeAt(s, !acrossX, ex, ey, out kind, out lo, out hi, out head, out sill) || kind == EdgeSolid) return 0f;
            // where along the edge (m from its south or west end) the ray crosses it
            var along = acrossX ? az + dz * t - ((ey - oy) * C - H) : ax + dx * t - ((ex - ox) * C - H);
            if (along < PostHalf && Post(s, acrossX ? ex + 1 : ex, acrossX ? ey : ey + 1)) return 0f;
            if (along > C - PostHalf && Post(s, acrossX ? ex + 1 : ex + 1, acrossX ? ey + 1 : ey + 1)) return 0f;
            if (kind == EdgeOpening)
            {
                if (along < lo || along > hi) return 0f;
                if (first)
                {
                    var h = ay + (py - ay) * t;
                    vis *= Smooth(sill - OpenSoft, sill + OpenSoft, h) * (1f - Smooth(head - OpenSoft, head + OpenSoft, h));
                    first = false;
                    if (vis <= 0f) return 0f;
                }
            }
            cx = nx;
            cy = ny;
            if (acrossX) tMaxX += tDeltaX;
            else tMaxZ += tDeltaZ;
        }
        return vis;
    }

    // The lamps of one window row (its cells i0..i1 - 1): every cell that is not reserved and whose lamp gives light in normal power (its temperament),
    // over its cell's centre LampDrop under the ceiling, its theme's intensity (x LampTallGain and LampRangeTall in Tall halls) x
    // its level x its colour's luminance. LampModeOf reads the four neighbours' zones (the light lead's border rule): a cell is read
    // only when their chunks are generated too (else no lamp: such a cell is a chunk or more from any unit's pools).
    static void LampRow(FrontRoomsMapWorld map, Scratch s, int j, int i0, int i1)
    {
        for (var i = i0; i < i1 && s.lampCount < LampMax; i++)
        {
            if (s.reservedCell[j * s.ww + i]) continue;
            var cell = new GridCoord(s.wx0 + i, s.wy0 + j);
            if (!Generated(map, new GridCoord(cell.x + 1, cell.y)) || !Generated(map, new GridCoord(cell.x - 1, cell.y))
                || !Generated(map, new GridCoord(cell.x, cell.y + 1)) || !Generated(map, new GridCoord(cell.x, cell.y - 1))) continue;
            var level = LevelOf(map.LampModeOf(cell));
            if (level <= 0f) continue;
            var zone = map.ZoneOf(cell);
            var ceiling = MapGrid.CeilingHeight(zone.height);
            var tall = ceiling > LampTallAbove;
            LampOfTheme(zone.theme, out var intensity, out var lum);
            var at = Local(map, cell, s.origin);
            var k = s.lampCount++;
            s.lampX[k] = at.x;
            s.lampY[k] = at.y + ceiling - ModuleUnits.LampDrop;
            s.lampZ[k] = at.z;
            s.lampI[k] = intensity * (tall ? LampTallGain : 1f) * level * lum;
            var range = tall ? LampRangeTall : LampRange;
            s.lampR2[k] = range * range;
            s.lampCx[k] = cell.x;
            s.lampCy[k] = cell.y;
        }
    }

    // The lit floor at p (the plan's frame; luminance): the window's lamps as URP lights a spot (1/d^2 x its range window x the
    // spot's squared ramp, the floor's cosine), each by Vis, plus AmbientFloor.
    static float LitAt(Scratch s, Vector3 p)
    {
        var pc = CellOfLocal(s, p.x, p.z);
        var sum = 0f;
        for (var i = 0; i < s.lampCount; i++)
        {
            var dy = s.lampY[i] - p.y;
            if (dy <= 0f) continue;
            var dx = p.x - s.lampX[i];
            var dz = p.z - s.lampZ[i];
            var d2 = dx * dx + dz * dz + dy * dy;
            if (d2 >= s.lampR2[i]) continue;
            var cos = dy / Mathf.Sqrt(d2);
            var spot = Mathf.Clamp01((cos - LampCosOuter) * LampInvSpot);
            spot *= spot;
            if (spot <= 0f) continue;
            var fr = d2 / s.lampR2[i];
            var w = Mathf.Clamp01(1f - fr * fr);
            w *= w;
            var e = s.lampI[i] * cos / d2 * spot * w;
            if (e <= 1e-6f) continue;
            sum += e * Vis(s, i, p, pc);
        }
        return sum + AmbientFloor;
    }

    // The lit floor on a footprint's grid, bilinear at p.
    static float LitOnGrid(float[] g, Vector4 box, Vector3 p)
    {
        const int G = LitGrid;
        var wx = box.y - box.x;
        var wz = box.w - box.z;
        var u = wx > 1e-4f ? Mathf.Clamp01((p.x - box.x) / wx) * (G - 1) : 0f;
        var v = wz > 1e-4f ? Mathf.Clamp01((p.z - box.z) / wz) * (G - 1) : 0f;
        var i0 = Mathf.Min(G - 2, Mathf.FloorToInt(u));
        var j0 = Mathf.Min(G - 2, Mathf.FloorToInt(v));
        var fu = u - i0;
        var fv = v - j0;
        var a = Mathf.Lerp(g[j0 * G + i0], g[j0 * G + i0 + 1], fu);
        var b = Mathf.Lerp(g[(j0 + 1) * G + i0], g[(j0 + 1) * G + i0 + 1], fu);
        return Mathf.Lerp(a, b, fv);
    }

    static Vector3 FinePoint(Vector4 box, float floorY, int i, int j)
    {
        var n = PeakSamples;
        var dxs = (box.y - box.x) / n;
        var dzs = (box.w - box.z) / n;
        return new Vector3(box.x + (i + .5f) * dxs, floorY, box.z + (j + .5f) * dzs);
    }

    // The beams' intensities from the floor they light in normal power: the window's edges and lamps, each beam's lit-floor grid,
    // its own most lit core point at PoolPeak, then both heads together where their pools meet (the pair scaled down as one).
    // Smooth step: a worker loop (its request: s.lgPlan; a DoneMark at its end, the early end a goto Done).
    static IEnumerator LightLoop(Scratch s)
    {
        for (;;)
        {
            var map = s.map;
            var plan = s.lgPlan;
            plan.litLamps = 0;
            if (plan.beamCount <= 0) goto Done;
            int x0 = int.MaxValue, y0 = int.MaxValue, x1 = int.MinValue, y1 = int.MinValue;
            for (var bi = 0; bi < plan.beamCount; bi++)
            {
                var box = plan.beams[bi].footprintLocal;
                var lo = CellOfLocal(s, box.x, box.z);
                var hi = CellOfLocal(s, box.y, box.w);
                x0 = Mathf.Min(x0, lo.x); y0 = Mathf.Min(y0, lo.y);
                x1 = Mathf.Max(x1, hi.x); y1 = Mathf.Max(y1, hi.y);
            }
            Window(s, x0, y0, x1, y1);
            for (var j = 0; j < s.wh; j++)
            {
                ReservedRow(map, s, j);
                if (Due(s, Part.Reserved, false)) yield return null;
            }
            if (Due(s, Part.Reserved, true)) yield return null;
            // the edges and the lamps a third of a row at a time (a row is up to LitWindowMax cells)
            var third = (s.ww + 2) / 3;
            for (var j = 0; j < s.wh; j++)
            {
                for (var i0 = 0; i0 < s.ww; i0 += third)
                {
                    EdgeRow(map, s, j, i0, Mathf.Min(s.ww, i0 + third));
                    if (i0 + third < s.ww && Due(s, Part.Edges, false)) yield return null;
                }
                if (Due(s, Part.Edges, true)) yield return null;
            }
            s.lampCount = 0;
            for (var j = 0; j < s.wh; j++)
            {
                for (var i0 = 0; i0 < s.ww; i0 += third)
                {
                    LampRow(map, s, j, i0, Mathf.Min(s.ww, i0 + third));
                    if (i0 + third < s.ww && Due(s, Part.Lamps, false)) yield return null;
                }
                if (Due(s, Part.Lamps, true)) yield return null;
            }
            plan.litLamps = s.lampCount;
            // each beam's lit floor on a LitGrid x LitGrid grid over its footprint's bounds (never under MinLitFloor)
            for (var bi = 0; bi < plan.beamCount; bi++)
            {
                var b = plan.beams[bi];
                var box = b.footprintLocal;
                var g = s.litGrid[bi];
                for (var gj = 0; gj < LitGrid; gj++)
                for (var gi = 0; gi < LitGrid; gi++)
                {
                    var p = new Vector3(Mathf.Lerp(box.x, box.y, gi / (float)(LitGrid - 1)), b.floorY, Mathf.Lerp(box.z, box.w, gj / (float)(LitGrid - 1)));
                    g[gj * LitGrid + gi] = Mathf.Max(MinLitFloor, LitAt(s, p));
                    if (Due(s, Part.LitGrid, true)) yield return null;
                }
            }
            // each beam alone: its core's most lit point (the heads' light over the lit floor) at PoolPeak
            var n = PeakSamples;
            for (var bi = 0; bi < plan.beamCount; bi++)
            {
                var b = plan.beams[bi];
                var fine = bi == 0 ? s.fineA : s.fineB;
                var box = b.footprintLocal;
                var g = s.litGrid[bi];
                var maxRatio = 0f;
                var peakE = 0f;
                var peakAt = -1f;
                for (var j = 0; j < n; j++)
                {
                    for (var i = 0; i < n; i++)
                    {
                        var p = FinePoint(box, b.floorY, i, j);
                        var e = FloorLightLocal(b, p);
                        fine[j * n + i] = e;
                        if (e < .5f * b.peak1) continue;
                        var lit = LitOnGrid(g, box, p);
                        maxRatio = Mathf.Max(maxRatio, e * HeadLuminance / lit);
                        if (e > peakAt) { peakAt = e; peakE = lit; }
                    }
                    if (Due(s, Part.Peak, true)) yield return null;
                }
                b.normal = peakE;
                b.intensity = maxRatio > 0f ? Mathf.Min(MaxIntensity, PoolPeak / maxRatio) : b.legacyIntensity;
            }
            // both heads where their pools meet: the pair scaled so the sum peaks at PoolPeak
            var worst = 0f;
            for (var bi = 0; bi < plan.beamCount; bi++)
            {
                var b = plan.beams[bi];
                var other = plan.beamCount > 1 ? plan.beams[1 - bi] : null;
                var fine = bi == 0 ? s.fineA : s.fineB;
                var box = b.footprintLocal;
                var g = s.litGrid[bi];
                var own = 0f;
                for (var j = 0; j < n; j++)
                {
                    for (var i = 0; i < n; i++)
                    {
                        var e = fine[j * n + i];
                        if (e < .5f * b.peak1) continue;
                        var p = FinePoint(box, b.floorY, i, j);
                        var heads = b.intensity * e + (other != null ? other.intensity * FloorLightLocal(other, p) : 0f);
                        own = Mathf.Max(own, heads * HeadLuminance / LitOnGrid(g, box, p));
                    }
                    if (Due(s, Part.Share, true)) yield return null;
                }
                b.share = own;
                worst = Mathf.Max(worst, own);
            }
            if (worst > PoolPeak * (1f + 1e-4f))
            {
                var k = PoolPeak / worst;
                for (var bi = 0; bi < plan.beamCount; bi++)
                {
                    plan.beams[bi].intensity *= k;
                    plan.beams[bi].share *= k;
                }
            }
        Done:
            yield return DoneMark;
        }
    }

    // ---------------------------------------------------------------- tools: the lit floor anywhere
    static Scratch toolLit;

    /// <summary>
    /// Tools (the captures): the lit floor the plans solve against at a world floor point (luminance: the map's lamps as the map
    /// lights them in normal power, each stopped by the wall rows' rule, plus the ambient; not clamped to MinLitFloor), and how
    /// many lamps the window held.
    /// </summary>
    public static float LitFloorForTools(FrontRoomsMapWorld map, Vector3 world, out int lamps)
    {
        lamps = 0;
        if (map == null || map.Cache == null) return float.NaN;
        if (toolLit == null) toolLit = new Scratch();
        var s = toolLit;
        var cell = map.CellOf(world);
        var o = map.CellCenter(cell);
        o.y = 0f;
        s.origin = o;
        s.originCell = cell;
        Window(s, cell.x, cell.y, cell.x, cell.y);
        for (var j = 0; j < s.wh; j++) ReservedRow(map, s, j);
        for (var j = 0; j < s.wh; j++) EdgeRow(map, s, j, 0, s.ww);
        s.lampCount = 0;
        for (var j = 0; j < s.wh; j++) LampRow(map, s, j, 0, s.ww);
        lamps = s.lampCount;
        return LitAt(s, new Vector3(world.x - o.x, map.CellCenter(cell).y, world.z - o.z));
    }
}
