using System.Globalization;
using System.Text;
using UnityEngine;

/// <summary>
/// The title stream's light gate and room tone: switches and shader globals (Lighting line; W/lighting/title/T1_title_audit.md
/// 5.1, 5.2, 5.4, 6). Red, 2026-12-04 23:19:30 in the Lighting chat: option A, land it. The title follows the maze's lighting
/// standard: the room behind each title door stays dark until its own lamps strike.
///   - THE GATE (_FR_StreamGateOn): lamp light stops at the title rooms' walls and passes only through open door openings (and the
///     dock's side gap); once the stream has ended, into and out of the start rooms only through the open start door.
///   - THE ROOM TONE (_FR_StreamToneOn): each title room's ambient follows its own live lamps (floor 0.3, the map's tints).
///   - THE FILL: while the stream's room tone is on, the stream holds the scene's directional fill "Soft ambient direction" off
///     through FrontRoomsFillHold, the one hold the map's room tone uses too (so nothing pops at Space).
///
/// Who does what: FrontRoomsRoomStream.LightGate (the stream's partial) computes the numbers from the stream's own fields;
/// FrontRoomsStreamLightDriver (a hidden DontDestroyOnLoad object made at AfterSceneLoad) ticks the live stream every LateUpdate;
/// this class holds the switches (the map's pattern: tools, then quality, else the platform default) and is the only writer of
/// FrontRooms/Surface's stream globals, each written only when its value changes. The interface with the shader (FrontRooms/
/// Surface, the game visual line's file; FRStreamGateVis, FRRoomTone's stream branch):
///   _FR_StreamGateOn, _FR_StreamToneOn  floats 0 / 1
///   _FR_StreamGate       (centre x, z of the first kept door line, room length 12, 1 while a stream is written)
///   _FR_StreamGateY      (lowest y -1.7, ceiling y 2.9, door opening half width 1.219 (the lining in), door head y 2.66)
///   _FR_StreamGateX      (box half width 5.75, rooms kept n, door sill y 0, 0)
///   _FR_StreamDoors[6]   door line k: (z, 0 shut / 1 open / 2 seam, 0, 0); line 0 the oldest room's rear seal, always shut
///   _FR_StreamGaps[5]    room i: (centre z from the room's entrance, half length signed by wall side, bottom y, top y)
///   _FR_StreamOutside    0 at the title, 1 once the stream has ended (the map, reached only through the open terminal door)
///   _FR_StreamTone[6]    room slot i: (fill 0..1, tint rgb)
///   _FR_StreamToneFloor  0.3 (FrontRoomsMapWorld.RoomToneFloor)
///
/// When: in Play mode, while a live stream stands and its lights have not been destroyed after the start door shut (the title,
/// then the start rooms until the game's 1.2 s fade has ended), on desktop, iPhone and iPad. WebGL players default to both off
/// (PlatformDefault): FrontRooms/Surface compiles the stream gate and tone out there with the wall rows (GLES3, WebGPU), so WebGL
/// keeps today's title and its fill and spends no CPU on it. Both switches are 0 before the first scene loads, with no live
/// stream, when the driver goes and on quit, so whatever renders next (the editor's views included) sees today's look.
/// Nothing here allocates per frame (Describe does, for tools). Nothing makes sound. ASCII only, no tuples, no reflection.
/// </summary>
public static class FrontRoomsStreamLight
{
    // ================================================================================================ switches (the map's pattern)

    /// <summary>Tools (A/B captures): -1 the game's choice (PlatformDefault), 0 off, 1 on. Wins over StreamGateForQuality.</summary>
    public static int StreamGateForTools = -1;
    /// <summary>Tools (A/B captures): -1 the game's choice (PlatformDefault), 0 off, 1 on. Wins over StreamToneForQuality.</summary>
    public static int StreamToneForTools = -1;
    /// <summary>A quality preset's say: -1 (the presets leave it) the game's choice (PlatformDefault), 0 off, 1 on. Tools win.</summary>
    public static int StreamGateForQuality = -1;
    /// <summary>A quality preset's say: -1 (the presets leave it) the game's choice (PlatformDefault), 0 off, 1 on. Tools win.</summary>
    public static int StreamToneForQuality = -1;

    /// <summary>The game's choice for both the stream gate and the stream room tone where neither tools nor a quality preset say:
    /// on for desktop, iPhone and iPad; off in WebGL players, where FrontRooms/Surface compiles both out (WebGL keeps today's
    /// title and its fill, and spends no CPU on them). The same rule as FrontRoomsMapWorld.WallRowsPlatformDefault.</summary>
    public static bool PlatformDefault
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return false;
#else
            return true;
#endif
        }
    }

    /// <summary>The stream gate wanted: tools, then quality, else PlatformDefault.</summary>
    public static bool StreamGateWanted => StreamGateForTools >= 0 ? StreamGateForTools > 0 : StreamGateForQuality >= 0 ? StreamGateForQuality > 0 : PlatformDefault;
    /// <summary>The stream room tone wanted: tools, then quality, else PlatformDefault.</summary>
    public static bool StreamToneWanted => StreamToneForTools >= 0 ? StreamToneForTools > 0 : StreamToneForQuality >= 0 ? StreamToneForQuality > 0 : PlatformDefault;

    /// <summary>
    /// Tools (A/B captures): sets StreamGateForTools and StreamToneForTools in one call (-1 the game's choice, 0 off, 1 on; other
    /// values are clamped to -1..1) and applies them now, in this call: the live stream's numbers recomputed and every global
    /// written again, the switches as asked (a switch reads 1 only while a live stream stands and its lights have not been
    /// destroyed after the start door shut), and the fill held off or let go with the tone. A capture may render right after.
    /// Returns the switches as written: bit 0 the gate, bit 1 the tone (0..3); -1 when nothing could be applied (not in Play mode,
    /// or no live stream: both switches are then 0, and the values stay for the next stream). Put the old values back the same way
    /// (StreamGateForTools / StreamToneForTools before the call; -1, -1 is the game's choice).
    /// </summary>
    public static int StreamLightForTools(int gate, int tone)
    {
        StreamGateForTools = Mathf.Clamp(gate, -1, 1);
        StreamToneForTools = Mathf.Clamp(tone, -1, 1);
        return ApplyNow();
    }

    /// <summary>A quality preset's say for both (StreamGateForQuality, StreamToneForQuality; -1 the presets leave it, 0 off, 1 on;
    /// clamped to -1..1), applied now as StreamLightForTools does; tools still win. Returns the switches as written (bit 0 the
    /// gate, bit 1 the tone), or -1 when nothing could be applied.</summary>
    public static int StreamLightForQuality(int gate, int tone)
    {
        StreamGateForQuality = Mathf.Clamp(gate, -1, 1);
        StreamToneForQuality = Mathf.Clamp(tone, -1, 1);
        return ApplyNow();
    }

    /// <summary>One line: the switches wanted (and why), the switches written, the driver, the fill hold and the live stream's
    /// rooms (sequence, family, tone fill and tint, side gap) and door lines (z, shut / open / seam). Tools and logs.</summary>
    public static string Describe()
    {
        var sb = new StringBuilder(768);
        sb.Append("stream light: wanted gate ").Append(StreamGateWanted ? 1 : 0).Append(" (tools ").Append(StreamGateForTools).Append(", quality ").Append(StreamGateForQuality)
          .Append("), tone ").Append(StreamToneWanted ? 1 : 0).Append(" (tools ").Append(StreamToneForTools).Append(", quality ").Append(StreamToneForQuality)
          .Append("), platform default ").Append(PlatformDefault ? 1 : 0);
        sb.Append(" | written gate ").Append(Written(gateOnSet)).Append(" tone ").Append(Written(toneOnSet));
        sb.Append(" | driver ").Append(FrontRoomsStreamLightDriver.Up ? "up" : "none");
        sb.Append(" | fill ").Append(FrontRoomsFillHold.Describe());
        var stream = FrontRoomsStreamLightDriver.Current;
        sb.Append(" | ").Append(stream != null ? stream.LightGateDescribe() : "no live stream");
        return sb.ToString();
    }

    static string Written(float v) => v < 0f ? "?" : v > .5f ? "1" : "0";

    // Tools: every global written again now (the caches forgotten), then the driver's step at once.
    static int ApplyNow()
    {
        if (!Application.isPlaying) return -1;
        ForgetWritten();
        var stream = FrontRoomsStreamLightDriver.TickNow();
        if (stream == null) return -1;
        return (gateOnSet > .5f ? 1 : 0) | (toneOnSet > .5f ? 2 : 0);
    }

    // ================================================================================================ the shader's globals

    /// <summary>The shader's array lengths: door lines (rooms kept + 1), rooms kept (gaps), tone slots.</summary>
    public const int DoorLines = 6, RoomSlots = 5, ToneSlots = 6;

    static readonly int GateOnId = Shader.PropertyToID("_FR_StreamGateOn");
    static readonly int ToneOnId = Shader.PropertyToID("_FR_StreamToneOn");
    static readonly int GateId = Shader.PropertyToID("_FR_StreamGate");
    static readonly int GateYId = Shader.PropertyToID("_FR_StreamGateY");
    static readonly int GateXId = Shader.PropertyToID("_FR_StreamGateX");
    static readonly int DoorsId = Shader.PropertyToID("_FR_StreamDoors");
    static readonly int GapsId = Shader.PropertyToID("_FR_StreamGaps");
    static readonly int OutsideId = Shader.PropertyToID("_FR_StreamOutside");
    static readonly int ToneId = Shader.PropertyToID("_FR_StreamTone");
    static readonly int ToneFloorId = Shader.PropertyToID("_FR_StreamToneFloor");

    // What the shader holds now, as last written here (-1 / NaN: unknown, the next write goes through). Only this class writes
    // these globals; a tool that writes one directly should call StreamLightForTools afterwards (it forgets the caches).
    static readonly Vector4 Unknown = new Vector4(float.NaN, float.NaN, float.NaN, float.NaN);
    static float gateOnSet = -1f, toneOnSet = -1f;
    static Vector4 gateSet = Unknown, gateYSet = Unknown, gateXSet = Unknown;
    static float outsideSet = float.NaN, floorSet = float.NaN;
    static readonly Vector4[] doorsSet = Unknowns(DoorLines);
    static readonly Vector4[] gapsSet = Unknowns(RoomSlots);
    static readonly Vector4[] tonesSet = Unknowns(ToneSlots);

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        // Fast Enter Play Mode keeps statics: every Play session starts with nothing known as written. The tools' and quality
        // values stay, as the map's do.
        ForgetWritten();
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.BeforeSceneLoad)]
    static void Boot()
    {
        // A 1 left over from an earlier Play session (the globals outlive it in the editor) never reaches the title.
        WriteSwitches(false, false);
        ClearData();
        Application.quitting -= Quitting;
        Application.quitting += Quitting;
    }

    static void Quitting()
    {
        FrontRoomsStreamLightDriver.LetGo();
        ForgetWritten();
        WriteSwitches(false, false);
        ClearData();
    }

    static void ForgetWritten()
    {
        gateOnSet = toneOnSet = -1f;
        gateSet = gateYSet = gateXSet = Unknown;
        outsideSet = floorSet = float.NaN;
        for (var i = 0; i < doorsSet.Length; i++) doorsSet[i] = Unknown;
        for (var i = 0; i < gapsSet.Length; i++) gapsSet[i] = Unknown;
        for (var i = 0; i < tonesSet.Length; i++) tonesSet[i] = Unknown;
    }

    static Vector4[] Unknowns(int n)
    {
        var a = new Vector4[n];
        for (var i = 0; i < n; i++) a[i] = Unknown;
        return a;
    }

    /// <summary>The two switches, each written only when it changes. The data must be written first (WriteData): a switch never
    /// reads 1 over globals that do not describe the live stream.</summary>
    internal static void WriteSwitches(bool gate, bool tone)
    {
        var g = gate ? 1f : 0f;
        var t = tone ? 1f : 0f;
        if (g != gateOnSet) { gateOnSet = g; Shader.SetGlobalFloat(GateOnId, g); }
        if (t != toneOnSet) { toneOnSet = t; Shader.SetGlobalFloat(ToneOnId, t); }
    }

    /// <summary>The stream's numbers (FrontRoomsRoomStream.LightGate), each global written only when it changes. The arrays are
    /// the shader's lengths (DoorLines, RoomSlots, ToneSlots): Unity fixes a global array's length at its first write.</summary>
    internal static void WriteData(Vector4 gate, Vector4 gateY, Vector4 gateX, Vector4[] doors, Vector4[] gaps, float outside, Vector4[] tones, float toneFloor)
    {
        if (Differs(gate, gateSet)) { gateSet = gate; Shader.SetGlobalVector(GateId, gate); }
        if (Differs(gateY, gateYSet)) { gateYSet = gateY; Shader.SetGlobalVector(GateYId, gateY); }
        if (Differs(gateX, gateXSet)) { gateXSet = gateX; Shader.SetGlobalVector(GateXId, gateX); }
        if (CopyIfChanged(doors, doorsSet)) Shader.SetGlobalVectorArray(DoorsId, doorsSet);
        if (CopyIfChanged(gaps, gapsSet)) Shader.SetGlobalVectorArray(GapsId, gapsSet);
        if (outside != outsideSet) { outsideSet = outside; Shader.SetGlobalFloat(OutsideId, outside); }
        if (CopyIfChanged(tones, tonesSet)) Shader.SetGlobalVectorArray(ToneId, tonesSet);
        if (toneFloor != floorSet) { floorSet = toneFloor; Shader.SetGlobalFloat(ToneFloorId, toneFloor); }
    }

    /// <summary>No stream described: _FR_StreamGate's w 0 (nothing is inside any box). The other globals stay as they were (the
    /// switches decide whether anything reads them).</summary>
    internal static void ClearData()
    {
        if (!Differs(Vector4.zero, gateSet)) return;
        gateSet = Vector4.zero;
        Shader.SetGlobalVector(GateId, Vector4.zero);
    }

    /// <summary>The switches as written last (-1 unknown, 0, 1).</summary>
    internal static float WrittenGate => gateOnSet;
    internal static float WrittenTone => toneOnSet;

    // Exact compares (NaN, the unknown, always differs).
    static bool Differs(Vector4 a, Vector4 b) => a.x != b.x || a.y != b.y || a.z != b.z || a.w != b.w;

    static bool CopyIfChanged(Vector4[] source, Vector4[] cache)
    {
        var changed = false;
        var n = source.Length < cache.Length ? source.Length : cache.Length;
        for (var i = 0; i < n; i++)
        {
            if (!Differs(source[i], cache[i])) continue;
            cache[i] = source[i];
            changed = true;
        }
        return changed;
    }

    internal static string F(float v, string format) => v.ToString(format, CultureInfo.InvariantCulture);
}
