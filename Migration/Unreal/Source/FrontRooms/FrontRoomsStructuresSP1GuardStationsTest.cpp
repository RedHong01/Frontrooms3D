#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsStructuresSP3Materials.h"
#include "FrontRoomsViewportAudit.h"
#include "../../../UnrealCore/FrontRoomsSP1GuardStations.hpp"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsStructuresSP1;
    namespace Fittings=frontrooms::migration::sp1_guard_stations;

    class FSP1GuardStations final : public IAutomationLatentCommand
    {
    public:
        explicit FSP1GuardStations(FAutomationTestBase& InTest,bool bInTestAssets=false)
            :Test(InTest),Deadline(FPlatformTime::Seconds()+(bInTestAssets?75.:45.)),bTestAssets(bInTestAssets) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(TEXT("SP1 guard stations did not present the original arrival and start room."));
                return true;
            }
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsStructuresSP1Walker>():nullptr;
            if (!Mode || !Walker || !Player->IsLocalController() || Player->GetViewTarget()!=Walker ||
                !Client->Viewport || !Walker->GetCharacterMovement()->IsMovingOnGround()) return false;
            if (!bChecked)
            {
                const auto Shell=Mode->GetScene().Shell();
                const auto* Skin=Shell.IsEmpty()?nullptr:Shell[0].Lods[0].Get();
                if (!Skin || !Skin->GetOwner() || !CheckScene(*Skin->GetOwner())) return true;
                Site=Skin->GetOwner();
                bChecked=true;
            }
            if (!bTravelled)
            {
                if (!Test.TestTrue(TEXT("The live lower scene still starts at the original west-deck stop"),
                    Walker->GetStop()==0 && Walker->GetSlideFeet().Equals(ToWorld(Fittings::RelayFacingPoint),4.)))
                    return true;
                if (!Audit.Ready(Test,*Client,TEXT("sp1-guard-hall-arrival"),0,3)) return false;

                const auto Tap=[&](EInputEvent Event)
                {
                    Player->InputKey(FInputKeyEventArgs(Client->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        EKeys::RightBracket,Event,FPlatformTime::Cycles64()));
                };
                Tap(IE_Pressed);
                Tap(IE_Released);
                bTravelled=true;
                return false;
            }
            if (Walker->GetStop()!=1 || !Source::InTub(ToLocal(Walker->GetSlideFeet()))) return false;
            if (!bAimed)
            {
                FVector Eye;
                FRotator View;
                Player->GetPlayerViewPoint(Eye,View);
                Player->SetControlRotation((ToWorld({-2.5f,10.05f,5.70f})-Eye).Rotation());
                bAimed=true;
                if (bTestAssets)
                {
                    Settle=GFrameCounter+4;
                    return false;
                }
            }
            if (!bTestAssets) return Audit.Ready(Test,*Client,TEXT("sp1-dispatcher-start-room"),0,4);
            if (GFrameCounter<Settle) return false;
            if (!Site.IsValid() || !Test.TestTrue(TEXT("Authored upper guard switches through the live gallery input"),
                World->URL.HasOption(TEXT("StructuresGallery")))) return true;
            const bool bToday=FrontRoomsStructuresGallery::AssetsToday(*World);
            if (!bMeasured)
            {
                InitialToday=bToday;
                InitialFeet=Walker->GetSlideFeet();
                InitialAim=Player->GetControlRotation();
                if (!Test.TestTrue(TEXT("The original two ride signal lenses have live drives"),
                    Mode->GetScene().ReadSignal(InitialRed,InitialGreen))) return true;
                bMeasured=true;
            }
            if (bToday!=(Switches==1?!InitialToday:InitialToday)) return false;
            if (!CheckAssets(*Site,bToday)) return true;
            FLinearColor Red,Green;
            if (!Test.TestTrue(TEXT("The same upper view and real slide signal persist across both changes"),
                Walker->GetSlideFeet().Equals(InitialFeet,1.) && Player->GetControlRotation().Equals(InitialAim,.1) &&
                Mode->GetScene().ReadSignal(Red,Green) && Red.Equals(InitialRed) && Green.Equals(InitialGreen))) return true;
            if (Switches<2 && !Audit.Ready(Test,*Client,bToday?TEXT("sp1-guard-upper-today"):TEXT("sp1-guard-upper-new"),0,8))
                return false;
            if (Switches==2) return true;
            for (const auto Event:{IE_Pressed,IE_Released})
                Player->InputKey(FInputKeyEventArgs(Client->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    EKeys::Semicolon,Event,FPlatformTime::Cycles64()));
            ++Switches;
            Settle=GFrameCounter+4;
            return false;
        }

    private:
        bool CheckScene(AActor& Owner)
        {
            TInlineComponentArray<UStaticMeshComponent*> Draws(&Owner);
            TInlineComponentArray<UBoxComponent*> Bodies(&Owner);
            TInlineComponentArray<UCapsuleComponent*> Capsules(&Owner);
            TInlineComponentArray<USphereComponent*> Heads(&Owner);
            TInlineComponentArray<UDynamicMeshComponent*> Dynamic(&Owner);
            bool Passed=true;
            TSet<const UStaticMeshComponent*> Expected;
            for (const auto& Kit:Fittings::Props)
            {
                const FString Name=UTF8_TO_TCHAR(Kit.kit);
                const FString Asset=Name+TEXT("_")+Name+TEXT("_LOD0");
                auto* const* Prop=Draws.FindByPredicate([&](const UStaticMeshComponent* Part)
                {
                    return Part->GetStaticMesh() && Part->GetStaticMesh()->GetName()==Asset &&
                        Part->GetRelativeLocation().Equals(ToWorld(Kit.position),.03);
                });
                if (!Test.TestTrue(FString::Printf(TEXT("%s is the original imported mount without kit collision"),*Name),
                    Prop && (*Prop)->IsRegistered() && (*Prop)->GetRelativeRotation().Equals(View(Kit.yaw,0.f),.01) &&
                    (*Prop)->GetCollisionEnabled()==ECollisionEnabled::NoCollision && (*Prop)->CastShadow==Kit.shadow))
                    return false;
                Expected.Add(*Prop);
                int32 Stills=0;
                for (int32 Slot=0;Slot<(*Prop)->GetNumMaterials();++Slot)
                {
                    const auto* Material=(*Prop)->GetMaterial(Slot);
                    const auto* Authored=(*Prop)->GetStaticMesh()->GetMaterial(Slot);
                    if (Material && Material->GetFName()==TEXT("M_Prop_ScreenCRT_On")) ++Stills;
                    else Passed &= Test.TestTrue(FString::Printf(TEXT("%s retains authored material slot %d"),*Name,Slot),
                        Material && Material==Authored);
                }
                Passed &= Test.TestEqual(FString::Printf(TEXT("%s uses the original still exactly where authored"),*Name),
                    Stills,Kit.useScreenStill?1:0);
            }
            Passed &= Test.TestTrue(TEXT("The dispatcher replaces the separate shelf monitor on the original route"),
                Expected.Num()==5 && !Draws.ContainsByPredicate([](const UStaticMeshComponent* Draw)
                {
                    return Draw->GetStaticMesh() && Draw->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_CRTMonitor_"));
                }));
            Passed &= Test.TestEqual(TEXT("The upper furnishing adds exactly the two original independent blocking shapes"),
                Bodies.FilterByPredicate([](const UBoxComponent* Shape)
                    { return Shape->GetName().StartsWith(TEXT("SP1GuardStationSolid")); }).Num(),2);

            const auto Trace=[&](UPrimitiveComponent& Shape,FVector Offset,double ExpectedDistance)
            {
                FHitResult Hit;
                const FVector Centre=Shape.GetComponentLocation();
                return Shape.LineTraceComponent(Hit,Centre+Offset,Centre,FCollisionQueryParams()) &&
                    FMath::IsNearlyEqual(Hit.Distance,ExpectedDistance,.18);
            };
            for (const auto& Body:Fittings::UpperBodies)
            {
                auto* const* Match=Bodies.FindByPredicate([&](const UBoxComponent* Shape)
                {
                    return Shape->GetRelativeLocation().Equals(ToWorld(Body.centre),.03) &&
                        (Shape->GetUnscaledBoxExtent()*2.).Equals(ToWorld(Body.size),.03);
                });
                Passed &= Test.TestTrue(TEXT("The original stool or shelf physically blocks at its unrotated source top face"),
                    Match && (*Match)->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block &&
                    Trace(**Match,{0.,0.,60.},60.-ToWorld(Body.size).Z*.5));
            }

            const auto* Draw=Dynamic.FindByPredicate([](const UDynamicMeshComponent* Mesh)
            {
                return Mesh->GetMaterial(0) &&
                    Mesh->GetMaterial(0)->GetPathName()==FrontRoomsStructuresSP3Materials::WitnessMaterial;
            });
            const FVector Feet=ToWorld(Fittings::RelayFeet);
            if (!Test.TestTrue(TEXT("The native arrival sightline owns the source Relay render, capsule and head"),
                Draw && (*Draw)->GetMesh() && Capsules.Num()==1 && Heads.Num()==1)) return false;
            const auto* Mesh=(*Draw)->GetMesh();
            const FTransform Pose=(*Draw)->GetRelativeTransform();
            const FVector SourceForward(-1.1920929e-7,-1.00000012,0.);
            Passed &= Test.TestTrue(TEXT("A stock 2.05 m Relay faces the original arrival and retains both original collisions"),
                Mesh->VertexCount()==1065 && Mesh->TriangleCount()==1600 &&
                Pose.TransformVectorNoScale(SourceForward).GetSafeNormal().Equals(
                    (ToWorld(Fittings::RelayFacingPoint)-Feet).GetSafeNormal2D(),.00001) &&
                Capsules[0]->GetRelativeLocation().Equals(Feet+FVector(0.,0.,87.5),.03) &&
                Heads[0]->GetRelativeLocation().Equals(Feet+FVector(0.,0.,190.),.03) &&
                Trace(*Capsules[0],{60.,0.,0.},30.) && Trace(*Heads[0],{60.,0.,0.},45.));
            return Passed;
        }

        bool CheckAssets(AActor& Owner,bool bToday)
        {
            TInlineComponentArray<UPrimitiveComponent*> Parts(&Owner);
            using Fittings::TodayFinish;
            for (const auto& Prop:Fittings::TodayUpper)
            {
                const FString Name(UTF8_TO_TCHAR(Prop.name));
                const auto* Match=Parts.FindByPredicate([&](const UPrimitiveComponent* Entry)
                {
                    return Entry->GetName().StartsWith(Name);
                });
                if (!Test.TestTrue(FString::Printf(TEXT("Source TODAY render-only %s occupies its real prim bounds"),*Name),
                    Match && (*Match)->IsRegistered() && (*Match)->GetVisibleFlag()==bToday &&
                    (*Match)->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    (*Match)->Bounds.Origin.Equals(ToWorld(Prop.centre),.04) &&
                    ((*Match)->Bounds.BoxExtent*2.).Equals(ToWorld(Prop.size),.04))) return false;
                const auto* Material=(*Match)->GetMaterial(0);
                if (!Material) return Test.TestTrue(TEXT("Every original TODAY shape has its source finish"),false);
                if (Prop.finish==TodayFinish::Steel || Prop.finish==TodayFinish::Tile || Prop.finish==TodayFinish::Screen)
                {
                    const FName Expected=Prop.finish==TodayFinish::Steel?TEXT("M_Prop_StainlessSatin"):
                        Prop.finish==TodayFinish::Tile?TEXT("M_Prop_PoolTile_FieldMesh"):TEXT("M_Prop_ScreenCRT_On");
                    if (!Test.TestEqual(TEXT("TODAY binds the original cached surface or CRT still"),Material->GetFName(),Expected))
                        return false;
                }
                else
                {
                    float Roughness=0.f;
                    FLinearColor Color;
                    const auto Expected=FrontRoomsLampLens::LinearPropertyBlockEmission(
                        Prop.finish==TodayFinish::Beige?FLinearColor(.72f,.70f,.63f):FLinearColor(.93f,.93f,.90f));
                    if (!Test.TestTrue(TEXT("TODAY native lit CRT and board have original color and smoothness"),
                        Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Roughness")),Roughness) &&
                        Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("Color")),Color) &&
                        FMath::IsNearlyEqual(Roughness,.7f) && Color.Equals(Expected,.0001f))) return false;
                }
            }
            for (int32 I=0;I<static_cast<int32>(Fittings::Props.size());++I)
            {
                const FString Kit(UTF8_TO_TCHAR(Fittings::Props[I].kit));
                const auto* Part=Parts.FindByPredicate([&](const UPrimitiveComponent* Entry)
                {
                    const auto* Mesh=Cast<UStaticMeshComponent>(Entry);
                    return Mesh && Mesh->GetStaticMesh() &&
                        Mesh->GetStaticMesh()->GetName()==Kit+TEXT("_")+Kit+TEXT("_LOD0");
                });
                const bool bVisible=I>=Fittings::UpperPropCount || !bToday;
                if (!Test.TestTrue(TEXT("Only the original upper imported kit draws follow the selected variant"),
                    Part && (*Part)->GetVisibleFlag()==bVisible)) return false;
            }
            int32 Index=0;
            for (const auto& Body:Fittings::UpperBodies)
            {
                UBoxComponent* Found=nullptr;
                for (auto* Part:Parts)
                    if (auto* Box=Cast<UBoxComponent>(Part);Box &&
                        Box->GetName().StartsWith(TEXT("SP1GuardStationSolid")) &&
                        Box->GetRelativeLocation().Equals(ToWorld(Body.centre),.03))
                    {
                        Found=Box;
                        break;
                    }
                if (Switches==0 && !UpperSolids.IsValidIndex(Index)) UpperSolids.Add(Found);
                if (!Test.TestTrue(TEXT("The exact original blocking stool and shelf survive both variants"),
                    Found && UpperSolids.IsValidIndex(Index) && Found==UpperSolids[Index].Get() &&
                    Found->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block &&
                    (Found->GetUnscaledBoxExtent()*2.).Equals(ToWorld(Body.size),.03))) return false;
                ++Index;
            }
            return true;
        }


        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline;
        const bool bTestAssets;
        TWeakObjectPtr<AActor> Site;
        TArray<TWeakObjectPtr<UBoxComponent>> UpperSolids;
        FVector InitialFeet;
        FRotator InitialAim;
        FLinearColor InitialRed,InitialGreen;
        int32 Switches=0;
        uint64 Settle=0;
        bool InitialToday=false,bMeasured=false;
        bool bChecked=false;
        bool bTravelled=false;
        bool bAimed=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1GuardStationsTest,"FrontRooms.Structures.SP1.GuardStations.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1GuardStationsTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP1GuardStations(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1GuardAssetsTest,"FrontRooms.Structures.SP1.GuardAssets.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1GuardAssetsTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP1GuardStations(*this,true));
    return true;
}

#endif
