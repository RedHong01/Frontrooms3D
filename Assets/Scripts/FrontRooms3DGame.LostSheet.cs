using System;
using System.Globalization;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// Lost-player help C, the game's half (Red 2026-11-12 21:26 PST "C+D"; 20_design.md section 8; MAP_GENERATION.md "Lost-player
/// help"): an evacuation plan of where you are, on a wall of the room a lost player is heading into. The map chooses the wall and
/// fills the input (FrontRoomsLostSheet, FrontRoomsMapWorld.LostSheet.cs), 游戏视觉 draws and hangs it (FrontRoomsEgressSheet.Hang),
/// FrontRoomsLostSheetDirector times it. This file feeds the director every frame of play from D's hooks
/// (FrontRooms3DGame.LostHelp.cs: the run's start, a new floor, the frame, the game's end):
/// - the switch: the profile's lostSheet, -lostSheet / -lostSheetOff in the Editor and a desktop player; under the harness only with
///   -autopilotLostSheet (its runs stay as they were);
/// - the frame: the lost watch's stage and walk, what holds the sheet back (not playing, the seal or the change, a close-up, a shot,
///   the Relay's warning, chase or door break, the player off the built map), the eye (BaseEye), the heading (the body's flat
///   velocity when walking, else the look), the player camera's viewport;
/// - SHEET lines and Event("sheet", ...) for every hang, move, seen, withdraw and re-hang;
/// - v2 (20_design.md section 10 item 3; Red 2026-12-09, all as recommended): a seen sheet goes into the phone's records on sight
///   (the director's SheetSeen, stored through the plan store path: FrontRooms3DGame.Phone.cs, PhoneStoreSeenSheet).
/// The same on desktop, iPhone, iPad and WebGL.
/// </summary>
public sealed partial class FrontRooms3DGame
{
    bool lostSheetOn;
    FrontRoomsLostSheetDirector sheetDirector;
    Vector3 sheetLastFeet;
    bool sheetLastSet;
    // The player camera's WorldToViewportPoint, made once per camera (no allocation per frame).
    Camera sheetViewCamera;
    Func<Vector3, Vector3> sheetViewport;

    /// <summary>C is on for this run (the profile's lostSheet, -lostSheet / -lostSheetOff, the harness's rule).</summary>
    public bool LostSheetOn => lostSheetOn;

    /// <summary>The live sheet's director (tools and tests), or null when C is off.</summary>
    public FrontRoomsLostSheetDirector SheetDirector => sheetDirector;

    // The run's start (LostHelpRunBegin): the switch, a fresh director on this run's map.
    void LostSheetRunBegin(FrontRoomsLevelProfile profile)
    {
        var asked = profile != null && profile.lostSheet;
        var harness = HarnessRunning;
#if UNITY_EDITOR || UNITY_STANDALONE
        var args = Environment.GetCommandLineArgs();
        if (Array.IndexOf(args, "-lostSheet") >= 0) asked = true;
        if (harness) asked = Array.IndexOf(args, "-autopilotLostSheet") >= 0;
        if (Array.IndexOf(args, "-lostSheetOff") >= 0) asked = false;
#else
        if (harness) asked = false;
#endif
        lostSheetOn = asked;
        sheetDirector?.Dispose();
        sheetDirector = null;
        sheetLastSet = false;
        if (lostSheetOn && map != null)
        {
            sheetDirector = new FrontRoomsLostSheetDirector(map, () => FrontRoomsWayCueDriver.Current != null ? FrontRoomsWayCueDriver.Current.Way : null, () => floor, relay)
            {
                Ignore = SheetIgnores,
                Log = what => Log("SHEET · " + FloorLabel(floor) + " (floor " + floor + ") · " + what),
                Event = what => Event("sheet", what),
                SheetSeen = PhoneStoreSeenSheet,
            };
        }
        Log("LOST · C (an evacuation plan of where you are) " + (lostSheetOn ? "on: a lost player finds a live plan on the wall of the room ahead, hung out of sight" : "off")
            + (harness ? " (harness: -autopilotLostSheet " + (lostSheetOn ? "given" : "not given") + ")" : ""));
    }

    // The player's and the Relay's own bodies never count as furniture or an occluder.
    bool SheetIgnores(Collider c)
    {
        if (c == null) return true;
        var t = c.transform;
        if (playerRoot != null && t.IsChildOf(playerRoot)) return true;
        return hunter != null && t.IsChildOf(hunter);
    }

    // A new floor (LostHelpFloorBegin): the live sheet and the seen ones forgotten (they went with the old floor's chunks).
    void LostSheetFloorBegin()
    {
        sheetDirector?.Forget();
        sheetLastSet = false;
    }

    // The game goes (LostHelpOff).
    void LostSheetOff()
    {
        sheetDirector?.Dispose();
        sheetDirector = null;
    }

    // What holds a hang or a move back now (null: nothing); the seen test runs whatever holds.
    string SheetHold()
    {
        if (phase != Phase.Playing) return "not playing";
        if (floorSwap != FloorSwap.None || map.ExitSealing) return "the seal or the change";
        if (FrontRoomsInspect.Active || InspectingNow) return "a close-up";
        if (rig != null && rig.InShot) return "a shot";
        if (glassShot != null && (glassShot.Active || glassShot.Blending)) return "the glass shot";
        if (relay != null && (relay.WarnStage > 0 || relay.State == HunterState.Chase || relay.State == HunterState.BreakDoor)) return "the Relay";
        if (!map.IsBuilt(map.CellOf(playerRoot.position))) return "the player is not on a built map cell";
        return null;
    }

    // Each frame of play (UpdateLostHelp, after the seal).
    void UpdateLostSheet(float dt)
    {
        if (sheetDirector == null || map == null || playerRoot == null) return;
        var w = FrontRoomsLostWatch.Current;
        var feet = playerRoot.position;
        var velocity = Vector3.zero;
        if (sheetLastSet && dt > 0f) velocity = (feet - sheetLastFeet) / dt;
        sheetLastFeet = feet;
        sheetLastSet = true;
        velocity.y = 0f;
        var eyePose = rig != null ? rig.BaseEye : new Pose(cam != null ? cam.transform.position : feet, cam != null ? cam.transform.rotation : Quaternion.identity);
        var look = eyePose.rotation * Vector3.forward;
        look.y = 0f;
        var heading = velocity.magnitude > FrontRoomsLostSheet.MovingSpeed ? velocity : look;
        if (cam != sheetViewCamera)
        {
            sheetViewCamera = cam;
            var c = cam;
            sheetViewport = c != null ? p => c.WorldToViewportPoint(p) : (Func<Vector3, Vector3>)null;
        }
        sheetDirector.Tick(new FrontRoomsLostSheetDirector.Frame
        {
            now = elapsed,
            stage = w != null && w.HasGoal ? w.Stage : 0,
            walked = w != null ? w.WalkedSinceProgress : 0f,
            hold = SheetHold(),
            eye = eyePose.position,
            heading = heading,
            player = map.CellOf(feet),
            viewport = cam != null && cam.isActiveAndEnabled ? sheetViewport : null,
        });
    }
}
