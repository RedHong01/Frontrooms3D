using UnityEngine;

/// <summary>
/// The game's camera rig, for the game visual line's rig shots that start outside the game's own code (the guard's phone's take
/// shot, FrontRoomsPhoneTakeShot; structures_assets/phone_take_shot/design.md sections 3 and 8). The level line's game fills it
/// once its rig is attached and clears it at teardown (their L1, the FrontRoomsInspectHandOff.Queue precedent):
///   FrontRooms3DGame.cs, after FrontRoomsInspectHandOff.Queue = QueueHandOff;   FrontRoomsRigSlot.Rig = rig;
///   FrontRooms3DGame.HandOff.cs, HandOffOff():   if (FrontRoomsRigSlot.Rig == rig) FrontRoomsRigSlot.Rig = null;
/// Null (no game, before that line lands, after a teardown) = no shot: the take stays the plain one. A shot on this rig is the
/// game's like any other (its locks, its HUD fade, its input and Relay cancels, its pause), and gameplay still reads BaseEye only.
/// </summary>
public static class FrontRoomsRigSlot
{
    /// <summary>The rig of the run that is on, or null.</summary>
    public static FrontRoomsCameraRig Rig;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics() => Rig = null;
}
