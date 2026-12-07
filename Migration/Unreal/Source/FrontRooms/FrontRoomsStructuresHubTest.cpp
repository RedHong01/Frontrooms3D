#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresHubMode.h"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsRunStudy.h"
#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsStructuresSP2Mode.h"
#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsStructuresSP6DomeMode.h"
#include "Algo/Count.h"
#include "FrontRoomsStructuresKitRowMode.h"
#include "FrontRoomsStructuresSP3Mode.h"
#include "FrontRoomsStructuresSP4Mode.h"
#include "FrontRoomsViewportAudit.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "../../../UnrealCore/FrontRoomsStructuresHub.hpp"

namespace
{
    namespace Source=frontrooms::migration::structures_hub;
    namespace Gallery=FrontRoomsStructuresGallery;
    FVector Cm(Source::Point P){return FVector(P.z,P.x,P.y)*100.;}

    class FHubClient final : public IAutomationLatentCommand
    {
    public:
        explicit FHubClient(FAutomationTestBase& Test):Test(Test),Deadline(FPlatformTime::Seconds()+150.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Controller=World?World->GetFirstPlayerController():nullptr;
            auto* Pawn=Controller?Controller->GetPawn<APawn>():nullptr;
            if(FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Hub gallery travel or walking stalled at stage %d in %s."),Stage,
                    World?*World->GetName():TEXT("no world")));
                return true;
            }
            if(!Pawn)return false;
            const auto Key=[&](const FKey& Code,EInputEvent Event=IE_Pressed)
            {
                Controller->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),Code,Event,
                    FPlatformTime::Cycles64()));
                if(Code!=EKeys::W)
                    Controller->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),Code,
                        IE_Released,FPlatformTime::Cycles64()));
            };
            const auto AtDistrict=[&](int32 N)
            {
                return World->GetOutermost()->GetName()==Gallery::DistrictPath(N) &&
                    (N==0 || World->URL.HasOption(TEXT("StructuresGallery")));
            };
            const auto Position=[&](AFrontRoomsStructuresHubWalker& Walker,FVector Where,FRotator View)
            {
                Walker.GetCharacterMovement()->StopMovementImmediately();
                Walker.SetActorLocationAndRotation(Where,FRotator(0,View.Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
                Controller->SetControlRotation(View);
            };

            const auto* Hub=World->GetAuthGameMode<AFrontRoomsStructuresHubMode>();
            auto* Walker=Cast<AFrontRoomsStructuresHubWalker>(Pawn);
            switch(Stage)
            {
                case 0:
                {
                    if(!Test.TestTrue(TEXT("Real Hub loads with the Structures walker"),Hub && Walker && AtDistrict(0)))return true;
                    if(!CheckHall(*World,*Hub))return true;
                    if(!Test.TestTrue(TEXT("The nine original gallery destinations have real installed map packages"),Gallery::HasDistrict(3) &&
                        Gallery::HasDistrict(7) && Gallery::HasDistrict(9) && Gallery::HasDistrict(1) && Gallery::HasDistrict(2) &&
                        Gallery::HasDistrict(4) && Gallery::HasDistrict(5) && Gallery::HasDistrict(6) && Gallery::HasDistrict(8)))
                        return true;
                    if(!Capture.Ready(Test,*Viewport,TEXT("structures-hub"),0))return false;
                    break;
                }
                case 1:
                    if(!AtDistrict(0) || !Walker)return false;
                    Key(EKeys::One);
                    break;
                case 2:
                    if(!AtDistrict(1))return false;
                    if(!Test.TestNotNull(TEXT("The first original gallery key opens the playable SP1 slide"),
                        World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>()))return true;
                    if(!Capture.Ready(Test,*Viewport,TEXT("structures-sp1-arrival"),0))return false;
                    Key(EKeys::Zero);
                    break;
                case 3:
                    if(!AtDistrict(0) || !Walker)return false;
                    Key(EKeys::Three);
                    break;
                case 4:
                    if(!AtDistrict(3))return false;
                    if(!Test.TestNotNull(TEXT("Number key travels to the existing native SP3 mode"),
                        World->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>()))return true;
                    Key(EKeys::Zero);
                    break;
                case 5:
                {
                    if(!AtDistrict(0) || !Walker)return false;
                    const FVector Pad=Cm(Source::PadAt(7).at);
                    const FVector Toward=(Pad-Cm(Source::Spawn)).GetSafeNormal();
                    StartWalk=Pad-Toward*66.;
                    Position(*Walker,StartWalk+FVector(0,0,90.),Toward.Rotation());
                    Key(EKeys::W);
                    break;
                }
                case 6:
                {
                    if(!Walker)return false;
                    FVector Feet=Walker->GetActorLocation()-FVector(0,0,Walker->GetSimpleCollisionHalfHeight());
                    const Source::Point At{float(Feet.Y*.01),float(Feet.Z*.01),float(Feet.X*.01)};
                    if(Source::PadUnder(At)!=7 || Feet.Z<1.f)return false;
                    Key(EKeys::W,IE_Released);
                    if(!Test.TestTrue(TEXT("The real walker physically steps up onto the pool pad"),FVector::Dist2D(Feet,StartWalk)>20.))
                        return true;
                    Key(EKeys::E);
                    break;
                }
                case 7:
                    if(!AtDistrict(7))return false;
                    if(!Test.TestNotNull(TEXT("Standing E travels to the real Scene4 pool route"),
                        World->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>()))return true;
                    Key(EKeys::Zero);
                    break;
                case 8:
                {
                    if(!AtDistrict(0) || !Walker)return false;
                    const FVector Pad=Cm(Source::PadAt(9).at);
                    const FVector Toward=(Pad-Cm(Source::Spawn)).GetSafeNormal();
                    const FVector Base=Pad-Toward*110.;
                    Position(*Walker,Base+FVector(0,0,89.5),(Pad+FVector(0,0,2.)-Base-FVector(0,0,164.)).Rotation());
                    break;
                }
                case 9:
                    if(!Walker)return false;
                    Key(EKeys::E);
                    break;
                case 10:
                    if(!AtDistrict(9))return false;
                    if(!Test.TestNotNull(TEXT("Aimed pad E travels to the real SP7 study"),
                        World->GetAuthGameMode<AFrontRoomsRunStudyMode>()))return true;
                    Key(EKeys::Zero);
                    break;
                case 11:
                    if(!AtDistrict(0) || !Walker)return false;
                    Key(EKeys::Four);
                    break;
                case 12:
                    if(!AtDistrict(4))return false;
                    if(!Test.TestNotNull(TEXT("The original Office key enters its authored three-storey scene"),
                        World->GetAuthGameMode<AFrontRoomsStructuresSP4Mode>()))return true;
                    if(!Capture.Ready(Test,*Viewport,TEXT("structures-sp4-arrival"),0))return false;
                    Key(EKeys::Zero);
                    break;
                case 13:
                    if(!AtDistrict(0) || !Walker)return false;
                    Key(EKeys::Two);
                    break;
                case 14:
                {
                    if(!AtDistrict(2))return false;
                    const auto* Well=World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>();
                    if(!Test.TestTrue(TEXT("The real 2 key enters the original four-storey Well at the Level 0 landing"),
                        Well && Well->GetStop()==0 && Well->GetLowerFixtures().GetFixtures().Num()==47))return true;
                    if(!Capture.Ready(Test,*Viewport,TEXT("structures-sp2-arrival"),0))return false;
                    Key(EKeys::Zero);
                    break;
                }
                case 15:
                    if(!AtDistrict(0) || !Walker)return false;
                    Key(EKeys::Five);
                    break;
                case 16:
                {
                    if(!AtDistrict(5))return false;
                    const auto* Run=World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>();
                    if(!Test.TestTrue(TEXT("The real 5 key enters the original Run and selects the authored fixture circuits"),
                        Run && Run->GetScene().IsBuilt() && World->URL.HasOption(TEXT("SP5AuthoredLights")) &&
                        Run->GetScene().GetLamps().GetSlots().Num()==33))return true;
                    if(!Capture.Ready(Test,*Viewport,TEXT("structures-sp5-arrival"),0))return false;
                    Key(EKeys::Zero);
                    break;
                }
                case 17:
                    if(!AtDistrict(0) || !Walker)return false;
                    Key(EKeys::Six);
                    break;
                case 18:
                {
                    if(!AtDistrict(6))return false;
                    const auto* Terrain=World->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>();
                    if (!Test.TestTrue(TEXT("The real 6 key opens the original dry Corridor-to-Dome route"),
                        Terrain && Terrain->HasApproach() && Terrain->GetDome().DryFixtures.Fixtures().Num()==23)) return true;
                    const auto Lamps=Terrain->GetDome().PoolFixtures.Fixtures();
                    const int32 MainRoute=Algo::CountIf(Lamps,[](const auto& Lamp){return Lamp.SourceOrdinal<62;});
                    const int32 Casbah=Algo::CountIf(Lamps,[](const auto& Lamp)
                    {
                        return Lamp.SourceOrdinal>=62 && Lamp.SourceOrdinal<76;
                    });
                    if (!Test.TestTrue(TEXT("The dry main route keeps 22 fittings and adds the 14 original Casbah seats"),
                        MainRoute==22 && Casbah==14 && Lamps.Num()==MainRoute+Casbah)) return true;
                    if(!Capture.Ready(Test,*Viewport,TEXT("structures-sp6-corridor-arrival"),0))return false;
                    Key(EKeys::Zero);
                    break;
                }
                case 19:
                    if(!AtDistrict(0) || !Walker)return false;
                    Key(EKeys::Eight);
                    break;
                case 20:
                {
                    if(!AtDistrict(8))return false;
                    const auto* Kit=World->GetAuthGameMode<AFrontRoomsStructuresKitRowMode>();
                    if(!Test.TestTrue(TEXT("The real 8 key opens the two authored KIT halls with all original fixtures"),
                        Kit && Kit->GetScene().IsBuilt() && Kit->GetLights().GetSlots().Num()==73))return true;
                    if(!Capture.Ready(Test,*Viewport,TEXT("structures-kit-arrival"),0))return false;
                    Key(EKeys::Zero);
                    break;
                }
                default:
                    if(!AtDistrict(0) || !Walker)return false;
                    Test.TestTrue(TEXT("Zero returns from all real destinations to the original south start"),
                        FVector::Dist2D(Walker->GetActorLocation(),Cm(Source::Spawn))<.2);
                    return true;
            }
            ++Stage;
            return false;
        }

    private:
        FrontRoomsViewportAudit::FFrame Capture;

        bool CheckHall(UWorld& World,const AFrontRoomsStructuresHubMode& Hub)
        {
            const auto* Hall=Hub.GetHall();
            if(!Test.TestNotNull(TEXT("Hub's physical hall exists"),Hall))return false;
            TInlineComponentArray<USceneComponent*> Primitives(Hall);
            int32 Shell=0,Spots=0,Cloths=0,Panels=0,Lenses=0,PadCount=0;
            for(auto* Part:Primitives)
            {
                if(Part->ComponentTags.Contains(TEXT("StructuresHubShell")))++Shell;
                if(Part->ComponentTags.Contains(TEXT("StructuresHubL03")))++Spots;
                if(Part->ComponentTags.Contains(TEXT("StructuresHubPlacardText")))++Cloths;
                if(Part->ComponentTags.Contains(TEXT("StructuresHubPlacard")))++Panels;
                if(Part->ComponentTags.Contains(TEXT("StructuresHubTrofferLens")))
                    if(const auto* Batch=Cast<UInstancedStaticMeshComponent>(Part))Lenses+=Batch->GetInstanceCount();
                if(Part->ComponentTags.Contains(TEXT("StructuresHubPad")))++PadCount;
            }
            if(!Test.TestTrue(TEXT("Six solids, forty real L03 lamps and lenses, nine physical pads and eleven readable faces"),
                Shell==6 && Spots==40 && Lenses==40 && PadCount==9 && Panels==11 && Cloths==11))return false;
            for(int32 I=0;I<40;++I)
            {
                const FVector Wanted=Cm(Source::LampMount(I))-FVector(0,0,6.);
                const bool bLightAt=Primitives.ContainsByPredicate([&](const USceneComponent* Part)
                {
                    const auto* Light=Cast<USpotLightComponent>(Part);
                    return Light && Light->GetComponentLocation().Equals(Wanted,.02) && Light->AttenuationRadius==1000.f &&
                        Light->InnerConeAngle==48.f && Light->OuterConeAngle==81.f;
                });
                if(!Test.TestTrue(TEXT("Original 8 by 5 row-major fixture seats and cone settings"),bLightAt))return false;
            }
            for(int32 I=1;I<=9;++I)
            {
                const FVector At=Cm(Source::PadAt(I).at);
                FHitResult Hit;
                if(!Test.TestTrue(TEXT("Each radial pad has its original 2cm walkable box"),
                    World.LineTraceSingleByChannel(Hit,At+FVector(0,0,35.),At-FVector(0,0,10.),ECC_Pawn) &&
                    Hit.GetComponent() && Hit.GetComponent()->ComponentTags.Contains(TEXT("StructuresHubPad")) &&
                    FMath::IsNearlyEqual(Hit.ImpactPoint.Z,2.,.03)))return false;
            }
            const auto Trace=[&](FVector From,FVector To,double AxisCoordinate,int32 Axis)
            {
                FHitResult Hit;
                return World.LineTraceSingleByChannel(Hit,From,To,ECC_Pawn) && Hit.GetComponent() &&
                    Hit.GetComponent()->ComponentTags.Contains(TEXT("StructuresHubShell")) &&
                    FMath::IsNearlyEqual(Hit.ImpactPoint[Axis],AxisCoordinate,.05);
            };
            return Test.TestTrue(TEXT("Real shell traces hit floor, soffit and the four exact inside planes"),
                Trace({300.,0.,150.},{300.,0.,-40.},0.,2) && Trace({300.,0.,150.},{300.,0.,320.},290.,2) &&
                Trace({300.,800.,150.},{-40.,800.,150.},8.,0) && Trace({300.,800.,150.},{1540.,800.,150.},1492.,0) &&
                Trace({300.,0.,150.},{300.,1250.,150.},1192.,1) && Trace({300.,0.,150.},{300.,-1250.,150.},-1192.,1));
        }

        FAutomationTestBase& Test;
        double Deadline;
        int32 Stage=0;
        FVector StartWalk=FVector::ZeroVector;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStructuresHubPlayTest,"FrontRooms.Structures.Hub.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStructuresHubPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FHubClient(*this));
    return true;
}

#endif
