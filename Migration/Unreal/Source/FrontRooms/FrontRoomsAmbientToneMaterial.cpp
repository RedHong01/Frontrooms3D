#include "FrontRoomsAmbientToneMaterial.h"
#include "FrontRoomsPairStrip.h"
#include "FrontRoomsTitleLightMaterial.h"
#include "FrontRoomsWallRows.h"
#include "../../../UnrealCore/FrontRoomsTitleLightGate.hpp"

#include "Components/PostProcessComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneView.h"
#include "Misc/PackageName.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    constexpr TCHAR Root[] = TEXT("/Game/FrontRooms/UnityImported/Materials/");
    constexpr TCHAR TitleAsset[] = TEXT("M_FrontRoomsTitleAmbientTone");
    constexpr TCHAR MapAsset[] = TEXT("M_FrontRoomsMapAmbientTone");

    const FName TitleArea(TEXT("TitleArea"));
    const FName TitleCoefficients[] = {
        TEXT("TitleTone0"), TEXT("TitleTone1"), TEXT("TitleTone2"), TEXT("TitleTone3"), TEXT("TitleTone4")
    };
    constexpr TCHAR RunMapAsset[] = TEXT("M_FrontRoomsRunAmbientTone");
    const FName RunAmbient(TEXT("RunAmbient"));
    const FName MapGrid(TEXT("MapGrid"));
    const FName MapAxes(TEXT("MapAxes"));
    const FName AmbientShare(TEXT("AmbientShare"));
    const FName RoomCells(TEXT("RoomCells"));
    const FName ProbeConstant(TEXT("ProbeConstant"));
    const FName ProbeVertical(TEXT("ProbeVertical"));
    const FName ProbeQuadratic(TEXT("ProbeQuadratic"));

    FString AssetPackage(FrontRoomsAmbientToneMaterial::ERegion Region)
    {
        using FrontRoomsAmbientToneMaterial::ERegion;
        return FString(Root) + (Region == ERegion::Title ? TitleAsset : Region == ERegion::MapRun ? RunMapAsset : MapAsset);
    }

    FString AssetObject(const FString& Package)
    {
        return Package + TEXT(".") + FPackageName::GetShortName(Package);
    }
}

void UFrontRoomsAmbientToneBlendable::Bind(UMaterialInstanceDynamic& InMaterial)
{
    Material = &InMaterial;
}

void UFrontRoomsAmbientToneBlendable::OverrideBlendableSettings(FSceneView& View, float Weight) const
{
    if (!Material || Weight <= 0.f) return;
    const UMaterial* Base = Material->GetMaterial();
    if (!Base || Base->MaterialDomain != MD_PostProcess) return;
    // The normal blendable path copies only numeric values into a view-local MID. The room grid
    // is a per-world texture parameter, so this pass needs the original material instance.
    FPostProcessMaterialNode Node(Material, Material->GetBlendableLocation(Base), Material->GetBlendablePriority(Base), false);
    View.FinalPostProcessSettings.BlendableManager.PushBlendableData(Weight, Node);
}

UMaterialInstanceDynamic* FrontRoomsAmbientToneMaterial::Bind(UPostProcessComponent& Volume, ERegion Region)
{
    auto* Parent = LoadObject<UMaterialInterface>(nullptr, *AssetObject(AssetPackage(Region)), nullptr, LOAD_NoWarn);
    if (!Parent) return nullptr;
    auto* Material = UMaterialInstanceDynamic::Create(Parent, &Volume);
    auto* Blendable = NewObject<UFrontRoomsAmbientToneBlendable>(&Volume, NAME_None, RF_Transient);
    Blendable->Bind(*Material);
    Volume.Settings.AddBlendable(Blendable, 1.f);
    return Material;
}

void FrontRoomsAmbientToneMaterial::UpdateTitle(UMaterialInstanceDynamic& Material,
    const frontrooms::migration::TitleLightGate& Gate, bool bMaskOnly)
{
    Material.SetVectorParameterValue(TitleArea,
        FLinearColor(Gate.center, Gate.lines[0], Gate.count, Gate.tone ? 1.f : 0.f));
    if (!Gate.tone || bMaskOnly) return;
    FrontRoomsTitleLightMaterial::SetGate(Material, Gate);
    for (int32 Index = 0; Index < Gate.count; ++Index)
    {
        const auto& Room = Gate.rooms[Index];
        const float Gain = FMath::Lerp(Gate.toneFloor, 1.f, FMath::Clamp(Room.fill, 0.f, 1.f));
        const FVector3f Tint(Room.tint.x, Room.tint.y, Room.tint.z);
        const FVector3f Scale = Tint.IsNearlyZero() ? FVector3f::OneVector * Gain : Tint * Gain;
        Material.SetVectorParameterValue(TitleCoefficients[Index], FLinearColor(Scale.X, Scale.Y, Scale.Z, 1.f));
    }
}

void FrontRoomsAmbientToneMaterial::UpdateMap(UMaterialInstanceDynamic& Material, UTexture2D* Cells,
    FVector2D WorldOriginCm, FVector2D WorldCmToCellX, FVector2D WorldCmToCellY)
{
    Material.SetVectorParameterValue(MapGrid, FLinearColor(WorldOriginCm.X, WorldOriginCm.Y,
        Cells ? Cells->GetSizeX() : 0, Cells ? Cells->GetSizeY() : 0));
    if (!Cells) return;
    Material.SetTextureParameterValue(RoomCells, Cells);
    Material.SetVectorParameterValue(MapAxes, FLinearColor(WorldCmToCellX.X, WorldCmToCellX.Y,
        WorldCmToCellY.X, WorldCmToCellY.Y));
}

void FrontRoomsAmbientToneMaterial::UpdateShare(UMaterialInstanceDynamic& Material, float Dark, float Lit)
{
    Material.SetVectorParameterValue(AmbientShare, FLinearColor(Dark, Lit, 0.f, 0.f));
}

void FrontRoomsAmbientToneMaterial::UpdateRun(UMaterialInstanceDynamic& Material, FLinearColor Weights)
{
    Material.SetVectorParameterValue(RunAmbient,Weights);
}

void FrontRoomsAmbientToneMaterial::UpdateProbe(UMaterialInstanceDynamic& Material,
    FLinearColor Constant, FLinearColor Vertical, FLinearColor Quadratic)
{
    Material.SetVectorParameterValue(ProbeConstant, Constant);
    Material.SetVectorParameterValue(ProbeVertical, Vertical);
    Material.SetVectorParameterValue(ProbeQuadratic, Quadratic);
}

#if WITH_EDITOR
namespace
{
    // FrontRoomsLook's actual packed Unity 6000.6.3f1 ambientProbe at 0ae6d85e. The horizontal square coefficient
    // is below 6e-9 in all channels, so the title trilight reduces to this quadratic in the vertical normal.
    const FLinearColor DefaultProbeConstant(.0613917932f, .0518551767f, .0265248939f, 0.f);
    const FLinearColor DefaultProbeVertical(-.0271522067f, -.0208111703f, -.00744577823f, 0.f);
    const FLinearColor DefaultProbeQuadratic(.00875463709f, .00666952832f, .00274075568f, 0.f);

    constexpr TCHAR SharedShader[] = TEXT(R"FR(
float3 normal = WorldNormal.xyz;
float normalLengthSq = dot(normal, normal);
if (ShadingModel.r < 0.5 || FirstPerson.r > 0.5 || normalLengthSq < 1e-6) return SceneColor.rgb;
normal *= rsqrt(normalLengthSq);
float3 p = LWCToFloat(WorldCm) + normal * 5.0;
float u = (p.x * 0.01 - TitleArea.y) / 12.0;
bool inTitle = TitleArea.w > 0.5 && abs(p.y * 0.01 - TitleArea.x) < 5.75 &&
    p.z > -170.0 && p.z < 290.0 && u > 0.0 && u < TitleArea.z;
float3 roomTone;
float3 strip = 0.0;
)FR");

    constexpr TCHAR TitleShader[] = TEXT(R"FR(
if (!inTitle) return SceneColor.rgb;
float3 tones[5] = {TitleTone0.rgb, TitleTone1.rgb, TitleTone2.rgb, TitleTone3.rgb, TitleTone4.rgb};
roomTone = tones[clamp((int)floor(u), 0, 4)];
)FR");

    constexpr TCHAR RunShader[] = TEXT(R"FR(
float stencil = floor(RunStencil.r + 0.5);
float receiver = stencil - 200.0;
if (RunAmbient.w > 0.5 && receiver >= 1.0 && receiver <= 3.0 &&
    abs(RunSceneDepth.r - RunCustomDepth.r) <= max(0.05, RunSceneDepth.r * 0.00001))
{
    float z = normal.z;
    float3 armed = (0.25 - 0.17*z - 0.02*z*z) * float3(0.93,0.97,1.0);
    float3 settled = (0.05 - 0.0225*z - 0.0025*z*z);
    if (receiver == 2.0)
        settled = 0.06 - 0.0475*z + 0.0125*z*z;
    if (RunAmbient.z > 0.5)
    {
        if (receiver == 1.0)
            settled = 0.06 - 0.015*z + 0.005*z*z;
        settled *= float3(1.0,0.30,0.24);
    }
    if (receiver == 3.0)
        settled = (0.12 - 0.065*z + 0.015*z*z) * float3(1.0,0.90,0.78);

    float3 radiance = max(0.0, armed*RunAmbient.x + settled*RunAmbient.y);
    return SceneColor.rgb + DiffuseColor.rgb * saturate(MaterialOcclusion.r) * radiance;
}
)FR");

    constexpr TCHAR MapShader[] = TEXT(R"FR(
float2 offset = p.xy - MapGrid.xy;
float2 cell = floor(float2(dot(offset, MapAxes.xy), dot(offset, MapAxes.zw)));
if (any(cell < 0.0) || any(cell >= MapGrid.zw)) return SceneColor.rgb;
float4 room = RoomCells.Load(int3((int2)cell, 0));
if (room.a <= 0.5) return SceneColor.rgb;
// Alpha is one plus the room's lamp fill, and rgb already carries the source's 0.3 to 1 over that fill.
float fill = saturate(room.a - 1.0);
roomTone = room.rgb * lerp(AmbientShare.x, AmbientShare.y, fill) / lerp(0.3, 1.0, fill);
)FR");

    constexpr TCHAR AmbientShader[] = TEXT(R"FR(
// The authored trilight is symmetric around the vertical axis. UE Z is Unity's Y.
float z = normal.z;
float3 radiance = max(0.0, ProbeConstant.rgb + ProbeVertical.rgb * z + ProbeQuadratic.rgb * (z*z));
float3 ambientDiffuse = DiffuseColor.rgb * saturate(MaterialOcclusion.r) * (radiance * roomTone + strip);
return SceneColor.rgb + ambientDiffuse;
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

    void Connect(UMaterialExpressionCustom& Target, FName Name, UMaterialExpression& Input, int32 Pin = 0)
    {
        auto& Param = Target.Inputs.AddDefaulted_GetRef();
        Param.InputName = Name;
        Param.Input.Connect(Pin, &Input);
    }

    void SceneTexture(UMaterial& Material, UMaterialExpressionCustom& Node, FName Name, ESceneTextureId Id, int32 Y)
    {
        auto* Texture = Add<UMaterialExpressionSceneTexture>(Material, -520, Y);
        Texture->SceneTextureId = Id;
        Connect(Node, Name, *Texture);
    }

    void Parameter(UMaterial& Material, UMaterialExpressionCustom& Node, FName Name, FLinearColor Value, int32 Y)
    {
        auto* Param = Add<UMaterialExpressionVectorParameter>(Material, -520, Y);
        Param->ParameterName = Name;
        Param->DefaultValue = Value;
        Connect(Node, Name, *Param, 5);
    }

    bool TextureParameter(UMaterial& Material, UMaterialExpressionCustom& Node, FName Name, int32 Y)
    {
        auto* Texture = Add<UMaterialExpressionTextureObjectParameter>(Material, -520, Y);
        Texture->ParameterName = Name;
        Texture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
        Texture->SamplerType = SAMPLERTYPE_Color;
        Connect(Node, Name, *Texture);
        return Texture->Texture != nullptr;
    }

    bool SaveAmbient(FrontRoomsAmbientToneMaterial::ERegion Region)
    {
        const bool bTitle = Region == FrontRoomsAmbientToneMaterial::ERegion::Title;
        const bool bRun = Region == FrontRoomsAmbientToneMaterial::ERegion::MapRun;
        const FString PackagePath = AssetPackage(Region);
        auto* Package = CreatePackage(*PackagePath);
        auto* Material = LoadObject<UMaterial>(nullptr, *AssetObject(PackagePath), nullptr, LOAD_NoWarn);
        const bool bNew = Material == nullptr;
        if (bNew)
            Material = NewObject<UMaterial>(Package, FName(*FPackageName::GetShortName(PackagePath)),
                RF_Public | RF_Standalone | RF_Transactional);
        if (!Material) return false;
        Material->PreEditChange(nullptr);
        Material->MaterialDomain = MD_PostProcess;
        Material->SetShadingModel(MSM_Unlit);
        Material->BlendableLocation = BL_SceneColorBeforeDOF;
        Material->BlendablePriority = bTitle ? 0 : 1;
        Material->GetExpressionCollection().Empty();

        auto* Node = Add<UMaterialExpressionCustom>(*Material, 0, 0);
        Node->Description = TEXT("Unity trilight diffuse contribution");
        Node->Code = SharedShader;
        if (bTitle) Node->Code += TitleShader + FrontRoomsPairStrip::TitleShader();
        else
        {
            Node->Code += TEXT("\nif (inTitle) return SceneColor.rgb;\n");
            if (bRun) Node->Code += RunShader;
            Node->Code += MapShader + FrontRoomsPairStrip::MapShader();
        }
        Node->Code += AmbientShader;
        Node->OutputType = CMOT_Float3;

        SceneTexture(*Material, *Node, TEXT("SceneColor"), PPI_PostProcessInput0, -360);
        SceneTexture(*Material, *Node, TEXT("DiffuseColor"), PPI_DiffuseColor, -230);
        SceneTexture(*Material, *Node, TEXT("MaterialOcclusion"), PPI_MaterialAO, -100);
        SceneTexture(*Material, *Node, TEXT("WorldNormal"), PPI_WorldNormal, 30);
        SceneTexture(*Material, *Node, TEXT("ShadingModel"), PPI_ShadingModelID, 160);
        SceneTexture(*Material, *Node, TEXT("FirstPerson"), PPI_IsFirstPerson, 290);
        Connect(*Node, TEXT("WorldCm"), *Add<UMaterialExpressionWorldPosition>(*Material, -520, 420));

        Parameter(*Material, *Node, ProbeConstant, DefaultProbeConstant, 550);
        Parameter(*Material, *Node, ProbeVertical, DefaultProbeVertical, 680);
        Parameter(*Material, *Node, ProbeQuadratic, DefaultProbeQuadratic, 810);
        Parameter(*Material, *Node, TitleArea, FLinearColor::Transparent, 940);
        if (bTitle)
        {
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(TitleCoefficients); ++Index)
                Parameter(*Material, *Node, TitleCoefficients[Index], FLinearColor::White, 1070 + Index * 130);
            using FrontRoomsTitleLightMaterial::GateParameters;
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(GateParameters); ++Index)
                Parameter(*Material, *Node, GateParameters[Index], FLinearColor::Transparent, 1720 + Index * 130);
        }
        else
        {
            Parameter(*Material, *Node, MapGrid, FLinearColor::Transparent, 1070);
            Parameter(*Material, *Node, MapAxes, FLinearColor::Transparent, 1200);
            Parameter(*Material, *Node, AmbientShare, FLinearColor(.3f, 1.f, 0.f, 0.f), 1980);
            if (!TextureParameter(*Material, *Node, RoomCells, 1330) ||
                !TextureParameter(*Material, *Node, FrontRoomsWallRows::RowParameter, 2110)) return false;
        }
        Parameter(*Material, *Node, FrontRoomsPairStrip::Parameter, FLinearColor::Transparent, 2240);
        if (!TextureParameter(*Material, *Node, FrontRoomsPairStrip::TableParameter, 2370)) return false;

        if (bRun)
        {
            SceneTexture(*Material,*Node,TEXT("RunStencil"),PPI_CustomStencil,1460);
            SceneTexture(*Material,*Node,TEXT("RunCustomDepth"),PPI_CustomDepth,1590);
            SceneTexture(*Material,*Node,TEXT("RunSceneDepth"),PPI_SceneDepth,1720);
            Parameter(*Material,*Node,RunAmbient,FLinearColor::Transparent,1850);
        }

        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Node);
        Material->PostEditChange();
        if (bNew) FAssetRegistryModule::AssetCreated(Material);
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, Material,
            *FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension()), Args);
    }
}

bool FrontRoomsAmbientToneMaterial::Generate()
{
    const bool bTitle = SaveAmbient(ERegion::Title);
    const bool bMap = SaveAmbient(ERegion::Map);
    return bTitle && bMap;
}

bool FrontRoomsAmbientToneMaterial::GenerateRunD9()
{
    return SaveAmbient(ERegion::MapRun);
}
#endif
