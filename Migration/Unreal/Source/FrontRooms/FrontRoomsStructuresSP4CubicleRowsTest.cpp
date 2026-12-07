#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP4Mode.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP4PitCubicles.hpp"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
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
    namespace Source=frontrooms::structures::sp4;
    namespace Layout=Source::pit_cubicles;

    FVector Cm(Source::V P) { return FVector(P.z,P.x,P.y)*100.; }

    class FSP4CubicleRowsPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP4CubicleRowsPlay(FAutomationTestBase& InTest) : Test(InTest) {}
        ~FSP4CubicleRowsPlay() override
        {
            if (bHoldingWalk && Local.IsValid() && Viewport.IsValid() && Viewport->Viewport)
                Key(EKeys::W,IE_Released);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>=Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP4 panel rows timed out at source stop %d (walking=%d)."),GoTo,bHoldingWalk));
                return true;
            }
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP4Mode>():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsSP4Walker>():nullptr;
            if (!Mode || !Walker || !Player->IsLocalController() || Player->GetViewTarget()!=Walker ||
                !Client->Viewport || GFrameCounter<NextFrame) return false;
            Local=Player;
            Viewport=Client;
            if (!bCheckedArt)
            {
                if (!Test.TestTrue(TEXT("Live Office scene mounts all original row panels and their source box bodies"),
                    ValidateScene(*World,*Mode,*Walker))) return true;
                bCheckedArt=true;
            }
            const auto* Movement=Walker->GetCharacterMovement();
            const FVector Feet=Walker->GetActorLocation()-FVector(0.,0.,Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
            if (bHoldingWalk)
            {
                const FVector Along=GoTo==7?FVector::YAxisVector:FVector::XAxisVector;
                if (FVector::DotProduct(Feet-StartFeet,Along)<275.) return false;
                Key(EKeys::W,IE_Released);
                bHoldingWalk=false;
                const FVector Position=(Feet-Cm(Source::Site))*.01;
                const double ExpectedHeight=GoTo==7?FMath::Clamp((Position.Y-18.)/9.,0.,1.)*.3:3.9;
                if (!Test.TestTrue(FString::Printf(TEXT("Real keyboard W clears the original panels at SP4 stop %d"),GoTo),
                    Movement->IsMovingOnGround() && Movement->CurrentFloor.bWalkableFloor &&
                    FMath::Abs(Position.Z-ExpectedHeight)<.045)) return true;
                if (GoTo==9) return true;
                GoTo=9;
            }
            if (!Movement->IsMovingOnGround()) return false;
            if (Mode->GetStop()!=GoTo)
            {
                Key(EKeys::RightBracket,IE_Pressed);
                Key(EKeys::RightBracket,IE_Released);
                NextFrame=GFrameCounter+4;
                return false;
            }
            StartFeet=Feet;
            Player->SetControlRotation(FRotator(0.,GoTo==7?90.:0.,0.));
            Key(EKeys::W,IE_Pressed);
            bHoldingWalk=true;
            return false;
        }

    private:
        void Key(const FKey& Input,EInputEvent Action)
        {
            Local->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                Input,Action,FPlatformTime::Cycles64()));
        }

        bool ValidateScene(const UWorld& World,const AFrontRoomsStructuresSP4Mode& Mode,const AFrontRoomsSP4Walker& Walker)
        {
            const UInstancedStaticMeshComponent* Panels=nullptr;
            TArray<const UBoxComponent*> Bodies;
            for (const auto& Part:Mode.GetScene().Components)
            {
                if (const auto* Mesh=Cast<UInstancedStaticMeshComponent>(Part.Get());
                    Mesh && Mesh->GetStaticMesh() && Mesh->GetInstanceCount()==13 &&
                    Mesh->GetStaticMesh()->GetFName()==TEXT("Kit_CubiclePanel_Kit_CubiclePanel_LOD0"))
                    Panels=Mesh;
                if (const auto* Body=Cast<UBoxComponent>(Part.Get())) Bodies.Add(Body);
            }
            if (!Panels || !Panels->IsRegistered() || Panels->GetCollisionEnabled()!=ECollisionEnabled::NoCollision)
                return false;
            TSet<FName> Finishes;
            for (int32 I=0;I<Panels->GetNumMaterials();++I)
                if (const auto* Material=Panels->GetMaterial(I)) Finishes.Add(Material->GetFName());
            if (Finishes.Num()!=3 || !Finishes.Contains(TEXT("M_Prop_FabricCubicle")) ||
                !Finishes.Contains(TEXT("M_Prop_PlasticBlack")) || !Finishes.Contains(TEXT("M_Prop_SteelPutty"))) return false;
            const FCollisionQueryParams Params(SCENE_QUERY_STAT(SP4SourceRows),false,&Walker);
            const auto Trace=[&](Source::V From,Source::V To)
            {
                FHitResult Hit;
                World.LineTraceSingleByChannel(Hit,Cm(Source::Site+From),Cm(Source::Site+To),ECC_Pawn,Params);
                return Hit.GetComponent();
            };
            int32 Index=0;
            bool bExact=true;
            Layout::BuildPanelRows([&](const Layout::Placement& Part)
            {
                FTransform Transform;
                bExact &= Test.TestTrue(FString::Printf(TEXT("Original row panel %02d uses its real ground pivot and heading"),Index),
                    Panels->GetInstanceTransform(Index,Transform,false) &&
                    Transform.GetLocation().Equals(Cm(Part.foot),.02) &&
                    Transform.GetRotation().Equals(FRotator(0.,Part.yaw,0.).Quaternion(),.00001) &&
                    Transform.GetScale3D().Equals(FVector::OneVector));
                const Source::V Start=Part.bodyCentre+Part.bodyForward*.30f;
                const Source::V End=Part.bodyCentre-Part.bodyForward*.30f;
                const auto* Body=Cast<UBoxComponent>(Trace(Start,End));
                constexpr Source::V Above{0.f,.84f,0.f};
                bExact &= Test.TestTrue(FString::Printf(TEXT("Pawn trace sees source panel box %02d and clears above cap"),Index),
                    Body && Bodies.Contains(Body) && Body->IsRegistered() &&
                    Body->GetRelativeLocation().Equals(Cm(Part.bodyCentre),.02) &&
                    (Body->GetUnscaledBoxExtent()*2.).Equals(Cm(Part.bodySize),.02) &&
                    !Trace(Start+Above,End+Above));
                ++Index;
            });
            return bExact;
        }

        FAutomationTestBase& Test;
        const double Deadline=FPlatformTime::Seconds()+55.;
        TWeakObjectPtr<APlayerController> Local;
        TWeakObjectPtr<UGameViewportClient> Viewport;
        FVector StartFeet;
        uint64 NextFrame=0;
        int32 GoTo=7;
        bool bCheckedArt=false;
        bool bHoldingWalk=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP4CubicleRowsTest,"FrontRooms.Structures.SP4.CubicleRows.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FSP4CubicleRowsTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP4CubicleRowsPlay(*this));
    return true;
}

#endif
