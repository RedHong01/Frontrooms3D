#include "FrontRoomsStationTvLightMaterial.h"
#include "FrontRoomsTracedLight.h"

#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    constexpr TCHAR Name[] = TEXT("M_StationTvCookie");
    constexpr TCHAR PackageName[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_StationTvCookie");
    constexpr TCHAR ObjectName[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_StationTvCookie.M_StationTvCookie");
    const FName LampAt(TEXT("StationTvLampAt"));
    const FName LampForward(TEXT("StationTvLampForward"));
}

void FrontRoomsStationTvLightMaterial::Bind(USpotLightComponent& Light)
{
    auto* Source = LoadObject<UMaterialInterface>(nullptr, ObjectName, nullptr, LOAD_NoWarn);
    if (!Source) return;

    auto* Instance = UMaterialInstanceDynamic::Create(Source, &Light);
    const FVector P = Light.GetComponentLocation();
    const FVector Forward = Light.GetForwardVector();
    Instance->SetVectorParameterValue(LampAt, FLinearColor(P.X, P.Y, P.Z));
    Instance->SetVectorParameterValue(LampForward, FLinearColor(Forward.X, Forward.Y, Forward.Z));
    FrontRoomsTracedLight::SetLightFunction(Light, Instance);
    Light.SetLightFunctionFadeDistance(9000.f);
    Light.SetLightFunctionDisabledBrightness(1.f);
}

#if WITH_EDITOR
namespace
{
    // Same angular function as the Unity cookie, evaluated against the opaque scene in Unreal.
    constexpr TCHAR BrightnessCode[] = TEXT(R"FR(
float3 ray = normalize(LWCToFloat(WorldCm) - StationTvLampAt);
float elevation = asin(clamp(ray.z, -1.0, 1.0));
return saturate(dot(ray, StationTvLampForward)) * (1.0 - smoothstep(radians(10.0), radians(30.0), elevation));
)FR");

    template<class T>
    T* Add(UMaterial& Material, int32 X, int32 Y)
    {
        auto* Node = NewObject<T>(&Material, NAME_None, RF_Transactional);
        Node->Material = &Material;
        Node->MaterialExpressionEditorX = X;
        Node->MaterialExpressionEditorY = Y;
        Material.GetExpressionCollection().AddExpression(Node);
        return Node;
    }

    void Connect(UMaterialExpressionCustom& Custom, const FName InputName, UMaterialExpression& Expression)
    {
        auto& Input = Custom.Inputs.AddDefaulted_GetRef();
        Input.InputName = InputName;
        Input.Input.Connect(0, &Expression);
    }
}

bool FrontRoomsStationTvLightMaterial::Generate()
{
    UPackage* Package = CreatePackage(PackageName);
    auto* Material = LoadObject<UMaterial>(nullptr, ObjectName, nullptr, LOAD_NoWarn);
    const bool bNew = !Material;
    if (bNew) Material = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional);
    if (!Material) return false;

    Material->PreEditChange(nullptr);
    Material->MaterialDomain = MD_LightFunction;
    Material->SetShadingModel(MSM_Unlit);
    Material->GetExpressionCollection().Empty();
    auto* Function = Add<UMaterialExpressionCustom>(*Material, -100, 0);
    Function->Description = TEXT("Station TV cosine and 10–30 degree upper clip");
    Function->OutputType = CMOT_Float1;
    Function->Code = BrightnessCode;
    auto* World = Add<UMaterialExpressionWorldPosition>(*Material, -430, -160);
    Connect(*Function, TEXT("WorldCm"), *World);
    auto* Position = Add<UMaterialExpressionVectorParameter>(*Material, -430, 0);
    Position->ParameterName = LampAt;
    Connect(*Function, LampAt, *Position);
    auto* Direction = Add<UMaterialExpressionVectorParameter>(*Material, -430, 160);
    Direction->ParameterName = LampForward;
    Connect(*Function, LampForward, *Direction);
    Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Function);
    Material->PostEditChange();

    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    Package->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, Material, *Filename, Args);
}
#endif
