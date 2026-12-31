#include "FrontRoomsCreaseShade.h"

#include "Components/PostProcessComponent.h"
#include "Engine/World.h"
#include "FrontRoomsTracedLight.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    TAutoConsoleVariable<int32> CVarCreaseShade(TEXT("FrontRooms.CreaseShade"), 1,
        TEXT("Darkens creases under furniture, along skirting boards and round door frames. 0 turns the pass off."));
    // More than this leaves a dark patch on a wall in full light, where the original darkens only a third of the lamp light.
    TAutoConsoleVariable<float> CVarTraced(TEXT("FrontRooms.CreaseShade.Traced"), .5f, TEXT("Share of light a deep crease loses, traced tier."));
    TAutoConsoleVariable<float> CVarPainted(TEXT("FrontRooms.CreaseShade.Painted"), .5f, TEXT("Share of light a deep crease loses, painted tier."));

    constexpr TCHAR Package[] = TEXT("/Game/FrontRooms/RuntimeMaterials/M_CreaseShade");
    const FName StrengthName(TEXT("CreaseStrength")), SamplesName(TEXT("CreaseSamples"));

    // The options' LOW occlusion halves the sampling, as in the original.
    bool IsLowDetail()
    {
        static const auto* Detail = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO.DownsampleFactor"));
        return Detail && Detail->GetFloat() > 1.5f;
    }
}

bool UFrontRoomsCreaseShade::ShouldCreateSubsystem(UObject* Outer) const
{
    // Phones use the mobile renderer, which has neither the depth nor the normals at this point.
    return FApp::CanEverRender() && !(PLATFORM_ANDROID || PLATFORM_IOS) && Super::ShouldCreateSubsystem(Outer);
}

bool UFrontRoomsCreaseShade::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UFrontRoomsCreaseShade::OnWorldBeginPlay(UWorld& World)
{
    Super::OnWorldBeginPlay(World);
    auto* Parent = LoadObject<UMaterialInterface>(nullptr, Package, nullptr, LOAD_NoWarn | LOAD_Quiet);
    if (!Parent || !World.GetWorldSettings()) return;
    Volume = NewObject<UPostProcessComponent>(World.GetWorldSettings(), NAME_None, RF_Transient);
    Volume->bUnbound = true;
    Volume->bEnabled = false;
    Surface = UMaterialInstanceDynamic::Create(Parent, Volume);
    Volume->Settings.AddBlendable(Surface, 1.f);
    Volume->RegisterComponent();
}

void UFrontRoomsCreaseShade::Tick(float Seconds)
{
    Super::Tick(Seconds);
    if (!Surface) return;
    const float Wanted = CVarCreaseShade.GetValueOnGameThread() == 0 ? 0.f
        : FMath::Clamp((FrontRoomsTracedLight::IsLive() ? CVarTraced : CVarPainted).GetValueOnGameThread(), 0.f, 1.f);
    if (Wanted != Strength) Surface->SetScalarParameterValue(StrengthName, Strength = Wanted);
    // The air may be brought up to date later in the frame than this.
    Volume->bEnabled = Strength > 0.f && GFrameCounter > AirFrame + 1;
    const float Detail = IsLowDetail() ? 6.f : 10.f;
    if (Detail != Samples) Surface->SetScalarParameterValue(SamplesName, Samples = Detail);
}

TStatId UFrontRoomsCreaseShade::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsCreaseShade, STATGROUP_Tickables);
}

#if WITH_EDITOR
bool UFrontRoomsCreaseShade::Generate()
{
    const FString Path(Package), Name = FPackageName::GetShortName(Path);
    auto* Existing = LoadObject<UMaterial>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
    auto* Material = Existing ? Existing : NewObject<UMaterial>(CreatePackage(*Path), *Name, RF_Public | RF_Standalone);
    Material->PreEditChange(nullptr);
    Material->MaterialDomain = MD_PostProcess;
    Material->SetShadingModel(MSM_Unlit);
    Material->BlendableLocation = BL_SceneColorBeforeDOF;
    // After the painted ambient light, which has 0 and 1.
    Material->BlendablePriority = 2;
    Material->GetExpressionCollection().Empty();

    int32 Row = 0;
    const auto Place = [&](UMaterialExpression& Node, int32 Column)
    {
        Node.Material = Material;
        Node.MaterialExpressionEditorX = Column;
        Node.MaterialExpressionEditorY = Row += 120;
        Material->GetExpressionCollection().AddExpression(&Node);
    };
    auto* Shade = NewObject<UMaterialExpressionCustom>(Material);
    Place(*Shade, 0);
    Shade->Description = TEXT("Crease shade");
    Shade->OutputType = CMOT_Float3;
    Shade->IncludeFilePaths.Add(TEXT("/Project/FrontRoomsCreaseShade.ush"));
    Shade->Code = TEXT("return FRCreaseShade(SceneColour.rgb, GetDefaultSceneTextureUV(Parameters, PPI_SceneDepth), Parameters.SvPosition.xy, ")
        TEXT("SceneDepth.r, SceneNormal.rgb, SceneModel.r, SceneHeld.r, Strength, Samples);");
    Shade->Inputs.Reset();
    const auto Feed = [Shade](const TCHAR* Pin, UMaterialExpression& Source)
    {
        auto& Input = Shade->Inputs.AddDefaulted_GetRef();
        Input.InputName = Pin;
        Input.Input.Connect(0, &Source);
    };
    const auto Scene = [&](const TCHAR* Pin, ESceneTextureId Id)
    {
        auto* Node = NewObject<UMaterialExpressionSceneTexture>(Material);
        Place(*Node, -500);
        Node->SceneTextureId = Id;
        Feed(Pin, *Node);
    };
    Scene(TEXT("SceneColour"), PPI_PostProcessInput0);
    Scene(TEXT("SceneDepth"), PPI_SceneDepth);
    Scene(TEXT("SceneNormal"), PPI_WorldNormal);
    Scene(TEXT("SceneModel"), PPI_ShadingModelID);
    Scene(TEXT("SceneHeld"), PPI_IsFirstPerson);
    const auto Scalar = [&](const TCHAR* Pin, FName Parameter, float Default)
    {
        auto* Node = NewObject<UMaterialExpressionScalarParameter>(Material);
        Place(*Node, -500);
        Node->ParameterName = Parameter;
        Node->DefaultValue = Default;
        Feed(Pin, *Node);
    };
    Scalar(TEXT("Strength"), StrengthName, 0.f);
    Scalar(TEXT("Samples"), SamplesName, 10.f);
    Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Shade);
    Material->PostEditChange();
    if (!Existing) FAssetRegistryModule::AssetCreated(Material);
    Material->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    const bool bSaved = UPackage::SavePackage(Material->GetPackage(), Material,
        *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()), Args);
    UE_LOG(LogTemp, Display, TEXT("Crease shade material: %s."), bSaved ? TEXT("saved") : TEXT("not saved"));
    return bSaved;
}
#endif
