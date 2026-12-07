#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;

    class FGalleryPoolLampModeInput final : public IAutomationLatentCommand
    {
    public:
        explicit FGalleryPoolLampModeInput(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+90.) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Gallery P lamp input timed out during phase %d."),Phase));
                return true;
            }
            auto* View=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=View?View->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            if (!Player || !Player->GetPawn() || !View->Viewport || GFrameCounter<Ready) return false;
            const auto Package=UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
            const bool bGame=Gallery::GameLampModes(*World);
            if (Phase==4)
            {
                if (Package!=Gallery::HubPath) return false;
                Test.TestTrue(TEXT("Gallery P's global Steady choice arrives in the actual dry Hub"),!bGame);
                return true;
            }
            auto* Walker=Player->GetPawn<AFrontRoomsPoolRouteWalker>();
            if (Package!=Gallery::DistrictPath(7) || !Walker) return false;

            TActorIterator<AFrontRoomsPoolRouteWorld> Found(World);
            if (!Found || !Found->CurrentPlan()) return false;
            const auto Input=[&](const FKey& Key,EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,Event,FPlatformTime::Cycles64()));
            };
            const auto Tap=[&](const FKey& Key) { Input(Key,IE_Pressed); Input(Key,IE_Released); };
            switch (Phase)
            {
            case 0:
                if (!Test.TestTrue(TEXT("Enter the actual P route as Gallery in NEW with Game as default"),
                    World->URL.HasOption(TEXT("StructuresGallery")) && !Gallery::AssetsToday(*World) && bGame)) return true;
                MountedRoute=*Found;
                Plan=Found->CurrentPlan();
                Input(EKeys::RightShift,IE_Pressed);
                break;
            case 1:
                Tap(EKeys::Period);
                break;
            case 2:
                if (!Test.TestTrue(TEXT("Shift-period leaves the shared dry preference and actual P layout alone"),
                    bGame && MountedRoute.Get()==*Found && Plan==Found->CurrentPlan())) return true;
                Input(EKeys::RightShift,IE_Released);
                Tap(EKeys::Period);
                break;
            case 3:
                if (!Test.TestTrue(TEXT("Bare period chooses Steady at the actual P route without replacing its plan"),
                    !bGame && MountedRoute.Get()==*Found && Plan==Found->CurrentPlan())) return true;
                Tap(EKeys::Zero);
                break;
            }
            ++Phase;
            Ready=GFrameCounter+5;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        const double Deadline;
        uint64 Ready=0;
        int32 Phase=0;
        TWeakObjectPtr<AFrontRoomsPoolRouteWorld> MountedRoute;
        const FrontRoomsPoolRoute::FPlan* Plan=nullptr;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGalleryPoolLampModes,
    "FrontRooms.Structures.Gallery.PoolLampPreference",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsGalleryPoolLampModes::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FGalleryPoolLampModeInput(*this));
    return true;
}

#endif
