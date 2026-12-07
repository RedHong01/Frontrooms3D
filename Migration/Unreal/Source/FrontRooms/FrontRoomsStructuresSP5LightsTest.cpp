#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP5Mode.h"

#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsRunArtMaterials.h"
#include "FrontRoomsViewportAudit.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    namespace LightSource=frontrooms::migration::sp5_lights;
    using Circuit=LightSource::Circuit;
    using Mode=AFrontRoomsStructuresSP5Mode;
    using Walker=AFrontRoomsStructuresSP5Walker;

    class FSP5FixturesCase final:public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const double Deadline;
        FrontRoomsViewportAudit::FFrame Audit;
        uint64 Ready=0;
        int32 Phase=0;

        bool Poses(const FrontRoomsStructuresSP5::FLamps& Fixtures)
        {
            int32 Index=0;
            bool bGood=true;
            const auto Slots=Fixtures.GetSlots();
            if (!Test.TestEqual(TEXT("All source SP5 emitters, no extra twin-head flood"),Slots.Num(),33)) return false;
            LightSource::Layout([&](LightSource::Lamp Source)
            {
                const auto& Entry=Slots[Index++];
                const auto* Light=Entry.Light.Get();
                const auto Aim=FrontRoomsStructuresSP5::ToWorld(Source.aim).GetSafeNormal();
                bGood&=Test.TestTrue(FString::Printf(TEXT("SP5 physical fixture %d matches the original source"),Index),
                    Entry.Circuit==Source.circuit && Light && Light->IsRegistered() &&
                    Light->GetRelativeLocation().Equals(FrontRoomsStructuresSP5::ToWorld(Source.emitter),.04) &&
                    Light->GetForwardVector().Equals(Aim,.002) &&
                    FMath::IsNearlyEqual(Light->OuterConeAngle,Source.outer*.5f,.01f) &&
                    FMath::IsNearlyEqual(Light->InnerConeAngle,Source.inner*.5f,.01f) &&
                    FMath::IsNearlyEqual(Light->AttenuationRadius,Source.range*100.f,.01f) &&
                    Entry.White.Num()==(Source.circuit==Circuit::Battery?2:1) &&
                    Entry.Pilot.IsValid()==Source.twin);
            });
            return bGood;
        }

        bool Check(const FrontRoomsStructuresSP5::FScene& Scene,bool bTripped,bool bDock)
        {
            const auto& State=Scene.GetState();
            if (!Test.TestTrue(TEXT("The real Walker controls the existing dry power and dock state"),
                State.Tripped()==bTripped && State.DockStripWanted()==bDock)) return false;
            const FName RunDrive(FrontRoomsRunArt::EmissionParameter), HeadDrive(TEXT("RunEmergencyEmission"));
            bool bGood=true;
            for (const auto& Entry:Scene.GetLamps().GetSlots())
            {
                const bool bHead=Entry.Circuit==Circuit::Battery;
                const bool bDockStrip=Entry.Circuit==Circuit::DockStrip;
                const bool bStrip=bDockStrip || Entry.Circuit==Circuit::CorridorStrip;
                const bool bSodium=Entry.Circuit==Circuit::Sodium;
                const bool bGlobe=Entry.Circuit==Circuit::Closet;
                const bool bPower=LightSource::CircuitOn(Entry.Circuit,State);
                const auto* Light=Entry.Light.Get();
                bGood&=Test.TestTrue(TEXT("Actual light uses source circuit scale, day and emergency obey authored membership"),
                    Light && Entry.LastPower==(bPower?1.f:0.f) &&
                    (bPower || (!Light->IsVisible() && Light->Intensity==0.f)) &&
                    (!bHead || Light->IsVisible()==bTripped) &&
                    (!bSodium || (Light->IsVisible() && Light->CastShadows)));
                for (const auto& Ref:Entry.White)
                {
                    const auto* White=Ref.Get();
                    FLinearColor Drive=FLinearColor::Black;
                    const bool bHas=White && White->GetVectorParameterValue(FMaterialParameterInfo(bHead?HeadDrive:RunDrive),Drive);
                    const bool bLit=FMath::Max3(Drive.R,Drive.G,Drive.B)>.0001f;
                    bGood&=Test.TestTrue(TEXT("Real native lens drives black out with its own source circuit"),
                        bHas && (bStrip && bPower ? true : bLit==bPower) &&
                        (!bGlobe || bLit));
                }
                if (const auto* Red=Entry.Red.Get())
                {
                    FLinearColor Drive=FLinearColor::Black;
                    bGood&=Test.TestTrue(TEXT("Red emergency tube uses its original battery colour"),
                        Red->GetVectorParameterValue(FMaterialParameterInfo(RunDrive),Drive) &&
                        (bTripped?FMath::IsNearlyEqual(Drive.R,3.f,.0001f):Drive.R<.4f));
                }
                if (const auto* Pilot=Entry.Pilot.Get())
                {
                    FLinearColor Drive=FLinearColor::Black;
                    bGood&=Test.TestTrue(TEXT("The independent AC pilot reverses the battery state"),
                        Pilot->GetVectorParameterValue(FMaterialParameterInfo(FName(FrontRoomsDoorLeakMaterial::ColorParameter)),Drive) &&
                        (bTripped?Drive.R<.02f:Drive.R>1.f));
                }
            }
            return bGood;
        }

    public:
        explicit FSP5FixturesCase(FAutomationTestBase& TestIn)
            : Test(TestIn),Deadline(FPlatformTime::Seconds()+75.) {}

        bool Update() override
        {
            auto* View=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=View?View->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* ModeActor=World?World->GetAuthGameMode<Mode>():nullptr;
            auto* Pawn=Player?Player->GetPawn<Walker>():nullptr;
            if (FPlatformTime::Seconds()>=Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Timed out waiting for real SP5 authored fixture phase %d."),Phase));
                return true;
            }
            if (!ModeActor || !Pawn || !View->Viewport || GFrameCounter<Ready) return false;
            const auto& Scene=ModeActor->GetScene();
            const auto Send=[&](const FKey& Key)
            {
                Player->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,IE_Pressed,FPlatformTime::Cycles64()));
                Player->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,IE_Released,FPlatformTime::Cycles64()));
                Ready=GFrameCounter+5;
            };
            switch (Phase)
            {
                case 0:
                    if (Scene.GetState().DockStripWanted()) return false;
                    if (!Poses(Scene.GetLamps()) || !Check(Scene,false,false)) return true;
                    if (!Audit.Ready(Test,*View,TEXT("sp5-armed-spine"),0)) return false;
                    Send(EKeys::T);
                    break;
                case 1:
                    if (!Check(Scene,true,false)) return true;
                    if (!Audit.Ready(Test,*View,TEXT("sp5-tripped-spine"),0)) return false;
                    Send(EKeys::L);
                    break;
                case 2:
                    if (!Check(Scene,false,false)) return true;
                    Send(EKeys::RightBracket);
                    break;
                case 3: case 4:
                    Send(EKeys::RightBracket);
                    break;
                case 5:
                    if (!Test.TestTrue(TEXT("Reached the actual lower dock observation"),Pawn->GetStop()==3)) return true;
                    if (!Check(Scene,false,true)) return true;
                    if (!Audit.Ready(Test,*View,TEXT("sp5-powered-dock"),0)) return false;
                    Send(EKeys::T);
                    break;
                case 6:
                    if (!Check(Scene,true,true)) return true;
                    Send(EKeys::L);
                    break;
                default:
                    Check(Scene,false,true);
                    return true;
            }
            ++Phase;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5AuthoredFixturesTest,"FrontRooms.Structures.SP5.Lights.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP5AuthoredFixturesTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP5FixturesCase(*this));
    return true;
}

#endif
