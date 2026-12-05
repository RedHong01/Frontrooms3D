using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// One map chunk's HALVERSON room markers (game visual line, N9; FrontRoomsRoomMarkers): on the chunk root, freed with it (as
/// FrontRoomsWallFixtureSet). Added by FrontRoomsRoomMarkers.PlaceChunk when the chunk plans its first phone room; read by KeepOff
/// (a furniture pile's disc moves a marker) and the clone harness's census (Registry). Holds each room's facts and the choice, the
/// chunk's keep-outs as planned and the piles' discs since. No Update, no ExecuteAlways: it never changes on its own.
/// The stairwells' markers are not here: they are children of FrontRoomsStairShell and of the vestibule dress (FrontRoomsStairwellDresser).
/// </summary>
[DisallowMultipleComponent]
[AddComponentMenu("")]
public sealed class FrontRoomsRoomMarkerSet : MonoBehaviour
{
    /// <summary>One phone room planned in this chunk.</summary>
    public sealed class Entry
    {
        /// <summary>The phone's room id (its south-west-most cell, FrontRoomsMapWorld.PhoneSpaceAt): the marker's name "Room marker (x, y)".</summary>
        public GridCoord id;
        /// <summary>The phone's name: OFFICE, ROOM, CORRIDOR, HALL, SECURITY DESK (POOL never in the game).</summary>
        public string name;
        public FrontRoomsRoomMarkers.SpaceKind kind;
        /// <summary>The room's cells as planned (the station's: both of its chunks', with the assumed facts).</summary>
        public readonly List<FrontRoomsRoomMarkers.CellFacts> cells = new List<FrontRoomsRoomMarkers.CellFacts>();
        /// <summary>Where it hangs (chunk-local; moved by KeepOff); found false: no tile was left (Missed) or a Run!-only room.</summary>
        public FrontRoomsRoomMarkers.Choice choice;
        /// <summary>The station: planned with nothing of the chunk kept out, so both of its chunks agree.</summary>
        public bool assumed;
        /// <summary>Every cell a Run! cell: no marker in this build (MissedRunOnly, the known gap).</summary>
        public bool runOnly;
        /// <summary>The Kit_CeilingSensor instance (under the chunk's "Room markers"); null when none.</summary>
        public GameObject marker;
    }

    /// <summary>Every enabled set (play mode): the harness's census.</summary>
    public static readonly List<FrontRoomsRoomMarkerSet> Registry = new List<FrontRoomsRoomMarkerSet>();

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetRegistry() => Registry.Clear();

    public GridCoord coord;
    /// <summary>The map's seed the markers were planned with (their lamp ends).</summary>
    public int seed;
    public readonly List<Entry> entries = new List<Entry>();
    /// <summary>Chunk-local ceiling keep-outs handed over for this chunk (the renovation crossings' rows: RenovationClear).</summary>
    public readonly List<Rect> keepOuts = new List<Rect>();
    /// <summary>Chunk-local columns, Office bulkheads and module props near the ceiling (StructureClear).</summary>
    public readonly List<Rect> structures = new List<Rect>();
    /// <summary>Furniture piles since the build: chunk-local (x, z, radius), kept PileClear clear.</summary>
    public readonly List<Vector3> discs = new List<Vector3>();

    void OnEnable()
    {
        if (!Registry.Contains(this)) Registry.Add(this);
    }

    void OnDisable() => Registry.Remove(this);
}
