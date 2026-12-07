#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

#include <initializer_list>

namespace
{
    namespace Gallery = FrontRoomsStructuresGallery;

    class FPoolGallerySelectionPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FPoolGallerySelectionPlay(FAutomationTestBase& InTest) : Test(InTest)
        {
            int32 Seed = 0;
            if (FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsPoolExpectedSeed="), Seed)) ExpectedSeed = Seed;
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Pool gallery selection timed out in phase %d."), int32(Phase)));
                return true;
            }
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (!Player || !Player->IsLocalController() || !Player->GetPawn() || !Client->Viewport || GFrameCounter < ReadyFrame)
                return false;
            const auto Send = [&](std::initializer_list<FKey> Buttons)
            {
                for (const auto Event : {IE_Pressed, IE_Released})
                    for (const auto& Key : Buttons)
                        Player->InputKey(FInputKeyEventArgs(Client->Viewport, FInputDeviceId::CreateFromInternalId(0),
                            Key, Event, FPlatformTime::Cycles64()));
                ReadyFrame = GFrameCounter + 6;
            };
            const bool bHub = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == Gallery::HubPath;
            if (bHub)
            {
                if (Phase == EPhase::Start)
                {
                    Send({EKeys::NumPadSeven});
                    Phase = EPhase::ArrivalA;
                }
                else if (Phase == EPhase::LeavingB)
                {
                    Send({EKeys::NumPadSeven});
                    Phase = EPhase::ReturningB;
                }
                return false;
            }

            const auto* Mode = World->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>();
            const auto* Route = Mode ? Mode->GetRoute() : nullptr;
            const auto* Plan = Route ? Route->CurrentPlan() : nullptr;
            const auto* Walker = Player->GetPawn<AFrontRoomsPoolRouteWalker>();
            if (!Plan || !Walker || !Walker->GetCharacterMovement()->IsMovingOnGround()) return false;
            const bool bGallery = World->URL.HasOption(TEXT("StructuresGallery"));
            switch (Phase)
            {
            case EPhase::Start:
            case EPhase::ArrivalA:
                if (!Test.TestTrue(TEXT("The first real numbered or explicitly seeded P entry begins in A at focus zero"),
                    bGallery && Plan->Variant == 0 && AtFocus(*Route, *Walker, 0))) return true;
                if (ExpectedSeed && !Test.TestEqual(TEXT("The oracle's selected gallery seed is the actual accepted seed"),
                    Plan->Seed, *ExpectedSeed)) return true;
                SeedA = Plan->Seed;
                HashA = Plan->PlanHash;
                Send({EKeys::RightBracket});
                Phase = EPhase::StopA;
                return false;
            case EPhase::StopA:
                if (!Test.TestTrue(TEXT("The real ] key reaches the second authored dry focus"), AtFocus(*Route, *Walker, 1)))
                    return true;
                Send({EKeys::V});
                Phase = EPhase::SwitchedB;
                return false;
            case EPhase::SwitchedB:
                if (!Test.TestTrue(TEXT("V selects the other real route on the same seed and retains the current focus"),
                    bGallery && Plan->Variant == 1 && Plan->Seed == SeedA && Plan->PlanHash != HashA &&
                    Plan->Focus.Num() == 17 && AtFocus(*Route, *Walker, 1))) return true;
                HashB = Plan->PlanHash;
                CellsB = Plan->Cells.Num();
                EdgesB = Plan->Edges.Num();
                RouteB = Plan->Route;
                FociB = Plan->Focus;
                // Numbered district jump wins over V and must archive B.
                Send({EKeys::NumPadZero, EKeys::V});
                Phase = EPhase::LeavingB;
                return false;
            case EPhase::LeavingB:
                return false;
            case EPhase::ReturningB:
                if (!Test.TestTrue(TEXT("Num7 restores B with the same seed, dry route and ordered focus data, at arrival"),
                    bGallery && Plan->Variant == 1 && Plan->Seed == SeedA && Plan->PlanHash == HashB &&
                    Plan->Cells.Num() == CellsB && Plan->Edges.Num() == EdgesB &&
                    Plan->Route == RouteB && MatchFoci(*Plan) && AtFocus(*Route, *Walker, 0))) return true;
                Test.AddInfo(FString::Printf(TEXT("Gallery retained pool B, seed %d, hash %s, %d cells, %d edges, %d authored foci."),
                    Plan->Seed, *Plan->PlanHash, Plan->Cells.Num(), Plan->Edges.Num(), Plan->Focus.Num()));
                Phase = EPhase::Standalone;
                ReadyFrame = GFrameCounter + 6;
                UGameplayStatics::OpenLevel(World, FName(Gallery::DistrictPath(7)), true);
                return false;
            case EPhase::Standalone:
                if (bGallery) return false;
                Test.TestTrue(TEXT("A new standalone pool launch still uses default A and its first authored focus"),
                    Plan->Variant == 0 && Plan->Seed == 20261001 && AtFocus(*Route, *Walker, 0));
                return true;
            }
            return true;
        }

    private:
        enum class EPhase { Start, ArrivalA, StopA, SwitchedB, LeavingB, ReturningB, Standalone };

        static bool AtFocus(const AFrontRoomsPoolRouteWorld& Route, const APawn& Walker, int32 Index)
        {
            const auto* Plan = Route.CurrentPlan();
            if (!Plan || !Plan->Focus.IsValidIndex(Index)) return false;
            const FVector Target = Route.GetActorTransform().TransformPosition(
                FrontRoomsPoolRoute::ToWorld(Plan->Focus[Index].Position));
            return FVector::Dist2D(Route.FocusTransform().GetLocation(), Target) < .1 &&
                FVector::Dist2D(Walker.GetActorLocation(), Target) < 20.;
        }

        bool MatchFoci(const FrontRoomsPoolRoute::FPlan& Plan) const
        {
            if (FociB.Num() != Plan.Focus.Num()) return false;
            for (int32 Index = 0; Index < FociB.Num(); ++Index)
            {
                const auto& A = FociB[Index];
                const auto& B = Plan.Focus[Index];
                if (A.Name != B.Name || A.Cell != B.Cell || A.Position != B.Position || A.Look != B.Look) return false;
            }
            return true;
        }

        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds() + 160.;
        uint64 ReadyFrame = 0;
        EPhase Phase = EPhase::Start;
        TOptional<int32> ExpectedSeed;
        int32 SeedA = 0;
        int32 CellsB = 0;
        int32 EdgesB = 0;
        FString HashA, HashB;
        TArray<FIntPoint> RouteB;
        TArray<FrontRoomsPoolRoute::FFocus> FociB;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolGallerySelectionPlay, "FrontRooms.Structures.Pool.GallerySelection.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsPoolGallerySelectionPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FPoolGallerySelectionPlay(*this));
    return true;
}

#endif
