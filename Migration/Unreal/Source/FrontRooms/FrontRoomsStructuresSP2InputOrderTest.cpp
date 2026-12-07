#include "FrontRoomsStructuresSP2Mode.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../../../UnrealCore/FrontRoomsStructuresWellStops.hpp"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Stops=frontrooms::migration::structures_well::view;

    class FSP2InputOrderPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP2InputOrderPlay(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+45.) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP2 input priority timed out at step %d."),Step));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsSP2Walker>(Player->GetPawn()):nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>():nullptr;
            if (!Walker || !Mode || !Viewport->Viewport || Player->GetViewTarget()!=Walker || GFrameCounter<Ready)
                return false;

            const auto Send=[&](std::initializer_list<FKey> Keys)
            {
                for (const auto Event : {IE_Pressed,IE_Released})
                    for (const auto& Key : Keys)
                        Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                            Key,Event,FPlatformTime::Cycles64()));
                Ready=GFrameCounter+4;
            };
            const auto At=[&](int32 Index,bool bRelay)
            {
                const auto Source=Stops::Place(Stops::Stops[Index]);
                const FVector Feet(Source.feet.north*100.,Source.feet.east*100.,Source.feet.up*100.);
                const auto Height=Walker->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
                const FVector ActualFeet=Walker->GetActorLocation()-FVector::UpVector*Height;
                const FRotator View(-Source.sourcePitch,Source.sourceYaw,0.);
                return Mode->GetStop()==Index && FVector::Dist2D(Feet,ActualFeet)<.2 &&
                    FMath::Abs(Feet.Z-ActualFeet.Z)<7. && Player->GetControlRotation().Equals(View,.02) &&
                    Walker->IsRelayBody()==bRelay && Height==(bRelay?102.5f:87.5f) &&
                    FMath::IsNearlyEqual(Walker->FrontRoomsCamera->GetComponentLocation().Z-ActualFeet.Z,162.,.03);
            };
            const auto Check=[&](const TCHAR* Text,bool Passed)
            {
                if (!Passed)
                    Test.AddInfo(FString::Printf(TEXT("Step %d stop %d at %s; view %s; Relay %d"),
                        Step,Mode->GetStop(),*Walker->GetActorLocation().ToString(),
                        *Player->GetControlRotation().ToString(),int32(Walker->IsRelayBody())));
                return Test.TestTrue(Text,Passed);
            };

            switch (Step++)
            {
                case 0:
                    if (!Check(TEXT("The original SP2 gallery starts on the arrival stop in player body"),
                        At(0,false) && World->URL.HasOption(TEXT("StructuresGallery")))) return true;
                    InitialWorld=World;
                    InitialWalker=Walker;
                    Send({EKeys::RightBracket});
                    break;
                case 1:
                    if (!Check(TEXT("A single right bracket selects the original upper gallery stop"),At(1,false))) return true;
                    Player->SetControlRotation(FRotator(0.,103.,0.));
                    Send({EKeys::C,EKeys::RightBracket,EKeys::LeftBracket,EKeys::R});
                    break;
                case 2:
                    if (!Check(TEXT("R restores the current stop and its tilt before either bracket or C"),At(1,false))) return true;
                    Send({EKeys::RightBracket,EKeys::C,EKeys::LeftBracket});
                    break;
                case 3:
                    if (!Check(TEXT("Without R, previous wins over next and cancels the body command"),At(0,false))) return true;
                    Send({EKeys::C});
                    break;
                case 4:
                    if (!Check(TEXT("C alone changes to the source Relay capsule without moving the eye"),At(0,true))) return true;
                    Send({EKeys::RightBracket,EKeys::C});
                    break;
                case 5:
                    if (!Check(TEXT("Even the lowest-priority next bracket wins over C"),At(1,true))) return true;
                    Send({EKeys::C,EKeys::RightBracket,EKeys::LeftBracket,EKeys::R,EKeys::NumPadTwo});
                    break;
                case 6:
                    if (!Check(TEXT("NumPad2 wins over all four, recalls the original arrival and preserves Relay in the same scene"),
                        At(0,true) && InitialWorld.Get()==World && InitialWalker.Get()==Walker)) return true;
                    Send({EKeys::RightBracket});
                    break;
                case 7:
                    if (!Check(TEXT("Ordinary navigation remains available after the keypad recall"),At(1,true))) return true;
                    Send({EKeys::Nine,EKeys::R,EKeys::C,EKeys::LeftBracket,EKeys::RightBracket,EKeys::Two});
                    break;
                case 8:
                    if (!Check(TEXT("Main-keyboard 2 has the same priority, wins over 9 and keeps the same world and body"),
                        At(0,true) && InitialWorld.Get()==World && InitialWalker.Get()==Walker)) return true;
                    Send({EKeys::C});
                    break;
                default:
                    Check(TEXT("C remains independently usable after number, R and bracket commands"),At(0,false));
                    return true;
            }
            return false;
        }

    private:
        FAutomationTestBase& Test;
        TWeakObjectPtr<UWorld> InitialWorld;
        TWeakObjectPtr<AFrontRoomsSP2Walker> InitialWalker;
        double Deadline;
        uint64 Ready=0;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP2InputOrder,"FrontRooms.Structures.SP2.InputOrder",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP2InputOrder::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP2InputOrderPlay(*this));
    return true;
}

#endif
