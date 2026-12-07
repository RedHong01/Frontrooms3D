#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresSP3LoungeBodies.hpp"
#include "FrontRoomsProceduralWorld.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Source=frontrooms::migration::structures_sp3;
    namespace Lounge=Source::lounge;
    FVector AsUnreal(Source::Point P) { return FVector(P.z,P.x,P.y); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3LoungeTest,"FrontRooms.Structures.SP3.SunkenLounge",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3LoungeTest::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Private Lounge play world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    if (!TestNotNull(TEXT("Lounge world owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const FVector Origin(730,-13200,160);
    Root->SetWorldLocation(Origin);
    FrontRoomsStructuresSP3::FOptions Options;
    Options.bV2=Options.bV4=Options.bComputerRamp=Options.bSplitL=Options.bSpiral=Options.bSunkenLounge=true;
    FrontRoomsStructuresSP3::FPlate Plate;
    if (!TestTrue(TEXT("Mount the original hand-built Lounge pit in the connected corridor"),
        FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,Options)))
    {
        AddError(Plate.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);
    const auto Ray=[&](const TCHAR* Name,Source::Point A,Source::Point B,Source::Point C)
    {
        FHitResult Hit;
        return TestTrue(Name,World->LineTraceSingleByChannel(Hit,Origin+AsUnreal(A),Origin+AsUnreal(B),ECC_Visibility) &&
            Hit.ImpactPoint.Equals(Origin+AsUnreal(C),.15));
    };
    Ray(TEXT("Unity Lounge stop and real rim floor"),{14780,15,680},{14780,-15,680},{14780,0,680});
    Ray(TEXT("Independent original pit datum"),{15360,-40,1020},{15360,-75,1020},{15360,-60,1020});
    Ray(TEXT("The kept flat lid is 3.5 metres above the pit floor"),{15360,250,1020},{15360,300,1020},{15360,290,1020});
    Ray(TEXT("The solid original north half-wall face"),{15030,80,1340},{15030,80,1410},{15030,80,1380});
    FHitResult Cap;
    TestFalse(TEXT("The original oak cap contributes no collision"),
        World->LineTraceSingleByChannel(Cap,Origin+AsUnreal({15030,108,1340}),Origin+AsUnreal({15030,108,1410}),ECC_Visibility));
    int32 Fixtures=0;
    for (const auto& Ref : Plate.Components)
    {
        const auto* Lamp=Cast<USpotLightComponent>(Ref.Get());
        if (Lamp && Lamp->GetRelativeLocation().Y>=14700. && Lamp->GetRelativeLocation().Y<15600. &&
            Lamp->GetRelativeLocation().X>=600.) ++Fixtures;
    }
    TestEqual(TEXT("The Lounge owns three rows of true troffers below the kept lid"),Fixtures,9);
    for (const auto& Pose:Lounge::Furniture)
    {
        const auto* Kit=Lounge::FindKit(Pose.name);
        if (!TestNotNull(TEXT("Authored Lounge kit identity"),Kit)) return false;
        const FTransform Position(FRotator(0.,Pose.yaw,0.),AsUnreal(Pose.floor));
        int32 Instances=0;
        for (const auto& Item:Plate.Components)
        {
            const auto* Render=Cast<UStaticMeshComponent>(Item.Get());
            if (Render&&Render->GetStaticMesh()&&Render->GetStaticMesh()->GetName()==UTF8_TO_TCHAR(Kit->asset.data()) &&
                Render->GetRelativeTransform().Equals(Position,.01)) ++Instances;
        }
        TestEqual(TEXT("The import's exact model appears at its authored pivot"),Instances,1);
        for (std::size_t Index=0;Index<Kit->bodyCount;++Index)
        {
            const auto& Box=Lounge::Bodies[Kit->firstBody+Index];
            int32 Matches=0;
            for (const auto& Item:Plate.Components)
            {
                const auto* Body=Cast<UBoxComponent>(Item.Get());
                if (Body && Body->GetRelativeLocation().Equals(Position.TransformPosition(AsUnreal(Box.centre)),.01) &&
                    Body->GetUnscaledBoxExtent().Equals(AsUnreal(Box.size)*.5,.01) &&
                    Body->GetRelativeRotation().Quaternion().Equals(Position.GetRotation(),.0001)) ++Matches;
            }
            TestEqual(TEXT("Shipped furniture body and no-collision tabletop override"),Matches,Pose.body?1:0);
        }
    }

    using FPawn=AFrontRoomsProceduralPreviewCharacter;
    auto* Walker=World->SpawnActor<FPawn>(FPawn::StaticClass(),FTransform(Origin+AsUnreal({13100,89.7,455})),Spawn);
    if (!TestNotNull(TEXT("Real FrontRooms player mover"),Walker)) return false;
    auto* Movement=Walker->GetCharacterMovement();
    Movement->bRunPhysicsWithNoController=true;
    Movement->MaxWalkSpeed=145.f;
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    World->BeginPlay();
    const auto Advance=[&](){Movement->TickComponent(1.f/60.f,LEVELTICK_All,&Movement->PrimaryComponentTick);};
    const auto Walk=[&](const TCHAR* Label,double X,double Z,double Height,bool bExactFloor=true)
    {
        const FVector Target=Origin+AsUnreal({X,0.,Z});
        for (int32 Frame=0;Frame<1050;++Frame)
        {
            const FVector Gap=Target-Walker->GetActorLocation();
            if (Gap.SizeSquared2D()<25.) break;
            Walker->AddMovementInput(Gap.GetSafeNormal2D(),1.f,true);
            Advance();
        }
        Movement->StopMovementImmediately();
        for (int32 Frame=0;Frame<12;++Frame) Advance();
        const FVector Here=Walker->GetActorLocation();
        const double Found=Movement->CurrentFloor.HitResult.ImpactPoint.Z-Origin.Z;
        return TestTrue(FString::Printf(TEXT("%s. Pawn %s, floor %.3f expected %.3f"),Label,*Here.ToString(),Found,Height),
            (Here-Target).SizeSquared2D()<49. && Movement->IsMovingOnGround() &&
            Movement->CurrentFloor.IsWalkableFloor() && (!bExactFloor || FMath::IsNearlyEqual(Found,Height,.7)));
    };
    if (!Walk(TEXT("Walk continuously from F7 east to the original Lounge opening"),15145,455,0) ||
        !Walk(TEXT("Enter the Lounge on its perimeter"),15145,700,0) ||
        !Walk(TEXT("Descend the unmodified 4-riser south flight"),15145,930,-60) ||
        !Walk(TEXT("Cross to the original west return run"),14975,930,-60,false) ||
        !Walk(TEXT("Climb the second 4-riser flight to the west rim"),14775,930,0) ||
        !Walk(TEXT("Regain the source diagnostic stop"),14780,680,0)) return false;
    return !HasAnyErrors();
}

#endif
