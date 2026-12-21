using System.Collections.Generic;
using FMOD.Studio;
using FrontRooms.Map;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// The building's air (Red 2026-12-20: 「目前在游戏里灯光的噪声有一点太重了，有点影响听力，我希望你能够适当的调低一些，这样玩家可以听到比如说通风管道等其他环境声」).
    /// The lamps stepped back in the banks; this brings the air forward: ceiling diffusers at the map's own cells (Ambience/Vent, the nearest 2,
    /// 3 under a tall ceiling, started out of phase), a far air handler under the halls (Ambience/AirHandler, 2D) and, at a few cells, water in a
    /// pipe behind the wall (Ambience/Pipe, the nearest one). Only cells of the listener's room set are voiced, so nothing sounds through a wall.
    ///
    /// Quiet wherever the room tone is (a catch until the next run, no map in the menus; the AMB bus pauses with the game), and in the stairwell,
    /// the start area, the pool and anywhere else the map reserves (no room set there). Steady sounds only: nothing here may pass for a cue.
    ///
    /// The diffuser rule is public (Diffusers, DiffuserAt, HasDiffuser), so a grille can be drawn where the air is heard. The director adds this to itself.
    /// </summary>
    public sealed class FrontRoomsVentSound : MonoBehaviour
    {
        // MapHash salts, unused elsewhere: a diffuser's strength and its recording, a pipe's place.
        const int FlowSalt = 409, TakeSalt = 411, PipeSalt = 419;
        const float VentRadius = 10f, PipeRadius = 7f, Stagger = .71f, Pass = .2f;
        const int VentVoices = 2, TallVentVoices = 3, MaxVoices = 3;

        FrontRoomsSoundDirector director;
        readonly EventInstance[] vent = new EventInstance[MaxVoices];
        readonly GridCoord[] ventCell = new GridCoord[MaxVoices];
        readonly bool[] ventUsed = new bool[MaxVoices], ventStarted = new bool[MaxVoices];
        readonly float[] ventStartAt = new float[MaxVoices];
        readonly GridCoord[] near = new GridCoord[MaxVoices];
        readonly float[] nearD = new float[MaxVoices];
        readonly bool[] nearTaken = new bool[MaxVoices];
        readonly int[] target = new int[MaxVoices];
        EventInstance handler, pipe;
        GridCoord pipeCell;
        bool handlerOn, pipeOn;
        float nextPass;

        readonly List<GridCoord> roomCells = new List<GridCoord>(16);
        FrontRoomsMapWorld roomMap;
        GridCoord roomRoot;
        int roomRevision = -1;

        // ------------------------------------------------------------ the rule (public, for a grille later)
        /// <summary>A cell's ceiling has a diffuser: one built cell in five, on a lattice about 6.7 m apart; every straight run of cells
        /// along x or y has one every fifth cell (15 m). Reserved cells (start area, the stairwell X, the pool) are never built.</summary>
        public static bool HasDiffuser(FrontRoomsMapWorld map, GridCoord c) =>
            map != null && ((c.x + 2 * c.y) % 5 + 5) % 5 == 0 && map.IsBuilt(c);

        /// <summary>Where the diffuser of a cell sits, in world space: the free 0.6 m ceiling tile at cell-local (0.9, 0.9), beside the lamp's
        /// lens, 2 cm under the zone's ceiling.</summary>
        public static Vector3 DiffuserAt(FrontRoomsMapWorld map, GridCoord c) =>
            map.CellCenter(c) + map.transform.TransformVector(new Vector3(-.6f, MapGrid.CeilingHeight(map.ZoneOf(c).height) - .02f, -.6f));

        /// <summary>The diffusers within radius of a point (world space), appended to into; returns how many were added.</summary>
        public static int Diffusers(FrontRoomsMapWorld map, Vector3 around, float radius, List<Vector3> into)
        {
            if (map == null || into == null) return 0;
            var centre = map.CellOf(around);
            var reach = Mathf.CeilToInt(radius / MapGrid.CellSize) + 1;
            var r2 = radius * radius;
            var added = 0;
            for (var y = centre.y - reach; y <= centre.y + reach; y++)
                for (var x = centre.x - reach; x <= centre.x + reach; x++)
                {
                    var c = new GridCoord(x, y);
                    if (!HasDiffuser(map, c)) continue;
                    var p = DiffuserAt(map, c);
                    if ((p - around).sqrMagnitude > r2) continue;
                    into.Add(p);
                    added++;
                }
            return added;
        }

        /// <summary>A diffuser's strength, 0.6-1 (its level and pitch); never whether it is there.</summary>
        public static float Flow(FrontRoomsMapWorld map, GridCoord c) => .6f + .4f * MapHash.Unit(MapHash.Hash(Seed(map), c.x, c.y, FlowSalt));

        /// <summary>Water runs behind a wall of this cell: about one built cell in twenty-six.</summary>
        public static bool HasPipe(FrontRoomsMapWorld map, GridCoord c) =>
            map != null && ((3 * c.x - c.y) % 13 + 13) % 13 == 6 && MapHash.Unit(MapHash.Hash(Seed(map), c.x, c.y, PipeSalt)) < .5f && map.IsBuilt(c);

        /// <summary>Where the pipe of a cell is heard: at the cell's east edge, 1.2 m up.</summary>
        public static Vector3 PipeAt(FrontRoomsMapWorld map, GridCoord c) => map.CellCenter(c) + map.transform.TransformVector(new Vector3(1.4f, 1.2f, 0f));

        static int Seed(FrontRoomsMapWorld map) => map != null && map.Cache != null ? map.Cache.Generator.Seed : 0;

        // ------------------------------------------------------------ voices
        void Awake() => director = GetComponent<FrontRoomsSoundDirector>();

        void OnDisable() => Quiet(true);

        void Update()
        {
            var now = Time.unscaledTime;
            if (now < nextPass) return;
            nextPass = now + Pass;
            var map = director != null ? director.Map : null;
            var ears = director != null ? director.Ears : null;
            if (director == null || director.Caught || !FrontRoomsFmod.Ready || map == null || ears == null)
            {
                Quiet(director != null && director.Caught);
                return;
            }
            var root = map.CellOf(ears.position);
            if (director.InSafeZone || map.InStairwell(root) || map.IsReserved(root)) { Quiet(false); return; }
            Handler(true);
            RefreshRoom(map, root);
            Vents(map, ears.position, now);
            Pipe(map, ears.position);
        }

        void RefreshRoom(FrontRoomsMapWorld map, GridCoord root)
        {
            if (map == roomMap && root.x == roomRoot.x && root.y == roomRoot.y && map.PassageRevision == roomRevision) return;
            roomMap = map;
            roomRoot = root;
            roomRevision = map.PassageRevision;
            FrontRoomsWayfinding.RoomSet(map, root, roomCells);
        }

        void Vents(FrontRoomsMapWorld map, Vector3 ears, float now)
        {
            var voices = map.ZoneOf(roomRoot).height == ZoneHeight.Tall ? TallVentVoices : VentVoices;
            var r2 = VentRadius * VentRadius;
            var found = 0;
            foreach (var c in roomCells)
            {
                if (!HasDiffuser(map, c)) continue;
                var d = (DiffuserAt(map, c) - ears).sqrMagnitude;
                if (d > r2) continue;
                var slot = found < voices ? found++ : voices;
                if (slot == voices)
                {
                    if (d >= nearD[voices - 1]) continue;
                    slot = voices - 1;
                }
                while (slot > 0 && nearD[slot - 1] > d) { near[slot] = near[slot - 1]; nearD[slot] = nearD[slot - 1]; slot--; }
                near[slot] = c;
                nearD[slot] = d;
            }
            // A voice keeps its diffuser while it stays among the nearest; a freed voice takes one newly among them (fading in).
            for (var i = 0; i < MaxVoices; i++) { target[i] = -1; nearTaken[i] = false; }
            for (var v = 0; v < MaxVoices; v++)
                for (var n = 0; n < found; n++)
                    if (!nearTaken[n] && ventUsed[v] && near[n].x == ventCell[v].x && near[n].y == ventCell[v].y) { target[v] = n; nearTaken[n] = true; break; }
            for (int v = 0, n = 0; v < voices; v++)
            {
                if (target[v] >= 0) continue;
                while (n < found && nearTaken[n]) n++;
                if (n < found) { target[v] = n; nearTaken[n] = true; }
            }
            for (var v = 0; v < MaxVoices; v++)
            {
                if (target[v] < 0) { FrontRoomsFmod.Stop(ref vent[v]); ventUsed[v] = false; continue; }
                var c = near[target[v]];
                if (ventUsed[v] && (c.x != ventCell[v].x || c.y != ventCell[v].y)) FrontRoomsFmod.Stop(ref vent[v]);   // to another diffuser: this one fades out
                if (ventStarted[v] && FrontRoomsFmod.Finished(ref vent[v])) ventStarted[v] = false;
                if (!vent[v].isValid())
                {
                    vent[v] = FrontRoomsFmod.Create(SoundIds.Vent, DiffuserAt(map, c));
                    if (!vent[v].isValid()) { ventUsed[v] = false; continue; }
                    vent[v].setParameterByName(SoundIds.Param.Flow, Flow(map, c));
                    vent[v].setParameterByName(SoundIds.Param.VentTake, Mathf.Min(2, (int)(3f * MapHash.Unit(MapHash.Hash(Seed(map), c.x, c.y, TakeSalt)))));
                    ventStartAt[v] = now + v * Stagger;   // never two voices on one loop phase
                    ventStarted[v] = false;
                }
                if (!ventStarted[v] && now >= ventStartAt[v]) { vent[v].start(); ventStarted[v] = true; }
                ventCell[v] = c;
                ventUsed[v] = true;
            }
        }

        void Pipe(FrontRoomsMapWorld map, Vector3 ears)
        {
            var best = PipeRadius * PipeRadius;
            var have = false;
            var cell = default(GridCoord);
            foreach (var c in roomCells)
            {
                if (!HasPipe(map, c)) continue;
                var d = (PipeAt(map, c) - ears).sqrMagnitude;
                if (d > best) continue;
                best = d;
                cell = c;
                have = true;
            }
            if (!have) { if (pipeOn) { FrontRoomsFmod.Stop(ref pipe); pipeOn = false; } return; }
            if (pipeOn && (cell.x != pipeCell.x || cell.y != pipeCell.y)) { FrontRoomsFmod.Stop(ref pipe); pipeOn = false; }
            if (pipeOn && FrontRoomsFmod.Finished(ref pipe)) pipeOn = false;
            if (pipeOn) return;
            pipe = FrontRoomsFmod.Create(SoundIds.Pipe, PipeAt(map, cell));
            if (!pipe.isValid()) return;
            pipe.start();
            pipeCell = cell;
            pipeOn = true;
        }

        void Handler(bool on)
        {
            if (!on) { if (handlerOn) { FrontRoomsFmod.Stop(ref handler); handlerOn = false; } return; }
            if (handlerOn && !FrontRoomsFmod.Finished(ref handler)) return;
            handler = FrontRoomsFmod.Create2D(SoundIds.AirHandler);
            handlerOn = handler.isValid();
            if (handlerOn) handler.start();
        }

        /// <summary>Everything out: faded (the stairwell door, the menus), or cut at once (a catch).</summary>
        void Quiet(bool immediate)
        {
            for (var v = 0; v < MaxVoices; v++) { FrontRoomsFmod.Stop(ref vent[v], immediate); ventUsed[v] = false; ventStarted[v] = false; }
            FrontRoomsFmod.Stop(ref pipe, immediate);
            pipeOn = false;
            FrontRoomsFmod.Stop(ref handler, immediate);
            handlerOn = false;
        }
    }
}
