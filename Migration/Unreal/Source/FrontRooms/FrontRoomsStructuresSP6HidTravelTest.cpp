#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresDryHidSession.h"
#include "Algo/Find.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;
    constexpr auto District=FrontRoomsGalleryDryHid::District::PoolTerrain;

    class FSP6HidTravel final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const bool bHadFixedTime=FApp::UseFixedTimeStep();
        const double OldDelta=FApp::GetFixedDeltaTime();
        const double Deadline=FPlatformTime::Seconds()+140.;
        enum class EPhase { Ready, Dip, Hub, Return };
        EPhase Phase=EPhase::Ready;
        double KeyAt=0, HubAt=-1;
        float ArchivedCool=0.f;

        static void Tap(APlayerController& Player,FViewport& View,FKey Button)
        {
            for (const auto Event:{IE_Pressed,IE_Released})
                Player.InputKey(FInputKeyEventArgs(&View,FInputDeviceId::CreateFromInternalId(0),Button,Event,FPlatformTime::Cycles64()));
        }

    public:
        explicit FSP6HidTravel(FAutomationTestBase& InTest):Test(InTest)
        {
            FApp::SetFixedDeltaTime(1./60.);
            FApp::SetUseFixedTimeStep(true);
        }

        ~FSP6HidTravel() override
        {
            FApp::SetUseFixedTimeStep(bHadFixedTime);
            FApp::SetFixedDeltaTime(OldDelta);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Waiting for native SP6 lamp travel stopped at step %d."),int32(Phase)));
                return true;
            }
            auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            if (!World || !Player || !Player->GetPawn() || !Viewport->Viewport) return false;
            const FString Package=UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
            const double Now=World->GetTimeSeconds();

            if (Phase==EPhase::Hub)
            {
                if (Package!=Gallery::HubPath) return false;
                if (HubAt<0.) HubAt=Now;
                if (Now-HubAt<1.55) return false;
                Tap(*Player,*Viewport->Viewport,EKeys::NumPadSix);
                Phase=EPhase::Return;
                return false;
            }

            auto* Mode=World->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>();
            if (!Mode || Package!=Gallery::DistrictPath(6) || !Player->GetPawn<AFrontRoomsStructuresSP6DomeWalker>()) return false;
            const auto Lamps=Mode->GetDome().PoolFixtures.Fixtures();
            const auto* Original=Algo::FindByPredicate(Lamps,[](const auto& Lamp){return Lamp.bWallBox && Lamp.SourceOrdinal==36;});
            if (!Test.TestNotNull(TEXT("Dry terrain has the real authored SP6 Dome A wall box"),Original)) return true;

            switch (Phase)
            {
            case EPhase::Ready:
                if (!Test.TestTrue(TEXT("A new gallery world owns the normal original SP6 arc"),
                    !Gallery::AssetsToday(*World) && Original->Arc.arc && Original->Output.level==1.f)) return true;
                KeyAt=Now;
                Tap(*Player,*Viewport->Viewport,EKeys::Home);
                Phase=EPhase::Dip;
                return false;
            case EPhase::Dip:
                if (Now-KeyAt<.42) return false;
                if (!Test.TestTrue(TEXT("A physical key enters the original low line and quartz phase"),
                    !Original->Arc.arc && Original->Arc.cool>7.45f && Original->Arc.cool<7.7f && Original->Output.level==.15f)) return true;
                ArchivedCool=Original->Arc.cool;
                Tap(*Player,*Viewport->Viewport,EKeys::NumPadZero);
                Phase=EPhase::Hub;
                return false;
            case EPhase::Return:
            {
                auto* Session=Gallery::DryHidSession(*World,District);
                const auto Frame=Session ? Session->TickFor(*World,District,0.f) : std::nullopt;
                Test.AddInfo(FString::Printf(TEXT("Native gallery clock at return: mains %.2f; arc cooldown before travel %.4f s, after travel %.4f s."),
                    Frame ? Frame->mains : -1.f,ArchivedCool,Original->Arc.cool));
                Test.TestTrue(TEXT("The 1.2 s global supply dip expires in the real hub, while the original SP6 arc remains in quartz"),
                    Frame && Frame->mains==1.f && !Original->Arc.arc && Original->Output.level==.15f);
                Test.TestTrue(TEXT("Only SP6 ticks reduce the saved cooling timer during real numeric travel"),
                    Original->Arc.cool<=ArchivedCool+.001f && Original->Arc.cool>ArchivedCool-.25f);
                return true;
            }
            default:
                return false;
            }
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6HidTravelTest,"FrontRooms.Structures.Gallery.SP6HidTravel.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP6HidTravelTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP6HidTravel(*this));
    return true;
}

#endif
