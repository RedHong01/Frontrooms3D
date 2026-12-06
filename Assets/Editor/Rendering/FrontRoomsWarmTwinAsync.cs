using UnityEditor;

/// <summary>
/// The warm twin's Editor async scope (line visual, title_warm twin revision R1, twin_rev_design.md section 1.3, 12-05).
/// Play compiles shader variants synchronously (FrontRoomsPlayModeShaderCompile). The twin's renders must not: tech_art's
/// probe (fill_A f1547) showed a draw inside the twin's first door-view tile compile synchronously for 254 ms on the visible
/// title, because the per-camera command bracket (FrontRoomsShaderPrecompile.OnBeginCamera / OnEndCamera) never shares one
/// submit (URP submits the camera before endCameraRendering) and misses draws outside the command stream. The twin owns its
/// Camera.Render call, so it scopes the Editor's global flag round each call instead: scope(true) before, scope(prior) after.
/// ShaderUtil.allowAsyncCompilation is a session flag (not written to ProjectSettings); two property writes a render, no
/// allocation. Set at every domain load; FrontRoomsWarmPass never clears it. ASCII only, no tuples.
/// </summary>
[InitializeOnLoad]
static class FrontRoomsWarmTwinAsync
{
    static FrontRoomsWarmTwinAsync()
    {
        FrontRoomsWarmPass.EditorAsyncScope = Swap;
    }

    // Sets allowAsyncCompilation to allow and returns what it was, so the caller can put it back.
    static bool Swap(bool allow)
    {
        var was = ShaderUtil.allowAsyncCompilation;
        if (was != allow) ShaderUtil.allowAsyncCompilation = allow;
        return was;
    }
}
