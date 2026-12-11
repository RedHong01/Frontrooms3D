#include "FrontRoomsPhoneDockedPanel.h"

#include "FrontRoomsPhoneVisuals.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "ImageCore.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/VolumeTexture.h"
#include "FrontRoomsPhoneGradeShader.h"
#include "FrontRoomsPhoneOutputShader.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionEyeAdaptationInverse.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionScreenPosition.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsPhoneDockedPanel
{
    namespace
    {
        using namespace FrontRoomsPhoneLcdOptics;
        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/Phone/Materials/");
        constexpr TCHAR PanelName[] = TEXT("M_PhoneDockedOptics");
        constexpr TCHAR LayerName[] = TEXT("M_PhoneRegisteredOptics");
        constexpr TCHAR PreviewName[] = TEXT("M_PhonePreviewOptics");
        constexpr TCHAR StripName[] = TEXT("T_PhoneStripCpu");
        constexpr TCHAR LegendsName[] = TEXT("T_PhoneLegendsCpu");
        constexpr int32 StripWidth = Width * StripScale;
        constexpr int32 StripHeight = StripRows * StripScale;

        const FName DotParameter(TEXT("PhoneDots"));
        const FName StripParameter(TEXT("PhoneStrip"));
        const FName BacklightParameter(TEXT("PhoneBacklight"));
        const FName LookParameter(TEXT("PhoneLook"));
        const FName DeadParameter(TEXT("PhoneDead"));
        const FName ReduceParameter(TEXT("PhoneReduceScreenEffects"));
        const FName RaisedParameter(TEXT("PhoneRaisedOptics"));
        const FName RaisedWeightParameter(TEXT("PhoneRaisedWeight"));

        // Part locations from Assets/Resources/Phone/PhoneStrip.json.
        // Every part on this sheet begins at source column 0.
        struct FPart { int32 SourceY, Width, Height, X, Y; };
        constexpr FPart Battery{0, 345, 109, 48, 18};
        constexpr FPart Bars[] = {
            {111, 27, 64, 73, 40}, {177, 27, 64, 108, 40}, {243, 26, 64, 144, 40}, {309, 27, 64, 179, 40},
            {375, 27, 64, 214, 40}, {441, 27, 64, 250, 40}, {507, 27, 64, 285, 40}, {573, 26, 64, 321, 40}
        };
        constexpr FPart Segments[] = {
            {639, 40, 14, 20, 18}, {655, 18, 41, 52, 28}, {698, 18, 41, 47, 75}, {741, 40, 15, 11, 112},
            {758, 18, 41, 1, 75}, {801, 17, 41, 6, 28}, {844, 40, 14, 15, 65}
        };
        struct FStripMarket
        {
            const TCHAR* Code;
            int32 Places[8];
            FPart Legend;
        };

        // Generated from the Unity 2472238a PhoneStrip.json languages table.
        // Git blob 6bed0e5d26d9cfa2f6918bc8edb3460e1b362778; legend coverage is in PhoneLegends.png.
        constexpr FStripMarket Markets[] = {
            {TEXT("en"), {534, 618, 702, 786, 870, 954, 1038, 1122}, {0, 335, 88, 1341, 28}},
            {TEXT("de"), {473, 557, 641, 725, 809, 893, 977, 1061}, {90, 461, 84, 1216, 30}},
            {TEXT("es"), {467, 551, 635, 719, 803, 887, 971, 1055}, {176, 477, 111, 1202, 5}},
            {TEXT("fr"), {534, 618, 702, 786, 870, 954, 1038, 1122}, {289, 199, 116, 1478, 16}},
            {TEXT("pt-BR"), {534, 618, 702, 786, 870, 954, 1038, 1122}, {407, 227, 128, 1450, 16}},
            {TEXT("ru"), {487, 571, 655, 739, 823, 907, 991, 1075}, {537, 430, 88, 1244, 28}},
            {TEXT("ja"), {534, 618, 702, 786, 870, 954, 1038, 1122}, {627, 204, 101, 1475, 21}},
            {TEXT("ko"), {456, 540, 624, 708, 792, 876, 960, 1044}, {730, 499, 100, 1179, 22}},
            {TEXT("zh-Hans"), {534, 618, 702, 786, 870, 954, 1038, 1122}, {832, 314, 101, 1364, 21}},
            {TEXT("zh-Hant"), {534, 618, 702, 786, 870, 954, 1038, 1122}, {935, 315, 103, 1363, 19}},
        };
        const TCHAR* const DigitSegments[] = {TEXT("abcdef"), TEXT("bc"), TEXT("abdeg"), TEXT("abcdg"), TEXT("bcfg"),
            TEXT("acdfg"), TEXT("acdefg"), TEXT("abc"), TEXT("abcdefg"), TEXT("abcdfg")};

        template<class T>
        T* Asset(const TCHAR* NameOfAsset)
        {
            const FString Path = FString::Printf(TEXT("%s%s.%s"), Folder, NameOfAsset, NameOfAsset);
            return LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        bool SourceCoverage(const FImage& Image, int32 MinWidth, int32 MinHeight)
        {
            return (Image.Format == ERawImageFormat::G8 || Image.Format == ERawImageFormat::BGRA8) &&
                Image.NumSlices == 1 && Image.SizeX >= MinWidth && Image.SizeY >= MinHeight;
        }

        void CompositePart(TArray<uint8>& Output, const FImage& Image, const FPart& Part,
                           int32 Channel, int32 Place = 0)
        {
            const bool bSingleChannel = Image.Format == ERawImageFormat::G8;
            const int32 X0 = Part.X + Place;
            const int32 Bottom = FMath::Min(StripHeight, Part.Y + Part.Height);
            const int32 Right = FMath::Min(StripWidth, X0 + Part.Width);
            for (int32 Y = Part.Y; Y < Bottom; ++Y)
            for (int32 X = X0; X < Right; ++X)
            {
                const int32 Source = (Part.SourceY + Y - Part.Y) * Image.SizeX + X - X0;
                const uint8 Value = bSingleChannel ? Image.RawData[Source] : Image.RawData[Source * 4 + 2];
                uint8& Coverage = Output[(Y * StripWidth + X) * 2 + Channel];
                Coverage = FMath::Max(Coverage, Value);
            }
        }

        FString DateString(const FFrontRoomsPhoneLcdFrame& Frame)
        {
            return Frame.WrongDate.IsEmpty()
                ? FString::Printf(TEXT("%02d-%02d-90"), Frame.Date / 100, Frame.Date % 100) : Frame.WrongDate.Left(8);
        }

        TArray<uint8> ComposeStrip(const FString& Date, int32 ChargedSegments, bool bShowBattery, const FStripMarket& Market)
        {
            const auto* Parts = Asset<UTexture2D>(StripName);
            const auto* Legends = Asset<UTexture2D>(LegendsName);
            const FSharedImageConstRef Shapes = Parts ? Parts->GetCPUCopy() : FSharedImageConstRef();
            const FSharedImageConstRef Letters = Legends ? Legends->GetCPUCopy() : FSharedImageConstRef();
            if (!Shapes || !Letters || !SourceCoverage(*Shapes.GetReference(), 345, 858) ||
                !SourceCoverage(*Letters.GetReference(), Market.Legend.Width, Market.Legend.SourceY + Market.Legend.Height))
                return {};

            TArray<uint8> Output;
            Output.SetNumZeroed(StripWidth * StripHeight * 2);
            if (bShowBattery)
            {
                CompositePart(Output, *Shapes.GetReference(), Battery, 0);
                for (int32 Index = 0; Index < UE_ARRAY_COUNT(Bars); ++Index)
                    CompositePart(Output, *Shapes.GetReference(), Bars[Index], Index < ChargedSegments ? 0 : 1);
            }
            for (int32 Place = 0; Place < UE_ARRAY_COUNT(Market.Places); ++Place)
            {
                const TCHAR Char = Place < Date.Len() ? Date[Place] : TEXT(' ');
                const FStringView Lit(Char >= TEXT('0') && Char <= TEXT('9') ? DigitSegments[Char - TEXT('0')]
                    : Char == TEXT('-') ? TEXT("g") : TEXT(""));
                for (int32 Segment = 0; Segment < UE_ARRAY_COUNT(Segments); ++Segment)
                {
                    int32 Found = INDEX_NONE;
                    CompositePart(Output, *Shapes.GetReference(), Segments[Segment], Lit.FindChar(TEXT('a') + Segment, Found) ? 0 : 1,
                        Market.Places[Place]);
                }
            }
            CompositePart(Output, *Letters.GetReference(), Market.Legend, 0);
            return Output;
        }

        int32 LcdSlot(const UStaticMeshComponent& Handset)
        {
            const UStaticMesh* Mesh = Handset.GetStaticMesh();
            if (!Mesh) return INDEX_NONE;
            const auto& Slots = Mesh->GetStaticMaterials();
            return Slots.IndexOfByPredicate([](const FStaticMaterial& Slot)
            {
                return Slot.MaterialSlotName == TEXT("Prop_PhoneLCD") ||
                    Slot.ImportedMaterialSlotName == TEXT("Prop_PhoneLCD") ||
                    (Slot.MaterialInterface && Slot.MaterialInterface->GetFName() == TEXT("M_Prop_PhoneLCD"));
            });
        }

        constexpr TCHAR LcdMethods[] = TEXT(R"FR(
struct LCD
{
    float Span(float Center, float Width, float Dot, float Gap)
    {
        return max(0.0, min(Center + 0.5 * Width, Dot + 1.0 - Gap) - max(Center - 0.5 * Width, Dot)) / Width;
    }

    float2 Near(Texture2D Mask, float2 P, float2 Width, float Gap, int2 Size, float MatrixTop)
    {
        int2 Center = (int2)floor(P);
        float2 Result = 0.0;
        [unroll] for (int Y = -1; Y <= 1; ++Y)
        [unroll] for (int X = -1; X <= 1; ++X)
        {
            int2 Q = Center + int2(X, Y);
            if (all(Q >= 0) && all(Q < Size))
            {
                float Fraction = Span(P.x, Width.x, Q.x, Gap) * Span(P.y, Width.y, Q.y, Gap);
                Result.x += Fraction * Mask.Load(int3(Q, 0)).r;
                if (Q.y >= MatrixTop) Result.y += Fraction;
            }
        }
        return saturate(Result);
    }

    float3 Shade(float3 Field, float3 Ink, float3 Dim, float OffScale, float OffMix, float Vignette,
                 float2 Cov, float2 Strip, float Grain, float Backlight)
    {
        float Rest = (1.0 - Cov.x) * (1.0 - Strip.y * .075) * (1.0 - Strip.x);
        float3 Display = Field * ((1.0 + (OffScale - OffMix) * Cov.y) * Rest);
        Display += Ink * (1.0 - (1.0 - OffMix * Cov.y) * Rest) + Grain;
        return lerp(Dim / 255.0, Display * Vignette / 255.0, Backlight);
    }

    float3 ToLinear(float3 Display)
    {
        Display = saturate(Display);
        return lerp(pow((Display + .055) / 1.055, 2.4), Display / 12.92, step(Display, .04045));
    }

    float DisplayHash(float2 Pixel)
    {
        float3 P = frac(float3(Pixel.xyx) * .1031);
        P += dot(P, P.yzx + 33.33);
        return frac((P.x + P.y) * P.z);
    }

    float DisplayGrain(float2 Pixel)
    {
        float U1 = max(DisplayHash(Pixel), 1e-6);
        float U2 = DisplayHash(Pixel + float2(17.13, 91.71));
        return sqrt(-2.0 * log(U1)) * cos(6.2831853 * U2);
    }

    float Hash(float2 P)
    {
        P = frac(P * float2(443.897, 441.423));
        P += dot(P, P.yx + 19.19);
        return frac((P.x + P.y) * P.x);
    }

    float Noise(float2 P)
    {
        float2 I = floor(P), F = frac(P);
        float2 U = F * F * (3.0 - 2.0 * F);
        return lerp(lerp(Hash(I), Hash(I + float2(1,0)), U.x),
                    lerp(Hash(I + float2(0,1)), Hash(I + 1.0), U.x), U.y);
    }
};
)FR");

        constexpr TCHAR PanelShader[] = TEXT(R"FR(
LCD Phone;
float2 A = (WindowUV - float2(2.0 / 46.0, 2.0 / 60.0)) / float2(42.0 / 46.0, 56.0 / 60.0);
float2 DX = ddx(A), DY = ddy(A);
uint DotWidth, DotHeight;
DotMask.GetDimensions(DotWidth, DotHeight);
int2 Size = int2(DotWidth, DotHeight);
float2 N = float2(Size);
float Density = max(1.0, floor(N.x / 144.0 + .5));
float MatrixTop = 14.0 * Density;
float StripRows = 12.0 * Density;
float2 P = A * N;
float2 W = max((abs(DX) + abs(DY)) * N, 1e-5);
float DotPx = 1.0 / max(W.x, W.y);
float Gap = (DotPx < 8.0 ? saturate(DotPx - 3.5) : .12 * DotPx) / DotPx;
bool IsRaised = Raised > .5;
if (IsRaised)
{
    // Held dot footprints use the stepped gap at the nearest 1/256 screen pixel.
    float RoundedDotPx = max(floor(256.0 / max(W.x, W.y) + .5), 1.0) / 256.0;
    Gap = RoundedDotPx < 4.0 ? 0.0 : (RoundedDotPx < 8.0 ? 1.0 / RoundedDotPx : .12);
}
float Far = saturate((max(W.x, W.y) - 1.5) / .75);
float Coverage = (1.0 - Gap) * (1.0 - Gap);
float InX = saturate((min(P.x + .5 * W.x, N.x) - max(P.x - .5 * W.x, 0.0)) / W.x);
float InMatrix = saturate((min(P.y + .5 * W.y, N.y) - max(P.y - .5 * W.y, MatrixTop)) / W.y) * InX;
float2 Near = Far < 1.0 ? Phone.Near(DotMask, P, min(W, 2.0), Gap, Size, MatrixTop) : 0.0;
float InY = saturate((min(P.y + .5 * W.y, N.y) - max(P.y - .5 * W.y, 0.0)) / W.y);
float InkFar = DotMask.SampleGrad(DotMaskSampler, saturate(A), DX, DY).r * Coverage;
if (!IsRaised) InkFar *= InX * InY;
float2 Cov = lerp(Near, float2(InkFar, Coverage * InMatrix), Far);
float2 StripUV = A * float2(1.0, 16.0);
float2 Strip = 0.0;
[branch] if (IsRaised)
{
    if (P.y - .5 * W.y < StripRows)
    {
        // Match the raised glass's 4x4 footprint taps and fractional mip selection.
        float2 DU = W / float2(N.x, StripRows);
        uint StripWidth, StripHeight;
        StripMask.GetDimensions(StripWidth, StripHeight);
        float2 Texels = DU * float2(StripWidth, StripHeight);
        float Mip = max(0.0, log2(max(Texels.x, Texels.y) * .25));
        [unroll] for (int Y = 0; Y < 4; ++Y)
        [unroll] for (int X = 0; X < 4; ++X)
            Strip += StripMask.SampleLevel(StripMaskSampler,
                saturate(StripUV + (float2(X,Y) - 1.5) * .25 * DU), Mip).rg;
        Strip *= (1.0 / 16.0) * saturate((StripRows - (P.y - .5 * W.y)) / W.y) * InX;
    }
}
else
{
    float InStrip = saturate((min(P.y + .5 * W.y, StripRows) - max(P.y - .5 * W.y, 0.0)) / W.y) * InX;
    Strip = StripMask.SampleGrad(StripMaskSampler, saturate(StripUV),
                                DX * float2(1.0, 16.0), DY * float2(1.0, 16.0)).rg * InStrip;
}

float2 R = A * 2.0 - 1.0;
float Radius2 = .5 * dot(R, R);
float BrightVignette = 1.0 - .07 * Radius2;
float DimVignette = 1.0 - .10 * Radius2;
float DisplayGrain = IsRaised ? Phone.DisplayGrain(floor(P / W)) : 0.0;
if (IsRaised)
{
    Cov *= RaisedWeight;
    Strip *= RaisedWeight;
    DisplayGrain *= RaisedWeight;
}
float3 Bright = Phone.Shade(float3(126,206,190), float3(11,36,40), float3(20,25,24),
                            -.05, 0.0, BrightVignette, Cov, Strip, 2.0 * DisplayGrain, Backlight);
float3 Dim = Phone.Shade(float3(6,16,15), float3(112,226,202), float3(5,8,8),
                         0.0, .06, DimVignette, Cov, Strip, 1.5 * DisplayGrain, Backlight);
float3 Display = lerp(Bright, Dim, Look);
float3 Linear = Phone.ToLinear(Display);

float KeepGlare = 1.0;
if (IsRaised && Dead < 1.0)
{
    float3 UnderBright = lerp(float3(20,25,24), float3(126,206,190) * BrightVignette, Backlight);
    float3 UnderDim = lerp(float3(5,8,8), float3(6,16,15) * DimVignette, Backlight);
    float3 Under = Phone.ToLinear(lerp(UnderBright, UnderDim, Look) / 255.0);
    float3 Ratio = Linear / max(Under, 1e-6);
    KeepGlare = saturate(min(Ratio.x, min(Ratio.y, Ratio.z)));
}

float2 Millimetres = WindowUV * float2(46,60);
float2 Footprint = max(fwidth(Millimetres), 1e-6);
float GrainMix = saturate((.22 / max(Footprint.x, Footprint.y) - 2.0) * .5);
float Grain = 1.0 + .039 * GrainMix * (2.0 * Phone.Noise(Millimetres / .22) - 1.0);
float2 Edge = min(Millimetres, float2(46,60) - Millimetres);
Recess = lerp(.55, 1.0, smoothstep(0.0, 1.4 * 1.6, min(Edge.x, Edge.y)));
PanelAlbedo = float3(.30, .35, .33) * Grain * Recess * Dead;
float Smudges = .65 * Phone.Noise(Millimetres / 7.0) + .35 * Phone.Noise(Millimetres / 2.3 + 17.0);
CoatRoughness = .14 + .25 * .35 * smoothstep(.50, .85, Smudges);
Coat = (1.0 - Reduce) * KeepGlare;
PanelSpecular = .5 * (1.0 - Reduce * (1.0 - Dead)) * KeepGlare;
if (IsRaised && Dead < 1.0 && ToneTintScale.w > 0.0)
{
    PhoneGrade Grade;
    Linear = Grade.Invert(saturate(Display), Linear, ToneLut, ToneLutSampler,
        ToneTintScale, ToneVignette, ToneVignetteColor, WindowScreenUV, OutputDomain,
        OutputRed, OutputGreen, OutputBlue);
}
return Linear * (1.0 - Dead);
)FR");

#if WITH_EDITOR
        constexpr TCHAR PreviewShader[] = TEXT(R"FR(
LCD Phone;
uint DotWidth, DotHeight;
DotMask.GetDimensions(DotWidth, DotHeight);
int2 Size = int2(DotWidth, DotHeight);
float2 N = float2(Size);
float Density = max(1.0, floor(N.x / 144.0 + .5));
float MatrixTop = 14.0 * Density;
float StripRows = 12.0 * Density;
float2 P = UV * N;
float2 W = max(fwidth(P), 1e-4);
float PD = max(floor(256.0 / max(W.x, W.y) + .5), 1.0) / 256.0;
float Gap = PD < 4.0 ? 0.0 : (PD < 8.0 ? 1.0 / PD : .12);
float2 Cov = Phone.Near(DotMask, P, W, Gap, Size, MatrixTop);

float2 Strip = 0.0;
[branch] if (P.y - .5 * W.y < StripRows)
{
    float2 DU = W / float2(N.x, StripRows);
    float2 StripUV = UV * float2(1.0, 16.0);
    uint StripWidth, StripHeight;
    StripMask.GetDimensions(StripWidth, StripHeight);
    float2 Texels = DU * float2(StripWidth, StripHeight);
    float Mip = max(0.0, log2(max(Texels.x, Texels.y) * .25));
    [unroll] for (int Y = 0; Y < 4; ++Y)
    [unroll] for (int X = 0; X < 4; ++X)
        Strip += StripMask.SampleLevel(StripMaskSampler,
            saturate(StripUV + (float2(X,Y) - 1.5) * .25 * DU), Mip).rg;
    Strip *= (1.0 / 16.0) * saturate((StripRows - (P.y - .5 * W.y)) / W.y);
}

float2 Radius = UV * 2.0 - 1.0;
float Radius2 = .5 * dot(Radius, Radius);
float Grain = Phone.DisplayGrain(floor(P / W));
float3 Bright = Phone.Shade(float3(126,206,190), float3(11,36,40), float3(20,25,24),
    -.05, 0.0, 1.0 - .07 * Radius2, Cov, Strip, 2.0 * Grain, 1.0);
float3 Dim = Phone.Shade(float3(6,16,15), float3(112,226,202), float3(5,8,8),
    0.0, .06, 1.0 - .10 * Radius2, Cov, Strip, 1.5 * Grain, 1.0);
return Phone.ToLinear(lerp(Bright, Dim, Look));
)FR");

        constexpr TCHAR RegisteredShader[] = TEXT(R"FR(
LCD Phone;
float2 A = (ScreenUV - Rect.xy) / max(Rect.zw, 1e-6);
uint DotWidth, DotHeight;
DotMask.GetDimensions(DotWidth, DotHeight);
int2 Size = int2(DotWidth, DotHeight);
float2 N = float2(Size);
float Density = max(1.0, floor(N.x / 144.0 + .5));
float MatrixTop = 14.0 * Density;
float StripRows = 12.0 * Density;
float2 P = A * N;
float2 W = max(fwidth(P), 1e-4);
[branch] if (Dead > .5 || LayerOpacity <= 0.0 || any(A < 0.0) || any(A >= 1.0))
    return SceneColor.rgb;

float PD = max(floor(256.0 / max(W.x, W.y) + .5), 1.0) / 256.0;
float Gap = PD < 4.0 ? 0.0 : (PD < 8.0 ? 1.0 / PD : .12);
float2 Cov = Phone.Near(DotMask, P, W, Gap, Size, MatrixTop);
float2 Strip = 0.0;
[branch] if (P.y - .5 * W.y < StripRows)
{
    float2 DU = W / float2(N.x, StripRows);
    float2 StripUV = A * float2(1.0, 16.0);
    uint StripWidth, StripHeight;
    StripMask.GetDimensions(StripWidth, StripHeight);
    float2 Texels = DU * float2(StripWidth, StripHeight);
    float Mip = max(0.0, log2(max(Texels.x, Texels.y) * .25));
    [unroll] for (int Y = 0; Y < 4; ++Y)
    [unroll] for (int X = 0; X < 4; ++X)
        Strip += StripMask.SampleLevel(StripMaskSampler,
            saturate(StripUV + (float2(X,Y) - 1.5) * .25 * DU), Mip).rg;
    Strip *= (1.0 / 16.0) * saturate((StripRows - (P.y - .5 * W.y)) / W.y);
}

float2 R = A * 2.0 - 1.0;
float Radius2 = .5 * dot(R, R);
float BrightVignette = 1.0 - .07 * Radius2;
float DimVignette = 1.0 - .10 * Radius2;
float Grain = Phone.DisplayGrain(floor(P / W));
float3 Bright = Phone.Shade(float3(126,206,190), float3(11,36,40), float3(20,25,24),
    -.05, 0.0, BrightVignette, Cov, Strip, 2.0 * Grain, Backlight);
float3 Dim = Phone.Shade(float3(6,16,15), float3(112,226,202), float3(5,8,8),
    0.0, .06, DimVignette, Cov, Strip, 1.5 * Grain, Backlight);
float3 Want = Phone.ToLinear(lerp(Bright, Dim, Look));
float3 UnderBright = lerp(float3(20,25,24), float3(126,206,190) * BrightVignette, Backlight);
float3 UnderDim = lerp(float3(5,8,8), float3(6,16,15) * DimVignette, Backlight);
float3 Under = Phone.ToLinear(lerp(UnderBright, UnderDim, Look) / 255.0);
float3 Ratio = Want / max(Under, 1e-6);
float Keep = saturate(min(Ratio.x, min(Ratio.y, Ratio.z)));
PhoneOutput Output;
bool HDR = OutputDomain.x > .5;
float3 Reflected = HDR ? Output.ReadHDR(SceneColor.rgb, OutputDomain) :
    (InputLinear > .5 ? SceneColor.rgb : Phone.ToLinear(SceneColor.rgb));
float3 Ink = max(Want - Keep * Under, 0.0);
if (HDR)
    Ink = Output.Gamut(Ink, OutputRed, OutputGreen, OutputBlue);
float3 Composed = lerp(Reflected, Ink + Keep * Reflected, LayerOpacity);
if (HDR)
    return Output.WriteHDR(Composed, OutputDomain);
return InputLinear > .5 ? Composed : lerp(1.055 * pow(Composed, 1.0 / 2.4) - .055, 12.92 * Composed,
    step(Composed, .0031308));
)FR");

        bool Save(UPackage& Package, UObject& Object, const FString& PackageName, bool bNew)
        {
            if (bNew) FAssetRegistryModule::AssetCreated(&Object);
            Package.MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(&Package, &Object, *Filename, Args);
        }

        bool SaveCpuAtlas(const TCHAR* ImportedName, const TCHAR* OutputName)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/Phone/%s.%s"),
                ImportedName, ImportedName);
            auto* Imported = LoadObject<UTexture2D>(nullptr, *Path);
            FImage Image;
            if (!Imported || !Imported->Source.GetMipImage(Image, 0) || !SourceCoverage(Image, 1, 1))
            {
                UE_LOG(LogTemp, Error, TEXT("Docked phone requires the exact source coverage in %s."), *Path);
                return false;
            }

            const FString PackageName = FString(Folder) + OutputName;
            auto* Package = CreatePackage(*PackageName);
            auto* Texture = Asset<UTexture2D>(OutputName);
            const bool bNew = !Texture;
            if (bNew) Texture = NewObject<UTexture2D>(Package, FName(OutputName), RF_Public | RF_Standalone);
            Texture->PreEditChange(nullptr);
            Image.GammaSpace = EGammaSpace::Linear;
            Texture->Source.Init(Image);
            Texture->SRGB = false;
            Texture->Availability = ETextureAvailability::CPU;
            Texture->PostEditChange();
            return Save(*Package, *Texture, PackageName, bNew);
        }

        template<class T>
        T* Node(UMaterial& Material)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        UMaterialExpression* TextureParameter(UMaterial& Material, FName Parameter, UTexture2D& Fallback)
        {
            auto* Texture = Node<UMaterialExpressionTextureObjectParameter>(Material);
            Texture->ParameterName = Parameter;
            Texture->Texture = &Fallback;
            Texture->AutoSetSampleType();
            return Texture;
        }

        UMaterialExpression* Scalar(UMaterial& Material, FName Parameter, float Default)
        {
            auto* Result = Node<UMaterialExpressionScalarParameter>(Material);
            Result->ParameterName = Parameter;
            Result->DefaultValue = Default;
            return Result;
        }

        void AddOutputDomainInputs(UMaterial& Material, UMaterialExpressionCustom& Filter)
        {
            Filter.IncludeFilePaths.Add(TEXT("/Engine/Private/GammaCorrectionCommon.ush"));
            const auto Add = [&](const TCHAR* Pin, const TCHAR* Parameter, FLinearColor Default, int32 OutputIndex)
            {
                auto* Value = Node<UMaterialExpressionVectorParameter>(Material);
                Value->ParameterName = FName(Parameter);
                Value->DefaultValue = Default;
                auto& Entry = Filter.Inputs.AddDefaulted_GetRef();
                Entry.InputName = FName(Pin);
                Entry.Input.Connect(OutputIndex, Value);
            };
            Add(TEXT("OutputDomain"), TEXT("PhoneOutputDomain"), FLinearColor(0, 100, 0, 0), 5);
            Add(TEXT("OutputRed"), TEXT("PhoneOutputRed"), FLinearColor::Red, 0);
            Add(TEXT("OutputGreen"), TEXT("PhoneOutputGreen"), FLinearColor::Green, 0);
            Add(TEXT("OutputBlue"), TEXT("PhoneOutputBlue"), FLinearColor::Blue, 0);
        }

        bool SavePanel()
        {
            auto* Black = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Black.Black"));
            if (!Black) return false;
            auto* DefaultLut = LoadObject<UVolumeTexture>(nullptr, TEXT("/Engine/EngineResources/DefaultVolumeTexture.DefaultVolumeTexture"));
            if (!DefaultLut) return false;
            const FString PackageName = FString(Folder) + PanelName;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = Cast<UMaterial>(Load());
            const bool bNew = !Material;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(PanelName), RF_Public | RF_Standalone | RF_Transactional);
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->MaterialDomain = MD_Surface;
            Material->BlendMode = BLEND_Opaque;
            Material->SetShadingModel(MSM_ClearCoat);
            auto* Filter = Node<UMaterialExpressionCustom>(*Material);
            Filter->Description = TEXT("3D LCD dot, footprint, strip and recessed window");
            Filter->Code = FString(LcdMethods) + FrontRoomsPhoneOutput::Shader + FrontRoomsPhoneGrade::InvertShader + PanelShader;
            Filter->OutputType = CMOT_Float3;
            AddOutputDomainInputs(*Material, *Filter);
            const auto Input = [&](const TCHAR* Variable, UMaterialExpression* Value)
            {
                auto& Entry = Filter->Inputs.AddDefaulted_GetRef();
                Entry.InputName = FName(Variable);
                Entry.Input.Connect(0, Value);
            };
            const auto Output = [&](const TCHAR* Variable, ECustomMaterialOutputType Type)
            {
                auto& Entry = Filter->AdditionalOutputs.AddDefaulted_GetRef();
                Entry.OutputName = FName(Variable);
                Entry.OutputType = Type;
            };
            Input(TEXT("WindowUV"), Node<UMaterialExpressionTextureCoordinate>(*Material));
            Input(TEXT("DotMask"), TextureParameter(*Material, DotParameter, *Black));
            Input(TEXT("StripMask"), TextureParameter(*Material, StripParameter, *Black));
            Input(TEXT("Backlight"), Scalar(*Material, BacklightParameter, 1.f));
            Input(TEXT("Look"), Scalar(*Material, LookParameter, 0.f));
            Input(TEXT("Dead"), Scalar(*Material, DeadParameter, 0.f));
            Input(TEXT("Reduce"), Scalar(*Material, ReduceParameter, 0.f));
            Input(TEXT("Raised"), Scalar(*Material, RaisedParameter, 0.f));
            Input(TEXT("RaisedWeight"), Scalar(*Material, RaisedWeightParameter, 1.f));
            Input(TEXT("WindowScreenUV"), Node<UMaterialExpressionScreenPosition>(*Material));
            auto* Tone = Node<UMaterialExpressionTextureObjectParameter>(*Material);
            Tone->ParameterName = TEXT("PhoneToneLut");
            Tone->Texture = DefaultLut;
            Tone->AutoSetSampleType();
            Input(TEXT("ToneLut"), Tone);
            const auto Vector = [&](const TCHAR* Variable, const TCHAR* Name, FLinearColor Default, int32 Index)
            {
                auto* Value = Node<UMaterialExpressionVectorParameter>(*Material);
                Value->ParameterName = Name;
                Value->DefaultValue = Default;
                Input(Variable, Value);
                Filter->Inputs.Last().Input.Connect(Index, Value);
            };
            Vector(TEXT("ToneTintScale"), TEXT("PhoneToneTintScale"), FLinearColor(1,1,1,0), 5);
            Vector(TEXT("ToneVignette"), TEXT("PhoneToneVignette"), FLinearColor(1,0,.5,.5), 5);
            Vector(TEXT("ToneVignetteColor"), TEXT("PhoneToneVignetteColor"), FLinearColor::Black, 0);
            Output(TEXT("PanelAlbedo"), CMOT_Float3);
            Output(TEXT("Recess"), CMOT_Float1);
            Output(TEXT("CoatRoughness"), CMOT_Float1);
            Output(TEXT("Coat"), CMOT_Float1);
            Output(TEXT("PanelSpecular"), CMOT_Float1);
            Filter->RebuildOutputs();

            auto& Graph = *Material->GetEditorOnlyData();
            auto* Adaptation = Node<UMaterialExpressionEyeAdaptationInverse>(*Material);
            Adaptation->LightValueInput.Connect(0, Filter);
            Graph.EmissiveColor.Connect(0, Adaptation);
            Graph.BaseColor.Connect(1, Filter);
            Graph.AmbientOcclusion.Connect(2, Filter);
            Graph.ClearCoatRoughness.Connect(3, Filter);
            Graph.ClearCoat.Connect(4, Filter);
            Graph.Specular.Connect(5, Filter);
            Graph.Roughness.UseConstant = true;
            Graph.Roughness.Constant = .58f;
            Material->PostEditChange();
            if (FApp::CanEverRender())
                if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
                {
                    Resource->FinishCompilation();
                    if (!Resource->GetCompileErrors().IsEmpty())
                    {
                        UE_LOG(LogTemp, Error, TEXT("Docked phone native material: %s"),
                            *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                        return false;
                    }
                }
            return Save(*Package, *Material, PackageName, bNew);
        }

        bool SaveSettingsPreview()
        {
            auto* Black = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Black.Black"));
            if (!Black) return false;
            const FString PackageName = FString(Folder) + PreviewName;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = Cast<UMaterial>(LoadSettingsPreview());
            const bool bNew = !Material;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(PreviewName), RF_Public | RF_Standalone | RF_Transactional);
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->MaterialDomain = MD_UI;
            Material->BlendMode = BLEND_Translucent;
            Material->SetShadingModel(MSM_Unlit);

            auto* Filter = Node<UMaterialExpressionCustom>(*Material);
            Filter->Description = TEXT("Settings phone preview glass, dot matrix and annunciator strip");
            Filter->Code = FString(LcdMethods) + PreviewShader;
            Filter->OutputType = CMOT_Float3;
            const auto Input = [&](const TCHAR* Variable, UMaterialExpression* Value)
            {
                auto& Entry = Filter->Inputs.AddDefaulted_GetRef();
                Entry.InputName = FName(Variable);
                Entry.Input.Connect(0, Value);
            };
            Input(TEXT("UV"), Node<UMaterialExpressionTextureCoordinate>(*Material));
            Input(TEXT("DotMask"), TextureParameter(*Material, DotParameter, *Black));
            Input(TEXT("StripMask"), TextureParameter(*Material, StripParameter, *Black));
            Input(TEXT("Look"), Scalar(*Material, LookParameter, 0.f));
            Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Filter);
            Material->PostEditChange();
            if (FApp::CanEverRender())
                if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
                {
                    Resource->FinishCompilation();
                    if (!Resource->GetCompileErrors().IsEmpty())
                    {
                        UE_LOG(LogTemp, Error, TEXT("Settings phone preview material: %s"),
                            *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                        return false;
                    }
                }
            return Save(*Package, *Material, PackageName, bNew);
        }

        bool SaveRegisteredLayer()
        {
            auto* Black = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Black.Black"));
            if (!Black) return false;
            const FString PackageName = FString(Folder) + LayerName;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = Cast<UMaterial>(LoadRegisteredLayer());
            const bool bNew = !Material;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(LayerName), RF_Public | RF_Standalone | RF_Transactional);
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->MaterialDomain = MD_PostProcess;
            Material->BlendableLocation = BL_SceneColorAfterTonemapping;
            Material->BlendablePriority = 100;
            Material->SetShadingModel(MSM_Unlit);

            auto* Filter = Node<UMaterialExpressionCustom>(*Material);
            Filter->Description = TEXT("Registered LCD linear premultiplied composition");
            Filter->Code = FString(LcdMethods) + FrontRoomsPhoneOutput::Shader + RegisteredShader;
            Filter->OutputType = CMOT_Float3;
            AddOutputDomainInputs(*Material, *Filter);
            const auto Input = [&](const TCHAR* Variable, UMaterialExpression* Value)
            {
                auto& Entry = Filter->Inputs.AddDefaulted_GetRef();
                Entry.InputName = FName(Variable);
                Entry.Input.Connect(0, Value);
            };
            auto* Scene = Node<UMaterialExpressionSceneTexture>(*Material);
            Scene->SceneTextureId = PPI_PostProcessInput0;
            Input(TEXT("SceneColor"), Scene);
            Input(TEXT("ScreenUV"), Node<UMaterialExpressionScreenPosition>(*Material));
            auto* Rect = Node<UMaterialExpressionVectorParameter>(*Material);
            Rect->ParameterName = TEXT("PhoneLayerRect");
            Input(TEXT("Rect"), Rect);
            Filter->Inputs.Last().Input.Connect(5, Rect);
            Input(TEXT("DotMask"), TextureParameter(*Material, DotParameter, *Black));
            Input(TEXT("StripMask"), TextureParameter(*Material, StripParameter, *Black));
            Input(TEXT("Backlight"), Scalar(*Material, BacklightParameter, 1.f));
            Input(TEXT("Look"), Scalar(*Material, LookParameter, 0.f));
            Input(TEXT("Dead"), Scalar(*Material, DeadParameter, 1.f));
            Input(TEXT("InputLinear"), Scalar(*Material, TEXT("PhoneLayerInputLinear"), 0.f));
            Input(TEXT("LayerOpacity"), Scalar(*Material, TEXT("PhoneLayerOpacity"), 1.f));
            Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Filter);
            Material->PostEditChange();
            if (FApp::CanEverRender())
                if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
                {
                    Resource->FinishCompilation();
                    if (!Resource->GetCompileErrors().IsEmpty())
                    {
                        UE_LOG(LogTemp, Error, TEXT("Registered phone native material: %s"),
                            *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                        return false;
                    }
                }
            return Save(*Package, *Material, PackageName, bNew);
        }
#endif
    }

    UMaterialInterface* Load()
    {
        return Asset<UMaterialInterface>(PanelName);
    }

    UMaterialInterface* LoadRegisteredLayer()
    {
        return Asset<UMaterialInterface>(LayerName);
    }

    UMaterialInterface* LoadSettingsPreview()
    {
        return Asset<UMaterialInterface>(PreviewName);
    }

    uint8 StripMarket(FStringView Language)
    {
        for (uint8 Index = 0; Index < UE_ARRAY_COUNT(Markets); ++Index)
            if (Language.Equals(Markets[Index].Code, ESearchCase::CaseSensitive)) return Index;
        return 0;
    }

    TArray<uint8> DockedStrip(const FFrontRoomsPhoneLcdFrame& Frame)
    {
        return ComposeStrip(DateString(Frame), Frame.bFull ? 8 : FMath::Clamp(Frame.Segments, 0, 8),
            !Frame.bDead && !Frame.bRecharge, Markets[StripMarket(Frame.Language)]);
    }

    bool FState::Present(UStaticMeshComponent& Handset, const FFrontRoomsPhoneLcdFrame& Frame, bool bEffectsOff)
    {
        if (bUnavailable || !FApp::CanEverRender()) return false;
        auto* Panel = Surface.Get();
        const int32 Slot = LcdSlot(Handset);
        if (Slot == INDEX_NONE) { bUnavailable = true; return false; }
        auto* Parent = Panel ? nullptr : Load();
        if (!Panel && !Parent) { bUnavailable = true; return false; }

        const FDockCharge Charge = FDockCharge::FromFrame(Frame);
        const FString Date = DateString(Frame);
        const uint8 Market = StripMarket(Frame.Language);
        const int32 Count = Frame.bFull ? 8 : FMath::Clamp(Frame.Segments, 0, 8);
        const bool bBattery = !Frame.bDead && !Frame.bRecharge;
        UTexture2D* Dots = nullptr;
        UTexture2D* Strip = nullptr;
        if (!Panel || !LastCharge || *LastCharge != Charge)
        {
            Dots = MakeMaskTexture(MaskMips({Width, Height}, 1, DockedDots(Charge)), 1);
            if (!Dots) return false;
        }
        if (!Panel || Date != LastDate || Count != LastSegments || bBattery != bLastBattery || Market != LastMarket)
        {
            Strip = MakeMaskTexture(MaskMips({StripWidth, StripHeight}, 2, ComposeStrip(Date, Count, bBattery, Markets[Market])), 2);
            if (!Strip) { bUnavailable = true; return false; }
        }

        if (!Panel)
        {
            Panel = UMaterialInstanceDynamic::Create(Parent, &Handset);
            if (!Panel) return false;
            Surface = Panel;
            Handset.SetMaterial(Slot, Panel);
        }
        if (Dots)
        {
            Panel->SetTextureParameterValue(DotParameter, Dots);
            LastCharge = Charge;
        }
        if (Strip)
        {
            Panel->SetTextureParameterValue(StripParameter, Strip);
            LastDate = Date;
            LastMarket = Market;
            LastSegments = Count;
            bLastBattery = bBattery;
        }
        Panel->SetScalarParameterValue(BacklightParameter, Frame.Backlight / 255.f);
        Panel->SetScalarParameterValue(LookParameter, Frame.DarkMix / 255.f);
        Panel->SetScalarParameterValue(DeadParameter, Frame.bDead ? 1.f : 0.f);
        Panel->SetScalarParameterValue(ReduceParameter, bEffectsOff ? 1.f : 0.f);
        return true;
    }

#if WITH_EDITOR
    bool Generate()
    {
        return SaveCpuAtlas(TEXT("PhoneStrip"), StripName) && SaveCpuAtlas(TEXT("PhoneLegends"), LegendsName) &&
            SavePanel() && SaveRegisteredLayer();
    }

    bool GenerateSettingsPreview()
    {
        return SaveSettingsPreview();
    }
#endif
}
