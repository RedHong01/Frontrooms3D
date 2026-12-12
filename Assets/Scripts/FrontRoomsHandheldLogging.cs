#if UNITY_IOS || UNITY_ANDROID
using UnityEngine;

/// <summary>
/// Handheld release players skip the managed stack trace Unity builds for every Debug.Log and Debug.LogWarning
/// (row H16 of Documentation/research/tech_art/50_handheld.md, on Red's decision of 2026-12-10 16:00, all as
/// recommended: 107 Log and 209 LogWarning call sites, each paying for a stack walk and its string). Error, Assert and
/// Exception keep theirs. ProjectSettings keeps ScriptOnly for every type, so the Editor, Mac and Windows players and
/// every development player do not change; Mac and Windows do not compile this file at all. ASCII; no tuples.
/// </summary>
static class FrontRoomsHandheldLogging
{
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Apply()
    {
        // The Editor is always a debug build; development players keep the traces for the Profiler and Xcode.
        if (Application.isEditor || Debug.isDebugBuild || !FrontRoomsHandheld.Active) return;
        Application.SetStackTraceLogType(LogType.Log, StackTraceLogType.None);
        Application.SetStackTraceLogType(LogType.Warning, StackTraceLogType.None);
    }
}
#endif
