#include "FrontRoomsStructuresGalleryTravel.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresHubMode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;
    namespace Source=frontrooms::migration::structures_hub;
    namespace Lamps=frontrooms::migration::structures_sp3::lighting;

    class FGalleryLampModePlay final : public IAutomationLatentCommand
    {
    public:
        explicit FGalleryLampModePlay(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+120.) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Gallery lamp input timed out at phase %d."),int32(Phase)));
                return true;
            }

            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Player->GetPawn<APawn>():nullptr;
            if (!Pawn || !Viewport->Viewport || Player->GetViewTarget()!=Pawn || GFrameCounter<Ready) return false;

            const auto Input=[&](const FKey& Key,EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,Event,FPlatformTime::Cycles64()));
            };
            const auto Wait=[&](EPhase Next)
            {
                Ready=GFrameCounter+5;
                Phase=Next;
            };
            const auto Tap=[&](EPhase Next,std::initializer_list<FKey> Keys)
            {
                for (const auto Event:{IE_Pressed,IE_Released})
                    for (const auto& Key:Keys) Input(Key,Event);
                Wait(Next);
            };
            const auto Aim=[&]()
            {
                Player->SetControlRotation((Light->GetComponentLocation()-Pawn->GetPawnViewLocation()).Rotation());
            };

            const auto Package=UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
            const auto* Hub=World->GetAuthGameMode<AFrontRoomsStructuresHubMode>();
            const auto* Hall=Hub?Hub->GetHall():nullptr;
            const bool bGame=Gallery::GameLampModes(*World);
            const bool bToday=Gallery::AssetsToday(*World);

            switch (Phase)
            {
            case EPhase::Arrival:
                if (Package!=Gallery::HubPath || !Hall) return false;
                if (!Test.TestTrue(TEXT("The fresh real Gallery session defaults to Game and NEW"),bGame && !bToday) ||
                    !FindFailingTroffer(*Hall,*Pawn)) return true;
                Aim();
                Wait(EPhase::ResetWins);
                break;
            case EPhase::ResetWins:
                GameDirect=ReadDirect();
                GameLens=ReadLens();
                if (!Test.TestTrue(TEXT("An actual authored Failing troffer and lens are lit in Game"),
                    GameDirect>.05f && GameDirect<11.f && GameLens>0.f && GameLens<1.9f)) return true;
                Tap(EPhase::ShiftDown,{EKeys::Period,EKeys::R});
                break;
            case EPhase::ShiftDown:
                if (!Test.TestTrue(TEXT("Repeat beats period without touching the same hall"),bGame && Hall==Room.Get())) return true;
                Aim();
                Input(EKeys::LeftShift,IE_Pressed);
                Wait(EPhase::ShiftPeriod);
                break;
            case EPhase::ShiftPeriod:
                Tap(EPhase::ShiftUp,{EKeys::Period});
                break;
            case EPhase::ShiftUp:
                if (!Test.TestTrue(TEXT("Shift-period leaves dry lamp modes alone"),bGame && Hall==Room.Get())) return true;
                Input(EKeys::LeftShift,IE_Released);
                Wait(EPhase::ToggleSteady);
                break;
            case EPhase::ToggleSteady:
                Tap(EPhase::CheckSteady,{EKeys::Period});
                break;
            case EPhase::CheckSteady:
                if (!Test.TestTrue(TEXT("Period drives the same mounted L03 spotlight and its emissive lens to full"),
                    !bGame && Hall==Room.Get() && IsSteady())) return true;
                UE_LOG(LogTemp,Display,TEXT("Gallery LampModes actual Hub L03[%d] Game %.4f cd lens %.5f; Steady %.4f cd lens %.5f."),
                    LensIndex,GameDirect,GameLens,ReadDirect(),ReadLens());
                Tap(EPhase::CheckToday,{EKeys::Period,EKeys::Semicolon});
                break;
            case EPhase::CheckToday:
                if (!Test.TestTrue(TEXT("Semicolon wins over period and carries Steady into TODAY"),
                    bToday && !bGame && Hall==Room.Get())) return true;
                Tap(EPhase::TodayPeriod,{EKeys::Period});
                break;
            case EPhase::TodayPeriod:
                if (!Test.TestTrue(TEXT("TODAY does not accept dry period"),bToday && !bGame)) return true;
                Tap(EPhase::BackToNew,{EKeys::Semicolon});
                break;
            case EPhase::BackToNew:
                if (!Test.TestTrue(TEXT("NEW still carries the chosen Steady lamps"),!bToday && !bGame && IsSteady())) return true;
                Tap(EPhase::SP3,{EKeys::Period,EKeys::NumPadThree});
                break;
            case EPhase::SP3:
                if (Package!=Gallery::DistrictPath(3)) return false;
                if (!Test.TestTrue(TEXT("The actual numbered SP3 trip beats period and retains Steady"),
                    Gallery::NumberedArrival(*World) && !bGame && !bToday)) return true;
                Tap(EPhase::BackToHub,{EKeys::Zero});
                break;
            case EPhase::BackToHub:
                if (Package!=Gallery::HubPath || !Hall) return false;
                if (!Test.TestTrue(TEXT("The actual numbered return to Hub retains Steady"),!bGame && !bToday) ||
                    !FindFailingTroffer(*Hall,*Pawn)) return true;
                Aim();
                Wait(EPhase::ToggleGame);
                break;
            case EPhase::ToggleGame:
                if (!Test.TestTrue(TEXT("The newly entered Hub starts with actual full spot and lens"),IsSteady())) return true;
                Tap(EPhase::CheckGame,{EKeys::Period});
                break;
            case EPhase::CheckGame:
                Test.TestTrue(TEXT("Period restores authored failing spot and lens output in the same returned hall"),
                    bGame && Hall==Room.Get() && ReadDirect()>.05f && ReadDirect()<11.f &&
                    ReadLens()>0.f && ReadLens()<1.9f);
                return true;
            }
            return false;
        }

    private:
        enum class EPhase
        {
            Arrival,ResetWins,ShiftDown,ShiftPeriod,ShiftUp,ToggleSteady,CheckSteady,
            CheckToday,TodayPeriod,BackToNew,SP3,BackToHub,ToggleGame,CheckGame
        };

        bool FindFailingTroffer(const AActor& Hall,const APawn& Pawn)
        {
            Room=const_cast<AActor*>(&Hall);
            Light.Reset();
            Lens.Reset();
            LensIndex=INDEX_NONE;
            TArray<UInstancedStaticMeshComponent*> Batches;
            Hall.GetComponents(Batches);
            for (auto* Batch:Batches)
                if (Batch->ComponentHasTag(TEXT("StructuresHubTrofferLens"))) Lens=Batch;

            TArray<USpotLightComponent*> Spots;
            Hall.GetComponents(Spots);
            double Closest=900.;
            for (int32 Index=0;Index<Source::Columns*Source::Rows;++Index)
            {
                const auto At=Source::LampMount(Index);
                const auto State=Lamps::Roll({At.x+Source::Site.x,At.y-Source::EmitterDrop+Source::Site.y,
                    At.z+Source::Site.z},false,0);
                if (State.mode!=frontrooms::migration::ModuleLamp::Failing) continue;
                const FVector Local(At.z*100.,At.x*100.,(At.y-Source::EmitterDrop)*100.);
                for (auto* Spot:Spots)
                {
                    if (!Spot->ComponentHasTag(TEXT("StructuresHubL03")) ||
                        !Spot->GetRelativeLocation().Equals(Local,.01)) continue;
                    const double Distance=FVector::Distance(Pawn.GetActorLocation(),Spot->GetComponentLocation());
                    if (Distance>=Closest) continue;
                    LensIndex=Index;
                    Light=Spot;
                    Closest=Distance;
                }
            }
            return Test.TestTrue(TEXT("The real hall has an original authored Failing L03 nearby with the matching lens instance"),
                Light.IsValid() && Lens.IsValid() && Lens->NumCustomDataFloats==3 &&
                Lens->GetInstanceCount()==Source::Columns*Source::Rows);
        }

        float ReadDirect() const { return Light.IsValid() && Light->IsVisible()?Light->Intensity:0.f; }

        float ReadLens() const
        {
            const int32 Data=LensIndex*3;
            return Lens.IsValid() && Lens->PerInstanceSMCustomData.IsValidIndex(Data)?
                Lens->PerInstanceSMCustomData[Data]:0.f;
        }

        bool IsSteady() const
        {
            return FMath::IsNearlyEqual(ReadDirect(),5.f*2.984f,.03f) && ReadLens()>1.f;
        }

        FAutomationTestBase& Test;
        double Deadline;
        uint64 Ready=0;
        EPhase Phase=EPhase::Arrival;
        float GameDirect=0.f,GameLens=0.f;
        int32 LensIndex=INDEX_NONE;
        TWeakObjectPtr<AActor> Room;
        TWeakObjectPtr<USpotLightComponent> Light;
        TWeakObjectPtr<UInstancedStaticMeshComponent> Lens;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGalleryLampModes,
    "FrontRooms.Structures.Gallery.LampModes",EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsGalleryLampModes::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FGalleryLampModePlay(*this));
    return true;
}

#endif
