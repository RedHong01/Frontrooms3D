using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// SP7 #3's LIVING WALL (research/level_space/75_living_wall.md; lever h on #3's N, rows 21-24). Red, 2026-11-12 18:54 in the
/// level-space chat, on the let-go of row 1: "目前砖块裂解和从新合并的效果做的比较机械，我希望能够强调这个空间像是活的一样。比如说这种
/// 砖块的reform能够不只是门附近，也会影响前面距离玩家比较近的一些距离的砖块的区域。" Owned and driven by
/// FrontRoomsStructuresRunEndLightLeaves; scene 4 only (RULES 5b), inert for the game and the shipped build.
///
/// Three levels, each including the one before (75 section 6):
///   END (活的尽头): the same ~90 head-wall blocks as c2 LET GO, as real chamfered blocks that cast shadows, moved by fields and
///     springs instead of one curve: a shiver at the first clack; the lift spreads from the door frame outward with a ragged
///     edge, each block dipping before it pops (anticipation); the cloud drifts on one shared slow current (neighbours move
///     together, no per-block sine) and carries the door's acceleration as inertia (it trails at the start and surges past
///     its place at the brake); it re-forms from the door's jambs outward and upward, each block only after the two under
///     it, arriving on a spring with a small overshoot.
///   CORRIDOR (活的走廊, the page's REC): both side walls become real blocks, cut on the wall paint's own grid and painted with
///     it (at rest they are the wall), with raw concrete sides and the wall's dark cavity behind, and they split and re-form
///     as the head wall does, close to the wall (v6, after Red's "看起来不像是墙壁在有机的重组，只是单纯的贴图在发生变化"): the shiver
///     near the door; LOOSEN with the leave front from the walker's feet (each block 2-22 cm out of its bed, turned, slid
///     toward the door, a hole behind it); HOVER while the end travels (a slow drift); the reach (blocks just behind the moving
///     end drawn after it); RE-FORM after the landing from the end back toward the walker at 8 m/s, each block only once the
///     blocks it rests on are 60 % home (the wall grows back up out of the floor).
///   SEES (它看见你): the corridor, and after the trip the wall answers the walker: 3-5 m ahead of it (where a sprinter can read
///     wall motion) the blocks shy up to 10 cm into the cavity and turn their faces toward it, the hollow running ahead down
///     both walls; standing still, the blocks nearest breathe toward it (2.0 s in, 3.0 s out: half the alarm's tempo).
/// Rules kept: the floor never moves; colliders are the frame's (no block has one); a block comes out at most 24 cm and never
/// within 0.5 m of the walker's eye; fixtures pin the blocks behind them (every renderer near a wall plane, the bumper rail, units, frames, the
/// cabinet, the EMT); the bottom course stays with the cove; F (Reduce Flashing) calms it as it calms the let-go (no living
/// motion; what is out folds home over 1 s). No sound, no light added. The dress's flat side-wall finishes are disabled in
/// CORRIDOR and SEES rows only (the frame puts every renderer's enabled state back before each reset).
/// </summary>
public sealed class FrontRoomsStructuresRunEndLivingWall
{
    public enum Level { Off, End, Corridor, Sees }

    // ================================================================ the skin (75 section 6.1)

    /// <summary>Block faces on the lower tone's plane (the clear width stays today's); the wall's dark cavity a block's depth
    /// behind the face (v6: a block that comes out leaves a hole; at rest the blocks meet edge to edge and hide it); a
    /// shadow-only proxy behind that (the hidden shell's shadows: no light leaks in).</summary>
    const float FaceX = 1.418f, BedBack = .195f, ProxyBack = .23f;
    /// <summary>Run! B's block as the wall's own paint draws it (Run_Block_A.png, world-projected through FrontRoomsSurface's
    /// PlanarFrame: a 0.4 m tile of two 0.2 m courses, the lower course's joints at u 0, the upper's at u 0.5; read for 75 on
    /// 2026-11-12): courses on world y = 0.2 k, joints on world z (x on the head) = 0.4 m, half a block on in every odd course.
    /// Every block is cut on that grid, so it lies exactly on a block the wall draws (Red 2026-11-12: "砖块应该紧密贴合瓷砖，不
    /// 应该错位的啊"): neighbours meet edge to edge (no seam: a 2 mm one read as a black hairline in render 2, the gap's walls in
    /// shadow), no arris (render 3: even 0.8 mm drew a darker line on every joint); 0.19 m deep. At rest the blocks are the
    /// wall, pixel for pixel but for sub-pixel cracks.</summary>
    const float Len = .40f, Course = .20f, Joint = 0f, Depth = .19f, Chamfer = 0f, HeadDepth = .156f;
    const float SkinZ0 = .09f, SkinZ1 = 42.0f, SkinTop = 2.9f, LowerTop = 1.2f;
    /// <summary>The head's blocks face the walker: the mesh's face (+Z) turned to -z.</summary>
    static readonly Quaternion HeadBase = Quaternion.Euler(0f, 180f, 0f);
    /// <summary>A renderer whose bounds come within this of a wall plane pins the blocks behind it (with a 30 mm margin).</summary>
    const float PinReach = .30f, PinMargin = .03f;

    // ================================================================ the side walls' motion (75 sections 5 and 8.3; motion_tech.md)

    // v6 (Red 2026-11-12 ~21:3x on render 5's gill tips: "目前墙壁砖块的运动效果有一些奇怪，看起来不像是墙壁在有机的重组，只是单纯的贴图
    // 在发生变化"): the side walls split and re-form for real, as the head wall does, close to the wall: LOOSEN with the leave
    // front (blocks come 2-22 cm out of their beds, turn, slide toward the door; the cavity behind shows, the blocks' raw
    // concrete sides show), HOVER while the end travels (a slow drift), RE-FORM from the end back toward the walker after the
    // landing, each block only once the blocks it rests on are 60 % home (the wall grows back up out of the floor, raggedly).

    /// <summary>Each block a second-order system (t3ssel8r's form, motion_tech.md 1.1): 1.4-1.9 Hz, zeta 0.55-0.65 (about 8 %
    /// past its place: fleshy), from a smooth field; ringing f sqrt(1 - zeta^2) under 1.6 Hz (the flash rule's 3 a second).</summary>
    const float WallHzMin = 1.4f, WallHzMax = 1.9f, WallZetaMin = .55f, WallZetaMax = .65f;
    /// <summary>Home again: the approach at 1.5 Hz, zeta 0.85; the last 2 cm at 2.5 Hz, zeta 0.58 (a 3-5 mm landing bounce).</summary>
    const float HomeHz = 1.5f, HomeZeta = .85f, WallLandHz = 2.5f, WallLandZeta = .58f, WallLandNear = .02f, WallHomeShare = .6f;
    /// <summary>F folds everything home: critically damped, about 1 s.</summary>
    const float CalmHz = 1.6f, CalmZeta = 1.0f;
    /// <summary>The loose pose: out of the bed 2-22 cm (a field, cubed toward the small end: most blocks a little, some far), a
    /// slide of 2-8 cm toward the door, -3..+3 cm up, a turn of up to 9 deg (yaw), 7 deg (top out) and 6 deg (in the wall's
    /// plane), each from its own smooth field, so neighbours move alike and the relief has lobes; the hover drifts 5 mm and
    /// 0.8 deg on two incommensurate slow components (0.13 and 0.27 Hz).</summary>
    const float LooseOutMin = .02f, LooseOutMax = .22f, LooseSlideMin = .02f, LooseSlideMax = .08f, LooseRise = .03f;
    const float LooseYaw = 9f, LoosePitch = 7f, LooseRoll = 6f, HoverAmp = .005f, HoverTurn = .8f, HoverHz1 = .13f, HoverHz2 = .27f;
    /// <summary>Never closer than 0.5 m to the eye: a block level with the walker (within 1.5 m along the wall) comes out at most
    /// (its wall's distance to the eye - 0.5 m); into the cavity at most 12 cm (the bow), out at most 24 cm.</summary>
    const float EyeMargin = .5f, EyeAlong = 1.5f, MinU = -.12f, MaxU = .24f, HeadEdgeMax = .016f;
    /// <summary>The longest a block hovers when no landing comes to call it home (a HAUL or a reset mid-way).</summary>
    const float HoverMax = 9f;

    /// <summary>B1 the shiver at the first clack: 1.6 mm, 0.32 s, a 17 Hz noise, side-wall blocks within 5 m of the rest line
    /// (falling off), every head-wall block.</summary>
    const float ShiverAmp = .0016f, ShiverTime = .32f, ShiverHz = 17f, ShiverReach = 5f;
    /// <summary>B2 the loosening: a front from the walker's feet at the trip at the leave front's 12 m/s (the light and the wall
    /// on one driver; it starts in the walker's red pocket), a ragged edge (+-0.15 s from a smooth field) and 12 % of blocks
    /// 0.06-0.14 s early, so the front jumps as a honeybee shimmer's does (motion_tech.md 1.3); each block first sinks 1.5 cm
    /// into its bed for 0.08 s (the wind-up), then comes out on its spring.</summary>
    const float WakeJitter = .15f, FrontSpeedDefault = 12f, WindUpDepth = .015f, WindUpTime = .08f, EarlyShare = .12f, EarlyMin = .06f, EarlyMax = .14f;
    /// <summary>B3 the reach: while the end moves, blocks up to about 3 m behind its face (the walker's side) are drawn after it:
    /// 12 cm along the wall, 6 cm out, faces turned 8 deg toward it, peaking 0.5 m behind the face, x its speed over 8 m/s.</summary>
    const float ReachSlide = .12f, ReachOut = .06f, ReachTurn = 8f, ReachPeak = .5f, ReachWidth = 1.2f, ReachSpeed = 8f;
    /// <summary>B5 the re-form: after the landing a front from the final line back toward the walker at 8 m/s (+-0.07 s) calls
    /// the blocks home.</summary>
    const float RecoilSpeed = 8f;
    /// <summary>B7 (SEES): the bow, up to 10 cm INTO the cavity with the faces turned 6 deg toward the walker, centred 4 m ahead
    /// of the feet over 1.8 m (side-wall motion is legible only 3-8 m ahead at a sprint, where it sweeps 12-40 deg/s; abeam it
    /// streams past at about 220 deg/s: 1.8), fuller on the nearer wall, x the walker's pace over 2.5 m/s; the breath toward a
    /// walker standing still (under 0.4 m/s): 2 cm within 1.3 m of the eye, 2.0 s in, 3.0 s out (half the alarm's tempo).</summary>
    const float BowAmp = .10f, BowTurn = 6f, BowAhead = 4f, BowLen = 1.8f, BowWall = .9f, BowSpeed = 2.5f;
    const float BreathAmp = .02f, BreathReach = 1.3f, BreathIn = 2.0f, BreathOut = 3.0f, StillSpeed = .4f;

    // ================================================================ the head wall's cloud (END and up; 75 section 6.2)

    /// <summary>The lift: 22-40 mm and 1.5-4.5 deg (fields), spreading from the door frame outward over 0.32 s (+-0.08 s, 12 %
    /// early), each block on a spring (2.8 Hz, zeta 0.55: 13 % past, ringing 2.3 Hz) that first sinks 18 % of its lift for
    /// 0.08 s (the wind-up: a step target through r gives no dip at 60 fps, so the dip is in the target).</summary>
    const float LiftMin = .022f, LiftMax = .040f, TiltMin = 1.5f, TiltMax = 4.5f, LiftSpan = .32f, LiftJitter = .08f;
    const float LiftHz = 2.8f, LiftZeta = .55f, LiftDip = .18f, LiftDipLead = .08f;
    /// <summary>The cloud: a depth from a smooth field over -0.55..+1.25 m (blocks round the door only behind it, +0.16..+1.25),
    /// a turn of 3-12 deg sharing its sign with its neighbours, a spread of 7 / 5 cm; the shared current 45 mm from two
    /// incommensurate components (0.28 Hz over 1.1 m, 0.13 Hz over 1.9 m: nothing loops, motion_tech.md 1.9); the expansion
    /// staggered over the ramp-up by a field (0.6-1.4 x).</summary>
    const float DepthNear = -.55f, DepthFar = 1.25f, DoorColumn = .80f, DoorColumnDepth = .16f, TurnMin = 3f, TurnMax = 12f;
    const float SpreadX = .07f, SpreadY = .05f, FlowAmp = .045f, FlowHz = .28f, FlowWave = 1.1f, FlowHz2 = .13f, FlowWave2 = 1.9f, ExpandSpread = .35f;
    /// <summary>Following the cloud's place in the end's frame: 1.2-1.6 Hz, zeta 0.60-0.72 (render 2: at 0.8-1.1 Hz the cloud had
    /// barely left the wall 0.7 s in); the end's acceleration acts on every block as inertia (it trails at the start, surges at
    /// the brake: about 0.16-0.28 m at 16 m/s^2). The expansion starts at the door frame and spreads outward (0.35 s across).</summary>
    const float CloudHzMin = 1.2f, CloudHzMax = 1.6f, CloudZetaMin = .60f, CloudZetaMax = .72f;
    /// <summary>The re-form from the brake: the bottom course from the door's jambs outward (0.09 s per 0.4 m), every block above
    /// once the blocks it rests on are 60 % home, plus 0.02-0.06 s (a field): a growth front, never a raster (motion_tech.md
    /// 1.10). The approach at 1.6 Hz, zeta 0.85 (well damped over up to 1.3 m); the last 3 cm at 2.5 Hz, zeta 0.58: a 3-5 mm
    /// landing bounce; the turn at zeta 0.55. The brake's push reaches a seating block at 0.3 (it lands, it is not thrown).</summary>
    const float SeatLead = .05f, SeatPerJamb = .09f, SeatGapMin = .02f, SeatGapMax = .06f, SeatJitter = .02f, HomeShare = .6f;
    const float SeatHz = 1.6f, SeatZeta = .85f, LandHz = 2.5f, LandZeta = .58f, LandNear = .03f, SeatTurnZeta = .55f, SeatInertia = .3f;
    /// <summary>The door's window and the corridor's section (as c2: the leaf, the casing and the lite clear at any depth).</summary>
    const float WindowX = .71f, WindowY = 2.35f, SectionX = 1.38f, SectionY = 2.86f, CasingHalf = .56f, DoorHead = 2.2f;

    // ================================================================ state

    readonly FrontRoomsStructuresRunEnd owner;
    Level level = Level.Off;
    Material paintLower, paintUpper, mortar, core, cavity;
    // The last frame's count (the harness's state line): awake side-wall blocks, the largest swell (m) and tip (deg).
    int diagAwake, diagLoose, diagHoming;
    float diagMaxU, diagMaxTip;

    // The side walls (built the first time a CORRIDOR or SEES row is armed).
    Transform skinRoot;
    bool skinBuilt, skinFailed;
    Transform[] st;
    Renderer[] sr;
    Vector3[] sSeat;
    Quaternion[] sBase;
    float[] sSide, sZ, sY, sH, sHz, sZeta, sJit, sOut, sSlide, sRise, sYaw, sPitch, sRoll, sPhase, sLoose, sHomeAt, sFrom;
    bool[] sPinned, sAwake;
    int[] sStrip;
    int[][] sBelow;
    // Per block: out (m), along the wall toward +z (m), up (m), top out (deg), yaw (deg), roll (deg); their speeds and last targets.
    float[] su, suv, ss, ssv, sv, svv, sp, spv, sw, swv, sq, sqv, sxu, sxs, sxv, sxp, sxw, sxq;
    readonly List<Renderer> hiddenFinishes = new List<Renderer>();

    // The head wall's cloud.
    Transform cloudRoot;
    Transform[] et;
    Renderer[] er;
    float[] eX, eY, eHalfW, eHalfH, eLift, eTilt, eDepth, eTurn, eSpX, eSpY, eHz, eZeta, eLiftAt, eSeatAt, eStagger, ePhase, eRadial;
    Vector3[] eTiltAxis, eTurnAxis;
    float[] ex, ey, ez, evx, evy, evz, ea, eva, eb, evb, exPrev, eyPrev, ezPrev, eaPrev, ebPrev, eLiftV, eLiftS, eFrom;
    int[][] eBelow;
    bool cloudReady, cloudFailed, cloudOn, seatsPlanned;
    float cloudTell = -1f, cloudTravel = -1f, cloudLand = -1f, cloudHide = -1f, cloudCalm = -1f, cloudRamp = .5f, cloudDone = -1f;

    // The trip (room.Clock times for the strips' fronts; frame.time for the rest).
    bool tripped, calm;
    float frontFrom, frontSpeed = FrontSpeedDefault, tellAt = -1f, landAt = -1f, finalLine, restLine, calmAt = -1f;
    float tellClock = -1f, landClock = -1f, lastNow;

    public FrontRoomsStructuresRunEndLivingWall(FrontRoomsStructuresRunEnd owner) { this.owner = owner; }

    public Level Current => level;
    public bool CloudOn => cloudOn;
    /// <summary>The cloud's re-form ends (frame.time) once it is known; -1 before.</summary>
    public float CloudLandAt => cloudLand;

    // ================================================================ arming (the owner's Reset), exit

    /// <summary>The owner's Reset with this row's level (the frame has put every renderer, transform and active state back).</summary>
    public void Arm(FrontRoomsStructuresRunEndRoom room, Level wanted)
    {
        level = wanted;
        tripped = calm = false;
        tellAt = landAt = calmAt = tellClock = landClock = -1f;
        cloudOn = false;
        cloudTell = cloudTravel = cloudLand = cloudHide = cloudCalm = cloudDone = -1f;
        hiddenFinishes.Clear();
        if (cloudRoot != null) cloudRoot.gameObject.SetActive(false);
        var skin = level == Level.Corridor || level == Level.Sees;
        if (skin && !skinBuilt && !skinFailed)
        {
            try { BuildSkin(room); }
            catch (System.Exception e)
            {
                skinFailed = true;
                if (skinRoot != null) skinRoot.gameObject.SetActive(false);
                FrontRoomsPoolMaterials.LogOnce("SP7 #3 living skin", "SP7 #3: the living side walls failed and are left out (the row runs as END): " + e.Message);
            }
        }
        if (skin && skinBuilt)
        {
            RestSkin();
            skinRoot.gameObject.SetActive(true);
            HideFinishes(room);
        }
        else if (skinRoot != null) skinRoot.gameObject.SetActive(false);
    }

    public void Exit()
    {
        level = Level.Off;
        cloudOn = false;
        tripped = false;
        if (skinRoot != null) skinRoot.gameObject.SetActive(false);
        if (cloudRoot != null) cloudRoot.gameObject.SetActive(false);
        hiddenFinishes.Clear();
    }

    // The dress's flat side-wall finishes (the long shell's tall pieces on the two wall planes: the upper tone's shell slab and
    // the lower tone): off while the blocks stand in for them; the cove stays (the bottom course is pinned behind it).
    void HideFinishes(FrontRoomsStructuresRunEndRoom room)
    {
        var site = room.Site;
        var shell = room.LongShell;
        if (shell == null) return;
        foreach (var r in shell)
        {
            if (r == null || !r.enabled) continue;
            var b = r.bounds;
            var cx = Mathf.Abs(b.center.x - site.x);
            if (cx < FaceX - .12f || cx > FaceX + .25f || b.size.y < .6f || b.size.x > .3f) continue;
            r.enabled = false;
            hiddenFinishes.Add(r);
        }
    }

    // ================================================================ the side walls: build

    void BuildSkin(FrontRoomsStructuresRunEndRoom room)
    {
        EnsurePaint(room);
        mortar = FrontRoomsPoolMaterials.Surface("RunB_BlockMortar", new Color(.62f, .6f, .57f));
        EnsureCore(room);
        skinRoot = room.NewObject(owner, "SP7 #3 living wall: the side walls as blocks (rows 22-24)");
        skinRoot.gameObject.SetActive(false);
        var site = room.Site;
        var seats = new List<Vector3>();
        var sizes = new List<Vector2>();
        var sides = new List<float>();
        var uvs = new List<Vector2>();
        foreach (var side in new[] { -1f, 1f })
        {
            var c0 = Mathf.FloorToInt(site.y / Course + 1e-4f);
            var c1 = Mathf.CeilToInt((site.y + SkinTop) / Course - 1e-4f);
            for (var c = c0; c < c1; c++)
            {
                var y0 = Mathf.Max(0f, c * Course - site.y);
                var y1 = Mathf.Min(SkinTop, (c + 1) * Course - site.y);
                if (y1 - y0 < .03f) continue;
                var phase = ((c % 2) + 2) % 2 == 1 ? Len * .5f : 0f;
                var zw0 = site.z + SkinZ0;
                var zw1 = site.z + SkinZ1;
                var first = Mathf.Floor((zw0 - phase) / Len);
                for (var k = 0; k < 1000; k++)
                {
                    var zj = (first + k) * Len + phase;
                    if (zj > zw1 - .001f) break;
                    var a = Mathf.Max(zw0, zj);
                    var b = Mathf.Min(zw1, zj + Len);
                    if (b - a < .03f) continue;
                    var zc = (a + b) * .5f;
                    var yc = (y0 + y1) * .5f;
                    seats.Add(new Vector3(side * FaceX, yc, zc - site.z));
                    sizes.Add(new Vector2(b - a - Joint, y1 - y0 - Joint));
                    sides.Add(side);
                    // The wall's own UV at the block's centre (PlanarFrame: the east face reads (z, y), the west face (-z, y)).
                    uvs.Add(new Vector2(side > 0f ? zc : -zc, site.y + yc));
                }
            }
        }
        var n = seats.Count;
        st = new Transform[n];
        sr = new Renderer[n];
        sSeat = new Vector3[n];
        sBase = new Quaternion[n];
        sSide = new float[n];
        sZ = new float[n];
        sY = new float[n];
        sH = new float[n];
        sHz = new float[n];
        sZeta = new float[n];
        sJit = new float[n];
        sOut = new float[n]; sSlide = new float[n]; sRise = new float[n]; sYaw = new float[n]; sPitch = new float[n]; sRoll = new float[n];
        sPhase = new float[n]; sLoose = new float[n]; sHomeAt = new float[n]; sFrom = new float[n];
        sPinned = new bool[n];
        sAwake = new bool[n];
        sStrip = new int[n];
        sBelow = new int[n][];
        su = new float[n]; suv = new float[n]; ss = new float[n]; ssv = new float[n]; sv = new float[n]; svv = new float[n];
        sp = new float[n]; spv = new float[n]; sw = new float[n]; swv = new float[n]; sq = new float[n]; sqv = new float[n];
        sxu = new float[n]; sxs = new float[n]; sxv = new float[n]; sxp = new float[n]; sxw = new float[n]; sxq = new float[n];
        var pins = Pins(room);
        for (var j = 0; j < n; j++)
        {
            var seat = seats[j];
            var size = sizes[j];
            var side = sides[j];
            var go = new GameObject("living block");
            go.transform.SetParent(skinRoot, false);
            // Face plane at the seat, the body into the wall: local +Z = the corridor (the wall's normal).
            var normal = new Vector3(-side, 0f, 0f);
            var rot = Quaternion.LookRotation(normal, Vector3.up);
            go.transform.localPosition = seat;
            go.transform.localRotation = rot;
            go.AddComponent<MeshFilter>().sharedMesh = BlockMesh(room, size.x, size.y, Depth, uvs[j], false);
            var r = go.AddComponent<MeshRenderer>();
            r.sharedMaterials = new[] { seat.y < LowerTop ? paintLower : paintUpper, core };
            r.shadowCastingMode = ShadowCastingMode.Off;
            r.receiveShadows = true;
            st[j] = go.transform;
            sr[j] = r;
            sSeat[j] = seat;
            sBase[j] = rot;
            sSide[j] = side;
            sZ[j] = seat.z;
            sY[j] = seat.y;
            sH[j] = size.y;
            // Fields (neighbours alike, distant blocks different: 75 section 5.2).
            var f1 = Perlin(seat.z * .9f + side * 31f, seat.y * 1.4f);
            var f2 = Perlin(seat.z * .55f + 17f + side * 7f, seat.y * .8f + 3f);
            var f3 = Perlin(seat.z * 1.7f + 5f, seat.y * 2.3f + side * 11f);
            var f4 = Perlin(seat.z * 1.2f + 59f, seat.y * 1.9f + side * 17f);
            var f5 = Perlin(seat.z * .7f + 83f + side * 5f, seat.y * 1.1f + 29f);
            sHz[j] = Mathf.Lerp(WallHzMin, WallHzMax, f2);
            sZeta[j] = Mathf.Lerp(WallZetaMin, WallZetaMax, f3);
            // The wall's belly: fuller between 0.6 and 2.2 m; the out field cubed toward the small end (most a little, some far).
            var belly = Mathf.Clamp01(1f - Mathf.Abs(seat.y - 1.4f) / 1.6f);
            var o = Mathf.Clamp01(1.25f * f1 - .1f);
            sOut[j] = Mathf.Lerp(LooseOutMin, LooseOutMax, o * o * o) * Mathf.Lerp(.55f, 1f, belly);
            sSlide[j] = Mathf.Lerp(LooseSlideMin, LooseSlideMax, f4);
            sRise[j] = LooseRise * (2f * f5 - 1f);
            sYaw[j] = LooseYaw * (2f * f2 - 1f);
            sPitch[j] = LoosePitch * (2f * f3 - 1f);
            sRoll[j] = LooseRoll * (2f * f4 - 1f);
            sPhase[j] = 6.2831853f * f5;
            sLoose[j] = sHomeAt[j] = sFrom[j] = -1f;
            sJit[j] = WakeJitter * (2f * Perlin(seat.z * 1.3f + 41f, seat.y * 2.1f + side * 13f) - 1f);
            if (Hash01(seat.z * 1.9f + side, seat.y * 4.7f, 17) < EarlyShare) sJit[j] -= Mathf.Lerp(EarlyMin, EarlyMax, Hash01(seat.z, seat.y + side, 19));
            // The bottom course stays with the cove; fixtures pin what is behind them.
            sPinned[j] = seat.y - size.y * .5f < .05f || Pinned(pins, side, seat, size);
            sStrip[j] = -1;
        }
        // Who rests on whom: the blocks of the course below on the same wall whose spans overlap this one's.
        var byCourse = new Dictionary<long, List<int>>();
        for (var j = 0; j < n; j++)
        {
            var key = CourseKey(sSide[j], sY[j] - sH[j] * .5f);
            if (!byCourse.TryGetValue(key, out var list)) byCourse[key] = list = new List<int>();
            list.Add(j);
        }
        for (var j = 0; j < n; j++)
        {
            var below = new List<int>();
            if (byCourse.TryGetValue(CourseKey(sSide[j], sY[j] - sH[j] * .5f - Course), out var list))
            {
                var hw = sizes[j].x * .5f;
                foreach (var k in list)
                    if (Mathf.Abs(sZ[k] - sZ[j]) < hw + sizes[k].x * .5f - .01f) below.Add(k);
            }
            sBelow[j] = below.ToArray();
        }
        // The cavity (a block's depth behind the face, dark: seen only where a block has come out) and the shadow proxy.
        foreach (var side in new[] { -1f, 1f })
        {
            var normal = new Vector3(-side, 0f, 0f);
            var rot = Quaternion.LookRotation(normal, Vector3.up);
            var bed = new GameObject("living wall cavity");
            bed.transform.SetParent(skinRoot, false);
            bed.transform.localPosition = new Vector3(side * (FaceX + BedBack), SkinTop * .5f, (SkinZ0 + SkinZ1) * .5f);
            bed.transform.localRotation = rot;
            bed.AddComponent<MeshFilter>().sharedMesh = PlaneMesh(room, SkinZ1 - SkinZ0, SkinTop);
            var br = bed.AddComponent<MeshRenderer>();
            br.sharedMaterial = cavity;
            br.shadowCastingMode = ShadowCastingMode.Off;
            var proxy = GameObject.CreatePrimitive(PrimitiveType.Cube);
            proxy.name = "living wall shadow proxy";
            Object.Destroy(proxy.GetComponent<Collider>());
            proxy.transform.SetParent(skinRoot, false);
            proxy.transform.localPosition = new Vector3(side * (FaceX + ProxyBack + .02f), SkinTop * .5f, (SkinZ0 + SkinZ1) * .5f);
            proxy.transform.localScale = new Vector3(.04f, SkinTop, SkinZ1 - SkinZ0);
            var pr = proxy.GetComponent<Renderer>();
            pr.sharedMaterial = mortar;
            pr.shadowCastingMode = ShadowCastingMode.ShadowsOnly;
        }
        skinBuilt = true;
    }

    // The wall's own paint (RunB_BlockLower / Upper, the dress's and the head's), copied with mesh UV on: the same maps, detail
    // and macro tone read through each block's own UV (the wall's world UV at its seat), so a block at rest is the wall, and the
    // paint moves with the block when it moves (world projection would swim across a moving block). Owned by the room.
    void EnsurePaint(FrontRoomsStructuresRunEndRoom room)
    {
        if (paintLower != null && paintUpper != null) return;
        paintLower = MeshUvCopy(room, room.Lower, "SP7 #3 living wall lower tone (mesh UV)");
        paintUpper = MeshUvCopy(room, room.Upper, "SP7 #3 living wall upper tone (mesh UV)");
    }

    // A block's raw concrete sides and back (Run! B's broken-block core, as SP7 #2 uses it: paint is on the face only), and the
    // wall's dark inside (the same concrete at a third of its light) behind the blocks.
    void EnsureCore(FrontRoomsStructuresRunEndRoom room)
    {
        if (core != null && cavity != null) return;
        var src = FrontRoomsPoolMaterials.Surface("RunB_BlockCore", new Color(.55f, .55f, .53f));
        core = new Material(src) { name = "SP7 #3 living wall block core", hideFlags = HideFlags.DontSave };
        if (core.HasProperty("_TileSize")) core.SetVector("_TileSize", new Vector4(.71f, .71f, 0f, 0f));
        if (core.HasProperty("_BaseColor")) core.SetColor("_BaseColor", new Color(.92f, .91f, .88f));
        room.Own(core);
        cavity = new Material(src) { name = "SP7 #3 living wall cavity", hideFlags = HideFlags.DontSave };
        if (cavity.HasProperty("_BaseColor")) cavity.SetColor("_BaseColor", new Color(.30f, .29f, .28f));
        if (cavity.HasProperty("_Smoothness")) cavity.SetFloat("_Smoothness", .2f);
        room.Own(cavity);
    }

    static long CourseKey(float side, float bottom) => (side > 0f ? 1L : 0L) * 100000L + Mathf.RoundToInt(bottom * 1000f);

    static Material MeshUvCopy(FrontRoomsStructuresRunEndRoom room, Material src, string name)
    {
        var m = new Material(src) { name = name, hideFlags = HideFlags.DontSave };
        m.EnableKeyword("_FR_MESH_UV");
        room.Own(m);
        return m;
    }

    /// <summary>The harness's state line: awake side-wall blocks, the largest swell and tip this frame, the cloud.</summary>
    public string Diag => "living " + level + " awake " + diagAwake + " loose " + diagLoose + " homing " + diagHoming + " u " + (diagMaxU * 1000f).ToString("0.0") + " mm turn " + diagMaxTip.ToString("0.0") + " cloud " + cloudOn;

    struct Pin { public float side, z0, z1, y0, y1; }

    // Everything mounted on or built into a side wall (the dress's rail tiles, the cabinet, the pull station and bell, the EMT,
    // the remote heads and their units, the fire-door frames at FD1 and FD2, the entrance and the head) pins the blocks behind it.
    List<Pin> Pins(FrontRoomsStructuresRunEndRoom room)
    {
        var list = new List<Pin>();
        var site = room.Site;
        var skip = new HashSet<Renderer>();
        if (room.LongShell != null)
            foreach (var r in room.LongShell)
            {
                if (r == null) continue;
                var b = r.bounds;
                // The shell's own wall, floor and soffit pieces never pin; thin long runs on a wall (the EMT) do.
                if (b.size.y >= .3f || Mathf.Abs(b.center.x - site.x) < FaceX - PinReach) skip.Add(r);
            }
        if (room.Blocks != null) foreach (var r in room.Blocks.GetComponentsInChildren<Renderer>(true)) skip.Add(r);
        if (room.Head != null) foreach (var r in room.Head.GetComponentsInChildren<Renderer>(true)) skip.Add(r);
        foreach (var line in FrontRoomsStructuresRunEndRoom.BandLines)
        {
            var band = room.Band(line);
            if (band != null) foreach (var r in band.GetComponentsInChildren<Renderer>(true)) skip.Add(r);
        }
        if (owner.Own != null) foreach (var r in owner.Own.GetComponentsInChildren<Renderer>(true)) skip.Add(r);
        foreach (var r in room.Root.GetComponentsInChildren<Renderer>(true))
        {
            if (r == null || skip.Contains(r)) continue;
            // Only solid things pin: a transparent or additive renderer (the remote heads' beam cones, the soffit halos, the fog
            // cards) is light, not a fixture (render 3: the cones' bounds froze metres of wall round every head).
            var mat = r.sharedMaterial;
            if (mat == null || mat.renderQueue >= 2450) continue;
            var b = r.bounds;
            var lo = b.min - site;
            var hi = b.max - site;
            if (hi.z < SkinZ0 - .1f || lo.z > SkinZ1 + .1f || lo.y > SkinTop || hi.y < 0f) continue;
            // The head and its machine move; the floor (a slab below 5 cm) never pins.
            if (hi.y < .05f) continue;
            foreach (var side in new[] { -1f, 1f })
            {
                var near = side > 0f ? hi.x >= FaceX - PinReach && lo.x <= FaceX + .05f : lo.x <= -(FaceX - PinReach) && hi.x >= -(FaceX + .05f);
                if (!near) continue;
                list.Add(new Pin { side = side, z0 = lo.z - PinMargin, z1 = hi.z + PinMargin, y0 = lo.y - PinMargin, y1 = hi.y + PinMargin });
            }
        }
        return list;
    }

    static bool Pinned(List<Pin> pins, float side, Vector3 seat, Vector2 size)
    {
        var z0 = seat.z - size.x * .5f;
        var z1 = seat.z + size.x * .5f;
        var y0 = seat.y - size.y * .5f;
        var y1 = seat.y + size.y * .5f;
        foreach (var p in pins)
            if (p.side == side && p.z1 > z0 && p.z0 < z1 && p.y1 > y0 && p.y0 < y1) return true;
        return false;
    }

    void RestSkin()
    {
        if (st == null) return;
        for (var j = 0; j < st.Length; j++)
        {
            su[j] = suv[j] = ss[j] = ssv[j] = sv[j] = svv[j] = sp[j] = spv[j] = sw[j] = swv[j] = sq[j] = sqv[j] = 0f;
            sxu[j] = sxs[j] = sxv[j] = sxp[j] = sxw[j] = sxq[j] = 0f;
            sLoose[j] = sHomeAt[j] = sFrom[j] = -1f;
            if (sAwake[j] || st[j].localPosition != sSeat[j]) Pose(j, 0f);
            sAwake[j] = false;
            if (sr[j] != null) sr[j].shadowCastingMode = ShadowCastingMode.Off;
        }
    }

    // ================================================================ the trip, the tell, the landing, calm

    /// <summary>At the trip, after the owner armed its lamps: where the leave front starts (district z) and its speed.</summary>
    public void Trip(FrontRoomsStructuresRunEndRoom room, float from, float speed)
    {
        if (level == Level.Off) return;
        tripped = true;
        calm = false;
        frontFrom = from;
        frontSpeed = Mathf.Max(.1f, speed);
        restLine = room.RestLine;
        finalLine = room.FinalLine;
        tellAt = landAt = tellClock = landClock = calmAt = -1f;
        if (st != null)
            for (var j = 0; j < st.Length; j++)
            {
                sLoose[j] = sHomeAt[j] = sFrom[j] = -1f;
                // The strip whose light this block stands under (the nearest by z).
                var best = -1;
                var bestD = float.MaxValue;
                for (var i = 0; i < room.StripCount; i++)
                {
                    var d = Mathf.Abs(room.StripZ(i) - sZ[j]);
                    if (d < bestD) { bestD = d; best = i; }
                }
                sStrip[j] = best;
            }
    }

    /// <summary>The first clack (the owner's tell): the shiver, and (END and up, F off) the cloud's times on frame.time: the
    /// lift now, the travel's start, the brake (the re-form), the end of the seat; the ramp-up's length.</summary>
    public void Tell(FrontRoomsStructuresRunEndRoom room, float now, float clockNow, float travel, float land, float hide, float rampUp, bool reduce)
    {
        if (level == Level.Off) return;
        tellAt = now;
        tellClock = clockNow;
        landAt = land;
        landClock = land >= 0f ? clockNow + (land - now) : -1f;
        if (reduce || !EnsureCloud(room)) return;
        cloudOn = true;
        cloudTell = now;
        cloudTravel = travel;
        cloudLand = land;
        cloudHide = hide;
        cloudRamp = Mathf.Max(.1f, rampUp);
        cloudCalm = cloudDone = -1f;
        StartCloud(room, now);
    }

    /// <summary>F switched on, or the re-strike began: everything that is out folds home over about 1 s.</summary>
    public void Calm()
    {
        if (calm) return;
        calm = true;
        calmAt = lastNow;
        if (cloudOn && cloudCalm < 0f) cloudCalm = lastNow;
    }

    // ================================================================ the frame

    /// <summary>Every frame after the owner's glide (headSpeed / headAccel are this frame's): the side walls and the cloud.</summary>
    /// <summary>Every frame after the owner's glide (headSpeed / headAccel are this frame's): the side walls and the cloud. runwayAt
    /// is the owner's runway start on room.Clock (-1 before): only the runway's strikes press the wall (the carry's do not).</summary>
    public void Tick(FrontRoomsStructuresRunEndRoom room, FrontRoomsStructuresRunEndFrame frame, float headSpeed, float headAccel, bool headMoving, float[] leaveAt, float[] strikeAt, float runwayAt)
    {
        lastNow = frame.time;
        if (level == Level.Off) return;
        var dt = Mathf.Clamp(frame.dt, 1e-4f, .05f);
        if (room.Reduce && (tripped || cloudOn)) Calm();
        if (cloudOn) TickCloud(room, frame, dt, headAccel);
        if (skinBuilt && skinRoot != null && skinRoot.gameObject.activeSelf && (level == Level.Corridor || level == Level.Sees))
            TickSkin(room, frame, dt, headSpeed, headMoving, leaveAt, strikeAt, runwayAt);
    }

    void TickSkin(FrontRoomsStructuresRunEndRoom room, FrontRoomsStructuresRunEndFrame frame, float dt, float headSpeed, bool headMoving, float[] leaveAt, float[] strikeAt, float runwayAt)
    {
        var now = frame.time;
        var clock = room.Clock;
        var headFace = room.HeadZ - FrontRoomsStructuresRunEndRoom.HeadWallHalf;
        var reach = headMoving ? Mathf.Clamp01(headSpeed / ReachSpeed) : 0f;
        var feet = frame.feet;
        var eye = frame.eye;
        var speed = frame.speed;
        var live = tripped && !calm;
        var sees = level == Level.Sees && live;
        var breathe = sees && speed < StillSpeed;
        var breath = breathe ? Breath(now) : 0f;
        var shiverOn = tellAt >= 0f && now - tellAt < ShiverTime && !calm;
        diagAwake = diagLoose = diagHoming = 0;
        diagMaxU = diagMaxTip = 0f;
        for (var j = 0; j < st.Length; j++)
        {
            if (sPinned[j]) continue;
            var z = sZ[j];
            float tu = 0f, ts = 0f, tv = 0f, tp = 0f, tw = 0f, tq = 0f;
            var homing = false;
            if (live)
            {
                // B2 the loosening: the front from the walker's feet at 12 m/s (not into the hidden cells beyond the end).
                if (sLoose[j] < 0f && z >= frontFrom - .6f && z < headFace + .2f)
                {
                    var at = Mathf.Max(0f, z - frontFrom) / frontSpeed + sJit[j];
                    if (clock >= at - WindUpTime) sLoose[j] = at;
                }
                // B5 the re-form: the front from the final line back toward the walker after the landing calls a block home once
                // the blocks it rests on are 60 % home (or it has hovered HoverMax with no landing).
                if (sLoose[j] >= 0f && sHomeAt[j] < 0f)
                {
                    var called = landClock >= 0f && clock >= landClock + Mathf.Max(0f, finalLine - z) / RecoilSpeed + .5f * sJit[j];
                    if (!called && clock - sLoose[j] > HoverMax) called = true;
                    if (called && BelowHome(j)) sHomeAt[j] = clock;
                }
                homing = sHomeAt[j] >= 0f;
                if (sLoose[j] >= 0f && !homing)
                {
                    var u = clock - sLoose[j];
                    if (u < 0f)
                    {
                        // The wind-up: a sink into the bed just before it comes out.
                        tu = -WindUpDepth * Mathf.Sin(Mathf.PI * Mathf.Clamp01((u + WindUpTime) / WindUpTime));
                    }
                    else
                    {
                        var h1 = Mathf.Sin(6.2831853f * HoverHz1 * now + sPhase[j]);
                        var h2 = Mathf.Sin(6.2831853f * HoverHz2 * now + 1.7f * sPhase[j]);
                        tu = sOut[j] + HoverAmp * (.6f * h1 + .4f * h2);
                        ts = sSlide[j];
                        tv = sRise[j] + HoverAmp * .6f * h2;
                        tp = sPitch[j] + HoverTurn * h1;
                        tw = sYaw[j] + HoverTurn * h2;
                        tq = sRoll[j];
                    }
                }
                // B3 the reach: behind the moving end's face (the walker's side), drawn after it.
                if (reach > 0f && !homing)
                {
                    var d = headFace - z;
                    if (d > -.2f && d < ReachPeak + 3f * ReachWidth)
                    {
                        var g = Mathf.Exp(-Square((d - ReachPeak) / ReachWidth)) * reach;
                        ts += ReachSlide * g;
                        tu += ReachOut * g;
                        tw += sSide[j] * ReachTurn * g;
                    }
                }
                // B7 (SEES): the hollow that runs 4 m ahead of the walker, faces turned to it; the breath toward one standing.
                if (sees)
                {
                    var wallX = sSide[j] * FaceX;
                    var off = Mathf.Abs(wallX - feet.x);
                    var dz = z - feet.z;
                    var bow = Mathf.Exp(-Square((dz - BowAhead) / BowLen)) * Mathf.Exp(-Mathf.Max(0f, off - .5f) / BowWall) * Mathf.Clamp01(speed / BowSpeed);
                    if (bow > .002f)
                    {
                        tu -= BowAmp * bow;
                        tw += -sSide[j] * Mathf.Sign(dz) * BowTurn * bow;
                    }
                    if (breathe)
                    {
                        var dEye = Vector3.Distance(eye, new Vector3(wallX, sY[j], z));
                        var near = Mathf.Exp(-Square(dEye / BreathReach));
                        if (near > .01f) tu += BreathAmp * near * breath;
                    }
                }
                // Never closer than 0.5 m to the eye; never into the head's own edge.
                if (Mathf.Abs(z - eye.z) < EyeAlong)
                {
                    var room01 = Mathf.Abs(sSide[j] * FaceX - eye.x) - EyeMargin;
                    if (tu > room01) tu = Mathf.Max(0f, room01);
                }
                if (Mathf.Abs(z - room.HeadZ) < .14f && tu > HeadEdgeMax) tu = HeadEdgeMax;
            }
            var quiet = Mathf.Abs(tu) + Mathf.Abs(ts) + Mathf.Abs(tv) < 1e-5f && Mathf.Abs(tp) + Mathf.Abs(tw) + Mathf.Abs(tq) < 1e-3f;
            var still = Mathf.Abs(su[j]) + Mathf.Abs(ss[j]) + Mathf.Abs(sv[j]) < 2e-5f && Mathf.Abs(suv[j]) + Mathf.Abs(ssv[j]) + Mathf.Abs(svv[j]) < 2e-4f
                && Mathf.Abs(sp[j]) + Mathf.Abs(sw[j]) + Mathf.Abs(sq[j]) < .005f && Mathf.Abs(spv[j]) + Mathf.Abs(swv[j]) + Mathf.Abs(sqv[j]) < .05f;
            var shiver = 0f;
            if (shiverOn)
            {
                var near = Mathf.Clamp01(1f - Mathf.Abs(z - restLine) / ShiverReach);
                if (near > 0f)
                {
                    var su01 = (now - tellAt) / ShiverTime;
                    shiver = ShiverAmp * near * Mathf.Sin(Mathf.PI * Mathf.Clamp01(su01)) * (2f * Perlin(now * ShiverHz + z * 2.3f, sY[j] * 3.1f + sSide[j] * 7f) - 1f);
                }
            }
            if (quiet && still && Mathf.Abs(shiver) < 1e-6f)
            {
                if (sAwake[j])
                {
                    su[j] = suv[j] = ss[j] = ssv[j] = sv[j] = svv[j] = sp[j] = spv[j] = sw[j] = swv[j] = sq[j] = sqv[j] = 0f;
                    sxu[j] = sxs[j] = sxv[j] = sxp[j] = sxw[j] = sxq[j] = 0f;
                    Pose(j, 0f);
                    sAwake[j] = false;
                    sr[j].shadowCastingMode = ShadowCastingMode.Off;
                }
                continue;
            }
            sAwake[j] = true;
            float hz, zeta;
            if (calm) { hz = CalmHz; zeta = CalmZeta; }
            else if (homing)
            {
                var left = Mathf.Abs(su[j]) + Mathf.Abs(ss[j]) + Mathf.Abs(sv[j]);
                if (sFrom[j] < 0f) sFrom[j] = Mathf.Max(.01f, left);
                var near = left < WallLandNear;
                hz = near ? WallLandHz : HomeHz;
                zeta = near ? WallLandZeta : HomeZeta;
            }
            else { hz = sHz[j]; zeta = sZeta[j]; }
            Follow(ref su[j], ref suv[j], ref sxu[j], tu, hz, zeta, 0f, dt);
            Follow(ref ss[j], ref ssv[j], ref sxs[j], ts, hz, zeta, 0f, dt);
            Follow(ref sv[j], ref svv[j], ref sxv[j], tv, hz, zeta, 0f, dt);
            // The turn lags the move a little (secondary motion: 0.8 x f).
            Follow(ref sp[j], ref spv[j], ref sxp[j], tp, hz * .8f, zeta, 0f, dt);
            Follow(ref sw[j], ref swv[j], ref sxw[j], tw, hz * .8f, zeta, 0f, dt);
            Follow(ref sq[j], ref sqv[j], ref sxq[j], tq, hz * .8f, zeta, 0f, dt);
            su[j] = Mathf.Clamp(su[j], MinU, MaxU);
            Pose(j, shiver);
            diagAwake++;
            if (sLoose[j] >= 0f && !homing) diagLoose++;
            if (homing) diagHoming++;
            if (Mathf.Abs(su[j]) > Mathf.Abs(diagMaxU)) diagMaxU = su[j];
            var turn = Mathf.Abs(sp[j]) + Mathf.Abs(sw[j]) + Mathf.Abs(sq[j]);
            if (turn > diagMaxTip) diagMaxTip = turn;
            var cast = Mathf.Abs(su[j]) > .006f || turn > 2f;
            var want = cast ? ShadowCastingMode.On : ShadowCastingMode.Off;
            if (sr[j].shadowCastingMode != want) sr[j].shadowCastingMode = want;
        }
    }

    // Every block this one rests on is at least 60 % home (or it rests on the floor, the cove or a pinned block).
    bool BelowHome(int j)
    {
        var below = sBelow[j];
        if (below == null) return true;
        foreach (var k in below)
        {
            if (sPinned[k]) continue;
            if (sLoose[k] < 0f) continue;
            if (sHomeAt[k] < 0f || sFrom[k] < 0f) return false;
            var left = Mathf.Abs(su[k]) + Mathf.Abs(ss[k]) + Mathf.Abs(sv[k]);
            if (left > (1f - WallHomeShare) * sFrom[k]) return false;
        }
        return true;
    }

    // A side-wall block's pose: out along the wall's normal by u (+ the shiver), along the wall toward +z by s, up by v; turned
    // about its face's centre: top out p, yaw w (positive turns toward local +X), roll q in the wall's plane.
    void Pose(int j, float shiver)
    {
        var t = st[j];
        if (t == null) return;
        var rot = sBase[j] * Quaternion.Euler(sp[j], sw[j], sq[j]);
        var normal = new Vector3(-sSide[j], 0f, 0f);
        t.localPosition = sSeat[j] + normal * (su[j] + shiver) + new Vector3(0f, sv[j], ss[j]);
        t.localRotation = rot;
    }

    // ================================================================ the head wall's cloud

    // The frame's ~90 head-wall blocks read once (their seats, as c2 reads them: today's T2 path at t 0 puts every block on its
    // seat at a line), then this file's own real blocks at those seats.
    bool EnsureCloud(FrontRoomsStructuresRunEndRoom room)
    {
        if (cloudReady) return et != null && et.Length > 0;
        if (cloudFailed) return false;
        try
        {
            BuildCloud(room);
            cloudReady = true;
            return et != null && et.Length > 0;
        }
        catch (System.Exception e)
        {
            cloudFailed = true;
            if (cloudRoot != null) cloudRoot.gameObject.SetActive(false);
            FrontRoomsPoolMaterials.LogOnce("SP7 #3 living cloud", "SP7 #3: the living head-wall blocks failed and are left out: " + e.Message);
            return false;
        }
    }

    void BuildCloud(FrontRoomsStructuresRunEndRoom room)
    {
        EnsurePaint(room);
        EnsureCore(room);
        // The head wall's pieces (round the door, the slots) cut on the paint's own grid (the head faces -z: PlanarFrame reads
        // (-x, y), so joints on world x = 0.4 m, half on in odd courses): each block lies on a block the head wall draws.
        var site = room.Site;
        var pieces = room.HeadWallPieces;
        var cuts = new List<Rect>();
        var cutUv = new List<Vector2>();
        var top = FrontRoomsStructuresRunEndRoom.HeadTop;
        var c0 = Mathf.FloorToInt(site.y / Course + 1e-4f);
        var c1 = Mathf.CeilToInt((site.y + top) / Course - 1e-4f);
        for (var c = c0; c < c1 && pieces != null; c++)
        {
            var y0 = Mathf.Max(0f, c * Course - site.y);
            var y1 = Mathf.Min(top, (c + 1) * Course - site.y);
            var phase = ((c % 2) + 2) % 2 == 1 ? Len * .5f : 0f;
            foreach (var pc in pieces)
            {
                var py0 = Mathf.Max(y0, pc.yMin);
                var py1 = Mathf.Min(y1, pc.yMax);
                if (py1 - py0 < .03f) continue;
                var xw0 = site.x + pc.xMin;
                var xw1 = site.x + pc.xMax;
                var first = Mathf.Floor((xw0 - phase) / Len);
                for (var k = 0; k < 64; k++)
                {
                    var xj = (first + k) * Len + phase;
                    if (xj > xw1 - .001f) break;
                    var a = Mathf.Max(xw0, xj);
                    var b = Mathf.Min(xw1, xj + Len);
                    if (b - a < .03f) continue;
                    cuts.Add(Rect.MinMaxRect(a - site.x, py0, b - site.x, py1));
                    cutUv.Add(new Vector2(-(a + b) * .5f, site.y + (py0 + py1) * .5f));
                }
            }
        }
        var n = cuts.Count;
        cloudRoot = room.NewObject(owner, "SP7 #3 living wall: the head wall's blocks (rows 21-24)");
        cloudRoot.gameObject.SetActive(false);
        et = new Transform[n];
        er = new Renderer[n];
        eX = new float[n]; eY = new float[n]; eHalfW = new float[n]; eHalfH = new float[n];
        eLift = new float[n]; eTilt = new float[n]; eDepth = new float[n]; eTurn = new float[n]; eSpX = new float[n]; eSpY = new float[n];
        eHz = new float[n]; eZeta = new float[n]; eLiftAt = new float[n]; eSeatAt = new float[n]; eStagger = new float[n]; ePhase = new float[n];
        eRadial = new float[n];
        eTiltAxis = new Vector3[n];
        eTurnAxis = new Vector3[n];
        ex = new float[n]; ey = new float[n]; ez = new float[n]; evx = new float[n]; evy = new float[n]; evz = new float[n];
        ea = new float[n]; eva = new float[n]; eb = new float[n]; evb = new float[n];
        exPrev = new float[n]; eyPrev = new float[n]; ezPrev = new float[n]; eaPrev = new float[n]; ebPrev = new float[n];
        eLiftV = new float[n]; eLiftS = new float[n]; eFrom = new float[n];
        eBelow = new int[n][];
        if (n == 0) return;
        for (var j = 0; j < n; j++)
        {
            var rc = cuts[j];
            var p = new Vector2(rc.center.x, rc.center.y);
            eX[j] = p.x;
            eY[j] = p.y;
            eHalfW[j] = .5f * (rc.width - Joint);
            eHalfH[j] = .5f * (rc.height - Joint);
            var go = new GameObject("living head block");
            go.transform.SetParent(cloudRoot, false);
            go.AddComponent<MeshFilter>().sharedMesh = BlockMesh(room, rc.width - Joint, rc.height - Joint, HeadDepth, cutUv[j], true);
            var r = go.AddComponent<MeshRenderer>();
            r.sharedMaterials = new[] { p.y < LowerTop ? paintLower : paintUpper, core };
            r.shadowCastingMode = ShadowCastingMode.On;
            r.receiveShadows = true;
            et[j] = go.transform;
            er[j] = r;
            // Fields: one smooth field per quantity, so neighbours move alike (75 section 5.2).
            var fA = Perlin(p.x * 1.1f + 3f, p.y * 1.1f + 7f);
            var fB = Perlin(p.x * .8f + 19f, p.y * .8f + 2f);
            var fC = Perlin(p.x * 1.6f + 11f, p.y * 1.3f + 23f);
            eLift[j] = Mathf.Lerp(LiftMin, LiftMax, fA);
            eTilt[j] = Mathf.Lerp(TiltMin, TiltMax, fC) * (fB < .5f ? -1f : 1f);
            eTiltAxis[j] = new Vector3(fB - .5f, fC - .5f, .25f * (fA - .5f));
            if (eTiltAxis[j].sqrMagnitude < 1e-4f) eTiltAxis[j] = Vector3.right;
            eTiltAxis[j].Normalize();
            eDepth[j] = Mathf.Abs(p.x) < DoorColumn ? Mathf.Lerp(DoorColumnDepth, DepthFar, fB) : Mathf.Lerp(DepthNear, DepthFar, fB);
            eTurn[j] = Mathf.Lerp(TurnMin, TurnMax, fA) * (Perlin(p.x * .5f + 31f, p.y * .5f) < .5f ? -1f : 1f);
            eTurnAxis[j] = new Vector3(fC - .5f, fA - .5f, fB - .5f);
            if (eTurnAxis[j].sqrMagnitude < 1e-4f) eTurnAxis[j] = Vector3.up;
            eTurnAxis[j].Normalize();
            eSpX[j] = (2f * fC - 1f) * SpreadX;
            eSpY[j] = (2f * fA - 1f) * SpreadY;
            eHz[j] = Mathf.Lerp(CloudHzMin, CloudHzMax, fC);
            eZeta[j] = Mathf.Lerp(CloudZetaMin, CloudZetaMax, fA);
            eStagger[j] = Mathf.Lerp(.6f, 1.2f, fB);
            ePhase[j] = 6.2831853f * fC;
            // The lift spreads from the door frame outward: the distance from the casing's outline (jambs to 2.2 m, the head).
            var dx = Mathf.Max(0f, Mathf.Abs(p.x) - CasingHalf);
            var dy = Mathf.Max(0f, p.y - DoorHead);
            eLiftAt[j] = Mathf.Sqrt(dx * dx + dy * dy);
        }
        // The re-form's order: who rests on whom (the blocks of the course below whose spans overlap this one's).
        var maxD = 0f;
        for (var j = 0; j < n; j++) maxD = Mathf.Max(maxD, eLiftAt[j]);
        for (var j = 0; j < n; j++)
        {
            eLiftAt[j] = maxD > 1e-3f ? eLiftAt[j] / maxD : 0f;
            eRadial[j] = eLiftAt[j];
            var below = new List<int>();
            for (var k = 0; k < n; k++)
            {
                if (k == j) continue;
                var under = eY[k] < eY[j] - .05f && eY[j] - eY[k] < eHalfH[j] + eHalfH[k] + .05f;
                if (!under) continue;
                if (eX[k] + eHalfW[k] > eX[j] - eHalfW[j] + .01f && eX[k] - eHalfW[k] < eX[j] + eHalfW[j] - .01f) below.Add(k);
            }
            eBelow[j] = below.ToArray();
        }
    }

    void StartCloud(FrontRoomsStructuresRunEndRoom room, float now)
    {
        seatsPlanned = false;
        // The head wall off and the frame's own blocks too; this file's blocks on, at their seats.
        room.ShowBlocks(true);
        if (room.Blocks != null) room.Blocks.gameObject.SetActive(false);
        cloudRoot.gameObject.SetActive(true);
        for (var j = 0; j < et.Length; j++)
        {
            ex[j] = ey[j] = ez[j] = evx[j] = evy[j] = evz[j] = 0f;
            ea[j] = eva[j] = eb[j] = evb[j] = 0f;
            exPrev[j] = eyPrev[j] = ezPrev[j] = eaPrev[j] = ebPrev[j] = 0f;
            eLiftS[j] = eLiftV[j] = 0f;
            eSeatAt[j] = -1f;
            eFrom[j] = -1f;
            // Lift times: from the door frame outward over LiftSpan, a ragged edge from the field.
            var jit = LiftJitter * (2f * Perlin(eX[j] * 2.1f + 5f, eY[j] * 2.1f + 9f) - 1f);
            if (Hash01(eX[j] * 2.3f, eY[j] * 3.1f, 23) < EarlyShare) jit -= Mathf.Lerp(EarlyMin, EarlyMax, Hash01(eX[j], eY[j], 29)) * .6f;
            eLiftAt[j] = Mathf.Clamp01(eLiftAt[j]);
            eLiftAt[j] = now + LiftSpan * eLiftAt[j] + jit;
        }
        PoseCloud(room, now);
    }

    void TickCloud(FrontRoomsStructuresRunEndRoom room, FrontRoomsStructuresRunEndFrame frame, float dt, float headAccel)
    {
        var now = frame.time;
        // The re-form: the bottom course on its times from the brake, every block above once the ones under it are 60 % home.
        if (cloudLand >= 0f && !seatsPlanned && now >= cloudLand - .5f) PlanSeats();
        if (seatsPlanned) GateSeats(now);
        var inertia = cloudCalm < 0f ? headAccel : 0f;
        var allHome = seatsPlanned && cloudHide >= 0f && now >= cloudHide && AllSeating();
        for (var j = 0; j < et.Length; j++)
        {
            // The lift (a stiff spring that dips first): 0 until this block's time, its lift after, 0 again once seating.
            var seating = (eSeatAt[j] >= 0f && now >= eSeatAt[j]) || cloudCalm >= 0f;
            var liftTarget = seating ? 0f : now >= eLiftAt[j] ? 1f : now >= eLiftAt[j] - LiftDipLead ? -LiftDip : 0f;
            Follow(ref eLiftS[j], ref eLiftV[j], ref eaPrev[j], liftTarget, LiftHz, LiftZeta, 0f, dt);
            // The cloud's place (the end's frame), staggered over the ramp-up, plus the shared current.
            var k = 0f;
            var from = cloudTravel + ExpandSpread * eRadial[j];
            if (!seating && cloudTravel >= 0f && now >= from) k = FrontRoomsStructuresRunEnd.Smooth((now - from) / (cloudRamp * eStagger[j]));
            float tx = 0f, ty = 0f, tz = 0f, ta = 0f, tb = 0f;
            if (k > 0f)
            {
                var fx = FlowAmp * (1.2f * Perlin(eX[j] / FlowWave + now * FlowHz, eY[j] / FlowWave + 13f) + .8f * Perlin(eX[j] / FlowWave2 + 71f, eY[j] / FlowWave2 + now * FlowHz2) - 1f);
                var fy = FlowAmp * .7f * (1.2f * Perlin(eX[j] / FlowWave + 29f, eY[j] / FlowWave + now * FlowHz) + .8f * Perlin(eX[j] / FlowWave2 + now * FlowHz2, eY[j] / FlowWave2 + 83f) - 1f);
                var fz = FlowAmp * 1.6f * (1.2f * Perlin(eX[j] / FlowWave + now * FlowHz * .8f + 47f, eY[j] / FlowWave + now * FlowHz * .6f) + .8f * Perlin(eX[j] / FlowWave2 + now * FlowHz2 + 97f, eY[j] / FlowWave2 + 5f) - 1f);
                tx = (eSpX[j] + fx) * k;
                ty = (eSpY[j] + fy) * k;
                tz = (eDepth[j] + fz) * k;
                tb = (eTurn[j] + 3f * (2f * Perlin(eX[j] + now * FlowHz, eY[j] + 61f) - 1f)) * k;
            }
            ta = eTilt[j] * Mathf.Clamp01(eLiftS[j]);
            float hz, zeta, zt;
            if (cloudCalm >= 0f) { hz = CalmHz; zeta = CalmZeta; zt = CalmZeta; }
            else if (seating)
            {
                var near = Mathf.Abs(ez[j]) + Mathf.Abs(ex[j]) + Mathf.Abs(ey[j]) < LandNear;
                hz = near ? LandHz : SeatHz;
                zeta = near ? LandZeta : SeatZeta;
                zt = SeatTurnZeta;
                if (eFrom[j] < 0f) eFrom[j] = Mathf.Max(.01f, Mathf.Abs(ez[j]) + Mathf.Abs(ex[j]) + Mathf.Abs(ey[j]) + eLift[j] * Mathf.Abs(eLiftS[j]));
            }
            else { hz = eHz[j]; zeta = eZeta[j]; zt = eZeta[j]; }
            Follow(ref ex[j], ref evx[j], ref exPrev[j], tx, hz, zeta, 0f, dt);
            Follow(ref ey[j], ref evy[j], ref eyPrev[j], ty, hz, zeta, 0f, dt);
            // The end's acceleration as inertia on the depth (the cloud trails, then surges past at the brake; a seating block
            // feels a third of it: it lands, it is not thrown).
            FollowForced(ref ez[j], ref evz[j], ref ezPrev[j], tz, hz, zeta, -inertia * (seating ? SeatInertia : 1f), dt);
            Follow(ref eb[j], ref evb[j], ref ebPrev[j], tb, hz, zt, 0f, dt);
            ea[j] = ta;
        }
        PoseCloud(room, now);
        // Home: every block seated and settled, or F's fold done: the solid wall again.
        var calmDone = cloudCalm >= 0f && now >= cloudCalm + 1.2f;
        if (calmDone || (allHome && Settled()))
        {
            cloudOn = false;
            cloudDone = now;
            cloudRoot.gameObject.SetActive(false);
            room.ShowBlocks(false);
        }
    }

    // The bottom course (and every block with nothing under it: those over the door rest on its head) from the door's jambs
    // outward, on times from the brake (75 section 6.2).
    void PlanSeats()
    {
        seatsPlanned = true;
        for (var j = 0; j < et.Length; j++)
        {
            eFrom[j] = -1f;
            var below = eBelow[j];
            if (below != null && below.Length > 0) continue;
            var jamb = Mathf.Max(0f, Mathf.Abs(eX[j]) - CasingHalf);
            eSeatAt[j] = cloudLand + SeatLead + SeatPerJamb * jamb / Len + SeatJitter * (2f * Hash01(eX[j], eY[j], 41) - 1f);
        }
    }

    // Every other block starts home once each block it rests on has started and is 60 % home, after a short field delay: the
    // wall grows back up from the floor like something growing, raggedly, never a course at a time.
    void GateSeats(float now)
    {
        for (var j = 0; j < et.Length; j++)
        {
            if (eSeatAt[j] >= 0f) continue;
            var below = eBelow[j];
            var ready = true;
            foreach (var k in below)
            {
                if (eSeatAt[k] < 0f || now < eSeatAt[k] || eFrom[k] < 0f) { ready = false; break; }
                var left = Mathf.Abs(ez[k]) + Mathf.Abs(ex[k]) + Mathf.Abs(ey[k]) + eLift[k] * Mathf.Abs(eLiftS[k]);
                if (left > (1f - HomeShare) * eFrom[k]) { ready = false; break; }
            }
            if (!ready) continue;
            eSeatAt[j] = now + Mathf.Lerp(SeatGapMin, SeatGapMax, Perlin(eX[j] * 1.7f + 71f, eY[j] * 1.9f + 3f));
        }
    }

    bool AllSeating()
    {
        for (var j = 0; j < et.Length; j++) if (eSeatAt[j] < 0f) return false;
        return true;
    }

    bool Settled()
    {
        for (var j = 0; j < et.Length; j++)
            if (Mathf.Abs(ez[j]) > .002f || Mathf.Abs(evz[j]) > .02f || Mathf.Abs(ex[j]) > .002f || Mathf.Abs(ey[j]) > .002f || Mathf.Abs(eb[j]) > .3f || eLiftS[j] > .05f)
                return false;
        return true;
    }

    void PoseCloud(FrontRoomsStructuresRunEndRoom room, float now)
    {
        var z0 = room.HeadZ;
        var shiverOn = tellAt >= 0f && now - tellAt < ShiverTime && cloudCalm < 0f;
        for (var j = 0; j < et.Length; j++)
        {
            var t = et[j];
            if (t == null) continue;
            var hw = eHalfW[j];
            var hh = eHalfH[j];
            var x = eX[j] + ex[j];
            var y = eY[j] + ey[j] + eLift[j] * eLiftS[j];
            var z = z0 + ez[j] - .01f * Mathf.Clamp01(eLiftS[j]);
            if (shiverOn)
            {
                var u = (now - tellAt) / ShiverTime;
                z -= ShiverAmp * Mathf.Sin(Mathf.PI * Mathf.Clamp01(u)) * (2f * Perlin(now * ShiverHz + eX[j] * 2.3f, eY[j] * 3.1f) - 1f);
            }
            // The door's window (the leaf, the casing and the lite clear at any depth) and the corridor's section.
            var out01 = Mathf.Clamp01(Mathf.Abs(ez[j]) / .15f);
            if (out01 > 0f)
            {
                if (Mathf.Abs(x) < WindowX + hw && y < WindowY + hh)
                {
                    var px = WindowX + hw - Mathf.Abs(x);
                    var py = WindowY + hh - y;
                    if (px <= py) x = (eX[j] < 0f ? -1f : 1f) * (Mathf.Abs(x) + px * out01);
                    else y += py * out01;
                }
            }
            x = Mathf.Clamp(x, -(SectionX - hw), SectionX - hw);
            y = Mathf.Clamp(y, hh + .005f, SectionY - hh);
            t.localPosition = new Vector3(x, y, z);
            t.localRotation = Quaternion.AngleAxis(ea[j] * (1f - SeatedShare(j, now)), eTiltAxis[j]) * Quaternion.AngleAxis(eb[j], eTurnAxis[j]) * HeadBase;
        }
    }

    float SeatedShare(int j, float now) => eSeatAt[j] >= 0f && now >= eSeatAt[j] ? 1f : 0f;

    // ================================================================ dynamics (t3ssel8r's second-order system, 75 section 5.1)

    // y follows x: k1 = zeta / (pi f), k2 = 1 / (2 pi f)^2, k3 = r zeta / (2 pi f); k2 clamped for a stable step; xp keeps the
    // last target (its rate is the feed-forward that r scales: r < 0 anticipates, r > 1 overshoots at once).
    static void Follow(ref float y, ref float yd, ref float xp, float x, float f, float zeta, float r, float dt) =>
        FollowForced(ref y, ref yd, ref xp, x, f, zeta, 0f, dt, r);

    static void FollowForced(ref float y, ref float yd, ref float xp, float x, float f, float zeta, float force, float dt, float r = 0f)
    {
        var w = 2f * Mathf.PI * Mathf.Max(.05f, f);
        var k1 = zeta / (Mathf.PI * Mathf.Max(.05f, f));
        var k2 = 1f / (w * w);
        var k3 = r * zeta / w;
        var xd = (x - xp) / dt;
        xp = x;
        var k2s = Mathf.Max(k2, Mathf.Max(dt * dt * .5f + dt * k1 * .5f, dt * k1));
        y += dt * yd;
        yd += dt * ((x + k3 * xd - y - k1 * yd) / k2s + force);
    }

    // ================================================================ envelopes, fields, meshes

    // The breath: in over BreathIn, out over BreathOut (an exhale longer than the inhale, as at rest).
    static float Breath(float now)
    {
        var period = BreathIn + BreathOut;
        var u = Mathf.Repeat(now, period);
        return u < BreathIn ? FrontRoomsStructuresRunEnd.Smooth(u / BreathIn) : 1f - FrontRoomsStructuresRunEnd.Smooth((u - BreathIn) / BreathOut);
    }

    static float Perlin(float x, float y) => Mathf.Clamp01(Mathf.PerlinNoise(x + 1000f, y + 1000f));

    static float Square(float x) => x * x;

    static float Hash01(float x, float y, int k)
    {
        var s = Mathf.Sin(x * 12.9898f + y * 78.233f + k * 37.719f) * 43758.547f;
        return s - Mathf.Floor(s);
    }

    // A block: the face (+Z) inset by the chamfer, the chamfer ring, the four sides and the back; flat normals; UV in metres from
    // uv (the wall's own world UV at the block's centre: the face reads exactly what the wall draws there), tangents for the
    // normal map. Origin: the face's centre (wall blocks) or the body's centre (head blocks, chamfered on both faces). One mesh
    // per block (its UV is its place on the wall).
    Mesh BlockMesh(FrontRoomsStructuresRunEndRoom room, float w, float h, float d, Vector2 uv, bool centred)
    {
        var c = Mathf.Min(Chamfer, Mathf.Min(w, h) * .2f);
        var hw = w * .5f;
        var hh = h * .5f;
        var zf = centred ? d * .5f : 0f;
        var zb = centred ? -d * .5f : -d;
        var u0 = uv.x;
        var v0 = uv.y;
        var verts = new List<Vector3>();
        var norms = new List<Vector3>();
        var uvs = new List<Vector2>();
        var tris = new List<int>();
        var sideTris = new List<int>();
        // Face.
        AddQuad(verts, norms, uvs, tris, new Vector3(-hw + c, -hh + c, zf), new Vector3(hw - c, -hh + c, zf), new Vector3(hw - c, hh - c, zf), new Vector3(-hw + c, hh - c, zf), Vector3.forward, u0, v0, 0);
        // Chamfers (front), none when the chamfer is 0.
        var zc = zf - c;
        var chamfered = c > 1e-5f;
        if (chamfered) AddQuad(verts, norms, uvs, tris, new Vector3(-hw, hh, zc), new Vector3(-hw + c, hh - c, zf), new Vector3(hw - c, hh - c, zf), new Vector3(hw, hh, zc), new Vector3(0f, 1f, 1f).normalized, u0, v0, 0);
        if (chamfered) AddQuad(verts, norms, uvs, tris, new Vector3(hw, -hh, zc), new Vector3(hw - c, -hh + c, zf), new Vector3(-hw + c, -hh + c, zf), new Vector3(-hw, -hh, zc), new Vector3(0f, -1f, 1f).normalized, u0, v0, 0);
        if (chamfered) AddQuad(verts, norms, uvs, tris, new Vector3(hw, hh, zc), new Vector3(hw - c, hh - c, zf), new Vector3(hw - c, -hh + c, zf), new Vector3(hw, -hh, zc), new Vector3(1f, 0f, 1f).normalized, u0, v0, 0);
        if (chamfered) AddQuad(verts, norms, uvs, tris, new Vector3(-hw, -hh, zc), new Vector3(-hw + c, -hh + c, zf), new Vector3(-hw + c, hh - c, zf), new Vector3(-hw, hh, zc), new Vector3(-1f, 0f, 1f).normalized, u0, v0, 0);
        var zs = centred ? zb + c : zb;
        // Sides (raw concrete: submesh 1).
        AddQuad(verts, norms, uvs, sideTris, new Vector3(-hw, hh, zs), new Vector3(-hw, hh, zc), new Vector3(hw, hh, zc), new Vector3(hw, hh, zs), Vector3.up, u0, v0, 1);
        AddQuad(verts, norms, uvs, sideTris, new Vector3(hw, -hh, zs), new Vector3(hw, -hh, zc), new Vector3(-hw, -hh, zc), new Vector3(-hw, -hh, zs), Vector3.down, u0, v0, 1);
        AddQuad(verts, norms, uvs, sideTris, new Vector3(hw, hh, zs), new Vector3(hw, hh, zc), new Vector3(hw, -hh, zc), new Vector3(hw, -hh, zs), Vector3.right, u0, v0, 2);
        AddQuad(verts, norms, uvs, sideTris, new Vector3(-hw, -hh, zs), new Vector3(-hw, -hh, zc), new Vector3(-hw, hh, zc), new Vector3(-hw, hh, zs), Vector3.left, u0, v0, 2);
        if (centred)
        {
            // The back face and its chamfers (the head blocks turn in the cloud).
            var zbc = zb + c;
            AddQuad(verts, norms, uvs, sideTris, new Vector3(hw - c, -hh + c, zb), new Vector3(-hw + c, -hh + c, zb), new Vector3(-hw + c, hh - c, zb), new Vector3(hw - c, hh - c, zb), Vector3.back, u0 + 1.3f, v0, 0);
            if (chamfered) AddQuad(verts, norms, uvs, tris, new Vector3(hw, hh, zbc), new Vector3(hw - c, hh - c, zb), new Vector3(-hw + c, hh - c, zb), new Vector3(-hw, hh, zbc), new Vector3(0f, 1f, -1f).normalized, u0, v0, 0);
            if (chamfered) AddQuad(verts, norms, uvs, tris, new Vector3(-hw, -hh, zbc), new Vector3(-hw + c, -hh + c, zb), new Vector3(hw - c, -hh + c, zb), new Vector3(hw, -hh, zbc), new Vector3(0f, -1f, -1f).normalized, u0, v0, 0);
            if (chamfered) AddQuad(verts, norms, uvs, tris, new Vector3(hw, -hh, zbc), new Vector3(hw - c, -hh + c, zb), new Vector3(hw - c, hh - c, zb), new Vector3(hw, hh, zbc), new Vector3(1f, 0f, -1f).normalized, u0, v0, 0);
            if (chamfered) AddQuad(verts, norms, uvs, tris, new Vector3(-hw, hh, zbc), new Vector3(-hw + c, hh - c, zb), new Vector3(-hw + c, -hh + c, zb), new Vector3(-hw, -hh, zbc), new Vector3(-1f, 0f, -1f).normalized, u0, v0, 0);
        }
        else
            AddQuad(verts, norms, uvs, sideTris, new Vector3(hw, -hh, zb), new Vector3(-hw, -hh, zb), new Vector3(-hw, hh, zb), new Vector3(hw, hh, zb), Vector3.back, u0, v0, 0);
        var m = new Mesh { name = "SP7 #3 living block" };
        m.SetVertices(verts);
        m.SetNormals(norms);
        m.SetUVs(0, uvs);
        m.subMeshCount = 2;
        m.SetTriangles(tris, 0);
        m.SetTriangles(sideTris, 1);
        m.RecalculateBounds();
        m.RecalculateTangents();
        m.hideFlags = HideFlags.DontSave;
        room.Own(m);
        return m;
    }

    // A quad a, b, c, d, one normal, UV by plane: 0 the face (x, y), 1 top / bottom (x, z), 2 the ends (z, y). Unity draws a
    // triangle's front where cross(b - a, c - a) points (its procedural-mesh example), so the winding follows the normal.
    static void AddQuad(List<Vector3> v, List<Vector3> n, List<Vector2> uv, List<int> t, Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 normal, float u0, float v0, int plane)
    {
        var i = v.Count;
        var cross = Vector3.Cross(b - a, c - a);
        var flip = Vector3.Dot(cross, normal) < 0f;
        v.Add(a); v.Add(b); v.Add(c); v.Add(d);
        for (var k = 0; k < 4; k++) n.Add(normal);
        foreach (var p in new[] { a, b, c, d })
        {
            if (plane == 1) uv.Add(new Vector2(u0 + p.x, v0 + p.z));
            else if (plane == 2) uv.Add(new Vector2(u0 + p.z, v0 + p.y));
            else uv.Add(new Vector2(u0 + p.x, v0 + p.y));
        }
        if (flip)
        {
            t.Add(i); t.Add(i + 2); t.Add(i + 1);
            t.Add(i); t.Add(i + 3); t.Add(i + 2);
        }
        else
        {
            t.Add(i); t.Add(i + 1); t.Add(i + 2);
            t.Add(i); t.Add(i + 2); t.Add(i + 3);
        }
    }

    // The bed: one quad facing local +Z, UV in metres.
    Mesh PlaneMesh(FrontRoomsStructuresRunEndRoom room, float w, float h)
    {
        var m = new Mesh { name = "SP7 #3 living wall bed" };
        var hw = w * .5f;
        var hh = h * .5f;
        // Local X runs along the wall (the face's own frame), Y up, Z toward the corridor.
        m.SetVertices(new List<Vector3> { new Vector3(-hw, -hh, 0f), new Vector3(hw, -hh, 0f), new Vector3(hw, hh, 0f), new Vector3(-hw, hh, 0f) });
        m.SetNormals(new List<Vector3> { Vector3.forward, Vector3.forward, Vector3.forward, Vector3.forward });
        m.SetUVs(0, new List<Vector2> { new Vector2(0f, 0f), new Vector2(w, 0f), new Vector2(w, h), new Vector2(0f, h) });
        // Facing +Z (the corridor): cross(b - a, c - a) along +Z.
        m.SetTriangles(new List<int> { 0, 1, 2, 0, 2, 3 }, 0);
        m.RecalculateBounds();
        m.RecalculateTangents();
        m.hideFlags = HideFlags.DontSave;
        room.Own(m);
        return m;
    }
}
