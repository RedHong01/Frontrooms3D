using System;
using UnityEngine;

/// <summary>
/// W7, screens join the warning (Red 2026-12-17 in 总控's chat, quoting the proposal "重新打开 W7：敌人靠近时，办公室的 CRT 和你的
/// 手机屏出现干扰" then "就这么改"; it reopens systems.json W7, parked by C09 on 10-22 until the lamps and the steps were built).
/// ONE shared signal with ONE meaning, "it is near": the same value on every screen, wherever the screen and the Relay are, so
/// no screen ever says where it is or which way it comes (RULES rule 11: never a radar; RELAY section 9.7). Nothing here
/// draws or plays: the desk CRTs and terminals (FrontRoomsScreenVideo's tube, game visual) and the player phone (the phone
/// line) read it; the station TV stays the broadcast beacon and does not join (C09's exception).
///
/// Source: the hunter's warning stage (RELAY section 9.1: W at or under 30 m = stage 1, 18 m = stage 2, with its holds) while
/// it is released, and its lock-on (counted as stage 2). The game calls <see cref="Tick"/> once per playing frame, after the
/// warning lamps' tick, and <see cref="Clear"/> when a run is torn down; a paused world does not tick, so the value holds.
///
/// Values:
///   <see cref="Level"/>  0..1, eased (a critically damped spring: about 0.8 s up, 2.1 s down to 90 %): 0 none, 0.4 at stage 1
///                        (light), 1 at stage 2 or a lock-on (strong). What a screen draws scales with it.
///   <see cref="Stage"/>  0, 1 or 2, un-eased, the moment the hunter's stage changes (lock-on = 2).
///   <see cref="Tear"/>   0..1, the shared sync-tear envelope: at stage 2 only and never with Reduce flashing, one tear at a
///                        time, the first at least 0.9 s after stage 2 comes up, the next 1.6-3.2 s after the last began,
///                        each about 0.42 s long. Every screen that tears tears with it, so a room's screens break up
///                        together (one cause), each in its own place.
///   <see cref="Soft"/>   Reduce flashing: no tears, no moving grain; the rest at a lower strength (consumers soften).
/// Photosafety (systems.json P4, RELAY section 9.5): nothing here may make a screen flash more than 3 times a second; the
/// tear schedule alone gives at most one change pair per 1.6 s.
/// Globals for shaders: _FR_Interference = (Level, Tear, Clock in seconds wrapped at 600, Soft 0/1), _FR_InterferenceTear =
/// the current tear's index (a seed for its place). Written only when they change; zero outside a warning.
/// </summary>
public static class FrontRoomsInterference
{
    /// <summary>Level at warning stage 1 (light) and at stage 2 or a lock-on (strong).</summary>
    public const float StageOneLevel = .4f, StageTwoLevel = 1f;
    /// <summary>The spring's smooth times (Mathf.SmoothDamp): 90 % in about 1.95 x these, so ~0.8 s in and ~2.1 s out.</summary>
    public const float RiseSmoothSeconds = .4f, FallSmoothSeconds = 1.1f;
    /// <summary>Tears: Level at or over this, the gap from one tear's start to the next, and one tear's length.</summary>
    public const float TearMinLevel = .6f, TearGapMin = 1.6f, TearGapMax = 3.2f, TearSeconds = .42f;
    /// <summary>The first tear of a stage-2 run comes at least this long after tears are allowed (the phone keeps its band
    /// starts 0.9 s apart, so a light band of stage 1 never takes the place of the first shared tear).</summary>
    public const float FirstTearWait = .9f;
    const float TearRise = .12f, TearHold = .12f;
    const float ClockWrap = 600f;

    /// <summary>0..1, eased: 0 none, <see cref="StageOneLevel"/> at stage 1, 1 at stage 2 or a lock-on.</summary>
    public static float Level { get; private set; }
    /// <summary>The stage the screens follow now, un-eased: 0, 1 or 2 (a lock-on counts as 2).</summary>
    public static int Stage { get; private set; }
    /// <summary>0..1, the current sync tear's envelope (0 between tears, at stage 1 and with Reduce flashing).</summary>
    public static float Tear { get; private set; }
    /// <summary>How many tears this run has had; the current one's index while <see cref="Tear"/> is above 0.</summary>
    public static int TearCount { get; private set; }
    /// <summary>Seconds the interference has run (advances only while ticked with Level above 0), for consumers' motion.</summary>
    public static float Clock { get; private set; }
    /// <summary>Reduce flashing is on: no tears, no moving grain, everything at a lower strength.</summary>
    public static bool Soft => FrontRoomsSettings.ReduceFlashing;
    /// <summary>True while anything shows (Level above 0).</summary>
    public static bool Active => Level > 0f;

    /// <summary>The stage the screens follow changed (0, 1, 2), raised inside <see cref="Tick"/> and by <see cref="Clear"/>.</summary>
    public static event Action<int> StageChanged;
    /// <summary>A sync tear began (its index): the phone may glitch with it; sound may listen. Raised inside <see cref="Tick"/>.</summary>
    public static event Action<int> TearBegan;

    static float velocity, tearAge = -1f, tearWait;
    static int toolsStage = -1;
    static uint rng = 0x9E3779B9u;
    static Vector4 published;
    static float publishedTear = -1f;
    static int interferenceId, tearId;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        StageChanged = null;
        TearBegan = null;
        toolsStage = -1;
        rng = 0x9E3779B9u;
        Reset(false);
    }

    /// <summary>
    /// Once per playing frame (the game, after the warning lamps): the hunter's warning stage while it is released (else 0)
    /// and whether it has locked on. <paramref name="dt"/> is the game's frame time (a held world does not call this).
    /// </summary>
    public static void Tick(float dt, int warnStage, bool lockedOn)
    {
        if (dt < 0f || float.IsNaN(dt)) dt = 0f;
        var stage = toolsStage >= 0 ? toolsStage : lockedOn ? 2 : Mathf.Clamp(warnStage, 0, 2);
        if (stage != Stage)
        {
            Stage = stage;
            RaiseStage(stage);
        }
        var target = stage >= 2 ? StageTwoLevel : stage == 1 ? StageOneLevel : 0f;
        var level = Level;
        if (dt > 0f)
        {
            level = Mathf.SmoothDamp(level, target, ref velocity, target > level ? RiseSmoothSeconds : FallSmoothSeconds, Mathf.Infinity, dt);
            if (target <= 0f && level < .002f) { level = 0f; velocity = 0f; }
        }
        Level = Mathf.Clamp01(level);
        if (Level > 0f) Clock = (Clock + dt) % ClockWrap;
        else Clock = 0f;
        StepTear(dt, stage);
        Publish();
    }

    /// <summary>A run torn down (or restarted): everything to 0 at once, the shader globals too.</summary>
    public static void Clear() => Reset(true);

    /// <summary>Tools and capture harnesses: follow this stage (0-2) whatever the game passes; -1 gives the game back.</summary>
    public static void ForceStageForTools(int stage) => toolsStage = stage < 0 ? -1 : Mathf.Clamp(stage, 0, 2);

    /// <summary>Tools: seed the tear schedule (captures repeat exactly with the same seed).</summary>
    public static void SeedForTools(uint seed) => rng = seed == 0u ? 0x9E3779B9u : seed;

    /// <summary>The level a stage settles at (0, <see cref="StageOneLevel"/>, <see cref="StageTwoLevel"/>).</summary>
    public static float LevelOf(int stage) => stage >= 2 ? StageTwoLevel : stage == 1 ? StageOneLevel : 0f;

    static void Reset(bool raise)
    {
        var had = Stage;
        Level = 0f;
        Stage = 0;
        Tear = 0f;
        TearCount = 0;
        Clock = 0f;
        velocity = 0f;
        tearAge = -1f;
        tearWait = 0f;
        Publish(true);
        if (raise && had != 0) RaiseStage(0);
    }

    static void StepTear(float dt, int stage)
    {
        var allowed = stage >= 2 && Level >= TearMinLevel && !Soft;
        // Reduce flashing switched on mid-tear: the tear goes at once (a soft screen never tears)
        if (Soft) tearAge = -1f;
        if (tearAge >= 0f)
        {
            tearAge += dt;
            if (tearAge >= TearSeconds) { tearAge = -1f; Tear = 0f; }
            else Tear = Envelope(tearAge) * (allowed ? 1f : Mathf.Clamp01(Level));
        }
        if (!allowed)
        {
            // the first tear of a stage-2 run waits a beat after the screens have come up
            tearWait = Mathf.Max(tearWait, FirstTearWait);
            if (tearAge < 0f) Tear = 0f;
            return;
        }
        tearWait -= dt;
        if (tearAge < 0f && tearWait <= 0f)
        {
            tearAge = 0f;
            TearCount++;
            tearWait = Mathf.Lerp(TearGapMin, TearGapMax, Next01());
            Tear = 0f;
            var began = TearBegan;
            if (began != null)
            {
                try { began(TearCount); }
                catch (Exception e) { Debug.LogException(e); }
            }
        }
    }

    // 0 -> 1 in TearRise (smoothstep), held TearHold, back to 0 by TearSeconds (smoothstep)
    static float Envelope(float t)
    {
        if (t <= 0f || t >= TearSeconds) return 0f;
        if (t < TearRise) return Smooth(t / TearRise);
        if (t < TearRise + TearHold) return 1f;
        return 1f - Smooth((t - TearRise - TearHold) / (TearSeconds - TearRise - TearHold));
    }

    static float Smooth(float x)
    {
        x = Mathf.Clamp01(x);
        return x * x * (3f - 2f * x);
    }

    // xorshift32: deterministic per seed, no allocation, no UnityEngine.Random state touched
    static float Next01()
    {
        var x = rng;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng = x;
        return (x & 0xFFFFFFu) / 16777216f;
    }

    static void RaiseStage(int stage)
    {
        var changed = StageChanged;
        if (changed == null) return;
        try { changed(stage); }
        catch (Exception e) { Debug.LogException(e); }
    }

    static void Publish(bool force = false)
    {
        if (interferenceId == 0)
        {
            interferenceId = Shader.PropertyToID("_FR_Interference");
            tearId = Shader.PropertyToID("_FR_InterferenceTear");
        }
        var v = new Vector4(Level, Tear, Clock, Soft ? 1f : 0f);
        // nothing to write while nothing shows (the clock rests at 0 too)
        if (!force && v == published) return;
        published = v;
        Shader.SetGlobalVector(interferenceId, v);
        float seed = TearCount;
        if (force || seed != publishedTear)
        {
            publishedTear = seed;
            Shader.SetGlobalFloat(tearId, seed);
        }
    }
}
