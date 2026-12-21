using System.Collections.Generic;
using System.IO;
using FrontRooms.Audio;
using UnityEditor;
using UnityEngine;

/// <summary>
/// Contract check between the game code and the built FMOD banks: every
/// event path and parameter the audio layer uses must exist in the banks.
/// Runs its own FMOD Studio system in the editor, so it needs no play mode.
///
/// Batch: Unity -batchmode -projectPath &lt;project&gt; -executeMethod FrontRoomsFmodVerify.RunBatch
/// </summary>
public static class FrontRoomsFmodVerify
{
    const string BankFolder = "FMOD/FrontRooms/Build/Desktop";

    static readonly Dictionary<string, string[]> Contract = new Dictionary<string, string[]>
    {
        { SoundIds.HumBed, new[] { SoundIds.Param.Tension, SoundIds.Param.Groan, SoundIds.Param.Zone } },
        { SoundIds.AirBed, new[] { SoundIds.Param.Zone } },
        { SoundIds.Fixture, new[] { SoundIds.Param.Level } },
        { SoundIds.Vent, new[] { SoundIds.Param.Zone, SoundIds.Param.Flow, SoundIds.Param.VentTake } },
        { SoundIds.AirHandler, new[] { SoundIds.Param.Zone } },
        { SoundIds.Pipe, new[] { SoundIds.Param.Zone } },
        { SoundIds.FixtureEvent, new[] { SoundIds.Param.FixtureEvent } },
        { SoundIds.DoorHandle, new string[0] },
        { SoundIds.DoorUnlatch, new string[0] },
        { SoundIds.DoorSwing, new[] { SoundIds.Param.AngularVelocity, SoundIds.Param.Openness } },
        { SoundIds.DoorStopLimit, new[] { SoundIds.Param.Impact } },
        { SoundIds.DoorLatchStrike, new[] { SoundIds.Param.Impact } },
        { SoundIds.DoorLocked, new string[0] },
        { SoundIds.DoorBlow, new[] { SoundIds.Param.Damage, SoundIds.Param.Stage, SoundIds.Param.DoorType, SoundIds.Param.Occlusion, SoundIds.Param.Behind } },
        { SoundIds.DoorBlowCrack, new[] { SoundIds.Param.Stage, SoundIds.Param.DoorType, SoundIds.Param.Occlusion, SoundIds.Param.Behind } },
        { SoundIds.DoorBreak, new[] { SoundIds.Param.Occlusion, SoundIds.Param.Behind } },
        { SoundIds.DoorBrokenGrind, new string[0] },
        { SoundIds.DoorExitChainTug, new string[0] },
        { SoundIds.DoorExitChainDrop, new string[0] },
        { SoundIds.DoorExitChainSlip, new string[0] },
        { SoundIds.DoorExitChainRun, new string[0] },
        { SoundIds.DoorExitChainSway, new string[0] },
        { SoundIds.DoorExitChainFloor, new string[0] },
        { SoundIds.DoorExitChainHaul, new string[0] },
        { SoundIds.DoorExitChainClink, new string[0] },
        { SoundIds.DoorExitCloser, new string[0] },
        { SoundIds.DoorEaseClick, new string[0] },
        { SoundIds.DoorFastSwing, new string[0] },
        { SoundIds.DoorSlamBang, new string[0] },
        { SoundIds.DoorNorthOpen, new string[0] },
        { SoundIds.NorthDoorLeak, new string[0] },
        { SoundIds.NorthDoorWhistle, new string[0] },
        { SoundIds.FarDoorSlam, new string[0] },
        { SoundIds.DoorStreamOpen, new[] { SoundIds.Param.Leaf } },
        { SoundIds.DoorStreamClose, new[] { SoundIds.Param.Leaf } },
        { SoundIds.DoorStreamLock, new string[0] },
        { SoundIds.DoorExitBar, new string[0] },
        { SoundIds.DoorExitClose, new[] { SoundIds.Param.Impact } },
        { SoundIds.HudKeyFlight, new string[0] },
        { SoundIds.HudKeyLand, new string[0] },
        { SoundIds.HudLockTug, new string[0] },
        { SoundIds.HudUnlockDrop, new string[0] },
        { SoundIds.HudBrokenBuild, new string[0] },
        { SoundIds.HudBrokenKnock, new string[0] },
        { SoundIds.LockKeyInsert, new string[0] },
        { SoundIds.LockKeyTurn, new string[0] },
        { SoundIds.LockBoltRetract, new string[0] },
        { SoundIds.LockKeyWithdraw, new string[0] },
        { SoundIds.LockKnobTurn, new string[0] },
        { SoundIds.LockKnobReturn, new string[0] },
        { SoundIds.PadlockKeyIn, new string[0] },
        { SoundIds.PadlockKeySeat, new string[0] },
        { SoundIds.PadlockKeyTurn, new string[0] },
        { SoundIds.PadlockRelease, new string[0] },
        { SoundIds.PadlockSwivel, new string[0] },
        { SoundIds.PadlockKnock, new string[0] },
        { SoundIds.PadlockTap, new string[0] },
        { SoundIds.AlarmFoilBell, new string[0] },
        { SoundIds.AlarmDoorHorn, new string[0] },
        { SoundIds.WindowStress, new[] { SoundIds.Param.Progress } },
        { SoundIds.WindowSashStrain, new[] { SoundIds.Param.Progress } },
        { SoundIds.WindowSashGive, new string[0] },
        { SoundIds.WindowSashRailLand, new string[0] },
        { SoundIds.WindowFoilMagnet, new string[0] },
        { SoundIds.WindowFoilBlock, new string[0] },
        { SoundIds.RelayWindowStep, new[] { SoundIds.Param.Occlusion, SoundIds.Param.PathGain, SoundIds.Param.Behind } },
        { SoundIds.RunMainsDrop, new string[0] },
        { SoundIds.RunTransferRelay, new string[0] },
        { SoundIds.RunReset, new string[0] },
        { SoundIds.WindowCrack, new string[0] },
        { SoundIds.WindowShatter, new string[0] },
        { SoundIds.Footstep, new[] { SoundIds.Param.Surface, SoundIds.Param.Gait, SoundIds.Param.Dampness } },
        { SoundIds.Cloth, new string[0] },
        { SoundIds.KeyPickup, new string[0] },
        { SoundIds.RelayFootstep, new[] { SoundIds.Param.RelayGait, SoundIds.Param.Occlusion, SoundIds.Param.Dampness, SoundIds.Param.PathGain, SoundIds.Param.Behind } },
        { SoundIds.RelayPresence, new[] { SoundIds.Param.Proximity, SoundIds.Param.Occlusion } },
        { SoundIds.RelayHum, new[] { SoundIds.Param.Occlusion, SoundIds.Param.PathGain, SoundIds.Param.Behind } },
        { SoundIds.RelayLockOn, new string[0] },
        { SoundIds.RelayLockOnShort, new string[0] },
        { SoundIds.RelayClicks, new string[0] },
        { SoundIds.RelayChaseStart, new[] { SoundIds.Param.ChaseCue, SoundIds.Param.Occlusion, SoundIds.Param.PathGain, SoundIds.Param.Behind } },
        { SoundIds.RelayChaseBed, new string[0] },
        { SoundIds.RelayWallDamage, new[] { SoundIds.Param.WallKind, SoundIds.Param.Occlusion, SoundIds.Param.PathGain } },
        { SoundIds.Breath, new[] { SoundIds.Param.Stamina } },
        { SoundIds.Heartbeat, new[] { SoundIds.Param.Arousal } },
        { SoundIds.Tinnitus, new string[0] },
        { SoundIds.MusicTitle, new string[0] },
        { SoundIds.ScreenTitleTV, new[] { SoundIds.Param.BeaconGain, SoundIds.Param.BeaconCutoff } },
        { SoundIds.ScreenWhine, new string[0] },
        { SoundIds.ScreenPowerOn, new string[0] },
        { SoundIds.ScreenPowerOff, new string[0] },
        { SoundIds.PhoneRaise, new string[0] },
        { SoundIds.PhoneLower, new string[0] },
        { SoundIds.PhoneKey, new string[0] },
        { SoundIds.PhoneReadOpen, new string[0] },
        { SoundIds.PhoneReadClose, new string[0] },
        { SoundIds.PhoneLowBattery, new string[0] },
        { SoundIds.PhoneDock, new string[0] },
        { SoundIds.PhoneChargerHum, new string[0] },
        { SoundIds.PhoneUnplug, new string[0] },
        { SoundIds.HideClosetShut, new string[0] },
        { SoundIds.HideClosetKnob, new string[0] },
        { SoundIds.HideClosetUnlatch, new string[0] },
        { SoundIds.HideClosetCreak, new[] { SoundIds.Param.Swing } },
        { SoundIds.HideClosetSettle, new string[0] },
        { SoundIds.HideSettle, new string[0] },
        { SoundIds.HideDeskKnock, new string[0] },
        { SoundIds.RelayHideYank, new string[0] },
        { SoundIds.RelayHideCrouch, new string[0] },
        { SoundIds.BallastStarve, new string[0] },
        { SoundIds.RelayCeilingBrush, new[] { SoundIds.Param.Occlusion, SoundIds.Param.PathGain, SoundIds.Param.Behind } },
        { SoundIds.RelayDoorSqueeze, new[] { SoundIds.Param.Occlusion, SoundIds.Param.PathGain, SoundIds.Param.Behind } },
        { SoundIds.RelayDoorLean, new[] { SoundIds.Param.Occlusion, SoundIds.Param.PathGain, SoundIds.Param.Behind } },
        { SoundIds.CaughtGrab, new[] { SoundIds.Param.Pulled } },
        { SoundIds.RelayChairShove, new[] { SoundIds.Param.Occlusion, SoundIds.Param.PathGain, SoundIds.Param.Behind } },
        { SoundIds.RelayPullGrab, new string[0] },
        { SoundIds.RelayPullHaul, new[] { SoundIds.Param.Spot } },
        { SoundIds.ChairRoll, new[] { SoundIds.Param.Speed } },
        { SoundIds.ChairCasters, new[] { SoundIds.Param.Impact } },
        { SoundIds.ChairBump, new[] { SoundIds.Param.Impact, SoundIds.Param.ChairHit } },
        { SoundIds.TurnPatch, new[] { SoundIds.Param.TurnStep, SoundIds.Param.Occlusion } },
        { SoundIds.TurnFar, new[] { SoundIds.Param.Amount, SoundIds.Param.Occlusion } },
        { SoundIds.TurnEdge, new[] { SoundIds.Param.Occlusion } },
        { SoundIds.PictureTurns, new[] { SoundIds.Param.Paper, SoundIds.Param.Colour, SoundIds.Param.Contact, SoundIds.Param.Still, SoundIds.Param.Height } },
        { SoundIds.OldSet, new[] { SoundIds.Param.Age } },
        { SoundIds.PaneCreak, new[] { SoundIds.Param.Bulge } },
        { SoundIds.PaneGroan, new[] { SoundIds.Param.Bulge } },
        { SoundIds.ChannelChange, new string[0] },
        { SoundIds.TerminalPowerOn, new string[0] },
        { SoundIds.TerminalDisk, new string[0] },
    };

    static readonly string[] Globals = { SoundIds.Param.Tension, SoundIds.Param.Zone, SoundIds.Param.Tier, SoundIds.Param.OldTube };
    static readonly string[] Buses = { SoundIds.BusAmbience, SoundIds.BusSfx, SoundIds.BusMusic, SoundIds.BusSubjective, SoundIds.BusScreen, SoundIds.BusPhone, SoundIds.BusReverb };

    [MenuItem("FrontRooms/Audio/Verify FMOD banks against code")]
    public static bool Verify()
    {
        var failures = new List<string>();
        FMOD.Studio.System.create(out var system);
        system.initialize(64, FMOD.Studio.INITFLAGS.NORMAL, FMOD.INITFLAGS.NORMAL, System.IntPtr.Zero);
        try
        {
            var folder = Path.GetFullPath(BankFolder);
            foreach (var bank in new[] { "Master.bank", "Master.strings.bank", "Ambience.bank", "SFX.bank", "Music.bank" })
            {
                var result = system.loadBankFile(Path.Combine(folder, bank), FMOD.Studio.LOAD_BANK_FLAGS.NORMAL, out _);
                if (result != FMOD.RESULT.OK) failures.Add("bank " + bank + ": " + result);
            }
            foreach (var pair in Contract)
            {
                if (system.getEvent(pair.Key, out var description) != FMOD.RESULT.OK) { failures.Add("missing event " + pair.Key); continue; }
                foreach (var parameter in pair.Value)
                    if (description.getParameterDescriptionByName(parameter, out _) != FMOD.RESULT.OK)
                        failures.Add("missing parameter " + parameter + " on " + pair.Key);
            }
            foreach (var parameter in Globals)
                if (system.getParameterDescriptionByName(parameter, out _) != FMOD.RESULT.OK) failures.Add("missing global parameter " + parameter);
            foreach (var bus in Buses)
                if (system.getBus(bus, out _) != FMOD.RESULT.OK) failures.Add("missing bus " + bus);
        }
        finally
        {
            system.release();
        }
        if (failures.Count == 0) Debug.Log("[FrontRoomsAudio] FMOD contract OK: " + Contract.Count + " events, " + Globals.Length + " globals, " + Buses.Length + " buses");
        else Debug.LogError("[FrontRoomsAudio] FMOD contract FAILED:\n" + string.Join("\n", failures));
        return failures.Count == 0;
    }

    public static void RunBatch()
    {
        EditorApplication.Exit(Verify() ? 0 : 1);
    }
}
