using System;
using System.Collections.Generic;
using UnityEditor.Build;
using UnityEditor.Rendering;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Player builds: drops the lit variants the game never draws from the two shaders that take nearly all of a cold compile, so
/// each platform compiles a quarter of them (FrontRooms/Surface ForwardLit: 2176 fragment variants become 544; Red 2026-12-20).
///   - No fog: FrontRoomsLook turns RenderSettings.fog on (ExponentialSquared) for the whole session and nothing turns it off.
///   - Main light shadow cascades: the one directional light (the ambient fill, FrontRooms3DGame) casts no shadow, so URP takes
///     its empty shadow map path and sets _MAIN_LIGHT_SHADOWS, never _MAIN_LIGHT_SHADOWS_CASCADE.
/// None of the 627 lit Surface variants in the traced lists (Resources/ShaderPrewarm, Editor/ShaderPrewarm) is fogless or
/// cascaded. Before a scene turns fog off or a directional light casts shadows, take its rule out here: the player would
/// otherwise draw with the nearest variant that is left (fogged, one cascade). The editor compiles on demand, unchanged.
/// </summary>
public sealed class FrontRoomsVariantStripper : IPreprocessShaders
{
    static readonly string[] LitShaders = { "FrontRooms/Surface", "FrontRooms/Glass" };
    const string LitPass = "ForwardLit";

    public int callbackOrder => 0;

    public void OnProcessShader(Shader shader, ShaderSnippetData snippet, IList<ShaderCompilerData> data)
    {
        if (shader == null || snippet.passName != LitPass || Array.IndexOf(LitShaders, shader.name) < 0) return;
        var fog = new ShaderKeyword("FOG_EXP2");
        var oneCascade = new ShaderKeyword("_MAIN_LIGHT_SHADOWS");
        var cascades = new ShaderKeyword("_MAIN_LIGHT_SHADOWS_CASCADE");
        // A rule only runs where the variant it keeps is in the list, so it can never leave a stage empty.
        bool hasFog = false, hasOneCascade = false;
        for (var i = 0; i < data.Count; i++)
        {
            var keys = data[i].shaderKeywordSet;
            hasFog |= keys.IsEnabled(fog);
            hasOneCascade |= keys.IsEnabled(oneCascade);
        }
        for (var i = data.Count - 1; i >= 0; i--)
        {
            var keys = data[i].shaderKeywordSet;
            if ((hasFog && !keys.IsEnabled(fog)) || (hasOneCascade && keys.IsEnabled(cascades))) data.RemoveAt(i);
        }
    }
}
