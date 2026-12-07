#include "FrontRoomsStructuresSP3Mode.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FSP3RecallPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP3RecallPlay(FAutomationTestBase& InTest) : Test(InTest),Deadline(FPlatformTime::Seconds()+50.) {}

        ~FSP3RecallPlay() override
        {
            if (bWalking) Key(EKeys::W,IE_Released);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP3 original recall timed out at phase %d."),int32(Step)));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsSP3Walker>(Player->GetPawn()):nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>():nullptr;
            if (!Viewport || !Viewport->Viewport || !Mode || !Walker || Player->GetViewTarget()!=Walker ||
                GFrameCounter<Ready) return false;
            Driver=Player;

            const auto Send=[&](std::initializer_list<FKey> Keys)
            {
                for (const auto Event : {IE_Pressed,IE_Released})
                    for (const auto& Pressed : Keys) Key(Pressed,Event);
                Ready=GFrameCounter+4;
            };
            const auto At=[&](int Index,FVector Floor,FRotator Rotation,bool bRelay)
            {
                const FVector Centre=Walker->GetActorLocation();
                const auto Height=Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
                const FVector Foot=Centre-FVector::UpVector*Height;
                return Mode->GetStop()==Index && FVector2D(Foot-Floor).Size()<1. &&
                    FMath::Abs(Foot.Z-Floor.Z)<7. && Player->GetControlRotation().Equals(Rotation,.02) &&
                    Mode->UsesRelayBody()==bRelay && Height==(bRelay?102.5f:87.5f) &&
                    FMath::IsNearlyEqual(Walker->FrontRoomsCamera->GetComponentLocation().Z-Foot.Z,162.,.03);
            };
            const auto Check=[&](const TCHAR* Label,bool bPassed)
            {
                if (!bPassed)
                    Test.AddInfo(FString::Printf(TEXT("Phase %d stop %d, capsule %s, aim %s, Relay %d"),
                        int32(Step),Mode->GetStop(),*Walker->GetActorLocation().ToString(),
                        *Player->GetControlRotation().ToString(),int32(Mode->UsesRelayBody())));
                return Test.TestTrue(Label,bPassed);
            };
            const auto BeginWalk=[&]
            {
                WalkStart=Walker->GetActorLocation();
                Player->SetControlRotation(FRotator::ZeroRotator);
                bWalking=true;
                Key(EKeys::W,IE_Pressed);
            };
            const auto EndWalk=[&]
            {
                Key(EKeys::W,IE_Released);
                bWalking=false;
            };

            switch (Step)
            {
                case EStep::Begin:
                    if (!Check(TEXT("The real SP3 gallery loads on authored stop 1"),
                        At(0,{1050.,150.,0.},{0.,90.,0.},false) && World->URL.HasOption(TEXT("StructuresGallery"))))
                        return true;
                    InitialWorld=World;
                    InitialPawn=Walker;
                    Step=EStep::SelectPit;
                    [[fallthrough]];
                case EStep::SelectPit:
                    if (Mode->GetStop()!=3)
                    {
                        Send({EKeys::RightBracket});
                        return false;
                    }
                    if (!Walker->GetCharacterMovement()->IsMovingOnGround()) return false;
                    if (!Check(TEXT("The ordinary right bracket reaches the source -2.4m pit floor"),
                        At(3,{1550.,3300.,-240.},{11.593330,-131.987213,0.},false))) return true;
                    BeginWalk();
                    Step=EStep::WalkPit;
                    break;
                case EStep::WalkPit:
                    if (Walker->GetActorLocation().X-WalkStart.X<30.) return false;
                    EndWalk();
                    Send({EKeys::C,EKeys::RightBracket,EKeys::LeftBracket,EKeys::R});
                    Step=EStep::RecallPit;
                    break;
                case EStep::RecallPit:
                    if (!Check(TEXT("R wins even when queued last, recalls the same pit stop and keeps the original capsule"),
                        At(3,{1550.,3300.,-240.},{11.593330,-131.987213,0.},false))) return true;
                    Send({EKeys::RightBracket,EKeys::LeftBracket});
                    Step=EStep::BracketPriority;
                    break;
                case EStep::BracketPriority:
                    if (!Check(TEXT("With no R, previous bracket wins over next bracket"),
                        At(2,{1070.,3200.,0.},{-25.213917,-13.547958,0.},false))) return true;
                    Step=EStep::SelectMezzanine;
                    [[fallthrough]];
                case EStep::SelectMezzanine:
                    if (Mode->GetStop()!=8)
                    {
                        Send({EKeys::RightBracket});
                        return false;
                    }
                    if (!Walker->GetCharacterMovement()->IsMovingOnGround()) return false;
                    if (!Check(TEXT("The +2.7m original mezzanine uses its authored stop"),
                        At(8,{780.,2900.,270.},{-26.063982,170.980667,0.},false))) return true;
                    Send({EKeys::C});
                    Step=EStep::RelayMezzanine;
                    break;
                case EStep::RelayMezzanine:
                    if (!Check(TEXT("Ordinary C still selects the source 2.05m capsule at the same 1.62m eye"),
                        At(8,{780.,2900.,270.},{-26.063982,170.980667,0.},true))) return true;
                    if (!Walker->GetCharacterMovement()->IsMovingOnGround()) return false;
                    BeginWalk();
                    Step=EStep::WalkMezzanine;
                    break;
                case EStep::WalkMezzanine:
                    if (Walker->GetActorLocation().X-WalkStart.X<30.) return false;
                    EndWalk();
                    Send({EKeys::R});
                    Step=EStep::RecallMezzanine;
                    break;
                case EStep::RecallMezzanine:
                    if (!Check(TEXT("Ordinary R restores the mezzanine stop and the original upward/downward aim in Relay body"),
                        At(8,{780.,2900.,270.},{-26.063982,170.980667,0.},true))) return true;
                    Send({EKeys::R,EKeys::NumPadThree,EKeys::RightBracket,EKeys::C});
                    Step=EStep::NumberedRecall;
                    break;
                case EStep::NumberedRecall:
                    Check(TEXT("NumPad3 wins over R, bracket and C, and reaches entry without replacing the live SP3 level"),
                        InitialPawn.Get()==Walker && InitialWorld.Get()==World &&
                        At(0,{1050.,150.,0.},{0.,90.,0.},true));
                    return true;
            }
            return false;
        }

    private:
        void Key(FKey Pressed,EInputEvent Event) const
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            if (Viewport && Viewport->Viewport && Driver.IsValid())
                Driver->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Pressed,Event,FPlatformTime::Cycles64()));
        }

        enum class EStep
        {
            Begin,SelectPit,WalkPit,RecallPit,BracketPriority,SelectMezzanine,RelayMezzanine,WalkMezzanine,
            RecallMezzanine,NumberedRecall
        };
        FAutomationTestBase& Test;
        TWeakObjectPtr<APlayerController> Driver;
        TWeakObjectPtr<AFrontRoomsSP3Walker> InitialPawn;
        TWeakObjectPtr<UWorld> InitialWorld;
        FVector WalkStart=FVector::ZeroVector;
        double Deadline;
        uint64 Ready=0;
        EStep Step=EStep::Begin;
        bool bWalking=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3Recall,"FrontRooms.Structures.SP3.NavigationRecall",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3Recall::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP3RecallPlay(*this));
    return true;
}

#endif
