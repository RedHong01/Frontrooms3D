#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsRunServiceProps.h"
#include "FrontRoomsOfficeKitLod.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsRunServiceProps.hpp"

namespace
{
    UStaticMeshComponent* FindVisual(TConstArrayView<TWeakObjectPtr<USceneComponent>> Parts,FName Kit)
    {
        for (const auto& Part : Parts)
            if (auto* Draw = Cast<UStaticMeshComponent>(Part.Get()); Draw && Draw->ComponentHasTag(Kit))
                return Draw;
        return nullptr;
    }

    int32 ActiveLod(USceneComponent& Model)
    {
        for (const auto& Child : Model.GetAttachChildren())
            if (auto* Draw = Cast<UStaticMeshComponent>(Child.Get()); Draw && Draw->IsVisible() && Draw->GetStaticMesh())
                return FCString::Atoi(*Draw->GetStaticMesh()->GetName().Right(1));
        return INDEX_NONE;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunServiceNativeMount, "FrontRooms.Run.Services.NativeMount",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunServiceNativeMount::RunTest(const FString&)
{
    namespace Run = frontrooms::migration::run_rooms;
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Isolated ordinary Run service world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Ordinary Run service owner"),Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    Run::PlainCorridor Corridor;
    Corridor.axis = {-1,0};
    for (int32 I = 0; I < 9; ++I) Corridor.cells.push_back({-7-I,-8});
    const Run::PlainRoomFrame Frame(Corridor);
    const auto Dressing = Run::DressPlainRoom(Frame.cells,Frame.origin.x);
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    if (!TestTrue(TEXT("Mounts the eight original native ordinary Run props"),
        FrontRoomsRunServiceProps::Mount(*Owner,*Root,Frame,Dressing,Parts,{-1,true,false}))) return false;
    const auto At = [&](Run::AlarmPoint Point)
    {
        const auto Map = Frame.ToMap(Point);
        return FVector(Map.z,Map.x,Map.y)*100.;
    };

    auto* Clock = FindVisual(Parts,TEXT("Kit_TimeClockStation_OneIn"));
    auto* Rack = FindVisual(Parts,TEXT("Kit_MopRack_OneOut"));
    auto* Notice = FindVisual(Parts,TEXT("Kit_SafetyPlate_10x7"));
    auto* Bell = FindVisual(Parts,TEXT("Kit_FireBell"));
    auto* Pull = FindVisual(Parts,TEXT("Kit_PullStation"));
    auto* Cart = FindVisual(Parts,TEXT("Kit_JanitorCart"));
    if (!TestNotNull(TEXT("Authored clock visual"),Clock) || !TestNotNull(TEXT("Authored mop visual"),Rack) ||
        !TestNotNull(TEXT("Authored host notice visual"),Notice) || !TestNotNull(TEXT("Authored bell visual"),Bell) ||
        !TestNotNull(TEXT("Authored pull-station visual"),Pull) || !TestNotNull(TEXT("Authored cart visual"),Cart)) return false;
    TestTrue(TEXT("The original eight models are kept in their rotated map poses"),
        Clock->GetComponentLocation().Equals(At({-1.417f,0.f,2.1f}),.001) &&
        Rack->GetComponentLocation().Equals(At({1.417f,0.f,24.377f}),.001) &&
        Notice->GetComponentLocation().Equals(At({-.9f,1.5f,-.08f}),.001) &&
        Bell->GetComponentLocation().Equals(At({1.42f,2.3f,1.f}),.001) &&
        Pull->GetComponentLocation().Equals(At({1.42f,1.11f,1.f}),.001) &&
        Cart->GetComponentLocation().Equals(At({-.63f,0.f,12.f}),.001) &&
        FindVisual(Parts,TEXT("Kit_ChairDolly8")) && FindVisual(Parts,TEXT("Kit_HandTruck_Cartons")));
    TestTrue(TEXT("Clock, mop and carts cast shadows, wall notice and alarm art are render-only"),
        Clock->CastShadow && Rack->CastShadow && Cart->CastShadow &&
        !Notice->CastShadow && !Bell->CastShadow && !Pull->CastShadow &&
        !FindVisual(Parts,TEXT("Kit_HoseCabinet")));
    TestTrue(TEXT("Exterior notice material retains its native source label"),
        Notice->GetMaterials().ContainsByPredicate([](const UMaterialInterface* Material)
        {
            return Material && Material->GetFName()==TEXT("M_Run_PlateNotice");
        }));

    const UBoxComponent* CartCollision = nullptr;
    const UBoxComponent* ClockCollision = nullptr;
    int32 BoxCount = 0;
    for (auto& Part : Parts)
    {
        const auto* Box = Cast<UBoxComponent>(Part.Get());
        if (!Box) continue;
        ++BoxCount;
        if (Box->GetAttachParent() == Cart) CartCollision = Box;
        if (Box->GetAttachParent() == Clock) ClockCollision = Box;
    }
    TestEqual(TEXT("Exactly five original props have distinct blocking boxes"),BoxCount,5);
    if (!TestNotNull(TEXT("Actual separate collision for the office cart"),CartCollision)) return false;
    TestTrue(TEXT("Janitor cart source box follows its oriented frame"),
        CartCollision->GetUnscaledBoxExtent().Equals(FVector(28.,58.,48.5),.001) &&
        CartCollision->GetComponentLocation().Equals(At({-.63f,.485f,12.f}),.001) &&
        CartCollision->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);

    auto* Lod = World->GetSubsystem<UFrontRoomsOfficeKitLodSubsystem>();
    if (!TestNotNull(TEXT("Original distance and animation subsystem"),Lod)) return false;
    constexpr float lens = frontrooms::migration::office_lod::ReferenceTanHalfFov;
    const FVector Centre = Clock->GetComponentTransform().TransformPosition(FVector(10.6,0.,134.50248));
    Lod->UpdateForView(Centre+FVector(0.,0.,400.),lens,1.f,0.f);
    TestEqual(TEXT("Authored nearby clock uses source LOD0"),ActiveLod(*Clock),0);
    Lod->UpdateForView(Centre+FVector(0.,0.,900.),lens,1.f,.5f);
    TestEqual(TEXT("Authored middle distance uses source LOD1"),ActiveLod(*Clock),1);
    Lod->UpdateForView(Centre+FVector(0.,0.,3000.),lens,1.f,.5f);
    TestEqual(TEXT("Authored long distance uses source LOD2"),ActiveLod(*Clock),2);
    Lod->UpdateForView(Centre+FVector(0.,0.,6500.),lens,1.f,.5f);
    TestEqual(TEXT("Clock render culls past 60 m"),ActiveLod(*Clock),INDEX_NONE);
    TestTrue(TEXT("Visual cull leaves the original independent blocking box active"),
        ClockCollision && ClockCollision->GetCollisionEnabled()==ECollisionEnabled::QueryAndPhysics);
    return true;
}
#endif
