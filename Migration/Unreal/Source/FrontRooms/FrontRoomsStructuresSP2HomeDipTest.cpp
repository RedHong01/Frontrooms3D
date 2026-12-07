#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP2Mode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace FrontRoomsSP2HomeDipTests
{
    namespace Fixtures = FrontRoomsStructuresWellLowerFixtures;
    namespace Gallery = FrontRoomsStructuresGallery;
    using frontrooms::migration::ModuleLamp;
    using Fixtures::EFit;

    enum class EPhase { Prepare, ShiftHome, Recall, PeriodBeforeHome, Drop, LineBack, Restrike, Warm, Full, Second,
        Today, TodayHome, NewAgain, OriginalCutoff };

    class FPlay final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const bool bOldFixed = FApp::UseFixedTimeStep();
        const double OldDelta = FApp::GetFixedDeltaTime();
        const double Deadline = FPlatformTime::Seconds()+115.;
        EPhase Phase = EPhase::Prepare;
        uint64 ReadyFrame = 0;
        float PressAt = 0.f;

        static void Key(APlayerController& Player, FViewport& View, const FKey& Button, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(&View, FInputDeviceId::CreateFromInternalId(0),
                Button, Event, FPlatformTime::Cycles64()));
        }

        static void Tap(APlayerController& Player, FViewport& View, const FKey& Button)
        {
            Key(Player,View,Button,IE_Pressed);
            Key(Player,View,Button,IE_Released);
        }

        bool VerifyDryOutputs(TConstArrayView<Fixtures::FFixture> Lamps)
        {
            int32 Walls=0, Led=0, Independent=0;
            for (const auto& Lamp : Lamps)
            {
                const auto* Light=Lamp.Light.Get();
                const bool bWall=Lamp.Fit==EFit::WallBox;
                const bool bFollow=Lamp.Fit==EFit::Follow;
                Walls+=bWall;
                Led+=bFollow;
                Independent+=!bWall && !bFollow;
                const float Output=Lamp.PolicyState.output.direct*((bWall || bFollow)?Lamp.ArcSample.level:1.f);
                if (!Test.TestTrue(TEXT("Dry group direct drive keeps its original binding and no submerged emitter"),
                    Lamp.Source.kind!=Fixtures::Well::LampKind::Basin && Light && Light->GetVisibleFlag()==(Output>.001f) &&
                    (Output<=.001f || FMath::IsNearlyEqual(Light->Intensity,Lamp.Peak*Output,.02f)))) return false;
                if (bFollow && !Test.TestTrue(TEXT("A paired fill follows exactly the existing wall box arc"),
                    Lamps.IsValidIndex(Lamp.Leader) && Lamps[Lamp.Leader].Fit==EFit::WallBox &&
                    Lamps[Lamp.Leader].ArcSample.level==Lamp.ArcSample.level &&
                    Lamps[Lamp.Leader].ArcSample.tint==Lamp.ArcSample.tint)) return false;
                if (!bWall) continue;
                const auto& Tint=Lamp.ArcSample.tint;
                const auto Linear=FrontRoomsLampLens::LinearPropertyBlockEmission(
                    Lamp.AuthoredLens*FLinearColor(Tint[0],Tint[1],Tint[2])*Lamp.ArcSample.level);
                FLinearColor Actual=FLinearColor::Black;
                if (!Test.TestTrue(TEXT("The real P1-A lens consumes the same published arc value"),
                    Lamp.LensDrive.IsValid() && Lamp.LensDrive->GetVectorParameterValue(
                        FMaterialParameterInfo(TEXT("TitleLensEmission")),Actual) && Actual.Equals(Linear,.004f))) return false;
                if (Lamp.GlowDrive.IsValid())
                {
                    using namespace FrontRoomsLampSpecialMaterials;
                    if (!Test.TestTrue(TEXT("The original ceiling receiver consumes the same P1-A emission"),
                        Lamp.GlowDrive->GetVectorParameterValue(FMaterialParameterInfo(TEXT("LampGlowDrive")),Actual) &&
                        Actual.Equals(RelativeGlowDrive(EPart::WallBoxGlow,Linear),.004f))) return false;
                }
            }
            return Test.TestTrue(FString::Printf(TEXT("SP2 retains twelve wall boxes, existing dry followers and independent fixtures (%d/%d/%d)"),
                Walls,Led,Independent), Lamps.Num()==47 && Walls==12 && Led>0 && Independent>0);
        }

        bool InQuartz(TConstArrayView<Fixtures::FFixture> Lamps,bool bGameModes)
        {
            for (const auto& Lamp : Lamps)
            {
                if (Lamp.Fit!=EFit::WallBox) continue;
                const float Expected=bGameModes && Lamp.ArcMode==ModuleLamp::Dead?0.f:.15f;
                if (!Test.TestTrue(TEXT("Every eligible original P1-A loses its arc and only its quartz leg remains"),
                    Lamp.ArcSample.level==Expected && (Expected==0.f || !Lamp.Arc.arc))) return false;
            }
            return VerifyDryOutputs(Lamps);
        }

    public:
        explicit FPlay(FAutomationTestBase& InTest) : Test(InTest)
        {
            FApp::SetFixedDeltaTime(1./60.);
            FApp::SetUseFixedTimeStep(true);
        }

        ~FPlay() override
        {
            FApp::SetUseFixedTimeStep(bOldFixed);
            FApp::SetFixedDeltaTime(OldDelta);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP2 Home did not finish real phase %d."),static_cast<int32>(Phase)));
                return true;
            }
            if (GFrameCounter<ReadyFrame) return false;
            auto* Client=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Client ? Client->GetWorld() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            if (!Mode || !Player || !Player->GetPawn<AFrontRoomsSP2Walker>() || !Client->Viewport) return false;
            FViewport& View=*Client->Viewport;
            const auto Lamps=Mode->GetLowerFixtures().GetFixtures();
            if (Lamps.IsEmpty()) return false;
            const auto* Steady=Lamps.FindByPredicate([](const auto& Lamp)
                { return Lamp.Fit==EFit::WallBox && Lamp.ArcMode==ModuleLamp::Steady; });
            if (!Test.TestNotNull(TEXT("Use a registered original steady P1-A for the reference clock"),Steady)) return true;
            const float Now=static_cast<float>(World->GetTimeSeconds());
            const auto Next=[&](EPhase Step) { Phase=Step; ReadyFrame=GFrameCounter+6; return false; };
            switch(Phase)
            {
            case EPhase::Prepare:
                if (!Test.TestTrue(TEXT("Start the actual gallery in NEW"),World->URL.HasOption(TEXT("StructuresGallery")) &&
                    !Gallery::AssetsToday(*World))) return true;
                Key(*Player,View,EKeys::LeftShift,IE_Pressed);
                Tap(*Player,View,EKeys::Home);
                return Next(EPhase::ShiftHome);
            case EPhase::ShiftHome:
                if (!Test.TestTrue(TEXT("Shift blocks the actual Home key from dropping the line"),
                    Mode->ReadPoolMains()==1.f && Steady->Arc.arc)) return true;
                Key(*Player,View,EKeys::LeftShift,IE_Released);
                Tap(*Player,View,EKeys::Home);
                Tap(*Player,View,EKeys::R);
                return Next(EPhase::Recall);
            case EPhase::Recall:
                if (!Test.TestTrue(TEXT("An actual same-frame R recall takes precedence over Home"),
                    Mode->ReadPoolMains()==1.f && Steady->Arc.arc)) return true;
                Tap(*Player,View,EKeys::Home);
                Tap(*Player,View,EKeys::Period);
                return Next(EPhase::PeriodBeforeHome);
            case EPhase::PeriodBeforeHome:
                if (!Test.TestTrue(TEXT("Actual period takes precedence over Home without disrupting powered wall boxes"),
                    !Gallery::GameLampModes(*World) && Mode->ReadPoolMains()==1.f && Steady->Arc.arc) ||
                    !VerifyDryOutputs(Lamps)) return true;
                PressAt=Now;
                Tap(*Player,View,EKeys::Home);
                return Next(EPhase::Drop);
            case EPhase::Drop:
                if (!Test.TestTrue(TEXT("Actual unmodified Home starts the source .60 dip in Steady"),
                    !Gallery::GameLampModes(*World) && Mode->ReadPoolMains()==.6f) || !InQuartz(Lamps,Gallery::GameLampModes(*World))) return true;
                Tap(*Player,View,EKeys::Period);
                return Next(EPhase::LineBack);
            case EPhase::LineBack:
                if (Now-PressAt<1.4f) return false;
                if (!Test.TestTrue(TEXT("After 1.2 seconds the line is normal while the hot arc still waits"),
                    Mode->ReadPoolMains()==1.f && !Steady->Arc.arc && Steady->ArcSample.level==.15f)) return true;
                return Next(EPhase::Restrike);
            case EPhase::Restrike:
                if (Now-PressAt<8.45f) return false;
                if (!Test.TestTrue(TEXT("Hot restrike starts after eight seconds while quartz still wins"),
                    Steady->Arc.arc && Steady->Arc.warm>0.f && Steady->Arc.warm<.05f &&
                    Steady->ArcSample.level==.15f) || !VerifyDryOutputs(Lamps)) return true;
                return Next(EPhase::Warm);
            case EPhase::Warm:
                if (Now-PressAt<24.1f) return false;
                if (!Test.TestTrue(TEXT("The same published arc rises to about three quarters at 24 seconds"),
                    Steady->ArcSample.level>.73f && Steady->ArcSample.level<.80f) || !VerifyDryOutputs(Lamps)) return true;
                return Next(EPhase::Full);
            case EPhase::Full:
                if (Now-PressAt<32.45f) return false;
                if (!Test.TestTrue(TEXT("The original steady wall box finishes its warm-up"),
                    Steady->Arc.warm==1.f && Steady->ArcSample.level>.996f) || !VerifyDryOutputs(Lamps)) return true;
                PressAt=Now;
                Tap(*Player,View,EKeys::Home);
                return Next(EPhase::Second);
            case EPhase::Second:
                if (!Test.TestEqual(TEXT("A second actual Home starts a fresh line dip"),Mode->ReadPoolMains(),.6f)) return true;
                Tap(*Player,View,EKeys::Semicolon);
                return Next(EPhase::Today);
            case EPhase::Today:
                if (!Test.TestTrue(TEXT("TODAY restarts the existing local arc and never sees the NEW line"),
                    Gallery::AssetsToday(*World) && Mode->ReadPoolMains()==1.f &&
                    Steady->Arc.arc && Steady->Arc.warm==1.f)) return true;
                Tap(*Player,View,EKeys::Home);
                return Next(EPhase::TodayHome);
            case EPhase::TodayHome:
                if (!Test.TestTrue(TEXT("TODAY ignores actual Home without altering its fixture outputs"),
                    Gallery::AssetsToday(*World) && Mode->ReadPoolMains()==1.f &&
                    Steady->Arc.arc) || !VerifyDryOutputs(Lamps)) return true;
                Tap(*Player,View,EKeys::Semicolon);
                Tap(*Player,View,EKeys::Home);
                return Next(EPhase::NewAgain);
            case EPhase::NewAgain:
                if (!Test.TestTrue(TEXT("Returning to NEW while the original dip is live restarts the arc into that same dip"),
                    !Gallery::AssetsToday(*World) && Mode->ReadPoolMains()==.6f && !Steady->Arc.arc) || !InQuartz(Lamps,Gallery::GameLampModes(*World))) return true;
                return Next(EPhase::OriginalCutoff);
            case EPhase::OriginalCutoff:
                if (Now-PressAt<1.30f) return false;
                Test.TestTrue(TEXT("The original district deadline survives both variant switches without any phantom Home"),
                    Mode->ReadPoolMains()==1.f && !Steady->Arc.arc);
                return true;
            }
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP2HomeDipPlayTest,"FrontRooms.Structures.SP2.HomeDip.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP2HomeDipPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FrontRoomsSP2HomeDipTests::FPlay(*this));
    return true;
}

#endif
