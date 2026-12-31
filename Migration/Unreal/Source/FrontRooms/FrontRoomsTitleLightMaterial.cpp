#include "FrontRoomsTitleLightMaterial.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsAmbientToneMaterial.h"
#include "../../../UnrealCore/FrontRoomsTitleLightGate.hpp"

#include "Components/LightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    constexpr TCHAR Name[] = TEXT("M_TitleStreamGate");
    constexpr TCHAR Pkg[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_TitleStreamGate");
    constexpr TCHAR Path[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_TitleStreamGate.M_TitleStreamGate");

    const FName Lamp(TEXT("StreamLamp"));
}

UMaterialInterface* FrontRoomsTitleLightMaterial::Load()
{
    return LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn);
}

void FrontRoomsTitleLightMaterial::Bind(ULightComponent& Light, UMaterialInterface* Source)
{
    if (!Source) return;
    FrontRoomsTracedLight::SetLightFunction(Light, UMaterialInstanceDynamic::Create(Source, &Light));
    Light.SetLightFunctionFadeDistance(30000.f);
    Light.SetLightFunctionDisabledBrightness(1.f);
}

void FrontRoomsTitleLightMaterial::Update(ULightComponent& Light, const frontrooms::migration::TitleLightGate& Gate)
{
    auto* Material = Cast<UMaterialInstanceDynamic>(Light.LightFunctionMaterial);
    if (!Material || Light.Intensity <= 0.f) return;
    const FVector Location = Light.GetComponentLocation() * .01;
    SetGate(*Material, Gate);
    Material->SetVectorParameterValue(Lamp, FLinearColor(Location.Y, Location.Z, Location.X, 0.f));
}

void FrontRoomsTitleLightMaterial::SetGate(UMaterialInstanceDynamic& Material, const frontrooms::migration::TitleLightGate& Gate)
{
    uint8 DockRooms = 0;
    for (int32 Index = 0; Index < Gate.count; ++Index)
        if (Gate.rooms[Index].sideGapHalf > 0.f) DockRooms |= static_cast<uint8>(1u << Index);

    const auto Door = [&Gate](int32 Index) { return static_cast<float>(Gate.doors[Index]); };
    Material.SetVectorParameterValue(GateParameters[0], FLinearColor(Gate.center, Gate.lines[0], Gate.count, Gate.gate ? 1.f : 0.f));
    Material.SetVectorParameterValue(GateParameters[1], FLinearColor(Door(0), Door(1), Door(2), Door(3)));
    Material.SetVectorParameterValue(GateParameters[2], FLinearColor(Door(4), Door(5), Gate.outsideAtTerminal ? 1.f : 0.f, DockRooms));
}

#if WITH_EDITOR
const TCHAR* const FrontRoomsTitleLightMaterial::GateShaderText = TEXT(R"FR(
struct GateGeometry
{
    float closed;
    float center;
    float back;
    int count;
    float4 nearDoors;
    float4 farDoors;

    int Room(float3 p)
    {
        float u = (p.z - back) / 12.0;
        return abs(p.x - center) < 5.75 && p.y > -1.70 && p.y < 2.90 && u > 0.0 && u < count ? (int)floor(u) : -1;
    }

    float Opening(float offset, float halfSpan, float height, float sill, float head)
    {
        return (1.0 - smoothstep(halfSpan - 0.015, halfSpan + 0.015, abs(offset)))
            * smoothstep(sill - 0.015, sill + 0.015, height)
            * (1.0 - smoothstep(head - 0.015, head + 0.015, height));
    }

    float Door(float3 a, float3 b, int doorIndex)
    {
        float mode = doorIndex < 4 ? nearDoors[clamp(doorIndex, 0, 3)] : farDoors[clamp(doorIndex - 4, 0, 1)];
        if (mode > 1.5) return 1.0;
        if (mode < 0.5) return 0.0;
        float3 d = b - a;
        float t = (back + 12.0 * doorIndex - a.z) / (abs(d.z) > 1e-6 ? d.z : 1e-6);
        float3 p = a + t * d;
        return Opening(p.x - center, 1.219, p.y, 0.0, 2.66);
    }

    float Between(float3 a, float3 b, int roomA, int roomB)
    {
        int lo = min(roomA, roomB);
        int delta = max(roomA, roomB) - lo;
        if (delta == 0) return 1.0;
        if (delta > 2) return 0.0;
        float first = Door(a, b, lo + 1);
        return delta == 2 ? first * Door(a, b, lo + 2) : first;
    }

    float Leave(float3 inside, float3 outside, int room)
    {
        float3 d = outside - inside;
        float ox = outside.x - center;
        float front = back + 12.0 * count;
        float tx = abs(ox) >= 5.75 ? ((ox > 0.0 ? 5.75 : -5.75) - (inside.x - center)) / d.x : 2.0;
        float ty = outside.y >= 2.90 ? (2.90 - inside.y) / d.y :
            outside.y <= -1.70 ? (-1.70 - inside.y) / d.y : 2.0;
        float tz = outside.z >= front ? (front - inside.z) / d.z :
            outside.z <= back ? (back - inside.z) / d.z : 2.0;
        float3 p = inside + d * min(tx, min(ty, tz));
        int exitRoom = clamp((int)floor((p.z - back) / 12.0), 0, count - 1);
        float vis = 0.0;
        if (tx <= ty && tx <= tz)
        {
            bool dock = (((uint)farDoors.w >> (uint)exitRoom) & 1u) != 0u;
            if (ox > 0.0 && dock)
                vis = Opening(p.z - (back + exitRoom * 12.0) - 6.0, 1.829, p.y, -1.20, 0.0);
        }
        else if (tz < ty && outside.z >= front && farDoors.z > 0.5)
            vis = Door(inside, outside, count);

        return vis > 0.0 ? vis * Between(inside, p, room, exitRoom) : 0.0;
    }

    float Visibility(float3 light, float3 p)
    {
        int from = Room(light);
        int to = Room(p);
        if (closed < 0.5 || (from < 0 && to < 0)) return 1.0;
        if (from >= 0 && to >= 0) return Between(light, p, from, to);
        return from >= 0 ? Leave(light, p, from) : Leave(p, light, to);
    }
};

GateGeometry gate;
gate.closed = StreamArea.w;
gate.center = StreamArea.x;
gate.back = StreamArea.y;
gate.count = (int)StreamArea.z;
gate.nearDoors = StreamNearDoors;
gate.farDoors = StreamFarDoors;
)FR");

namespace
{
    // Unreal renders this function in the deferred per-light mask. Absolute world position keeps
    // the geometry correct across the title origin rebase and opts it out of the 2D light atlas.
    constexpr TCHAR Shader[] = TEXT(R"FR(
float3 p = LWCToFloat(WorldCm).yzx * 0.01;
FSquarePair lenses;
float pair = lenses.Light(StreamLamp - p, Parameters.ScreenPosition, LampPair);
if (StreamArea.w < 0.5) return pair;

#if PIXELSHADER
    // The light-function pass does not expose the receiving mesh normal. Reconstruct
    // its geometric normal from the depth surface and face it toward the lamp.
    float3 local = LWCToFloat(LWCSubtract(LWCWorldCm, LWCCameraCm)).yzx * 0.01;
    float3 normal = cross(ddx(local), ddy(local));
    float inverseLength = rsqrt(max(dot(normal, normal), 1e-20));
    p += normal * (dot(normal, StreamLamp - p) >= 0.0 ? 0.05 : -0.05) * inverseLength;
#endif
return pair * gate.Visibility(StreamLamp, p);
)FR");

    template<class T>
    T* AddExpression(UMaterial& Material, int32 X, int32 Y)
    {
        auto* Expression = NewObject<T>(&Material, NAME_None, RF_Transactional);
        Expression->Material = &Material;
        Expression->MaterialExpressionEditorX = X;
        Expression->MaterialExpressionEditorY = Y;
        Material.GetExpressionCollection().AddExpression(Expression);
        return Expression;
    }

    void Connect(UMaterialExpressionCustom& Custom, const FName InputName, UMaterialExpression& Source, int32 Pin = 0)
    {
        auto& Input = Custom.Inputs.AddDefaulted_GetRef();
        Input.InputName = InputName;
        Input.Input.Connect(Pin, &Source);
    }

    void ConnectParameter(UMaterial& Material, UMaterialExpressionCustom& Custom, const FName Parameter, int32 Y, int32 Pin = 5)
    {
        auto* Node = AddExpression<UMaterialExpressionVectorParameter>(Material, -400, Y);
        Node->ParameterName = Parameter;
        Node->DefaultValue = FLinearColor::Transparent;
        Connect(Custom, Parameter, *Node, Pin);
    }
}

bool FrontRoomsTitleLightMaterial::Generate()
{
    auto* Package = CreatePackage(Pkg);
    auto* Asset = LoadObject<UMaterial>(nullptr, Path, nullptr, LOAD_NoWarn);
    const bool bNew = Asset == nullptr;
    if (bNew) Asset = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone | RF_Transactional);
    if (!Asset) return false;
    Asset->PreEditChange(nullptr);
    Asset->MaterialDomain = MD_LightFunction;
    Asset->SetShadingModel(MSM_Unlit);
    Asset->GetExpressionCollection().Empty();

    auto* Node = AddExpression<UMaterialExpressionCustom>(*Asset, -100, 0);
    Node->Description = TEXT("Title stream aperture and wall visibility");
    Node->OutputType = CMOT_Float1;
    Node->Inputs.Reset();
    Node->Code = FString(FrontRoomsSquareLamps::ShaderText) + GateShaderText + Shader;
    Connect(*Node, TEXT("WorldCm"), *AddExpression<UMaterialExpressionWorldPosition>(*Asset, -400, -310));
    Connect(*Node, TEXT("CameraCm"), *AddExpression<UMaterialExpressionCameraPositionWS>(*Asset, -400, -160));
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(GateParameters); ++Index)
        ConnectParameter(*Asset, *Node, GateParameters[Index], Index * 150);
    ConnectParameter(*Asset, *Node, Lamp, 450, 0);
    ConnectParameter(*Asset, *Node, FrontRoomsSquareLamps::FunctionParameter, 600);
    Asset->GetEditorOnlyData()->EmissiveColor.Connect(0, Node);
    Asset->PostEditChange();
    if (bNew) FAssetRegistryModule::AssetCreated(Asset);
    Package->MarkPackageDirty();

    const FString Filename = FPackageName::LongPackageNameToFilename(Pkg, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const bool bGate = UPackage::SavePackage(Package, Asset, *Filename, Args);
    const bool bAmbient = FrontRoomsAmbientToneMaterial::Generate();
    return bGate && bAmbient;
}
#endif

#if WITH_EDITOR
bool FrontRoomsTitleWordmark::Generate()
{
    auto* Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Textures/FrontRoomsLogo.FrontRoomsLogo"));
    if (!Texture) return false;
    const FString PackageName = FPackageName::ObjectPathToPackageName(FString(Path));
    auto* Material = LoadObject<UMaterial>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
    auto* Package = Material ? Material->GetOutermost() : CreatePackage(*PackageName);
    Package->FullyLoad();
    if (!Material)
    {
        Material = NewObject<UMaterial>(Package, TEXT("M_TitleWordmark"), RF_Public | RF_Standalone);
        FAssetRegistryModule::AssetCreated(Material);
    }
    Material->PreEditChange(nullptr);
    Material->GetExpressionCollection().Empty();
    Material->MaterialDomain = MD_UI;
    Material->BlendMode = BLEND_Translucent;
    Material->SetShadingModel(MSM_Unlit);
    auto* Mask = NewObject<UMaterialExpressionTextureSample>(Material);
    Mask->Texture = Texture;
    Mask->SamplerType = SAMPLERTYPE_Color;
    Material->GetExpressionCollection().AddExpression(Mask);
    auto* Color = NewObject<UMaterialExpressionVectorParameter>(Material);
    Color->ParameterName = Ink;
    Color->DefaultValue = FLinearColor::White;
    Material->GetExpressionCollection().AddExpression(Color);
    Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Color);
    Material->GetEditorOnlyData()->Opacity.Connect(4, Mask);
    Material->PostEditChange();
    Package->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Save;
    Save.TopLevelFlags = RF_Public | RF_Standalone;
    return UPackage::SavePackage(Package, Material, *Filename, Save);
}
#endif
