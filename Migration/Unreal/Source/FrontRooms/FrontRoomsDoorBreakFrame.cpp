#include "FrontRoomsDoorBreakFrame.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Misc/Paths.h"
#include "Scalability.h"
#include "SceneView.h"

#include "../../../UnrealCore/FrontRoomsOfficeLodPlan.hpp"

namespace
{
    namespace Picker = frontrooms::migration::office_lod;

    struct FProfile
    {
        const TCHAR* Intact;
        const TCHAR* Broken;
        float CenterY;
        float CenterZ;
        float Size;
        std::array<float, 3> Heights;
        bool bWood = false;
    };

    // Actual Unity 6000.6.3f1 LODGroups imported from the 58356626 models.
    // These values are local Unity metres from the full intact group, not single Unreal mesh bounds.
    constexpr FProfile Profiles[] = {
        {TEXT("Kit_DoorFrame_Wood_DA"), TEXT("Kit_DoorFrameBreak_Wood_DA"), 1.0800000429153442f, .5f,
            2.1600000858306885f, {.3455842435359955f, .11519474536180496f, 0.f}, true},
        {TEXT("Kit_DoorFrame_Steel_DA"), TEXT("Kit_DoorFrameBreak_Steel_DA"), 1.0743999481201172f, .5f,
            2.1487998962402344f, {.34379228949546814f, .11459743231534958f, 0.f}},
        {TEXT("Kit_DoorFrame_Steel_Alu_DA"), TEXT("Kit_DoorFrameBreak_Steel_DA"), 1.0743999481201172f, .5f,
            2.1487998962402344f, {.34379228949546814f, .11459743231534958f, 0.f}},
        {TEXT("Kit_DoorFrame_SteelTall_DA"), TEXT("Kit_DoorFrameBreak_SteelTall_DA"), 1.2444000244140625f, .5f,
            2.488800048828125f, {.39818984270095825f, .13272994756698608f, 0.f}},
    };

    UStaticMesh* LoadPart(const TCHAR* Kit, const TCHAR* Part, int32 Tier)
    {
        const FString Name = FString::Printf(TEXT("%s_%s_L%d"), Kit, Part, Tier);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Kit, *Name, *Name);
        return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    FName AuthoredSlot(const FStaticMaterial& Slot)
    {
#if WITH_EDITORONLY_DATA
        if (!Slot.ImportedMaterialSlotName.IsNone()) return Slot.ImportedMaterialSlotName;
#endif
        return Slot.MaterialSlotName;
    }

    UStaticMeshComponent* MountPart(UStaticMeshComponent& Source, FName PartName)
    {
        auto* Owner = Source.GetOwner();
        auto* Part = NewObject<UStaticMeshComponent>(Owner,
            MakeUniqueObjectName(Owner, UStaticMeshComponent::StaticClass(), PartName), RF_Transient);
        Owner->AddInstanceComponent(Part);
        Part->SetupAttachment(Source.GetAttachParent(), Source.GetAttachSocketName());
        Part->SetMobility(Source.GetMobility());
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(Source.CastShadow);
        Part->SetVisibility(false);
        return Part;
    }

    void ShowPart(UStaticMeshComponent& Part, UStaticMesh& Mesh, const UStaticMeshComponent& Source, float Sign)
    {
        Part.SetStaticMesh(&Mesh);
        Part.EmptyOverrideMaterials();
        const auto& Slots = Mesh.GetStaticMaterials();
        const auto& SourceSlots = Source.GetStaticMesh()->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            const FName Name = AuthoredSlot(Slots[Index]);
            const int32 SourceIndex = SourceSlots.IndexOfByPredicate([&](const FStaticMaterial& Slot)
            {
                return AuthoredSlot(Slot) == Name;
            });
            if (SourceIndex != INDEX_NONE)
                if (auto* Material = Source.GetMaterial(SourceIndex)) Part.SetMaterial(Index, Material);
        }

        FTransform Pose = Source.GetRelativeTransform();
        Pose.SetScale3D(Pose.GetScale3D() * FVector(1., Sign, 1.));
        Part.SetRelativeTransform(Pose);
        if (!Part.IsRegistered()) Part.RegisterComponent();
    }
}

FFrontRoomsDoorBreakFrame::FFrontRoomsDoorBreakFrame() = default;

FFrontRoomsDoorBreakFrame::~FFrontRoomsDoorBreakFrame()
{
    UnbindView();
}

bool FFrontRoomsDoorBreakFrame::Apply(UStaticMeshComponent& IntactFrame, int32 Stage, float BurstSign)
{
    const UStaticMesh* SourceMesh = IntactFrame.GetStaticMesh();
    if (!SourceMesh || !IntactFrame.GetOwner() || !IntactFrame.GetAttachParent() || !IntactFrame.IsRegistered())
        return false;

    const FString IntactKit = FPaths::GetCleanFilename(FPaths::GetPath(SourceMesh->GetOutermost()->GetName()));
    const FProfile* Profile = nullptr;
    for (const auto& Candidate : Profiles)
        if (IntactKit == Candidate.Intact) { Profile = &Candidate; break; }
    if (!Profile || Stage < (Profile->bWood ? 4 : 3)) return false;

    const TCHAR* InsertName = Profile->bWood ? TEXT("ins_SPLIT") : Stage >= 4 ? TEXT("ins_TORN") : TEXT("ins_D2");
    FMeshes NewBody, NewInsert, NewTeeth;
    bool bAllAvailable = true;
    for (int32 Tier = 0; Tier < TierCount; ++Tier)
    {
        NewBody[Tier].Reset(LoadPart(Profile->Broken, TEXT("body"), Tier));
        NewInsert[Tier].Reset(LoadPart(Profile->Broken, InsertName, Tier));
        const bool bNeedsTeeth = Profile->bWood && Tier < TierCount - 1;
        if (bNeedsTeeth) NewTeeth[Tier].Reset(LoadPart(Profile->Broken, TEXT("ins_SPLIT_teeth"), Tier));
        const bool bAvailable = NewBody[Tier].IsValid() && NewInsert[Tier].IsValid() &&
            (!bNeedsTeeth || NewTeeth[Tier].IsValid());
        if (!bAvailable && Tier == 0) return false;
        bAllAvailable &= bAvailable;
    }

    if (Intact.Get() != &IntactFrame)
    {
        Reset();
        Intact = &IntactFrame;
        bIntactWasVisible = IntactFrame.IsVisible();
    }
    if (!Body.IsValid()) Body = MountPart(IntactFrame, TEXT("BreakFrameBody"));
    if (!Insert.IsValid()) Insert = MountPart(IntactFrame, TEXT("BreakFrameInsert"));
    if (Profile->bWood && !Teeth.IsValid()) Teeth = MountPart(IntactFrame, TEXT("BreakFrameTeeth"));

    BodyMeshes = MoveTemp(NewBody);
    InsertMeshes = MoveTemp(NewInsert);
    TeethMeshes = MoveTemp(NewTeeth);
    LocalReferenceCm = FVector(Profile->CenterZ, 0., Profile->CenterY) * 100.0;
    SizeMetres = Profile->Size;
    Heights = Profile->Heights;
    InsertSign = BurstSign < 0.f ? -1.f : 1.f;
    bHaveAllTiers = bAllAvailable;
    SelectTier(bHaveAllTiers ? FMath::Max(ActiveTier, 0) : 0, true);
    IntactFrame.SetVisibility(false);

    if (bHaveAllTiers)
    {
        if (auto* World = IntactFrame.GetWorld())
        {
            // The original normal door may be asleep once its animation ends.
            // The render LOD tracks the current view after the camera's world tick.
            if (!PostTick.IsValid() && World->IsGameWorld())
                PostTick = FWorldDelegates::OnWorldPostActorTick.AddWeakLambda(IntactFrame.GetOwner(),
                    [this](UWorld* TickWorld, ELevelTick, float)
                    {
                        if (const auto* Source = Intact.Get(); Source && Source->GetWorld() == TickWorld &&
                            Source->IsRegistered()) RefreshView(*TickWorld);
                    });
            RefreshView(*World);
        }
    }
    else UnbindView();
    return true;
}

void FFrontRoomsDoorBreakFrame::SelectTier(int32 Tier, bool bRebind)
{
    auto* Source = Intact.Get();
    if (!Source || Tier < 0 || Tier >= TierCount || (!bRebind && ActiveTier == Tier)) return;

    ShowPart(*Body, *BodyMeshes[Tier].Get(), *Source, 1.f);
    ShowPart(*Insert, *InsertMeshes[Tier].Get(), *Source, InsertSign);
    if (auto* TeethPart = Teeth.Get())
    {
        if (auto* TeethMesh = TeethMeshes[Tier].Get())
            ShowPart(*TeethPart, *TeethMesh, *Source, InsertSign);
        TeethPart->SetVisibility(bIntactWasVisible && TeethMeshes[Tier].IsValid());
    }
    Body->SetVisibility(bIntactWasVisible);
    Insert->SetVisibility(bIntactWasVisible);
    ActiveTier = Tier;
}

void FFrontRoomsDoorBreakFrame::UpdateLod(FVector EyeCm, float VerticalTan, float Bias)
{
    const auto* Source = Intact.Get();
    if (!Source || !bHaveAllTiers || !Source->IsRegistered() || EyeCm.ContainsNaN() ||
        !FMath::IsFinite(VerticalTan) || VerticalTan <= 0.f || !FMath::IsFinite(Bias) || Bias <= 0.f) return;

    const auto& Transform = Source->GetComponentTransform();
    const float Distance = static_cast<float>(FVector::Distance(Transform.TransformPosition(LocalReferenceCm), EyeCm) / 100.0);
    const float Scale = static_cast<float>(Transform.GetScale3D().GetAbsMax());
    const int32 Tier = static_cast<int32>(Picker::Select(Heights, SizeMetres, Distance, VerticalTan, Bias, Scale));
    constexpr int32 NearTier = PLATFORM_ANDROID || PLATFORM_IOS ? 1 : 0;
    SelectTier(FMath::Max(Tier, NearTier));
}

void FFrontRoomsDoorBreakFrame::RefreshView(UWorld& World)
{
    const auto* Controller = World.GetFirstPlayerController();
    const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
    auto* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
    FSceneViewProjectionData Projection;
    if (!Viewport || !Player->GetProjectionData(Viewport, Projection) || !Projection.IsPerspectiveProjection()) return;

    const auto VerticalInvTan = Projection.ProjectionMatrix.M[1][1];
    if (!FMath::IsFinite(VerticalInvTan) || VerticalInvTan <= 0.) return;
    constexpr float Bias[] = {.4f, .7f, 1.f, 2.f};
    const auto Quality = FMath::Clamp(Scalability::GetQualityLevels().ViewDistanceQuality, 0, 3);
    UpdateLod(Projection.ViewOrigin, static_cast<float>(1.0 / VerticalInvTan), Bias[Quality]);
}

void FFrontRoomsDoorBreakFrame::UnbindView()
{
    if (PostTick.IsValid())
    {
        FWorldDelegates::OnWorldPostActorTick.Remove(PostTick);
        PostTick.Reset();
    }
}

void FFrontRoomsDoorBreakFrame::Reset()
{
    UnbindView();
    for (auto* Part : {Body.Get(), Insert.Get(), Teeth.Get()})
    {
        if (!Part) continue;
        if (auto* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
        Part->DestroyComponent();
    }
    if (auto* Source = Intact.Get()) Source->SetVisibility(bIntactWasVisible);
    Intact.Reset();
    Body.Reset();
    Insert.Reset();
    Teeth.Reset();
    BodyMeshes = {};
    InsertMeshes = {};
    TeethMeshes = {};
    ActiveTier = INDEX_NONE;
    bHaveAllTiers = false;
}
