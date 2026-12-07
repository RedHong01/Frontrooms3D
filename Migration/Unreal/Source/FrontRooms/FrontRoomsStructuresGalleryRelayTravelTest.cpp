#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresHubMode.h"
#include "FrontRoomsStructuresSP2Mode.h"
#include "FrontRoomsStructuresSP3Mode.h"
#include "FrontRoomsStructuresSP6DomeMode.h"

#include "Camera/CameraTypes.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;

    struct FStep
    {
        int32 District;
        bool bRelay;
        FKey Next;
    };

    const FStep Steps[]={
        {0,false,EKeys::C}, {0,true,EKeys::Zero}, {0,true,EKeys::Two}, {2,true,EKeys::Zero},
        {0,true,EKeys::Four}, {4,true,EKeys::Zero},
        {0,true,EKeys::Five}, {5,true,EKeys::Zero},
        {0,true,EKeys::Six}, {6,true,EKeys::Zero},
        {0,true,EKeys::One}, {1,true,EKeys::Zero},
        {0,true,EKeys::Three}, {3,true,EKeys::Zero},
        {0,true,EKeys::Eight}, {8,true,EKeys::C}, {8,false,EKeys::Zero},
        {0,false,EKeys::Two}, {2,false,EKeys::Zero},
        {0,false,EKeys::Three}, {3,false,EKeys::Zero}, {0,false,EKeys::Invalid}
    };

    bool RelayBlocksMatch(const TArray<TWeakObjectPtr<UBoxComponent>>& Blocks,bool bRelay,int32 ExpectedCount=2)
    {
        const auto Expected=bRelay?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision;
        if (Blocks.Num()!=ExpectedCount) return false;
        return Blocks.ContainsByPredicate([&](const auto& Block)
        {
            return !Block.IsValid() || Block->GetCollisionEnabled()!=Expected;
        })==false;
    }

    class FRelayTravel final : public IAutomationLatentCommand
    {
    public:
        explicit FRelayTravel(FAutomationTestBase& Test): Test(Test), Deadline(FPlatformTime::Seconds()+260.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Driver=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Driver?Driver->GetPawn<AFrontRoomsStructuresWalker>():nullptr;
            const auto& Step=Steps[Index];

            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Relay travel stalled at step %d (district %d) in %s"),Index,Step.District,
                    World?*World->GetName():TEXT("no world")));
                return true;
            }
            const auto* Package=Gallery::DistrictPath(Step.District);
            if (!Walker || !Viewport->Viewport || !World->GetOutermost()->GetName().Equals(Package))
            {
                StableFrames=0;
                return false;
            }
            if (++StableFrames<5) return false;
            StableFrames=0;

            const auto* Capsule=Walker->GetCapsuleComponent();
            const double Feet=Walker->GetActorLocation().Z-Capsule->GetScaledCapsuleHalfHeight();
            FMinimalViewInfo Camera;
            Walker->CalcCamera(0.f,Camera);
            const double Eye=Camera.Location.Z-Feet;
            const float ExpectedHalf=Step.bRelay?102.5f:87.5f;
            UE_LOG(LogTemp,Display,TEXT("Gallery Relay travel step %d district %d half %.3f radius %.3f eye %.3f"),
                Index,Step.District,Capsule->GetUnscaledCapsuleHalfHeight(),Capsule->GetUnscaledCapsuleRadius(),Eye);
            if (!Test.TestTrue(FString::Printf(TEXT("District %d stands in its requested body with a 162 cm eye"),Step.District),
                Gallery::IsRelayBody(*Walker)==Step.bRelay &&
                FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleHalfHeight(),ExpectedHalf) &&
                FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleRadius(),30.f) &&
                FMath::IsNearlyEqual(Eye,162.,.35))) return true;
            if (Step.District==2)
            {
                const auto* Mode=World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>();
                if (!Test.TestTrue(TEXT("Both Well B4-L blockers follow body through travel and a later release"),
                    Mode && RelayBlocksMatch(Mode->GetCollision().SpiralRelayBlockers,Step.bRelay))) return true;
            }
            if (Step.District==3)
            {
                const auto* Mode=World->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>();
                if (!Test.TestTrue(TEXT("Both original SP3 B4-S pairs inherit the requested body"),
                    Mode && Mode->UsesRelayBody()==Step.bRelay &&
                    RelayBlocksMatch(Mode->GetDistrict().SpiralRelayBlockers,Step.bRelay,4))) return true;
            }
            if (Step.District==6)
            {
                const auto* Mode=World->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>();
                if (!Test.TestTrue(TEXT("Both terrain B4-M blockers inherit Relay on arrival"),
                    Mode && RelayBlocksMatch(Mode->GetDome().RelayBlockers,Step.bRelay))) return true;
            }

            if (!Step.Next.IsValid()) return true;
            for (const auto Button:{IE_Pressed,IE_Released})
                Driver->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Step.Next,Button,FPlatformTime::Cycles64()));
            ++Index;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        const double Deadline;
        int32 Index=0;
        int32 StableFrames=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGalleryRelayTravel,"FrontRooms.Structures.Hub.RelayTravel",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsGalleryRelayTravel::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRelayTravel(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGalleryRelayArrivalGuard,"FrontRooms.Structures.Hub.RelayArrivalGuard",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsGalleryRelayArrivalGuard::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("An isolated world checks gallery arrival headroom"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Walker=World->SpawnActor<AFrontRoomsStructuresHubWalker>(FVector(0.,0.,87.5),FRotator::ZeroRotator,Spawn);
    auto* Ceiling=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Standing walker"),Walker) || !TestNotNull(TEXT("Headroom witness"),Ceiling)) return false;
    auto* Cap=NewObject<UBoxComponent>(Ceiling);
    Ceiling->SetRootComponent(Cap);
    Ceiling->AddInstanceComponent(Cap);
    Cap->SetBoxExtent(FVector(100.,100.,10.));
    Cap->SetRelativeLocation(FVector(0.,0.,200.));
    Cap->SetCollisionProfileName(TEXT("BlockAll"));
    Cap->RegisterComponent();
    const FVector Standing=Walker->GetActorLocation();
    World->URL.AddOption(TEXT("StructuresGalleryRelay=1"));
    const auto SetBody=[&]{return Walker->SetRelayBody(true);};
    Gallery::RestoreRelayArrival(*Walker,SetBody);
    TestTrue(TEXT("A standalone world ignores the gallery carry without its route option"),
        !Gallery::IsRelayBody(*Walker) && Walker->GetActorLocation().Equals(Standing));

    World->URL.AddOption(TEXT("StructuresGallery=1"));
    AddExpectedMessagePlain(TEXT("Structures gallery Relay body cannot fit"),ELogVerbosity::Warning);
    Gallery::RestoreRelayArrival(*Walker,SetBody);
    TestTrue(TEXT("A 190 cm ceiling keeps the standing body at the original feet"),
        !Gallery::CanFitRelayBody(*Walker) && !Gallery::IsRelayBody(*Walker) && Walker->GetActorLocation().Equals(Standing));
    Cap->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Gallery::RestoreRelayArrival(*Walker,SetBody);
    TestTrue(TEXT("Clear original headroom restores the 205 cm body at the same feet"),
        Gallery::IsRelayBody(*Walker) && Walker->GetActorLocation().Equals(Standing+FVector(0.,0.,15.)));
    return !HasAnyErrors();
}

#endif
