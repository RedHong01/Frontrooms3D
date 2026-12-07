#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresSP3Islands.hpp"
#include "FrontRoomsProceduralWorld.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Source=frontrooms::migration::structures_sp3;
    namespace Islands=Source::islands;
    FVector UEPoint(Source::Point P) { return FVector(P.z,P.x,P.y); }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3F7Test,"FrontRooms.Structures.SP3.F7Islands",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3F7Test::RunTest(const FString& Parameters)
{
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Isolated F7 client world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    if (!TestNotNull(TEXT("F7 native scene owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const FVector Origin(2650,-10500,300);
    Root->SetWorldLocation(Origin);

    FrontRoomsStructuresSP3::FOptions Options;
    Options.bV2=Options.bV4=Options.bComputerRamp=Options.bSplitL=Options.bSpiral=Options.bF7Islands=true;
    FrontRoomsStructuresSP3::FPlate Plate;
    if (!TestTrue(TEXT("Build authored islands and connecting corridor in normal SP3 geometry"),
        FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,Options)))
    {
        AddError(Plate.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);
    const auto Trace=[&](Source::Point From,Source::Point To,FHitResult& Hit)
    {
        return World->LineTraceSingleByChannel(Hit,Origin+UEPoint(From),Origin+UEPoint(To),ECC_Visibility);
    };
    const auto Hits=[&](const TCHAR* Label,Source::Point From,Source::Point To,Source::Point At)
    {
        FHitResult Hit;
        return TestTrue(Label,Trace(From,To,Hit)&&Hit.ImpactPoint.Equals(Origin+UEPoint(At),.1));
    };
    const auto Arrival=Islands::Stop;
    Hits(TEXT("Original F7 arrival is on the continuous zero-height ring"),
        Arrival+Source::Point{0,15,0},Arrival-Source::Point{0,15,0},Arrival);
    Hits(TEXT("Original void lane reads directly through to the minus-3.9m patch"),
        {10325,100,1110},{10325,-430,1110},{10325,-390,1110});
    Hits(TEXT("Island A has its own physical deep lid at minus-1m"),
        {10925,-175,1400},{10925,-70,1400},{10925,-100,1400});
    Hits(TEXT("The hidden patch keeps its original colliding wall line"),
        {10400,-220,1110},{10100,-220,1110},{10208,-220,1110});
    Hits(TEXT("The ring side has its authored half-wall blocker below the 4cm cap"),
        {10050,85,1360},{10300,85,1360},{10184,85,1360});
    FHitResult AboveGuard;
    TestFalse(TEXT("Oak cap and lane decoration add no blocking collision"),
        Trace({10050,105,1360},{10300,105,1360},AboveGuard));

    int32 UpperTroffers=0, PatchTroffers=0;
    for (const auto& Item : Plate.Components)
    {
        const auto* Lamp=Cast<USpotLightComponent>(Item.Get());
        if (!Lamp || Lamp->GetRelativeLocation().Y<9300. || Lamp->GetRelativeLocation().Y>=13200.) continue;
        const double Height=Lamp->GetRelativeLocation().Z;
        if (Height>0.) ++UpperTroffers;
        else
        {
            ++PatchTroffers;
            TestTrue(TEXT("All 18 lower lamps hang 6cm below the actual lower ceiling"),
                FMath::IsNearlyEqual(Height,-106.,.1));
        }
    }
    TestEqual(TEXT("63 regular upper lamps and 27 lane lamps"),UpperTroffers,90);
    TestEqual(TEXT("Two groups of nine patch troffers"),PatchTroffers,18);

    using FPawn=AFrontRoomsProceduralPreviewCharacter;
    auto* Walker=World->SpawnActor<FPawn>(FPawn::StaticClass(),FTransform(Origin+UEPoint({9050,89.7,455})),Spawn);
    if (!TestNotNull(TEXT("Actual FrontRooms player with capsule movement"),Walker)) return false;
    auto* Movement=Walker->GetCharacterMovement();
    Movement->bRunPhysicsWithNoController=true;
    Movement->MaxWalkSpeed=145.f;
    World->InitializeActorsForPlay(FURL());
    World->GetWorldSettings()->NotifyBeginPlay();
    World->BeginPlay();
    // Automation runs this offscreen world inside one engine frame; scheduling a
    // world tick repeatedly would only tick the registered mover once.
    const auto Advance=[&]()
    {
        Movement->TickComponent(1.f/60.f,LEVELTICK_All,&Movement->PrimaryComponentTick);
    };
    const auto Walk=[&](const TCHAR* Label,double X,double Z,double Height)
    {
        const FVector Target=Origin+UEPoint({X,0.,Z});
        for (int32 Frame=0;Frame<900;++Frame)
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
        const bool bReached=(Here-Target).SizeSquared2D()<49. && Movement->IsMovingOnGround() &&
            Movement->CurrentFloor.bWalkableFloor && FMath::IsNearlyEqual(Found,Height,.7);
        return TestTrue(FString::Printf(TEXT("%s. Pawn %s, floor %.3f expected %.3f"),Label,*Here.ToString(),Found,Height),bReached);
    };
    if (!Walk(TEXT("Continue east without a false boundary from the Bowl corridor"),10355,455,0) ||
        !Walk(TEXT("Enter the original F7 stop"),10355,760,0) ||
        !Walk(TEXT("Follow the ring west to the bridge approach"),10050,760,0) ||
        !Walk(TEXT("The ring reaches the original western bridge"),10050,1650,0) ||
        !Walk(TEXT("Walk on the western bridge deck"),10350,1650,0) ||
        !Walk(TEXT("Climb onto A at plus .30m"),10750,1650,30) ||
        !Walk(TEXT("Cross the deck from A at plus .30m"),11550,1650,30) ||
        !Walk(TEXT("Climb onto B at plus .60m"),11900,1650,60) ||
        !Walk(TEXT("Align with the B north bridge from the island"),12150,1650,60) ||
        !Walk(TEXT("Descend B's north four-riser bridge"),12150,2260,0) ||
        !Walk(TEXT("Return to the ring north of B"),12150,2540,0) ||
        !Walk(TEXT("Use the original east ring link"),13050,2540,0) ||
        !Walk(TEXT("Follow the east ring to the south entrance"),13050,755,0) ||
        !Walk(TEXT("Align with B's south bridge"),12150,755,0) ||
        !Walk(TEXT("Climb B's south four-riser bridge"),12150,1360,60))
        return false;
    return !HasAnyErrors();
}

#endif
