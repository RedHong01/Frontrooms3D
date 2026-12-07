#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRunStudy.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresSP5Mode.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "UObject/ObjectKey.h"

namespace
{
    namespace Gallery = FrontRoomsStructuresGallery;

    const struct FGalleryAssetStep
    {
        int32 District;
        bool bToday;
        FKey Next;
    } Action[] = {
        {0, false, EKeys::Nine},
        {9, false, EKeys::Semicolon},
        {9, true, EKeys::Zero},
        {0, true, EKeys::Five},
        {5, true, EKeys::Zero},
        {0, true, EKeys::Invalid},
    };

    class FSP5AssetsTravel final : public IAutomationLatentCommand
    {
    public:
        explicit FSP5AssetsTravel(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            const auto& Step = Action[Index];
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Pawn = Player ? Player->GetPawn<AFrontRoomsStructuresWalker>() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Gallery source asset travel did not reach step %d in district %d."), Index, Step.District));
                return true;
            }
            if (!Pawn || !Viewport->Viewport || UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) != Gallery::DistrictPath(Step.District))
            {
                Stable = 0;
                return false;
            }
            if (++Stable < 5) return false;
            Stable = 0;

            if (!Test.TestEqual(TEXT("Gallery travel carries the explicitly selected source asset mode"), Gallery::AssetsToday(*World), Step.bToday))
                return true;
            if (Step.District == 9)
            {
                const auto* Mode = World->GetAuthGameMode<AFrontRoomsRunStudyMode>();
                const auto* Mechanism = Mode ? Mode->GetMechanism() : nullptr;
                if (!Test.TestNotNull(TEXT("Actual SP7 mechanism at the excluded district"), Mechanism)) return true;
                if (!Step.bToday)
                {
                    OriginalPawn = FObjectKey(Pawn);
                    OriginalMechanism = FObjectKey(Mechanism);
                }
                else if (!Test.TestTrue(TEXT("SP7 receives the global selection without rebuilding its pawn or mechanism"),
                    OriginalPawn == FObjectKey(Pawn) && OriginalMechanism == FObjectKey(Mechanism))) return true;
            }
            if (Step.District == 5)
            {
                const auto* Mode = World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>();
                const auto* Actor = Mode ? Mode->GetScene().GetSceneActor() : nullptr;
                if (!Test.TestNotNull(TEXT("Returning to the active SP5 option builds the actual district"), Actor)) return true;
                TInlineComponentArray<UStaticMeshComponent*> Parts(Actor);
                if (!Test.TestTrue(TEXT("The SP5 arrival now uses a TODAY dock prop"),
                    Parts.ContainsByPredicate([](const UStaticMeshComponent* Part)
                    { return Part->IsRegistered() && Part->GetName().StartsWith(TEXT("SP5TodayDockKit")); }))) return true;
            }
            if (!Step.Next.IsValid()) return true;
            for (const auto Event : {IE_Pressed, IE_Released})
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    Step.Next, Event, FPlatformTime::Cycles64()));
            ++Index;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds() + 160.;
        FObjectKey OriginalPawn, OriginalMechanism;
        int32 Index = 0, Stable = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5AssetsTravelTest, "FrontRooms.Structures.Hub.SP5AssetsTravel",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP5AssetsTravelTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP5AssetsTravel(*this));
    return true;
}

#endif
