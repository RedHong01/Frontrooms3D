#include "FrontRoomsStreamedDoor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FrontRoomsRunGoalMaterial.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    const FName WiredSlot(TEXT("Glass_Wired"));
    const FName DarkAmount(TEXT("LiteDark"));

    UStaticMesh* LoadPart(const TCHAR* Kit)
    {
        const FString Name = FString::Printf(TEXT("%s_%s_LOD0"), Kit, Kit);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Kit, *Name, *Name);
        return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *Path));
    }

    UMaterialInterface* Surface(const TCHAR* Profile)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Profile, Profile);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn));
    }

    FVector Socket(const UStaticMesh& Mesh, FName Name, FVector Fallback)
    {
        const auto* Anchor = Mesh.FindSocket(Name);
        return Anchor ? Anchor->RelativeLocation : Fallback;
    }

    void SetSlot(UStaticMeshComponent& Part, FName Name, UMaterialInterface* Material)
    {
        if (!Part.GetStaticMesh() || !Material) return;
        const FString MaterialName = TEXT("M_") + Name.ToString();
        const auto& Slots = Part.GetStaticMesh()->GetStaticMaterials();
        for (int32 I = 0; I < Slots.Num(); ++I)
        {
            const auto& Slot = Slots[I];
            if (Slot.ImportedMaterialSlotName == Name || Slot.MaterialSlotName == Name ||
                (Slot.MaterialInterface && Slot.MaterialInterface->GetName() == MaterialName))
                Part.SetMaterial(I,Material);
        }
    }
}

bool AFrontRoomsStreamedDoor::InitializeRunGoalDetails()
{
    auto* Latch = LoadPart(TEXT("Kit_Lock_Latchbolt_Bored_DA"));
    auto* Strike = LoadPart(TEXT("Kit_Lock_StrikeBored_DA"));
    const UStaticMesh* Leaf = LeafMesh->GetStaticMesh();
    const UStaticMesh* Frame = FrameMesh->GetStaticMesh();
    if (!Latch || !Strike || !Leaf || !Frame) return false;

    auto* Stainless = Surface(TEXT("Prop_StainlessSatin"));
    SetSlot(*LeafMesh, TEXT("Prop_Chrome"), SatinChromeFinish);
    SetSlot(*LeafMesh, TEXT("Prop_Aluminium"), Stainless);
    LeafMesh->ComponentTags.AddUnique(TEXT("FrontRooms.RunGoal.Leaf"));

    const auto Extra = [&](USceneComponent& Parent, FName Name)
    {
        auto* Component = NewObject<UStaticMeshComponent>(this, Name, RF_Transient);
        AddInstanceComponent(Component);
        Component->SetupAttachment(&Parent);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCanEverAffectNavigation(false);
        return Component;
    };

    auto* BoredLatch = Extra(*LeafMesh, TEXT("RunGoalBoredLatch"));
    BoredLatch->SetStaticMesh(Latch);
    BoredLatch->SetRelativeLocation(Socket(*Leaf, TEXT("latchbolt"), FVector(99.5,0.,100.)));
    SetSlot(*BoredLatch, TEXT("Prop_Chrome"), SatinChromeFinish);
    BoredLatch->RegisterComponent();

    auto* BoredStrike = Extra(*FrameMesh, TEXT("RunGoalBoredStrike"));
    BoredStrike->SetStaticMesh(Strike);
    BoredStrike->SetRelativeLocationAndRotation(Socket(*Frame, TEXT("strike_bored"), FVector(99.8,0.,100.)),
        FRotator(0.,180.,0.));
    SetSlot(*BoredStrike, TEXT("Prop_Chrome"), SatinChromeFinish);
    BoredStrike->RegisterComponent();

    RunWardArmor = Extra(*VisualLeafMotion, TEXT("RunGoalBrokenWindowArmor"));
    RunWardArmor->SetVisibility(false);
    RunWardArmor->RegisterComponent();

    auto* Glass = Surface(FrontRoomsRunGoalMaterial::Profile);
    if (Glass) RunGoalGlassMaterial = UMaterialInstanceDynamic::Create(Glass, this);
    ApplyRunGoalGlass();
    return true;
}

void AFrontRoomsStreamedDoor::SetRunGoalLiteReady(bool bReady)
{
    if (!IsRunGoal() || (bRunGoalReadinessSet && bRunGoalReady == bReady)) return;
    bRunGoalReady = bReady;
    if (!bRunGoalReadinessSet || (!LeafMesh->WasRecentlyRendered() &&
        !BrokenBody->WasRecentlyRendered() && !WasBreakLeafRecentlyRendered()))
    {
        RunGoalLive = bReady ? 1.f : 0.f;
        ApplyRunGoalGlass();
    }
    else SetActorTickEnabled(true);
    bRunGoalReadinessSet = true;
}

void AFrontRoomsStreamedDoor::AdvanceRunGoalGlass(float DeltaSeconds)
{
    const float Target = bRunGoalReady ? 1.f : 0.f;
    if (RunGoalLive == Target) return;
    RunGoalLive = FMath::FInterpConstantTo(RunGoalLive, Target, DeltaSeconds, 1.f/.40f);
    if (FMath::IsNearlyEqual(RunGoalLive, Target, 1e-4f)) RunGoalLive = Target;
    ApplyRunGoalGlass();
    if (RunGoalLive != Target) SetActorTickEnabled(true);
}

void AFrontRoomsStreamedDoor::ApplyRunGoalGlass()
{
    UMaterialInterface* Current = RunGoalGlassMaterial;
    if (RunGoalGlassMaterial)
        RunGoalGlassMaterial->SetScalarParameterValue(DarkAmount, .5f+.5f*FMath::Cos(UE_PI*RunGoalLive));
    else Current = Surface(RunGoalLive >= .5f ? TEXT("Glass_Wired") : TEXT("Glass_WiredDark"));

    SetSlot(*LeafMesh, WiredSlot, Current);
    SetSlot(*BrokenBody, WiredSlot, Current);
}
