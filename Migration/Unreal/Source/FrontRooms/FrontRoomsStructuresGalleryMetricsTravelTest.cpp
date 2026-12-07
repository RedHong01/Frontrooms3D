#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsStructuresSP5SignHardware.h"

#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;
    namespace Hardware=FrontRoomsStructuresSP5SignHardware;

    struct FStep
    {
        int32 District;
        bool bMetrics, bRelay;
        FKey Next;
    };

    const FStep Steps[] =
    {
        {0, false, false, EKeys::M},
        {0, true, false, EKeys::C},
        {0, true, true, EKeys::Five},
        {5, true, true, EKeys::M},
        {5, false, true, EKeys::M},
        {5, true, true, EKeys::Zero},
        {0, true, true, EKeys::C},
        {0, true, false, EKeys::Five},
        {5, true, false, EKeys::M},
        {5, false, false, EKeys::Zero},
        {0, false, false, EKeys::Five},
        {5, false, false, EKeys::Invalid},
    };

    class FMetricsTravel final : public IAutomationLatentCommand
    {
    public:
        explicit FMetricsTravel(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            const auto& Step=Steps[Index];
            auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            auto* Walker=Player ? Player->GetPawn<AFrontRoomsStructuresWalker>() : nullptr;
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Gallery M travel timed out at step %d for district %d in %s."),
                    Index, Step.District, *GetNameSafe(World)));
                return true;
            }
            const auto* ExpectedPackage=Gallery::DistrictPath(Step.District);
            if (!Walker || !Viewport->Viewport || UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) != ExpectedPackage)
            {
                StableFrames=0;
                return false;
            }
            if (++StableFrames < 5) return false;
            StableFrames=0;

            const bool bUrlVisible=FCString::Strcmp(
                World->URL.GetOption(TEXT("StructuresGalleryMetrics="),TEXT("0")),TEXT("1"))==0;
            if (!Test.TestTrue(FString::Printf(TEXT("Gallery input step %d retains M=%d and independent Relay=%d in district %d."),
                Index, Step.bMetrics, Step.bRelay, Step.District),
                Gallery::MetricsVisible(*World) == Step.bMetrics && bUrlVisible == Step.bMetrics &&
                Gallery::IsRelayBody(*Walker) == Step.bRelay))
                return true;
            if (Step.District==5)
            {
                const auto* Mode=World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>();
                const auto* Scene=Mode ? Mode->GetScene().GetSceneActor() : nullptr;
                if (!Test.TestNotNull(TEXT("The real SP5 authored district survived the gallery travel"), Scene)) return true;
                const auto Anchors=Hardware::FindAnchors(*Scene);
                int32 MarkLines=0;
                for (const auto* Mark : Anchors.Marks)
                {
                    if (!Test.TestTrue(TEXT("The source mark anchor takes the active world M value"),
                        Mark && Mark->IsVisible()==Step.bMetrics)) return true;
                    for (const USceneComponent* Child : Mark->GetAttachChildren())
                    {
                        if (!Child->ComponentHasTag(TEXT("SP5Sign.MarkLine"))) continue;
                        ++MarkLines;
                        if (!Test.TestEqual(TEXT("The visible native plumb line matches the original mark state"),
                            Child->IsVisible(), Step.bMetrics)) return true;
                    }
                }
                if (!Test.TestEqual(TEXT("All four original SP5 mark lines were checked"), MarkLines, 4)) return true;
            }
            if (!Step.Next.IsValid()) return true;
            for (const auto Button : {IE_Pressed, IE_Released})
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    Step.Next, Button, FPlatformTime::Cycles64()));
            ++Index;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        const double Deadline=FPlatformTime::Seconds()+160.;
        int32 Index=0;
        int32 StableFrames=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGalleryMetricsTravelTest, "FrontRooms.Structures.Hub.MetricsTravel",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsGalleryMetricsTravelTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FMetricsTravel(*this));
    return true;
}

#endif
