using System;
using UnityEngine;

/// <summary>
/// The hand-off close-up's slot (20_design D11; structures_assets/kits/player_phone/research/closeup/map_ask_corrected.md): a
/// close-up handed over by code, not aimed (the charging set's take, 40 beat 3.3). The level line's entry fills
/// <see cref="Queue"/> at run start (FrontRooms3DGame.HandOff.cs, QueueHandOff) and clears it at teardown;
/// FrontRoomsPhoneSetShot calls it at the take. Null (no entry in this build) = every take stays plain.
///
/// The contract, Queue(target, answer):
/// - false = refused now: nothing is queued and answer is never called;
/// - true = queued: answer is then called exactly once, answer(true) when the game's C5b commit opened the close-up
///   (BeginInspect: Phase.Inspect, the world paused), answer(false) when that commit refused it (this frame's Relay tick, a
///   catch, a rig shot) or the target is gone, or at teardown. It comes at the next C5b, which for a take inside UpdateAim is
///   the same frame, after this frame's Relay tick.
/// </summary>
public static class FrontRoomsInspectHandOff
{
    /// <summary>The entry (the level line's QueueHandOff); null until it is in the build and a run has started.</summary>
    public static Func<FrontRoomsInspectable, Action<bool>, bool> Queue;

    /// <summary>An entry is there to queue into.</summary>
    public static bool Ready => Queue != null;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics() => Queue = null;
}
