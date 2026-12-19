using System;
using UnityEngine;

/// <summary>
/// The codex's own three rules (交互设计, 2026-12-17; FrontRoomsCodex), each learned from something the player lived through.
/// The other three are learned where their events live: a Run! room's trip, the first hide, the Relay going to a ringing phone
/// (each of those lines calls FrontRoomsCodex.Learn).
/// - IT COMES TO SOUND: a noise of the player's reached the Relay and the player then saw it come (within 12 s). (A catch whose
///   call came from a noise of theirs teaches it too: FrontRoomsCodexLines.Caught learns it before the caught card is laid, and
///   the card's alarm log names it.)
/// - WHERE THE LIGHTS ARE OUT, IT HAS BEEN: lamps it darkened by lingering went dark in the player's sight.
/// - CLOSE DOORS BEHIND YOU: a shut door held it and the player knew: they held the door against it, or saw it stop to open one.
/// Rule 11: the Relay is read here only to learn a rule once. Nothing shows at the moment: the codex holds the rule until the
/// next landing or the caught card names it (TR15, FrontRoomsCodexLines); from then on the phone's RULES page has it.
/// Made at each map run's start (FrontRooms3DGame.MapRunStarted), gone at its end.
/// </summary>
[AddComponentMenu("")]
public sealed class FrontRoomsCodexWatch : MonoBehaviour
{
    /// <summary>How long after a noise it took the player has to see it come for IT COMES TO SOUND.</summary>
    public const float HeardThenSeenSeconds = 12f;

    static FrontRoomsCodexWatch current;

    FrontRoomsMapWorld map;
    FrontRoomsMapHunter relay;
    float heardAt = -100f;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Hook()
    {
        // Enter Play Mode without a domain reload keeps static handlers: take them off before adding them.
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
        FrontRoomsTerritoryLamps.CircuitShed -= OnShed;
        FrontRoomsTerritoryLamps.CircuitShed += OnShed;
    }

    static void OnRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter)
    {
        OnRunEnded();
        if (world == null || hunter == null) return;
        var go = new GameObject("Codex watch");
        current = go.AddComponent<FrontRoomsCodexWatch>();
        current.Bind(world, hunter);
    }

    static void OnRunEnded()
    {
        if (current == null) return;
        var w = current;
        current = null;
        w.Unbind();
        Destroy(w.gameObject);
    }

    // A circuit it darkened by lingering went dark with a lamp of it in the player's sight.
    static void OnShed(FrontRoomsTerritoryLamps.CircuitInfo info)
    {
        if (info.inView && info.lamps > 0) FrontRoomsCodex.Learn(FrontRoomsRule.DarknessWhereItWas);
    }

    void Bind(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter)
    {
        map = world;
        relay = hunter;
        relay.StateChanged += OnState;
        map.DoorHeldAgainstRelay += OnDoorHeld;
#if FRONTROOMS_RELAY_V2
        relay.RelayDoorOpened += OnRelayOpened;
#endif
    }

    void Unbind()
    {
        if (relay != null)
        {
            relay.StateChanged -= OnState;
#if FRONTROOMS_RELAY_V2
            relay.RelayDoorOpened -= OnRelayOpened;
#endif
        }
        if (map != null) map.DoorHeldAgainstRelay -= OnDoorHeld;
        relay = null;
        map = null;
    }

    void OnDestroy()
    {
        Unbind();
        if (current == this) current = null;
    }

    // A noise it took: it turned to hunt toward it (RELAY 7: a heard link, new, re-targeted or repeated).
    void OnState(HunterState state)
    {
#if FRONTROOMS_RELAY_V2
        if (state != HunterState.Hunt || relay == null) return;
        var heard = relay.LastHeard;
        if (heard == FrontRoomsRelayHeard.Linked || heard == FrontRoomsRelayHeard.Retargeted || heard == FrontRoomsRelayHeard.Repeat
            || heard == FrontRoomsRelayHeard.RepeatHeld)
            heardAt = Time.time;
#endif
    }

    void OnDoorHeld(FrontRoomsMapWorld.Door door) => FrontRoomsCodex.Learn(FrontRoomsRule.CloseDoors);

#if FRONTROOMS_RELAY_V2
    // It stopped to open a shut door (the latch and its 1.0 s push) where the player could see it.
    void OnRelayOpened(Vector3 at)
    {
        if (relay != null && relay.PlayerSeesRelay) FrontRoomsCodex.Learn(FrontRoomsRule.CloseDoors);
    }
#endif

    void Update()
    {
        if (relay == null) return;
        if (heardAt > -50f && Time.time - heardAt <= HeardThenSeenSeconds && relay.PlayerPerceivesRelay)
        {
            heardAt = -100f;
            FrontRoomsCodex.Learn(FrontRoomsRule.ComesToSound);
        }
    }
}
