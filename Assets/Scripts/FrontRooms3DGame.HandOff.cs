using System;

// 游戏视觉's hand-off close-up (FrontRoomsInspectHandOff.Queue): a close-up handed over by code, not aimed (the charging set's take,
// 40 beat 3.3). Checked at the call with every close-up gate (C4), committed at C5b with this frame's Relay state like an aimed E.
// Their spec: W/structures_assets/kits/player_phone/research/closeup/map_ask_corrected.md (D11 item 1; 系统设计 12-04 14:19).
public sealed partial class FrontRooms3DGame
{
    FrontRoomsInspectable pendingHandOff;
    Action<bool> pendingHandOffAnswer;

    /// <summary>False = refused now (nothing queued; answer is never called). True = queued: answer(true) once BeginInspect opened
    /// it, answer(false) if the commit refused it or the target is gone; exactly once, at the next C5b (this frame's for a take
    /// in UpdateAim), or false at teardown.</summary>
    bool QueueHandOff(FrontRoomsInspectable t, Action<bool> answer)
    {
        // Busy = an answer still owed (a plain delegate, so a destroyed target never frees the slot unanswered).
        if (t == null || answer == null || pendingHandOffAnswer != null) return false;
        // A presented key (BeginKeyPickup) ticks only in Playing: the pause would hold it in the air.
        if (doorShot != null && doorShot.KeyClock >= 0f) return false;
        if (!CanShowInspect(t) || !CanPressInspect()) return false;
        pendingHandOff = t;
        pendingHandOffAnswer = answer;
        return true;
    }

    /// <summary>C5b, before an aimed E's commit: one close-up a frame (an aimed E pending in the same frame is then dropped by
    /// CanShowInspect's phase check, not deferred).</summary>
    void CommitHandOff()
    {
        if (pendingHandOffAnswer == null) return;
        var t = pendingHandOff;
        var answer = pendingHandOffAnswer;
        pendingHandOff = null;
        pendingHandOffAnswer = null;
        var opened = false;
        // CanShowInspect's t != null also refuses a target destroyed since the call: the answer still comes.
        if (CanShowInspect(t) && CanPressInspect())
        {
            BeginInspect(t);
            opened = InspectingNow && FrontRoomsInspect.Current == t;
        }
        answer(opened);
    }

    /// <summary>Teardown (OnDestroy, after PhoneRunOff): a queued hand-off is answered false, so nothing is filed; the slot is
    /// cleared if it is ours.</summary>
    void HandOffOff()
    {
        var answer = pendingHandOffAnswer;
        pendingHandOff = null;
        pendingHandOffAnswer = null;
        answer?.Invoke(false);
        if (FrontRoomsInspectHandOff.Queue != null && FrontRoomsInspectHandOff.Queue.Target == (object)this) FrontRoomsInspectHandOff.Queue = null;
        if (FrontRoomsRigSlot.Rig == rig) FrontRoomsRigSlot.Rig = null;
    }
}
