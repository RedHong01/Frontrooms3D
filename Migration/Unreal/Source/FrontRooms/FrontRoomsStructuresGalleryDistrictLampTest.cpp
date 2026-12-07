#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRunArt.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresKitLights.h"
#include "FrontRoomsStructuresKitRowMode.h"
#include "FrontRoomsStructuresSP5Mode.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;
    namespace Sp5=frontrooms::migration::sp5_lights;
    using Sp5Fixture=FrontRoomsStructuresSP5::FLamps::FSlot;
    using Circuit=Sp5::Circuit;
    using LampMode=frontrooms::migration::ModuleLamp;

    float Emission(const UMaterialInstanceDynamic* Material,FName Name)
    {
        FLinearColor Drive;
        return Material && Material->GetVectorParameterValue(FMaterialParameterInfo(Name),Drive)?Drive.R:-1.f;
    }

    class FGalleryDistrictLampModePlay final : public IAutomationLatentCommand
    {
    public:
        explicit FGalleryDistrictLampModePlay(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+120.) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Gallery district lamp test timed out during phase %d."),Phase));
                return true;
            }
            auto* View=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=View?View->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Player?Player->GetPawn<APawn>():nullptr;
            if (!Pawn || !View->Viewport || GFrameCounter<Ready) return false;
            const auto Tap=[&](std::initializer_list<FKey> Keys)
            {
                for (const auto Event:{IE_Pressed,IE_Released})
                    for (const auto& Key:Keys)
                        Player->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),
                            Key,Event,FPlatformTime::Cycles64()));
                Ready=GFrameCounter+6;
                ++Phase;
            };
            const auto Package=UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
            const auto* Run=World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>();
            const auto* Kit=World->GetAuthGameMode<AFrontRoomsStructuresKitRowMode>();
            const bool bGame=Gallery::GameLampModes(*World);
            if (Phase==0)
            {
                if (Package!=Gallery::HubPath) return false;
                if (!Test.TestTrue(TEXT("Begin the actual Gallery in NEW Game"),bGame && !Gallery::AssetsToday(*World))) return true;
                Tap({EKeys::NumPadFive});
                return false;
            }
            if (Phase<5)
            {
                if (!Run || !Run->GetScene().IsBuilt()) return false;
                const auto& Scene=Run->GetScene();
                const auto Slots=Scene.GetLamps().GetSlots();
                if (!Test.TestTrue(TEXT("SP5 has the original near Stutter strip"),Slots.IsValidIndex(3) &&
                    Slots[3].State.mode.mode==LampMode::Stutter && Slots[3].Circuit==Circuit::CorridorStrip &&
                    Slots[3].Light.IsValid() && Slots[3].White.Num()==1 && Slots[3].Red.IsValid())) return true;
                const auto& Strip=Slots[3];
                const auto RunDrive=FName(FrontRoomsRunArt::EmissionParameter);
                const float White=Emission(Strip.White[0].Get(),RunDrive);
                switch (Phase)
                {
                case 1:
                    if (Strip.State.modeLevel>.85f) return false;
                    GameAge=Strip.State.mode.clock;
                    RunActor=Strip.Light.Get();
                    if (!Test.TestTrue(TEXT("Original Game stutter drives the real spot and lens"),
                        bGame && !Scene.GetState().Tripped() && White>0.f &&
                        Strip.Light->Intensity<Strip.PeakIntensity*.9f)) return true;
                    Tap({EKeys::T,EKeys::Period});
                    break;
                case 2:
                    if (!Test.TestTrue(TEXT("Period wins over T, keeps the same armed strip and clock, and makes its lens steady"),
                        !bGame && !Scene.GetState().Tripped() && RunActor.Get()==Strip.Light.Get() &&
                        Strip.State.mode.clock>GameAge && Strip.State.modeLevel==1.f &&
                        FMath::IsNearlyEqual(Strip.Light->Intensity,Strip.PeakIntensity,.01f) && White>1.f)) return true;
                    Tap({EKeys::T});
                    break;
                case 3:
                    if (!Test.TestTrue(TEXT("T still drives the independent breaker in Steady, with AC white off and battery lit"),
                        !bGame && Scene.GetState().Tripped() && White==0.f &&
                        !Strip.Light->IsVisible() && Emission(Strip.Red.Get(),RunDrive)>2.9f)) return true;
                    for (const Sp5Fixture& Entry:Slots)
                        if (!Test.TestEqual(TEXT("The original per-circuit admission survives Steady"),
                            Entry.LastPower,Sp5::CircuitOn(Entry.Circuit,Scene.GetState())?1.f:0.f)) return true;
                    Tap({EKeys::L});
                    break;
                case 4:
                    if (!Test.TestTrue(TEXT("L restores the independent circuit without changing Steady"),
                        !bGame && !Scene.GetState().Tripped() && Strip.Light->IsVisible() && White>1.f)) return true;
                    Tap({EKeys::NumPadEight});
                    break;
                }
                return false;
            }

            if (!Kit || !Kit->GetScene().IsBuilt()) return false;
            const auto& KitLights=Kit->GetLights();
            const auto KitSlots=KitLights.GetSlots();
            if (!Test.TestTrue(TEXT("The real Kit Row has its original L03 and separate pool fixture families"),
                KitSlots.Num()==73 && KitSlots[2].Fixture.IsTroffer() && KitSlots[2].Light.IsValid() &&
                KitSlots[2].LensInstance>=0 && KitLights.GetOwner())) return true;
            const auto& Troffer=KitSlots[2];
            TInlineComponentArray<UInstancedStaticMeshComponent*> Batches;
            KitLights.GetOwner()->GetComponents(Batches);
            const int32 Index=Troffer.LensInstance*3;
            if (!Test.TestTrue(TEXT("An actual separate L03 instance buffer drives the fixture lens"),Batches.Num()==1 &&
                Batches[0]->PerInstanceSMCustomData.IsValidIndex(Index))) return true;
            const float Lens=Batches[0]->PerInstanceSMCustomData[Index];
            const float Direct=Troffer.Light->Intensity;
            if (Phase==5)
            {
                if (!Test.TestTrue(TEXT("Kit Row inherits Steady and the original troffer is fully lit"),!bGame &&
                    Troffer.Light->IsVisible() && Lens>1.f && Direct>0.f)) return true;
                SteadyDirect=Direct;
                SteadyLens=Lens;
                KitBatch=Batches[0];
                Player->SetControlRotation((Troffer.Light->GetComponentLocation()-Pawn->GetPawnViewLocation()).Rotation());
                ++Phase;
                Ready=GFrameCounter+8;
                return false;
            }
            if (Phase==6)
            {
                Tap({EKeys::Period});
                return false;
            }
            Test.TestTrue(TEXT("The same Kit Row L03 spot and lens respond to their Failing Game state without rebuilding"),
                bGame && KitBatch.Get()==Batches[0] && Direct<SteadyDirect*.74f && Lens<SteadyLens*.7f);
            UE_LOG(LogTemp,Display,TEXT("Kit Row L03 #2 Steady %.4f cd lens %.5f; Game %.4f cd lens %.5f."),
                SteadyDirect,SteadyLens,Direct,Lens);
            return true;
        }

    private:
        FAutomationTestBase& Test;
        const double Deadline;
        uint64 Ready=0;
        int32 Phase=0;
        float GameAge=0.f,SteadyDirect=0.f,SteadyLens=0.f;
        TWeakObjectPtr<USpotLightComponent> RunActor;
        TWeakObjectPtr<UInstancedStaticMeshComponent> KitBatch;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGalleryDistrictLampModes,
    "FrontRooms.Structures.Gallery.DistrictLampModes",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsGalleryDistrictLampModes::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FGalleryDistrictLampModePlay(*this));
    return true;
}

#endif
