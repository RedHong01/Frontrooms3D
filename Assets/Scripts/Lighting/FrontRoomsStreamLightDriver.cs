using UnityEngine;
using UnityEngine.SceneManagement;

/// <summary>
/// Ticks the title stream's light gate and room tone (Lighting line; W/lighting/title/T1_title_audit.md 5.1, 5.2, 5.4; see
/// FrontRoomsStreamLight). One hidden DontDestroyOnLoad object, made once in Play mode after the first scene has loaded; its
/// LateUpdate runs after every Update (the game's stream Tick: doors, lamps, recycle, rebase, the handoff and the start door's
/// fade) and before rendering, so each frame renders the stream as it stands in that frame.
///
/// Each LateUpdate: the live stream (the one Initialize ran on last and that is not destroyed: FrontRoomsRoomStream.LightGateLive,
/// a static read; the stream found before while it lives; else a scene search at most every SearchFrames frames, and at once
/// after a scene load or when the stream it had is gone) gets LightGateTick: its numbers, the globals that changed, the switches,
/// the fill held or let go. A stream that is no longer the live one gets LightGateRelease (its fill hold goes; safe on a destroyed
/// stream). With no live stream both switches are written 0 once and _FR_StreamGate is cleared. The driver going (leaving Play
/// mode) and quitting do the same, so the editor's views never keep a switch at 1.
/// Nothing allocates per frame. Nothing makes sound. ASCII only.
/// </summary>
public sealed class FrontRoomsStreamLightDriver : MonoBehaviour
{
    /// <summary>Frames between scene searches while no live stream is known (the stream's own static is read every frame; a scene
    /// load and the loss of the stream search at once). Only a safety net: every live stream sets that static in Initialize.</summary>
    const int SearchFrames = 300;

    static FrontRoomsStreamLightDriver instance;

    // The stream this driver ticks: its fill hold is released through it when it stops being the live one (it may already be
    // destroyed then). Null: none.
    FrontRoomsRoomStream stream;
    int nextSearch;
    // No live stream: both switches have been written 0 and the data cleared (written once, not every frame).
    bool idle;

    /// <summary>True while the driver exists (Play mode).</summary>
    internal static bool Up => instance != null;

    /// <summary>The live stream the driver ticks, or null.</summary>
    internal static FrontRoomsRoomStream Current => instance != null && instance.stream != null ? instance.stream : null;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        // Fast Enter Play Mode keeps statics: the last session's driver is gone with its scene.
        instance = null;
        SceneManager.sceneLoaded -= OnSceneLoaded;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Boot() => Ensure();

    /// <summary>The driver, made if there is none (Play mode only).</summary>
    internal static void Ensure()
    {
        if (instance != null || !Application.isPlaying) return;
        var go = new GameObject("FrontRooms stream light (Lighting)");
        // Hidden, and destroyed with the DontDestroyOnLoad scene when Play mode ends (no DontSave flag: it never outlives Play).
        go.hideFlags = HideFlags.HideInHierarchy | HideFlags.NotEditable;
        DontDestroyOnLoad(go);
        instance = go.AddComponent<FrontRoomsStreamLightDriver>();
        SceneManager.sceneLoaded -= OnSceneLoaded;
        SceneManager.sceneLoaded += OnSceneLoaded;
    }

    /// <summary>Tools (FrontRoomsStreamLight.StreamLightForTools): the step now, the live stream looked for at once. Returns the
    /// stream ticked, or null.</summary>
    internal static FrontRoomsRoomStream TickNow()
    {
        Ensure();
        if (instance == null) return null;
        instance.nextSearch = 0;
        instance.idle = false;
        instance.Step();
        return Current;
    }

    /// <summary>Quitting: the stream's fill hold released and both switches 0 (FrontRoomsStreamLight.Quitting writes them).</summary>
    internal static void LetGo()
    {
        if (instance == null) return;
        var old = instance.stream;
        instance.stream = null;
        instance.idle = false;
        if ((object)old != null) old.LightGateRelease();
    }

    static void OnSceneLoaded(Scene scene, LoadSceneMode mode)
    {
        if (instance != null) instance.nextSearch = 0;
    }

    void LateUpdate()
    {
        if (instance == null)
        {
            // A script reload in Play mode clears the statics but keeps this object: it carries on as the driver.
            instance = this;
            SceneManager.sceneLoaded -= OnSceneLoaded;
            SceneManager.sceneLoaded += OnSceneLoaded;
        }
        if (instance != this) return;
        Step();
    }

    void OnDestroy()
    {
        if (instance != this) return;
        instance = null;
        SceneManager.sceneLoaded -= OnSceneLoaded;
        var old = stream;
        stream = null;
        if ((object)old != null) old.LightGateRelease();
        FrontRoomsStreamLight.WriteSwitches(false, false);
        FrontRoomsStreamLight.ClearData();
    }

    void Step()
    {
        var live = Live();
        if (!object.ReferenceEquals(live, stream))
        {
            // A new live stream, or none: the new one is ticked first (it takes the fill hold if its tone is on), then the old
            // one lets go, so the fill never comes back between two streams.
            var old = stream;
            stream = live;
            if (live != null)
            {
                idle = false;
                live.LightGateTick();
            }
            if ((object)old != null) old.LightGateRelease();
            if (live != null) return;
        }
        else if (live != null)
        {
            live.LightGateTick();
            return;
        }
        if (idle) return;
        idle = true;
        FrontRoomsStreamLight.WriteSwitches(false, false);
        FrontRoomsStreamLight.ClearData();
    }

    FrontRoomsRoomStream Live()
    {
        var s = FrontRoomsRoomStream.LightGateLive;
        if (s != null) return s;
        if (stream != null && stream.RoomCount > 0) return stream;
        // The stream this driver had is gone: look at once; with none known, at most every SearchFrames frames.
        if ((object)stream != null) nextSearch = 0;
        if (Time.frameCount < nextSearch) return null;
        nextSearch = Time.frameCount + SearchFrames;
        var found = FindAnyObjectByType<FrontRoomsRoomStream>();
        return found != null && found.RoomCount > 0 ? found : null;
    }
}
