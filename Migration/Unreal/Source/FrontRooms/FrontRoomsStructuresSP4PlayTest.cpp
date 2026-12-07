#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP4Mode.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP4Controls.hpp"
#include "FrontRoomsViewportAudit.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"

namespace
{
    namespace Source=frontrooms::structures::sp4;
    FVector Cm(Source::V V) { return FVector(V.z,V.x,V.y)*100.; }

    class FSP4Play final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        uint64 WaitUntil=0;
        const double Deadline;
        FVector MovedFrom=FVector::ZeroVector;
        FVector BodyFeet=FVector::ZeroVector;
        FVector BodyEye=FVector::ZeroVector;
        int32 Stop=0, Phase=0;

        bool Observe(const AFrontRoomsStructuresSP4Mode& Mode,AFrontRoomsSP4Walker& Walker,int32 Index)
        {
            const auto& Item=Source::OfficeStops[Index];
            const auto At=Source::Observe(Item);
            const auto& Placement=Mode.GetAuthoredPlacement();
            const FRotator Expected(-At.pitch,At.yaw,0.);
            const FString Label(UTF8_TO_TCHAR(Item.name));
            const FVector Body=Walker.GetActorLocation();
            const FVector Feet=Body-FVector(0.,0.,Walker.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
            auto* Move=Walker.GetCharacterMovement();
            FMinimalViewInfo Camera;
            Walker.CalcCamera(0.f,Camera);
            const double LookHeight=FVector::Distance(Feet,Camera.Location);
            const bool Exact=Placement.Stop==Index && Placement.Feet.Equals(Cm(At.feet),.06) &&
                Placement.Eye.Equals(Cm(At.eye),.06) && Placement.Control.Equals(Expected,.02) &&
                Mode.GetStopName()==Label && Camera.Rotation.Equals(Expected,.03);
            const bool Walking=Move->IsMovingOnGround() && Move->CurrentFloor.bWalkableFloor &&
                FVector::Dist2D(Feet,Cm(At.floor))<1. && FMath::Abs(Feet.Z-Cm(At.floor).Z)<5. &&
                FMath::IsNearlyEqual(LookHeight,162.,.05);
            return Test.TestTrue(FString::Printf(TEXT("SP4 stop %02d %s. Placed foot %s eye %s control %s source %s, live support %.3f, overlap %d"),
                Index,*Label,*Placement.Feet.ToString(),*Placement.Eye.ToString(),*Placement.Control.ToString(),
                *Cm(At.feet).ToString(),Move->CurrentFloor.HitResult.ImpactPoint.Z,Placement.bInitialOverlap),
                Exact && Walking && FMath::IsNearlyEqual(Camera.PerspectiveNearClipPlane,6.f,.001f));
        }

        static const TCHAR* CaptureName(int32 Index)
        {
            switch (Index)
            {
                case 0: return TEXT("sp4-office-arrival");
                case 4: return TEXT("sp4-sunken-office");
                case 8: return TEXT("sp4-tiered-boardroom");
                case 11: return TEXT("sp4-slot-hall");
                case 12: return TEXT("sp4-f2-overlook");
                case 15: return TEXT("sp4-b3-approach");
                default: return nullptr;
            }
        }

    public:
        explicit FSP4Play(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+105.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            const auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP4Mode>():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsSP4Walker>(Player->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()>=Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP4 dry route timed out at stop %d phase %d."),Stop,Phase));
                return true;
            }
            if (!Mode || !Walker || !Viewport->Viewport || GFrameCounter<WaitUntil) return false;
            if (!Test.TestTrue(TEXT("The explicit dry map contains the real Office mode and source plate"),World &&
                World->GetOutermost()->GetName()==FrontRoomsStructuresSP4::DryMapPath &&
                Mode->GetScene().Troffers==89 && Mode->GetScene().RampColliders==19)) return true;

            const auto Send=[&](const FKey& Key,bool bPressOnly=false)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,IE_Pressed,FPlatformTime::Cycles64()));
                if (!bPressOnly)
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,IE_Released,FPlatformTime::Cycles64()));
                WaitUntil=GFrameCounter+5;
            };
            const auto Ground=[&](){return Walker->GetCharacterMovement()->IsMovingOnGround();};
            const auto Feet=[&]() {return Walker->GetActorLocation()-FVector(0.,0.,Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());};
            if (Stop<static_cast<int32>(Source::OfficeStops.size()))
            {
                if (Mode->GetStop()!=Stop || !Ground()) return false;
                if (!Observe(*Mode,*Walker,Stop)) return true;
                if (const TCHAR* Name=CaptureName(Stop); Name && !Audit.Ready(Test,*Viewport,Name,0,3)) return false;
                ++Stop;
                Send(EKeys::RightBracket);
                return false;
            }

            switch (Phase)
            {
                case 0:
                    if (!Ground() || Mode->GetStop()!=0) return false;
                    if (!Observe(*Mode,*Walker,0)) return true;
                    Send(EKeys::LeftBracket);
                    break;
                case 1:
                    if (Mode->GetStop()!=15 || !Ground()) return false;
                    if (!Observe(*Mode,*Walker,15)) return true;
                    Send(EKeys::RightBracket);
                    break;
                case 2:
                    if (Mode->GetStop()!=0 || !Ground()) return false;
                    MovedFrom=Feet();
                    Send(EKeys::W,true);
                    break;
                case 3:
                    if (FVector::Dist2D(Feet(),MovedFrom)<36.) return false;
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        EKeys::W,IE_Released,FPlatformTime::Cycles64()));
                    Send(EKeys::R);
                    break;
                case 4:
                    if (!Ground()) return false;
                    if (!Observe(*Mode,*Walker,0)) return true;
                    BodyFeet=Feet();
                    BodyEye=Walker->FrontRoomsCamera->GetComponentLocation();
                    Send(EKeys::C);
                    break;
                case 5:
                    if (!Ground()) return false;
                    if (!Test.TestTrue(TEXT("Real C key selects the 205 cm body with feet and optical eye preserved"),
                        Walker->IsRelayBody() && Feet().Equals(BodyFeet,2.) &&
                        Walker->FrontRoomsCamera->GetComponentLocation().Equals(BodyEye,2.))) return true;
                    Send(EKeys::RightBracket);
                    break;
                case 6:
                    if (Mode->GetStop()!=1 || !Ground()) return false;
                    if (!Test.TestTrue(TEXT("Changing observation retains Relay body"),Walker->IsRelayBody()) ||
                        !Observe(*Mode,*Walker,1)) return true;
                    Send(EKeys::R);
                    break;
                case 7:
                    if (!Ground()) return false;
                    if (!Test.TestTrue(TEXT("Repeating observation retains Relay body"),Walker->IsRelayBody()) ||
                        !Observe(*Mode,*Walker,1)) return true;
                    Send(EKeys::C);
                    break;
                case 8:
                    if (!Ground()) return false;
                    if (!Test.TestTrue(TEXT("Another C restores the ordinary body at the same eye height"),!Walker->IsRelayBody()))
                        return true;
                    Walker->SetActorLocation(Walker->GetActorLocation()-FVector(0.,0.,1000.),false,nullptr,ETeleportType::TeleportPhysics);
                    WaitUntil=GFrameCounter+5;
                    break;
                default:
                    if (Mode->GetStop()!=0 || !Ground()) return false;
                    Observe(*Mode,*Walker,0);
                    return true;
            }
            ++Phase;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP4PlayTest,"FrontRooms.Structures.SP4.PlayMode",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP4PlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP4Play(*this));
    return true;
}

#endif
