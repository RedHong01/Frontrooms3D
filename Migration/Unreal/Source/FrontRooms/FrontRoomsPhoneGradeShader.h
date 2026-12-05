#pragma once

namespace FrontRoomsPhoneGrade
{
    constexpr TCHAR InvertShader[] = TEXT(R"FR(
struct PhoneGrade
{
    float3 Sample(Texture3D Lut, SamplerState Sampler, float3 Address, float Size, float Scale, float4 Domain)
    {
        float3 Device = Lut.SampleLevel(Sampler, (saturate(Address) * (Size - 1.0) + .5) / Size, 0).rgb * Scale;
        PhoneOutput Output;
        return Domain.x > .5 ? Output.ReadHDR(Device, Domain) : Device;
    }

    float3 Solve(float3 X, float3 Y, float3 Z, float3 B)
    {
        float3 YZ = cross(Y, Z);
        float Det = dot(X, YZ);
        return abs(Det) > 1e-12 ? float3(dot(B, YZ), dot(X, cross(B, Z)), dot(X, cross(Y, B))) / Det : B;
    }

    float3 Invert(float3 Display, float3 Linear, Texture3D Lut, SamplerState Sampler,
        float4 TintAndScale, float4 ViewVignette, float3 VignetteColor, float2 ScreenUV,
        float4 Domain, float3 Red, float3 Green, float3 Blue)
    {
        uint Width, Height, Depth;
        Lut.GetDimensions(Width, Height, Depth);
        if (Width < 8 || Width != Height || Width != Depth || TintAndScale.w <= 0.0)
            return Linear;

        PhoneOutput Output;
        float3 Target = Domain.x > .5 ? Output.Gamut(Linear, Red, Green, Blue) : Display;
        float3 SceneGuess = Domain.x > .5 ? Linear * (Domain.y / 100.0) : Linear;
        // The LUT's input shaper is independent of the display transfer function.
        const float Grey = 444.0 / 1023.0;
        const float Black = .18 * exp2(-Grey * 14.0);
        const float H = 1.0 / 128.0;
        float3 Address = Domain.z > .5 ? LinearToST2084(clamp(SceneGuess * 100.0, 0.0, UE_PQ_WHITE_NITS)) :
            saturate(log2((SceneGuess + Black) / .18) / 14.0 + Grey);
        [loop] for (int I = 0; I < 5; ++I)
        {
            float3 At = Sample(Lut, Sampler, Address, Width, TintAndScale.w, Domain);
            float3 Step = lerp(H.xxx, -H.xxx, step(.9, Address));
            float3 X = (Sample(Lut, Sampler, Address + float3(Step.x, 0, 0), Width, TintAndScale.w, Domain) - At) / Step.x;
            float3 Y = (Sample(Lut, Sampler, Address + float3(0, Step.y, 0), Width, TintAndScale.w, Domain) - At) / Step.y;
            float3 Z = (Sample(Lut, Sampler, Address + float3(0, 0, Step.z), Width, TintAndScale.w, Domain) - At) / Step.z;
            float3 Residual = Target - At;
            float3 Delta = Solve(X, Y, Z, Residual);
            float3 Held = max(step(Address, 1e-5) * step(Delta, 0.0), step(1.0 - 1e-5, Address) * step(0.0, Delta));
            if (any(Held > 0.0))
            {
                X *= 1.0 - Held.x;
                Y *= 1.0 - Held.y;
                Z *= 1.0 - Held.z;
                Delta = Solve(float3(dot(X, X) + Held.x, dot(Y, X), dot(Z, X)),
                    float3(dot(X, Y), dot(Y, Y) + Held.y, dot(Z, Y)),
                    float3(dot(X, Z), dot(Y, Z), dot(Z, Z) + Held.z),
                    float3(dot(X, Residual), dot(Y, Residual), dot(Z, Residual)));
            }
            Address = saturate(Address + clamp(Delta, -.25, .25));
        }
        float Aspect = ViewVignette.x;
        float2 Position = (ScreenUV * float2(2,-2) + float2(-1,1)) * float2(1, Aspect) *
            sqrt(2.0 / (1.0 + Aspect * Aspect));
        Position = (Position - (ViewVignette.zw - .5)) * ViewVignette.y;
        float V = rcp(1.0 + dot(Position, Position));
        float3 Vignette = lerp(VignetteColor, 1.0.xxx, V * V);
        float3 Scene = Domain.z > .5 ? ST2084ToLinear(Address) * .01 :
            max(.18 * exp2((Address - Grey) * 14.0) - Black, 0.0);
        return Scene / max(TintAndScale.xyz * Vignette, .05);
    }
};
)FR");
}
