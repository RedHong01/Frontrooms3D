#include "FrontRoomsWalkableStairLighting.h"
#include "FrontRoomsPhotometry.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/StaticMesh.h"
#include "Generators/SweepGenerator.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "../../../UnrealCore/FrontRoomsWalkableStair.hpp"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace
{
    using Stair = frontrooms::migration::WalkableStairGeometry;

    constexpr float SourceIntensity = 2.2f;
    constexpr float SpotRangeCm = 560.f;
    constexpr TCHAR WrapKit[] = TEXT("Kit_WrapFixture_4ft");
    constexpr TCHAR WrapSlot[] = TEXT("Run_WrapLens");
    constexpr TCHAR WrapSource[] = TEXT("M_Run_WrapLens_StairInside");
    constexpr TCHAR PilotSource[] = TEXT("M_Run_NeonPilot_StairInside");
    constexpr TCHAR WrapDrive[] = TEXT("M_Stair_WrapLensDriven");
    constexpr TCHAR PilotDrive[] = TEXT("M_Stair_NeonPilotDriven");
    constexpr TCHAR EmissionParameter[] = TEXT("StairEmission");
    const FLinearColor SpotColor(1.f, .955f, .9f);
    const FLinearColor LensPeak = FLinearColor(1.f, .97f, .92f) * 2.4f;
    const FLinearColor PilotPeak = FLinearColor(1.f, .08f, .04f) * 1.4f;

    FVector Centimetres(float X, float Y, float Z) { return FVector(Z, X, Y) * 100.; }

    UStaticMesh* LoadKit(const TCHAR* Name)
    {
        const FString Object = FString::Printf(TEXT("%s_%s_LOD0"), Name, Name);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Name, *Object, *Object);
        return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    UMaterialInterface* LoadMaterial(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), Name, Name);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    template<class T>
    T* Attach(AActor& Owner, USceneComponent& Parent, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        T* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Parts.Add(Part);
        return Part;
    }

    int32 FindSlot(const UStaticMesh& Mesh, FName Name)
    {
        return Mesh.GetStaticMaterials().IndexOfByPredicate([Name](const FStaticMaterial& Slot)
        {
#if WITH_EDITORONLY_DATA
            if (Slot.ImportedMaterialSlotName == Name) return true;
#endif
            return Slot.MaterialSlotName == Name;
        });
    }

    void UseInteriorMaterials(UStaticMeshComponent& Part, const UStaticMesh& Mesh)
    {
        for (int32 I = 0; I < Mesh.GetStaticMaterials().Num(); ++I)
        {
            const FStaticMaterial& Slot = Mesh.GetStaticMaterials()[I];
            FName Name = Slot.MaterialSlotName;
#if WITH_EDITORONLY_DATA
            if (!Slot.ImportedMaterialSlotName.IsNone()) Name = Slot.ImportedMaterialSlotName;
#endif
            const FString MaterialName = FString::Printf(TEXT("M_%s_StairInside"), *Name.ToString());
            if (UMaterialInterface* Inside = LoadMaterial(*MaterialName)) Part.SetMaterial(I, Inside);
        }
    }

    UStaticMeshComponent* MountMesh(AActor& Owner, USceneComponent& Parent, TArray<TWeakObjectPtr<USceneComponent>>& Parts,
        UStaticMesh& Mesh, const FTransform& Pose, const FName Tag, bool bCastShadow = false)
    {
        auto* Part = Attach<UStaticMeshComponent>(Owner, Parent, Parts);
        Part->ComponentTags.Add(Tag);
        Part->SetStaticMesh(&Mesh);
        Part->SetRelativeTransform(Pose);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(bCastShadow);
        Part->SetLightingChannels(false, true, false);
        UseInteriorMaterials(*Part, Mesh);
        Part->RegisterComponent();
        return Part;
    }

    void AddEmt(AActor& Owner, USceneComponent& Shell, TArray<TWeakObjectPtr<USceneComponent>>& Parts,
        FVector Feed, float Radius, float Length, UMaterialInterface& Material)
    {
        UE::Geometry::FCylinderGenerator Source;
        Source.Radius[0] = Source.Radius[1] = Radius;
        Source.Height = Length;
        Source.AngleSamples = 10;
        Source.bCapped = true;
        Source.Generate();
        auto* Part = Attach<UDynamicMeshComponent>(Owner, Shell, Parts);
        Part->ComponentTags.Add(TEXT("FrontRooms.Stair.Emergency.Emt"));
        Part->SetMesh(UE::Geometry::FDynamicMesh3(&Source));
        Part->SetRelativeLocation(Feed);
        Part->SetMaterial(0, &Material);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(true);
        Part->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);  // the only path with Lumen cards
        Part->SetLightingChannels(false, true, false);
        Part->RegisterComponent();
    }
}

bool FFrontRoomsWalkableStairLighting::Build(AActor& Owner, USceneComponent& Shell,
    TArray<TWeakObjectPtr<USceneComponent>>& Parts)
{
    Reset();
    const FQuat WallMount = FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector::RightVector).ToQuat();
    const FWrapMount Mounts[] =
    {
        {TEXT("FrontRooms.Stair.Wrap.Exit"), FTransform(Centimetres(0, Stair::SlabY, Stair::DoorWallZ + .80f)),
            FRotator(-90, 0, 0), SpotRangeCm, 1.f},
        {TEXT("FrontRooms.Stair.Wrap.Turn"), FTransform(WallMount, Centimetres(Stair::InnerX, Stair::TurnY + 2.55f, 5.f)),
            FVector(.1, -.45, -1).Rotation(), SpotRangeCm, 1.f},
        {TEXT("FrontRooms.Stair.Wrap.Far"), FTransform(Centimetres(0, -.21f, 1.4f)),
            FRotator(-65, 0, 0), SpotRangeCm, .35f}
    };
    bool bReady = true;
    for (const FWrapMount& Mount : Mounts) bReady = MountWrap(Owner, Shell, Parts, Mount) && bReady;
    for (const float Floor : {0.f, Stair::FarY})
    {
        const bool bFar = Floor < -1.f;
        const FTransform Cabinet(FRotator(0, 90, 0), Centimetres(-Stair::InnerX, Floor + 2.25f, Stair::DoorWallZ + .55f));
        const FVector AimPoints[] = {Centimetres(0, Floor + 1.f, Stair::DoorWallZ),
            bFar ? Centimetres(-Stair::FlightX, Floor + .4f, Stair::ExitEdgeZ + .3f)
                 : Centimetres(Stair::FlightX, -.6f, Stair::ExitEdgeZ + .6f)};
        bReady = MountEmergency(Owner, Shell, Parts, Cabinet, AimPoints, bFar ? -20.5f : Stair::SlabY * 100.f) && bReady;
    }
    SetLevel(1.f);
    return bReady;
}

bool FFrontRoomsWalkableStairLighting::BuildVestibule(AActor& Owner, USceneComponent& Shell, float CeilingCm, float InnerCm,
    TArray<TWeakObjectPtr<USceneComponent>>& Parts)
{
    Reset();
    const FWrapMount Mount{TEXT("FrontRooms.Vestibule.Wrap"), FTransform(FVector(0, 0, CeilingCm)), FRotator(-90, 0, 0), 420.f, 1.f};
    const bool bWrap = MountWrap(Owner, Shell, Parts, Mount);
    const FTransform Cabinet(FRotator(0, 90, 0), FVector(-95, -InnerCm, 198));
    const FVector AimPoints[] = {{-InnerCm, 0, 100}, {InnerCm, 0, 20}};
    const bool bEmergency = MountEmergency(Owner, Shell, Parts, Cabinet, AimPoints, CeilingCm);
    SetLevel(1.f);
    return bWrap && bEmergency;
}

bool FFrontRoomsWalkableStairLighting::MountWrap(AActor& Owner, USceneComponent& Shell,
    TArray<TWeakObjectPtr<USceneComponent>>& Parts, const FWrapMount& Mount)
{
    UStaticMesh* Mesh = LoadKit(WrapKit);
    if (!Mesh)
    {
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms stair lighting could not load Kit_WrapFixture_4ft."));
        return false;
    }
    const int32 Slot = FindSlot(*Mesh, FName(WrapSlot));
    UMaterialInterface* Lens = LoadMaterial(WrapDrive);
    if (Slot == INDEX_NONE || !Lens)
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms stair wraparound lens needs the Run_WrapLens slot and StairLights material bake."));

    auto* Fixture = MountMesh(Owner, Shell, Parts, *Mesh, Mount.Pose, Mount.Tag);
    if (Lens && Slot != INDEX_NONE)
        if (auto* Drive = Fixture->CreateDynamicMaterialInstance(Slot, Lens))
            Emitters.Add({Drive, LensPeak * Mount.LensGain, false});

    for (const float End : {-30.f, 30.f})
    {
        auto* Spot = Attach<USpotLightComponent>(Owner, Shell, Parts);
        Spot->ComponentTags.Add(Mount.Tag);
        Spot->SetRelativeLocation(Mount.Pose.TransformPositionNoScale(FVector(0, End, -9)));
        Spot->SetRelativeRotation(Mount.Aim);
        Spot->SetIntensityUnits(ELightUnits::Lumens);
        Spot->SetAttenuationRadius(Mount.RangeCm);
        Spot->SetOuterConeAngle(85);
        Spot->SetInnerConeAngle(60);
        Spot->SetLightColor(SpotColor, false);
        Spot->SetCastShadows(true);
        // The cone is 170 degrees wide, and far off its axis a shadow map lets light in just behind a step. The last ten
        // centimetres are looked up on screen instead. A smaller shadow bias would darken the walls. Traced lamps ignore this.
        Spot->ContactShadowLength = 10.f;
        Spot->ContactShadowLengthInWS = true;
        Spot->SetLightingChannels(false, true, false);
        Spot->RegisterComponent();
        Spots.Add(Spot);
    }
    return Slot != INDEX_NONE && Lens;
}

bool FFrontRoomsWalkableStairLighting::MountEmergency(AActor& Owner, USceneComponent& Shell,
    TArray<TWeakObjectPtr<USceneComponent>>& Parts, const FTransform& CabinetPose, TConstArrayView<FVector> AimPoints,
    float CeilingCm)
{
    UStaticMesh* CabinetMesh = LoadKit(TEXT("Kit_EmergencyTwinHead"));
    UStaticMesh* YokeMesh = LoadKit(TEXT("Kit_EmergencyTwinHead_Yoke"));
    UStaticMesh* HeadMesh = LoadKit(TEXT("Kit_EmergencyTwinHead_Lamp"));
    UMaterialInterface* Pilot = LoadMaterial(PilotDrive);
    UMaterialInterface* Emt = LoadMaterial(TEXT("M_Stair_Emt"));
    if (!CabinetMesh || !YokeMesh || !HeadMesh || !Emt)
    {
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms stair lighting could not load an authored twin-head part or EMT finish."));
        return false;
    }
    const int32 PilotSlot = FindSlot(*CabinetMesh, TEXT("Run_NeonPilot"));
    if (PilotSlot == INDEX_NONE || !Pilot)
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms stair emergency pilot needs the Run_NeonPilot slot and StairLights material bake."));

    // Authored sidecar positions in Unity metres. The cabinet's back plane is z = 0.
    const FVector Mounts[] = {Centimetres(.112f, .201f, .05928f), Centimetres(-.112f, .201f, .05928f)};
    const FVector Trunnion = Centimetres(0, .085f, 0);
    auto* Cabinet = MountMesh(Owner, Shell, Parts, *CabinetMesh, CabinetPose,
        TEXT("FrontRooms.Stair.Emergency.Cabinet"), true);
    if (PilotSlot != INDEX_NONE && Pilot)
        if (auto* Drive = Cabinet->CreateDynamicMaterialInstance(PilotSlot, Pilot))
            Emitters.Add({Drive, PilotPeak, true});

    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Mounts); ++Index)
    {
        const FVector Direction = CabinetPose.InverseTransformPosition(AimPoints[Index]) - Mounts[Index] - Trunnion;
        const double Yaw = FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X));
        const FTransform YokePose(FRotator(0, Yaw, 0), Mounts[Index]);
        auto* Yoke = MountMesh(Owner, *Cabinet, Parts, *YokeMesh, YokePose, TEXT("FrontRooms.Stair.Emergency.Yoke"), true);
        const FVector InYoke = YokePose.InverseTransformVectorNoScale(Direction);
        const double Pitch = FMath::RadiansToDegrees(FMath::Atan2(InYoke.Z, InYoke.X));
        MountMesh(Owner, *Yoke, Parts, *HeadMesh, FTransform(FRotator(Pitch, 0, 0), Trunnion),
            TEXT("FrontRooms.Stair.Emergency.Head"), true);
    }
    const FVector Feed = CabinetPose.TransformPosition(Centimetres(0, .1965f, .03f));
    const float Length = FMath::Max(5.f, CeilingCm - static_cast<float>(Feed.Z));
    AddEmt(Owner, Shell, Parts, Feed, .89f, Length, *Emt);
    AddEmt(Owner, Shell, Parts, Feed + FVector(0, 0, Length - 4.5f), 1.1f, 4.f, *Emt);
    return PilotSlot != INDEX_NONE && Pilot;
}

void FFrontRoomsWalkableStairLighting::SetLevel(float Level) const
{
    Level = FMath::Clamp(Level, 0.f, 1.f);
    for (const auto& Entry : Spots)
        if (auto* Spot = Entry.Get())
        {
            Spot->SetIntensity(FrontRoomsPhotometry::SpotLumens(SourceIntensity * Level, Spot->OuterConeAngle));
            Spot->SetVisibility(Level > .001f);
        }
    for (const auto& Entry : Emitters)
        if (auto* Material = Entry.Material.Get())
            Material->SetVectorParameterValue(FName(EmissionParameter),
                Entry.Peak * (Entry.bMainsPilot ? FMath::Clamp(2.f * Level - 1.f, 0.f, 1.f) : Level));
}

void FFrontRoomsWalkableStairLighting::Reset()
{
    Spots.Reset();
    Emitters.Reset();
}

#if WITH_EDITOR
namespace
{
    bool GenerateEmissionMaterial(const TCHAR* SourceName, const TCHAR* OutputName,
        const TCHAR* MaskPath, const FLinearColor& Peak)
    {
        auto* Source = Cast<UMaterial>(LoadMaterial(SourceName));
        UTexture2D* Mask = MaskPath ? LoadObject<UTexture2D>(nullptr, MaskPath, nullptr, LOAD_NoWarn) : nullptr;
        if (!Source || (MaskPath && !Mask))
        {
            UE_LOG(LogTemp, Error, TEXT("FrontRooms stair lighting needs the imported %s surface and its authored emission mask."), SourceName);
            return false;
        }

        const FString PackageName = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s"), OutputName);
        UPackage* Package = CreatePackage(*PackageName);
        UMaterial* Material = Cast<UMaterial>(LoadMaterial(OutputName));
        const bool bNew = !Material;
        if (bNew)
        {
            Material = DuplicateObject<UMaterial>(Source, Package, FName(OutputName));
            if (!Material) return false;
            Material->SetFlags(RF_Public | RF_Standalone);
        }

        Material->PreEditChange(nullptr);
        auto& Expressions = Material->GetExpressionCollection();
        UMaterialExpressionVectorParameter* Color = nullptr;
        for (UMaterialExpression* Expression : Expressions.Expressions)
            if (auto* Parameter = Cast<UMaterialExpressionVectorParameter>(Expression);
                Parameter && Parameter->ParameterName == FName(EmissionParameter))
            {
                Color = Parameter;
                break;
            }
        if (!Color)
        {
            Color = NewObject<UMaterialExpressionVectorParameter>(Material, NAME_None, RF_Transactional);
            Color->Material = Material;
            Color->ParameterName = FName(EmissionParameter);
            Color->MaterialExpressionEditorX = -500;
            Color->MaterialExpressionEditorY = 1600;
            Expressions.AddExpression(Color);

            UMaterialExpression* Driven = Color;
            if (Mask)
            {
                auto* Sample = NewObject<UMaterialExpressionTextureSample>(Material, NAME_None, RF_Transactional);
                Sample->Material = Material;
                Sample->Texture = Mask;
                Sample->AutoSetSampleType();
                Sample->MaterialExpressionEditorX = -500;
                Sample->MaterialExpressionEditorY = 1850;
                Expressions.AddExpression(Sample);

                auto* Multiply = NewObject<UMaterialExpressionMultiply>(Material, NAME_None, RF_Transactional);
                Multiply->Material = Material;
                Multiply->MaterialExpressionEditorX = -200;
                Multiply->MaterialExpressionEditorY = 1600;
                Multiply->A.Connect(0, Color);
                Multiply->B.Connect(0, Sample);
                Expressions.AddExpression(Multiply);
                Driven = Multiply;
            }
            Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Driven);
        }
        Color->DefaultValue = Peak;
        Material->PostEditChange();
        if (bNew) FAssetRegistryModule::AssetCreated(Material);
        Package->MarkPackageDirty();
        const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, Material, *Filename, Args);
    }
}

bool FFrontRoomsWalkableStairLighting::HasMaterialSources()
{
    return LoadMaterial(WrapSource) && LoadMaterial(PilotSource);
}

bool FFrontRoomsWalkableStairLighting::GenerateMaterials()
{
    const bool bWrap = GenerateEmissionMaterial(WrapSource, WrapDrive,
        TEXT("/Game/FrontRooms/UnityImported/Textures/Run_WrapLens_E.Run_WrapLens_E"), LensPeak);
    const bool bPilot = GenerateEmissionMaterial(PilotSource, PilotDrive, nullptr, PilotPeak);
    return bWrap && bPilot;
}
#endif
