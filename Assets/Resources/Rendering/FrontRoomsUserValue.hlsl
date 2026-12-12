#ifndef FRONTROOMS_USER_VALUE_INCLUDED
#define FRONTROOMS_USER_VALUE_INCLUDED
// The handheld switch and the renderer user values (game visual line; research/tech_art/50_handheld.md rows H4, H5, H14, Red
// 2026-12-10 16:00:40: all as recommended). Include after URP's Core.hlsl (unity_RendererUserValue, UnityInput.hlsl:177).
//
// FR_HANDHELD: 1 in a mobile compile (SHADER_API_MOBILE: iOS, and Android on Metal or Vulkan), 0 on the desktop and on WebGL
// (GLES3, WebGPU: its own track, RULES 5). A preprocessor constant, never a keyword: no variant is added, and a desktop compile
// sees every changed line as it was (#if FR_HANDHELD ... #else <the line as it was> #endif, or a macro that expands to the old
// name), so the desktop compiles the same programs. The one line below that defines it as 0 lets a clone force the handheld
// branches on a Mac for a test (tools only, never landed so).
//
// The user value (MeshRenderer.SetShaderUserValue, written by FrontRoomsUserValue.cs on handheld players only; per draw, so the
// renderer stays in the SRP batcher where a MaterialPropertyBlock took it out), read only where FR_HANDHELD is 1:
//   bits 31-30  kind: 0 none (the material and its property block, as before), 1 shell, 2 lens
//   shell       bits 15-0 the ceiling's world height in mm + 32768 (-32.768 .. 32.767 m), bit 16 the planar snap
//   lens        bits 29-15 the emission factor x 16384 (0 .. 1.99994; 16384 = exactly 1), bits 14-0 the dip x 32767 (32767 =
//               exactly 1). The lens's material holds its drive, the gamma colour at full level as the GPU value a block's
//               SetColor gives it (FrontRoomsUserValue.DriveOnGpu: Color.linear; Material.SetColor would pass the [HDR] colour
//               through unconverted); FRUVLensColor applies the factor where the block applied the level: to the gamma colour.
// No material property is declared here, so another shader (FrontRooms/LampGlow) can include it.
#ifndef FR_HANDHELD
    #if defined(SHADER_API_MOBILE) && !defined(SHADER_API_GLES3) && !defined(SHADER_API_WEBGPU)
        #define FR_HANDHELD 1
    #else
        #define FR_HANDHELD 0
    #endif
#endif

#if FR_HANDHELD
    #define FR_UV_KIND_SHELL 1u
    #define FR_UV_KIND_LENS 2u

    uint FRUVKind()
    {
        return unity_RendererUserValue >> 30;
    }

    // A shell value: true, with the ceiling's world height (m) and the planar snap (0 or 1). Any other kind: false.
    bool FRUVShell(out float ceilingY, out half snap)
    {
        uint u = unity_RendererUserValue;
        ceilingY = ((float)(u & 0xFFFFu) - 32768.0) * 0.001;
        snap = (half)((u >> 16) & 1u);
        return (u >> 30) == FR_UV_KIND_SHELL;
    }

    // A lens value: true, with the emission factor and the dip. Any other kind: false, factor 1 and dip 1.
    bool FRUVLens(out float factor, out half dip)
    {
        uint u = unity_RendererUserValue;
        bool lens = (u >> 30) == FR_UV_KIND_LENS;
        factor = lens ? (float)((u >> 15) & 0x7FFFu) * (1.0 / 16384.0) : 1.0;
        dip = lens ? (half)((float)(u & 0x7FFFu) * (1.0 / 32767.0)) : 1.0h;
        return lens;
    }

    // Unity's gamma <-> linear for one colour component: what MaterialPropertyBlock.SetColor (and Color.linear) apply in a
    // linear project (Mathf.GammaToLinearSpace; UnityCG.cginc's GammaToLinearSpaceExact and LinearToGammaSpaceExact, the HDR part
    // from 1 up on the pow 2.2 curve). abs() only keeps the compiler quiet: each pow is taken where its base is positive.
    float FRUVGammaToLinear(float c)
    {
        return c <= 0.04045 ? c / 12.92 : (c < 1.0 ? pow(abs((c + 0.055) / 1.055), 2.4) : pow(abs(c), 2.2));
    }

    float FRUVLinearToGamma(float c)
    {
        return c <= 0.0 ? 0.0 : (c <= 0.0031308 ? 12.92 * c : (c < 1.0 ? 1.055 * pow(abs(c), 0.4166667) - 0.055 : pow(abs(c), 0.45454545)));
    }

    // The emission colour of this draw: a lens value's drive at its factor, as a block holding the gamma colour x the factor gave
    // it (each channel back to gamma, times the factor, to linear again); the material's colour untouched for any other kind and
    // for a factor of exactly 1 (a lamp at its full level: the drive exactly as the block's SetColor gave it).
    half3 FRUVLensColor(half3 materialColor)
    {
        float factor;
        half dip;
        half3 c = materialColor;
        UNITY_BRANCH
        if (FRUVLens(factor, dip) && factor != 1.0)
        {
            float3 g = float3(FRUVLinearToGamma(materialColor.r), FRUVLinearToGamma(materialColor.g), FRUVLinearToGamma(materialColor.b)) * factor;
            c = (half3)float3(FRUVGammaToLinear(g.r), FRUVGammaToLinear(g.g), FRUVGammaToLinear(g.b));
        }
        return c;
    }
#endif
#endif // FRONTROOMS_USER_VALUE_INCLUDED
