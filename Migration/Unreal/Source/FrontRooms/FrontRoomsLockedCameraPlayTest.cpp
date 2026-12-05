#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsStationEnvironment.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    struct FLockedCameraSample
    {
        double At = 0.;
        double Pitch = 0.;
    };

    class FLockedCameraPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FLockedCameraPlay(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.) {}

        ~FLockedCameraPlay() override
        {
            if (bTitlePressed) SendTitleKey(IE_Released);
            if (!MotionSetting) return;
            MotionSetting->SetWithCurrentPriority(OriginalMotion);
            FApp::SetFixedDeltaTime(OriginalDelta);
            FApp::SetUseFixedTimeStep(bOriginalFixedStep);
            if (auto* Pawn = ProbePawn.Get())
            {
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorTransform(OriginalPawn, false, nullptr, ETeleportType::TeleportPhysics);
            }
        }

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Locked-camera client timed out at phase %u with %d recorded camera samples."),
                    static_cast<uint32>(Stage), Wave.Num()));
                return true;
            }
            if (!Mode || !Controller || !Viewport->Viewport) return false;
            Player = Controller;
            if (bTitlePressed)
            {
                SendTitleKey(IE_Released);
                bTitlePressed = false;
            }

            auto* Runtime = Mode->GetRuntimeWorld();
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Controller->GetPawn());
            auto* Camera = Controller->PlayerCameraManager.Get();
            if (Stage == EStage::Handoff)
            {
                if (!Pawn || !Runtime || !Camera)
                {
                    if (FPlatformTime::Seconds() >= NextTitlePress)
                    {
                        SendTitleKey(IE_Pressed);
                        bTitlePressed = true;
                        NextTitlePress = FPlatformTime::Seconds() + .75;
                    }
                    return false;
                }
                if (Controller->GetViewTarget() != Pawn || Controller->IsMoveInputIgnored() || ++HandoffFrames <= 4) return false;
                if (!PrepareProbe(*World, *Runtime, *Pawn)) return true;
                Stage = EStage::Baseline;
                return false;
            }

            if (!Test.TestTrue(TEXT("The live Campaign keeps the original possessed pawn as the active camera"),
                Pawn && Pawn == ProbePawn.Get() && Camera && Controller->GetViewTarget() == Pawn &&
                Runtime && !Runtime->IsRelayCaught() && !Mode->IsCampaignPaused())) return true;

            const double CacheTime = Camera->GetCameraCacheTime();
            if (CacheTime == LastCacheTime) return false;
            LastCacheTime = CacheTime;
            const FMinimalViewInfo& View = Camera->GetCameraCacheView();
            // Match the unshaken ray used by the player's keyboard interaction and door approach.
            const auto* InteractionCamera = Pawn->FindComponentByClass<UCameraComponent>();
            if (!Test.TestNotNull(TEXT("First-person interaction camera"), InteractionCamera)) return true;
            if (Stage == EStage::Baseline)
            {
                if (++BaselineFrames < 8) return false;
                BaseAim = InteractionCamera->GetComponentRotation();
                BaseControl = Controller->GetControlRotation();
                BaseView = View.Rotation.Quaternion();
                BaseEye = View.Location;
                StartWave(*Pawn, CacheTime);
                Stage = EStage::Motion;
                return false;
            }

            LargestAimError = FMath::Max(LargestAimError, RotationError(InteractionCamera->GetComponentRotation(), BaseAim));
            LargestControlError = FMath::Max(LargestControlError, RotationError(Controller->GetControlRotation(), BaseControl));
            const FRotator Offset = (BaseView.Inverse() * View.Rotation.Quaternion()).Rotator();
            LargestYawOrRoll = FMath::Max(LargestYawOrRoll, FMath::Max(FMath::Abs(Offset.Yaw), FMath::Abs(Offset.Roll)));
            const double SinceTry = CacheTime - TriedAt;
            if (Stage == EStage::Motion)
            {
                Wave.Add({SinceTry, Offset.Pitch});
                if (SinceTry < .41) return false;
                VerifyWave();

                MotionSetting->SetWithCurrentPriority(0.f);
                if (!Test.TestEqual(TEXT("The native camera motion setting is off for the second try"), MotionSetting->GetFloat(), 0.f))
                    return true;
                StartWave(*Pawn, CacheTime);
                Stage = EStage::Disabled;
                return false;
            }

            LargestDisabledPitch = FMath::Max(LargestDisabledPitch, FMath::Abs(Offset.Pitch));
            LargestDisabledEyeError = FMath::Max(LargestDisabledEyeError, FVector::Dist(View.Location, BaseEye));
            if (SinceTry < .41) return false;
            Test.TestTrue(TEXT("The rendered shock never changes ControlRotation or the keyboard interaction ray"),
                LargestAimError < .002 && LargestControlError < .002);
            Test.TestTrue(TEXT("The rendered shock is only local camera pitch"),
                LargestYawOrRoll < .002);
            Test.TestTrue(TEXT("With camera motion at zero, neither the rendered orientation nor eye position moves"),
                LargestDisabledPitch < .002 && LargestDisabledEyeError < .075);
            Test.AddInfo(FString::Printf(TEXT("Control deviation %.6f deg, interaction ray %.6f deg, disabled pitch %.6f deg and eye displacement %.6f cm."),
                LargestControlError, LargestAimError, LargestDisabledPitch, LargestDisabledEyeError));
            return true;
        }

    private:
        enum class EStage : uint8 { Handoff, Baseline, Motion, Disabled };

        void SendTitleKey(EInputEvent Event) const
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            if (auto* Controller = Player.Get(); Controller && Viewport && Viewport->Viewport)
                Controller->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, EKeys::SpaceBar,
                    Event, FPlatformTime::Cycles64()));
        }

        bool PrepareProbe(UWorld& World, const AFrontRoomsProceduralWorld& Runtime, AFrontRoomsProceduralPreviewCharacter& Pawn)
        {
            const auto* Station = Runtime.GetOpeningStation();
            const auto* Art = Station ? &Station->RoomTrim.GetEntranceDress() : nullptr;
            const auto Leaves = Art ? Art->GetLockedLeaves() : TConstArrayView<FrontRoomsStationEntranceArt::FLockedLeaf>{};
            if (!Test.TestTrue(TEXT("The authored campaign station supplies its genuine static leaf lock anchors"),
                Leaves.Num() == 2 && Leaves[0].LockPoint.IsValid())) return false;

            LockPoint = Leaves[0].LockPoint->GetComponentLocation();
            const FVector Start = Runtime.GetEntranceWorldLocation() + Runtime.GetActorForwardVector() * 110.;
            const FVector Up = FVector::UpVector;
            const auto* Capsule = Pawn.GetCapsuleComponent();
            const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsLockedCameraStand), false, &Pawn);
            FHitResult Floor;
            if (!Test.TestTrue(TEXT("The original entry strip has a walkable station floor"),
                World.LineTraceSingleByChannel(Floor, Start + Up * 70., Start - Up * 20., ECC_Pawn, Query) &&
                Floor.ImpactNormal.Z >= .9)) return false;
            const FVector Centre(Start.X, Start.Y, Floor.ImpactPoint.Z + HalfHeight + 2.25);
            const FCollisionShape Body = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
            if (!Test.TestTrue(TEXT("A clear station stance is within the original flat range of the lock point"),
                !World.OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn, Body, Query) &&
                FVector::DistSquared2D(Centre, LockPoint) < FMath::Square(300.))) return false;

            MotionSetting = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
            if (!Test.TestNotNull(TEXT("Campaign camera motion setting"), MotionSetting)) return false;
            OriginalMotion = MotionSetting->GetFloat();
            OriginalDelta = FApp::GetFixedDeltaTime();
            bOriginalFixedStep = FApp::UseFixedTimeStep();
            FApp::SetFixedDeltaTime(1. / 120.);
            FApp::SetUseFixedTimeStep(true);
            MotionSetting->SetWithCurrentPriority(1.f);
            if (!Test.TestEqual(TEXT("Full camera motion for the first locked try"), MotionSetting->GetFloat(), 1.f))
                return false;

            ProbePawn = &Pawn;
            OriginalPawn = Pawn.GetActorTransform();
            Pawn.GetCharacterMovement()->StopMovementImmediately();
            Pawn.SetActorLocation(Centre, false, nullptr, ETeleportType::TeleportPhysics);
            return true;
        }

        void StartWave(AFrontRoomsProceduralPreviewCharacter& Pawn, double CacheTime)
        {
            TriedAt = CacheTime;
            Pawn.NotifyDoorLocked(LockPoint, true);
        }

        void VerifyWave()
        {
            const int32 First = Wave.IndexOfByPredicate([](const FLockedCameraSample& Sample) { return Sample.Pitch < -.19; });
            int32 Second = INDEX_NONE;
            for (int32 At = First + 1; First != INDEX_NONE && At < Wave.Num(); ++At)
                if (Wave[At].Pitch - Wave[At - 1].Pitch < -.16)
                {
                    Second = At;
                    break;
                }
            if (!Test.TestTrue(TEXT("The actual viewport records two distinct downward shocks"), First != INDEX_NONE && Second != INDEX_NONE))
                return;
            const auto& Initial = Wave[First];
            const auto& Later = Wave[Second];
            Test.TestTrue(TEXT("The first camera kick drops .25 degrees at the original .05-second beat"),
                FMath::IsNearlyEqual(Initial.Pitch, -.25, .012) && FMath::IsNearlyEqual(Initial.At, .05, .023));
            Test.TestTrue(TEXT("The second kick lands .11 seconds later and adds to the first kick's linear tail"),
                FMath::IsNearlyEqual(Later.At - Initial.At, .11, .021) &&
                FMath::IsWithinInclusive(Later.Pitch, -.35, -.29));
            Test.TestTrue(TEXT("The actual rendered camera settles back to its original pose"),
                FMath::Abs(Wave.Last().Pitch) < .002);
            Test.AddInfo(FString::Printf(TEXT("Real camera peaks at %.4fs / %.4fs with pitch %.5f / %.5f degrees, %d measured frames."),
                Initial.At, Later.At, Initial.Pitch, Later.Pitch, Wave.Num()));
        }

        static double RotationError(const FRotator& Value, const FRotator& Baseline)
        {
            const FRotator Delta = (Value - Baseline).GetNormalized();
            return FMath::Max3(FMath::Abs(Delta.Pitch), FMath::Abs(Delta.Yaw), FMath::Abs(Delta.Roll));
        }

        FAutomationTestBase& Test;
        TWeakObjectPtr<APlayerController> Player;
        TWeakObjectPtr<AFrontRoomsProceduralPreviewCharacter> ProbePawn;
        IConsoleVariable* MotionSetting = nullptr;
        FTransform OriginalPawn = FTransform::Identity;
        FRotator BaseAim = FRotator::ZeroRotator, BaseControl = FRotator::ZeroRotator;
        FQuat BaseView = FQuat::Identity;
        FVector BaseEye = FVector::ZeroVector, LockPoint = FVector::ZeroVector;
        TArray<FLockedCameraSample> Wave;
        EStage Stage = EStage::Handoff;
        double Deadline = 0., NextTitlePress = 0., TriedAt = 0., LastCacheTime = -1., OriginalDelta = 0.;
        double LargestAimError = 0., LargestControlError = 0., LargestYawOrRoll = 0.;
        double LargestDisabledPitch = 0., LargestDisabledEyeError = 0.;
        int32 HandoffFrames = 0, BaselineFrames = 0;
        float OriginalMotion = 1.f;
        bool bTitlePressed = false, bOriginalFixedStep = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLockedCameraPlayTest, "FrontRooms.Doors.Play.LockedCamera",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLockedCameraPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FLockedCameraPlay>(*this));
    return true;
}

#endif

