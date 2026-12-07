#include "FrontRoomsRunStudy.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;
    namespace Run=frontrooms::migration::run_recede;
    using RunStudyMemory=frontrooms::migration::run_study::Preferences;
    using Treatment=frontrooms::migration::run_study::Treatment;
    using LengthVariant=frontrooms::migration::run_study::LengthVariant;

    class FSP7GalleryMemoryPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP7GalleryMemoryPlay(FAutomationTestBase& InTest)
            : Test(InTest),Deadline(FPlatformTime::Seconds()+150.) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 gallery memory step %d timed out."),Step));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            const auto* Rig=Mode?Mode->GetMechanism():nullptr;
            if (!Player || !Player->GetPawn() || !Viewport->Viewport) return false;

            const auto Press=[&](FKey Key)
            {
                for (const auto Action:{IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Action,FPlatformTime::Cycles64()));
            };
            const auto OpenSP7=[&](const FString& Options)
            {
                Origin=World;
                UGameplayStatics::OpenLevel(World,FName(Gallery::DistrictPath(9)),true,Options);
                ++Step;
            };
            const bool bHub=UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())==Gallery::HubPath;
            const auto* Leaves=Rig?Rig->GetLightLeaves():nullptr;
            const auto* Far=Mode?Mode->GetFarShore().GetCycle():nullptr;
            const auto* LookBack=Rig?Rig->GetLookBack():nullptr;
            const auto Kind=Mode?Mode->GetSelectedTreatment():Treatment::Today;
            const auto Settings=Mode?Mode->ReadStudyPreferences():RunStudyMemory{};
            const bool bLocalF=Gallery::SP7ReduceFlashing(*World);
            if (!Test.TestFalse(TEXT("Travel and local F leave the application preference unchanged"),
                FrontRoomsProceduralLighting::GetReduceFlashing())) return true;

            if (Step==0)
            {
                if (!bHub) return false;
                if (!Test.TestTrue(TEXT("Fresh hub has explicit Today assets and no prior SP7 study preference"),
                    Gallery::AssetsToday(*World) && !Gallery::SP7StudyMemory(*World))) return true;
                if (!Test.TestTrue(TEXT("Travel through the real gallery into SP7"),Gallery::Open(*World,9))) return true;
                ++Step;
                return false;
            }
            if (Step==1)
            {
                if (!Rig) return false;
                if (!Test.TestTrue(TEXT("Fresh SP7 still selects Today's full-length original mode"),
                    Kind==Treatment::Today && Rig->GetMotion() && Rig->GetLightLeavesFinalLine()==42.f &&
                    Gallery::AssetsToday(*World) && !bLocalF)) return true;
                OpenSP7(TEXT("StructuresGallery=1?StructuresAssets=Today?RunTreatment=2?RunRange=9?RunLightLeavesRow=9?RunLook=3?RunLivingSide=1"));
                return false;
            }
            if (Step==2)
            {
                if (Origin.Get()==World || !Far || !Rig) return false;
                if (!Test.TestTrue(TEXT("Explicit Far Shore setup starts with the short route and original open gaze option"),
                    Kind==Treatment::FarShore && Rig->GetLightLeavesFinalLine()==36.f && Far->GateOn() &&
                    Settings.leavesRow==8 && Settings.look==3 && Settings.livingSide)) return true;
                Press(EKeys::N);
            }
            else if (Step==3)
            {
                if (!Far || Far->GateOn()) return false;
                Press(EKeys::X);
            }
            else if (Step==4)
            {
                if (!Leaves || Leaves->PickIndex()!=8) return false;
                Press(EKeys::T);
            }
            else if (Step==5)
            {
                if (!Leaves || Leaves->CurrentPhase()!=Run::light_leaves::Phase::Tripped) return false;
                Press(EKeys::N);
            }
            else if (Step==6)
            {
                if (!Leaves || Leaves->QueuedIndex()!=9) return false;
                if (!Test.TestTrue(TEXT("A row change is still queued on leaving its live run"),Leaves->RunIndex()==8)) return true;
                Press(EKeys::X);
            }
            else if (Step==7)
            {
                if (!LookBack) return false;
                Press(EKeys::N);
            }
            else if (Step==8)
            {
                if (!LookBack || !LookBack->AtStep()) return false;
                Press(EKeys::X);
            }
            else if (Step==9)
            {
                if (!Mode || !Mode->GetDreamRun().IsReady()) return false;
                Press(EKeys::T);
            }
            else if (Step==10)
            {
                if (Mode->GetDreamRun().GetPhase()!=FrontRoomsRunDreamRun::Source::Alarm::Tripped) return false;
                Press(EKeys::N);
            }
            else if (Step==11)
            {
                if (!Mode->GetDreamRun().GetBelt().PendingGentle()) return false;
                Press(EKeys::F);
            }
            else if (Step==12)
            {
                if (!bLocalF) return false;
                if (!Test.TestTrue(TEXT("The real gallery leaves the running study"),Gallery::Open(*World,0))) return true;
            }
            else if (Step==13)
            {
                if (!bHub) return false;
                Recall=Gallery::SP7StudyMemory(*World);
                const auto Snapshot=RunStudyMemory::Unpack(Recall);
                if (!Test.TestTrue(TEXT("Hub carries all four N choices and compact length in one record, alongside independent Today/F"),
                    Snapshot && Snapshot->treatment==Treatment::DreamRun && Snapshot->leavesRow==9 &&
                    !Snapshot->farGate && Snapshot->tailAtStep && Snapshot->gentleBelt && Snapshot->variant==LengthVariant::Recede36 &&
                    Snapshot->look==3 && Snapshot->livingSide && Gallery::AssetsToday(*World) && bLocalF)) return true;
                if (!Test.TestTrue(TEXT("Reenter SP7 through the actual gallery route"),Gallery::Open(*World,9))) return true;
            }
            else if (Step==14)
            {
                if (!Rig || !Mode->GetDreamRun().IsReady()) return false;
                if (!Test.TestTrue(TEXT("SP7 restores Dream Run armed with the queued speed now effective"),
                    Rig->GetLightLeavesFinalLine()==36.f && Mode->GetDreamRun().GetBelt().Gentle() &&
                    !Mode->GetDreamRun().GetBelt().Pending() && Gallery::AssetsToday(*World) && bLocalF &&
                    Mode->GetDreamRun().GetPhase()==FrontRoomsRunDreamRun::Source::Alarm::Armed)) return true;
                Press(EKeys::X);
            }
            else if (Step==15)
            {
                if (!Rig || Kind!=Treatment::Today) return false;
                if (!Test.TestTrue(TEXT("The compact route also survives in Today's physical mechanism"),
                    Rig->GetMotion() && Rig->GetLightLeavesFinalLine()==36.f)) return true;
                Press(EKeys::X);
            }
            else if (Step==16)
            {
                if (!Far) return false;
                if (!Test.TestFalse(TEXT("The real Far Shore gate keeps its N choice"),Far->GateOn())) return true;
                Press(EKeys::X);
            }
            else if (Step==17)
            {
                if (!Leaves) return false;
                if (!Test.TestTrue(TEXT("The next Light Leaves room opens at the remembered queued row"),
                    Leaves->PickIndex()==9 && Leaves->RunIndex()==9 && Leaves->CurrentPhase()==Run::light_leaves::Phase::Armed)) return true;
                Press(EKeys::X);
            }
            else if (Step==18)
            {
                if (!LookBack) return false;
                if (!Test.TestTrue(TEXT("The original tail N setting is active after the full gallery visit"),LookBack->AtStep())) return true;
                OpenSP7(FString::Printf(TEXT("StructuresGallery=1?StructuresAssets=Today?StructuresSP7ReduceFlashing=1?StructuresSP7Study=%u"
                    "?RunTreatment=1?RunRange=15?RunLightLeavesLength=9?RunLightLeavesRow=25"),Recall));
                return false;
            }
            else if (Step==19)
            {
                if (Origin.Get()==World || !Rig) return false;
                if (!Test.TestTrue(TEXT("Explicit Today, 15 m and the next Light Leaves row override only the corresponding recalled preferences"),
                    Kind==Treatment::Today && Rig->GetMotion() && Rig->GetLightLeavesFinalLine()==42.f &&
                    Settings.leavesRow==24 && Settings.gentleBelt && Settings.tailAtStep && !Settings.farGate &&
                    Gallery::AssetsToday(*World) && bLocalF)) return true;
                OpenSP7(FString::Printf(TEXT("StructuresGallery=1?StructuresSP7Study=%u?RunTreatment=3?RunRange=15?RunLightLeavesLength=9"),Recall));
                return false;
            }
            else if (Step==20)
            {
                if (Origin.Get()==World || !Rig) return false;
                if (!Test.TestTrue(TEXT("For explicit Light Leaves, its named length overrides the general range and its row inherits"),
                    Kind==Treatment::LightLeaves && Rig->GetLightLeavesFinalLine()==36.f && Leaves && Leaves->PickIndex()==9))
                    return true;
                OpenSP7(FString::Printf(TEXT("StructuresSP7Study=%u"),Recall));
                return false;
            }
            else
            {
                if (Origin.Get()==World || !Rig) return false;
                Test.TestTrue(TEXT("A standalone SP7 world does not consume a gallery preference record"),
                    Kind==Treatment::Today && Rig->GetMotion() && Rig->GetLightLeavesFinalLine()==42.f &&
                    Settings.leavesRow==0 && Settings.farGate && !Settings.tailAtStep && !Settings.gentleBelt && !bLocalF);
                return true;
            }
            ++Step;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        double Deadline;
        int32 Step=0;
        uint32 Recall=0;
        TWeakObjectPtr<UWorld> Origin;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP7GalleryMemoryTest,"FrontRooms.Run.Study.GalleryMemory",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP7GalleryMemoryTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP7GalleryMemoryPlay(*this));
    return true;
}

#endif
