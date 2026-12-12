//-----------------------------------------------------------------------------
// Configuration
//-----------------------------------------------------------------------------

namespace UnityEngine.Rendering.Universal
{
    /// <summary>
    /// Project-wide shader configuration options.
    /// </summary>
    /// <remarks>This enum will generate the proper shader defines.</remarks>
    ///<seealso cref="ShaderConfig"/>
    [GenerateHLSL]
    public static class ShaderOptions
    {
        /// <summary>Max number of lights supported on mobile with OpenGL 3.0 and below.</summary>
        public const int k_MaxVisibleLightCountLowEndMobile = 16;

        /// <summary>Max number of lights supported on mobile, OpenGL, and WebGPU platforms.</summary>
        /// <remarks>FrontRooms (2026-12-11, this embedded copy): 128 where shaders compile for Metal with SHADER_API_MOBILE, so an
        /// iPhone or iPad lights its lamps as far out as the desktop does (Red 12-11 16:07; the tech-art brief 12-11 16:2x); 32
        /// elsewhere (WebGL, Android, a Windows or Linux Editor). It must equal MAX_VISIBLE_LIGHT_COUNT_MOBILE as
        /// ShaderConfig.custom.hlsl sets it for the same build, or URP's light buffers and its shaders disagree. The macOS
        /// Editor always compiles shaders for Metal, so it is 128 there for every build target (URP reads it only when the
        /// target defines SHADER_API_MOBILE); a player takes it from its platform. Re-embed on every URP upgrade.</remarks>
#if UNITY_EDITOR_OSX || (!UNITY_EDITOR && (UNITY_IOS || UNITY_TVOS || UNITY_VISIONOS))
        public const int k_MaxVisibleLightCountMobile = 128;
#else
        public const int k_MaxVisibleLightCountMobile = 32;
#endif

        /// <summary>Max number of lights supported on desktop platforms.</summary>
        public const int k_MaxVisibleLightCountDesktop = 256;

        /// <summary> Switch fog keywords (FOG_LINEAR, FOG_EXP and FOG_EXP2) to dynamic branching.</summary>
        /// <remarks> For more information on dynamic branches, refer to [Shader Branching](https://docs.unity3d.com/Manual/shader-branching.html).</remarks>
        public const int k_UseDynamicBranchFogKeyword = 0;
    }
}
