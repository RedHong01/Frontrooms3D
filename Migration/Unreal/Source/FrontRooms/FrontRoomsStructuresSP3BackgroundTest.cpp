#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP3Mode.h"

#include "Camera/CameraComponent.h"
#include "Components/PostProcessComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FSP3BackgroundRoute final : public IAutomationLatentCommand
    {
    public:
        explicit FSP3BackgroundRoute(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+55.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            const auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsSP3Walker>(Player->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()>=Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP3 background live route timed out at authored stop %d."),Visit));
                return true;
            }
            if (!Mode || !Walker || !Viewport->Viewport || GFrameCounter<CheckAt || Mode->GetStop()!=Visit) return false;
            const auto* MID=Mode->GetAuthoredBackground();
            if (!Test.TestNotNull(TEXT("The live client installed the opt-in SP3 authored background"),MID)) return true;

            const auto Check=[&](bool bTall)
            {
                float Gain=0.f;
                const auto* Volume=Cast<UPostProcessComponent>(MID->GetOuter());
                UTexture* Texture=nullptr;
                MID->GetTextureParameterValue(FHashedMaterialParameterInfo(FName(TEXT("Environment"))),Texture);
                const auto* Cube=Cast<UTextureCube>(Texture);
                const bool bAsset=Cube && Cube->GetName()==(bTall?TEXT("T_SP3Probe_Tall"):TEXT("T_SP3Probe_Level0"));
                const bool bGain=MID->GetScalarParameterValue(FHashedMaterialParameterInfo(FName(TEXT("EnvironmentLinearGain"))),Gain)
                    && FMath::IsNearlyEqual(Gain,bTall?.45f:.5f,1.e-6f);
                const bool bPolicy=Volume && Volume->bUnbound && !Volume->Settings.bOverride_ReflectionMethod &&
                    !Volume->Settings.bOverride_AutoExposureBias && !Volume->Settings.bOverride_DynamicGlobalIlluminationMethod;
                return Test.TestTrue(FString::Printf(TEXT("SP3 stop %d uses %s at the authored linear gain"),
                    Visit,bTall?TEXT("Tall"):TEXT("Level0")),bAsset && bGain && bPolicy);
            };
            const bool bTall=Visit==4 || Visit==5;
            auto* Camera=Walker->FrontRoomsCamera.Get();
            if (!Test.TestNotNull(TEXT("The real walker has its production camera"),Camera)) return true;
            if (Visit==4 && !bShiftedCamera)
            {
                if (!Check(true)) return true;
                CameraHome=Camera->GetRelativeLocation();
                // Split camera and pawn position without changing the authored
                // stop, body collision, or input. Unity asks at the feet.
                const FVector At=Camera->GetComponentLocation();
                Camera->SetWorldLocation({At.X,4950.,At.Z});
                bShiftedCamera=true;
                CheckAt=GFrameCounter+2;
                return false;
            }
            if (Visit==4)
            {
                const bool bSeparated=Camera->GetComponentLocation().Y>4800. &&
                    Walker->GetActorLocation().Y>3900. && Walker->GetActorLocation().Y<4800.;
                const bool bResult=Check(true);
                Camera->SetRelativeLocation(CameraHome);
                if (!Test.TestTrue(TEXT("The camera is outside V4 while the walker remains in the original stop"),bSeparated)
                    || !bResult) return true;
            }
            else if (!Check(bTall)) return true;
            if (Visit==6) return true;

            Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,INPUTDEVICEID_NONE,EKeys::RightBracket,
                IE_Pressed,FPlatformTime::Cycles64()));
            Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,INPUTDEVICEID_NONE,EKeys::RightBracket,
                IE_Released,FPlatformTime::Cycles64()));
            ++Visit;
            CheckAt=GFrameCounter+4;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline;
        uint64 CheckAt=0;
        int32 Visit=0;
        bool bShiftedCamera=false;
        FVector CameraHome=FVector::ZeroVector;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3BackgroundLive,"FrontRooms.Structures.SP3.AuthoredBackground",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3BackgroundLive::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP3BackgroundRoute(*this));
    return true;
}
#endif
