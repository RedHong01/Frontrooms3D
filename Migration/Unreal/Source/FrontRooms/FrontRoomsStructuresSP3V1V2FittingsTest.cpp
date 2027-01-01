#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP3Mode.h"
#include "FrontRoomsStructuresSP3Materials.h"
#include "FrontRoomsViewportAudit.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3V1V2Fixtures.hpp"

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
    namespace Source=frontrooms::migration::sp3_v1_v2;
    FVector Cm(Source::Vector V) { return FVector(V.north,V.east,V.up)*100.; }

    bool UsesAuthorMaterials(const UStaticMeshComponent& Draw,const Source::Asset& Asset)
    {
        TSet<FName> Names;
        for (int32 I=0;I<Draw.GetNumMaterials();++I)
            if (const auto* Mat=Draw.GetMaterial(I))
            {
                // The rebuilt models wear these finishes, and have parts of their own beside them.
                FString Plain=Mat->GetName();
                Plain.RemoveFromEnd(TEXT("_Worn"));
                Names.Add(FName(*Plain));
            }
        const FString Name=UTF8_TO_TCHAR(Asset.name);
        if (Name==TEXT("Kit_OfficeDesk"))
            return Names.Num()>=3 && Names.Contains(TEXT("M_Prop_LaminateBeige")) &&
                Names.Contains(TEXT("M_Prop_SteelBrown")) && Names.Contains(TEXT("M_Prop_SteelPutty"));
        if (Name==TEXT("Kit_TaskChair"))
            return Names.Num()>=3 && Names.Contains(TEXT("M_Prop_PlasticBlack")) &&
                Names.Contains(TEXT("M_Prop_Chrome")) && Names.Contains(TEXT("M_Prop_FabricCubicle"));
        return Names.Num()>=4 && Names.Contains(TEXT("M_Prop_SteelPutty")) && Names.Contains(TEXT("M_Prop_SteelBlack")) &&
            Names.Contains(TEXT("M_Prop_Aluminium")) && Names.Contains(TEXT("M_Prop_Label"));
    }

    class FV1V2FittingsPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FV1V2FittingsPlay(FAutomationTestBase& InTest):Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP3 V1/V2 fittings did not reach authored upper stop %d."),Visit));
                return true;
            }
            auto* View=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=View?View->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsSP3Walker>():nullptr;
            if (!Mode || !Walker || !Player->IsLocalController() || Player->GetViewTarget()!=Walker ||
                !View->Viewport || GFrameCounter<NextFrame || !Walker->GetCharacterMovement()->IsMovingOnGround()) return false;
            if (!bChecked)
            {
                bChecked=true;
                if (!CheckFixtures(*World,*Mode,*Walker)) return true;
            }
            const auto Key=[&](EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    EKeys::RightBracket,Event,FPlatformTime::Cycles64()));
            };
            const auto Advance=[&]()
            {
                Key(IE_Pressed);
                Key(IE_Released);
                NextFrame=GFrameCounter+4;
            };
            if (Mode->GetStop()!=Visit)
            {
                Advance();
                return false;
            }

            const FVector Feet=Walker->GetActorLocation() -
                FVector::UpVector*Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            const FVector Expected=Visit==1?FVector(1070,900,0):FVector(1070,3200,0);
            if (!Test.TestTrue(TEXT("The real walker remains on the authored upper viewing stop"),
                District.InverseTransformPosition(Feet).Equals(Expected,5.))) return true;
            if (!Audit.Ready(Test,*View,Visit==1?TEXT("sp3-v1-lower-furniture"):TEXT("sp3-v2-static-relay"),0,3))
                return false;
            if (Visit==2) return true;
            Visit=2;
            Advance();
            return false;
        }

    private:
        bool CheckFixtures(UWorld& World,const AFrontRoomsStructuresSP3Mode& Mode,const APawn& Walker)
        {
            TArray<const UStaticMeshComponent*> Draws;
            TArray<const UBoxComponent*> Boxes;
            UCapsuleComponent* RelayBody=nullptr;
            USphereComponent* RelayHead=nullptr;
            const UDynamicMeshComponent* RelayDraw=nullptr;
            const FVector RelayFeet=Cm(Source::V2RelayFeet);
            const FVector RelayBodyCentre=RelayFeet+FVector(0.,0.,87.5);
            const FVector RelayHeadCentre=RelayFeet+FVector(0.,0.,190.);
            for (const auto& Ref:Mode.GetDistrict().Components)
            {
                if (const auto* Draw=Cast<UStaticMeshComponent>(Ref.Get()); Draw && Draw->GetStaticMesh() &&
                    Draw->GetRelativeLocation().Z<-300. && Draw->IsRegistered()) Draws.Add(Draw);
                if (const auto* Box=Cast<UBoxComponent>(Ref.Get()); Box && Box->IsRegistered()) Boxes.Add(Box);
                if (auto* Shape=Cast<UCapsuleComponent>(Ref.Get()); Shape &&
                    Shape->GetRelativeLocation().Equals(RelayBodyCentre,.02)) RelayBody=Shape;
                if (auto* Shape=Cast<USphereComponent>(Ref.Get()); Shape &&
                    Shape->GetRelativeLocation().Equals(RelayHeadCentre,.02)) RelayHead=Shape;
                if (const auto* Mesh=Cast<UDynamicMeshComponent>(Ref.Get()); Mesh && Mesh->GetMaterial(0) &&
                    Mesh->GetMaterial(0)->GetPathName()==FrontRoomsStructuresSP3Materials::WitnessMaterial)
                    RelayDraw=Mesh;
            }
            if (!Test.TestTrue(TEXT("V1 lower room owns precisely four furniture draws and V2 owns one stock witness"),
                Draws.Num()==4 && RelayDraw && RelayBody && RelayHead && RelayDraw->GetAttachParent() && RelayDraw->GetMesh())) return false;
            District=RelayDraw->GetAttachParent()->GetComponentTransform();
            const auto Trace=[&](FVector A,FVector B,FHitResult& Hit)
            {
                const FCollisionQueryParams Params(SCENE_QUERY_STAT(SP3V1V2Fittings),false,&Walker);
                return World.LineTraceSingleByChannel(Hit,District.TransformPosition(A),District.TransformPosition(B),
                    ECC_Visibility,Params);
            };

            bool Passed=true;
            for (const auto& Part:Source::V1Furniture)
            {
                const auto& Asset=Source::V1Assets[Part.asset];
                const FTransform Pose(FRotator(0.,Part.yaw,0.),Cm(Part.origin));
                auto* const* Draw=Draws.FindByPredicate([&](const UStaticMeshComponent* Mesh)
                {
                    return Mesh->GetStaticMesh()->GetFName()==FName(UTF8_TO_TCHAR(Asset.importedObject)) &&
                        Mesh->GetRelativeTransform().Equals(Pose,.02);
                });
                Passed &= Test.TestTrue(FString::Printf(TEXT("Lower %hs binds exact authored material slots at the original pose"),Asset.name),
                    Draw && (*Draw)->GetCollisionEnabled()==ECollisionEnabled::NoCollision && UsesAuthorMaterials(**Draw,Asset));
                const auto& Shape=Source::V1Bodies[Asset.firstBox];
                const FVector Centre=Pose.TransformPosition(Cm(Shape.offset));
                auto* const* Box=Boxes.FindByPredicate([&](const UBoxComponent* Object)
                {
                    return Object->GetRelativeLocation().Equals(Centre,.02) &&
                        Object->GetRelativeRotation().Quaternion().Equals(Pose.GetRotation(),.0001) &&
                        (Object->GetUnscaledBoxExtent()*2.).Equals(Cm(Shape.size),.02);
                });
                FHitResult Hit;
                const FVector Above(Centre.X,Centre.Y,5.);
                Passed &= Test.TestTrue(FString::Printf(TEXT("Existing opening admits a ray to the original lower %hs source box"),Asset.name),
                    Box && Trace(Above,Centre,Hit) && Hit.GetComponent()==*Box);
            }
            FHitResult Hit;
            Passed &= Test.TestTrue(TEXT("Original V1 ledge rail still blocks entry to the lower room"),
                Trace({1375.,565.,80.},{1375.,640.,80.},Hit) &&
                District.InverseTransformPosition(Hit.ImpactPoint).Equals(FVector(1375.,589.5,80.),.15));

            const auto* Geometry=RelayDraw->GetMesh();
            const FVector ExpectedFacing=(Cm(Source::V2RelayFacingPoint)-RelayFeet).GetSafeNormal2D();
            const FVector CapturedForward(-1.1920929e-7,-1.00000012,0.);
            const FTransform Pose=RelayDraw->GetRelativeTransform();
            FBox VisibleBounds(ForceInit);
            for (const int32 Index:Geometry->VertexIndicesItr()) VisibleBounds+=Pose.TransformPosition(Geometry->GetVertex(Index));
            Passed &= Test.TestTrue(TEXT("V2 shows the original stock 2.05 m capsule and head facing the source stage"),
                Geometry->VertexCount()==1065 && Geometry->TriangleCount()==1600 &&
                FMath::IsNearlyEqual(VisibleBounds.Min.Z,RelayFeet.Z,.02) &&
                FMath::IsNearlyEqual(VisibleBounds.Max.Z,RelayFeet.Z+205.,.02) &&
                Pose.TransformVectorNoScale(CapturedForward).GetSafeNormal().Equals(ExpectedFacing,.00001) &&
                RelayDraw->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            const auto TapShape=[&](UShapeComponent& Shape,double Distance)
            {
                FHitResult Hit;
                const FVector C=Shape.GetComponentLocation();
                return Shape.LineTraceComponent(Hit,C+FVector(60.,0.,0.),C,FCollisionQueryParams()) &&
                    FMath::IsNearlyEqual(Hit.Distance,Distance,.16);
            };
            Passed &= Test.TestTrue(TEXT("The stock body and head have their own active 30 cm and 15 cm collision"),
                RelayBody->IsCollisionEnabled() && RelayHead->IsCollisionEnabled() &&
                RelayBody->GetUnscaledCapsuleHalfHeight()==87.5f && RelayBody->GetUnscaledCapsuleRadius()==30.f &&
                RelayHead->GetUnscaledSphereRadius()==15.f && TapShape(*RelayBody,30.) && TapShape(*RelayHead,45.));
            return Passed;
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline=FPlatformTime::Seconds()+50.;
        FTransform District=FTransform::Identity;
        uint64 NextFrame=0;
        int32 Visit=1;
        bool bChecked=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3V1V2FittingsTest,"FrontRooms.Structures.SP3.V1V2Fittings.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP3V1V2FittingsTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FV1V2FittingsPlay(*this));
    return true;
}

#endif
