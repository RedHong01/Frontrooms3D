#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStructuresSP4.h"
#include "FrontRoomsStructuresWalker.h"
#include "Algo/Count.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP4Stairs.hpp"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP4StairsTest,"FrontRooms.Structures.SP4.Stairs",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP4StairsTest::RunTest(const FString& Parameters)
{
    namespace Source=frontrooms::structures::sp4;
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Isolated SP4 Chaos world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Host=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    if (!TestNotNull(TEXT("SP4 scene owner"),Host)) return false;
    auto* Root=NewObject<USceneComponent>(Host,NAME_None,RF_Transient);
    Host->AddInstanceComponent(Root);
    Host->SetRootComponent(Root);
    Root->RegisterComponent();
    const FVector Origin(900.,-400.,175.);
    Root->SetWorldLocation(Origin);
    const auto Point=[Origin](Source::V P){return Origin+FVector(P.z,P.x,P.y)*100.;};
    FrontRoomsStructuresSP4::FScene Scene;
    if (!TestTrue(TEXT("Native textured enclosure and authored light fixtures"),
        FrontRoomsStructuresSP4::Build(*Host,*Root,Scene)))
    {
        AddError(Scene.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);
    TestEqual(TEXT("Eight physical slope boxes"),Scene.RampColliders,8);
    TestEqual(TEXT("Original hall and connected band fixtures"),Scene.Troffers,36);
    TestEqual(TEXT("All stair landing spots"),Scene.LandingSpots,10);
    TestEqual(TEXT("All authored upright and sloped physical guard shapes"),Scene.GuardColliders,23);

    int32 ImportedL03LensCount=0, LandingLamps=0, HallLamps=0;
    TSet<FName> Finishes;
    const FVector Eye=Point(Source::StairStops[0].feet)+FVector(0,0,162.);
    Scene.Tick(0.f,Eye,true,true,false,false);
    for (const auto& Reference:Scene.Components)
    {
        if (const auto* Mesh=Cast<UDynamicMeshComponent>(Reference.Get()))
        {
            for (int32 MaterialIndex=0;MaterialIndex<Mesh->GetNumMaterials();++MaterialIndex)
                if (const auto* Material=Mesh->GetMaterial(MaterialIndex)) Finishes.Add(Material->GetFName());
            TestTrue(TEXT("The textured render geometry has no duplicate collision"),
                Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        }
        if (const auto* Part=Cast<UInstancedStaticMeshComponent>(Reference.Get());
            Part && Part->GetStaticMesh() && Part->GetStaticMesh()->GetName()==TEXT("Troffer_L03_Lens"))
            ImportedL03LensCount+=Part->GetInstanceCount();
        if (const auto* Lamp=Cast<USpotLightComponent>(Reference.Get()))
        {
            TestTrue(TEXT("Native candela emitters are live during source capture"),
                Lamp->IsVisible() && Lamp->IntensityUnits==ELightUnits::Candelas && Lamp->Intensity>0.f);
            if (FMath::IsNearlyEqual(Lamp->AttenuationRadius,2000.f))
            {
                ++HallLamps;
                TestTrue(TEXT("Original Office hall carries the 3× cool L03 source lamp"),
                    FMath::IsNearlyEqual(Lamp->Intensity,18.f*2.984f,.001f) &&
                    FMath::IsNearlyEqual(Lamp->OuterConeAngle,81.f,.001f) &&
                    FMath::IsNearlyEqual(Lamp->GetRelativeLocation().Z,1064.,.01));
            }
            if (FMath::IsNearlyEqual(Lamp->AttenuationRadius,500.f) ||
                FMath::IsNearlyEqual(Lamp->AttenuationRadius,700.f)) ++LandingLamps;
        }
    }
    TestTrue(TEXT("Source Office wall, carpet, ceiling, trim and glass are bound"),
        Finishes.Contains(TEXT("M_Office_Wall")) && Finishes.Contains(TEXT("M_Office_Carpet")) &&
        Finishes.Contains(TEXT("M_Office_Ceiling")) && Finishes.Contains(TEXT("M_Prop_StructTrim")) &&
        Finishes.Contains(TEXT("M_Glass_Window")));
    TestEqual(TEXT("Real L03 lens instances"),ImportedL03LensCount,36);
    TestEqual(TEXT("Twelve tall slot troffers"),HallLamps,12);
    TestEqual(TEXT("Five slot and five core spot emitters"),LandingLamps,10);

    const auto VisibleSpots=[&Scene]
    {
        return Algo::CountIf(Scene.Components,[](const auto& Entry)
        {
            const auto* Light=Cast<USpotLightComponent>(Entry.Get());
            return Light && Light->IsVisible();
        });
    };
    Scene.Tick(.11f,Eye+FVector(10'000,0,0),true,false,false,false);
    TestEqual(TEXT("View lamps stay on and five non-view core spots leave the distance budget"),VisibleSpots(),SIZE_T(41));
    Scene.Tick(.11f,Eye,false,false,false,false);
    TestEqual(TEXT("Scene lights stop when the district is inactive"),VisibleSpots(),SIZE_T(0));

    // Passage checks use the real source dimensions and the normal Character collision channel.
    for (float Floor : {0.f,3.9f,7.8f})
    {
        FHitResult Head;
        const FVector At=Point({18.6f,Floor,17.5f})+FVector(0,0,102.5);
        const auto Relay=FCollisionShape::MakeCapsule(30.f,102.5f);
        // Clear the flush floor without raising the capsule by more than the original 5 cm head margin.
        TestFalse(TEXT("A source 2.05 m Relay-sized capsule passes every core doorway"),
            World->SweepSingleByChannel(Head,At+FVector(0,0,2),At+FVector(100,0,2),FQuat::Identity,ECC_Visibility,Relay));
    }

    const FVector Standing(0,0,89.7);
    auto* Walker=World->SpawnActor<AFrontRoomsStructuresWalker>(AFrontRoomsStructuresWalker::StaticClass(),
        FTransform(Point(Source::StairStops[0].feet)+Standing),Spawn);
    if (!TestNotNull(TEXT("Same player used by native Structures maps"),Walker)) return false;
    auto* Move=Walker->GetCharacterMovement();
    Move->bRunPhysicsWithNoController=true;
    Move->MaxWalkSpeed=140.f;
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    World->BeginPlay();
    const auto Advance=[&](float Delta=1.f/60.f)
    {
        Move->TickComponent(Delta,LEVELTICK_All,&Move->PrimaryComponentTick);
    };
    const auto To=[&](const TCHAR* Name,Source::V StandingFloor)
    {
        const FVector Target=Point(StandingFloor);
        for (int32 Frame=0;Frame<800;++Frame)
        {
            const FVector Gap=Target-Walker->GetActorLocation();
            if (Gap.Size2D()<3.) break;
            Walker->AddMovementInput(Gap.GetSafeNormal2D(),1.f,true);
            Advance(FMath::Min(1.f/60.f,float(Gap.Size2D()/(2.*Move->MaxWalkSpeed))));
        }
        Move->StopMovementImmediately();
        for (int32 Frame=0;Frame<12;++Frame) Advance();
        const FVector Here=Walker->GetActorLocation();
        const double Hit=Move->CurrentFloor.HitResult.ImpactPoint.Z;
        return TestTrue(FString::Printf(TEXT("%s at %s supporting floor %.3f, source %.3f"),Name,*Here.ToString(),Hit,Target.Z),
            FVector::Dist2D(Here,Target)<4. && Move->IsMovingOnGround() &&
            Move->CurrentFloor.bWalkableFloor && FMath::IsNearlyEqual(Hit,Target.Z,.9));
    };
    // Continuous movement, with no teleport within either source staircase.
    if (!To(TEXT("F0 slot approach"),{2.30f,0.f,18.98f}) ||
        !To(TEXT("F1b first mid landing"),{7.20f,1.80f,18.98f}) ||
        !To(TEXT("F1b first plate seam"),{13.30f,3.90f,18.98f}) ||
        !To(TEXT("F1b east crossover"),{16.50f,3.90f,19.40f}) ||
        !To(TEXT("F1b F1 second approach"),{16.50f,3.90f,23.02f}) ||
        !To(TEXT("F1b second mid landing"),{10.80f,5.70f,23.02f}) ||
        !To(TEXT("F1b F2 last plate seam"),{5.30f,7.80f,23.02f}) ||
        !To(TEXT("F1b F2 west return"),{1.50f,7.80f,23.02f}) ||
        !To(TEXT("F1b returns to original F2 band"),{1.50f,7.80f,17.40f})) return false;

    Move->StopMovementImmediately();
    Walker->SetActorLocation(Point({18.60f,0.f,17.4f})+Standing,false,nullptr,ETeleportType::ResetPhysics);
    Move->SetMovementMode(MOVE_Walking);
    if (!To(TEXT("B3 F0 aperture"),{18.60f,0.f,18.73f}) ||
        !To(TEXT("B3 first half landing"),{23.40f,1.95f,18.73f}) ||
        !To(TEXT("B3 first turn"),{23.40f,1.95f,20.27f}) ||
        !To(TEXT("B3 F1 west landing"),{18.60f,3.90f,20.27f}) ||
        !To(TEXT("B3 F1 switchback"),{18.60f,3.90f,18.73f}) ||
        !To(TEXT("B3 next half landing"),{23.40f,5.85f,18.73f}) ||
        !To(TEXT("B3 second turn"),{23.40f,5.85f,20.27f}) ||
        !To(TEXT("B3 F2 west landing"),{18.60f,7.80f,20.27f}) ||
        !To(TEXT("B3 F2 vestibule"),{18.60f,7.80f,18.73f}) ||
        !To(TEXT("B3 F2 aperture into original band"),{18.60f,7.80f,17.40f})) return false;

    const auto Registered=Scene.Components;
    Scene.Reset(*Host);
    TestTrue(TEXT("District unload removes every tracked mesh, collider and lamp"),
        Scene.Components.IsEmpty() && !Scene.Lighting && !Registered.ContainsByPredicate([](const auto& Entry)
        {
            const auto* Comp=Entry.Get();
            return Comp && Comp->IsRegistered();
        }));
    return true;
}

#endif
