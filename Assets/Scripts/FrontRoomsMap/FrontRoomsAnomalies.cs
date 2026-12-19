using UnityEngine;

/// <summary>
/// The anomalies and small events (Red 2026-12-17 in 总控's chat, quoting the proposal, then 「就这么改」: "加异常和小事件。比如空办公室里
/// 座机响起（敌人也会被吸引过去）、还温的咖啡、CRT 里出现你自己的背影。每一种的含义要固定，符合你"一个信号一个意思"的原则。";
/// MAP_GENERATION.md "Anomalies: one sign, one meaning"). The game decides where and when (FrontRooms3DGame.Anomalies.cs); this is
/// the seam the looks and the sounds hang on. One meaning each, the same on every floor and platform:
/// - RingingPhone: a desk phone ringing in an empty office calls the Relay to that phone (a device call, id "phone:..."; the caught
///   card's PHONE RANG). The floor-1 set piece's phone rings the same way and calls nothing.
/// - WarmCoffee: a cup with steam: the last guard was here moments ago; his memo is here (floor 1's reception counter, by his note on
///   the reception's terminal; the desk of each B1..B6 terminal holding his memo). Deeper, no cups are warm: his trail ends.
/// - CrtBack: a terminal that shows you from behind: you have been here before (a loop marker, 总控 2026-12-17): an office terminal in
///   a room the player walked through, left and came back to while the lost watch says they are lost. Never the Relay's state, never
///   a direction, never near or far (rule 11; the screens' own "it is near" is W7's interference).
/// None of them looks like a warning (50_lamp_territory.md section 1 item 2): no lamp changes, no flicker, no dimming.
/// Looks: 游戏视觉's (屏幕干扰 session, 2026-12-17): FrontRoomsDeskPhoneRing (the handset's rattle, the line key's LED),
/// FrontRoomsCoffeeSteam (the steam), FrontRoomsBackFeed (the CRT's camera picture). Sounds: the sound line's, from their events
/// (FrontRoomsDeskPhoneRing.AnyRingBurst, FrontRoomsBackFeed.FeedChanged; briefs/sound.md 2026-12-17). Nothing here plays a sound or
/// reads the Relay.
/// </summary>
public static class FrontRoomsAnomalies
{
    public enum Kind { RingingPhone, WarmCoffee, CrtBack }

    /// <summary>
    /// The sound line sets this once its ring plays from FrontRoomsDeskPhoneRing.AnyRingBurst: then an office phone may ring out of
    /// sight (it is heard). Until then a phone that calls the Relay rings only where the player sees it ring
    /// (FrontRooms3DGame.Anomalies.cs), so its sign is never missed while its call goes out.
    /// </summary>
    public static bool RingHeard;

    /// <summary>How many of each were set off this launch (tools, the playtest's rows).</summary>
    public static int Rung { get; private set; }
    public static int Warmed { get; private set; }
    public static int BacksShown { get; private set; }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Rung = Warmed = BacksShown = 0;
    }

    internal static void CountRung() => Rung++;
    internal static void CountWarmed() => Warmed++;
    internal static void CountBack() => BacksShown++;

    /// <summary>A point in the camera's frustum.</summary>
    public static bool InFrustum(Camera camera, Vector3 point)
    {
        if (camera == null) return false;
        var v = camera.WorldToViewportPoint(point);
        return v.z > 0f && v.x > 0f && v.x < 1f && v.y > 0f && v.y < 1f;
    }
}
