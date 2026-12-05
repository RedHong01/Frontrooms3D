using System;
using System.Collections.Generic;
using FMODUnity;
using FrontRooms.Audio;
using UnityEngine;

/// <summary>
/// Silence under the loading curtains. Red, 2026-12-05 10:29:46 + 10:30:30 in 交互设计's chat (transcript d0f9dbc3; the second a
/// queued turn of his finishing the first): "在这个黑底黄色logo状态时，不应该有任何环境声音，只有无限流房间的画面正式出现了才有声音".
///
/// A curtain holds the silence with Set(owner, level) on every frame it shows (level 1 while it is fully up, its eased alpha
/// while it eases out, so the sound comes in with the picture) and lets go with level 0 (also from its OnDestroy or OnDisable).
/// While anyone holds it, FMOD's master bus plays at 1 - level (once FMOD's master banks are in) and Unity's own audio, heard
/// only while FMOD is not up, is paused. When the last holder lets go, the bus goes back to 1 once and is not written again:
/// nobody else writes the master bus (the pause pauses buses, EXAMINE sets the Relay and ambience buses; 技术美术 12-05 10:38,
/// with 声音设计 away until 12-10). This component is made on the first hold and runs before every other script, so it writes
/// the bus at the start of each frame: a sound started in the frame FMOD comes up is already silent when FMOD next updates.
/// It goes once nothing holds the silence and the bus is back at 1. Play mode only. Nothing here makes sound.
/// </summary>
[DefaultExecutionOrder(-32000)]
public sealed class FrontRoomsCurtainSilence : MonoBehaviour
{
    static readonly Dictionary<object, float> holders = new Dictionary<object, float>();
    static FrontRoomsCurtainSilence runner;
    // The master bus was written below 1 (it must be given back), and Unity's listener is paused by this silence.
    static bool busLowered, listenerPaused;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        holders.Clear();
        runner = null;
        busLowered = listenerPaused = false;
    }

    /// <summary>True while any curtain holds the silence.</summary>
    public static bool Held => holders.Count > 0;

    /// <summary>The silence now, the strongest hold: 1 nothing of the scene is heard, 0 everything is.</summary>
    public static float Level
    {
        get
        {
            var level = 0f;
            foreach (var v in holders.Values) if (v > level) level = v;
            return level;
        }
    }

    /// <summary><paramref name="owner"/>'s silence: 1 full, between them partly, 0 lets go. Play mode only; a null owner is ignored.</summary>
    public static void Set(object owner, float level)
    {
        if (owner == null || !Application.isPlaying) return;
        if (level > 0f) holders[owner] = Mathf.Min(1f, level);
        else if (!holders.Remove(owner)) return;
        if (holders.Count > 0 && runner == null)
        {
            var go = new GameObject("FrontRooms curtain silence") { hideFlags = HideFlags.HideInHierarchy };
            DontDestroyOnLoad(go);
            runner = go.AddComponent<FrontRoomsCurtainSilence>();
        }
        Apply();
    }

    static void Apply()
    {
        var level = Level;
        var pause = level > 0f;
        if (pause != listenerPaused)
        {
            AudioListener.pause = pause;
            listenerPaused = pause;
        }
        if (level > 0f || busLowered) WriteBus(1f - level);
        if (level <= 0f && !busLowered && runner != null)
        {
            var done = runner;
            runner = null;
            Destroy(done.gameObject);
        }
    }

    // The master bus, once FMOD is up with its master banks; before that FMOD plays nothing, and a later frame writes it.
    static void WriteBus(float volume)
    {
        if (FrontRoomsFmod.Failed || !RuntimeManager.IsInitialized || !RuntimeManager.HaveMasterBanksLoaded) return;
        try
        {
            if (RuntimeManager.GetBus(SoundIds.BusMaster).setVolume(volume) == FMOD.RESULT.OK) busLowered = volume < 1f;
        }
        catch (Exception)
        {
            // No master bus yet: the next frame tries again.
        }
    }

    void Update() => Apply();

    void OnDestroy()
    {
        if (runner == this) runner = null;
    }
}
