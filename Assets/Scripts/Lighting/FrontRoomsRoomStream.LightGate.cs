using System.Collections.Generic;
using System.Text;
using UnityEngine;

/// <summary>
/// The title stream's light gate and room tone, computed from this stream's own state (Lighting line;
/// W/lighting/title/T1_title_audit.md 5.1, 5.2, 5.4, 6). Red, 2026-12-04 23:19:30 in the Lighting chat: option A, land it. The
/// title follows the maze's lighting standard: the room behind each title door stays dark until its own lamps strike. This is the
/// production port of the clone prototype's writer (W/lighting/title/proto, FrontRoomsStreamGateProto 95bd3d68, reflection) whose
/// numbers rendered the approved frames: the same computations, reading this stream's fields directly (LightGateCompute names
/// each one) and never changing any of them. FrontRoomsStreamLight writes the numbers to FrontRooms/Surface's globals and holds
/// the switches; FrontRoomsStreamLightDriver calls LightGateTick on the live stream every LateUpdate.
///
/// The title's rooms are axis-aligned 12 m boxes in a line along +z joined by door openings, so the shader needs only:
///   - the box: centre x, the first kept door line's z, the room length, the lowest floor (the pool's deep basins, the dock's
///     well), the ceiling, the side walls' centre lines (x +-5.75), the rooms kept (oldest first, at most 5);
///   - the door lines: line 0 the oldest room's rear seal (always shut), line k the far door of room k - 1: shut, open (off its
///     latch: opening, open, closing, part way or broken) or a seam (the Run! head's far door: no wall);
///   - the opening (half width 1.2 + the 0.019 lining, head 2.66, sill 0) and the dock's side gap under its coiling door;
///   - outside: 0 at the title (nothing past either end), 1 once the stream has ended (the map, through the terminal door only);
///   - per room, its tone: fill = live output / steady output over the room's own lamps (a dead, off, waiting or dimmed lamp
///     counts 0; followers such as the pool boxes' bounces are not lamp channels; lamps outside the side walls such as the dock's
///     sodium heads are left out; the Run! head and tail share one fill) and its tint (the map's statics, one source).
/// The stream's light ends when its lights are destroyed after the start door has shut for good (the game's 1.2 s fade, then
/// Destroy): from then on both switches are 0 and the stream lets the fill go (the map still holds it while it runs).
///
/// Private members of FrontRoomsRoomStream read here, never written (the visual line's condition: a rename on its side is a known break;
/// their landing carries the one-line fix with Lighting's OK). Lines as in main 2ce6b4e6 / TitleRooms 0addbba0:
///   pool (RoomSlot[], :243); RoomSlot (nested class, :105) fields root :107, sequence :127, startZ :129, endZ :130,
///   doorProgress :131, doorOpening :132, doorOpen :133, doorClosing :136, doorBroken :149, roomLights :153,
///   lightBaseIntensity :154, lightWasEnabled :155, family :197, vignette :198, seamOpen :217; centerX :248; initialized :258;
///   frozen :265, terminalSequence :266, terminalLocked :267; diffuseCoefficient :98; consts DoorWidth :19, DoorHeadBottom :32,
///   DoorLiningThickness :33; static stationFaceStream :1482 (set by Initialize :385, cleared by OnDestroy, TitleRooms :1294).
///   Public: RoomWidth, RoomHeight, RoomLength, MaxRooms, RoomCount, TitleFamily; FrontRoomsTitleVignettes.DockWell, DockDoorZ,
///   DockDoorHalf, PoolDeepFloor; FrontRoomsMapWorld.RoomToneFloor, RoomToneTint0, RoomToneTint1.
///
/// The air (FrontRoomsAir, Lighting; Red 2026-12-05 08:13: the air in the title's rooms too) reads the kept rooms' Lights through
/// LightGateLampsForAir: roomLights of the last computation's rooms, read only, as everything above.
///
/// No Unity message is added here (this class has its own, TitleRooms' OnDestroy; a second one would not compile). Nothing
/// allocates per frame (LightGateDescribe does, for tools). Nothing makes sound. ASCII only, no tuples, no reflection.
/// </summary>
public sealed partial class FrontRoomsRoomStream
{
    // ------------------------------------------------------------------------------------------------ geometry (this stream's build)
    // The box's half width: the side walls are WallThickness boxes centred on x +-RoomWidth / 2 (BuildRoom), inner faces 5.62,
    // outer 5.88; a nudged surface is never within 0.08 m of 5.75.
    const float LightGateHalfX = RoomWidth * .5f;
    // The box's bottom: the deepest title floor (the pool's deep basin floor -1.57, the dock's well -1.20) less a margin: -1.70.
    const float LightGateLowestY = (FrontRoomsTitleVignettes.PoolDeepFloor < FrontRoomsTitleVignettes.DockWell
        ? FrontRoomsTitleVignettes.PoolDeepFloor : FrontRoomsTitleVignettes.DockWell) - .13f;
    // Every stream door stands on the floor at y 0 (rooms at y 0, Initialize): the sill. The dock's gap runs up to y 0 (the
    // coiling door's bar, 1.2 m over the well floor).
    const float LightGateSillY = 0f, LightGateDockGapTop = 0f;

    // ------------------------------------------------------------------------------------------------ the last computation
    readonly RoomSlot[] lgRooms = new RoomSlot[MaxRooms];        // the kept rooms, oldest first
    readonly int[] lgSlot = new int[MaxRooms];                   // their pool index
    readonly float[] lgLive = new float[MaxRooms];               // live output of each kept room's own lamps
    readonly float[] lgSteady = new float[MaxRooms];             // their steady output
    readonly int[] lgLamps = new int[MaxRooms];                  // how many lamps count
    readonly Vector4[] lgDoors = new Vector4[FrontRoomsStreamLight.DoorLines];
    readonly Vector4[] lgGaps = new Vector4[FrontRoomsStreamLight.RoomSlots];
    readonly Vector4[] lgTones = new Vector4[FrontRoomsStreamLight.ToneSlots];
    // Per pool slot, per lamp channel: the Light last tested and whether it stands within the side walls. A Light's x never
    // changes (rooms only move along z; a vignette rides its slot at local zero), so each Light is tested once.
    readonly Light[][] lgLampRef = new Light[MaxRooms][];
    readonly bool[][] lgLampIn = new bool[MaxRooms][];
    Vector4 lgGate, lgGateY, lgGateX;
    float lgOutside, lgFloor;
    int lgRoomCount, lgAlive, lgBreakAfter = int.MinValue;
    bool lgComputed, lgLightsGone;

    /// <summary>The stream Initialize ran on last and that is not destroyed, once initialized; else null: the driver's lookup,
    /// a static read (stationFaceStream: set by Initialize, cleared by OnDestroy in TitleRooms).</summary>
    internal static FrontRoomsRoomStream LightGateLive => stationFaceStream != null && stationFaceStream.initialized ? stationFaceStream : null;

    /// <summary>
    /// The driver's step for the live stream (LateUpdate, Play mode). The switches wanted (FrontRoomsStreamLight: tools, then
    /// quality, else the platform default); with either wanted, the numbers from this frame's state, the globals that changed, the
    /// switches (each 1 only while wanted, a room stands and the stream's lights have not been destroyed after the start door
    /// shut), and the fill: held off through FrontRoomsFillHold while the tone is written 1, let go when it is written 0.
    /// </summary>
    internal void LightGateTick()
    {
        var gateWanted = FrontRoomsStreamLight.StreamGateWanted;
        var toneWanted = FrontRoomsStreamLight.StreamToneWanted;
        var gate = false;
        var tone = false;
        if (Application.isPlaying && initialized && (gateWanted || toneWanted))
        {
            LightGateCompute();
            var lit = lgRoomCount > 0 && !lgLightsGone;
            gate = gateWanted && lit;
            tone = toneWanted && lit;
            // The tone needs the box as well (FRStreamRoomOf), so both switch on over the whole set.
            if (gate || tone) FrontRoomsStreamLight.WriteData(lgGate, lgGateY, lgGateX, lgDoors, lgGaps, lgOutside, lgTones, lgFloor);
            else FrontRoomsStreamLight.ClearData();
        }
        else
        {
            // Neither wanted (tools, a quality preset, a WebGL player): no work at all.
            lgComputed = false;
            FrontRoomsStreamLight.ClearData();
        }
        FrontRoomsStreamLight.WriteSwitches(gate, tone);
        if (tone) FrontRoomsFillHold.Hold(this);
        else FrontRoomsFillHold.Release(this);
    }

    /// <summary>This stream is no longer the live one (destroyed, replaced, the driver gone, quit): its fill hold is let go. Plain
    /// fields and static calls only, so it is safe on a destroyed stream. The switches are the driver's.</summary>
    internal void LightGateRelease()
    {
        lgComputed = false;
        FrontRoomsFillHold.Release(this);
    }

    // The numbers from this frame's state. Reads, never writes: pool (FrontRoomsRoomStream.cs), centerX, initialized, frozen,
    // terminalSequence, terminalLocked, diffuseCoefficient, DoorWidth, DoorLiningThickness, DoorHeadBottom; per RoomSlot root,
    // sequence, startZ, endZ, doorOpen, doorOpening, doorClosing, doorBroken, doorProgress, seamOpen, roomLights,
    // lightBaseIntensity, lightWasEnabled, family, vignette (FrontRoomsTitleVignette).
    void LightGateCompute()
    {
        lgComputed = true;
        lgRoomCount = 0;
        lgAlive = 0;
        lgBreakAfter = int.MinValue;
        lgLightsGone = false;
        lgGate = Vector4.zero;
        lgGateY = Vector4.zero;
        lgGateX = Vector4.zero;
        lgOutside = 0f;
        lgFloor = FrontRoomsMapWorld.RoomToneFloor;
        for (var k = 0; k < lgDoors.Length; k++) lgDoors[k] = Vector4.zero;
        for (var i = 0; i < lgGaps.Length; i++) lgGaps[i] = Vector4.zero;
        for (var i = 0; i < lgTones.Length; i++) lgTones[i] = new Vector4(0f, 1f, 1f, 1f);
        if (!initialized) return;
        // The kept rooms in sequence order: every slot standing (EndStreamAt puts the rooms past the terminal away; DisposeOneRoom
        // empties slots behind the shut start door). The shader takes at most RoomSlots rooms (MaxRooms today).
        var cap = Mathf.Min(lgRooms.Length, Mathf.Min(lgGaps.Length, lgDoors.Length - 1));
        var n = 0;
        for (var i = 0; i < MaxRooms; i++)
        {
            var room = pool[i];
            if (room == null || room.root == null || !room.root.activeInHierarchy) continue;
            if (frozen && room.sequence > terminalSequence) continue;
            if (n >= cap) break;
            var k = n++;
            while (k > 0 && lgRooms[k - 1].sequence > room.sequence)
            {
                lgRooms[k] = lgRooms[k - 1];
                lgSlot[k] = lgSlot[k - 1];
                k--;
            }
            lgRooms[k] = room;
            lgSlot[k] = i;
        }
        // Rooms are contiguous (RoomStartZ): should that ever fail, the first contiguous run is kept (LightGateDescribe names it).
        var run = n > 0 ? 1 : 0;
        while (run < n && lgRooms[run].sequence == lgRooms[run - 1].sequence + 1 && Mathf.Abs(lgRooms[run].startZ - lgRooms[run - 1].endZ) < .01f) run++;
        if (run < n) lgBreakAfter = lgRooms[run - 1].sequence;
        for (var i = run; i < lgRooms.Length; i++) lgRooms[i] = null;
        n = run;
        lgRoomCount = n;
        if (n == 0) return;
        var len = RoomLength;
        var z0 = lgRooms[0].startZ;
        lgGate = new Vector4(centerX, z0, len, 1f);
        lgGateY = new Vector4(LightGateLowestY, RoomHeight, DoorWidth * .5f + DoorLiningThickness, DoorHeadBottom);
        lgGateX = new Vector4(LightGateHalfX, n, LightGateSillY, 0f);
        // Line 0: the oldest room's rear seal (a recycled room takes its far door with it and the new oldest room's seal goes up).
        // Line k: the far door of room k - 1. Past line n: nothing at the title, the map once ended (through the terminal door).
        lgDoors[0] = new Vector4(z0, 0f, 0f, 0f);
        for (var k = 1; k < lgDoors.Length; k++)
            lgDoors[k] = k <= n ? new Vector4(lgRooms[k - 1].endZ, LightGateDoorState(lgRooms[k - 1]), 0f, 0f) : new Vector4(z0 + k * len, 0f, 0f, 0f);
        lgOutside = frozen ? 1f : 0f;
        // What ApplyLampLight gives a lamp at level 1 in a room in sight: base x this scale.
        var diffuseScale = Mathf.Lerp(.45f, 1f, Mathf.Clamp01(diffuseCoefficient));
        for (var i = 0; i < n; i++)
        {
            var room = lgRooms[i];
            LightGateLampSums(room, lgSlot[i], diffuseScale, out lgLive[i], out lgSteady[i], out lgLamps[i]);
            // The dock's gap under its coiling door, on the +x wall (a vignette rides its slot unmirrored: AttachVignette).
            if (room.family == TitleFamily.Dock && room.vignette != null)
                lgGaps[i] = new Vector4(FrontRoomsTitleVignettes.DockDoorZ, FrontRoomsTitleVignettes.DockDoorHalf, FrontRoomsTitleVignettes.DockWell, LightGateDockGapTop);
        }
        // The game destroys every stream Light once the start door has shut for good and its 1.2 s fade has ended
        // (FrontRooms3DGame.UpdateStartRooms); Lights are destroyed nowhere else, so none left after the lock means that moment.
        lgLightsGone = frozen && terminalLocked && lgAlive == 0;
        // Room tone: one fill per room; rooms joined by a seam are one room (the Run! head's strips light its tail).
        var first = 0;
        for (var i = 0; i < n; i++)
        {
            if (i < n - 1 && lgDoors[i + 1].y > 1.5f) continue;
            var live = 0f;
            var steady = 0f;
            for (var j = first; j <= i; j++)
            {
                live += lgLive[j];
                steady += lgSteady[j];
            }
            var fill = steady > 0f ? Mathf.Clamp01(live / steady) : 0f;
            for (var j = first; j <= i; j++)
            {
                var t = LightGateTint(lgRooms[j].family);
                lgTones[j] = new Vector4(fill, t.x, t.y, t.z);
            }
            first = i + 1;
        }
    }

    // A room's own lamps: each channel with a Light the stream drives (lightWasEnabled, base above 0: a lamp switched off by
    // design has no Light at all) inside the side walls (the dock's two sodium heads stand in its areaway at x 6.9: they light the
    // room only through its gap). Steady = base x the diffuse scale; live = the Light's intensity while it is active and enabled,
    // so a dead lamp (never enabled), an Off or Waiting one, a dimmed room (DimRoom) and a room faded out of sight count 0, and a
    // struck room reads 1. Followers (FrontRoomsTitleVignette.follow, the pool boxes' bounces) are not channels. Counts every
    // Light still alive in the kept rooms too (lgAlive).
    void LightGateLampSums(RoomSlot room, int slot, float diffuseScale, out float live, out float steady, out int count)
    {
        live = 0f;
        steady = 0f;
        count = 0;
        var lights = room.roomLights;
        var bases = room.lightBaseIntensity;
        var was = room.lightWasEnabled;
        if (lights == null || bases == null) return;
        var refs = lgLampRef[slot];
        var inside = lgLampIn[slot];
        if (refs == null || refs.Length < lights.Length)
        {
            refs = lgLampRef[slot] = new Light[lights.Length];
            inside = lgLampIn[slot] = new bool[lights.Length];
        }
        for (var j = 0; j < lights.Length; j++)
        {
            var l = lights[j];
            if ((object)l == null || !l) continue;                 // no Light on this channel, or destroyed
            lgAlive++;
            if (j >= bases.Length || bases[j] <= 0f) continue;
            if (was != null && (j >= was.Length || !was[j])) continue;
            if (!object.ReferenceEquals(refs[j], l))
            {
                refs[j] = l;
                inside[j] = Mathf.Abs(l.transform.position.x - centerX) <= LightGateHalfX;
            }
            if (!inside[j]) continue;
            count++;
            steady += bases[j] * diffuseScale;
            if (l.isActiveAndEnabled) live += Mathf.Max(0f, l.intensity);
        }
    }

    /// <summary>The air's lamps (FrontRoomsAir): every live Light of the kept rooms of the last computation (the rooms the gate
    /// was written for, oldest first), added to <paramref name="into"/>. Read only; allocates nothing. Returns how many it added
    /// (0 before the first computation or with no room standing).</summary>
    internal int LightGateLampsForAir(HashSet<Light> into)
    {
        var added = 0;
        if (!lgComputed || into == null) return 0;
        for (var i = 0; i < lgRoomCount; i++)
        {
            var room = lgRooms[i];
            var lights = room != null ? room.roomLights : null;
            if (lights == null) continue;
            for (var j = 0; j < lights.Length; j++)
            {
                var l = lights[j];
                if ((object)l == null || !l) continue;
                if (into.Add(l)) added++;
            }
        }
        return added;
    }

    // A door counts open whenever it is off its latch (T1 5.1: its whole opening passes from the first degree).
    static float LightGateDoorState(RoomSlot room)
    {
        if (room.seamOpen) return 2f;                                // the Run! head's far door: no wall (OpenSeam)
        return room.doorOpen || room.doorOpening || room.doorClosing || room.doorBroken || room.doorProgress > 0f ? 1f : 0f;
    }

    // T1 5.2: Level 0, Computer, Files, Training and Waiting take the map's Tint0, the Office Tint1, Run, Dock and Pool none (until
    // LW2 gives them their own). Not in the Tour: Low takes Tint0 (Level 0's theme), the dark pool and the club none (the pool's).
    static Vector4 LightGateTint(TitleFamily family)
    {
        switch (family)
        {
            case TitleFamily.Office:
                return FrontRoomsMapWorld.RoomToneTint1;
            case TitleFamily.Run:
            case TitleFamily.RunTail:
            case TitleFamily.Pool:
            case TitleFamily.DarkPool:
            case TitleFamily.Club:
            case TitleFamily.Dock:
                return new Vector4(1f, 1f, 1f, 0f);
            default:
                return FrontRoomsMapWorld.RoomToneTint0;
        }
    }

    /// <summary>One line of this stream's last numbers (FrontRoomsStreamLight.Describe): the box, the opening, outside, the tone
    /// floor, each kept room (sequence, family, fill with live / steady and the lamps counted, tint, side gap) and each door line.</summary>
    internal string LightGateDescribe()
    {
        if (!lgComputed) return "stream: no numbers (neither switch wanted, or not ticked yet)";
        if (lgRoomCount == 0) return "stream: no kept room";
        var sb = new StringBuilder(640);
        sb.Append("stream: centre x ").Append(FrontRoomsStreamLight.F(lgGate.x, "0.###")).Append(", first door z ").Append(FrontRoomsStreamLight.F(lgGate.y, "0.###"));
        sb.Append(", box x +-").Append(FrontRoomsStreamLight.F(lgGateX.x, "0.##")).Append(" y ").Append(FrontRoomsStreamLight.F(lgGateY.x, "0.##"))
          .Append("..").Append(FrontRoomsStreamLight.F(lgGateY.y, "0.##"));
        sb.Append(", opening +-").Append(FrontRoomsStreamLight.F(lgGateY.z, "0.###")).Append(" to ").Append(FrontRoomsStreamLight.F(lgGateY.w, "0.##"));
        sb.Append(", outside ").Append(lgOutside > .5f ? "the map past line " + lgRoomCount : "none");
        sb.Append(", tone floor ").Append(FrontRoomsStreamLight.F(lgFloor, "0.##"));
        if (lgLightsGone) sb.Append(", lights gone after the start door shut (switches 0, fill let go)");
        if (lgBreakAfter != int.MinValue) sb.Append(", rooms not contiguous after sequence ").Append(lgBreakAfter).Append(": the run before kept");
        sb.Append("; rooms:");
        for (var i = 0; i < lgRoomCount; i++)
        {
            var room = lgRooms[i];
            if (room == null) continue;
            var t = lgTones[i];
            sb.Append(i == 0 ? " " : " | ").Append('s').Append(room.sequence).Append(' ').Append(room.family)
              .Append(" fill ").Append(FrontRoomsStreamLight.F(t.x, "0.00"))
              .Append(" (").Append(FrontRoomsStreamLight.F(lgLive[i], "0.##")).Append('/').Append(FrontRoomsStreamLight.F(lgSteady[i], "0.##"))
              .Append(", ").Append(lgLamps[i]).Append(" lamps) tint ").Append(FrontRoomsStreamLight.F(t.y, "0.##")).Append(',')
              .Append(FrontRoomsStreamLight.F(t.z, "0.##")).Append(',').Append(FrontRoomsStreamLight.F(t.w, "0.##"));
            var g = lgGaps[i];
            if (g.y != 0f)
                sb.Append(" gap ").Append(g.y > 0f ? "+x" : "-x").Append(" z ").Append(FrontRoomsStreamLight.F(g.x - Mathf.Abs(g.y), "0.###")).Append("..")
                  .Append(FrontRoomsStreamLight.F(g.x + Mathf.Abs(g.y), "0.###")).Append(" y ").Append(FrontRoomsStreamLight.F(g.z, "0.##")).Append("..")
                  .Append(FrontRoomsStreamLight.F(g.w, "0.##"));
        }
        sb.Append("; doors:");
        for (var k = 0; k <= lgRoomCount && k < lgDoors.Length; k++)
        {
            var d = lgDoors[k];
            sb.Append(k == 0 ? " " : " | ").Append(k).Append(" z ").Append(FrontRoomsStreamLight.F(d.x, "0.###")).Append(' ')
              .Append(d.y > 1.5f ? "seam" : d.y > .5f ? "open" : k == 0 ? "shut (rear seal)" : "shut");
        }
        return sb.ToString();
    }
}
