#include "FrontRoomsAirAnalyticMaterial.h"
#include "FrontRoomsAmbientToneMaterial.h"
#include "../../../UnrealCore/FrontRoomsAirTransport.hpp"

#include "Components/PostProcessComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "MaterialShaderType.h"
#include "MaterialShared.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionUserSceneTexture.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    constexpr TCHAR RadianceName[] = TEXT("M_FrontRoomsAirAnalyticRadiance");
    constexpr TCHAR CompositeName[] = TEXT("M_FrontRoomsAirAnalyticComposite");
    constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/UnityImported/Materials/");
    const FName RadianceTexture(TEXT("FrontRoomsAirAnalyticRadiance"));
    const FName Origin(TEXT("AirOrigin"));
    const FName Axes(TEXT("AirAxes"));
    const FName ToneGrid(TEXT("AirToneGrid"));
    const FName ToneMap(TEXT("AirRoomTone"));
    const FName LampGrid(TEXT("AirLampGrid"));
    const FName LampData(TEXT("AirLamps"));
    const FName LampCells(TEXT("AirLampCells"));
    const FName WallRows(TEXT("AirWalls"));
    const FName TitleGate(TEXT("AirTitleGate"));
    const FName TitleGateOn(TEXT("AirTitleGateOn"));
    const FName Medium(TEXT("AirMedium"));
    const FName Phase(TEXT("AirPhase"));
    const FName Sky(TEXT("AirSky"));
    constexpr double CellSize = 3.;
}

FrontRoomsAirAnalyticMaterial::FPasses FrontRoomsAirAnalyticMaterial::Bind(UPostProcessComponent& Volume, bool bWaitForShaders)
{
    const auto Load = [](const TCHAR* Asset)
    {
        return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s%s.%s"), Folder, Asset, Asset),
            nullptr, LOAD_NoWarn | LOAD_Quiet);
    };
    auto* Radiance = Load(RadianceName);
    auto* Composite = Load(CompositeName);
    const UWorld* World = Volume.GetWorld();
    if (!Radiance || !Composite || !World || !World->Scene)
    {
        if (bWaitForShaders)
            UE_LOG(LogTemp, Display, TEXT("Air material setup: writer=%d, composite=%d, scene=%d"),
                Radiance != nullptr, Composite != nullptr, World && World->Scene);
        return {};
    }

    // Renderer selects this vertex shader and the ordinary (non-stencil, non-neural, non-path-tracing)
    // pixel permutation. Requiring every permutation in the material map stalls usable editor shaders.
    const auto* Vertex = FShaderType::GetShaderTypeByName(TEXT("FPostProcessMaterialVS"));
    const auto* Pixel = FShaderType::GetShaderTypeByName(TEXT("FPostProcessMaterialPS"));
    if (!Vertex || !Pixel) return {};
    FMaterialShaderTypes Required;
    Required.AddShaderType(Vertex);
    Required.AddShaderType(Pixel);
    const EShaderPlatform Platform = World->Scene->GetShaderPlatform();
    const auto IsReady = [&](UMaterialInterface& Asset)
    {
        auto* Resource = Asset.GetMaterialResource(Platform);
        bool bReady = Resource && Resource->HasShaders(Required, nullptr);
#if WITH_EDITOR
        if (!bReady && Resource && bWaitForShaders)
        {
            Resource->FinishCompilation();
            bReady = Resource->HasShaders(Required, nullptr);
        }
#endif
        if (bWaitForShaders)
            UE_LOG(LogTemp, Display, TEXT("Air material %s: platform=%d, resource=%d, shader map=%d, raster shaders=%d"),
                *Asset.GetName(), static_cast<int32>(Platform), Resource != nullptr,
                Resource && Resource->GetGameThreadShaderMap(), bReady);
        return bReady;
    };
    // Check both even when one is pending so the engine can request both shaders on the same update.
    const bool bRadianceReady = IsReady(*Radiance);
    const bool bCompositeReady = IsReady(*Composite);
    if (!bRadianceReady || !bCompositeReady) return {};

    const auto AddView = [&](UMaterialInterface& Parent)
    {
        auto* Material = UMaterialInstanceDynamic::Create(&Parent, &Volume);
        auto* Blendable = NewObject<UFrontRoomsAmbientToneBlendable>(&Volume, NAME_None, RF_Transient);
        Blendable->Bind(*Material);
        Volume.Settings.AddBlendable(Blendable, 1.f);
        return Material;
    };
    return {AddView(*Radiance), AddView(*Composite)};
}

void FrontRoomsAirAnalyticMaterial::SetGrid(FPasses Passes, const FTransform& ToWorld, UTexture2D& Tone,
    FIntPoint ToneAnchor, bool bMapTone)
{
    const FVector At = ToWorld.GetLocation() * .01;
    const FVector East = ToWorld.GetUnitAxis(EAxis::Y);
    const FVector North = ToWorld.GetUnitAxis(EAxis::X);
    for (auto* Material : {Passes.Radiance, Passes.Composite})
    {
        Material->SetTextureParameterValue(ToneMap, &Tone);
        Material->SetVectorParameterValue(Origin, FLinearColor(At.X, At.Y, At.Z, CellSize));
        Material->SetVectorParameterValue(Axes, FLinearColor(East.X, East.Y, North.X, North.Y));
        Material->SetVectorParameterValue(ToneGrid,
            bMapTone ? FLinearColor(ToneAnchor.X, ToneAnchor.Y, Tone.GetSizeX(), Tone.GetSizeY()) : FLinearColor::Transparent);
    }
}

void FrontRoomsAirAnalyticMaterial::SetLights(FPasses Passes, UTexture2D& Walls, UTexture2D& Lamps,
    UTexture2D& CellLamps, FIntPoint LampAnchor)
{
    Passes.Radiance->SetTextureParameterValue(WallRows, &Walls);
    Passes.Radiance->SetTextureParameterValue(LampData, &Lamps);
    Passes.Radiance->SetTextureParameterValue(LampCells, &CellLamps);
    Passes.Radiance->SetVectorParameterValue(LampGrid,
        FLinearColor(LampAnchor.X, LampAnchor.Y, CellLamps.GetSizeY(), Walls.GetSizeX()));
}

void FrontRoomsAirAnalyticMaterial::SetTitleGate(FPasses Passes, UTexture2D* Gate, UTexture2D& DisabledTexture)
{
    for (auto* Pass : {Passes.Radiance, Passes.Composite})
    {
        Pass->SetTextureParameterValue(TitleGate, Gate ? Gate : &DisabledTexture);
        Pass->SetVectorParameterValue(TitleGateOn, FLinearColor(Gate ? 1.f : 0.f, 0.f, 0.f, 0.f));
    }
}

#if WITH_EDITOR
namespace
{
    constexpr TCHAR RayShader[] = TEXT(R"FR(
// Position nodes supply the actual camera origin and the opaque surface reconstructed from depth.
float3 eyeWorld = LWCToFloat(EyeCm) * .01;
float3 rayWorld = (LWCToFloat(WorldCm) - LWCToFloat(EyeCm)) * .01;
float distance = length(rayWorld);
float tEnd = min(distance, AirMedium.z);
float2 relative = eyeWorld.xy - AirOrigin.xy;
float3 eye = float3(dot(relative, AirAxes.xy), eyeWorld.z, dot(relative, AirAxes.zw));
int2 eyeTexel = (int2)floor(eye.xz / AirOrigin.w - AirToneGrid.xy);
bool eyeInMap = all(eyeTexel >= 0) && all(eyeTexel < AirToneGrid.zw);
float4 eyeTone = 0.0;
if (eyeInMap) eyeTone = AirRoomTone.Load(int3(eyeTexel, 0));
if (AirTitleGateOn.x > .5)
{
    const float4 titleTone = FRTitleAirTone(AirTitleGate, eye);
    if (titleTone.a > .5) eyeTone = titleTone;
}
bool eyeHasAir = eyeTone.a > .5 || (AirTitleGateOn.x > .5 &&
    FRTitleAirRoom(eye, AirTitleGate.Load(int3(0, 0, 0))) >= 0);
float sigmaT = AirMedium.x / max(AirMedium.y, .05);
)FR");

    constexpr TCHAR RadianceShader[] = TEXT(R"FR(
if (!eyeHasAir || tEnd < .001) return 0.0;
float3 dir = float3(dot(rayWorld.xy, AirAxes.xy), rayWorld.z, dot(rayWorld.xy, AirAxes.zw)) / max(distance, .00001);

struct Transport
{
    float3 eye;
    float3 dir;
    float tEnd;
    float sigmaS;
    float sigmaT;
    float4 phase;
    float4 grid;
    bool titleGateOn;

    float HG(float cosine, float g)
    {
        float g2 = g * g;
        float den = max(1.0 + g2 - 2.0 * g * cosine, 1e-4);
        return (1.0 - g2) / (12.56637061435917 * den * sqrt(den));
    }

    float Bin(Texture2D rows, int angle, int lamp, float horizontal, float lightY, float sampleY)
    {
        float4 limits = rows.Load(int3(angle, lamp, 0));
        float visibility = 1.0 - smoothstep(limits.x - .05, limits.x + .10, horizontal);
        if (horizontal > limits.y)
        {
            float crossing = lightY + (sampleY - lightY) * limits.y / horizontal;
            visibility *= smoothstep(limits.w - .06, limits.w + .06, crossing) *
                (1.0 - smoothstep(limits.z - .06, limits.z + .06, crossing));
        }
        return visibility;
    }

    float Visibility(Texture2D rows, int lamp, float3 light, float3 probe)
    {
        float2 d = probe.xz - light.xz;
        float horizontal = length(d);
        if (horizontal < .001) return 1.0;
        int count = (int)grid.w;
        float bin = frac(atan2(d.y, d.x) / 6.283185307179586) * count - .5;
        int below = (int)floor(bin);
        int left = (below + count) % count;
        int right = (left + 1) % count;
        return lerp(Bin(rows, left, lamp, horizontal, light.y, probe.y),
            Bin(rows, right, lamp, horizontal, light.y, probe.y), frac(bin));
    }

    float3 LensPoint(float3 lamp, float2 lens, float3 probe)
    {
        float2 offset = clamp(probe.xz - lamp.xz, -lens, lens);
        return lamp + float3(offset.x, 0.0, offset.y);
    }

    float3 LampSegment(Texture2D lamps, Texture2D rows, Texture2D titleGate, int lamp)
    {
        const float4 lightColor = lamps.Load(int3(1, lamp, 0));
        float3 color = lightColor.rgb;
        if (color.r + color.g + color.b < .000001) return 0.0;
        float4 light = lamps.Load(int3(0, lamp, 0));
        float4 aim = lamps.Load(int3(2, lamp, 0)); // unit heading, cos(inner)
        float4 lens = lamps.Load(int3(3, lamp, 0)); // horizontal half extent, disc radius squared, cos(outer)

        float start = 0.0;
        float end = tEnd;
        float limit = light.y - .02;
        if (abs(dir.y) < .00001)
        {
            if (eye.y >= limit) return 0.0;
        }
        else
        {
            float t = (limit - eye.y) / dir.y;
            if (dir.y > 0.0) end = min(end, t);
            else start = max(start, t);
        }
        if (end <= start) return 0.0;

        float3 rel = light.xyz - eye;
        float nearT = dot(rel, dir);
        float h = sqrt(max(dot(rel, rel) - nearT * nearT, .01) + lens.z);
        float cuts[5] = { start, clamp(nearT - h, start, end), clamp(nearT, start, end), clamp(nearT + h, start, end), end };
        float sum = 0.0;
        float cosInner = lens.x > 0.0 ? 1.0 : aim.w;
        [unroll] for (int i = 0; i < 4; ++i)
        {
            float a = cuts[i];
            float b = cuts[i + 1];
            if (b - a < .0001) continue;
            float t = clamp(nearT, a, b);
            float3 p = eye + dir * t;
            float3 q = LensPoint(light.xyz, lens.xy, p);
            float3 rq = q - eye;
            float tq = dot(rq, dir);
            float hq = sqrt(max(dot(rq, rq) - tq * tq, .01) + lens.z);
            float integral = sigmaS * (atan((b - tq) / hq) - atan((a - tq) / hq)) / hq;
            float3 incoming = p - q;
            float3 wi = incoming * rsqrt(max(dot(incoming, incoming), 1e-8));
            float f = max(dot(p - light.xyz, p - light.xyz), .04) / max(light.w * light.w, .0001);
            float range = saturate(1.0 - f * f);
            float angle = saturate((dot(aim.xyz, wi) - lens.w) / max(cosInner - lens.w, .001));
            if (range * angle <= 0.0) continue;
            float visibility = lightColor.a < -.5 ? (float)titleGateOn : Visibility(rows, lamp, light.xyz, p);
            if (titleGateOn && visibility > 0.) visibility *= FRTitleAirVisibility(titleGate, light.xyz, p);
            if (visibility <= 0.0) continue;
            float cosine = dot(wi, -dir);
            float scattering = lerp(HG(cosine, phase.y), HG(cosine, phase.x), phase.z);
            sum += integral * range * range * angle * angle * visibility * scattering * exp(-sigmaT * t);
        }
        return color * sum;
    }
};

Transport transport;
transport.eye = eye;
transport.dir = dir;
transport.tEnd = tEnd;
transport.sigmaS = AirMedium.x;
transport.sigmaT = sigmaT;
transport.phase = AirPhase;
transport.grid = AirLampGrid;
transport.titleGateOn = AirTitleGateOn.x > .5;

float3 pEnd = eye + dir * max(tEnd - .05, 0.0);
int2 aCell = (int2)floor(eye.xz / AirOrigin.w - AirLampGrid.xy);
int2 bCell = (int2)floor(pEnd.xz / AirOrigin.w - AirLampGrid.xy);
int count = (int)AirLampGrid.z;
bool validA = all(aCell >= 0) && all(aCell < count);
bool validB = all(bCell >= 0) && all(bCell < count) && any(aCell != bCell);
uint3 used = 0;
float3 scatter = 0.0;
[loop] for (int endpoint = 0; endpoint < 2; ++endpoint)
{
    if ((endpoint == 0 && !validA) || (endpoint == 1 && !validB)) continue;
    int2 cell = endpoint == 0 ? aCell : bCell;
    [loop] for (int j = 0; j < 4; ++j)
    {
        float4 slots = AirLampCells.Load(int3(cell.x * 4 + j, cell.y, 0));
        if (slots.x < 0.0) break;
        [unroll] for (int lane = 0; lane < 4; ++lane)
        {
            int id = (int)slots[lane];
            if (id < 0 || id >= 96) continue;
            const uint word = (uint)id >> 5u;
            const uint bit = 1u << ((uint)id & 31u);
            if ((used[word] & bit) != 0u) continue;
            used[word] |= bit;
            scatter += transport.LampSegment(AirLamps, AirWalls, AirTitleGate, id);
        }
    }
}

int2 endTexel = (int2)floor(pEnd.xz / AirOrigin.w - AirToneGrid.xy);
float4 toneAtEnd = 0.0;
if (all(endTexel >= 0) && all(endTexel < AirToneGrid.zw))
    toneAtEnd = AirRoomTone.Load(int3(endTexel, 0));
if (AirTitleGateOn.x > .5)
{
    const float4 titleTone = FRTitleAirTone(AirTitleGate, pEnd);
    if (titleTone.a > .5) toneAtEnd = titleTone;
}
float3 tone = .5 * (eyeTone.rgb * step(.5, eyeTone.a) + toneAtEnd.rgb * step(.5, toneAtEnd.a));
float trans = exp(-sigmaT * tEnd);
return scatter * AirMedium.w + AirSky.rgb * (AirMedium.y * (1.0 - trans)) * tone;
)FR");

    constexpr TCHAR CompositeShader[] = TEXT(R"FR(
if (!eyeHasAir || tEnd < .001) return InputColor.rgb;
float2 pixel = GetViewportUV(Parameters) * AirRadianceSize - .5;
float2 centre = floor(pixel + .5);
float3 scatter = 0.0;
float3 best = AirRadianceInput.rgb;
float nearestDepth = 1e20;
float weights = 0.0;
float allowed = .08 * max(ViewDepth.r, .001);
[unroll] for (int i = 0; i < 9; ++i)
{
    float2 offset = float2((float)(i % 3) - 1.0, (float)(i / 3) - 1.0);
    float2 uv = (clamp(centre + offset, 0.0, AirRadianceSize - 1.0) + .5) / AirRadianceSize;
    float2 uvDepth = ViewportUVToSceneTextureUV(uv, PPI_SceneDepth);
    float2 uvLight = ViewportUVToSceneTextureUV(uv, PPI_UserSceneTexture0);
    float z = SceneTextureLookup(Parameters, uvDepth, PPI_SceneDepth, false).r;
    float3 haze = SceneTextureLookup(Parameters, uvLight, PPI_UserSceneTexture0, false).rgb;
    float difference = abs(z - ViewDepth.r);
    float2 tent = saturate(1.0 - abs(centre + offset - pixel) / 1.5);
    float weight = tent.x * tent.y * exp(-difference / allowed);
    weights += weight;
    scatter += haze * weight;
    if (difference < nearestDepth) { nearestDepth = difference; best = haze; }
}
scatter = weights > .0001 ? scatter / weights : best;
float lum = dot(scatter, float3(.2126, .7152, .0722));
float amp = max((.5 / 255.0) * saturate(lum * 64.0), .008 * lum);
float2 p = Parameters.SvPosition.xy;
float ign1 = frac(52.9829189 * frac(dot(p, float2(.06711056, .00583715))));
float ign2 = frac(52.9829189 * frac(dot(p + float2(47.0, 17.0), float2(.06711056, .00583715))));
scatter = clamp(scatter + (ign1 + ign2 - 1.0) * amp, 0.0, 64.0);
return InputColor.rgb * exp(-sigmaT * tEnd) + scatter;
)FR");

    template <class T>
    T* Add(UMaterial& Material, int32 Y)
    {
        auto* Out = NewObject<T>(&Material, NAME_None, RF_Transactional);
        Out->Material = &Material;
        Out->MaterialExpressionEditorX = -430;
        Out->MaterialExpressionEditorY = Y;
        Material.GetExpressionCollection().AddExpression(Out);
        return Out;
    }

    void Wire(UMaterialExpressionCustom& Custom, FName Name, UMaterialExpression& Input, int32 Output = 0)
    {
        auto& Slot = Custom.Inputs.AddDefaulted_GetRef();
        Slot.InputName = Name;
        Slot.Input.Connect(Output, &Input);
    }

    void Value(UMaterial& Material, UMaterialExpressionCustom& Custom, FName Name, FLinearColor Default, int32 Y)
    {
        auto* Param = Add<UMaterialExpressionVectorParameter>(Material, Y);
        Param->ParameterName = Name;
        Param->DefaultValue = Default;
        Wire(Custom, Name, *Param, 5);
    }

    bool Texture(UMaterial& Material, UMaterialExpressionCustom& Custom, FName Name, int32 Y)
    {
        auto* Node = Add<UMaterialExpressionTextureObjectParameter>(Material, Y);
        Node->ParameterName = Name;
        Node->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
        if (!Node->Texture) return false;
        Node->SamplerType = SAMPLERTYPE_Color;
        Wire(Custom, Name, *Node);
        return true;
    }

    void Scene(UMaterial& Material, UMaterialExpressionCustom& Custom, FName Name, ESceneTextureId Type, int32 Y)
    {
        auto* Expr = Add<UMaterialExpressionSceneTexture>(Material, Y);
        Expr->SceneTextureId = Type;
        Wire(Custom, Name, *Expr);
    }

    bool SaveAir(const TCHAR* Name, bool bRadiance)
    {
        using namespace frontrooms::migration::air;
        const FString PackagePath = FString(Folder) + Name;
        auto* Package = CreatePackage(*PackagePath);
        auto* Asset = LoadObject<UMaterial>(nullptr, *(PackagePath + TEXT(".") + Name), nullptr, LOAD_NoWarn);
        const bool bNew = !Asset;
        if (bNew) Asset = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional);
        if (!Asset) return false;
        Asset->PreEditChange(nullptr);
        Asset->MaterialDomain = MD_PostProcess;
        Asset->SetShadingModel(MSM_Unlit);
        Asset->BlendableLocation = BL_SceneColorBeforeDOF;
        Asset->BlendablePriority = bRadiance ? -10 : 2;
        Asset->UserSceneTexture = bRadiance ? RadianceTexture : NAME_None;
        Asset->UserTextureDivisor = bRadiance ? FIntPoint(4, 4) : FIntPoint::ZeroValue;
        Asset->bDisablePreExposureScale = bRadiance;
        Asset->GetExpressionCollection().Empty();

        auto* Node = Add<UMaterialExpressionCustom>(*Asset, 0);
        Node->MaterialExpressionEditorX = 0;
        Node->Description = bRadiance ? TEXT("Depth-bounded analytic lens scattering") : TEXT("Depth-aware air composite");
        Node->Code = FString(RayShader) + (bRadiance ? RadianceShader : CompositeShader);
        Node->OutputType = CMOT_Float3;
        Wire(*Node, TEXT("WorldCm"), *Add<UMaterialExpressionWorldPosition>(*Asset, -350));
        Wire(*Node, TEXT("EyeCm"), *Add<UMaterialExpressionCameraPositionWS>(*Asset, -210));
        Value(*Asset, *Node, Origin, FLinearColor(0.f, 0.f, 0.f, CellSize), -70);
        Value(*Asset, *Node, Axes, FLinearColor(0.f, 1.f, 1.f, 0.f), 70);
        Value(*Asset, *Node, ToneGrid, FLinearColor::Transparent, 210);
        Value(*Asset, *Node, Medium, FLinearColor(static_cast<float>(SigmaS), static_cast<float>(Albedo), static_cast<float>(MaxPath), static_cast<float>(AnalyticLampScale)), 350);
        Node->IncludeFilePaths.Add(TEXT("/FrontRoomsAir/FrontRoomsAirTitleGate.ush"));
        Value(*Asset, *Node, TitleGateOn, FLinearColor::Transparent, 500);
        if (!Texture(*Asset, *Node, ToneMap, 490) || !Texture(*Asset, *Node, TitleGate, 550)) return false;
        if (bRadiance)
        {
            Value(*Asset, *Node, LampGrid, FLinearColor::Transparent, 630);
            Value(*Asset, *Node, Phase, FLinearColor(static_cast<float>(frontrooms::migration::air::Forward), static_cast<float>(Back), static_cast<float>(ForwardShare), 0.f), 770);
            Value(*Asset, *Node, Sky, FLinearColor(static_cast<float>(Ambient[0]), static_cast<float>(Ambient[1]), static_cast<float>(Ambient[2]), 0.f), 910);
            if (!Texture(*Asset, *Node, WallRows, 1050) || !Texture(*Asset, *Node, LampData, 1190) ||
                !Texture(*Asset, *Node, LampCells, 1330)) return false;
        }
        else
        {
            Scene(*Asset, *Node, TEXT("InputColor"), PPI_PostProcessInput0, 630);
            Scene(*Asset, *Node, TEXT("ViewDepth"), PPI_SceneDepth, 770);
            auto* Light = Add<UMaterialExpressionUserSceneTexture>(*Asset, 910);
            Light->UserSceneTexture = RadianceTexture;
            Light->bClamped = true;
            Wire(*Node, TEXT("AirRadianceInput"), *Light);
            Wire(*Node, TEXT("AirRadianceSize"), *Light, 1);
        }
        Asset->GetEditorOnlyData()->EmissiveColor.Connect(0, Node);
        Asset->PostEditChange();
        if (FApp::CanEverRender())
            if (auto* Resource = Asset->GetMaterialResource(SP_PCD3D_SM6))
            {
                Resource->FinishCompilation();
                if (!Resource->GetCompileErrors().IsEmpty())
                {
                    UE_LOG(LogTemp, Error, TEXT("FrontRooms analytic air shader %s failed compilation: %s"),
                        Name, *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                    return false;
                }
            }
        if (bNew) FAssetRegistryModule::AssetCreated(Asset);
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, Asset,
            *FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension()), Args);
    }
}

bool FrontRoomsAirAnalyticMaterial::Generate()
{
    const bool bRadiance = SaveAir(RadianceName, true);
    const bool bComposite = SaveAir(CompositeName, false);
    return bRadiance && bComposite;
}
#endif
