#pragma once

namespace FrontRoomsPhoneOutput
{
    // The material includes Unreal's GammaCorrectionCommon.ush for the native HDR transfer functions.
    constexpr TCHAR Shader[] = TEXT(R"FR(
struct PhoneOutput
{
    float3 Gamut(float3 LinearSrgb, float3 Red, float3 Green, float3 Blue)
    {
        return Red * LinearSrgb.r + Green * LinearSrgb.g + Blue * LinearSrgb.b;
    }

    // Mode 1 is ST2084 with absolute nits. Mode 2 is signed linear scRGB with 80 nit white.
    // The compositor works in linear output primaries relative to the effective display paper white.
    float3 ReadHDR(float3 Device, float4 Domain)
    {
        if (Domain.x < 1.5)
            return ST2084ToLinear(saturate(Device)) / Domain.y;
        return Device * (UE_SCRGB_WHITE_NITS / Domain.y);
    }

    float3 WriteHDR(float3 Relative, float4 Domain)
    {
        if (Domain.x < 1.5)
            return LinearToST2084(clamp(Relative * Domain.y, 0.0, UE_PQ_WHITE_NITS));
        return Relative * (Domain.y / UE_SCRGB_WHITE_NITS);
    }
};
)FR");
}

