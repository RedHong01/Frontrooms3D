using FrontRooms.Map;
using UnityEngine;

/// <summary>
/// Toward it (A112): inside the black and white round the Relay every wall arrow points one step along its way to it (Red 2026-12-19 19:27, to 灰色区域里的箭头：指向怪物，还是指向出路？: 「指向怪物」; RULES 11's one
/// exception). FrontRoomsWarnLook says which cells and which way, up to 10 times a second: TowardBegin, Toward for each, TowardEnd; a cell not named any more goes back.
/// A layer over this driver's own machine, which runs on unseen under it (its texels are kept here meanwhile), so that a cell comes back to whatever the warning, the wave or the lean has it at.
/// An arrow never changes what it says at a turn: it turns back to the print first (where every picture is the same), then out again (Red 12-19 20:3x: no frame of a change mixes two pictures), on
/// T2's springs: out 2 Hz with a small overshoot (none under PlainMotion), back 1.2 Hz without. Message 3: FrontRooms/Surface draws deep arrows on a quiet wall.
/// The two rules: no station cell while the floor-1 scene plays, and no way across a wall or a window; both are the caller's and asked again here for the second.
/// The layer starts once the ambient print shows K00 (or WallSettleCapSeconds have passed), as every cue.
/// </summary>
public sealed partial class FrontRoomsWayCueDriver
{
    const int TowardMessage = 3;

    readonly bool[] lay = new bool[Slots];
    readonly Color32[] ownTexel = new Color32[Slots];
    readonly ushort[] ownTurn = new ushort[Slots];
    readonly sbyte[] towardDir = new sbyte[Slots];
    readonly int[] towardSeen = new int[Slots];
    readonly byte[] showCode = new byte[Slots];
    readonly float[] showTurn = new float[Slots], showSpeed = new float[Slots];
    readonly int[] layList = new int[Slots];
    readonly GridCoord[] layCell = new GridCoord[Slots];
    int layCount, towardPass;
    float towardWait;

    /// <summary>Cells whose arrows point at it now, or are on their way there or back (telemetry, tools).</summary>
    public int TowardCells => layCount;

    public void TowardBegin() => towardPass++;

    /// <summary>The cell's arrows point along dir (0 +x, 1 +z, 2 -x, 3 -z).</summary>
    public void Toward(GridCoord c, int dir)
    {
        if (!bound || tex == null || world == null || tooWide || !world.IsBuilt(c)) return;
        var n = new GridCoord(c.x + (dir == 0 ? 1 : dir == 2 ? -1 : 0), c.y + (dir == 1 ? 1 : dir == 3 ? -1 : 0));
        var edge = world.EffectiveEdge(c, n);
        if (edge == EdgeKind.Wall || edge == EdgeKind.Window) return;
        var s = FrontRoomsWayfinding.Slot(c);
        if (lay[s] && layCell[s] != c) return;       // another cell 192 m away, still on its way back
        if (!lay[s])
        {
            lay[s] = true;
            layCell[s] = c;
            layList[layCount++] = s;
            ownTexel[s] = px[s];
            ownTurn[s] = turnTex != null ? tpx[s] : (ushort)0;
            showCode[s] = px[s].a;
            showTurn[s] = Mathf.HalfToFloat(ownTurn[s]);
            showSpeed[s] = 0f;
            if (layCount == 1) towardWait = 0f;
        }
        towardDir[s] = (sbyte)dir;
        towardSeen[s] = towardPass;
    }

    public void TowardEnd()
    {
        for (var i = 0; i < layCount; i++)
            if (towardSeen[layList[i]] != towardPass) towardDir[layList[i]] = -1;
    }

    /// <summary>Every cell goes back.</summary>
    public void TowardClear()
    {
        for (var i = 0; i < layCount; i++) towardDir[layList[i]] = -1;
    }

    /// <summary>The way a cell was last told to point, if it still is.</summary>
    public bool TowardOf(GridCoord c, out int dir)
    {
        var s = FrontRoomsWayfinding.Slot(c);
        dir = lay[s] && layCell[s] == c ? towardDir[s] : -1;
        return dir >= 0;
    }

    // a run's start, a new floor: every cell is the print again at once
    void TowardDrop()
    {
        for (var i = 0; i < layCount; i++) lay[layList[i]] = false;
        layCount = 0;
    }

    void TowardStep(float dt)
    {
        if (layCount == 0 || tex == null) return;
        dt = Mathf.Clamp(dt, 0f, .1f);
        if (!WallOnK00 && towardWait < WallSettleCapSeconds && TowardAtRest()) { towardWait += dt; return; }
        for (var i = layCount - 1; i >= 0; i--)
        {
            var s = layList[i];
            var own = ownTexel[s];
            var told = towardDir[s] >= 0 && world.IsBuilt(layCell[s]);
            // what it should show: the way to it, or what the driver has under the layer
            var code = told ? (byte)(towardDir[s] + 4 * TowardMessage) : own.a;
            var rest = !told && own.a >> 2 == 0;
            var turn = told ? 1f : rest ? 0f : Mathf.HalfToFloat(ownTurn[s]);
            var same = rest || showCode[s] == code;
            var goal = same ? turn : 0f;
            if (!frozen)
            {
                var up = goal > showTurn[s] && goal > 0f;
                var hz = up ? T2StageHz : T2BackHz;
                var zeta = up && !PlainMotion ? T2StageZeta : 1f;
                float w = 2f * Mathf.PI * hz, left = dt;
                while (left > 0f)
                {
                    var h = Mathf.Min(left, 1f / 240f);
                    left -= h;
                    showSpeed[s] += (w * w * (goal - showTurn[s]) - 2f * zeta * w * showSpeed[s]) * h;
                    showTurn[s] += showSpeed[s] * h;
                }
            }
            if (goal <= 0f && Mathf.Abs(showTurn[s]) < T2SettleTurn && Mathf.Abs(showSpeed[s]) < 4f * T2SettleSpeed)
            {
                showTurn[s] = showSpeed[s] = 0f;
                if (!same) showCode[s] = code;       // at the print: it may say another thing now
                else if (!told) { TowardGive(i, s); continue; }
            }
            else if (!told && same && Mathf.Abs(goal - showTurn[s]) < .01f && Mathf.Abs(showSpeed[s]) < .05f) { TowardGive(i, s); continue; }
            var v = new Color32(FrontRoomsCueTiming.TurnStates, FrontRoomsCueTiming.TurnStates, 255, showCode[s]);
            if (showTurn[s] == 0f || !T2Visible(s) && showTurn[s] < .5f) v.r = v.g = 0;
            var was = px[s];
            if (was.r != v.r || was.g != v.g || was.b != v.b || was.a != v.a) { px[s] = v; texDirty = true; }
            if (turnTex == null) continue;
            var hv = Mathf.FloatToHalf(showTurn[s]);
            if (tpx[s] == hv) continue;
            tpx[s] = hv;
            turnDirty = true;
        }
    }

    bool TowardAtRest()
    {
        for (var i = 0; i < layCount; i++) if (Mathf.Abs(showTurn[layList[i]]) >= T2SettleTurn) return false;
        return true;
    }

    // the driver's own texel again
    void TowardGive(int i, int s)
    {
        lay[s] = false;
        layList[i] = layList[--layCount];
        px[s] = ownTexel[s];
        texDirty = true;
        if (turnTex == null) return;
        tpx[s] = ownTurn[s];
        turnDirty = true;
    }
}
