//
// FrontRooms (2026-12-11), beside the embedded com.unity.render-pipelines.universal-config 17.6.0. ShaderConfig.cs.hlsl includes
// this file last; Edit > Rendering > Generate Shader Includes writes that include whenever a file of this name exists, so the
// per-platform value below outlives a regeneration (which writes one value per constant).
//
// MAX_VISIBLE_LIGHT_COUNT_MOBILE: 128 where shaders compile for Metal with SHADER_API_MOBILE (iOS, tvOS and visionOS players;
// the macOS Editor with a mobile build target), 32 elsewhere (WebGL, Android, other Editors). It must equal
// ShaderOptions.k_MaxVisibleLightCountMobile in ShaderConfig.cs for the same build: URP lays its light, cookie, shadow and
// reflection-probe buffers out by the C# value and its shaders read them by this one, and the Forward+ tile buffer is sized
// from each side separately.
//
#ifndef SHADERCONFIG_CUSTOM_HLSL
#define SHADERCONFIG_CUSTOM_HLSL

#undef MAX_VISIBLE_LIGHT_COUNT_MOBILE
#if defined(SHADER_API_METAL) && defined(SHADER_API_MOBILE)
#define MAX_VISIBLE_LIGHT_COUNT_MOBILE (128)
#else
#define MAX_VISIBLE_LIGHT_COUNT_MOBILE (32)
#endif

#endif
