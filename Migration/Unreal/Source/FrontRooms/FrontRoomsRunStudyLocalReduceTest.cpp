#include "FrontRoomsPhotometry.h"
#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;
    namespace Leaves=frontrooms::migration::run_recede::light_leaves;
    using Phase=frontrooms::migration::run_recede::look_back::Phase;

    class FLocalRunComfortPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FLocalRunComfortPlay(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+90.) {}

        ~FLocalRunComfortPlay() override
        {
            if (!bChangedFixedStep) return;
            FApp::SetFixedDeltaTime(OriginalDelta);
            FApp::SetUseFixedTimeStep(bOriginalFixedStep);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 local Reduce client timed out in stage %d."),Step));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            if (!World || !Player || !Viewport->Viewport || !Player->GetPawn()) return false;
            auto* Mode=World->GetAuthGameMode<AFrontRoomsRunStudyMode>();
            auto* Walker=Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn());
            const auto* Mechanism=Mode?Mode->GetMechanism():nullptr;
            const bool bLocal=Gallery::SP7ReduceFlashing(*World);
            if (!Test.TestFalse(TEXT("Global campaign Reduce Flashing remains off through local F and gallery travel"),
                FrontRoomsProceduralLighting::GetReduceFlashing())) return true;
            const auto PressF=[&]()
            {
                for (const auto Event:{IE_Pressed,IE_Released})
                {
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        EKeys::F,Event,FPlatformTime::Cycles64()));
                }
            };

            switch (Step)
            {
                case 0:
                {
                    if (!Mechanism || !Walker) return false;
                    const auto* State=Mechanism->GetLightLeaves();
                    if (!Test.TestTrue(TEXT("Fresh gallery SP7 row 1 starts with its local F setting off"),
                        World->URL.HasOption(TEXT("StructuresGallery")) && State && State->PickIndex()==0 &&
                        !bLocal && !Mechanism->IsReducingFlashes())) return true;
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixedStep=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bChangedFixedStep=true;
                    PressF();
                    ++Step;
                    return false;
                }
                case 1:
                    if (!Mechanism || !Walker || !bLocal) return false;
                    if (!Test.TestTrue(TEXT("Real F key sets the native mechanism to local reduced state"),Mechanism->IsReducingFlashes()))
                        return true;
                    Walker->GetCharacterMovement()->StopMovementImmediately();
                    Walker->SetActorLocation({1000.,0.,90.},false,nullptr,ETeleportType::TeleportPhysics);
                    Player->SetControlRotation(FRotator(0.,180.,0.));
                    ++Step;
                    return false;
                case 2:
                {
                    if (!Mechanism) return false;
                    const auto* State=Mechanism->GetLightLeaves();
                    const auto& Alarm=Mechanism->GetLightLeavesAlarm();
                    const float Clock=Alarm.Clock();
                    if (Alarm.Current()!=Phase::Tripped || Clock<.24f) return false;
                    const auto* First=Mode->GetLightLeavesStripLight(0);
                    const float Red=Leaves::Smooth(Clock/.5f);
                    const float Expected=First ? FrontRoomsPhotometry::SpotLumens(5.5f*(1.f-Red)+3.5f*Red,First->OuterConeAngle) : 0.f;
                    if (!Test.TestTrue(TEXT("Local F selects the source .5 s red/white envelope on the actual entrance spotlight"),
                        bLocal && State->Waiting() && First && First->GetVisibleFlag() &&
                        FMath::IsNearlyEqual(First->Intensity,Expected,.05f))) return true;
                    PressF();
                    ++Step;
                    return false;
                }
                case 3:
                    if (!Mechanism || bLocal) return false;
                    if (!Test.TestFalse(TEXT("Second F immediately clears the local setting while the alarm is active"),
                        Mechanism->IsReducingFlashes())) return true;
                    PressF();
                    ++Step;
                    return false;
                case 4:
                    if (!Mechanism || !Walker || !bLocal) return false;
                    Mode->ResetLookBackRoom(*Walker);
                    if (!Test.TestTrue(TEXT("Source Y re-arms the alarm without clearing local F"),
                        Mechanism->GetLightLeavesAlarm().Current()==Phase::Armed &&
                        Gallery::SP7ReduceFlashing(*World) && Mechanism->IsReducingFlashes())) return true;
                    if (!Test.TestTrue(TEXT("Travel through the real Structures gallery"),Gallery::Open(*World,0))) return true;
                    ++Step;
                    return false;
                case 5:
                    if (UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())!=Gallery::HubPath) return false;
                    if (!Test.TestTrue(TEXT("The gallery keeps the SP7-only value between actual worlds"),bLocal)) return true;
                    if (!Test.TestTrue(TEXT("Re-enter the real SP7 district by its gallery route"),Gallery::Open(*World,9))) return true;
                    ++Step;
                    return false;
                case 6:
                    if (!Mechanism || !Walker) return false;
                    if (!Test.TestTrue(TEXT("Returning to SP7 preserves local F and its Light Leaves treatment"),
                        Mechanism->GetLightLeaves() && Mechanism->GetLightLeaves()->PickIndex()==0 &&
                        bLocal && Mechanism->IsReducingFlashes())) return true;
                    PressF();
                    ++Step;
                    return false;
                default:
                    if (!Mechanism || bLocal) return false;
                    Test.TestFalse(TEXT("The real F binding works after gallery travel"),Mechanism->IsReducingFlashes());
                    return true;
            }
        }

    private:
        FAutomationTestBase& Test;
        double Deadline,OriginalDelta=0.;
        int32 Step=0;
        bool bOriginalFixedStep=false,bChangedFixedStep=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunStudyLocalReduceTest,"FrontRooms.Run.Study.LocalReduceFlashing",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunStudyLocalReduceTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLocalRunComfortPlay(*this));
    return true;
}

#endif
