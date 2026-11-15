using System;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

/// <summary>States of a Run! B room (run_b_production/10_plan.md s.1.4).</summary>
public enum RunRigState : byte { Armed, Tripping, Tripped, Resetting }

/// <summary>
/// Card 3 (research/level_space/71_run_room.md s.6.4, decision 6; Red 11-04 on the red tube: the brighter level, then the HDR
/// sheet's brightest column): the light a Run! room trips into. The armed room is the same in all three.
///   Today         the trip as landed: the mains drop at once, 0.35 s of black, the heads' warm pools; the red tube strikes with the
///                 heads; no red light on the room.
///   AlarmCircuit  A: a dark band runs from the entrance's strip to the goal door at 20 m/s (the reset's speed): ahead of it the white
///                 strips burn, inside it they are out, behind it each strip's red tube strikes and its Light turns red (the same
///                 Light: no new Light), the heads throw their pools in its wake; the corridor is all red at about 2 s, then still.
///                 The goal head (the door's light) comes up at once, as built.
///   AlarmPulse    B: A, then from 3 s after the trip a dark pulse runs the same way every 2.5 s, 12 at most: each strip falls to
///                 0.35 in 0.06 s, holds 0.10 s, rises over 0.40 s; the pools, the door, the goal head and C42 never move.
/// REDUCE FLASHING: no band and no pulse; each strip cross-fades white to red over 0.5 s.
/// </summary>
public enum RunRedLook : byte { Today, AlarmCircuit, AlarmPulse }

/// <summary>Who drives the armed ceiling lamps: a host (its own lamps, the rig supplies MainsAt), or the rig itself
/// (its own wraparounds; the map module, CR-4). Since call 6 / C40 (2026-10-31) no host drives a Run! room: the title
/// stream's Run room stays on Ward, so HostLamps is kept compiled but has no caller in the game.</summary>
public enum RunRigHost : byte { HostLamps, OwnLamps }

/// <summary>One twin-head battery unit: its wall, its z and where its two heads aim (rig space).</summary>
[Serializable]
public struct RunUnitDef
{
    public float z;
    /// <summary>+1 on the right wall (x = +halfWidth), -1 on the left.</summary>
    public float side;
    /// <summary>When true, both aims follow the r8 rule (pitch 30 deg, across the axis at aimCross).</summary>
    public bool autoAim;
    public Vector3 aimMinus;
    public Vector3 aimPlus;
    /// <summary>The +Z head is the goal head (narrow beam on the goal, goalHeadGain).</summary>
    public bool goalPlus;
    /// <summary>Gain trims on the -Z / +Z head (0 = as designed; -0.23 = x 0.77). F12 (stage C): the near pool.</summary>
    public float trimMinus, trimPlus;
    /// <summary>T-B (zone lamps, Red 2026-10-31: T-A and T-B combined): the two heads sit on a remote mount
    /// (FrontRoomsLampKit.RemotePlate: an octagon box under a bracket) where the cabinet would be, fed by the remote circuit
    /// from the entry unit (FrontRoomsRunDress); no cabinet, no pilot, no feed to the soffit. The heads, their aims, lights
    /// and pools are the cabinet unit's. Without the kit the unit keeps its cabinet.</summary>
    public bool remote;
    /// <summary>The receding end's goal unit (71 s.5.1, card 2): built on the rig's goal mount (FrontRoomsRunRig.GoalMount), which rides
    /// the receding end, at x 0 on the head's arm, its front toward the goal: its first head floods the goal door (the goal head,
    /// carriedGoalGain), its second the floor carriedFloorAhead before the door; never culled. Only RunRigLayout.Receding builds one
    /// (rule 5b): no layout of today's game has it.</summary>
    public bool carried;
}

/// <summary>A per-state box probe (VL195 / VL236): centre and size in rig space.</summary>
[Serializable]
public struct RunProbeBox
{
    public Vector3 centre;
    public Vector3 size;
}

/// <summary>A wall face for the dress (rig space): from start along a unit direction for length, normal into the room;
/// gaps are (from, to) distances along the face that stay bare (doors, cabinets). On a short (end) face a gap is an
/// opening: gapTops[i] is its clear top (null or 0: 2.2 m, the map's arch top), the skin and shell close the wall above it.</summary>
[Serializable]
public struct RunWallFace
{
    public Vector3 start;
    public Vector3 along;
    public float length;
    public Vector3 normal;
    public Vector2[] gaps;
    public float[] gapTops;

    public float GapTop(int i) => gapTops != null && i < gapTops.Length && gapTops[i] > 0f ? gapTops[i] : 2.2f;
}

/// <summary>A wall-mounted dress item: kit, the wall point (rig space) and the wall's inward normal.</summary>
[Serializable]
public struct RunWallItem
{
    public string kit;
    public Vector3 point;
    public Vector3 normal;
}

/// <summary>A locked, non-opening RN-K side door prop (Kit_DoorFrame_Steel_DA + Kit_DoorLeaf_SteelRun_DA, a dead F5 lite, no
/// closer): its centre z, the wall side, and its face (staff, electrical, stencil).</summary>
[Serializable]
public struct RunSideDoor
{
    public float z;
    public float side;
    public string face;
}

/// <summary>A floor obstacle kit at a rig-space position and yaw.</summary>
[Serializable]
public struct RunObstacle
{
    public string kit;
    public Vector3 position;
    public float yaw;
}

/// <summary>
/// The geometry and values one Run! B room needs, in rig space: x = 0 on the room's axis, +Z from the entry
/// to the goal, y = 0 on the floor; z = 0 is the entrance wall's centre line (the map's cell line) and z = length the goal
/// wall's. A plain data class built in whole cells by Corridor(cells) (the map's Run! corridor, 7 .. 14 cells, 71 s.9 card 1);
/// Corridor1x9 is Corridor(9), today's Run_AlarmCorridor_1x9 (FrontRoomsRunRooms). The StreamRoom preset left with the
/// RoomStream hunk (call 6 / C40, 2026-10-31). Values marked SP in the plan are starting points, tuned against the
/// VL338-VL341 gates in the combined test.
/// </summary>
[Serializable]
public sealed class RunRigLayout
{
    public string name = "Run";
    public float halfWidth = 1.42f;
    public float length = 27f;
    public float height = 2.9f;
    /// <summary>The map's wall (ModuleUnits.WallThickness): the end faces sit half of it inside z 0 and z length.</summary>
    public float wallThickness = .16f;
    public float WallHalf => wallThickness * .5f;

    [Header("Twin-head units")]
    public RunUnitDef[] units = new RunUnitDef[0];
    public float unitBoxCentreY = 2.45f;
    public float aimCross = .55f;
    public float floodPitch = 30f;
    public float floodOuter = 100f, floodInner = 96f, floodIntensity = 10f, floodRange = 11f, floodShadowStrength = .95f;
    public Color floodColor = new Color(1f, .84f, .64f);
    /// <summary>F11 (stage C): the outer cone 26 -> 44 deg so the goal head's cookie plateau and falloff reach the floor
    /// before the door (z 25.5 sat 16.5 deg off the axis, outside the old 13 deg half cone); the inner 22 deg core on
    /// the leaf is unchanged, so the door keeps its level (call 4).</summary>
    public float goalOuter = 44f, goalInner = 22f, goalRange = 13f, goalPitch = 13f;
    /// <summary>The goal head's gain over a flood head (call 4: one parameter). r8: 5.</summary>
    public float goalHeadGain = 5f;
    public float beamDensity = .05f, beamGain = 16f, beamLength = 2.5f, beamSlopeDegrees = 14f;
    public Color headLensEmission = new Color(1f, .84f, .64f) * 8f;
    public Color pilotEmission = new Color(2.6f, .20f, .10f);

    /// <summary>The goal door's opening centre on the goal wall's centre line, at the head's aim height (rig space).</summary>
    [Header("Goal (the map's door: RN-F + F5, never locked, C38 / M8; the rig builds no door)")]
    public Vector3 goalPoint = new Vector3(0f, 1.05f, 27f);
    /// <summary>The goal wall's normal into the corridor.</summary>
    public Vector3 goalNormal = Vector3.back;
    // C41 (Red 2026-10-31): no EXIT sign anywhere in a Run! room (the flag sign at z 13.5 and the wall sign over the goal
    // door are gone with their face lights). EXIT stays the floor's one way down; the fire gear keeps the red.

    /// <summary>One unshadowed spot past the goal wall, aimed away from the door at what the lite looks onto; exempt from the
    /// rig's cull; fades out as the far room's own lamp comes on (FarRoomLamp); untouched by the trip. Never in the WebGL tier
    /// (no lite there). SP values, tuned in the combined test (the lit square from 25 m and from 8 m).</summary>
    [Header("Goal window light (C42): the F5 lite reads as a lit square from the trip line")]
    public bool goalWindowLight = true;
    /// <summary>Past the goal wall's far face (m), height above the floor (under a Low zone's 2.4 m ceiling), pitch down.</summary>
    public float goalLightBehind = .45f, goalLightHeight = 2.2f, goalLightPitch = 32f;
    public float goalLightOuter = 120f, goalLightInner = 80f, goalLightRange = 8f, goalLightIntensity = 5f;
    /// <summary>The far zone's lamp colour (the binder sets it from the zone's theme; Level 0's by default).</summary>
    public Color goalLightColor = new Color(1f, .96f, .88f);
    /// <summary>Without a map hook: the far room's first lamp this far past the goal wall's centre line, and the map's lamp
    /// cull (lightRadius 16 m, faded over its last 3 m), so the light crossfades against the lamp's own fade-in.</summary>
    public float farLampDistance = 1.8f, farLampRadius = 16f, farLampFade = 3f;
    /// <summary>When the far room has no lamp (FarRoomLamp below 0): the light fades out between these distances (m, viewer
    /// to the goal point), so the lite shows the far room as it is once the player is at the door.</summary>
    public float goalLightNearStart = 6f, goalLightNearEnd = 2.5f;
    /// <summary>Off beyond this distance from the goal point (the lite is a few pixels there).</summary>
    public float goalLightMaxDistance = 40f;

    [Header("Own lamps (OwnLamps host only)")]
    public Vector3[] ownLamps = new Vector3[0];
    public int[] ownLampShadows = new int[0];
    public int stutterLamp = -1;
    public float stutterLevel = .78f;
    public float wrapIntensity = 5.5f, wrapRange = 10f, wrapOuter = 172f, wrapInner = 124f;
    public Color wrapColor = new Color(.90f, .95f, 1f);
    /// <summary>F10 (stage C): 2.8 clipped the prismatic lens to white; the lamp study's rule 1 keeps a lens in 0.8-1.4.</summary>
    public Color wrapLensEmission = new Color(.90f, .95f, 1f) * 1.1f;
    /// <summary>R-B (zone lamps, Red 2026-10-31): the ceiling lamps are bare two-lamp strips with a wire guard
    /// (FrontRoomsLampKit.Strip) in place of the wraparounds, with the same Lights, halos and states. Their lens is the bare
    /// tubes, driven at stripLensEmission (a bare T12 is about twice a wrap's face, research/zone_lamps/10_run.md s.5: the
    /// R-B sheet's 2.6). False, or without the kit: the landed wraps.</summary>
    public bool bareStrips = true;
    public Color stripLensEmission = new Color(.90f, .95f, 1f) * 2.6f;
    /// <summary>Card zone_lamps 1 (Red 2026-11-04 said yes to the red tube at the BRIGHTEST level): each strip's middle tube is
    /// red-coated, on the battery circuit (research/level_space/71_run_room.md s.6.2). Armed it is unlit, its coating showing the
    /// two lit tubes beside it (the engine has no light between emitters): redTubeBounce x the white tubes' level, as typed. Under
    /// the alarm it strikes with the heads (their relay and rise, Reduce Flashing included) at redTubeLinear, a near-pure deep red
    /// that ACES keeps red (a bluer red went magenta, the research's alarm red leans orange). Out at the reset with the heads. The
    /// room's red light (the strip Lights turned red, red soffit halos, the tinted tripped ambient) and the A / B fronts are the
    /// game visual line's (71 s.9, card 3).</summary>
    public Color redTubeBounce = new Color(.40f, .045f, .05f);
    public Color redTubeLinear = new Color(3f, 0f, .012f);
    public Color haloColor = new Color(.45f, .47f, .50f);

    /// <summary>Card 3, the red looks (RunRedLook; 71 s.6.3-6.7): each strip's own Light turns red under the alarm, at the level Red picked
    /// on the HDR sheet (11-04, its brightest column: tube linear 3, the strip's Light 3.5 at full red, halo .40; the white Light is
    /// 5.5): redLightIntensity in redLightColor (typed, as the inspector types a Light's colour; the zone-lamps line's numbers of 06:3x).</summary>
    [Header("Card 3: the red looks (Today / A / B; 71 s.6)")]
    public float redLightIntensity = 3.5f;
    public Color redLightColor = new Color(1f, .06f, .07f);
    /// <summary>The red soffit halo's peak, LINEAR (the sheet Red picked lit each strip's halo at a linear peak of .40 x (1, 0, .004); the
    /// white halo's haloColor is typed).</summary>
    public Color redHaloColor = new Color(.40f, 0f, .0016f);
    /// <summary>The tripped ambient under the red looks (71 s.6.3: linear (1.00, 0.30, 0.24) at .08 down / .06 side / .05 up: a wall lit
    /// by it alone reads maroon-black, never a black hole); the high band keeps its own levels in this tint.</summary>
    public Color redTrippedTint = new Color(1f, .30f, .24f);
    public float redTrippedDown = .08f, redTrippedSide = .06f, redTrippedUp = .05f;
    /// <summary>The front (A and B): it leaves the entrance's strip at the trip and runs to the goal door at frontSpeed (m/s); each strip's
    /// white falls 1 -> 0 over mainsDrop as it passes; headDelay later (the band: 7 m of dark at 20 m/s) its red strikes at
    /// redStrikeLevel and rises to 1 over redRise (the reset's curve), and the heads in the band's wake rise with it.</summary>
    public float frontSpeed = 20f, redStrikeLevel = .35f, redRise = .40f;
    /// <summary>B's pulse: the first pulseFirst after the trip (in a receding room after the final seat: FrontRoomsRunRig.ReleasePulses),
    /// then every pulsePeriod, pulseCount at most; as it passes a strip the strip falls to pulseDepth in pulseFall, holds pulseHold and
    /// rises over pulseRise (71 s.6.4: 24 a minute, one dip per place per 2.5 s).</summary>
    public float pulseFirst = 3f, pulsePeriod = 2.5f, pulseDepth = .35f, pulseFall = .06f, pulseHold = .10f, pulseRise = .40f;
    public int pulseCount = 12;
    /// <summary>The red strips keep the shadows their white Lights have (F7: an unshadowed strip lights the neighbours through the long
    /// walls); under red, in Play, their shadow slices drop to redShadowTier (URP's per-light tier, 1 = Medium, 512 px) so the 8 heads keep
    /// their 1024 px slices in the 4096 atlas (17 shadowed spots at High would not fit). Decided on the capture (60_production_66 C3).</summary>
    public bool redStripShadows = true;
    public int redShadowTier = 1;

    [Header("Stage-1 / 2 warning on the rig's own wraps (CR-4; the map's burst envelope, FrontRoomsWarnLamps M3)")]
    public float warnDipSpacing = .55f, warnAttack = .05f, warnRelease = .30f, warnTail = .09f, warnHoldMin = .04f, warnHoldMax = .08f;
    public float warnFirstDepthMin = .55f, warnFirstDepthMax = .62f, warnLaterDepthMin = .65f, warnLaterDepthMax = .75f, warnJitter = .04f;
    public float warnReducedDepth = .7f, warnReducedSeconds = .6f;

    [Header("Timing (s)")]
    public float mainsDrop = .06f, headDelay = .35f, headStagger = .004f, headRise = .18f;
    public float afterglow = .03f, afterglowTau = .5f;
    public float reducedEnvelope = .5f, reducedHeadDelay = .25f;
    /// <summary>F3 (stage C): one flick per lamp. The flicks ripple from the entrance resetRippleSeconds a cell (each
    /// lasts resetFlickOn, so neighbours overlap and any part of the frame sees one bump), then the corridor is dark until
    /// the re-strike sweeps from resetRiseStart at resetCellSeconds a cell, each lamp rising once from 0.35 over resetRise.
    /// Any window of the frame: down (heads out), up, down (the ripple), up (the sweep): at most 2 flashes a second.</summary>
    public float resetCellSeconds = .15f, resetCellLength = 3f, resetFlickOn = .08f, resetRise = .4f;
    public float resetRippleSeconds = .025f, resetFlickLevel = .55f, resetRiseStart = .45f;

    [Header("Ambient (SH through property blocks, D9 bounce model)")]
    public float armedDown = .40f, armedSide = .25f, armedUp = .06f;
    public Color armedTint = new Color(.93f, .97f, 1f);
    public float trippedDown = .070f, trippedSide = .050f, trippedUp = .025f;
    public Color trippedTint = Color.white;
    public float unitDown = .20f, unitSide = .12f, unitUp = .07f;
    public Color unitTint = new Color(1f, .90f, .78f);
    /// <summary>Renderers whose bottom is above this height (soffit, main, tray, EMT) take the "lit from the floor"
    /// tripped set below instead of the four look-dev floor-bounce spots (not shipped). SP.</summary>
    public float highBand = 2.4f;
    public float highTrippedDown = .12f, highTrippedSide = .06f, highTrippedUp = .025f;

    [Header("Reflections, post, culling")]
    public RunProbeBox[] probes = new RunProbeBox[0];
    /// <summary>Probes by segment (71 s.5.8): the layout whose baked cubes the boxes load (null: this layout's name), and for each
    /// box the cube it reuses (empty: box i loads cube i). A corridor of another length reuses the 9-cell bake's three cubes
    /// (entrance, middle, goal), moved with their segments: no new bake per length.</summary>
    public string probeBake;
    public int[] probeCubes = new int[0];
    public float probeBlend = .15f;
    public int probeImportance = 2;
    /// <summary>F7 / C39 (stage C): the Run_B grade stays out of the neighbours. The main box runs between the long walls'
    /// centre lines and 0.15 m inside the end walls' with a 0.3 m blend (a camera beside the corridor stands 1.88 m or more
    /// off its axis: weight 0; one in it stands within 1.12 m: weight 1). The hand-over at each opening is its own mouth
    /// volume (the opening's width, postMouthDepth deep in the wall, blend postMouthBlend), so the grade fades over 1 m
    /// on the far side of the arch and of the goal door, as the 10-22 design had it, and nowhere else.</summary>
    public Vector3 postCentre = new Vector3(0f, 1.45f, 13.5f), postSize = new Vector3(3f, 2.9f, 26.7f);
    public float postBlend = .3f, postMouthBlend = 1f, postMouthDepth = .38f;
    /// <summary>F1 (stage C): the corridor is one room seen whole from the trip line. While the viewer is in it, or within
    /// cullBoxFade of it, every rig light runs; farther, each light fades over its last cullFade before cullDistance (the
    /// map's own lamp rule: lightRadius 16 m, the last 3 m). The goal head never culls.</summary>
    public float cullDistance = 16f, cullDistanceWebGL = 10f, cullFade = 3f, cullBoxFade = 3f;

    /// <summary>The openings in the end walls (rig space): the arch (centre x 0) and the goal door, and the goal door's lite
    /// while the leaf is shut (Kit_DoorLeaf_Ward_DA's F5: 0.381 m square, 1.194-1.575 m, 0.34 m from the hinge edge; the
    /// binder sets its x from the map's hinge). The light gate (isolate) uses them as the room's portals.</summary>
    [Header("Openings and the light gate (stage C, step 10 + C39)")]
    public float archHalf = .7f, archTop = 2.2f, goalHalf = .5f, goalTop = 2.1f;
    public float goalLiteX, goalLiteHalf = .1905f, goalLiteBottom = 1.1938f, goalLiteTop = 1.5748f;
    /// <summary>Every renderer the rig lights takes the gated twin of its material (FrontRoomsRunGate): map lamps reach the
    /// corridor only through its openings, never through its walls.</summary>
    public bool isolate = true;

    /// <summary>
    /// Card 4 (71 s.7.2 and s.9, decision 8c: D1, an honest Run door): the entrance is a Run door, the map's RN-F with set A's
    /// F5 lite as at the goal, instead of the arch. False in every room the map builds today (arches only); the binder sets it
    /// through UseEntranceDoor when the map builds a door on the entrance edge (the level-design line's card 5, from T3 after one plain Run!).
    /// </summary>
    public bool entranceDoor;
    /// <summary>Card 4: the entrance door's hinge jamb, +1 on the right (+X) or -1 on the left (the map hangs it); the ALARM ZONE
    /// card goes on its latch side, the NOTICE plate on its hinge side.</summary>
    public int entranceHinge = -1;

    /// <summary>
    /// Card 4: this layout's entrance becomes a Run door <paramref name="doorWidth"/> wide (ModuleUnits.DoorWidth, 1.0; its head
    /// goalTop, 2.1, the same RN-F as the goal), hinged on <paramref name="hingeSide"/> (+1 right, -1 left). The entrance face's
    /// opening and top become the door's, so the dress builds no arch reveal there (the DA frame sleeves its own, as at the goal);
    /// the light gate's entrance portal is the whole door while the leaf is off the latch and none while it is shut
    /// (FrontRoomsRunRig.SetEntranceOpen); the NOTICE plate moves to the hinge side, clear of the card on the latch side. Nothing
    /// else changes: the strips, units, fire gear, probes and the reset are the arch room's.
    /// </summary>
    public void UseEntranceDoor(float doorWidth, int hingeSide)
    {
        entranceDoor = true;
        entranceHinge = hingeSide >= 0 ? 1 : -1;
        var half = doorWidth * .5f;
        archHalf = half;
        archTop = goalTop;
        for (var i = 0; i < walls.Length; i++)
        {
            var f = walls[i];
            if (Mathf.Abs(f.along.x) < .5f || Mathf.Abs(Vector3.Dot(-f.start, f.normal)) > WallHalf + .01f) continue;
            f.gaps = new[] { new Vector2(halfWidth - half, halfWidth + half) };
            f.gapTops = new[] { goalTop };
            walls[i] = f;
        }
        for (var i = 0; i < wallItems.Length; i++)
        {
            var it = wallItems[i];
            if (it.kit != NoticePlateKit || it.point.z > 0f) continue;
            it.point.x = entranceHinge * Mathf.Min(half + NoticeClear, halfWidth - .15f);
            wallItems[i] = it;
        }
    }

    /// <summary>The NOTICE plate on the host face of the entrance wall (F8), and its clear distance from the opening's edge.</summary>
    public const string NoticePlateKit = "Kit_SafetyPlate_10x7";
    const float NoticeClear = .40f;

    /// <summary>Handheld tier (FrontRoomsRunRig.HandheldTier, never WebGL): every handheldWrapStride-th wrap (and the stutter
    /// tube) keeps its Light at wraps / kept times the intensity; one head per pool keeps its Light at handheldPoolGain
    /// (the other head's lens still lights); the threshold head and the goal head stay as they are; no beam cones;
    /// hard shadows.</summary>
    [Header("Handheld tier (stage C, step 9)")]
    public int handheldWrapStride = 2;
    public float handheldPoolGain = 1.8f;

    /// <summary>Look-dev only: the dress builds a shell of its own (0.1 m slabs with colliders, the floor's colliders).</summary>
    [Header("Dress (FrontRoomsRunDress)")]
    public bool buildShell;
    /// <summary>On the map (the binder): the map builds the structural shell (collision, both faces, its Run finish); the dress
    /// skins the corridor's inner faces (upper tone, soffit) 2 mm proud with its own renderers, so the rig's ambient, the
    /// lower tone and the VCT own every visible surface. The VCT lies 1 mm over the map's floor.</summary>
    public bool skinShell;
    public RunWallFace[] walls = new RunWallFace[0];
    public float floorX0 = -1.42f, floorX1 = 1.42f, floorZ0 = 0f, floorZ1 = 27f;
    public float laneHalf = .45f;
    public float[] accentRowsX = new float[0];
    public float accentWidth = .30f;
    public float waxBand = .15f;
    public float lowerToneTop = 1.2f, railY = .9f, coveHeight = .102f;
    public float mainX = .55f, mainY = 2.62f, trayX = -.60f, trayY = 2.70f;
    public float emtWallX = -1.42f;
    public float[] emtY = { 2.72f, 2.76f, 2.80f };
    public float runZ0 = 0f, runZ1 = 27f;
    public RunWallItem[] wallItems = new RunWallItem[0];
    public RunSideDoor[] sideDoors = new RunSideDoor[0];
    public RunObstacle[] obstacles = new RunObstacle[0];
    /// <summary>The compartment frames' lines (z), every third cell line inside the room (71 s.10; 10 RN-2: a 0.16 m block wall on
    /// the line, a pair of 1.0 m leaves in a 2.0 x 2.1 m frame held open on magnets). A new structure (rule 5b): empty unless
    /// Corridor is asked for frames, and nothing builds them yet (the frame kit comes with the recede, card 2).</summary>
    public float[] compartmentFrames = new float[0];
    /// <summary>The receding variant (71 s.4, decision 4; card 2): the line (z) the end stands on before the recede, L0 = 3 x the first
    /// length's cells, the reserved length running on to <c>length</c>; -1 in a plain room (every Corridor: today's game). With it the
    /// rig hides the strips beyond L0 until each is revealed (RevealTo), builds the carried goal unit and C42 on GoalMount, and gates
    /// the room's light at the moving end (SetGoalLine); FrontRoomsRunRecede moves them.</summary>
    public float recedeLine = -1f;
    /// <summary>The carried unit's heads (card 2): the goal head's intensity over a flood head's (it floods the end wall from 1.6 m
    /// where today's goal spot lit it from 6 m, call 4), and the floor head's aim this far before the door. SP, tuned on the stills
    /// until the door is again the brightest thing (71 s.5.1).</summary>
    public float carriedGoalGain = .9f, carriedFloorAhead = 4f;

    /// <summary>T-B: the unit whose battery feeds the remote heads (RunUnitDef.remote), the self-contained unit nearest the entrance
    /// (lowest z): the rig's RelayPoint and the dress's remote circuit start at its cabinet. -1 when every unit is remote.</summary>
    public int RemoteSource()
    {
        var source = -1;
        for (var u = 0; u < units.Length; u++)
            if (!units[u].remote && (source < 0 || units[u].z < units[source].z)) source = u;
        return source;
    }

    public Vector3 RightNormal => Vector3.left;
    public Vector3 LeftNormal => Vector3.right;

    static RunWallFace Face(Vector3 start, Vector3 along, float length, Vector3 normal, params Vector2[] gaps)
    {
        return new RunWallFace { start = start, along = along, length = length, normal = normal, gaps = gaps };
    }

    // ---------------------------------------------------------------- the corridor in whole cells (71 s.9, game visual card 1)
    /// <summary>A cell of the map's grid (MapGrid.CellSize): a Run! corridor is whole cells long.</summary>
    public const float CellLength = 3f;
    /// <summary>Today's room (CR-1: FrontRoomsRunRooms.Length, 27 m) and the lengths card 1 builds (71 s.3.2, decision 3: 7 for the
    /// run's first Run!, 9, 12 from T4, 14 at T5 where it fits). The cap is 14 cells, 42 m: there the planner's chunk rule, the 46 m
    /// far plane and the Relay's earliest arrival meet.</summary>
    public const int TodayCells = 9, MinCells = 7, MaxCells = 14;
    /// <summary>The bake every length reuses (71 s.5.8: one box-projected set a segment, moved with it, never baked again).</summary>
    public const string ProbeBakeName = "Corridor1x9";
    /// <summary>The extinguisher cabinets (left wall): the first at z 10.2, one more every 7 cells while the last one's reach (75 ft,
    /// NFPA 10, 1990: the farthest travel to an extinguisher) stops short of the goal wall; each face gap is the box (+-0.16).</summary>
    const float CabinetFirstZ = 10.2f, CabinetPitch = 21f, CabinetReach = 22.86f, CabinetHalfGap = .16f;

    /// <summary>The corridor's length in whole cells.</summary>
    public int Cells => Mathf.RoundToInt(length / CellLength);

    /// <summary>True for a length card 1 builds (MinCells .. MaxCells).</summary>
    public static bool ValidCells(int cells) => cells >= MinCells && cells <= MaxCells;

    /// <summary>Today's room as landed (CR-1: 1 x 9 cells, 27 m): Corridor(9), field for field the preset it replaces.</summary>
    public static RunRigLayout Corridor1x9(float archWidth = 1.4f, float doorWidth = 1f) => Corridor(TodayCells, archWidth, doorWidth);

    /// <summary>
    /// The map's Run! corridor (FrontRoomsRunRooms, CR-1) in whole cells: 1 x <paramref name="cells"/> (7 .. 14; anything else is
    /// refused with a warning and built at 9), 3 m a cell between the end walls' centre lines (L), faces at x +-1.42 and z 0.08 /
    /// L - 0.08, soffit 2.9; the entrance arch <paramref name="archWidth"/> wide (1.4, top 2.2) and the goal door
    /// <paramref name="doorWidth"/> wide (1.0, top 2.1), both centred (the r8 corridor, 11_run_dir_emergency_power.md s.2). Every
    /// position comes from the cell count by the rules the 9-cell preset was built to, never by scaling, so Corridor(9) is that
    /// preset field for field (FrontRoomsRunRigTests R18):
    /// - a strip every cell (z 1.8 + 3k), every one shadowed (F7); the stutter tube in cell 5 at every length (SP7's z 13.8);
    /// - heads every two cells: units on the odd cell lines from the entrance (z 3, 9, 15 ...), on alternate walls from the entry
    ///   unit (right); the goal unit always two cells before the goal wall (z L - 6), its +Z head the goal head, lighting the door
    ///   from 6 m as call 4 tuned it. With an even count the one three-cell interval is the last, before the goal unit (a one-cell
    ///   interval would double T10's 0.92 Hz pool rhythm). T-A at both ends, T-B remote heads between; F12's near-pool trim on
    ///   unit 0 +Z and unit 1 -Z;
    /// - an obstacle in every pool but the goal's (midway between two units: every obstacle sits in a pool, darkness is never
    ///   cover), the chair dolly, the janitor cart and the hand truck in turn, on alternate walls from the right; a kit on its
    ///   other wall is mirrored (x, yaw);
    /// - the locked side doors 2 m into their cell: ELECTRICAL ROOM in cell 1 on the right (z 5, by the entry unit), NOT AN EXIT
    ///   two cells before the goal on the right (z L - 4), STAFF ONLY in cell 5 on the left (z 17) when it stands a cell or more
    ///   short of NOT AN EXIT (so not at 7 cells);
    /// - the fire gear by the entrance (pull station and bell at z 1, right), extinguisher cabinets on the left from z 10.2 (a
    ///   second at z 31.2 from 12 cells: CabinetReach), the NOTICE plate on the host face right of the arch;
    /// - probes by segment (71 s.5.8): one 9.6 m box a three-cell segment, the entrance segment's at z 4.5, the middle ones every
    ///   9 m on, the goal segment's at L - 4.54, each reusing the 9-cell bake's entrance, middle or goal cube (probeBake,
    ///   probeCubes): no new bake for a length;
    /// - the post box, floor, services and runs over 0 .. L, the goal assembly (goal point, goal face and door, goal unit) at L;
    /// - <paramref name="frames"/>: the compartment frames' lines, every third cell line inside the room (z 9, 18, 27, 36). A new
    ///   structure (rule 5b): for scene 4 and, once Red has walked SP7, the recede; today's game never asks for them.
    /// </summary>
    public static RunRigLayout Corridor(int cells, float archWidth = 1.4f, float doorWidth = 1f, bool frames = false)
    {
        if (!ValidCells(cells))
        {
            Debug.LogWarning("[RunRig] a Run! corridor of " + cells + " cells is outside " + MinCells + ".." + MaxCells + " (the cap is " + MaxCells + " cells, " + (MaxCells * 3) + " m): built at " + TodayCells + " cells");
            cells = TodayCells;
        }
        return Make(cells, archWidth, doorWidth, frames, 0);
    }

    /// <summary>The receding variant's first length (71 s.4.3: the end stands at 27 m, a third of it is FD1) and the lengths it backs
    /// away to (decision 4: 9 -> 12 from T4 on B2 or deeper, 9 -> 14 at T5 on B3 or deeper).</summary>
    public const int RecedeFromCells = 9;
    /// <summary>The carried goal unit's mount plate face, this far before the head's line (Kit_RunRecede_Head's arm, lamp_mount).</summary>
    public const float CarriedUnitZ = -1.68f;

    /// <summary>
    /// The receding Run! (71 s.4-s.5, decisions 4 and 5; card 2, head first): the corridor planned at <paramref name="toCells"/> (12 or
    /// 14) with its end standing on the line of <paramref name="fromCells"/> (9: z 27); anything else is refused with a warning and a
    /// plain 9-cell corridor is built. A new structure (rule 5b): nothing in today's game asks for it. As Corridor(toCells, frames),
    /// with the variant's rules:
    /// - the compartment frames short of the end (FD1 on z 9, the trigger plane; FD2 on z 18); none in the length the end travels;
    /// - the units of the fixed length only (half a cell past their odd lines, clear of the frames), every one but the entry unit a
    ///   remote head; the goal unit rides the end (carried, on the head's arm, CarriedUnitZ before its line);
    /// - no side doors (71 s.4.8 item 9: the way out is never in doubt), the cabinets in the fixed length (10.2, then 24.2: the
    ///   second's 75 ft reaches the deepest end), an obstacle in every pool of the fixed length but the goal's;
    /// - the goal point on the end's first line (it moves with the end); the strips, finishes, services and probes over the whole
    ///   reserved length (the rig hides the strips beyond the end, FrontRoomsRunRecede the props, until each seat).
    /// </summary>
    public static RunRigLayout Receding(int fromCells, int toCells, float archWidth = 1.4f, float doorWidth = 1f)
    {
        if (fromCells != RecedeFromCells || (toCells != 12 && toCells != 14))
        {
            Debug.LogWarning("[RunRig] a receding Run! of " + fromCells + " -> " + toCells + " cells is not one decision 4 builds (" + RecedeFromCells + " -> 12, " + RecedeFromCells + " -> 14): built as a plain corridor of " + TodayCells + " cells");
            return Corridor(TodayCells, archWidth, doorWidth);
        }
        return Make(toCells, archWidth, doorWidth, true, fromCells);
    }

    static RunRigLayout Make(int cells, float archWidth, float doorWidth, bool frames, int recedeFrom)
    {
        var n = cells;
        var len = CellLength * n;
        var receding = recedeFrom > 0;
        var l0 = receding ? CellLength * recedeFrom : len;
        var frameLines = frames ? FrameLines(len, l0, receding) : new float[0];
        var w = 1.42f;
        const float wh = .08f;
        var ah = archWidth * .5f;
        var dh = doorWidth * .5f;
        var l = new RunRigLayout
        {
            name = receding ? "Corridor1x" + n + "r" + recedeFrom : "Corridor1x" + n,
            halfWidth = w, length = len, height = 2.9f,
            units = CorridorUnits(n, frames, recedeFrom),
            goalPoint = new Vector3(0f, 1.05f, l0),
            recedeLine = receding ? l0 : -1f,
            stutterLamp = 4,
            archHalf = ah, archTop = 2.2f, goalHalf = dh, goalTop = 2.1f, goalLiteX = 0f,
            postCentre = new Vector3(0f, 1.45f, len * .5f), postSize = new Vector3(3f, 2.9f, len),
            buildShell = true,
            floorX0 = -w, floorX1 = w, floorZ0 = 0f, floorZ1 = len,
            laneHalf = .45f, accentRowsX = new[] { -.6f, .6f },
            mainX = .55f, trayX = -.60f, emtWallX = -w, runZ0 = 0f, runZ1 = len,
        };
        // A strip every cell. F7 (stage C): every one shadowed, so none lights the neighbours through the long walls (6 of 9 did, up
        // to 143 levels on the Office wall in the preview): armed carries a shadowed spot a cell, tripped one a head. WebGL keeps
        // its one (ownLampShadows[0]).
        l.ownLamps = new Vector3[n];
        l.ownLampShadows = new int[n];
        for (var k = 0; k < n; k++)
        {
            l.ownLamps[k] = new Vector3(0f, 2.9f, 1.8f + 3f * k);
            l.ownLampShadows[k] = k;
        }
        l.probes = CorridorProbes(n, len, out var cubes);
        if (n != TodayCells)
        {
            l.probeBake = ProbeBakeName;
            l.probeCubes = cubes;
        }
        // The locked side doors (RN-K props), 2 m into their cell.
        var stencilZ = CellLength * (n - 2) + 2f;
        var staffZ = CellLength * 5 + 2f;
        var doors = new System.Collections.Generic.List<RunSideDoor> { new RunSideDoor { z = CellLength * 1 + 2f, side = 1f, face = "electrical" } };
        if (staffZ <= stencilZ - CellLength) doors.Add(new RunSideDoor { z = staffZ, side = -1f, face = "staff" });
        doors.Add(new RunSideDoor { z = stencilZ, side = 1f, face = "stencil" });
        l.sideDoors = doors.ToArray();
        // Receding (71 s.4.8 item 9): no side door, branch or false door inside a receding room.
        if (receding) l.sideDoors = new RunSideDoor[0];
        var cabinets = new System.Collections.Generic.List<float> { CabinetFirstZ };
        while (cabinets[cabinets.Count - 1] + CabinetReach < len) cabinets.Add(cabinets[cabinets.Count - 1] + CabinetPitch);
        // Receding: the walls the end travels past carry nothing proud but the rail, so a cabinet due there stands in the fixed length,
        // 2.8 m short of the end's first line (24.2: its reach covers the deepest end, 42 m).
        if (receding)
            for (var i = 1; i < cabinets.Count; i++)
                if (cabinets[i] > l0 - 2f) cabinets[i] = l0 - 2.8f;
        // Long faces run the full length (their first and last 0.08 m lie inside the end walls). Their gaps: each side door's leaf
        // (+-0.5) plus 45 mm under the F4 casing (+-0.549), so the lower tone tucks under the casing and the rail stops clear, and
        // each cabinet's box on the left.
        const float dg = .545f;
        var leftGaps = new System.Collections.Generic.List<Vector2>();
        var rightGaps = new System.Collections.Generic.List<Vector2>();
        for (var i = 0; i < cabinets.Count; i++) leftGaps.Add(new Vector2(cabinets[i] - CabinetHalfGap, cabinets[i] + CabinetHalfGap));
        for (var i = 0; i < l.sideDoors.Length; i++)
        {
            var d = l.sideDoors[i];
            (d.side > 0f ? rightGaps : leftGaps).Add(new Vector2(d.z - dg, d.z + dg));
        }
        // A compartment frame's stub stands on both long walls (0.16 m on its line): the finishes' rail stops clear of it.
        for (var i = 0; i < frameLines.Length; i++)
        {
            leftGaps.Add(new Vector2(frameLines[i] - FrameHalfGap, frameLines[i] + FrameHalfGap));
            rightGaps.Add(new Vector2(frameLines[i] - FrameHalfGap, frameLines[i] + FrameHalfGap));
        }
        leftGaps.Sort((p, q) => p.x.CompareTo(q.x));
        rightGaps.Sort((p, q) => p.x.CompareTo(q.x));
        var goal = Face(new Vector3(-w, 0f, len - wh), Vector3.right, w * 2f, Vector3.back, new Vector2(w - dh, w + dh));
        goal.gapTops = new[] { 2.1f };
        var entry = Face(new Vector3(-w, 0f, wh), Vector3.right, w * 2f, Vector3.forward, new Vector2(w - ah, w + ah));
        entry.gapTops = new[] { 2.2f };
        l.walls = new[]
        {
            Face(new Vector3(-w, 0f, 0f), Vector3.forward, len, Vector3.right, leftGaps.ToArray()),
            Face(new Vector3(w, 0f, 0f), Vector3.forward, len, Vector3.left, rightGaps.ToArray()),
            entry,
            goal,
        };
        var items = new System.Collections.Generic.List<RunWallItem>
        {
            new RunWallItem { kit = "Kit_PullStation", point = new Vector3(w, 1.2f - .09f, 1f), normal = Vector3.left },
            new RunWallItem { kit = "Kit_FireBell", point = new Vector3(w, 2.3f, 1f), normal = Vector3.left },
        };
        for (var i = 0; i < cabinets.Count; i++)
            items.Add(new RunWallItem { kit = "Kit_ExtinguisherCabinet", point = new Vector3(-w, 1.1f - .305f, cabinets[i]), normal = Vector3.right });
        // The NOTICE plate on the host side of the entrance wall (its outside face, z -0.08: F8, it was buried in the wall), right of
        // the arch seen from outside; the ALARM ZONE card goes on the left (FrontRoomsRunRigBinder).
        items.Add(new RunWallItem { kit = "Kit_SafetyPlate_10x7", point = new Vector3(Mathf.Min(ah + .40f, w - .15f), 1.5f, -wh), normal = Vector3.back });
        l.wallItems = items.ToArray();
        // An obstacle in every pool but the goal's, the kits in turn, on alternate walls from the right; mirrored on its other wall.
        // (A carried goal unit, receding only, is the last unit and makes no pool.)
        var pools = l.units.Length - 1;
        if (receding) pools = l.units.Length - 2;
        l.obstacles = new RunObstacle[pools];
        for (var p = 0; p < pools; p++)
        {
            var o = PoolObstacles[p % PoolObstacles.Length];
            var centre = (l.units[p].z + l.units[p + 1].z) * .5f;
            var mirror = Mathf.Sign(o.position.x) != (p % 2 == 0 ? 1f : -1f);
            l.obstacles[p] = new RunObstacle
            {
                kit = o.kit,
                position = new Vector3(mirror ? -o.position.x : o.position.x, 0f, centre + o.position.z),
                yaw = mirror ? -o.yaw : o.yaw,
            };
        }
        if (frames) l.compartmentFrames = frameLines;
        return l;
    }

    /// <summary>A compartment frame's half gap in the long walls' finishes (its 0.16 m stub plus 20 mm either side).</summary>
    const float FrameHalfGap = .10f;

    /// <summary>The compartment frames (71 s.10 SP7: FD1 on z 9, the receding variant's trigger plane at a third of 27 m, and FD2 on
    /// z 18; 10 RN-2 every three cells): in a receding room the ones short of the end's first line; in a plain room the ones at least
    /// 3 m from the goal unit and 6 m from the goal wall (a 7- or 8-cell room keeps FD1 only).</summary>
    static float[] FrameLines(float len, float l0, bool receding)
    {
        var list = new System.Collections.Generic.List<float>();
        for (var k = 1; k <= 2; k++)
        {
            var z = CellLength * 3 * k;
            if (receding) { if (z < l0 - .5f) list.Add(z); continue; }
            if (Mathf.Abs(z - (len - 2f * CellLength)) >= CellLength - .001f && len - z >= 2f * CellLength - .001f) list.Add(z);
        }
        return list.ToArray();
    }

    /// <summary>The pool obstacles as the 9-cell preset placed them, relative to their pool's centre, on their own wall's side
    /// (lane >= 1.4 m, 10_plan s.2.4; F2's dark albedo).</summary>
    static readonly RunObstacle[] PoolObstacles =
    {
        new RunObstacle { kit = "Kit_ChairDolly8", position = new Vector3(1.0f, 0f, .4f), yaw = 90f },
        new RunObstacle { kit = "Kit_JanitorCart", position = new Vector3(-.63f, 0f, 0f), yaw = 90f },
        new RunObstacle { kit = "Kit_HandTruck_Cartons", position = new Vector3(1.05f, 0f, .2f), yaw = -90f },
    };

    /// <summary>Heads every two cells (Corridor): unit u on cell line 2u + 1, the last, the goal unit, on line cells - 2. In a framed
    /// corridor every unit but the goal unit stands half a cell on (z 4.5, 10.5, 16.5 ...): on line 9 it would stand in FD1's stub
    /// (card 1's flag), and the pools keep their 6 m. Receding: the fixed length's units only, then the carried goal unit.</summary>
    static RunUnitDef[] CorridorUnits(int cells, bool frames = false, int recedeFrom = 0)
    {
        var count = (cells - 1) / 2;
        var units = new RunUnitDef[count];
        for (var u = 0; u < count; u++)
        {
            var goal = u == count - 1;
            units[u] = new RunUnitDef
            {
                z = CellLength * (goal ? cells - 2 : 2 * u + 1),
                side = u % 2 == 0 ? 1f : -1f,
                autoAim = true,
                goalPlus = goal,
                // Zone lamps (Red 2026-10-31, T-A + T-B): the self-contained units stay at the entry and the goal ends; those between
                // are remote heads on brackets, fed from the entry unit along both walls. Heads, aims and pools unchanged.
                remote = u > 0 && !goal,
            };
        }
        // F12 (stage C): the near pool (z 6) read .220 x armed against r8's .169 (+30 %): its two heads x 0.77.
        units[0].trimPlus = -.23f;
        units[1].trimMinus = -.23f;
        if (!frames && recedeFrom <= 0) return units;
        for (var u = 0; u < count; u++)
            if (!units[u].goalPlus) units[u].z += CellLength * .5f;
        if (recedeFrom <= 0) return units;
        var l0 = CellLength * recedeFrom;
        var list = new System.Collections.Generic.List<RunUnitDef>();
        for (var u = 0; u < count; u++)
            if (!units[u].goalPlus && units[u].z < l0 - CellLength) list.Add(units[u]);
        list.Add(new RunUnitDef { z = l0 + CarriedUnitZ, side = 0f, autoAim = true, goalPlus = true, carried = true });
        return list.ToArray();
    }

    /// <summary>Probes by segment (71 s.5.8): (cells + 2) / 3 boxes of 3.16 x 3.22 x 9.6 m (0.16 m over the shell, VL195), the
    /// entrance segment's at z 4.5 (from 0.3 m before the entrance line), the middle ones every 9 m on, the goal segment's at
    /// L - 4.54 (to 0.26 m past the goal line). <paramref name="cubes"/>: the 9-cell bake's cube each reuses (0 the entrance's,
    /// 1 the middle's, 2 the goal's).</summary>
    static RunProbeBox[] CorridorProbes(int cells, float len, out int[] cubes)
    {
        var count = (cells + 2) / 3;
        var boxes = new RunProbeBox[count];
        cubes = new int[count];
        for (var i = 0; i < count; i++)
        {
            var last = i == count - 1;
            var z = last ? (float)(len - 4.54) : 4.5f + 9f * i;
            boxes[i] = new RunProbeBox { centre = new Vector3(0f, 1.45f, z), size = new Vector3(3.16f, 3.22f, 9.6f) };
            cubes[i] = i == 0 ? 0 : last ? 2 : 1;
        }
        return boxes;
    }
}

/// <summary>
/// Run! direction B (EMERGENCY POWER), production rig (run_b_production/10_plan.md): the lights and states of one
/// Run room. It knows nothing about the map or the stream: a RunRigLayout says where things are, a host says who
/// owns the armed ceiling lamps.
///   Zone lamps (Red 2026-10-31, research/zone_lamps): the ceiling lamps are R-B's bare strips with wire guards (the
///   wraparound only without the kit; every "wrap" below is such a lamp), and the two middle units are T-B remote heads
///   on brackets (RunUnitDef.remote), fed by the dress's remote circuit from the entry unit; the end units stay T-A. Each
///   strip's middle tube is red-coated on the battery circuit (card zone_lamps 1): dark oxblood armed, struck with the heads
///   at the trip (RedTube); the room's red light and the alarm fronts are card 3 (RunRedLook, below).
///   Card 3 (71 s.6, decision 6): the look a room trips into, RedLook (DefaultRedLook: B, the alarm pulse, since it passed the
///   project's own flash check, Tools/lookdev/flash_check.py (WCAG 2.3.1's window on 11-04; a quarter of the whole screen since 2026-11-12); A is the fallback). Today is the trip described next, as landed. A and B keep every clock below but the strips' and the pool heads':
///   the front (frontSpeed from the entrance's strip) takes each strip's white out, its red tube and its Light turn red headDelay
///   later (redLightIntensity, redLightColor; the halo redHaloColor; the tube RedTube x the strip's red level), the pool heads rise
///   with it, the ambient takes redTrippedTint; B adds the pulse (pulseFirst, pulsePeriod, pulseCount). Events for the sound line:
///   RedStrike per strip, PulseStarted per pulse.
///   Armed: wraparounds on (cell 5 stutters dim), red AC ON pilots lit, heads off, cool bounce ambient.
///   Trip (t 0): the mains drop (every wrap 1 -> 0 in 0.06 s, lens afterglow 0.03 decaying tau 0.5 s), pilots out,
///   0.35 s of black, then each head rises 0 -> 1 over 0.18 s (ease-in) from 0.35 + 0.004 z: hard warm pools.
///   No EXIT sign (C41, 2026-10-31). REDUCE FLASHING: no black gap, wraps fade over 0.5 s, heads rise over 0.5 s from 0.25 s.
///   Goal window light (C42): one unshadowed spot past the goal wall, outside the trip and the cull, crossfaded against
///   the far room's lamp (FarRoomLamp) so the goal door's F5 lite reads as a lit square from the trip line. Not on WebGL.
///   Warn (CR-4, armed): the map's stage-1 / 2 burst envelope on the rig's own wraps (Warn(stage)).
///   Reset (map only; the stream resets out of view): heads out in one change, one flick per wrap rippling from the
///   entrance 0.025 s a cell, dark, then the re-strike sweeps from 0.45 s at 0.15 s a cell; pilots relight (F3, stage C).
///   Cull (F1, stage C): every light runs while the viewer is in the room or near it; farther, each fades as the map's
///   lamps do (16 m, the last 3 m); the goal head never culls.
///   Light gate (step 10 + C39, stage C): every renderer the rig lights takes its material's gated twin
///   (FrontRoomsRunGate) and the room's box in its property block, so a map lamp (Level 0 or Office) reaches the corridor
///   only through the arch or the goal opening, never through a wall. Every wrap is shadowed (F7), so the rig never lights
///   a neighbour through a wall either.
/// Evaluate(t) is deterministic (look-dev, tests); Tick(dt) allocates nothing. Events carry world positions for the
/// sound chat (CR-S3); the rig plays no audio (AUDIO_CONTRACT). WebGL tier: inside
/// (UNITY_WEBGL &amp;&amp; !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW, one 80-degree spot per unit, no cookies, cones,
/// halos or box probes, only the nearest head shadowed. Handheld tier (HandheldTier: phones and tablets, never WebGL;
/// step 9): ApplyHandheldTier after the desktop build, nothing else; the desktop build never calls it.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsRunRig : MonoBehaviour
{
#if (UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW
    public static readonly bool WebGLTier = true;
#else
    public static readonly bool WebGLTier = false;
#endif

    /// <summary>Tools: build the handheld tier in the editor (the phone frame). Never set by the game.</summary>
    public static bool ForceHandheldForTools;

    /// <summary>
    /// Card 3: the look every rig built from now on trips into (RedLook). A, ALARM CIRCUIT: B, ALARM PULSE, is the look Red picked
    /// (71 decision 6, Red 11-03: all as recommended), with A its fallback. Neither Harding FPA nor PEAT runs on this Mac, so Red chose the
    /// project's own check (11-04, words in 60_production_66.md C3.10): Tools/lookdev/flash_check.py, WCAG 2.x's general and red flash rules counted by WCAG 2.3.1's 10-degree window
    /// (since 2026-11-12 by a quarter of the whole screen, the window a warning), on the harness's T9 capture of B: at most 1 flash a second, under the limit of 3 (60_production_66.md C3.10, RULES 11).
    /// Reduce Flashing still drops the pulse. Today: the trip as landed. The game never sets it; tools and scene 4 may.
    /// </summary>
    public static RunRedLook DefaultRedLook = RunRedLook.AlarmPulse;

    /// <summary>
    /// Step 9 (stage C): phones and tablets (FrontRoomsHandheld.Active: true on iOS / Android players, false in desktop
    /// players, in the editor only with the handheld preview), never the WebGL tier (its own). Read once per rig, at
    /// Build. The desktop build is untouched: the only use is one guarded call, ApplyHandheldTier, after the desktop
    /// build has finished (60_production_66.md, stage C: the proof).
    /// </summary>
    public static bool HandheldTier
    {
        get
        {
#if (UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW
            return false;
#else
            return ForceHandheldForTools || FrontRoomsHandheld.Active;
#endif
        }
    }

    static readonly int EmissionId = Shader.PropertyToID("_EmissionColor");
    static readonly int DensityId = Shader.PropertyToID("_Density");
    static readonly int GateAId = Shader.PropertyToID("_FR_RunGateA"), GateBId = Shader.PropertyToID("_FR_RunGateB"),
        GateCId = Shader.PropertyToID("_FR_RunGateC"), GateDId = Shader.PropertyToID("_FR_RunGateD"), GateEId = Shader.PropertyToID("_FR_RunGateE");

    // ---------------------------------------------------------------- built parts
    sealed class Head
    {
        public Light light;
        public Renderer[] lens;      // every LOD renderer of the lamp kit
        public int[] lensIndex;
        public Renderer beam;
        public float z;
        public float baseIntensity;
        public bool goal;
        public bool hasLight;
        public Vector3 world;
        public int unit;
        public bool plus;
        public bool relayFired;
        /// <summary>T-B: on a remote mount (its relay is the entry unit's); relayWorld = that relay's cabinet centre.</summary>
        public bool remote;
        /// <summary>On the receding end's carried unit (RunUnitDef.carried): never culled, as the goal head.</summary>
        public bool carried;
        public Vector3 relayWorld;
        /// <summary>The intensity the state wants (before the cull's weight) and whether the state has it on.</summary>
        public float drive;
        public bool lit;
    }

    sealed class Wrap
    {
        public Light light;
        public Renderer[] lens;
        public int[] lensIndex;
        public Renderer halo;
        public float level = 1f;
        public float z;
        /// <summary>The lens at full level: wrapLensEmission, or stripLensEmission for a bare strip (R-B).</summary>
        public Color lensColor;
        /// <summary>R-B: the lens is the bare tubes, so the stutter tube's lens follows its light (a wrap's lens kept its level).</summary>
        public bool bare;
        /// <summary>The strip's red tube (card zone_lamps 1) as SetLens takes it, or null for a strip or wrap without one.</summary>
        public Renderer[] red;
        public int[] redIndex;
        /// <summary>The intensity the state wants (before the cull's weight) and whether the state has it on.</summary>
        public float drive;
        public bool lit;
        /// <summary>Receding (card 2): a strip in the length the end has not uncovered yet: off, its fixture inactive, until RevealTo.</summary>
        public bool hidden;
        public GameObject root;
        /// <summary>Receding (card 2, 71 s.5.7): an uncovered strip strikes once as its cell seats: -1 waiting for the seat (dark), 0..1 its
        /// one-way rise (0.4 s; 0.5 s under Reduce Flashing), 1 as the room's state has it (every strip of a plain room).</summary>
        public float strike = 1f;
        /// <summary>Card 3: when the front passes it (s after the trip): its distance from the entrance's strip / frontSpeed.</summary>
        public float front;
        /// <summary>Card 3: its Light's shadows as built (the handheld tier's included), restored when it is white again.</summary>
        public LightShadows armedShadows;
        /// <summary>Card 3: its Light is red now (shadows and slice as redStripShadows / redShadowTier), and its red has struck this trip.</summary>
        public bool redPhase, redFired;
        public UniversalAdditionalLightData urp;
        public int armedTier;
    }

    struct Emissive
    {
        public Renderer renderer;
        public int index;
    }

    // Per ambient renderer: its SH set (0 low, 1 high, 2 unit) and whether it was CustomProvided by us.
    struct AmbientEntry
    {
        public Renderer renderer;
        public int materials;     // cached: Renderer.sharedMaterials allocates
        public byte kind;
        public bool host;
        public LightProbeUsage original;
    }

    public RunRigLayout Layout { get; private set; }
    public RunRigHost Host { get; private set; }
    public RunRigState State { get; private set; } = RunRigState.Armed;
    /// <summary>Seconds since the trip (Tripping / Tripped) or since the reset began (Resetting); -1 armed.</summary>
    public float Clock { get; private set; } = -1f;
    /// <summary>Host lamps: true when MainsAt changed this Tick (the host re-applies its lamp outputs).</summary>
    public bool MainsDirty { get; private set; }
    public int HeadCount => heads == null ? 0 : heads.Length;
    public int OwnLampCount => wraps == null ? 0 : wraps.Length;
    /// <summary>Half the length of the rig's own ceiling lamp along the corridor (what a ceiling item such as the ALARM ZONE
    /// detector clears): the R-B strip's when its kit is in the build, else the wraparound's 1.235 m.</summary>
    public static float OwnLampHalfLength(RunRigLayout layout)
    {
        return layout != null && layout.bareStrips && FrontRoomsLampKit.Available(FrontRoomsLampKit.Family.Strip) ? FrontRoomsLampKit.StripHalfLength : WrapHalfLength;
    }
    const float WrapHalfLength = .6175f;
    /// <summary>The remote mounts built (T-B, RunUnitDef.remote); a remote unit without the kit keeps its cabinet.</summary>
    public int RemoteMountCount { get; private set; }
    /// <summary>The strips built with their red tube (card zone_lamps 1).</summary>
    public int RedTubeCount { get; private set; }
    public int ProbeCount => (armedProbes == null ? 0 : armedProbes.Length) + (trippedProbes == null ? 0 : trippedProbes.Length);
    /// <summary>True when this rig was built in the handheld tier (step 9).</summary>
    public bool Handheld { get; private set; }
    /// <summary>The renderers that took a gated twin (step 10; tests).</summary>
    public int GatedRenderers { get; private set; }
    /// <summary>The goal opening is open (the whole door) rather than shut (its lite only), as the gate last saw it.</summary>
    public bool GoalOpen { get; private set; }
    /// <summary>Card 4: a Run door entrance's leaf is off the latch (the whole door is the entrance portal) rather than shut (no
    /// portal), as the gate last saw it. Ignored by an arch entrance (every room today).</summary>
    public bool EntranceOpen { get; private set; }
    /// <summary>C42: the goal window light (null in the WebGL tier or when the layout has none).</summary>
    public Light GoalWindowLight => goalLight;
    /// <summary>
    /// C42: the far room's lamp, 0 (dark) .. 1 (fully lit, as the map's lamp tick applies it: level x its distance fade), or
    /// below 0 when the far room has no lamp. Set by the map hook (FrontRoomsRunRigBinder); null: the rig's estimate (a lamp at
    /// farLampDistance past the goal wall, culled by the map's 16 m / 3 m rule against the viewer). Called once per Tick; it
    /// must not allocate.
    /// </summary>
    public Func<float> FarRoomLamp { get; set; }
    /// <summary>The goal window light's weight last Tick (0 off .. 1 full; tests and tools).</summary>
    public float GoalLightWeight { get; private set; }

    /// <summary>Receding (card 2): the transform the receding end moves (along local z, from 0 at the end's first line). The carried goal
    /// unit and C42 hang under it, so they ride the end; null in a plain room (today's game).</summary>
    public Transform GoalMount => goalMount;
    /// <summary>Receding: true while the goal door looks onto the length the end has not uncovered (no lamp beyond it: C42 at full);
    /// FrontRoomsRunRecede clears it at the final seat, when the door looks onto the release. False in a plain room.</summary>
    public bool GoalBeyondHidden { get; set; }
    /// <summary>The far end of the room the light gate uses (rig z): the goal wall's line, or the receding end's (SetGoalLine).</summary>
    public float GoalLine => goalLine >= 0f ? goalLine : Layout.length;
    /// <summary>Receding: the strips still hidden beyond the end (tests and tools).</summary>
    public int HiddenWraps
    {
        get
        {
            var n = 0;
            if (wraps != null) for (var k = 0; k < wraps.Length; k++) if (wraps[k].hidden) n++;
            return n;
        }
    }

    /// <summary>Raised on every state change, with the room's centre.</summary>
    public event Action<RunRigState, Vector3> StateChanged;
    /// <summary>Raised at t 0 with the room's centre (the contactor drop-out).</summary>
    public event Action<Vector3> MainsDropped;
    /// <summary>Raised once per head as its transfer relay pulls in (head index, the head's position). A remote head
    /// (IsRemoteHead) has no relay at its position: its relay is the entry unit's, at RelayPoint.</summary>
    public event Action<int, Vector3> TransferRelay;

    /// <summary>T-B (the sound line, 2026-11-03: one click per relay, at the entry cabinet): true when head i hangs on a remote mount, so
    /// the relay that switches it sits in the entry unit's cabinet (RelayPoint), not at the head.</summary>
    public bool IsRemoteHead(int i) => heads != null && i >= 0 && i < heads.Length && heads[i].remote;

    /// <summary>The world point of the transfer relay that switches head i: the centre of its unit's cabinet, or for a remote head
    /// that of the entry unit, which feeds it. Heads switched by one relay share exactly the same point. Zero when out of range.</summary>
    public Vector3 RelayPoint(int i) => heads == null || i < 0 || i >= heads.Length ? Vector3.zero : heads[i].relayWorld;
    /// <summary>Raised when an animated reset begins.</summary>
    public event Action<Vector3> ResetStarted;

    /// <summary>Card 3: this rig's look (DefaultRedLook at Build). It takes effect at the next trip: a tripped room keeps the look it
    /// tripped with (TripLook) until it is armed again, as scene 4's keys do (70 s.9).</summary>
    public RunRedLook RedLook { get; set; }
    /// <summary>Card 3: the look of the current or last trip.</summary>
    public RunRedLook TripLook => tripLook;
    /// <summary>Card 3 (71 s.5.7): B's pulses wait while this is true. A receding room's binder holds them when it builds the room and lets
    /// them go at the end's final seat (ReleasePulses); every other room never holds them.</summary>
    public bool PulseHeld { get; set; }
    /// <summary>Card 3: raised once per strip as its red strikes under the alarm (A and B; strip index, the strip's world point): the
    /// battery relay that turns its red tube and its Light red, so one click per cell as the front passes. Never in Today, in
    /// TripImmediate or under Reduce Flashing's cross-fade (it is raised then too, all at the trip, as each strip's relay pulls in).</summary>
    public event Action<int, Vector3> RedStrike;
    /// <summary>Card 3: raised as each of B's pulses leaves the entrance's strip (pulse 0 .., the strip's world point); the dip then runs
    /// to the goal door at frontSpeed. Nothing under Reduce Flashing.</summary>
    public event Action<int, Vector3> PulseStarted;
    /// <summary>Card 3: B's pulses started this trip (tests and tools).</summary>
    public int PulsesStarted => pulsesFired;

    /// <summary>Card 3 (71 s.5.7): the receding end's final seat: B's pulses may begin, at the later of pulseFirst after the trip and
    /// <paramref name="delay"/> from now. No effect unless held.</summary>
    public void ReleasePulses(float delay = 1f)
    {
        if (!PulseHeld) return;
        PulseHeld = false;
        var tripped = State == RunRigState.Tripping || State == RunRigState.Tripped;
        pulseFrom = tripped ? Mathf.Max(Layout.pulseFirst, Clock + delay) : Layout.pulseFirst;
    }

    Head[] heads;
    Wrap[] wraps;
    Emissive[] pilots;
    AmbientEntry[] ambient;
    ReflectionProbe[] armedProbes, trippedProbes;
    Light goalLight;
    Transform viewer;
    Light[] cullLights;
    float cullBox = 1f;
    float wrapScale = 1f;
    bool gateOn;
    Vector4 gateA, gateB, gateC, gateD, gateE;
    float warn = 1f;
    // CR-4 burst (armed only): its clock (-1 none), dip count, per-dip depth and hold, the reduced sag, and per-wrap jitter.
    float burstClock = -1f, burstEnd;
    int burstDips, burstCount;
    bool burstReduced;
    readonly float[] dipDepth = new float[3], dipHold = new float[3];
    float[] wrapJitter;
    float stutterClock;
    float lastMains = -1f;
    bool hostAcquired;
    float reducedMix;
    MaterialPropertyBlock block;
    SphericalHarmonicsL2 armedSH, trippedSH, highTrippedSH, unitTrippedSH;
    readonly SphericalHarmonicsL2[] shScratch = new SphericalHarmonicsL2[1];
    float lastAmbientW = -1f, lastAmbientH = -1f;
    float maxHeadZ;
    Transform goalMount;
    float goalLine = -1f;
    bool striking;
    // Card 3: the look of this trip, B's first pulse (float.MaxValue: held), the pulses started, the red trip's ambient and halo colours.
    RunRedLook tripLook;
    float pulseFrom = 3f, frontOrigin, frontEnd;
    int pulsesFired;
    bool pulsesDone, redDirty;
    SphericalHarmonicsL2 redTrippedSH, redHighTrippedSH;
    Vector4 haloWhite, haloRed;
    Color wrapLinear, redLinear;
    static readonly int HaloColorId = Shader.PropertyToID("_Color");
    Material beamMaterial, haloMaterial;
    static Mesh floodCone, goalCone, haloQuad;

    // ---------------------------------------------------------------- construction
    /// <summary>
    /// Build the rig under <paramref name="parent"/> (a child "Run B / rig"): units, heads, signs, own lamps (OwnLamps),
    /// probes and the Run_B post volume. <paramref name="hostRenderers"/> (may be null) are the host's shell renderers
    /// (walls, floor, ceiling) that take the rig's ambient while the host acquires them (AcquireHost).
    /// </summary>
    public static FrontRoomsRunRig Create(Transform parent, RunRigLayout layout, RunRigHost host, Renderer[] hostRenderers = null, Transform dressRoot = null)
    {
        var go = new GameObject("Run B / rig");
        go.transform.SetParent(parent, false);
        var rig = go.AddComponent<FrontRoomsRunRig>();
        rig.Build(layout, host, hostRenderers, dressRoot);
        return rig;
    }

    void Build(RunRigLayout layout, RunRigHost host, Renderer[] hostRenderers, Transform dressRoot)
    {
        Layout = layout ?? RunRigLayout.Corridor1x9();
        Host = host;
        block = new MaterialPropertyBlock();
        armedSH = BounceSH(Layout.armedUp, Layout.armedSide, Layout.armedDown, Layout.armedTint);
        trippedSH = BounceSH(Layout.trippedUp, Layout.trippedSide, Layout.trippedDown, Layout.trippedTint);
        highTrippedSH = BounceSH(Layout.highTrippedUp, Layout.highTrippedSide, Layout.highTrippedDown, Layout.trippedTint);
        unitTrippedSH = BounceSH(Layout.unitUp, Layout.unitSide, Layout.unitDown, Layout.unitTint);
        // Card 3: the red looks' tripped ambient (71 s.6.3) and the halos' two colours, linear (the material's _Color is typed haloColor,
        // the red peak is given linear).
        redTrippedSH = BounceSH(Layout.redTrippedUp, Layout.redTrippedSide, Layout.redTrippedDown, Layout.redTrippedTint);
        redHighTrippedSH = BounceSH(Layout.highTrippedUp, Layout.highTrippedSide, Layout.highTrippedDown, Layout.redTrippedTint);
        var hw = Layout.haloColor.linear;
        var hr = Layout.redHaloColor;
        haloWhite = new Vector4(hw.r, hw.g, hw.b, 1f);
        haloRed = new Vector4(hr.r, hr.g, hr.b, 1f);
        wrapLinear = Layout.wrapColor.linear;
        redLinear = Layout.redLightColor.linear;
        RedLook = DefaultRedLook;
        tripLook = RedLook;
        pulseFrom = Layout.pulseFirst;
        if (!WebGLTier)
        {
            var beamShader = Resources.Load<Shader>("Rendering/RunBeamCone");
            if (beamShader != null)
            {
                beamMaterial = new Material(beamShader) { name = "Run B / beam cone", renderQueue = 3000 };
                beamMaterial.SetColor("_Color", Layout.floodColor);
                beamMaterial.SetFloat("_Density", 0f);
                beamMaterial.SetFloat("_DiffuseCoefficient", 1f);
                beamMaterial.SetFloat("_Length", Layout.beamLength);
                beamMaterial.SetFloat("_SoftDepth", .35f);
                beamMaterial.SetFloat("_Gain", Layout.beamGain);
            }
            var haloShader = Resources.Load<Shader>("Rendering/RunSoffitHalo");
            if (haloShader != null)
            {
                haloMaterial = new Material(haloShader) { name = "Run B / soffit halo" };
                haloMaterial.SetColor("_Color", Layout.haloColor);
                haloMaterial.SetFloat("_Density", 1f);
                haloMaterial.SetFloat("_Aspect", 2.2f);
            }
        }
        var unitRenderers = new System.Collections.Generic.List<Renderer>();
        // Receding (card 2, never in today's game): the goal mount the end moves, and the gate's far end on the end's first line.
        if (Layout.recedeLine >= 0f)
        {
            goalMount = new GameObject("Run B / goal mount (rides the receding end)").transform;
            goalMount.SetParent(transform, false);
            goalLine = Layout.recedeLine;
            GoalBeyondHidden = true;
        }
        BuildUnits(unitRenderers);
        if (Host == RunRigHost.OwnLamps) BuildOwnLamps();
        // Step 9: the handheld tier trims the desktop build here, before anything collects the lights (the only call).
        Handheld = HandheldTier;
        if (Handheld) ApplyHandheldTier();
        // Card 3: each strip Light's shadows as built (the handheld tier's hard ones), for when it is white again after a red trip; the
        // front's last time (the farthest strip or pool head).
        var frontZ = frontOrigin;
        if (wraps != null)
            for (var k = 0; k < wraps.Length; k++)
            {
                if (wraps[k].light != null) wraps[k].armedShadows = wraps[k].light.shadows;
                frontZ = Mathf.Max(frontZ, wraps[k].z);
            }
        if (heads != null)
            for (var i = 0; i < heads.Length; i++)
                if (!heads[i].goal && !heads[i].carried) frontZ = Mathf.Max(frontZ, heads[i].z);
        frontEnd = FrontAt(frontZ);
        if (!WebGLTier) BuildProbes();
        BuildPost();
        CollectAmbient(unitRenderers, hostRenderers, dressRoot);
        if (Layout.isolate) Isolate();
        CollectCullLights();
        // After the cull list: the goal window light is never culled at 16 m (C42; F1's shape for the lite).
        if (!WebGLTier && Layout.goalWindowLight) BuildGoalLight();
        reducedMix = FrontRoomsSettings.ReduceFlashing ? 1f : 0f;
        State = RunRigState.Armed;
        Clock = -1f;
        Evaluate(-1f);
        ApplyAmbient(true);
    }

    static GameObject Kit(string asset, Transform parent, Vector3 position, Quaternion rotation, string label)
    {
        var go = FrontRoomsKitLibrary.Spawn(asset, parent, position, rotation, null, false, label, false);
        if (go == null)
        {
            go = new GameObject(label + " (missing " + asset + ")");
            go.transform.SetParent(parent, false);
            go.transform.localPosition = position;
            go.transform.localRotation = rotation;
        }
        return go;
    }

    static Vector3 Anchor(string asset, string anchor, Vector3 fallback)
    {
        var info = FrontRoomsKitLibrary.GetInfo(asset);
        return info != null && info.TryAnchor(anchor, out var p) ? p : fallback;
    }

    /// <summary>Every renderer of a kit instance and the index of the material whose name starts with <paramref name="slot"/>.</summary>
    static void SlotRenderers(GameObject root, string slot, out Renderer[] renderers, out int[] indices)
    {
        var all = root.GetComponentsInChildren<Renderer>(true);
        var count = 0;
        for (var i = 0; i < all.Length; i++) if (SlotIndex(all[i], slot) >= 0) count++;
        renderers = new Renderer[count];
        indices = new int[count];
        var k = 0;
        for (var i = 0; i < all.Length; i++)
        {
            var index = SlotIndex(all[i], slot);
            if (index < 0) continue;
            renderers[k] = all[i];
            indices[k] = index;
            k++;
        }
    }

    static int SlotIndex(Renderer renderer, string slot)
    {
        var materials = renderer.sharedMaterials;
        for (var i = 0; i < materials.Length; i++)
            if (materials[i] != null && materials[i].name.StartsWith(slot, StringComparison.Ordinal)) return i;
        return -1;
    }

    void BuildUnits(System.Collections.Generic.List<Renderer> unitRenderers)
    {
        var list = new System.Collections.Generic.List<Head>();
        var pilotList = new System.Collections.Generic.List<Emissive>();
        var cookie = WebGLTier ? null : Resources.Load<Texture2D>("Surfaces/Textures/Cookie_SealedBeam_S");
        var cookieCore = WebGLTier ? null : Resources.Load<Texture2D>("Surfaces/Textures/Cookie_SealedBeamCore_S");
        var mountL = Anchor("Kit_EmergencyTwinHead", "mount_l", new Vector3(.112f, .201f, .059f));
        var mountR = Anchor("Kit_EmergencyTwinHead", "mount_r", new Vector3(-.112f, .201f, .059f));
        var feed = Anchor("Kit_EmergencyTwinHead", "feed", new Vector3(0f, .1965f, .030f));
        var trunnion = Anchor("Kit_EmergencyTwinHead_Yoke", "trunnion", new Vector3(0f, .085f, 0f));
        var lensAnchor = Anchor("Kit_EmergencyTwinHead_Lamp", "lens", new Vector3(0f, 0f, .049f));
        const float cabinetHalfHeight = .0955f, cabinetHalfDepth = .064f;
        // Each unit's cabinet centre (world), where its transfer relay sits; the remote heads' relay is the entry unit's.
        var relays = new Vector3[Layout.units.Length];
        var source = Layout.RemoteSource();
        for (var u = 0; u < Layout.units.Length; u++)
        {
            var def = Layout.units[u];
            var unitRoot = new GameObject("Run B / twin-head unit " + u + (def.carried ? " carried" : def.side > 0 ? " R" : " L") + " z " + def.z.ToString("0.0")).transform;
            unitRoot.SetParent(def.carried && goalMount != null ? goalMount : transform, false);
            // The carried unit (receding, card 2) hangs on the head's mount plate, its front toward the goal door.
            var yaw = def.carried ? 0f : def.side > 0 ? -90f : 90f;
            unitRoot.localPosition = new Vector3(def.side * Layout.halfWidth, Layout.unitBoxCentreY - cabinetHalfHeight, def.z);
            unitRoot.localRotation = Quaternion.Euler(0f, yaw, 0f);
            relays[u] = unitRoot.TransformPoint(new Vector3(0f, cabinetHalfHeight, cabinetHalfDepth));
            // T-B (zone lamps, Red 2026-10-31): a remote unit's heads sit on the remote mount, built in the cabinet's frame (the
            // same mounts); no cabinet, no pilot and no feed of its own (the dress's remote circuit runs into its box). Without
            // the kit it keeps the cabinet.
            var plate = def.remote ? FrontRoomsLampKit.BuildHousing(FrontRoomsLampKit.Family.RemotePlate, unitRoot, Vector3.zero, Quaternion.identity) : null;
            if (plate != null)
            {
                plate.name = "remote mount";
                RemoteMountCount++;
            }
            else
            {
                var cabinet = Kit("Kit_EmergencyTwinHead", unitRoot, Vector3.zero, Quaternion.identity, "cabinet");
                SlotRenderers(cabinet, "Run_NeonPilot", out var pr, out var pi);
                for (var i = 0; i < pr.Length; i++) pilotList.Add(new Emissive { renderer = pr[i], index = pi[i] });
                // Conduit feed from the knockout up to the soffit (a 1 m EMT tile scaled to the run, 18 mm off the wall).
                var feedTop = Layout.height - (unitRoot.localPosition.y + feed.y);
                // The carried unit (receding) runs on its own battery: no conduit to the soffit from a moving unit.
                if (feedTop > .02f && !def.carried)
                    FrontRoomsKitLibrary.Spawn("Kit_ConduitEMT", unitRoot, new Vector3(feed.x, feed.y, feed.z - .0115f), Quaternion.identity, new Vector3(1f, feedTop, 1f), false, "feed EMT", false);
            }
            for (var m = 0; m < 2; m++)
            {
                var mount = m == 0 ? mountL : mountR;
                var yoke = Kit("Kit_EmergencyTwinHead_Yoke", unitRoot, mount, Quaternion.identity, "yoke " + m);
                var lamp = Kit("Kit_EmergencyTwinHead_Lamp", yoke.transform, trunnion, Quaternion.identity, "lamp head " + m);
                var pivot = transform.InverseTransformPoint(lamp.transform.position);
                var plus = pivot.z > def.z;
                var goal = def.carried ? m == 0 : plus && def.goalPlus;
                var target = AimTarget(def, pivot, plus, goal);
                var dir = transform.TransformDirection(target - pivot).normalized;
                var flat = Vector3.ProjectOnPlane(dir, transform.up);
                if (flat.sqrMagnitude > 1e-6f) yoke.transform.rotation = Quaternion.LookRotation(flat.normalized, transform.up);
                lamp.transform.rotation = Quaternion.LookRotation(dir, transform.up);
                var head = new Head { z = def.z, goal = goal, unit = u, plus = plus, remote = plate != null, carried = def.carried };
                SlotRenderers(lamp, "Run_SealedBeamLens", out head.lens, out head.lensIndex);
                head.world = lamp.transform.position;
                var makeLight = !WebGLTier || m == 0;
                if (makeLight)
                {
                    var lightGo = new GameObject(goal ? "head light (goal spot)" : "head light");
                    lightGo.transform.SetParent(lamp.transform, false);
                    lightGo.transform.localPosition = lensAnchor + new Vector3(0f, 0f, .017f);
                    var light = lightGo.AddComponent<Light>();
                    // 技术美术调研 row 16, option D (Red 2026-11-04 14:14, "按推荐"): URP's per-light data, soft-shadow filter Low
                    // set explicitly (as FrontRoomsMapWorld.ShippedShadowFilter), so the Editor shows what ships.
                    UnityEngine.Rendering.Universal.LightExtensions.GetUniversalAdditionalLightData(light).softShadowQuality = UnityEngine.Rendering.Universal.SoftShadowQuality.Low;
                    light.type = LightType.Spot;
                    light.color = Layout.floodColor;
                    light.shadows = LightShadows.Soft;
                    light.shadowStrength = Layout.floodShadowStrength;
                    light.shadowNearPlane = .05f;
                    light.renderMode = LightRenderMode.ForcePixel;
                    if (WebGLTier)
                    {
                        // One wide spot per unit, aimed between its two heads' targets, no cookie.
                        var other = AimTarget(def, pivot, !plus, !plus && def.goalPlus);
                        var mid = (target + other) * .5f;
                        lightGo.transform.rotation = Quaternion.LookRotation(transform.TransformDirection(mid - pivot).normalized, transform.up);
                        light.spotAngle = 80f;
                        light.innerSpotAngle = 60f;
                        light.range = Mathf.Max(Layout.floodRange, Layout.goalRange);
                        head.baseIntensity = Layout.floodIntensity;
                    }
                    else if (def.carried)
                    {
                        // Receding (card 2): both carried heads flood, from 1.6 m; the goal head at carriedGoalGain (the door again
                        // the brightest thing, 71 s.5.1), the other on the floor before the door.
                        light.spotAngle = Layout.floodOuter;
                        light.innerSpotAngle = Layout.floodInner;
                        light.range = Layout.floodRange;
                        light.cookie = cookie;
                        head.baseIntensity = Layout.floodIntensity * (goal ? Layout.carriedGoalGain : 1f);
                    }
                    else
                    {
                        light.spotAngle = goal ? Layout.goalOuter : Layout.floodOuter;
                        light.innerSpotAngle = goal ? Layout.goalInner : Layout.floodInner;
                        light.range = goal ? Layout.goalRange : Layout.floodRange;
                        light.cookie = goal ? cookieCore : cookie;
                        head.baseIntensity = Layout.floodIntensity * (goal ? Layout.goalHeadGain : 1f) * Mathf.Max(0f, 1f + (plus ? def.trimPlus : def.trimMinus));
                    }
                    light.intensity = 0f;
                    light.enabled = false;
                    head.light = light;
                    head.hasLight = true;
                }
                // The carried unit (receding) has no beam cones: it rides 1.6 m before the door, where the runner arrives under it.
                if (!WebGLTier && beamMaterial != null && !def.carried)
                {
                    var beamGo = new GameObject("beam cone");
                    beamGo.transform.SetParent(lamp.transform, false);
                    beamGo.transform.localPosition = lensAnchor + new Vector3(0f, 0f, .001f);
                    beamGo.AddComponent<MeshFilter>().sharedMesh = goal ? GoalCone() : FloodCone();
                    var beam = beamGo.AddComponent<MeshRenderer>();
                    beam.sharedMaterial = beamMaterial;
                    beam.shadowCastingMode = ShadowCastingMode.Off;
                    beam.receiveShadows = false;
                    beam.lightProbeUsage = LightProbeUsage.Off;
                    beam.reflectionProbeUsage = ReflectionProbeUsage.Off;
                    beam.enabled = false;
                    head.beam = beam;
                }
                maxHeadZ = Mathf.Max(maxHeadZ, def.z);
                list.Add(head);
            }
            foreach (var r in unitRoot.GetComponentsInChildren<Renderer>(true))
            {
                if (r is MeshRenderer && r.sharedMaterial == beamMaterial) continue;
                r.shadowCastingMode = ShadowCastingMode.Off;
                unitRenderers.Add(r);
            }
        }
        heads = list.ToArray();
        pilots = pilotList.ToArray();
        for (var i = 0; i < heads.Length; i++)
            heads[i].relayWorld = relays[heads[i].remote && source >= 0 ? source : heads[i].unit];
    }

    Vector3 AimTarget(RunUnitDef def, Vector3 pivot, bool plus, bool goal)
    {
        // Receding (card 2): the carried goal head on the leaf's centre, the other on the floor before the door.
        if (def.carried)
            return goal ? Layout.goalPoint : new Vector3(Layout.goalPoint.x, 0f, Layout.goalPoint.z - Layout.carriedFloorAhead);
        if (goal)
        {
            if (!def.autoAim && def.aimPlus != Vector3.zero) return def.aimPlus;
            var run = new Vector2(Layout.goalPoint.x - pivot.x, Layout.goalPoint.z - pivot.z).magnitude;
            return new Vector3(Layout.goalPoint.x, pivot.y - Mathf.Tan(Layout.goalPitch * Mathf.Deg2Rad) * run, Layout.goalPoint.z);
        }
        if (!def.autoAim) return plus ? def.aimPlus : def.aimMinus;
        // r8: pitch 30 deg, aimed at the floor across the axis.
        var dh = pivot.y / Mathf.Tan(Layout.floodPitch * Mathf.Deg2Rad);
        var tx = -def.side * Layout.aimCross;
        var along = Mathf.Sqrt(Mathf.Max(.01f, dh * dh - (tx - pivot.x) * (tx - pivot.x)));
        return new Vector3(tx, 0f, pivot.z + (plus ? along : -along));
    }

    static Mesh FloodCone() => floodCone != null ? floodCone : (floodCone = ConeMesh(2.5f, .045f, Mathf.Tan(14f * Mathf.Deg2Rad), 32));
    static Mesh GoalCone() => goalCone != null ? goalCone : (goalCone = ConeMesh(2.5f, .045f, Mathf.Tan(14f * Mathf.Deg2Rad), 32));

    static Mesh ConeMesh(float length, float r0, float slope, int seg)
    {
        const int rings = 6;
        var verts = new Vector3[(rings + 1) * (seg + 1)];
        var normals = new Vector3[verts.Length];
        var uvs = new Vector2[verts.Length];
        var tris = new int[rings * seg * 6];
        var k = 0;
        for (var j = 0; j <= rings; j++)
        {
            var s = j / (float)rings;
            var zc = s * length;
            var r = r0 + slope * zc;
            for (var i = 0; i <= seg; i++)
            {
                var a = i / (float)seg * Mathf.PI * 2f;
                var d = new Vector3(Mathf.Cos(a), Mathf.Sin(a), 0f);
                verts[k] = d * r + Vector3.forward * zc;
                normals[k] = (d - Vector3.forward * slope).normalized;
                uvs[k] = new Vector2(i / (float)seg, s);
                k++;
            }
        }
        var t = 0;
        for (var j = 0; j < rings; j++)
            for (var i = 0; i < seg; i++)
            {
                var a = j * (seg + 1) + i;
                var b = a + seg + 1;
                tris[t++] = a; tris[t++] = b; tris[t++] = a + 1;
                tris[t++] = a + 1; tris[t++] = b; tris[t++] = b + 1;
            }
        var mesh = new Mesh { name = "Run B beam cone" };
        mesh.vertices = verts;
        mesh.normals = normals;
        mesh.uv = uvs;
        mesh.triangles = tris;
        mesh.RecalculateBounds();
        return mesh;
    }

    static Mesh HaloQuad()
    {
        if (haloQuad != null) return haloQuad;
        // 2.6 m along the fixture (local Z) x 1.2 m across (local X), facing down; uv.x along the fixture.
        haloQuad = new Mesh { name = "Run B soffit halo" };
        haloQuad.vertices = new[] { new Vector3(-.6f, 0f, -1.3f), new Vector3(.6f, 0f, -1.3f), new Vector3(.6f, 0f, 1.3f), new Vector3(-.6f, 0f, 1.3f) };
        haloQuad.normals = new[] { Vector3.down, Vector3.down, Vector3.down, Vector3.down };
        haloQuad.uv = new[] { new Vector2(0f, 0f), new Vector2(0f, 1f), new Vector2(1f, 1f), new Vector2(1f, 0f) };
        haloQuad.triangles = new[] { 0, 1, 2, 0, 2, 3 };
        haloQuad.RecalculateBounds();
        return haloQuad;
    }

    /// <summary>A soffit halo quad under <paramref name="parent"/> (the wrap's frame, long axis along local Z). Desktop only.</summary>
    public static Renderer BuildHalo(Transform parent, Vector3 localPosition, Material material)
    {
        if (WebGLTier || material == null) return null;
        var go = new GameObject("run b soffit halo");
        go.transform.SetParent(parent, false);
        go.transform.localPosition = localPosition;
        go.AddComponent<MeshFilter>().sharedMesh = HaloQuad();
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = ShadowCastingMode.Off;
        r.receiveShadows = false;
        r.lightProbeUsage = LightProbeUsage.Off;
        r.reflectionProbeUsage = ReflectionProbeUsage.Off;
        return r;
    }

    /// <summary>A soffit-halo material for host lamps (the stream's wraps), or null in the WebGL tier.</summary>
    public static Material CreateHaloMaterial(Color peak)
    {
        if (WebGLTier) return null;
        var shader = Resources.Load<Shader>("Rendering/RunSoffitHalo");
        if (shader == null) return null;
        var m = new Material(shader) { name = "Run B / soffit halo (host)" };
        m.SetColor("_Color", peak);
        m.SetFloat("_Density", 1f);
        m.SetFloat("_Aspect", 2.2f);
        return m;
    }

    /// <summary>C42: the goal window light, past the goal wall's far face, aimed away from the door and down at the floor and
    /// wall the F5 lite looks onto. Unshadowed (one Light), outside the cull list and the trip.</summary>
    void BuildGoalLight()
    {
        var n = Layout.goalNormal.sqrMagnitude > 0f ? Layout.goalNormal.normalized : Vector3.back;
        var away = -n;
        var p = new Vector3(Layout.goalPoint.x, Layout.goalLightHeight, Layout.goalPoint.z) + away * (Layout.WallHalf + Layout.goalLightBehind);
        var go = new GameObject("run b goal window light (C42)");
        // Receding (card 2): in its box on the receding end, so it rides it.
        go.transform.SetParent(goalMount != null ? goalMount : transform, false);
        go.transform.localPosition = p;
        var aim = Quaternion.AngleAxis(Layout.goalLightPitch, Vector3.Cross(Vector3.up, away).normalized) * away;
        go.transform.localRotation = Quaternion.LookRotation(aim, Vector3.up);
        var l = go.AddComponent<Light>();
        UnityEngine.Rendering.Universal.LightExtensions.GetUniversalAdditionalLightData(l).softShadowQuality = UnityEngine.Rendering.Universal.SoftShadowQuality.Low;   // row 16 option D
        l.type = LightType.Spot;
        l.spotAngle = Layout.goalLightOuter;
        l.innerSpotAngle = Layout.goalLightInner;
        l.range = Layout.goalLightRange;
        l.color = Layout.goalLightColor;
        l.intensity = Layout.goalLightIntensity;
        l.shadows = LightShadows.None;
        l.renderMode = LightRenderMode.ForcePixel;
        goalLight = l;
        UpdateGoalLight();
    }

    /// <summary>C42: the goal window light's weight: off past the goal wall (the viewer is in the far room) and beyond
    /// goalLightMaxDistance; else 1 - the far room's lamp (FarRoomLamp, or the estimate), or a fade near the door when the far
    /// room has no lamp. Viewer null (edit mode, tests): full.</summary>
    void UpdateGoalLight()
    {
        if (goalLight == null) return;
        var w = 1f;
        if (viewer != null)
        {
            var n = Layout.goalNormal.sqrMagnitude > 0f ? Layout.goalNormal.normalized : Vector3.back;
            var local = transform.InverseTransformPoint(viewer.position);
            var toViewer = local - GoalPointNow;
            var flat = new Vector2(toViewer.x, toViewer.z).magnitude;
            if (Vector3.Dot(toViewer, n) < Layout.WallHalf || flat > Layout.goalLightMaxDistance) w = 0f;
            else
            {
                var far = GoalBeyondHidden ? 0f : FarRoomLamp != null ? FarRoomLamp() : EstimateFarLamp(local);
                if (far >= 0f) w = 1f - Mathf.Clamp01(far);
                else w = Mathf.Clamp01((flat - Layout.goalLightNearEnd) / Mathf.Max(.01f, Layout.goalLightNearStart - Layout.goalLightNearEnd));
            }
        }
        GoalLightWeight = w;
        var on = w > .001f;
        goalLight.intensity = Layout.goalLightIntensity * w;
        if (goalLight.enabled != on) goalLight.enabled = on;
    }

    /// <summary>The goal point now: the layout's, carried along by the receding end (GoalMount) in a receding room.</summary>
    Vector3 GoalPointNow => goalMount == null ? Layout.goalPoint : Layout.goalPoint + goalMount.localPosition;

    /// <summary>The far room's lamp as the map's tick would light it, from the viewer's rig-space position: a lamp at
    /// farLampDistance past the goal wall's centre line, on within farLampRadius, faded over its last farLampFade (XZ).</summary>
    float EstimateFarLamp(Vector3 viewerLocal)
    {
        var n = Layout.goalNormal.sqrMagnitude > 0f ? Layout.goalNormal.normalized : Vector3.back;
        var lamp = GoalPointNow - n * Layout.farLampDistance;
        var d = new Vector2(viewerLocal.x - lamp.x, viewerLocal.z - lamp.z).magnitude;
        return Mathf.Clamp01((Layout.farLampRadius - d) / Mathf.Max(.01f, Layout.farLampFade));
    }

    // ---------------------------------------------------------------- post (F7 / C39, stage C)
    /// <summary>The Run_B grade: the main box (between the walls' centre lines, a 0.3 m blend: nothing reaches a neighbour)
    /// and one mouth volume at each opening (the hand-over: a 1 m fade on the far side of the arch and of the goal door).</summary>
    void BuildPost()
    {
        var post = FrontRoomsPostStack.EnsureZoneVolume(transform, "Run_B", new Bounds(Layout.postCentre, Layout.postSize), Layout.postBlend);
        if (post != null) post.priority = 2f;
        var wh = Layout.WallHalf;
        var d = Layout.postMouthDepth;
        var y = Layout.height * .5f;
        Mouth("Run B / post mouth arch", new Vector3(0f, y, -wh + d * .5f), new Vector3(Layout.archHalf * 2f, Layout.height, d));
        Mouth("Run B / post mouth goal", new Vector3(Layout.goalPoint.x, y, Layout.length + wh - d * .5f), new Vector3(Layout.goalHalf * 2f, Layout.height, d));
    }

    void Mouth(string label, Vector3 centre, Vector3 size)
    {
        var holder = new GameObject(label).transform;
        holder.SetParent(transform, false);
        var v = FrontRoomsPostStack.EnsureZoneVolume(holder, "Run_B", new Bounds(centre, size), Layout.postMouthBlend);
        if (v != null) v.priority = 2f;
    }

    // ---------------------------------------------------------------- the light gate (step 10 + C39, stage C)
    /// <summary>Every renderer the rig lights (its own and the dress's; never a host's) takes the gated twin of its
    /// materials (FrontRoomsRunGate); ApplyAmbient writes the room's box into every block.</summary>
    void Isolate()
    {
        var n = 0;
        for (var i = 0; i < ambient.Length; i++)
            if (!ambient[i].host && FrontRoomsRunGate.Apply(ambient[i].renderer)) n++;
        GatedRenderers = n;
        gateOn = true;
        GateVectors();
    }

    /// <summary>The room's box for the shader's gate (FrontRoomsSurface.shader, FROwnLight): the rig's frame in world XZ,
    /// the walls' centre lines, the arch and the goal opening (its lite while the leaf is shut).</summary>
    void GateVectors()
    {
        var r = transform.right;
        var f = transform.forward;
        var o = transform.position;
        gateA = new Vector4(r.x, r.z, f.x, f.z);
        gateB = new Vector4(o.x, o.y, o.z, 1f);
        gateC = new Vector4(Layout.halfWidth + Layout.WallHalf, goalLine >= 0f ? goalLine : Layout.length, Layout.height, 0f);
        gateD = new Vector4(0f, Layout.archHalf, Layout.archTop, 0f);
        gateE = GoalOpen
            ? new Vector4(Layout.goalPoint.x, Layout.goalHalf, -1f, Layout.goalTop)
            : new Vector4(Layout.goalLiteX, Layout.goalLiteHalf, Layout.goalLiteBottom, Layout.goalLiteTop);
        // Card 4: a shut Run door entrance is no portal (its 15 in lite lets in nothing that reads against the strips); open, the
        // whole door (gateD above). An arch is always open.
        if (Layout.entranceDoor && !EntranceOpen) gateD = Vector4.zero;
    }

    /// <summary>
    /// Receding (card 2): the room's far end for the light gate, the line the end is bound for this step (FrontRoomsRunRecede calls it at
    /// each step's tell and at the glide): the end itself, its arm and its lamp stay inside the room's box while it travels, C42 in its
    /// box behind the end lights the uncovered length through the lite, and every block is rewritten once a step, not every frame.
    /// </summary>
    public void SetGoalLine(float z)
    {
        if (goalLine >= 0f && Mathf.Approximately(z, goalLine)) return;
        goalLine = z;
        if (!gateOn) return;
        GateVectors();
        ApplyAmbient(true);
    }

    /// <summary>Receding (card 2): switch on every hidden strip short of <paramref name="z"/> (the end is about to uncover its cell): its
    /// fixture shows, dark, until StrikeRevealed at the seat lets it rise once into the room's state. Returns how many.</summary>
    public int RevealTo(float z)
    {
        if (wraps == null) return 0;
        var n = 0;
        for (var k = 0; k < wraps.Length; k++)
        {
            var w = wraps[k];
            if (!w.hidden || w.z >= z) continue;
            w.hidden = false;
            w.strike = -1f;
            if (w.root != null) w.root.SetActive(true);
            n++;
        }
        if (n == 0) return 0;
        switch (State)
        {
            case RunRigState.Resetting: EvaluateReset(Clock); break;
            case RunRigState.Armed: Evaluate(-1f); break;
            default: Evaluate(Clock); break;
        }
        ApplyAmbient(true);
        return n;
    }

    /// <summary>Receding (card 2, 71 s.5.7): the strips uncovered for this seat strike once now, in the room's state as it is (in the
    /// tripped state their red tube rises on the battery circuit; armed their white tubes): a one-way rise, never a flash.</summary>
    public void StrikeRevealed()
    {
        if (wraps == null) return;
        for (var k = 0; k < wraps.Length; k++)
            if (!wraps[k].hidden && wraps[k].strike < 0f)
            {
                wraps[k].strike = 0f;
                striking = true;
            }
    }

    /// <summary>A wrap's strike as a level (smoothstep of its rise; 0 while it waits for its seat).</summary>
    static float StrikeLevel(Wrap w) => w.strike >= 1f ? 1f : w.strike <= 0f ? 0f : w.strike * w.strike * (3f - 2f * w.strike);

    /// <summary>The goal leaf is open or broken (the whole door lets the far room's lamps in) or shut (its lite only). The
    /// binder calls it when the map's door changes; every block is rewritten once.</summary>
    public void SetGoalOpen(bool open)
    {
        if (open == GoalOpen) return;
        GoalOpen = open;
        if (!gateOn) return;
        GateVectors();
        ApplyAmbient(true);
    }

    /// <summary>Card 4: a Run door entrance's leaf is off the latch or broken (the whole door lets the host's lamps in) or shut (none).
    /// The binder calls it with the map's entrance door; every block is rewritten once per change. No effect on an arch entrance.</summary>
    public void SetEntranceOpen(bool open)
    {
        if (open == EntranceOpen) return;
        EntranceOpen = open;
        if (!gateOn || !Layout.entranceDoor) return;
        GateVectors();
        ApplyAmbient(true);
    }

    // ---------------------------------------------------------------- handheld tier (step 9, stage C)
    /// <summary>
    /// Phones and tablets, applied once after the desktop build (Build's one guarded call; never on desktop or WebGL).
    /// Heads: one Light per pool. A pool between two units is lit by unit u's +Z head and unit u + 1's -Z head; the +Z head
    /// keeps its Light at handheldPoolGain, the -Z head's Light goes (its lens still lights with the state). The threshold
    /// head (unit 0, -Z) and the goal head stay as built. No beam cones. Wraps: every handheldWrapStride-th one and the
    /// stutter tube keep their Light, scaled by wraps / kept; every lens and halo stays. Every kept shadow is hard. 8 + 9
    /// lights become 5 + 5; the pools, the goal (call 4, C42) and the shadows that stop the wall leaks (F7) stay.
    /// </summary>
    void ApplyHandheldTier()
    {
        if (heads != null)
            for (var i = 0; i < heads.Length; i++)
            {
                var h = heads[i];
                if (h.beam != null) { DestroyImmediate(h.beam.gameObject); h.beam = null; }
                if (!h.hasLight || h.light == null) continue;
                if (h.goal || h.plus || h.unit == 0)
                {
                    if (h.plus && !h.goal && !h.carried) h.baseIntensity *= Layout.handheldPoolGain;
                    if (h.light.shadows != LightShadows.None) h.light.shadows = LightShadows.Hard;
                }
                else
                {
                    DestroyImmediate(h.light.gameObject);
                    h.light = null;
                    h.hasLight = false;
                }
            }
        if (wraps != null && wraps.Length > 0)
        {
            var stride = Mathf.Max(1, Layout.handheldWrapStride);
            var kept = 0;
            for (var k = 0; k < wraps.Length; k++)
            {
                var w = wraps[k];
                if (w.light == null) continue;
                if (k % stride == 0 || k == Layout.stutterLamp)
                {
                    kept++;
                    if (w.light.shadows != LightShadows.None) w.light.shadows = LightShadows.Hard;
                }
                else
                {
                    DestroyImmediate(w.light.gameObject);
                    w.light = null;
                }
            }
            wrapScale = wraps.Length / (float)Mathf.Max(1, kept);
        }
    }

    void BuildOwnLamps()
    {
        wraps = new Wrap[Layout.ownLamps.Length];
        // R-B's phone tier (the troffer's rule: one mesh, no housing) on phones, tablets and WebGL, as the R-B sheet showed it.
        var phoneLamps = WebGLTier || HandheldTier || FrontRoomsLampKit.PhoneTier;
        var strips = Layout.bareStrips && FrontRoomsLampKit.Available(FrontRoomsLampKit.Family.Strip);
        // Card 3: the front leaves the entrance's strip (the nearest the entrance) at the trip.
        frontOrigin = float.MaxValue;
        for (var k = 0; k < Layout.ownLamps.Length; k++) frontOrigin = Mathf.Min(frontOrigin, Layout.ownLamps[k].z);
        if (wraps.Length == 0) frontOrigin = 0f;
        for (var k = 0; k < wraps.Length; k++)
        {
            var p = Layout.ownLamps[k];
            var frame = new GameObject((strips ? "run b strip " : "run b wraparound ") + k).transform;
            frame.SetParent(transform, false);
            frame.localPosition = p;
            var w = new Wrap { z = p.z, level = k == Layout.stutterLamp ? Layout.stutterLevel : 1f };
            // R-B: the strip's channel top on the soffit, its long axis along the corridor (Z); its lens is the white tubes, and its
            // red tube (card zone_lamps 1) the kit's second renderer.
            MeshRenderer strip = null, redTube = null;
            if (strips) strip = FrontRoomsLampKit.Build(FrontRoomsLampKit.Family.Strip, frame, Vector3.zero, Quaternion.identity, "run b strip tubes", phoneLamps, out redTube);
            if (strip != null)
            {
                w.lens = new Renderer[] { strip };
                w.lensIndex = new[] { 0 };
                w.lensColor = Layout.stripLensEmission;
                w.bare = true;
                if (redTube != null)
                {
                    w.red = new Renderer[] { redTube };
                    w.redIndex = new[] { 0 };
                    RedTubeCount++;
                }
            }
            else
            {
                // The kit's long axis is X; turn it to run along the corridor (Z).
                var kit = Kit("Kit_WrapFixture_4ft", frame, Vector3.zero, Quaternion.Euler(0f, 90f, 0f), "wrap fixture");
                foreach (var r in kit.GetComponentsInChildren<Renderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
                SlotRenderers(kit, "Run_WrapLens", out w.lens, out w.lensIndex);
                w.lensColor = Layout.wrapLensEmission;
            }
            var lightGo = new GameObject("run b wrap light " + k);
            lightGo.transform.SetParent(frame, false);
            lightGo.transform.localPosition = new Vector3(0f, -.092f, 0f);
            lightGo.transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
            var l = lightGo.AddComponent<Light>();
            UnityEngine.Rendering.Universal.LightExtensions.GetUniversalAdditionalLightData(l).softShadowQuality = UnityEngine.Rendering.Universal.SoftShadowQuality.Low;   // row 16 option D
            l.type = LightType.Spot;
            l.spotAngle = Layout.wrapOuter;
            l.innerSpotAngle = Layout.wrapInner;
            l.color = Layout.wrapColor;
            l.range = Layout.wrapRange;
            var shadowed = Array.IndexOf(Layout.ownLampShadows, k) >= 0;
            l.shadows = shadowed && (!WebGLTier || k == Layout.ownLampShadows[0]) ? LightShadows.Soft : LightShadows.None;
            l.shadowStrength = .92f;
            l.shadowNearPlane = .1f;
            w.light = l;
            // Card 3: URP's per-light data (its shadow slice drops a tier under red, in Play), and the front's time at this strip.
            w.urp = l.GetComponent<UniversalAdditionalLightData>();
            if (w.urp == null) w.urp = lightGo.AddComponent<UniversalAdditionalLightData>();
            w.armedTier = w.urp.additionalLightsShadowResolutionTier;
            w.front = Mathf.Max(0f, p.z - frontOrigin) / Mathf.Max(.1f, Layout.frontSpeed);
            // Card 3: the Relay's body reads the lamps the kits registered and their Light beside the lens, named "Light" on the map; this
            // Light keeps the name the sound line reads ("run b wrap light k"), so it is handed to the registry: the body's contact under
            // a strip takes its Light (white armed, red under the alarm's A and B; none while it is dark).
            if (strip != null) FrontRoomsTrofferKit.SetLampLight(strip, l);
            // 10 mm under the soffit (card 3, 11-04): the map skin's soffit (FrontRoomsRunDress.Skin, 2 mm asked) is a 10 mm slab
            // (FrontRoomsFilmMesh.GetPlanarBox's minimum), its face 6 mm under the soffit, and at 3 mm the halo hid behind it on every map
            // room, white armed and red tripped; under the look-dev shell's deck (2.9) it showed. Measured on the capture (60_production_66 C3).
            w.halo = BuildHalo(frame, new Vector3(0f, -.010f, 0f), haloMaterial);
            w.root = frame.gameObject;
            // Receding (card 2): a strip beyond the end's first line waits, dark and inactive, until the end uncovers its cell.
            if (Layout.recedeLine >= 0f && p.z > Layout.recedeLine)
            {
                w.hidden = true;
                frame.gameObject.SetActive(false);
            }
            wraps[k] = w;
        }
        // CR-4: every wrap dips within +-warnJitter of the others (the map's per-lamp cell hash), from its index.
        wrapJitter = new float[wraps.Length];
        for (var k = 0; k < wraps.Length; k++)
        {
            var h = (uint)(k + 1) * 2654435761u;
            h ^= h >> 15;
            wrapJitter[k] = ((h & 0xffff) / 65535f * 2f - 1f) * Layout.warnJitter;
        }
    }

    /// <summary>Per-state box probes. Dropped 2026-10-31 without a measurement (Red: no testing until everything
    /// lands; T8 never showed a visible gain): the RunB_* cubes, the Surface.shader / RenderSetup pragmas and the URP
    /// flags are not shipped, so Resources.Load finds no cube and the rig builds no probe (ProbeCount 0). The code is
    /// kept for the combined test (run_b_production/60_production_66.md).</summary>
    void BuildProbes()
    {
        if (Layout.probes == null || Layout.probes.Length == 0) return;
        var na = 0; var nt = 0;
        var armed = new ReflectionProbe[Layout.probes.Length];
        var tripped = new ReflectionProbe[Layout.probes.Length];
        // Probes by segment (71 s.5.8): each box loads the cube its segment reuses (today's layouts: its own, box i cube i).
        var bake = string.IsNullOrEmpty(Layout.probeBake) ? Layout.name : Layout.probeBake;
        for (var i = 0; i < Layout.probes.Length; i++)
        {
            var cube = Layout.probeCubes != null && i < Layout.probeCubes.Length ? Layout.probeCubes[i] : i;
            var a = Resources.Load<Texture>("Rendering/Reflections/RunB_" + bake + "_armed_" + cube);
            var t = Resources.Load<Texture>("Rendering/Reflections/RunB_" + bake + "_tripped_" + cube);
            if (a != null) armed[na++] = Probe("run b probe armed " + i, Layout.probes[i], a);
            if (t != null) tripped[nt++] = Probe("run b probe tripped " + i, Layout.probes[i], t);
        }
        Array.Resize(ref armed, na);
        Array.Resize(ref tripped, nt);
        armedProbes = armed;
        trippedProbes = tripped;
    }

    ReflectionProbe Probe(string label, RunProbeBox box, Texture cube)
    {
        var go = new GameObject(label);
        go.transform.SetParent(transform, false);
        go.transform.localPosition = box.centre;
        var p = go.AddComponent<ReflectionProbe>();
        p.mode = ReflectionProbeMode.Custom;
        p.customBakedTexture = cube;
        // The box overhangs the shell by 0.16 m (VL195): a box on the shell weighs 0 on its own faces.
        p.size = box.size;
        p.center = Vector3.zero;
        p.boxProjection = true;
        p.blendDistance = Layout.probeBlend;
        p.importance = Layout.probeImportance;
        p.intensity = 1f;
        p.enabled = false;
        return p;
    }

    void CollectAmbient(System.Collections.Generic.List<Renderer> unitRenderers, Renderer[] hostRenderers, Transform dressRoot)
    {
        var list = new System.Collections.Generic.List<AmbientEntry>();
        var seen = new System.Collections.Generic.HashSet<Renderer>();
        void Add(Renderer r, byte kind, bool host)
        {
            if (r == null || !seen.Add(r)) return;
            var m = r.sharedMaterial;
            if (m != null && (m == beamMaterial || m == haloMaterial)) return;
            list.Add(new AmbientEntry { renderer = r, materials = r.sharedMaterials.Length, kind = kind, host = host, original = r.lightProbeUsage });
        }
        foreach (var r in unitRenderers) Add(r, 2, false);
        var high = Layout.highBand;
        foreach (var r in GetComponentsInChildren<Renderer>(true)) Add(r, Bottom(r) > high ? (byte)1 : (byte)0, false);
        if (dressRoot != null)
            foreach (var r in dressRoot.GetComponentsInChildren<Renderer>(true)) Add(r, Bottom(r) > high ? (byte)1 : (byte)0, false);
        if (hostRenderers != null)
            foreach (var r in hostRenderers) Add(r, Bottom(r) > high ? (byte)1 : (byte)0, true);
        ambient = list.ToArray();
        for (var i = 0; i < ambient.Length; i++)
            if (!ambient[i].host) ambient[i].renderer.lightProbeUsage = LightProbeUsage.CustomProvided;
        hostAcquired = false;
    }

    float Bottom(Renderer r) => transform.InverseTransformPoint(r.bounds.min).y;

    void CollectCullLights()
    {
        var all = GetComponentsInChildren<Light>(true);
        cullLights = all;
    }

    // ---------------------------------------------------------------- host coupling
    /// <summary>The host's shell takes the rig's ambient (the stream calls it while its room shows Run B).</summary>
    public void AcquireHost()
    {
        if (hostAcquired || ambient == null) return;
        hostAcquired = true;
        for (var i = 0; i < ambient.Length; i++)
            if (ambient[i].host && ambient[i].renderer != null) ambient[i].renderer.lightProbeUsage = LightProbeUsage.CustomProvided;
        ApplyAmbient(true);
    }

    /// <summary>Give the host's shell back: its light-probe usage restored, its property blocks cleared.</summary>
    public void ReleaseHost()
    {
        if (!hostAcquired || ambient == null) return;
        hostAcquired = false;
        for (var i = 0; i < ambient.Length; i++)
        {
            if (!ambient[i].host || ambient[i].renderer == null) continue;
            var r = ambient[i].renderer;
            r.lightProbeUsage = ambient[i].original;
            var n = ambient[i].materials;
            for (var k = 0; k < n; k++) r.SetPropertyBlock(null, k);
            r.SetPropertyBlock(null);
        }
    }

    /// <summary>The camera (or player) the rig culls its lights against.</summary>
    public void SetViewer(Transform t) => viewer = t;

    // ---------------------------------------------------------------- states
    public void Arm()
    {
        if (State == RunRigState.Armed) return;
        ResetImmediate();
    }

    /// <summary>Trip the room (once per instance: ignored unless Armed).</summary>
    public void Trip()
    {
        if (State != RunRigState.Armed) return;
        reducedMix = FrontRoomsSettings.ReduceFlashing ? 1f : 0f;
        Clock = 0f;
        burstClock = -1f;
        for (var i = 0; i < heads.Length; i++) heads[i].relayFired = false;
        BeginRedTrip(false);
        SetState(RunRigState.Tripping);
        MainsDropped?.Invoke(transform.TransformPoint(Layout.postCentre));
        Evaluate(0f);
        ApplyAmbient(true);
    }

    /// <summary>The animated reset (map only, RoomReset): heads out, wraps re-strike in a sweep from the entrance.
    /// (Not named Reset: that is a MonoBehaviour editor message.)</summary>
    public void StartReset()
    {
        if (State == RunRigState.Armed || State == RunRigState.Resetting) return;
        reducedMix = FrontRoomsSettings.ReduceFlashing ? 1f : 0f;
        Clock = 0f;
        // Card 3 (71 s.6.6): the reset as built; the red goes out with the heads in one step (Reduce Flashing: it fades with them).
        if (!Reduced) WhiteAgain();
        SetState(RunRigState.Resetting);
        ResetStarted?.Invoke(transform.TransformPoint(Layout.postCentre));
        EvaluateReset(0f);
        ApplyAmbient(true);
    }

    /// <summary>Back to Armed at once (the stream calls it while the slot is sealed, out of view).</summary>
    public void ResetImmediate()
    {
        var was = State;
        State = RunRigState.Armed;
        Clock = -1f;
        warn = 1f;
        burstClock = -1f;
        WhiteAgain();
        Evaluate(-1f);
        ApplyAmbient(true);
        if (was != RunRigState.Armed) StateChanged?.Invoke(State, transform.TransformPoint(Layout.postCentre));
    }

    /// <summary>Straight to Tripped with no events and no transition (a room rebuilt while its alarm stands: RunRoomBuilt
    /// after a drop, the map's RunRoomState.Tripped). Ignored unless Armed.</summary>
    public void TripImmediate()
    {
        if (State != RunRigState.Armed) return;
        reducedMix = FrontRoomsSettings.ReduceFlashing ? 1f : 0f;
        burstClock = -1f;
        for (var i = 0; i < heads.Length; i++) heads[i].relayFired = true;
        // Card 3: tripped quietly, in its look's steady state: no strike event, no pulse (a rebuild 48 m away or more; the train's 30 s
        // are not replayed).
        BeginRedTrip(true);
        State = RunRigState.Tripped;
        Clock = TripEnd;
        Evaluate(Clock);
        ApplyAmbient(true);
    }

    /// <summary>Stage-1 warning on the rig's own lamps (CR-4): a multiplier on the armed wraps. Host lamps ignore it.</summary>
    public void ApplyWarn(float multiplier)
    {
        warn = Mathf.Clamp01(multiplier);
        if (State == RunRigState.Armed && Host == RunRigHost.OwnLamps) EvaluateWraps(-1f, 1f);
    }

    /// <summary>
    /// CR-4 (the map's RunRoomWarned): one warning burst on the armed wraps, the map's envelope (FrontRoomsWarnLamps M3):
    /// stage 1 two or three dips, stage 2 two, warnDipSpacing apart; the first to 0.55-0.62 of the level, the later ones to
    /// 0.65-0.75; attack 0.05 s, hold 0.04-0.08 s, release 0.30 s with an exponential tail; each wrap within +-40 ms.
    /// REDUCE FLASHING: one sag to 0.7 over 0.6 s and back. Deterministic (a hash of the burst count), allocation-free,
    /// ignored unless Armed with own lamps, and never on top of a burst still playing.
    /// </summary>
    public void Warn(int stage)
    {
        if (stage <= 0 || State != RunRigState.Armed || Host != RunRigHost.OwnLamps || wraps == null || burstClock >= 0f) return;
        burstCount++;
        burstReduced = FrontRoomsSettings.ReduceFlashing;
        burstDips = burstReduced ? 1 : stage == 1 ? (Hash(burstCount, 1) % 2 == 0 ? 2 : 3) : 2;
        for (var d = 0; d < burstDips; d++)
        {
            var u = (Hash(burstCount, 10 + d) & 0xffff) / 65535f;
            var v = (Hash(burstCount, 20 + d) & 0xffff) / 65535f;
            dipDepth[d] = d == 0 ? Mathf.Lerp(Layout.warnFirstDepthMin, Layout.warnFirstDepthMax, u) : Mathf.Lerp(Layout.warnLaterDepthMin, Layout.warnLaterDepthMax, u);
            dipHold[d] = Mathf.Lerp(Layout.warnHoldMin, Layout.warnHoldMax, v);
        }
        burstEnd = burstReduced ? Layout.warnReducedSeconds * 2f + Layout.warnJitter
            : (burstDips - 1) * Layout.warnDipSpacing + Layout.warnAttack + Layout.warnHoldMax + Layout.warnRelease + Layout.warnJitter * 2f + .05f;
        burstClock = 0f;
    }

    /// <summary>True while a CR-4 burst plays.</summary>
    public bool Bursting => burstClock >= 0f;

    static uint Hash(int a, int b)
    {
        var h = (uint)a * 2654435761u ^ (uint)b * 2246822519u;
        h ^= h >> 13; h *= 3266489917u; h ^= h >> 16;
        return h;
    }

    /// <summary>The burst's multiplier at burst time t for one wrap (1 outside a burst).</summary>
    float BurstLevel(float t)
    {
        if (burstClock < 0f || t < 0f) return 1f;
        if (burstReduced)
        {
            var half = Layout.warnReducedSeconds;
            var u = t < half ? t / half : Mathf.Clamp01(2f - t / half);
            return Mathf.Lerp(1f, Layout.warnReducedDepth, u);
        }
        var level = 1f;
        for (var d = 0; d < burstDips; d++)
        {
            var s = t - d * Layout.warnDipSpacing;
            if (s < 0f) continue;
            float g;
            if (s < Layout.warnAttack) g = s / Layout.warnAttack;
            else if (s < Layout.warnAttack + dipHold[d]) g = 1f;
            else
            {
                var r = s - Layout.warnAttack - dipHold[d];
                if (r >= Layout.warnRelease) continue;
                var tail = Mathf.Max(.01f, Layout.warnTail);
                g = 1f - (1f - Mathf.Exp(-r / tail)) / (1f - Mathf.Exp(-Layout.warnRelease / tail));
            }
            level = Mathf.Min(level, Mathf.Lerp(1f, dipDepth[d], Mathf.Clamp01(g)));
        }
        return level;
    }

    void SetState(RunRigState s)
    {
        if (State == s) return;
        State = s;
        StateChanged?.Invoke(s, transform.TransformPoint(Layout.postCentre));
    }

    /// <summary>Advance the rig. No allocation.</summary>
    public void Tick(float dt)
    {
        dt = Mathf.Clamp(dt, 0f, .1f);
        MainsDirty = false;
        switch (State)
        {
            case RunRigState.Tripping:
            {
                Clock += dt;
                FireRelays(Clock);
                if (RedNow) FireRedEvents(Clock);
                Evaluate(Clock);
                ApplyAmbient(false);
                if (Clock >= TripEnd) SetState(RunRigState.Tripped);
                break;
            }
            case RunRigState.Tripped:
            {
                // Card 3, B: the pulse train runs on in the tripped state until its last dip is back (a held train waits, its clock running).
                if (!PulseLive) break;
                Clock += dt;
                FireRedEvents(Clock);
                if (pulseFrom < float.MaxValue)
                {
                    // The last frame lands on the train's end, every strip back at its full red.
                    EvaluateRedWraps(Mathf.Min(Clock, PulseEnd));
                    if (emissionDirty) ApplyAmbient(false);
                }
                break;
            }
            case RunRigState.Resetting:
            {
                Clock += dt;
                EvaluateReset(Clock);
                ApplyAmbient(false);
                if (Clock >= ResetEnd) ResetImmediate();
                break;
            }
            case RunRigState.Armed:
            {
                var stutter = Host == RunRigHost.OwnLamps && Layout.stutterLamp >= 0 && wraps != null && Layout.stutterLamp < wraps.Length;
                if (stutter) stutterClock += dt;
                var bursting = burstClock >= 0f;
                if (bursting)
                {
                    burstClock += dt;
                    if (burstClock >= burstEnd) burstClock = -1f;
                }
                if (stutter || bursting)
                {
                    EvaluateWraps(-1f, 1f);
                    // the lenses dip with their light (the map's lens follows its lamp, _FR_LampDip): only the emissive
                    // renderers are rewritten (ApplyAmbient(false) skips the rest when the SH did not change)
                    if (emissionDirty) ApplyAmbient(false);
                }
                break;
            }
        }
        if (striking) AdvanceStrikes(dt);
        var m = MainsAt(0f);
        if (!Mathf.Approximately(m, lastMains) || State == RunRigState.Resetting) { MainsDirty = true; lastMains = m; }
        Cull();
        UpdateGoalLight();
    }

    /// <summary>Receding (card 2): the uncovered strips' one-way rise, re-evaluated in the room's state each frame while one runs.</summary>
    void AdvanceStrikes(float dt)
    {
        var rise = Reduced ? Layout.reducedEnvelope : Layout.resetRise;
        var any = false;
        for (var k = 0; k < wraps.Length; k++)
        {
            var w = wraps[k];
            if (w.strike < 0f || w.strike >= 1f) continue;
            w.strike = Mathf.Min(1f, w.strike + dt / Mathf.Max(.05f, rise));
            if (w.strike < 1f) any = true;
        }
        striking = any;
        switch (State)
        {
            case RunRigState.Resetting: EvaluateReset(Clock); break;
            case RunRigState.Armed: EvaluateWraps(-1f, 1f); break;
            default:
                if (RedNow) EvaluateRedWraps(Clock);
                else EvaluateWraps(Clock, WrapLevel(Clock));
                break;
        }
        ApplyAmbient(false);
    }

    void FireRelays(float t)
    {
        for (var i = 0; i < heads.Length; i++)
        {
            if (heads[i].relayFired) continue;
            if (t >= HeadStartFor(heads[i]))
            {
                heads[i].relayFired = true;
                TransferRelay?.Invoke(i, heads[i].world);
            }
        }
    }

    /// <summary>
    /// F1 (stage C): the corridor is one room, seen whole from the trip line. cullBox is 1 while the viewer is in the room
    /// (between the walls' centre lines, end walls included) and fades to 0 over cullBoxFade outside it; each light's own
    /// weight fades over the last cullFade before cullDistance (the map's lamp rule). A light runs at the larger of the two;
    /// the goal head always at 1. The WebGL tier keeps its per-light rule alone (10 m; no box). No viewer: everything at 1.
    /// </summary>
    void Cull()
    {
        cullBox = 1f;
        if (viewer != null)
        {
            if (WebGLTier) cullBox = 0f;
            else
            {
                var q = transform.InverseTransformPoint(viewer.position);
                var dx = Mathf.Max(0f, Mathf.Abs(q.x) - (Layout.halfWidth + Layout.WallHalf));
                var dz = Mathf.Max(0f, Mathf.Max(-Layout.WallHalf - q.z, q.z - (Layout.length + Layout.WallHalf)));
                cullBox = Mathf.Clamp01(1f - Mathf.Sqrt(dx * dx + dz * dz) / Mathf.Max(.01f, Layout.cullBoxFade));
            }
        }
        if (heads != null) for (var i = 0; i < heads.Length; i++) ApplyHeadLight(heads[i]);
        if (wraps != null) for (var k = 0; k < wraps.Length; k++) ApplyWrapLight(wraps[k]);
#if (UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW
        if (viewer == null) return;
        var p = viewer.position;
        // Only the nearest head casts shadows.
        var best = -1; var bestD = float.MaxValue;
        for (var i = 0; i < heads.Length; i++)
        {
            if (!heads[i].hasLight) continue;
            var d = (heads[i].light.transform.position - p).sqrMagnitude;
            if (d < bestD) { bestD = d; best = i; }
        }
        for (var i = 0; i < heads.Length; i++)
            if (heads[i].hasLight) heads[i].light.shadows = i == best ? LightShadows.Soft : LightShadows.None;
#endif
    }

    /// <summary>The cull's weight of a light at <paramref name="world"/> (1 with no viewer or with the viewer in the room).</summary>
    float CullWeight(Vector3 world)
    {
        if (viewer == null || cullBox >= 1f) return 1f;
        var v = viewer.position;
        var dx = world.x - v.x;
        var dz = world.z - v.z;
        var limit = WebGLTier ? Layout.cullDistanceWebGL : Layout.cullDistance;
        var w = Mathf.Clamp01((limit - Mathf.Sqrt(dx * dx + dz * dz)) / Mathf.Max(.01f, Layout.cullFade));
        return Mathf.Max(w, cullBox);
    }

    void ApplyHeadLight(Head h)
    {
        if (h.light == null) return;
        var k = h.goal || h.carried ? 1f : CullWeight(h.light.transform.position);
        var v = h.drive * k;
        if (h.light.intensity != v) h.light.intensity = v;
        var on = h.lit && k > 0f;
        if (h.light.enabled != on) h.light.enabled = on;
    }

    void ApplyWrapLight(Wrap w)
    {
        if (w.light == null) return;
        var k = CullWeight(w.light.transform.position);
        var v = w.drive * k;
        if (w.light.intensity != v) w.light.intensity = v;
        var on = w.lit && k > 0f;
        if (w.light.enabled != on) w.light.enabled = on;
    }

    // ---------------------------------------------------------------- timelines
    bool Reduced => reducedMix > .5f;
    public float HeadStart(float z) => Reduced ? Layout.reducedHeadDelay : Layout.headDelay + Layout.headStagger * z;
    float TripEnd
    {
        get
        {
            if (Reduced) return Layout.reducedHeadDelay + Layout.reducedEnvelope + .1f;
            var end = HeadStart(maxHeadZ) + Layout.headRise + .1f;
            // Card 3: the front reaches the last strip and the last pool head, then their red and pools rise.
            if (LookNow != RunRedLook.Today) end = Mathf.Max(end, Layout.headDelay + frontEnd + Mathf.Max(Layout.redRise, Layout.headRise) + .1f);
            return end;
        }
    }
    float ResetEnd => Layout.resetRiseStart + Layout.resetCellSeconds * Mathf.Ceil(Layout.length / Mathf.Max(.1f, Layout.resetCellLength)) + Layout.resetRise + .2f;
    /// <summary>The animated reset's length (s): the re-strike sweeps the current length, resetCellSeconds a cell from the entrance
    /// (decision 7, as built), so a corridor of n cells takes n x resetCellSeconds of sweep (tests).</summary>
    public float ResetDuration => ResetEnd;

    /// <summary>Armed wrap (mains) level at trip time t (t &lt; 0 armed).</summary>
    public float WrapLevel(float t)
    {
        if (t < 0f) return 1f;
        if (Reduced) return Mathf.Clamp01(1f - t / Layout.reducedEnvelope);
        return Mathf.Clamp01(1f - t / Layout.mainsDrop);
    }

    /// <summary>A head's filament level at trip time t (0 before its relay, ease-in rise).</summary>
    public float HeadLevel(float t, float z)
    {
        if (t < 0f) return 0f;
        if (Reduced)
        {
            var r = Mathf.Clamp01((t - Layout.reducedHeadDelay) / Layout.reducedEnvelope);
            return r * r * (3f - 2f * r);
        }
        var f = Mathf.Clamp01((t - HeadStart(z)) / Layout.headRise);
        return f * f;
    }

    public float MeanHeadLevel(float t)
    {
        if (heads == null || heads.Length == 0) return t < 0f ? 0f : 1f;
        var sum = 0f;
        for (var i = 0; i < heads.Length; i++) sum += HeadLevelFor(heads[i], t);
        return sum / heads.Length;
    }

    /// <summary>Lens glow of a dead wrap: 0.03 phosphor afterglow decaying with tau 0.5 s after the drop.</summary>
    public float LensLevel(float t)
    {
        var w = WrapLevel(t);
        if (t < 0f) return 1f;
        var end = Reduced ? Layout.reducedEnvelope : Layout.mainsDrop;
        var glow = t <= end ? Layout.afterglow : Layout.afterglow * Mathf.Exp(-(t - end) / Mathf.Max(.01f, Layout.afterglowTau));
        return Mathf.Lerp(glow, 1f, w);
    }

    /// <summary>Re-strike level of a wrap at rig-space z, tr seconds into a reset. F3 (stage C, T9 4 flashes/s): one flick
    /// per lamp (resetFlickLevel for resetFlickOn), the flicks rippling from the entrance resetRippleSeconds a cell, so
    /// neighbours overlap into one bump; dark; then one rise from 0.35 swept from resetRiseStart at resetCellSeconds a
    /// cell. REDUCE FLASHING: a 0.5 s rise, no flick (unchanged).</summary>
    public float RestrikeLevel(float tr, float z)
    {
        var cell = Mathf.Floor(Mathf.Max(0f, z) / Mathf.Max(.1f, Layout.resetCellLength));
        if (Reduced)
        {
            var sr = tr - cell * Layout.resetCellSeconds;
            if (sr < 0f) return 0f;
            var r = Mathf.Clamp01(sr / Layout.reducedEnvelope);
            return r * r * (3f - 2f * r);
        }
        var flick = cell * Layout.resetRippleSeconds;
        if (tr >= flick && tr < flick + Layout.resetFlickOn) return Layout.resetFlickLevel;
        var s = tr - (Layout.resetRiseStart + cell * Layout.resetCellSeconds);
        if (s < 0f) return 0f;
        var rise = Mathf.Clamp01(s / Layout.resetRise);
        return Mathf.Lerp(.35f, 1f, rise * rise * (3f - 2f * rise));
    }

    /// <summary>The mains level a host lamp at rig-space z should multiply its output by.</summary>
    public float MainsAt(float z)
    {
        switch (State)
        {
            case RunRigState.Tripping:
            case RunRigState.Tripped: return RedNow ? WhiteAt(FrontAt(z), Mathf.Max(0f, Clock)) : WrapLevel(Mathf.Max(0f, Clock));
            case RunRigState.Resetting: return RestrikeLevel(Clock, z);
            default: return 1f;
        }
    }

    /// <summary>The lens emission multiplier for a host lamp (afterglow after the drop).</summary>
    public float LensAt(float z)
    {
        switch (State)
        {
            case RunRigState.Tripping:
            case RunRigState.Tripped: return RedNow ? LensAfter(FrontAt(z), Mathf.Max(0f, Clock)) : LensLevel(Mathf.Max(0f, Clock));
            case RunRigState.Resetting: return Mathf.Max(.0f, RestrikeLevel(Clock, z));
            default: return 1f;
        }
    }

    /// <summary>Deterministic state at trip time t (t &lt; 0 = armed). Look-dev and tests call it directly. Card 3: in a red look
    /// (RedLook while armed, TripLook once tripped) t &gt;= 0 is that look's trip.</summary>
    public void Evaluate(float t)
    {
        if (heads == null) return;
        if (t >= 0f && LookNow != RunRedLook.Today)
        {
            EvaluateRed(t);
            return;
        }
        var w = WrapLevel(t);
        EvaluateWraps(t, w);
        for (var i = 0; i < heads.Length; i++)
        {
            var h = heads[i];
            var f = HeadLevel(t, h.z);
            SetHead(h, f);
        }
        var pilot = t < 0f ? 1f : Reduced ? Mathf.Clamp01(1f - t / Layout.reducedEnvelope) : 0f;
        SetPilots(pilot);
        SetProbes(t < Layout.mainsDrop ? w : 0f, t < Layout.mainsDrop ? 0f : MeanHeadLevel(t));
    }

    void EvaluateReset(float tr)
    {
        if (tripLook != RunRedLook.Today)
        {
            EvaluateResetRed(tr);
            return;
        }
        var headsOut = Reduced ? Mathf.Clamp01(1f - tr / Layout.reducedEnvelope) : 0f;
        for (var i = 0; i < heads.Length; i++) SetHead(heads[i], headsOut);
        if (wraps != null)
            for (var k = 0; k < wraps.Length; k++)
                SetWrap(wraps[k], RestrikeLevel(tr, wraps[k].z));
        SetPilots(Reduced ? Mathf.Clamp01(tr / Layout.reducedEnvelope) : 1f);
        var mean = 0f;
        if (wraps != null && wraps.Length > 0) { for (var k = 0; k < wraps.Length; k++) mean += RestrikeLevel(tr, wraps[k].z); mean /= wraps.Length; }
        else mean = RestrikeLevel(tr, Layout.length * .5f);
        SetProbes(mean, headsOut);
    }

    void EvaluateWraps(float t, float w)
    {
        if (wraps == null) return;
        var lens = LensLevel(t);
        for (var k = 0; k < wraps.Length; k++)
        {
            var wr = wraps[k];
            if (wr.hidden)
            {
                wr.drive = 0f;
                wr.lit = false;
                ApplyWrapLight(wr);
                continue;
            }
            var level = wr.level;
            if (k == Layout.stutterLamp && t < 0f) level = StutterLevel();
            // A wrap's lens kept its level through the stutter; a bare strip's tubes are the source, so they stutter too.
            var lensLevel = wr.bare ? level : wr.level;
            var wm = t < 0f ? warn * BurstLevel(burstClock - (wrapJitter != null && k < wrapJitter.Length ? wrapJitter[k] : 0f) - Layout.warnJitter) : 1f;
            level *= w * wm;
            wr.drive = Layout.wrapIntensity * wrapScale * level;
            wr.lit = level > .0005f;
            ApplyWrapLight(wr);
            var white = lensLevel * wm * lens;
            var alarm = t < 0f ? 0f : HeadLevel(t, wr.z);
            if (wr.strike < 1f)
            {
                // Receding (card 2): an uncovered strip waits for its seat, then rises once (StrikeRevealed).
                var sl = StrikeLevel(wr);
                level *= sl;
                white *= sl;
                alarm *= sl;
                wr.drive = Layout.wrapIntensity * wrapScale * level;
                wr.lit = level > .0005f;
                ApplyWrapLight(wr);
            }
            SetLens(wr.lens, wr.lensIndex, wr.lensColor * white);
            if (wr.red != null) SetLens(wr.red, wr.redIndex, RedTube(white, alarm));
            if (wr.halo != null)
            {
                wr.halo.enabled = level > .0005f;
                block.Clear();
                block.SetFloat(DensityId, level);
                wr.halo.SetPropertyBlock(block);
            }
        }
    }

    void SetWrap(Wrap wr, float level)
    {
        if (wr.hidden) level = 0f;
        else if (wr.strike < 1f) level *= StrikeLevel(wr);
        wr.drive = Layout.wrapIntensity * wrapScale * wr.level * level;
        wr.lit = level > .0005f;
        ApplyWrapLight(wr);
        SetLens(wr.lens, wr.lensIndex, wr.lensColor * (wr.level * level));
        // The reset: the red tubes went out with the heads in one step; the coating only shows the white re-strike.
        if (wr.red != null) SetLens(wr.red, wr.redIndex, RedTube(wr.level * level, 0f));
        if (wr.halo != null) { wr.halo.enabled = level > .0005f; block.Clear(); block.SetFloat(DensityId, wr.level * level); wr.halo.SetPropertyBlock(block); }
    }

    Color redTubeTyped;
    bool redTubeReady;

    /// <summary>A red tube's emission as SetLens takes it (typed): the white tubes' light on its coating (white = their level) or,
    /// on the battery circuit, its own burn (alarm = the heads' rise, 0..1), whichever is the greater (card zone_lamps 1).</summary>
    Color RedTube(float white, float alarm)
    {
        if (!redTubeReady)
        {
            redTubeTyped = Layout.redTubeLinear.gamma;
            redTubeReady = true;
        }
        var b = Layout.redTubeBounce;
        var r = Mathf.Max(b.r * white, redTubeTyped.r * alarm);
        var g = Mathf.Max(b.g * white, redTubeTyped.g * alarm);
        var bl = Mathf.Max(b.b * white, redTubeTyped.b * alarm);
        return new Color(r, g, bl, 1f);
    }

    // ---------------------------------------------------------------- card 3: the red looks (71 s.6.3-6.7, decision 6)
    /// <summary>The look the rig shows now: RedLook while armed (Evaluate(t) previews that trip), the trip's own look after.</summary>
    RunRedLook LookNow => State == RunRigState.Armed ? RedLook : tripLook;
    /// <summary>A red look's trip is under way (tripping, tripped, or its reset).</summary>
    bool RedNow => State != RunRigState.Armed && tripLook != RunRedLook.Today;
    /// <summary>B's train runs (or waits, held): not under Reduce Flashing, not after TripImmediate, until its last dip is back.</summary>
    bool PulseLive => tripLook == RunRedLook.AlarmPulse && !Reduced && !pulsesDone && Layout.pulseCount > 0 && Clock < PulseEnd;
    /// <summary>The trip time at which B's last dip is back at the farthest strip (float.MaxValue while held).</summary>
    float PulseEnd => pulseFrom >= float.MaxValue ? float.MaxValue
        : pulseFrom + (Layout.pulseCount - 1) * Layout.pulsePeriod + frontEnd + Layout.pulseFall + Layout.pulseHold + Layout.pulseRise + .02f;

    /// <summary>When the front reaches rig z (s after the trip): its distance from the entrance's strip at frontSpeed.</summary>
    float FrontAt(float z) => Mathf.Max(0f, z - frontOrigin) / Mathf.Max(.1f, Layout.frontSpeed);

    void BeginRedTrip(bool immediate)
    {
        tripLook = RedLook;
        pulsesFired = 0;
        pulsesDone = immediate;
        pulseFrom = PulseHeld ? float.MaxValue : Layout.pulseFirst;
        if (wraps != null) for (var k = 0; k < wraps.Length; k++) wraps[k].redFired = immediate;
    }

    /// <summary>A strip's white (its mains) at trip time t: 1 until the front reaches it, then 0 over mainsDrop; Reduce Flashing: every
    /// strip together, 1 -> 0 over reducedEnvelope.</summary>
    float WhiteAt(float front, float t)
    {
        if (t < 0f) return 1f;
        if (Reduced) return Mathf.Clamp01(1f - t / Layout.reducedEnvelope);
        return Mathf.Clamp01(1f - (t - front) / Layout.mainsDrop);
    }

    /// <summary>A strip's white tubes after their own drop: the 0.03 phosphor afterglow decaying with tau 0.5 s (LensLevel, per strip).</summary>
    float LensAfter(float front, float t)
    {
        if (t < 0f) return 1f;
        var s = Reduced ? t : t - front;
        if (s < 0f) return 1f;
        var end = Reduced ? Layout.reducedEnvelope : Layout.mainsDrop;
        var glow = s <= end ? Layout.afterglow : Layout.afterglow * Mathf.Exp(-(s - end) / Mathf.Max(.01f, Layout.afterglowTau));
        return Mathf.Lerp(glow, 1f, WhiteAt(front, t));
    }

    /// <summary>A strip's red at trip time t (its tube and its Light, before a receding strike): 0 until headDelay after the front, then
    /// redStrikeLevel at once rising to 1 over redRise (the reset's curve), times B's pulse; Reduce Flashing: 0 -> 1 over
    /// reducedEnvelope with the white's fall, no pulse.</summary>
    float RedAt(float front, float t)
    {
        if (t < 0f) return 0f;
        if (Reduced) return Mathf.Clamp01(t / Layout.reducedEnvelope);
        var s = t - (front + Layout.headDelay);
        if (s < 0f) return 0f;
        var u = Mathf.Clamp01(s / Mathf.Max(.01f, Layout.redRise));
        return Mathf.Lerp(Layout.redStrikeLevel, 1f, u * u * (3f - 2f * u)) * PulseAt(front, t);
    }

    /// <summary>B's pulse at a strip: 1, or the dip passing it (pulseDepth in pulseFall, held pulseHold, back over pulseRise); one dip per
    /// strip per pulsePeriod, pulseCount at most, never in A, under Reduce Flashing, while held or after TripImmediate.</summary>
    float PulseAt(float front, float t)
    {
        if (LookNow != RunRedLook.AlarmPulse || Reduced || pulsesDone || pulseFrom >= float.MaxValue) return 1f;
        var s = t - pulseFrom - front;
        if (s < 0f) return 1f;
        var period = Mathf.Max(.1f, Layout.pulsePeriod);
        var p = Mathf.FloorToInt(s / period);
        if (p >= Layout.pulseCount) return 1f;
        var u = s - p * period;
        if (u < Layout.pulseFall) return Mathf.Lerp(1f, Layout.pulseDepth, u / Mathf.Max(.001f, Layout.pulseFall));
        u -= Layout.pulseFall;
        if (u < Layout.pulseHold) return Layout.pulseDepth;
        u -= Layout.pulseHold;
        if (u < Layout.pulseRise)
        {
            var x = u / Mathf.Max(.001f, Layout.pulseRise);
            return Mathf.Lerp(Layout.pulseDepth, 1f, x * x * (3f - 2f * x));
        }
        return 1f;
    }

    /// <summary>A head's start: as built (Today, the goal head, the carried unit, Reduce Flashing), else headDelay after the front reaches
    /// it (the pools rise in the band's wake, 71 s.6.4).</summary>
    float HeadStartFor(Head h)
    {
        if (LookNow == RunRedLook.Today || h.goal || h.carried || Reduced) return HeadStart(h.z);
        return Layout.headDelay + FrontAt(h.z);
    }

    float HeadLevelFor(Head h, float t)
    {
        if (LookNow == RunRedLook.Today) return HeadLevel(t, h.z);
        if (t < 0f) return 0f;
        if (Reduced) return HeadLevel(t, h.z);
        var f = Mathf.Clamp01((t - HeadStartFor(h)) / Layout.headRise);
        return f * f;
    }

    /// <summary>The strips' mean white at trip time t (the ambient's armed share in a red trip).</summary>
    float MeanWhite(float t)
    {
        if (t < 0f) return 1f;
        if (wraps == null || wraps.Length == 0) return WhiteAt(0f, t);
        float sum = 0f, n = 0f;
        for (var k = 0; k < wraps.Length; k++)
        {
            if (wraps[k].hidden) continue;
            sum += WhiteAt(wraps[k].front, t);
            n += 1f;
        }
        return n > 0f ? sum / n : WhiteAt(0f, t);
    }

    void EvaluateRed(float t)
    {
        EvaluateRedWraps(t);
        for (var i = 0; i < heads.Length; i++) SetHead(heads[i], HeadLevelFor(heads[i], t));
        SetPilots(t < 0f ? 1f : Reduced ? Mathf.Clamp01(1f - t / Layout.reducedEnvelope) : 0f);
        var mw = MeanWhite(t);
        SetProbes(mw > 0f ? mw : 0f, mw > 0f ? 0f : MeanHeadLevel(t));
    }

    void EvaluateRedWraps(float t)
    {
        if (wraps == null) return;
        for (var k = 0; k < wraps.Length; k++)
        {
            var wr = wraps[k];
            if (wr.hidden)
            {
                wr.drive = 0f;
                wr.lit = false;
                ApplyWrapLight(wr);
                continue;
            }
            // A receding strip waits for its seat, then rises once into the corridor's colour (71 s.5.7, StrikeRevealed).
            var sl = wr.strike < 1f ? StrikeLevel(wr) : 1f;
            DriveStrip(wr, wr.level * WhiteAt(wr.front, t) * sl, wr.level * LensAfter(wr.front, t) * sl, RedAt(wr.front, t) * sl);
        }
    }

    /// <summary>The red trip's reset (71 s.6.6, as built): the heads and the red go out in one step (Reduce Flashing: they fade over
    /// 0.5 s), the flick ripple, dark, the white re-strike from the entrance.</summary>
    void EvaluateResetRed(float tr)
    {
        var headsOut = Reduced ? Mathf.Clamp01(1f - tr / Layout.reducedEnvelope) : 0f;
        for (var i = 0; i < heads.Length; i++) SetHead(heads[i], headsOut);
        var mean = 0f;
        if (wraps != null)
            for (var k = 0; k < wraps.Length; k++)
            {
                var wr = wraps[k];
                var level = RestrikeLevel(tr, wr.z);
                mean += level;
                var sl = wr.hidden ? 0f : wr.strike < 1f ? StrikeLevel(wr) : 1f;
                DriveStrip(wr, wr.level * level * sl, wr.level * level * sl, headsOut * sl);
            }
        SetPilots(Reduced ? Mathf.Clamp01(tr / Layout.reducedEnvelope) : 1f);
        if (wraps != null && wraps.Length > 0) mean /= wraps.Length;
        else mean = RestrikeLevel(tr, Layout.length * .5f);
        SetProbes(mean, headsOut);
    }

    /// <summary>One strip in a red trip: its Light at white x wrapIntensity plus red x redLightIntensity (both x the handheld scale), its
    /// colour their mix (linear, given typed), its white tubes, its red tube (RedTube: the tubes' light on the coating, or its own burn
    /// at the strip's red level), its halo in the same mix; under red its shadows as redStripShadows / redShadowTier.</summary>
    void DriveStrip(Wrap wr, float white, float lens, float red)
    {
        var dw = Layout.wrapIntensity * wrapScale * Mathf.Max(0f, white);
        var dr = Layout.redLightIntensity * wrapScale * Mathf.Max(0f, red);
        wr.drive = dw + dr;
        wr.lit = white > .0005f || red > .0005f;
        if (wr.light != null && wr.drive > 1e-5f)
        {
            var c = (wrapLinear * dw + redLinear * dr) / wr.drive;
            c.a = 1f;
            wr.light.color = c.gamma;
        }
        // White decides (as built); red alone (the white out) the red phase; dark (the band, the reset's gap) keeps what it has.
        if (white > .0005f) RedShadows(wr, false);
        else if (red > .0005f) RedShadows(wr, true);
        ApplyWrapLight(wr);
        SetLens(wr.lens, wr.lensIndex, wr.lensColor * lens);
        if (wr.red != null) SetLens(wr.red, wr.redIndex, RedTube(lens, red));
        if (wr.halo != null)
        {
            wr.halo.enabled = wr.lit;
            block.Clear();
            block.SetFloat(DensityId, 1f);
            block.SetVector(HaloColorId, haloWhite * Mathf.Max(0f, white) + haloRed * Mathf.Max(0f, red));
            wr.halo.SetPropertyBlock(block);
        }
        redDirty = true;
    }

    /// <summary>Under red (its white out) a strip's Light keeps its shadows (F7) with its slice at redShadowTier in Play (URP's per-light
    /// tier cannot change in edit mode), or drops them when redStripShadows is off; white again, both as built. Switched while the strip is
    /// dark (the band) or crossing to red, so no shadow pops on a lit wall.</summary>
    void RedShadows(Wrap wr, bool on)
    {
        if (wr.light == null || wr.redPhase == on) return;
        wr.redPhase = on;
        if (on && !Layout.redStripShadows) wr.light.shadows = LightShadows.None;
        else if (!on) wr.light.shadows = wr.armedShadows;
        if (!Application.isPlaying || wr.urp == null || wr.light.shadows == LightShadows.None) return;
        wr.urp.additionalLightsShadowResolutionTier = on ? Layout.redShadowTier : wr.armedTier;
    }

    /// <summary>After a red trip: every strip's Light white and shadowed as built again (the next evaluation writes its tubes and halo).</summary>
    void WhiteAgain()
    {
        if (!redDirty || wraps == null) return;
        redDirty = false;
        for (var k = 0; k < wraps.Length; k++)
        {
            var wr = wraps[k];
            if (wr.light != null) wr.light.color = Layout.wrapColor;
            RedShadows(wr, false);
        }
    }

    /// <summary>The sound line's partners of a red trip: each strip's relay as its red strikes (RedStrike), each of B's pulses as it
    /// leaves the entrance (PulseStarted). Allocation-free.</summary>
    void FireRedEvents(float t)
    {
        if (wraps != null)
            for (var k = 0; k < wraps.Length; k++)
            {
                var wr = wraps[k];
                if (wr.redFired) continue;
                // A hidden or still-striking strip (receding) comes on with its seat's StripStrike cue instead.
                if (wr.hidden || wr.strike < 1f) { wr.redFired = true; continue; }
                if (t < (Reduced ? 0f : wr.front + Layout.headDelay)) continue;
                wr.redFired = true;
                RedStrike?.Invoke(k, wr.root != null ? wr.root.transform.position : transform.TransformPoint(new Vector3(0f, Layout.height, wr.z)));
            }
        if (tripLook != RunRedLook.AlarmPulse || Reduced || pulsesDone || pulseFrom >= float.MaxValue) return;
        while (pulsesFired < Layout.pulseCount && t >= pulseFrom + pulsesFired * Layout.pulsePeriod)
        {
            PulseStarted?.Invoke(pulsesFired, transform.TransformPoint(new Vector3(0f, Layout.height, frontOrigin)));
            pulsesFired++;
        }
    }

    /// <summary>The stutter tube (cell 5): the stream's Unstable model (two incommensurate waves, Perlin drop-outs at
    /// most ~2 a second), scaled round 0.78; steady 0.78 under REDUCE FLASHING.</summary>
    float StutterLevel()
    {
        if (FrontRoomsSettings.ReduceFlashing) return Layout.stutterLevel;
        var t = stutterClock + 3.1f;
        var wave = .5f + .5f * Mathf.Sin(t * 3.7f) * (.68f + .32f * Mathf.Sin(t * 1.13f));
        var dropout = Mathf.PerlinNoise(t * .92f, 7.3f) > .77f ? .38f : 1f;
        return Layout.stutterLevel * (.86f + .14f * Mathf.Clamp01(wave)) * dropout;
    }

    void SetHead(Head h, float f)
    {
        h.drive = h.baseIntensity * f;
        h.lit = f > .0005f;
        ApplyHeadLight(h);
        SetLens(h.lens, h.lensIndex, Layout.headLensEmission * f);
        if (h.beam != null)
        {
            h.beam.enabled = f > .0005f;
            block.Clear();
            block.SetFloat(DensityId, Layout.beamDensity * f);
            h.beam.SetPropertyBlock(block);
        }
    }

    // Emission lives in the same per-material block as the ambient SH, so lens / pilot renderers are written
    // whole: ApplyAmbient(true) after each emission change re-writes them (they are few).
    readonly System.Collections.Generic.Dictionary<long, Color> emission = new System.Collections.Generic.Dictionary<long, Color>(64);

    static long Key(Renderer r, int index) => ((long)FrontRoomsObjectId.Of(r) << 8) | (uint)(index & 0xff);

    void SetLens(Renderer[] renderers, int[] indices, Color c)
    {
        if (renderers == null) return;
        for (var i = 0; i < renderers.Length; i++)
            if (renderers[i] != null) emission[Key(renderers[i], indices[i])] = c;
        emissionDirty = true;
    }

    void SetPilots(float level)
    {
        if (pilots == null) return;
        var c = Layout.pilotEmission * level;
        for (var i = 0; i < pilots.Length; i++)
            if (pilots[i].renderer != null) emission[Key(pilots[i].renderer, pilots[i].index)] = c;
        emissionDirty = true;
    }

    bool emissionDirty;

    void SetProbes(float armedLevel, float trippedLevel)
    {
        if (armedProbes != null)
            for (var i = 0; i < armedProbes.Length; i++)
            {
                armedProbes[i].intensity = Mathf.Max(armedLevel, 1e-4f);
                armedProbes[i].enabled = armedLevel > 0f;
            }
        if (trippedProbes != null)
            for (var i = 0; i < trippedProbes.Length; i++)
            {
                trippedProbes[i].intensity = Mathf.Max(trippedLevel, 1e-4f);
                trippedProbes[i].enabled = trippedLevel > 0f && armedLevel <= 0f;
            }
    }

    // ---------------------------------------------------------------- ambient
    /// <summary>The corridor ambient (D9 bounce model): the wraps' share scales with the mains, the heads' share rises
    /// with the heads. Written only when it (or an emission) changed.</summary>
    void ApplyAmbient(bool force)
    {
        if (ambient == null) return;
        float w, hl;
        // Card 3: a red trip's ambient takes redTrippedTint; the white part follows the strips' mean white as the front takes it out,
        // both in steps of 1/32 (one rewrite of every block per step, not per frame, while the front runs its 1.3-2 s).
        var red = State != RunRigState.Armed && tripLook != RunRedLook.Today;
        if (State == RunRigState.Resetting)
        {
            w = MainsAt(Layout.length * .5f);
            hl = Reduced ? Mathf.Clamp01(1f - Clock / Layout.reducedEnvelope) : 0f;
        }
        else
        {
            var t = State == RunRigState.Armed ? -1f : Clock;
            w = red ? MeanWhite(t) : WrapLevel(t);
            hl = MeanHeadLevel(t);
            if (red)
            {
                w = Mathf.Round(w * 32f) / 32f;
                hl = Mathf.Round(hl * 32f) / 32f;
            }
        }
        var shChanged = force || !Mathf.Approximately(w, lastAmbientW) || !Mathf.Approximately(hl, lastAmbientH);
        if (!shChanged && !emissionDirty) return;
        lastAmbientW = w;
        lastAmbientH = hl;
        emissionDirty = false;
        for (var i = 0; i < ambient.Length; i++)
        {
            var e = ambient[i];
            if (e.renderer == null) continue;
            if (e.host && !hostAcquired) continue;
            if (!shChanged && !HasEmission(e.renderer, e.materials)) continue;
            var tripped = e.kind == 1 ? (red ? redHighTrippedSH : highTrippedSH) : e.kind == 2 ? unitTrippedSH : red ? redTrippedSH : trippedSH;
            shScratch[0] = armedSH * w + tripped * hl;
            var n = e.materials;
            for (var k = 0; k < n; k++)
            {
                block.Clear();
                block.CopySHCoefficientArraysFrom(shScratch);
                if (emission.TryGetValue(Key(e.renderer, k), out var c)) block.SetColor(EmissionId, c);
                if (gateOn && !e.host)
                {
                    block.SetVector(GateAId, gateA);
                    block.SetVector(GateBId, gateB);
                    block.SetVector(GateCId, gateC);
                    block.SetVector(GateDId, gateD);
                    block.SetVector(GateEId, gateE);
                }
                e.renderer.SetPropertyBlock(block, k);
            }
        }
    }

    bool HasEmission(Renderer r, int n)
    {
        for (var k = 0; k < n; k++) if (emission.ContainsKey(Key(r, k))) return true;
        return false;
    }

    /// <summary>An SH whose SampleSH is up for an up-facing normal (floor), side for a wall, down for the ceiling:
    /// three basis lobes solved against Unity's own Evaluate, then tinted (r8, D9).</summary>
    public static SphericalHarmonicsL2 BounceSH(float up, float side, float down, Color tint)
    {
        var b0 = new SphericalHarmonicsL2(); b0.AddAmbientLight(Color.white);
        var b1 = new SphericalHarmonicsL2(); b1.AddDirectionalLight(Vector3.down, Color.white, 1f);
        var b2 = new SphericalHarmonicsL2();
        b2.AddDirectionalLight(Vector3.right, Color.white, .25f);
        b2.AddDirectionalLight(Vector3.left, Color.white, .25f);
        b2.AddDirectionalLight(Vector3.forward, Color.white, .25f);
        b2.AddDirectionalLight(Vector3.back, Color.white, .25f);
        var dirs = new[] { Vector3.up, Vector3.right, Vector3.down };
        var basis = new[] { b0, b1, b2 };
        var res = new Color[3];
        var m = new float[3, 3];
        for (var j = 0; j < 3; j++)
        {
            basis[j].Evaluate(dirs, res);
            for (var i = 0; i < 3; i++) m[i, j] = res[i].r;
        }
        var x = Solve3(m, up, side, down);
        var sh = b0 * x[0] + b1 * x[1] + b2 * x[2];
        for (var k = 0; k < 9; k++) { sh[0, k] *= tint.r; sh[1, k] *= tint.g; sh[2, k] *= tint.b; }
        return sh;
    }

    static float Det3(float[,] m)
    {
        return m[0, 0] * (m[1, 1] * m[2, 2] - m[1, 2] * m[2, 1]) - m[0, 1] * (m[1, 0] * m[2, 2] - m[1, 2] * m[2, 0]) + m[0, 2] * (m[1, 0] * m[2, 1] - m[1, 1] * m[2, 0]);
    }

    static float[] Solve3(float[,] a, float b0, float b1, float b2)
    {
        var d = Det3(a);
        var b = new[] { b0, b1, b2 };
        var x = new float[3];
        for (var c = 0; c < 3; c++)
        {
            var t = (float[,])a.Clone();
            for (var r = 0; r < 3; r++) t[r, c] = b[r];
            x[c] = Mathf.Abs(d) > 1e-9f ? Det3(t) / d : 0f;
        }
        return x;
    }

    // ---------------------------------------------------------------- reporting (look-dev, tests)
    /// <summary>Every light the rig owns and whether it is on now (counts for the budgets, s.3).</summary>
    public void CountLights(out int total, out int on, out int shadowedOn)
    {
        total = on = shadowedOn = 0;
        if (cullLights == null) return;
        for (var i = 0; i <= cullLights.Length; i++)
        {
            var l = i < cullLights.Length ? cullLights[i] : goalLight;
            if (l == null) continue;
            total++;
            if (!l.enabled || l.intensity <= 0f) continue;
            on++;
            if (l.shadows != LightShadows.None) shadowedOn++;
        }
    }

    /// <summary>Level of head i at trip time t (tests).</summary>
    public float HeadLevelOf(int i, float t) => heads == null || i < 0 || i >= heads.Length ? 0f : HeadLevelFor(heads[i], t);
    /// <summary>Card 3 (tests, tools): strip k's white and red at trip time t in this rig's look (before a receding strike), and the
    /// colour its Light was last given (typed).</summary>
    public float StripWhiteOf(int k, float t) => wraps == null || k < 0 || k >= wraps.Length ? 0f : LookNow == RunRedLook.Today ? WrapLevel(t) : WhiteAt(wraps[k].front, t);
    public float StripRedOf(int k, float t) => wraps == null || k < 0 || k >= wraps.Length || LookNow == RunRedLook.Today ? 0f : RedAt(wraps[k].front, t);
    /// <summary>Card 3 (tests, tools): the trip time the front reaches strip k, and when B's last dip is back (float.MaxValue while held;
    /// 0 for a look without the pulse).</summary>
    public float StripFrontOf(int k) => wraps == null || k < 0 || k >= wraps.Length ? 0f : wraps[k].front;
    public float PulseTrainEnd => tripLook == RunRedLook.AlarmPulse ? PulseEnd : 0f;
    public bool HeadIsGoal(int i) => heads != null && i >= 0 && i < heads.Length && heads[i].goal;
    public Light HeadLight(int i) => heads == null || i < 0 || i >= heads.Length ? null : heads[i].light;
    public Light WrapLight(int k) => wraps == null || k < 0 || k >= wraps.Length ? null : wraps[k].light;
    public ReflectionProbe[] ArmedProbes => armedProbes;
    public ReflectionProbe[] TrippedProbes => trippedProbes;

    void OnDestroy()
    {
        ReleaseHost();
        if (beamMaterial != null) DestroyMaterial(beamMaterial);
        if (haloMaterial != null) DestroyMaterial(haloMaterial);
    }

    static void DestroyMaterial(Material m)
    {
        if (Application.isPlaying) Destroy(m); else DestroyImmediate(m);
    }
}

/// <summary>
/// Step 10 + C39 (run_b_production/60_production_66.md, stage C): the gated twins of the materials on a Run! room's
/// renderers. A twin is a runtime copy of a FrontRooms/Surface material with _FR_OWN_LIGHTS on: the stairwell's keyword,
/// whose variants ship with Stair_* ({_FR_OWN_LIGHTS} on Stair_Block, {_EMISSION, _FR_OWN_LIGHTS} on Stair_RescueFace), so
/// no new keyword and no new variant. The rig's property block (_FR_RunGateB.w = 1) then turns the shader's FROwnLight from
/// the stairwell's range test to the room's box with its two openings (FrontRoomsSurface.shader). A material that cannot
/// be gated keeps itself: another shader (glass, the URP Lit stencil), an emissive one (the lenses glow on their own; the
/// ALARM ZONE LED is animated through its own shared materials), or one with a shader feature whose variant with
/// _FR_OWN_LIGHTS may not ship (_FR_PRINT, _FR_LAMP_FIELD, _FR_DAMAGE, _FR_SHEEN). One twin per source material, made
/// once and kept for the session (a few dozen), named after its source so slot lookups by name still match.
/// </summary>
public static class FrontRoomsRunGate
{
    public const string Keyword = "_FR_OWN_LIGHTS";
    public const string Suffix = " (Run gate)";
    static readonly string[] Blocking = { "_EMISSION", "_FR_PRINT", "_FR_LAMP_FIELD", "_FR_DAMAGE", "_FR_SHEEN" };
    static readonly int OwnLightsId = Shader.PropertyToID("_OwnLights");
    static readonly System.Collections.Generic.Dictionary<Material, Material> Twins = new System.Collections.Generic.Dictionary<Material, Material>();
    static Shader surface;

    /// <summary>A FrontRooms/Surface material without _FR_OWN_LIGHTS and without a blocking feature.</summary>
    public static bool CanGate(Material m)
    {
        if (m == null) return false;
        if (surface == null) surface = Shader.Find("FrontRooms/Surface");
        if (surface == null || m.shader != surface) return false;
        if (m.IsKeywordEnabled(Keyword)) return false;
        for (var i = 0; i < Blocking.Length; i++) if (m.IsKeywordEnabled(Blocking[i])) return false;
        return true;
    }

    /// <summary>The gated twin of <paramref name="m"/>, or <paramref name="m"/> itself when it cannot be gated.</summary>
    public static Material Twin(Material m)
    {
        if (!CanGate(m)) return m;
        if (Twins.TryGetValue(m, out var t) && t != null) return t;
        t = new Material(m) { name = m.name + Suffix, hideFlags = HideFlags.DontSave };
        t.EnableKeyword(Keyword);
        if (t.HasProperty(OwnLightsId)) t.SetFloat(OwnLightsId, 1f);
        Twins[m] = t;
        return t;
    }

    /// <summary>Every slot of <paramref name="r"/> takes its twin; true when any slot changed.</summary>
    public static bool Apply(Renderer r)
    {
        if (r == null) return false;
        var mats = r.sharedMaterials;
        var changed = false;
        for (var i = 0; i < mats.Length; i++)
        {
            var t = Twin(mats[i]);
            if (t == mats[i]) continue;
            mats[i] = t;
            changed = true;
        }
        if (changed) r.sharedMaterials = mats;
        return changed;
    }

    /// <summary>True when <paramref name="m"/> is a twin made here (tests).</summary>
    public static bool IsTwin(Material m) => m != null && m.IsKeywordEnabled(Keyword) && m.name.EndsWith(Suffix, StringComparison.Ordinal);
}
