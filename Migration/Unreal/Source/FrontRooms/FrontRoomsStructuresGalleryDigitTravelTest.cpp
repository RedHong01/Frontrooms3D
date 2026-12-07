#include "FrontRoomsStructuresGalleryTravel.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsRunStudy.h"
#include "FrontRoomsStructuresSP5Mode.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;
    namespace Run=frontrooms::migration::run_recede;
    namespace Study=frontrooms::migration::run_study;

    class FDigitTravelPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FDigitTravelPlay(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+120.) {}
        ~FDigitTravelPlay() override
        {
            if (!bFixed) return;
            FApp::SetFixedDeltaTime(OriginalDelta);
            FApp::SetUseFixedTimeStep(bOriginalFixed);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Gallery numbers timed out at step %d."),Step));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Player->GetPawn<APawn>():nullptr;
            if (!Pawn || !Viewport->Viewport || Player->GetViewTarget()!=Pawn || GFrameCounter<Ready) return false;

            const auto Package=UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
            auto* SP7=World->GetAuthGameMode<AFrontRoomsRunStudyMode>();
            const auto* Rig=SP7?SP7->GetMechanism():nullptr;
            const auto* Leaves=Rig?Rig->GetLightLeaves():nullptr;
            auto* SP5=World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>();
            auto* Walk5=Cast<AFrontRoomsStructuresSP5Walker>(Pawn);
            const bool bSP5=SP5 && Walk5 && SP5->GetScene().IsBuilt() && Package==Gallery::DistrictPath(5);
            const bool bSP7=Leaves && Package==Gallery::DistrictPath(9);
            const auto Send=[&](std::initializer_list<FKey> Keys)
            {
                for (const auto Event : {IE_Pressed,IE_Released})
                    for (const auto& Key : Keys)
                        Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                            Key,Event,FPlatformTime::Cycles64()));
                Ready=GFrameCounter+2;
                ++Step;
            };
            const auto AtSP7Entry=[&]()
            {
                return bSP7 && SP7->GetStudyStop()==0 && FMath::IsNearlyEqual(Pawn->GetActorLocation().X,-200.,.1) &&
                    FMath::Abs(Pawn->GetActorLocation().Y)<.1 && FMath::Abs(Player->GetControlRotation().Yaw)<.01;
            };
            const auto PersistentSP7=[&]()
            {
                return RigFixture.Get()==Rig && Leaves && Leaves->Receded() && Leaves->Line()==42.f &&
                    Rig->GetStudyAlarm().Current()==Run::look_back::Phase::Tripped;
            };
            const auto RememberedSP7=[&]()
            {
                const auto Selection=SP7->ReadStudyPreferences();
                return Selection.treatment==Study::Treatment::LightLeaves && Selection.leavesRow==1 &&
                    Selection.variant==Study::LengthVariant::Recede42 && SP7->IsStudyArmed() && !Leaves->Receded();
            };

            switch (Step)
            {
                case 0:
                    if (!bSP7 || !World->URL.HasOption(TEXT("StructuresGallery"))) return false;
                    OriginalDelta=FApp::GetFixedDeltaTime();
                    bOriginalFixed=FApp::UseFixedTimeStep();
                    FApp::SetFixedDeltaTime(1./60.);
                    FApp::SetUseFixedTimeStep(true);
                    bFixed=true;
                    RigFixture=const_cast<AFrontRoomsRecedingRun*>(Rig);
                    Send({EKeys::RightBracket});
                    break;
                case 1:
                {
                    if (!Test.TestTrue(TEXT("Start from the real selected SP7 approach stop"),bSP7 &&
                        SP7->GetStudyStop()==1 && SP7->IsStudyArmed())) return true;
                    auto* Walker=CastChecked<AFrontRoomsRunStudyWalker>(Pawn);
                    Walker->GetCharacterMovement()->StopMovementImmediately();
                    const double Height=Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
                    Walker->SetActorLocation({1025.,0.,Height+2.},false,nullptr,ETeleportType::TeleportPhysics);
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    ++Step;
                    break;
                }
                case 2:
                    if (!PersistentSP7()) return false;
                    Send({EKeys::RightBracket});
                    break;
                case 3:
                    if (!Test.TestTrue(TEXT("Choose the 39.5m observation stop before numeric recall"),
                        bSP7 && SP7->GetStudyStop()==2 && FMath::IsNearlyEqual(Pawn->GetActorLocation().X,3950.,.1))) return true;
                    Send({EKeys::Y,EKeys::RightBracket,EKeys::NumPadNine,EKeys::Nine});
                    break;
                case 4:
                    if (!Test.TestTrue(TEXT("9 on both keyboards recalls in place ahead of Y or brackets without resetting the wall"),
                        AtSP7Entry() && PersistentSP7())) return true;
                    Send({EKeys::RightBracket});
                    break;
                case 5:
                    if (!Test.TestTrue(TEXT("The observed room remains alive before the main-keyboard recall"),bSP7 &&
                        SP7->GetStudyStop()==1 && PersistentSP7())) return true;
                    Send({EKeys::Nine});
                    break;
                case 6:
                    if (!Test.TestTrue(TEXT("Main-keyboard 9 alone keeps the same zone and selected state"),
                        AtSP7Entry() && PersistentSP7())) return true;
                    // Deliberately offer the higher digit first. Scene 4 chooses the lowest pressed digit.
                    Send({EKeys::Nine,EKeys::NumPadFive});
                    break;
                case 7:
                    if (!bSP5) return false;
                    if (!Test.TestTrue(TEXT("NumPad5 reaches SP5 directly and enters on its first stop"),
                        Walk5->GetStop()==0 && Gallery::NumberedArrival(*World))) return true;
                    SP5Scene=const_cast<AActor*>(SP5->GetScene().GetSceneActor());
                    Send({EKeys::T,EKeys::RightBracket});
                    break;
                case 8:
                    if (!Test.TestTrue(TEXT("SP5 is tripped at a different original stop before recall"),
                        bSP5 && Walk5->GetStop()==1 && SP5->GetScene().GetState().Tripped())) return true;
                    Send({EKeys::NumPadFive});
                    break;
                case 9:
                    if (!Test.TestTrue(TEXT("The live SP5 route and power survive numbered entry recall"),
                        bSP5 && Walk5->GetStop()==0 && SP5Scene.Get()==SP5->GetScene().GetSceneActor() &&
                        SP5->GetScene().GetState().Tripped())) return true;
                    Send({EKeys::Nine});
                    break;
                case 10:
                    if (!bSP7) return false;
                    if (!Test.TestTrue(TEXT("SP5 returns directly to SP7, keeping treatment memory with a new armed visit"),
                        AtSP7Entry() && RememberedSP7() && RigFixture.Get()!=Rig)) return true;
                    Send({EKeys::NumPadZero});
                    break;
                case 11:
                    if (Package!=Gallery::HubPath) return false;
                    Send({EKeys::NumPadNine});
                    break;
                default:
                    if (!bSP7) return false;
                    Test.TestTrue(TEXT("The Hub keypad uses the same numeric route, retaining the SP7 selection"),
                        AtSP7Entry() && RememberedSP7());
                    return true;
            }
            return false;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline,OriginalDelta=0.;
        uint64 Ready=0;
        int32 Step=0;
        bool bFixed=false,bOriginalFixed=false;
        TWeakObjectPtr<AFrontRoomsRecedingRun> RigFixture;
        TWeakObjectPtr<AActor> SP5Scene;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStructuresGalleryDigitTravel,"FrontRooms.Structures.Gallery.DigitTravel",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStructuresGalleryDigitTravel::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDigitTravelPlay(*this));
    return true;
}

#endif
