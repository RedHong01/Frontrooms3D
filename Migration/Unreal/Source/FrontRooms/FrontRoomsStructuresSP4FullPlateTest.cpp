#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStructuresSP4.h"
#include "FrontRoomsStructuresSP4LaylightLighting.h"
#include "FrontRoomsStructuresWalker.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP4FullPlate.hpp"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP4FullPlateTest,"FrontRooms.Structures.SP4.FullPlate",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP4FullPlateTest::RunTest(const FString& Parameters)
{
    namespace Source=frontrooms::structures::sp4;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Isolated Office Chaos world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Actor=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    if (!TestNotNull(TEXT("Full Office scene owner"),Actor)) return false;
    auto* Root=NewObject<USceneComponent>(Actor,NAME_None,RF_Transient);
    Actor->AddInstanceComponent(Root);
    Actor->SetRootComponent(Root);
    Root->RegisterComponent();
    const FVector Origin(975.,-425.,260.);
    Root->SetWorldLocation(Origin);
    const auto At=[Origin](Source::V P){return Origin+FVector(P.z,P.x,P.y)*100.;};
    FrontRoomsStructuresSP4::FScene Scene;
    if (!TestTrue(TEXT("Build the original plate rooms and both preserved stairs"),
        FrontRoomsStructuresSP4::BuildFullPlate(*Actor,*Root,Scene)))
    {
        AddError(Scene.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);
    TestEqual(TEXT("Nine plate steps, two original ramps, and both four-run stairs"),Scene.RampColliders,19);
    TestEqual(TEXT("Original L03 registration from all three plates"),Scene.Troffers,89);
    TestEqual(TEXT("Stair landing spots stay mounted"),Scene.LandingSpots,10);
    using FrontRoomsStructuresSP4LaylightLighting::FState;
    if (!TestNotNull(TEXT("Full plate mounts the original live canopy lighting"),Scene.LaylightLighting.Get())) return false;
    const FState& Canopy=*Scene.LaylightLighting;
    auto* FirstLaylight=Canopy.Light(0);
    if (!TestNotNull(TEXT("Full plate first original canopy spot"),FirstLaylight)) return false;
    TestNotNull(TEXT("Full plate twelfth original canopy spot"),Canopy.Light(11));
    Scene.Tick(1.f/60.f,Origin,false,false,false,true);
    TestFalse(TEXT("The scene forwards inactive-district state to the canopy lights"),FirstLaylight->IsVisible());
    // The original light budget runs every 100 milliseconds.
    Scene.Tick(.12f,Origin,true,false,false,true);
    TestTrue(TEXT("The scene keeps the current canopy active"),FirstLaylight->IsVisible());
    TestEqual(TEXT("Full Plate fence spans and source stairs"),Scene.GuardColliders,61);
    const auto WallContact=[&](const TCHAR* Label,Source::V A,Source::V B,Source::V Expected)
    {
        FHitResult Hit;
        return TestTrue(Label,World->LineTraceSingleByChannel(Hit,At(A),At(B),ECC_Visibility) &&
            FVector::Dist(Hit.ImpactPoint,At(Expected))<.2);
    };
    WallContact(TEXT("Original south wall continues above the F0 lid"),{10.5f,5.2f,3.5f},{10.5f,5.2f,2.7f},{10.5f,5.2f,3.08f});
    WallContact(TEXT("Original F2 west atrium wall"),{3.5f,8.4f,8.1f},{2.7f,8.4f,8.1f},{3.08f,8.4f,8.1f});
    WallContact(TEXT("Original enclosed eastern F1 face"),{17.5f,5.4f,4.5f},{18.5f,5.4f,4.5f},{17.92f,5.4f,4.5f});
    WallContact(TEXT("Finished north fascia below both galleries, F1"),{10.5f,3.45f,14.7f},{10.5f,3.45f,15.4f},{10.5f,3.45f,15.f});
    WallContact(TEXT("Finished north fascia below both galleries, F2"),{10.5f,7.25f,14.7f},{10.5f,7.25f,15.4f},{10.5f,7.25f,15.f});
    WallContact(TEXT("The boardroom floor fascia spans the finished east side"),{17.8f,3.45f,9.f},{18.35f,3.45f,9.f},{18.f,3.45f,9.f});
    WallContact(TEXT("The upper slot fascia remains solid"),{9.f,7.1f,18.4f},{9.f,7.1f,17.65f},{9.f,7.1f,18.f});
    int32 Jambs=0,Mullions=0;
    for (const auto& Item:Scene.Components)
    {
        const auto* Part=Cast<UInstancedStaticMeshComponent>(Item.Get());
        if (!Part || !Part->GetStaticMesh()) continue;
        const auto& Name=Part->GetStaticMesh()->GetFName();
        if (Name==TEXT("Kit_StorefrontJamb_Kit_StorefrontJamb_LOD0")) Jambs+=Part->GetInstanceCount();
        if (Name==TEXT("Kit_StorefrontMullion_Kit_StorefrontMullion_LOD0")) Mullions+=Part->GetInstanceCount();
    }
    TestEqual(TEXT("Six actual P17 boardroom jambs"),Jambs,6);
    TestEqual(TEXT("Three actual P17 boardroom mullions"),Mullions,3);

    const auto Support=[&](const TCHAR* Name,Source::V Feet,FVector ExpectedNormal)
    {
        FHitResult Hit;
        const FVector Point=At(Feet);
        const bool bHit=World->LineTraceSingleByChannel(Hit,Point+FVector(0,0,12.),Point-FVector(0,0,12.),ECC_Visibility);
        return TestTrue(Name,bHit && Hit.ImpactPoint.Equals(Point,.10) && Hit.ImpactNormal.Equals(ExpectedNormal,.002));
    };
    TestTrue(TEXT("Source B7 and B9 gradients land on the real dry carved approach"),
        Support(TEXT("B7 east ramp"),{29.31f,.15f,11.68f},FVector(.3,0,3.6).GetSafeNormal()) &&
        Support(TEXT("B9 south crawl"),{22.5f,.15f,1.5f},FVector(0,-.3,9.).GetSafeNormal()));
    for (float Along : {7.5f,10.5f,13.5f})
    {
        FHitResult Hit;
        const Source::V Across{17.5f,5.7f,Along};
        const Source::V Inside{18.5f,5.7f,Along};
        TestTrue(TEXT("Original storefront collider stops walk-through at sill height"),
            World->LineTraceSingleByChannel(Hit,At(Across),At(Inside),ECC_Visibility)
            && FMath::IsNearlyEqual(Hit.ImpactPoint.Y,At({17.994f,5.7f,Along}).Y,.15));
    }

    const FVector Standing(0,0,89.7);
    auto* Walker=World->SpawnActor<AFrontRoomsStructuresWalker>(AFrontRoomsStructuresWalker::StaticClass(),
        FTransform(At({4.5f,0.f,2.2f})+Standing),Spawn);
    if (!TestNotNull(TEXT("Actual Structures player"),Walker)) return false;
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
    const auto To=[&](const TCHAR* Label,Source::V Floor)
    {
        const FVector Target=At(Floor);
        for (int32 Frame=0;Frame<1400;++Frame)
        {
            const auto Gap=Target-Walker->GetActorLocation();
            if (Gap.Size2D()<3.) break;
            Walker->AddMovementInput(Gap.GetSafeNormal2D(),1.f,true);
            Advance(FMath::Min(1.f/60.f,float(Gap.Size2D()/(2.*Move->MaxWalkSpeed))));
        }
        Move->StopMovementImmediately();
        for (int32 Frame=0;Frame<12;++Frame) Advance();
        const FVector Here=Walker->GetActorLocation();
        const double Hit=Move->CurrentFloor.HitResult.ImpactPoint.Z;
        return TestTrue(FString::Printf(TEXT("%s at %s supporting floor %.3f expected %.3f"),Label,*Here.ToString(),Hit,Target.Z),
            FVector::Dist2D(Here,Target)<4. && Move->IsMovingOnGround() &&
                Move->CurrentFloor.bWalkableFloor && FMath::IsNearlyEqual(Hit,Target.Z,1.));
    };
    const auto Place=[&](Source::V Floor)
    {
        Move->StopMovementImmediately();
        Walker->SetActorLocation(At(Floor)+Standing,false,nullptr,ETeleportType::ResetPhysics);
        Move->SetMovementMode(MOVE_Walking);
        for (int32 Frame=0;Frame<12;++Frame) Advance();
    };
    if (!To(TEXT("South walkway from the original arrival"),{16.8f,0.f,2.2f}) ||
        !To(TEXT("Descend dry pit south step run"),{16.8f,-1.2f,6.2f}) ||
        !To(TEXT("Follow the pit east aisle"),{16.8f,-1.2f,13.8f}) ||
        !To(TEXT("Cross the pit north aisle to west step run"),{5.8f,-1.2f,13.8f}) ||
        !To(TEXT("Climb the other pit step run"),{1.5f,0.f,13.8f}) ||
        !To(TEXT("Join the north band"),{1.5f,0.f,16.5f}) ||
        !To(TEXT("Approach the authored B1 opening"),{19.5f,0.f,16.5f}) ||
        !To(TEXT("Reach the raised floor through B1 without a shortcut"),{19.5f,.3f,13.8f})) return false;

    Place({29.3f,0.f,16.5f});
    if (!To(TEXT("Walk through the narrow B7 doorway and up"),{29.3f,.3f,9.45f})) return false;
    Place({17.1f,0.f,1.5f});
    if (!To(TEXT("Take the 1:30 B9 crawl to the raised landing"),{28.5f,.3f,1.5f}) ||
        !To(TEXT("Enter the south opening of the raised office"),{28.5f,.3f,3.8f})) return false;
    Place({19.5f,3.9f,16.7f});
    if (!To(TEXT("Enter the actual F1 boardroom from the band"),{19.5f,3.9f,10.5f}) ||
        !To(TEXT("Ascend both F1 boardroom tiers"),{25.6f,4.5f,10.5f})) return false;
    Place({20.5f,7.8f,17.2f});
    // E5b alternates the end gaps of each cross-row; the third row opens into the longitudinal aisles.
    return To(TEXT("Approach the east opening of the north screen row"),{23.4f,7.8f,15.2f}) &&
        To(TEXT("Enter through the original east gap"),{23.4f,7.8f,13.5f}) &&
        To(TEXT("Cross the aisle between the northern screen rows"),{21.9f,7.8f,13.5f}) &&
        To(TEXT("Pass through the next original E5b opening"),{21.9f,7.8f,12.375f}) &&
        To(TEXT("Align with the longitudinal screen aisle"),{22.7f,7.8f,12.375f}) &&
        To(TEXT("Follow the original longitudinal screen aisle"),{22.7f,7.8f,10.15f});
}

#endif
