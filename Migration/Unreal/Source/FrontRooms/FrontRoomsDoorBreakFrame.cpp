#include "FrontRoomsDoorBreakFrame.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Misc/Paths.h"

namespace
{
    UStaticMesh* LoadPart(const TCHAR* Kit, const TCHAR* Part)
    {
        const FString Name = FString::Printf(TEXT("%s_%s"), Kit, Part);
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

bool FFrontRoomsDoorBreakFrame::Apply(UStaticMeshComponent& IntactFrame, int32 Stage, float BurstSign)
{
    const UStaticMesh* SourceMesh = IntactFrame.GetStaticMesh();
    if (!SourceMesh || !IntactFrame.GetOwner() || !IntactFrame.GetAttachParent() || !IntactFrame.IsRegistered())
        return false;

    const FString IntactKit = FPaths::GetCleanFilename(FPaths::GetPath(SourceMesh->GetOutermost()->GetName()));
    const bool bWood = IntactKit == TEXT("Kit_DoorFrame_Wood_DA");
    const bool bTall = IntactKit == TEXT("Kit_DoorFrame_SteelTall_DA");
    const bool bSteel = bTall || IntactKit == TEXT("Kit_DoorFrame_Steel_DA") ||
        IntactKit == TEXT("Kit_DoorFrame_Steel_Alu_DA");
    if ((!bWood || Stage < 4) && (!bSteel || Stage < 3)) return false;

    // The production frame sidecars select WOOD/SPLIT at FINAL and STEEL/D2 or TORN.
    const TCHAR* Family = bTall ? TEXT("Kit_DoorFrameBreak_SteelTall_DA") : bWood ?
        TEXT("Kit_DoorFrameBreak_Wood_DA") : TEXT("Kit_DoorFrameBreak_Steel_DA");
    const TCHAR* InsertName = bWood ? TEXT("ins_SPLIT_L0") : Stage >= 4 ? TEXT("ins_TORN_L0") : TEXT("ins_D2_L0");
    auto* BodyMesh = LoadPart(Family, TEXT("body_L0"));
    auto* InsertMesh = LoadPart(Family, InsertName);
    auto* TeethMesh = bWood ? LoadPart(Family, TEXT("ins_SPLIT_teeth_L0")) : nullptr;
    if (!BodyMesh || !InsertMesh || (bWood && !TeethMesh)) return false;

    if (Intact.Get() != &IntactFrame)
    {
        Reset();
        Intact = &IntactFrame;
        bIntactWasVisible = IntactFrame.IsVisible();
    }
    if (!Body.IsValid()) Body = MountPart(IntactFrame, TEXT("BreakFrameBody"));
    if (!Insert.IsValid()) Insert = MountPart(IntactFrame, TEXT("BreakFrameInsert"));
    const float Sign = BurstSign < 0.f ? -1.f : 1.f;
    ShowPart(*Body, *BodyMesh, IntactFrame, 1.f);
    ShowPart(*Insert, *InsertMesh, IntactFrame, Sign);
    if (TeethMesh)
    {
        if (!Teeth.IsValid()) Teeth = MountPart(IntactFrame, TEXT("BreakFrameTeeth"));
        ShowPart(*Teeth, *TeethMesh, IntactFrame, Sign);
    }

    IntactFrame.SetVisibility(false);
    Body->SetVisibility(bIntactWasVisible);
    Insert->SetVisibility(bIntactWasVisible);
    if (Teeth.IsValid()) Teeth->SetVisibility(bIntactWasVisible && TeethMesh != nullptr);
    return true;
}

void FFrontRoomsDoorBreakFrame::Reset()
{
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
}
