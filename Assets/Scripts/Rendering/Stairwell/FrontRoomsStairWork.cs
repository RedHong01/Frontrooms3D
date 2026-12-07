using System;
using System.Collections.Generic;
using System.Diagnostics;
using Unity.Profiling;
using UnityEngine;
using Debug = UnityEngine.Debug;

/// <summary>
/// Stairwell A behind the running title (game visual line, structures_assets/stair_title/design.md, 2026-12-05): one budgeted FIFO
/// queue for the stair plates' bakes (FrontRoomsStairSigns) and the EXIT step's dress pieces (FrontRoomsStairwellDresser,
/// FrontRoomsExitChain), so none of it lands whole in one title frame (the probes' 170-290 ms frames and the 193 ms EXIT step).
/// <list type="bullet">
/// <item><description>While <see cref="Deferring"/> (the start-level slot is planned and building behind the title,
/// FrontRooms3DGame.Slot.map.Prebuilding), FrontRoomsStairSigns.Acquire returns its set at once and bakes it here, and the EXIT
/// handlers make only the groups their once-per-build guards read, then queue their pieces. Nothing of the slot is drawn meanwhile
/// (384 m east, past the title camera's far plane).</description></item>
/// <item><description>Outside the title the pieces run inline as before and Acquire finishes its set before it returns (today's
/// contract: complete when attached); only plates nobody draws yet (a floor change's pre-bakes, the walkable shell's, hung when
/// ready) are spread here.</description></item>
/// <item><description>A frame spends at most <see cref="SliceMs"/> (4 ms desktop, 2.5 ms handhelds, a Stopwatch) plus one
/// unit's overrun; every unit is a row of a plate or one piece, under ~2 ms. Behind the title (while Deferring) the frame first
/// asks the shared title budget (FrontRooms3DGame.TitleBudget, the map line's, 12-05 15:49: StairQueue, level 1, SliceMs wanted,
/// 2 ms its smallest unit) and spends at most what it allows, nothing on a frame it refuses, then says what the slice took; the
/// queue empty or the title over, it goes idle there once (logged with the budget's counts). Outside the title the queue keeps
/// its own SliceMs.</description></item>
/// <item><description>The map line's wait: <see cref="Pending"/> (0 = every plate and every piece of the stairwell, chain and
/// padlocks is complete); <see cref="DrainNow"/> finishes everything at once; <see cref="SlotPreloads"/> lists what the slot's
/// async preload group should read for us.</description></item>
/// </list>
/// In edit mode there is no driver and nothing defers. WebGL never defers (no slot there).
/// </summary>
public static class FrontRoomsStairWork
{
    // ---------------------------------------------------------------- items

    /// <summary>One queued piece of work: a plate's bake, or one build's dress pieces.</summary>
    public abstract class Item
    {
        internal bool queued;

        /// <summary>Units not run yet (Pending adds them up).</summary>
        public abstract int Remaining { get; }

        /// <summary>A unit can run now (a bake waiting for its sources, or for the engine another bake holds, cannot).</summary>
        public virtual bool Runnable => true;

        /// <summary>The next unit's expected time (ms), for the frame's budget.</summary>
        public virtual double NextUnitMs => 1d;

        /// <summary>Something of it hangs on a renderer: once the deferral ends it is finished before the frame renders.</summary>
        public virtual bool Attached => true;

        /// <summary>One unit; true when the item is complete (or dropped).</summary>
        public abstract bool Step();

        /// <summary>The rest of it now, without a budget.</summary>
        public virtual void Finish()
        {
            var guard = 0;
            while (!Step() && guard++ < 10000000) { }
        }

        /// <summary>Dropped: what it made so far stays with its owner, the rest never runs.</summary>
        public abstract void Cancel();

        /// <summary>The unit just run took this long (the budget's estimates).</summary>
        internal virtual void Measured(double ms) { }
    }

    /// <summary>
    /// One build's dress pieces (a vestibule, an EXIT leaf, A13's chain): bounded blocks of the build's statements in their order.
    /// Each piece first checks its owner and targets (Alive); a build whose objects went (a trim, a discarded slot) stops there.
    /// </summary>
    public abstract class Steps : Item
    {
        static double pieceMs = 2d;
        readonly ProfilerMarker[] markers;
        int next;

        protected Steps(ProfilerMarker[] markers) => this.markers = markers;

        /// <summary>How many pieces the build has.</summary>
        protected abstract int Count { get; }

        /// <summary>The owner component and the build's targets still stand.</summary>
        protected abstract bool Alive { get; }

        /// <summary>Piece <paramref name="piece"/> (0-based, in order).</summary>
        protected abstract void Run(int piece);

        public override int Remaining => Math.Max(0, Count - next);
        public override double NextUnitMs => pieceMs;

        public override bool Step()
        {
            if (next >= Count) return true;
            if (!Alive)
            {
                next = Count;
                return true;
            }
            var i = next++;
            var marked = markers != null && i < markers.Length;
            if (marked) markers[i].Begin();
            try { Run(i); }
            finally
            {
                if (marked) markers[i].End();
            }
            return next >= Count;
        }

        public override void Cancel() => next = Count;

        internal override void Measured(double ms) => pieceMs = pieceMs * .7d + ms * .3d;
    }

    // ---------------------------------------------------------------- state

    static readonly List<Item> queue = new List<Item>();
    static readonly List<Item> scratch = new List<Item>();
    static readonly Stopwatch watch = new Stopwatch();
    static Driver driver;
    static float sliceMs = -1f;

    // The shared title budget (FrontRooms3DGame.TitleBudget): the smallest unit the queue asks for (a unit is under ~2 ms); whether it
    // asked since it last went idle there, and the counts since then for the idle line: asks, refusals, the refusals in a row, the
    // grants that came right after StarveFrames - 1 refusals in a row, the broker's SpentBy summed and its largest frame, and since when.
    const float TitleUnitMs = 2f;
    static bool titleAsking;
    static int titleAsks, titleRefused, titleRun, titleStarved;
    static double titleSpentMs, titleWorstMs;
    static float titleFrom;

    /// <summary>
    /// Items not complete: plate bakes (queued, waiting for their sources, or part way), EXIT dress pieces not run, and the plate kinds
    /// live walkable shells still wait to hang (FrontRoomsStairShell.PendingPlates). 0 = every plate and every piece of the stairwell,
    /// chain and padlocks is complete. The map line waits on it at the end of BuildSlotBehindTitle.
    /// </summary>
    public static int Pending
    {
        get
        {
            var n = FrontRoomsStairShell.PendingPlates;
            for (var i = 0; i < queue.Count; i++) n += queue[i].Remaining;
            return n;
        }
    }

    /// <summary>The slot is planned and building behind the title: Acquire defers its bake, the EXIT handlers queue their pieces.</summary>
    public static bool Deferring
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return false;
#else
            if (!Application.isPlaying) return false;
            var s = FrontRooms3DGame.Slot;
            return s.Valid && s.map != null && s.map.Prebuilding;
#endif
        }
    }

    /// <summary>The time a frame spends here: 4 ms on desktop, 2.5 ms on handhelds (tunable; a value of 0 or less restores the default).
    /// Behind the title it is what the queue wants of the shared title budget, which may allow less.</summary>
    public static float SliceMs
    {
        get => sliceMs > 0f ? sliceMs : FrontRoomsHandheld.Active ? 2.5f : 4f;
        set => sliceMs = value;
    }

    /// <summary>The last frame's time spent here (ms), for the map line's TITLE START trace.</summary>
    public static double LastFrameMs { get; private set; }

    /// <summary>
    /// Finish everything now, in queue order, without a budget (tools, the one-go slot build, the wait's fail-safe), and let every live
    /// walkable shell hang its ready plates. Sources still loading are loaded synchronously.
    /// </summary>
    public static void DrainNow()
    {
        var guard = 0;
        while (queue.Count > 0 && guard++ < 100000)
        {
            var item = queue[0];
            try { item.Finish(); }
            catch (Exception e)
            {
                Debug.LogException(e);
                item.Cancel();
            }
            Remove(item);
        }
        FrontRoomsStairShell.HangReadyPlatesNow();
        FrontRoomsStairSigns.SourcesIdle();
    }

    /// <summary>
    /// What the slot's async preload group should read for us (structures_assets/stair_title/preload_paths.txt), the stair plates'
    /// sources resolved for the applied language: the EXIT step's materials, then the six plates' art, glyph atlases and layouts in
    /// bake order.
    /// </summary>
    public static IEnumerable<(string path, Type type)> SlotPreloads()
    {
        foreach (var m in DressMaterials) yield return ("Surfaces/" + m, typeof(Material));
        foreach (var e in FrontRoomsStairSigns.SourcePreloads()) yield return e;
    }

    // Every material the EXIT step loads by name (the vestibule, the EXIT leaf, A13's chain and padlocks, the receptacle and the room
    // marker's own-lights twins). Stair_DoorSteel_Map, Stair_SteelLeaf, Stair_Frame and Stair_Kick are in the map line's list already.
    static readonly string[] DressMaterials =
    {
        "Stair_Block", "Stair_Band", "Stair_CutIn", "Stair_Fill", "Stair_Slab", "Stair_FrameInside", "Stair_SteelLeafInside", "Stair_Hinge",
        "Stair_Emt", "Stair_SignBox", "Stair_RescueFace", "Stair_DoorSteel", "Stair_DoorSteelInside", "Stair_Plate", "Stair_PlateInside",
        "Prop_ChainOxide", "Prop_SteelLaminated", "Prop_PlasticPutty",
        "Prop_GlassCRT_StairInside", "Prop_LEDGreen_StairInside", "Prop_PlasticPutty_StairInside", "Prop_Rubber_StairInside",
        "Prop_Brass_StairInside", "Prop_PlasticBlack_StairInside",
    };

    /// <summary>A build's pieces: queued while Deferring (the slot behind the title), else run now, in order (today's inline dress;
    /// an exception goes to the caller as before).</summary>
    public static void Run(Steps steps)
    {
        if (steps == null) return;
        if (Deferring) Enqueue(steps);
        else steps.Finish();
    }

    internal static void Enqueue(Item item)
    {
        if (item == null || item.queued) return;
        if (!Application.isPlaying)
        {
            item.Finish();
            return;
        }
        item.queued = true;
        queue.Add(item);
        if (driver == null)
        {
            var go = new GameObject("FrontRooms Stair Work") { hideFlags = HideFlags.HideInHierarchy };
            UnityEngine.Object.DontDestroyOnLoad(go);
            driver = go.AddComponent<Driver>();
        }
    }

    internal static void Remove(Item item)
    {
        if (item == null || !item.queued) return;
        item.queued = false;
        queue.Remove(item);
    }

    // ---------------------------------------------------------------- the frame

    [DefaultExecutionOrder(1100)]
    sealed class Driver : MonoBehaviour
    {
        void LateUpdate() => Frame();

        void OnDestroy()
        {
            if (driver == this) driver = null;
        }
    }

    static void Frame()
    {
        if (queue.Count == 0)
        {
            LastFrameMs = 0d;
            FrontRoomsStairSigns.SourcesIdle();
            TitleIdle(null);
            return;
        }
        var deferring = Deferring;
        var budget = SliceMs;
        if (deferring)
        {
            // Behind the title the shared budget sizes the slice. It is asked only while a unit can run (bakes waiting for their
            // sources ask nothing; a reservation nobody renews lapses after a frame); a frame it refuses runs nothing.
            if (NextRunnable() == null)
            {
                LastFrameMs = 0d;
                return;
            }
            budget = TitleAsk(budget);
            if (budget <= 0f)
            {
                LastFrameMs = 0d;
                return;
            }
        }
        else TitleIdle("the title ended");
        watch.Restart();
        // The deferral ended with work of the slot left (Space took it before the map line's wait saw Pending reach 0): whatever hangs
        // on a renderer is finished before this frame renders.
        if (!deferring) FinishAttached();
        var first = true;
        var guard = 0;
        while (queue.Count > 0 && guard++ < 100000)
        {
            var item = NextRunnable();
            if (item == null) break;
            var before = watch.Elapsed.TotalMilliseconds;
            if (!first && before + item.NextUnitMs > budget) break;
            first = false;
            var done = true;
            try { done = item.Step(); }
            catch (Exception e)
            {
                Debug.LogException(e);
                item.Cancel();
            }
            item.Measured(watch.Elapsed.TotalMilliseconds - before);
            if (done) Remove(item);
        }
        LastFrameMs = watch.Elapsed.TotalMilliseconds;
        if (deferring) TitleSpend(LastFrameMs);
        if (queue.Count == 0)
        {
            FrontRoomsStairSigns.SourcesIdle();
            TitleIdle(null);
        }
    }

    // How long this title frame's slice may run (ms; 0 = refused, nothing this frame): SliceMs wanted, TitleUnitMs the smallest unit
    // (the broker gives it after StarveFrames - 1 refusals in a row).
    static float TitleAsk(float wantMs)
    {
        if (!titleAsking)
        {
            titleAsking = true;
            titleAsks = 0;
            titleRefused = 0;
            titleRun = 0;
            titleStarved = 0;
            titleSpentMs = 0d;
            titleWorstMs = 0d;
            titleFrom = Time.realtimeSinceStartup;
        }
        titleAsks++;
        var allow = FrontRooms3DGame.TitleBudget.Allow(FrontRooms3DGame.TitleBudget.Work.StairQueue, wantMs, TitleUnitMs);
        if (allow <= 0f)
        {
            titleRefused++;
            titleRun++;
            return 0f;
        }
        if (titleRun >= FrontRooms3DGame.TitleBudget.StarveFrames - 1) titleStarved++;
        titleRun = 0;
        return allow;
    }

    // What the slice took, told to the broker once a slice; its own count (SpentBy) is summed for the idle line.
    static void TitleSpend(double ms)
    {
        var work = FrontRooms3DGame.TitleBudget.Work.StairQueue;
        FrontRooms3DGame.TitleBudget.Spend(work, (float)ms);
        double by = FrontRooms3DGame.TitleBudget.SpentBy(work);
        titleSpentMs += by;
        if (by > titleWorstMs) titleWorstMs = by;
    }

    // The queue has nothing left for the title (empty, or the title ended): no reservation there from now on (Idle), and one line with
    // the budget's counts since the queue began asking. Nothing when it never asked.
    static void TitleIdle(string why)
    {
        if (!titleAsking) return;
        titleAsking = false;
        FrontRooms3DGame.TitleBudget.Idle(FrontRooms3DGame.TitleBudget.Work.StairQueue);
        Debug.Log("[StairWork] title queue idle" + (why != null ? " (" + why + ", " + Pending + " units pending)" : "") + " after "
            + (Time.realtimeSinceStartup - titleFrom).ToString("0.00") + " s: the shared title budget (StairQueue, "
            + FrontRooms3DGame.TitleBudget.FrameMs.ToString("0.0") + " ms a frame) asked " + titleAsks + " frames, refused "
            + titleRefused + " (" + titleStarved + " granted right after " + (FrontRooms3DGame.TitleBudget.StarveFrames - 1)
            + " refusals in a row), SpentBy " + titleSpentMs.ToString("0.0") + " ms in all (largest frame " + titleWorstMs.ToString("0.0")
            + " ms, slice " + SliceMs.ToString("0.0") + " ms wanted)");
    }

    static Item NextRunnable()
    {
        for (var i = 0; i < queue.Count; i++)
            if (queue[i].Runnable) return queue[i];
        return null;
    }

    static void FinishAttached()
    {
        var guard = 0;
        for (var i = 0; i < queue.Count && guard++ < 100000;)
        {
            var item = queue[i];
            if (!item.Attached)
            {
                i++;
                continue;
            }
            try { item.Finish(); }
            catch (Exception e)
            {
                Debug.LogException(e);
                item.Cancel();
            }
            Remove(item);
            i = 0;
        }
    }

    // Space could not take the slot, or its prebuild failed: the slot is destroyed at the end of this frame, so nothing queued for it is
    // finished or run any more (its owners release their plates as they go; sets left part way are dropped from the live table, so
    // the run's own map bakes fresh ones).
    static void OnSlotDiscarded(FrontRoomsMapWorld slot)
    {
        scratch.Clear();
        scratch.AddRange(queue);
        foreach (var item in scratch) item.queued = false;
        queue.Clear();
        foreach (var item in scratch) item.Cancel();
        scratch.Clear();
        FrontRoomsStairSigns.DropUnready();
        TitleIdle("the slot was discarded");
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        foreach (var item in queue) item.queued = false;
        queue.Clear();
        scratch.Clear();
        driver = null;
        sliceMs = -1f;
        LastFrameMs = 0d;
        titleAsking = false;
        titleAsks = 0;
        titleRefused = 0;
        titleRun = 0;
        titleStarved = 0;
        titleSpentMs = 0d;
        titleWorstMs = 0d;
        titleFrom = 0f;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterAssembliesLoaded)]
    static void HookPrebuilt()
    {
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
        FrontRooms3DGame.MapPrebuiltDiscarded -= OnSlotDiscarded;
        FrontRooms3DGame.MapPrebuiltDiscarded += OnSlotDiscarded;
#endif
    }
}
