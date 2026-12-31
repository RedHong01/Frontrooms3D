#include "FrontRoomsStructuresSP1WallBoxes.h"
#include "FrontRoomsStructuresDryHidSession.h"
#include "../../../UnrealCore/FrontRoomsSP1Night.hpp"

#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsStructuresSP1WallBoxes
{
namespace
{
    struct FPose
    {
        FVector Position;
        FVector Forward;
        FVector Up;
        FVector Scale;

        FTransform Transform() const
        {
            return FTransform(FRotationMatrix::MakeFromXZ(Forward, Up).ToQuat(), Position, Scale);
        }
    };

    struct FParts
    {
        FPose Body, Lens;
    };

#include "FrontRoomsStructuresSP1WallBoxSource.inl"

    struct FCeilingPatch
    {
        int32 Fixture;
        FPose Pose;
        FLinearColor SourceEmission;
    };

#include "FrontRoomsStructuresSP1CeilingGlowSource.inl"

    namespace Special = FrontRoomsLampSpecialMaterials;
    constexpr auto GlowPart = Special::EPart::WallBoxGlow;

    constexpr TCHAR HousingPath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/WallBox/Models/ZL_WALLBOX/ZL_WALLBOX_Housing_L0.ZL_WALLBOX_Housing_L0");
    constexpr TCHAR LensPath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/WallBox/Models/ZL_WALLBOX/ZL_WALLBOX_Lens.ZL_WALLBOX_Lens");
    constexpr TCHAR OriginalFinishPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_ZL_WALLBOX_Lens.M_ZL_WALLBOX_Lens");
    constexpr TCHAR StainlessPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin");
    constexpr TCHAR LensDrivePath[] = TEXT("/Game/FrontRooms/UnityImported/TitleLenses/M_TitleLens_ZL_WALLBOX_Lens.M_TitleLens_ZL_WALLBOX_Lens");
    const FName WallBoxSlot(TEXT("ZL_WALLBOX_Lens"));
    const FName LensEmission(TEXT("TitleLensEmission"));
    const FLinearColor AuthoredWhite(.90f, .97f, 1.f);

    UStaticMesh* LoadMesh(const TCHAR* Path)
    {
        return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, Path));
    }

    UMaterialInterface* LoadSurface(const TCHAR* Path)
    {
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, Path));
    }

    UStaticMeshComponent& Place(AActor& Owner, USceneComponent& Root, UStaticMesh& Mesh, UMaterialInterface& Material,
        int32 Slot, const FPose& Pose, FName Identity, FName IndexTag)
    {
        auto* Draw = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Draw);
        Draw->SetupAttachment(&Root);
        Draw->SetMobility(EComponentMobility::Movable);
        Draw->SetRelativeTransform(Pose.Transform());
        Draw->SetStaticMesh(&Mesh);
        Draw->SetMaterial(Slot, &Material);
        Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Draw->SetCastShadow(false);
        Draw->SetCanEverAffectNavigation(false);
        Draw->ComponentTags.Add(Identity);
        Draw->ComponentTags.Add(IndexTag);
        return *Draw;
    }

    UMaterialInstanceDynamic* MakeFlatLens(AActor& Owner, UMaterialInterface& Parent, FName Color,
        FLinearColor SourceColor)
    {
        FLinearColor Default;
        if (!Parent.GetVectorParameterValue(FMaterialParameterInfo(Color), Default)) return nullptr;
        auto* Result = UMaterialInstanceDynamic::Create(&Parent, &Owner);
        if (Result)
            Result->SetVectorParameterValue(Color, FrontRoomsLampLens::LinearPropertyBlockEmission(SourceColor));
        return Result;
    }
}

bool FState::Mount(AActor& Owner, USceneComponent& Root, TArray<TWeakObjectPtr<UPrimitiveComponent>>& Today,
    TArray<TWeakObjectPtr<UPrimitiveComponent>>& New)
{
    auto* Housing = LoadMesh(HousingPath);
    auto* Lens = LoadMesh(LensPath);
    auto* Original = LoadSurface(OriginalFinishPath);
    auto* DrivenLens = LoadSurface(LensDrivePath);
    auto* Cube = LoadMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Quad = LoadMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Steel = LoadSurface(StainlessPath);
    auto* Unlit = LoadSurface(FrontRoomsDoorLeakMaterial::ObjectPath);
    auto* GlowMesh = FrontRoomsSurfaceBinding::PrepareMeshForDraw(Special::LoadMesh(GlowPart));
    auto* GlowMaterial = FrontRoomsSurfaceBinding::PrepareForDraw(Special::LoadMaterial(GlowPart));
    const int32 GlowSlot = GlowMesh ? Special::FindSlot(*GlowMesh, GlowPart) : INDEX_NONE;
    const int32 BodySlot = Housing ? Housing->GetMaterialIndex(WallBoxSlot) : INDEX_NONE;
    const int32 LensSlot = Lens ? Lens->GetMaterialIndex(WallBoxSlot) : INDEX_NONE;
    if (!Original || !DrivenLens || !Cube || !Quad || !Steel || !Unlit || !GlowMaterial ||
        BodySlot == INDEX_NONE || LensSlot == INDEX_NONE || GlowSlot == INDEX_NONE)
        return false;

    auto* Legacy = MakeFlatLens(Owner, *Unlit, FrontRoomsDoorLeakMaterial::ColorParameter, FLinearColor(1.6f, 1.7f, 1.75f));
    if (!Legacy) return false;

    for (int32 I = 0; I < FixtureCount; ++I)
    {
        const FName IndexTag(*FString::Printf(TEXT("SP1WallBox%d"), I));
        const auto Add = [&](auto& Target, auto& Mesh, auto& Material, int32 Slot,
            const FPose& Pose, FName Identity, bool bVisible)
        {
            auto& Draw = Place(Owner, Root, Mesh, Material, Slot, Pose, Identity, IndexTag);
            Draw.SetVisibility(bVisible);
            Draw.RegisterComponent();
            Target.Add(&Draw);
        };
        const auto& O = OriginalToday[I];
        const auto& A = OriginalNew[I];
        Add(Today, *Cube, *Steel, 0, O.Body, TodayBody, false);
        Add(Today, *Quad, *Legacy, 0, O.Lens, TodayLens, false);
        Add(New, *Housing, *Original, BodySlot, A.Body, NewBody, true);
        auto* Drive = MakeFlatLens(Owner, *DrivenLens, LensEmission, FLinearColor::Black);
        if (!Drive) return false;
        Lamps[I].Lens = Drive;
        Add(New, *Lens, *Drive, LensSlot, A.Lens, NewLens, true);
    }
    for (const auto& Patch : OriginalCeilingPatches)
    {
        auto* Drive = UMaterialInstanceDynamic::Create(GlowMaterial, &Owner);
        if (!Drive) return false;
        Special::SetGlowDrive(*Drive, GlowPart, FrontRoomsLampLens::LinearPropertyBlockEmission(Patch.SourceEmission));
        Lamps[Patch.Fixture].Glow = Drive;
        const FName IndexTag(*FString::Printf(TEXT("SP1WallBox%d"), Patch.Fixture));
        auto& Draw = Place(Owner, Root, *GlowMesh, *Drive, GlowSlot, Patch.Pose, TEXT("SP1NewWallBoxCeilingGlow"), IndexTag);
        Draw.RegisterComponent();
        FrontRoomsPanelLight::StandIn(Draw);
        New.Add(&Draw);
    }
    return true;
}

void FState::BindSpot(int32 Fixture, USpotLightComponent& Spot)
{
    auto& Lamp = Lamps[Fixture];
    Lamp.Spot = &Spot;
    Lamp.TodayColor = Spot.LightColor;
    Lamp.TodayIntensity = Spot.Intensity;
    Lamp.bTodayVisible = Spot.GetVisibleFlag();
    Spot.ComponentTags.Add(SpotFamily);
    Spot.ComponentTags.Add(FName(*FString::Printf(TEXT("SP1WallBox%d"), Fixture)));
}

void FState::SelectAssets(bool bToday)
{
    if (!Circuit.SelectAssets(bToday)) return;
    for (int32 I = 0; I < FixtureCount; ++I)
    {
        if (!bToday)
        {
            Publish(I, true);
            continue;
        }
        const auto& Lamp = Lamps[I];
        if (auto* Spot = Lamp.Spot.Get())
        {
            Spot->SetLightColor(Lamp.TodayColor.ReinterpretAsLinear(), false);
            const float Scale = I < frontrooms::migration::sp1_night::HallWallCount ? HallScale : 1.f;
            Spot->SetIntensity(Lamp.TodayIntensity * Scale);
            Spot->SetVisibility(Lamp.bTodayVisible);
        }
    }
}

void FState::SetHallScale(float Scale)
{
    if (HallScale == Scale) return;
    HallScale = Scale;
    for (int32 I = 0; I < frontrooms::migration::sp1_night::HallWallCount; ++I)
    {
        if (!IsToday()) Publish(I, true);
        else if (auto* Spot = Lamps[I].Spot.Get()) Spot->SetIntensity(Lamps[I].TodayIntensity * HallScale);
    }
}

void FState::Tick(float Now, float DeltaSeconds, bool bGameModes, TOptional<float> GalleryMains)
{
    if (Circuit.IsToday()) return;
    Circuit.TickWithMains(GalleryMains.Get(Circuit.Mains(Now)), DeltaSeconds, bGameModes);
    for (int32 I = 0; I < FixtureCount; ++I) Publish(I, false);
}

void FState::SaveDryHid(UFrontRoomsStructuresDryHidSession& Session, const UWorld& World) const
{
    if (IsToday()) return;
    for (int32 I = 0; I < FixtureCount; ++I)
    {
        // This is the original BuildSlide wall-box request index and the native component tag.
        Session.SaveLamp(World, FrontRoomsGalleryDryHid::District::Slide, {static_cast<uint32>(I)},
            {Circuit.Arc(I), Lamps[I].Published});
    }
}

void FState::RestoreDryHid(const UFrontRoomsStructuresDryHidSession& Session, const UWorld& World)
{
    if (IsToday()) return;
    for (int32 I = 0; I < FixtureCount; ++I)
    {
        if (const auto Saved = Session.RestoreLamp(World, FrontRoomsGalleryDryHid::District::Slide,
            {static_cast<uint32>(I)}))
        {
            Circuit.RestoreArc(I, Saved->arc, Saved->published);
            Publish(I, true);
        }
    }
}

void FState::Publish(int32 Fixture, bool bForce)
{
    auto& Lamp = Lamps[Fixture];
    const auto& Output = Circuit.Output(static_cast<std::size_t>(Fixture));
    const auto& Last = Lamp.Published;
    const auto& Tint = Output.tint;
    const float ColorDelta = FMath::Abs(Tint[0] - Last.tint[0]) +
        FMath::Abs(Tint[1] - Last.tint[1]) + FMath::Abs(Tint[2] - Last.tint[2]);
    if (!bForce && FMath::Abs(Output.level - Last.level) < .004f && ColorDelta < .006f) return;
    Lamp.Published = Output;
    const FLinearColor AuthoredColor = AuthoredWhite * FLinearColor(Tint[0], Tint[1], Tint[2]);
    const float Scale = Fixture < frontrooms::migration::sp1_night::HallWallCount ? HallScale : 1.f;
    const float Level = Output.level * Scale;
    const FLinearColor Emission = FrontRoomsLampLens::LinearPropertyBlockEmission(AuthoredColor * (1.65f * Level));
    if (auto* Spot = Lamp.Spot.Get())
    {
        Spot->SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(AuthoredColor));
        Spot->SetIntensity(Lamp.TodayIntensity * Level);
        Spot->SetVisibility(Level > .001f);
    }
    if (auto* Lens = Lamp.Lens.Get()) Lens->SetVectorParameterValue(LensEmission, Emission);
    if (auto* Glow = Lamp.Glow.Get()) Special::SetGlowDrive(*Glow, GlowPart, Emission);
}
}
