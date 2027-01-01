#include "FrontRoomsOfficeKitLod.h"

#include "FrontRoomsSurfaceBinding.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "Scalability.h"
#include "StaticMeshResources.h"

namespace
{
    namespace Core = frontrooms::migration::office_lod;
    using namespace FrontRoomsOfficeKitLod;

    bool GetVector(const FJsonObject& Root, const TCHAR* Field, FVector& Out)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (!Root.TryGetArrayField(Field, Values) || Values->Num() != 3) return false;
        for (int32 Axis = 0; Axis < 3; ++Axis)
            if (!(*Values)[Axis]->TryGetNumber(Out[Axis]) || !FMath::IsFinite(Out[Axis])) return false;
        return true;
    }

    TArray<float> ReadDistances(const FJsonObject& Authored)
    {
        TArray<float> Distances;
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (!Authored.TryGetArrayField(TEXT("lodDistances"), Values)) return Distances;
        for (const auto& Value : *Values)
        {
            double Number = 0.;
            if (Value->TryGetNumber(Number) && FMath::IsFinite(Number)) Distances.Add(static_cast<float>(Number));
            else if (Value->IsNull()) Distances.Add(0.f);
            else return {};
        }
        return Distances;
    }

    UStaticMeshComponent* MakeDraw(UStaticMeshComponent& Source)
    {
        auto* Owner = Source.GetOwner();
        auto* Result = NewObject<UStaticMeshComponent>(Owner, NAME_None, RF_Transient);
        Result->SetupAttachment(&Source);
        Result->SetMobility(EComponentMobility::Movable);
        Result->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Result->SetCanEverAffectNavigation(false);
        Result->SetCastShadow(Source.CastShadow);
        Result->SetVisibility(false);
        const TArray<float>& Own = Source.GetCustomPrimitiveData().Data;
        for (int32 Index = 0; Index < Own.Num(); ++Index) Result->SetCustomPrimitiveDataFloat(Index, Own[Index]);
        Result->RegisterComponent();
        return Result;
    }

    float DesktopLodBias()
    {
        // The campaign settings present Low, Medium, High and Ultra, the matching Unity tiers.
        constexpr float Bias[] = {.4f, .7f, 1.f, 2.f};
        return Bias[FMath::Clamp(Scalability::GetQualityLevels().ViewDistanceQuality, 0, int32(UE_ARRAY_COUNT(Bias)) - 1)];
    }
}

TArray<FSoftObjectPath> FrontRoomsOfficeKitLod::Siblings(const UStaticMesh& Lod0)
{
    TArray<FSoftObjectPath> Result;
    FString Stem = Lod0.GetName();
    if (!Stem.RemoveFromEnd(TEXT("_LOD0"))) return Result;
    Result.Add(FSoftObjectPath(&Lod0));
    const FString Folder = FPackageName::GetLongPackagePath(Lod0.GetOutermost()->GetName());
    for (int32 Level = 1; Level < MAX_STATIC_MESH_LODS; ++Level)
    {
        const FString Name = FString::Printf(TEXT("%s_LOD%d"), *Stem, Level);
        const FString Package = Folder / Name;
        if (!FPackageName::DoesPackageExist(Package)) break;
        Result.Add(FSoftObjectPath(Package + TEXT(".") + Name));
    }
    return Result;
}

FSoftObjectPath FrontRoomsOfficeKitLod::FadeMaterialPath(const UMaterialInterface& Source)
{
    const FString Name = Source.GetName() + TEXT("_OfficeLodFade");
    return FSoftObjectPath(TEXT("/Game/FrontRooms/OfficeLod/") + Name + TEXT(".") + Name);
}

bool UFrontRoomsOfficeKitLodSubsystem::DoesSupportWorldType(EWorldType::Type WorldType) const
{
    return WorldType == EWorldType::Game || WorldType == EWorldType::PIE || WorldType == EWorldType::GamePreview;
}

TStatId UFrontRoomsOfficeKitLodSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsOfficeKitLodSubsystem, STATGROUP_Tickables);
}

void UFrontRoomsOfficeKitLodSubsystem::Track(UStaticMeshComponent& Source, const FJsonObject& Authored,
    TArray<TObjectPtr<UStaticMeshComponent>>& OwnedComponents)
{
    UStaticMesh* Mesh = Source.GetStaticMesh();
    if (!Mesh) return;
    const auto* Known = KnownLevels.Find(Mesh);
    auto Levels = Known ? *Known : KnownLevels.Add(Mesh, Siblings(*Mesh));
    if (Levels.Num() < 2) return;

    FVector Min, Max;
    if (!GetVector(Authored, TEXT("boundsMin"), Min) || !GetVector(Authored, TEXT("boundsMax"), Max)) return;
    const FVector Centre = (Max + Min) * .5;
    const float Size = static_cast<float>((Max - Min).GetMax());
    const auto Distances = ReadDistances(Authored);
    const auto Heights = Core::Heights(Levels.Num(), Size, {Distances.GetData(), static_cast<size_t>(Distances.Num())});
    if (Heights.empty()) return;

    FEntry& Entry = Entries.AddDefaulted_GetRef();
    Entry.Source = &Source;
    Entry.Levels = MoveTemp(Levels);
    Entry.Heights.Append(Heights.data(), static_cast<int32>(Heights.size()));
    Entry.CentreCm = FVector(Centre.Z, Centre.X, Centre.Y) * 100.;
    Entry.SizeMetres = Size;
    for (auto& DrawSlot : Entry.Draws)
    {
        auto* Component = MakeDraw(Source);
        DrawSlot.Component = Component;
        OwnedComponents.Add(Component);
    }
    Source.SetVisibility(false, false);
    Draw(Entry, 0, 0, false, false, 1.f);
}

bool UFrontRoomsOfficeKitLodSubsystem::Draw(FEntry& Entry, int32 DrawIndex, int32 Level, bool bFade,
    bool bIncoming, float Progress)
{
    auto& Slot = Entry.Draws[DrawIndex];
    auto* Component = Slot.Component.Get();
    if (!Component) return false;
    if (!Entry.Levels.IsValidIndex(Level))
    {
        Component->SetVisibility(false, false);
        return true;
    }
    if (Slot.Level != Level)
    {
        auto* Mesh = Cast<UStaticMesh>(Entry.Levels[Level].TryLoad());
        if (!Mesh) return false;
        Component->EmptyOverrideMaterials();
        Slot.Masks.Reset();
        Slot.bMasked = false;
        Slot.Level = Level;
        Component->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh));
    }
    if (bFade && !Slot.bMasked)
    {
        TArray<UMaterialInstanceDynamic*, TInlineAllocator<4>> Materials;
        for (int32 Index = 0; Index < Component->GetNumMaterials(); ++Index)
        {
            auto* Source = Component->GetMaterial(Index);
            auto* Mask = Source ? Cast<UMaterialInterface>(FadeMaterialPath(*Source).TryLoad()) : nullptr;
            if (!Mask) return false;
            auto* Mid = UMaterialInstanceDynamic::Create(FrontRoomsSurfaceBinding::PrepareForDraw(Mask), Component);
            if (!Mid) return false;
            Materials.Add(Mid);
        }
        for (int32 Index = 0; Index < Materials.Num(); ++Index)
        {
            Component->SetMaterial(Index, Materials[Index]);
            Slot.Masks.Add(Materials[Index]);
        }
        Slot.bMasked = true;
    }
    if (!bFade && Slot.bMasked)
    {
        Component->EmptyOverrideMaterials();
        Slot.Masks.Reset();
        Slot.bMasked = false;
    }
    for (const auto& EntryMask : Slot.Masks)
    {
        if (auto* Mask = EntryMask.Get())
        {
            Mask->SetScalarParameterValue(FadeProgress, Progress);
            Mask->SetScalarParameterValue(FadeIncoming, bIncoming ? 1.f : 0.f);
        }
    }
    Component->SetVisibility(true, false);
    return true;
}

void UFrontRoomsOfficeKitLodSubsystem::UpdateForView(FVector Eye, float VerticalTanHalfFov, float LodBias, float Seconds)
{
    for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
    {
        FEntry& Entry = Entries[Index];
        const auto* Source = Entry.Source.Get();
        if (!Source || !Source->IsRegistered())
        {
            Entries.RemoveAtSwap(Index, 1, EAllowShrinking::No);
            continue;
        }
        const FTransform Pose = Source->GetComponentTransform();
        const float Distance = static_cast<float>(FVector::Distance(Eye, Pose.TransformPosition(Entry.CentreCm)) * .01);
        const float Scale = static_cast<float>(Pose.GetScale3D().GetAbsMax());
        const int32 Level = static_cast<int32>(Core::Select(
            {Entry.Heights.GetData(), static_cast<size_t>(Entry.Heights.Num())}, Entry.SizeMetres,
            Distance, VerticalTanHalfFov, LodBias, Scale));
        auto& Fade = Entry.Transition;
        if (!Entry.bHasView)
        {
            Fade.from = Fade.to = Level;
            Entry.bHasView = true;
        }
        Fade.Target(Level);
        Fade.Advance(Seconds);
        const bool bIncomingBelow = Fade.incomingBelowThreshold;
        const float Threshold = bIncomingBelow ? Fade.progress : 1.f - Fade.progress;
        if (Fade.progress < 1.f &&
            Draw(Entry, 0, Fade.from, true, !bIncomingBelow, Threshold) &&
            Draw(Entry, 1, Fade.to, true, bIncomingBelow, Threshold)) continue;

        if (Draw(Entry, 0, Fade.to, false, false, 1.f)) Fade.progress = 1.f;
        Draw(Entry, 1, INDEX_NONE, false, false, 1.f);
    }
}

void UFrontRoomsOfficeKitLodSubsystem::ForgetView()
{
    for (FEntry& Entry : Entries)
    {
        Entry.Transition = {};
        Entry.bHasView = false;
    }
}

void UFrontRoomsOfficeKitLodSubsystem::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (Entries.IsEmpty()) return;
    const auto* Player = GetWorld()->GetFirstPlayerController();
    const auto* Camera = Player && Player->IsLocalController() ? Player->PlayerCameraManager.Get() : nullptr;
    // Before its first update a camera stands at the world's origin. Levels chosen from there would all fade in the next frame.
    if (!Camera || Camera->GetCameraCacheTime() <= 0.f) return;
    const auto& View = Camera->GetCameraCacheView();
    if (View.ProjectionMode != ECameraProjectionMode::Perspective || View.AspectRatio <= 0.f) return;
    const float VerticalTan = FMath::Tan(FMath::DegreesToRadians(View.FOV) * .5f) / View.AspectRatio;
    UpdateForView(Camera->GetCameraLocation(), VerticalTan, DesktopLodBias(), DeltaSeconds);
}
