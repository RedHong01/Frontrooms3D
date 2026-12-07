#include "FrontRoomsDoorBreakFrame.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    UStaticMeshComponent* SpawnFrame(UWorld& World, const TCHAR* Path, FVector Location)
    {
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
        auto* Actor = World.SpawnActor<AActor>();
        if (!Mesh || !Actor) return nullptr;
        auto* Root = NewObject<USceneComponent>(Actor);
        Actor->SetRootComponent(Root);
        Root->RegisterComponent();
        auto* Frame = NewObject<UStaticMeshComponent>(Actor);
        Actor->AddInstanceComponent(Frame);
        Frame->SetupAttachment(Root);
        Frame->SetRelativeLocation(Location);
        Frame->SetStaticMesh(Mesh);
        Frame->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Frame->SetCastShadow(false);
        Frame->RegisterComponent();
        return Frame;
    }

    UStaticMeshComponent* PartWith(AActor& Owner, const TCHAR* End)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Owner);
        const auto* Found = Parts.FindByPredicate([&](const UStaticMeshComponent* Part)
        {
            return Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().EndsWith(End);
        });
        return Found ? *Found : nullptr;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorBreakFrameTest, "FrontRooms.Doors.BreakFrame",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorBreakFrameTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Authored door-frame fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    auto* Steel = SpawnFrame(*World,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorFrame_Steel_DA/Kit_DoorFrame_Steel_DA_Kit_DoorFrame_Steel_DA_LOD0.Kit_DoorFrame_Steel_DA_Kit_DoorFrame_Steel_DA_LOD0"),
        FVector(210., -40., 0.));
    auto* Wood = SpawnFrame(*World,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorFrame_Wood_DA/Kit_DoorFrame_Wood_DA_Kit_DoorFrame_Wood_DA_LOD0.Kit_DoorFrame_Wood_DA_Kit_DoorFrame_Wood_DA_LOD0"),
        FVector(0., 450., 0.));
    if (!TestNotNull(TEXT("The existing Office steel frame"), Steel) ||
        !TestNotNull(TEXT("The existing Lobby wood frame"), Wood)) return false;

    auto* Walnut = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Door_Frame.M_Door_Frame"));
    if (!TestNotNull(TEXT("The authored Lobby frame finish"), Walnut)) return false;
    const FName WalnutSlot(TEXT("Prop_WoodWalnut"));
    const int32 OriginalWalnutSlot = Wood->GetMaterialIndex(WalnutSlot);
    if (!TestTrue(TEXT("The source frame exposes the walnut slot"), OriginalWalnutSlot != INDEX_NONE)) return false;
    Wood->SetMaterial(OriginalWalnutSlot, Walnut);

    FFrontRoomsDoorBreakFrame SteelBreak, WoodBreak;
    TestFalse(TEXT("Office steel frame stays intact through D1"), SteelBreak.Apply(*Steel, 2, -1.f));
    TestTrue(TEXT("Intact Office frame is visible before D2"), Steel->IsVisible());
    if (!TestTrue(TEXT("Office steel frame switches to its authored D2 insert"), SteelBreak.Apply(*Steel, 3, -1.f))) return false;
    auto* SteelBody = PartWith(*Steel->GetOwner(), TEXT("_body_L0"));
    auto* SteelInsert = PartWith(*Steel->GetOwner(), TEXT("_ins_D2_L0"));
    if (!TestNotNull(TEXT("Imported Office break-frame body"), SteelBody) ||
        !TestNotNull(TEXT("Imported Office D2 insert"), SteelInsert)) return false;
    TestFalse(TEXT("The intact frame renderer is hidden after a successful swap"), Steel->IsVisible());
    TestTrue(TEXT("Only the insert follows the side of the break"), SteelBody->GetRelativeScale3D().Y > 0. &&
        SteelInsert->GetRelativeScale3D().Y < 0.);
    TestTrue(TEXT("Break art keeps the source frame pose and shadow state"),
        SteelBody->GetRelativeLocation().Equals(Steel->GetRelativeLocation()) && !SteelBody->CastShadow);
    TestTrue(TEXT("Frame swaps only visuals"),
        SteelBody->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
        SteelInsert->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
        Steel->GetCollisionEnabled() == ECollisionEnabled::QueryOnly);
    TestTrue(TEXT("The next hit advances steel to the authored TORN insert"), SteelBreak.Apply(*Steel, 4, -1.f));
    TestTrue(TEXT("TORN reuses the D2 body and insert components"),
        PartWith(*Steel->GetOwner(), TEXT("_body_L0")) == SteelBody && PartWith(*Steel->GetOwner(), TEXT("_ins_TORN_L0")) == SteelInsert);

    TestFalse(TEXT("Lobby wood does not swap at D2"), WoodBreak.Apply(*Wood, 3, 1.f));
    if (!TestTrue(TEXT("Lobby wood swaps to SPLIT at FINAL"), WoodBreak.Apply(*Wood, 4, -1.f))) return false;
    const auto* WoodBody = PartWith(*Wood->GetOwner(), TEXT("_body_L0"));
    const auto* WoodInsert = PartWith(*Wood->GetOwner(), TEXT("_ins_SPLIT_L0"));
    const auto* WoodTeeth = PartWith(*Wood->GetOwner(), TEXT("_ins_SPLIT_teeth_L0"));
    if (!TestNotNull(TEXT("Imported Lobby break-frame body"), WoodBody) ||
        !TestNotNull(TEXT("Imported SPLIT insert"), WoodInsert) ||
        !TestNotNull(TEXT("Imported SPLIT teeth"), WoodTeeth)) return false;
    TestTrue(TEXT("Both the split and teeth mirror, without mirroring the frame body"),
        WoodBody->GetRelativeScale3D().Y > 0. && WoodInsert->GetRelativeScale3D().Y < 0. &&
        WoodTeeth->GetRelativeScale3D().Y < 0.);
    const int32 BreakWalnutSlot = WoodBody->GetMaterialIndex(WalnutSlot);
    TestTrue(TEXT("The replacement keeps the authored walnut finish by slot name"),
        BreakWalnutSlot != INDEX_NONE && WoodBody->GetMaterial(BreakWalnutSlot) == Walnut);

    constexpr float TanHalf76 = .78128563f;
    const auto Aim = [](UStaticMeshComponent& Original, float CenterHeightCm, float DistanceCm)
    {
        return Original.GetComponentTransform().TransformPosition(FVector(50., 0., CenterHeightCm)) +
            FVector(0., DistanceCm, 0.);
    };
    SteelBreak.UpdateLod(Aim(*Steel, 107.4399948f, 399.f), TanHalf76, 1.f);
    TestTrue(TEXT("Steel keeps the desktop near body up to the 4 m boundary"),
        PartWith(*Steel->GetOwner(), TEXT("_body_L0")) == SteelBody);
    SteelBreak.UpdateLod(Aim(*Steel, 107.4399948f, 401.f), TanHalf76, 1.f);
    TestTrue(TEXT("Steel changes its body and TORN insert to L1 after 4 m"),
        PartWith(*Steel->GetOwner(), TEXT("_body_L1")) == SteelBody &&
        PartWith(*Steel->GetOwner(), TEXT("_ins_TORN_L1")) == SteelInsert);
    SteelBreak.UpdateLod(Aim(*Steel, 107.4399948f, 1199.f), TanHalf76, 1.f);
    TestTrue(TEXT("Steel keeps the middle tier before 12 m"),
        PartWith(*Steel->GetOwner(), TEXT("_body_L1")) == SteelBody);
    SteelBreak.UpdateLod(Aim(*Steel, 107.4399948f, 1201.f), TanHalf76, 1.f);
    TestTrue(TEXT("Steel hard switches its entire stage at 12 m"),
        PartWith(*Steel->GetOwner(), TEXT("_body_L2")) == SteelBody &&
        PartWith(*Steel->GetOwner(), TEXT("_ins_TORN_L2")) == SteelInsert);
    SteelBreak.UpdateLod(Aim(*Steel, 107.4399948f, 80000.f), TanHalf76, 1.f);
    TestTrue(TEXT("The stable L2 steel frame never culls"), SteelBody->IsVisible() && SteelInsert->IsVisible());
    SteelBreak.UpdateLod(Aim(*Steel, 107.4399948f, 500.f), TanHalf76, 2.f);
    TestTrue(TEXT("The real screen size applies the active quality bias"),
        PartWith(*Steel->GetOwner(), TEXT("_body_L0")) == SteelBody);

    WoodBreak.UpdateLod(Aim(*Wood, 108.f, 800.f), TanHalf76, 1.f);
    TestTrue(TEXT("Wood SPLIT teeth have their independent L1 geometry"),
        PartWith(*Wood->GetOwner(), TEXT("_ins_SPLIT_teeth_L1")) == WoodTeeth && WoodTeeth->IsVisible());
    WoodBreak.UpdateLod(Aim(*Wood, 108.f, 1800.f), TanHalf76, 1.f);
    const int32 FarWalnutSlot = WoodBody->GetMaterialIndex(WalnutSlot);
    TestTrue(TEXT("The far Wood frame keeps the walnut override and hides absent L2 teeth"),
        PartWith(*Wood->GetOwner(), TEXT("_body_L2")) == WoodBody &&
        PartWith(*Wood->GetOwner(), TEXT("_ins_SPLIT_L2")) == WoodInsert &&
        !WoodTeeth->IsVisible() && FarWalnutSlot != INDEX_NONE && WoodBody->GetMaterial(FarWalnutSlot) == Walnut);
    WoodBreak.UpdateLod(Aim(*Wood, 108.f, 300.f), TanHalf76, 1.f);
    TestTrue(TEXT("Returning near restores the original mirrored L0 teeth on the same component"),
        PartWith(*Wood->GetOwner(), TEXT("_ins_SPLIT_teeth_L0")) == WoodTeeth && WoodTeeth->IsVisible() &&
        WoodTeeth->GetRelativeScale3D().Y < 0. &&
        WoodTeeth->GetCollisionEnabled() == ECollisionEnabled::NoCollision);

    auto* Tall = SpawnFrame(*World,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorFrame_SteelTall_DA/Kit_DoorFrame_SteelTall_DA_Kit_DoorFrame_SteelTall_DA_LOD0.Kit_DoorFrame_SteelTall_DA_Kit_DoorFrame_SteelTall_DA_LOD0"),
        FVector(500., -30., 38.));
    FFrontRoomsDoorBreakFrame TallBreak;
    if (!TestNotNull(TEXT("The authored reception tall frame"), Tall) ||
        !TestTrue(TEXT("Reception loads its own tall D2 frame"), TallBreak.Apply(*Tall, 3, 1.f))) return false;
    TallBreak.UpdateLod(Aim(*Tall, 124.4400024f, 1210.f), TanHalf76, 1.f);
    const auto* TallBody = PartWith(*Tall->GetOwner(), TEXT("SteelTall_DA_body_L2"));
    TestNotNull(TEXT("Reception uses the original tall far geometry and its own group reference"), TallBody);

    auto* Alu = SpawnFrame(*World,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorFrame_Steel_Alu_DA/Kit_DoorFrame_Steel_Alu_DA_Kit_DoorFrame_Steel_DA_LOD0.Kit_DoorFrame_Steel_Alu_DA_Kit_DoorFrame_Steel_DA_LOD0"),
        FVector(300., -500., 0.));
    FFrontRoomsDoorBreakFrame AluBreak;
    if (!TestNotNull(TEXT("The imported aluminium-slot steel variant"), Alu)) return false;
    Alu->SetVisibility(false);
    TestTrue(TEXT("Aluminium frame shares the steel damage geometry"), AluBreak.Apply(*Alu, 3, -1.f));
    AluBreak.UpdateLod(Aim(*Alu, 107.4399948f, 1000.f), TanHalf76, 1.f);
    const auto* AluBody = PartWith(*Alu->GetOwner(), TEXT("Steel_DA_body_L1"));
    TestTrue(TEXT("An originally hidden frame stays hidden through visual LOD"), AluBody && !AluBody->IsVisible());
    AluBreak.Reset();
    TestFalse(TEXT("Reset also preserves a previously hidden intact frame"), Alu->IsVisible());

    WoodBreak.Reset();
    TestTrue(TEXT("Reset restores the original frame and releases replacement parts"),
        Wood->IsVisible() && !WoodBody->IsRegistered() && !WoodInsert->IsRegistered() && !WoodTeeth->IsRegistered());
    return true;
}

#endif
