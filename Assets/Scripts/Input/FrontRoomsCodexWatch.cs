using System;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// The codex's own five rules (交互设计, 2026-12-17; FrontRoomsCodex), each learned from something the player lived through.
/// The other three are learned where their events live: a Run! room's trip, the first hide, the Relay going to a ringing phone
/// (each of those lines calls FrontRoomsCodex.Learn).
/// - IT COMES TO SOUND: a noise of the player's reached the Relay and the player then saw it come (within 12 s). (A catch whose
///   call came from a noise of theirs teaches it too: FrontRoomsCodexLines.Caught learns it before the caught card is laid, and
///   the card's alarm log names it.)
/// - WHERE THE WALLS ARE TORN, IT HAS BEEN. BARE WALLS HAVE NOTHING LEFT FOR YOU (CS6, 2026-12-19; its words and signs
///   2026-12-20, systems.json A115): the player saw a wall that came down where it lingered, or walked into a room stripped
///   while they were away (LookAtWalls). Until then the lamps taught it (WHERE THE LIGHTS ARE OUT); Red, 12-19:
///   「暗电路交给 W1 的痕迹」, then 「确认 (c)，关掉 territoryShed」.
/// - CLOSE DOORS BEHIND YOU: a shut door held it and the player knew: they held the door against it, or saw it stop to open one.
/// - WHEN THE LIGHTS FLICKER, IT IS NEAR (TW11): the lamp over the player flickered because of it, and within 12 s it was in their
///   sight (on floor 1 the set piece's staged one counts).
/// - IN THE GRAY, THE WALL ARROWS POINT TO IT, NOT THE WAY OUT (TW13): they stood a second in its black and white with the paper's
///   arrows round them pointing at it.
/// Rule 11: the Relay is read here only to learn a rule once. Nothing shows at the moment: the codex holds the rule until the
/// next landing or the caught card names it (TR15, FrontRoomsCodexLines); from then on the phone's RULES page has it.
/// Made at each map run's start (FrontRooms3DGame.MapRunStarted), gone at its end.
/// </summary>
[AddComponentMenu("")]
public sealed class FrontRoomsCodexWatch : MonoBehaviour
{
    /// <summary>How long after a noise it took the player has to see it come for IT COMES TO SOUND.</summary>
    public const float HeardThenSeenSeconds = 12f;
    /// <summary>How often the walls are looked at for rule 2 (s).</summary>
    const float WallsEverySeconds = .25f;
    /// <summary>A lamp flickered when its light fell under this share of its own; how long the gray has to hold (s).</summary>
    const float FlickerUnder = .7f, GraySeconds = 1f;

    static FrontRoomsCodexWatch current;

    FrontRoomsMapWorld map;
    FrontRoomsMapHunter relay;
    float heardAt = -100f, wallsNext;
    GridCoord lookedIn = new GridCoord(int.MinValue, int.MinValue);     // the player's cell when the room was last asked
    float grayNext, grayFor, flickeredAt = -100f;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Hook()
    {
        // Enter Play Mode without a domain reload keeps static handlers: take them off before adding them.
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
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

    // Rule 2's two signs, looked for until it is learned, and only where something really came off: Level 0's wallpaper, the
    // Office's paint. Walls only: nothing here reads the Relay (rule 11).
    void LookAtWalls()
    {
        if (Time.time < wallsNext || FrontRoomsCodex.Known(FrontRoomsRule.DarknessWhereItWas)) return;
        wallsNext = Time.time + WallsEverySeconds;
        if (SawWallDown() || InStrippedRoom()) FrontRoomsCodex.Learn(FrontRoomsRule.DarknessWhereItWas);
    }

    // A wall that came down, by its own test of being seen: within 20 m, ahead, a clear line that the S3 seal does not block.
    static bool SawWallDown()
    {
        var damage = FrontRoomsWallDamage.Current;
        if (damage == null) return false;
        for (var i = 0; i < damage.Walls; i++)
            if (damage.SeenForTools(i)) return true;
        return false;
    }

    // Asked when the player's cell changes. A room of another zone has a level too, but keeps its walls.
    bool InStrippedRoom()
    {
        var rooms = FrontRoomsWallDamageAreas.Current;
        if (rooms == null || map == null || map.Player == null) return false;
        var cell = map.CellOf(map.Player.position);
        if (cell == lookedIn) return false;
        lookedIn = cell;
        if (rooms.LevelAt(cell) == 0) return false;
        var theme = map.ZoneOf(cell).theme;
        return theme == ZoneTheme.Level0 || theme == ZoneTheme.Office;
    }

    // TW11 and TW13: the two signs of the black and white round the Relay (FrontRoomsWarnLook), looked for until both are learned. As
    // above, the Relay is read only to learn a rule once (rule 11).
    void LookAtGray()
    {
        if (Time.time < grayNext || (FrontRoomsCodex.Known(FrontRoomsRule.FlickerMeansNear) && FrontRoomsCodex.Known(FrontRoomsRule.GrayArrowsPointToIt))) return;
        grayNext = Time.time + WallsEverySeconds;
        var look = FrontRoomsWarnLook.Current;
        if (look == null || map == null || map.Player == null) return;
        var cell = map.CellOf(map.Player.position);
        if (look.Lamp(cell, out var light, out _, out _) && light < FlickerUnder) flickeredAt = Time.time;
        if (Time.time - flickeredAt <= HeardThenSeenSeconds && RelayInSight()) FrontRoomsCodex.Learn(FrontRoomsRule.FlickerMeansNear);
        var arrows = FrontRoomsWayCueDriver.Current;
        grayFor = look.Grey(cell) && arrows != null && arrows.TowardOf(cell, out _) && ArrowsOnWalls(cell) ? grayFor + WallsEverySeconds : 0f;
        if (grayFor >= GraySeconds) FrontRoomsCodex.Learn(FrontRoomsRule.GrayArrowsPointToIt);
    }

    // The Relay; before it is out, floor 1's staged one, by the set piece's own line of sight (whichever way the player looks).
    bool RelayInSight() => relay.Released ? relay.PlayerPerceivesRelay
        : FrontRooms3DGame.WarnStagedNow && FrontRooms3DGame.SetPieceSightClear(FrontRooms3DGame.WarnPositionNow, map.Player.position + Vector3.up * ModuleUnits.PlayerEye);

    // Only printed paper carries arrows: not the Office's paint, not a room stripped bare.
    bool ArrowsOnWalls(GridCoord cell)
    {
        var paper = map.WallPaperOf(cell);
        if (paper == null || !paper.IsKeywordEnabled("_FR_PRINT")) return false;
        var rooms = FrontRoomsWallDamageAreas.Current;
        return rooms == null || rooms.LevelAt(cell) < FrontRoomsWallDamageAreas.Share.Length - 1;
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
        LookAtWalls();
        LookAtGray();
    }
}
