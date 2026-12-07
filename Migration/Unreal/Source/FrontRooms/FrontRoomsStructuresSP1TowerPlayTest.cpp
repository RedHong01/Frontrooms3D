#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsViewportAudit.h"

#include "Components/DynamicMeshComponent.h"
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

    FVector Tower(double Radius,double Angle,double Height=0.)
    {
        const double Rad=FMath::DegreesToRadians(Angle);
        return ToWorld(Source::TowerCentre)+FVector(Radius*FMath::Sin(Rad),Radius*FMath::Cos(Rad),Height)*100.;
    }

    class FSP1TowerPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP1TowerPlay(FAutomationTestBase& InTest):Test(InTest) {}

        bool Update() override
        {
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsStructuresSP1Walker>():nullptr;
            const double Now=FPlatformTime::Seconds();
            if (Now>Deadline)
            {
                if (Player && Client->Viewport && bWalking) WalkInput(*Player,*Client,IE_Released);
                Test.AddError(FString::Printf(TEXT("SP1 tower route timed out at waypoint %d (%s), highest foot %.2f cm."),
                    Next,Walker?*Walker->GetSlideFeet().ToCompactString():TEXT("no walker"),Highest));
                return true;
            }
            if (!Mode || !Walker || !Player->IsLocalController() || Player->GetViewTarget()!=Walker ||
                !Client->Viewport) return false;
            const bool bGrounded=Walker->GetCharacterMovement()->IsMovingOnGround();
            if (Path.IsEmpty() && !bGrounded) return false;
            if (!bSelectedStop)
            {
                if (!Test.TestTrue(TEXT("Original SP1 west deck arrival starts this traversal"),
                    Walker->GetStop()==0 && Walker->GetSlideFeet().Equals(ToWorld(Source::Stops()[0].floor),5.)))
                    return true;
                if (!CheckInstalled(Mode->GetScene())) return true;
                for (auto Event:{IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Client->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        EKeys::LeftBracket,Event,FPlatformTime::Cycles64()));
                bSelectedStop=true;
                return false;
            }
            if (Walker->GetStop()!=4) return false;
            if (Path.IsEmpty())
            {
                if (!Test.TestTrue(TEXT("The original bracket control returns the actual walker to tower stop 4"),
                    Walker->GetSlideFeet().Equals(ToWorld(Source::Stops()[4].floor),6.))) return true;
                if (!Audit.Ready(Test,*Client,TEXT("sp1-tower-stop4-original-entrance"),0,4)) return false;
                Path.Add(Tower(2.12,45.));
                Path.Add(Tower(.97,45.));
                // A fixed foot route down the middle of the authored .26–1.49 m ramp, clear of the rail.
                // It goes a complete four turns without changing the pawn's transform or disabling collision.
                for (int32 Angle=55;Angle<1495;Angle+=10) Path.Add(Tower(.97,Angle,(Angle-55)*.1875/30.));
                Path.Add(Tower(.97,1495.,9.));
                Path.Add(Tower(1.37,55.,9.));
                Path.Add(Tower(2.12,55.,9.));
                return false;
            }
            Highest=FMath::Max(Highest,Walker->GetSlideFeet().Z);
            if (Next>=Path.Num())
            {
                if (bWalking)
                {
                    WalkInput(*Player,*Client,IE_Released);
                    bWalking=false;
                }
                if (!bGrounded || Walker->GetVelocity().Size2D()>4.) return false;
                const auto Feet=Walker->GetSlideFeet();
                if (!Test.TestTrue(TEXT("The normal walker entered through the actual floor arch, climbed all four turns and stepped onto the +9 m gallery"),
                    ClosestInside<105. && FMath::IsNearlyEqual(Feet.Z,900.,4.) &&
                    Feet.Equals(Tower(2.12,55.,9.),15.)))
                    return true;
                return Audit.Ready(Test,*Client,TEXT("sp1-tower-walked-upper-exit"),1,4);
            }
            const FVector Feet=Walker->GetSlideFeet();
            ClosestInside=FMath::Min(ClosestInside,FVector::Dist2D(Feet,Tower(0.,0.)));
            const FVector Toward=Path[Next]-Feet;
            if (Toward.Size2D()<9. && FMath::Abs(Toward.Z)<30.)
            {
                ++Next;
                return false;
            }
            Player->SetControlRotation(Toward.GetSafeNormal2D().Rotation());
            if (!bWalking)
            {
                WalkInput(*Player,*Client,IE_Pressed);
                bWalking=true;
            }
            return false;
        }

    private:
        static void WalkInput(APlayerController& Player,UGameViewportClient& Client,EInputEvent Event)
        {
            for (const FKey& Key:{EKeys::LeftShift,EKeys::Up})
                Player.InputKey(FInputKeyEventArgs(Client.Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,Event,FPlatformTime::Cycles64()));
        }

        bool CheckInstalled(const FrontRoomsStructuresSP1::FScene& Scene)
        {
            const auto Shell=Scene.Shell();
            const auto* Primitive=Shell.IsEmpty()?nullptr:Shell[0].Lods[0].Get();
            if (!Primitive || !Primitive->GetOwner())
                return Test.TestTrue(TEXT("The authored flume scene also owns the dry tower"),false);
            TInlineComponentArray<UDynamicMeshComponent*> Parts(Primitive->GetOwner());
            const auto Draw=Parts.FindByPredicate([](const UDynamicMeshComponent* Part)
                { return Part->GetName().StartsWith(TEXT("SP1TowerAuthoredTile")); });
            const auto Solid=Parts.FindByPredicate([](const UDynamicMeshComponent* Part)
                { return Part->GetName().StartsWith(TEXT("SP1TowerWalkAndWalls")); });
            if (!Draw || !Solid || !(*Draw)->GetMesh() || !(*Solid)->GetMesh())
                return Test.TestTrue(TEXT("The mounted tower contributes its own dry art and real Chaos geometry"),false);
            bool Ok=Test.TestTrue(TEXT("The source tower triangle roles use the actual tile, mosaic, nosing and stainless surfaces"),
                (*Draw)->GetMesh()->TriangleCount()==14504 && (*Draw)->GetNumMaterials()==6 &&
                (*Draw)->GetMaterial(1) && (*Draw)->GetMaterial(1)->GetFName()==TEXT("M_Prop_PoolTile_Field75Mesh") &&
                (*Draw)->GetMaterial(2) && (*Draw)->GetMaterial(2)->GetFName()==TEXT("M_Prop_PoolTile_MosaicMesh") &&
                (*Draw)->GetMaterial(3) && (*Draw)->GetMaterial(3)->GetFName()==TEXT("M_Prop_PoolTile_Nosing") &&
                (*Draw)->GetMaterial(4) && (*Draw)->GetMaterial(4)->GetFName()==TEXT("M_Prop_StainlessSatin") &&
                (*Draw)->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                (*Solid)->GetMesh()->TriangleCount()==4728 && (*Solid)->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);
            TInlineComponentArray<UStaticMeshComponent*> Kits(Primitive->GetOwner());
            Ok &= Test.TestEqual(TEXT("All five real wall rail brackets render independently of the walk collision"),
                Kits.FilterByPredicate([](const UStaticMeshComponent* Part)
                {
                    return Part->GetName().StartsWith(TEXT("SP1TowerRailBracket")) &&
                        Part->GetStaticMesh() && Part->GetStaticMesh()->GetName()==TEXT("Kit_RailBracket_Wall_Kit_RailBracket_Wall_LOD0") &&
                        Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
                }).Num(),5);

            const FCollisionQueryParams Params(SCENE_QUERY_STAT(SP1Tower),true);
            FHitResult Hit;
            Ok &= Test.TestFalse(TEXT("The original 45 degree floor entrance is open"),
                (*Solid)->LineTraceComponent(Hit,Tower(2.2,45.,1.),Tower(.95,45.,1.),Params));
            Ok &= Test.TestTrue(TEXT("The ring closes on either side of that arch"),
                (*Solid)->LineTraceComponent(Hit,Tower(2.2,0.,1.),Tower(.95,0.,1.),Params) &&
                (*Solid)->LineTraceComponent(Hit,Tower(2.2,90.,1.),Tower(.95,90.,1.),Params));
            int32 Matched=0;
            for (int32 I=0;I<48;++I)
            {
                const double Angle=85.+30.*I;
                const double Height=.1875*(I+1);
                Hit.Reset();
                if ((*Solid)->LineTraceComponent(Hit,Tower(.97,Angle,Height+.08),Tower(.97,Angle,Height-.08),Params) &&
                    FMath::IsNearlyEqual(Hit.ImpactPoint.Z,Height*100.,.5)) ++Matched;
            }
            Ok &= Test.TestEqual(TEXT("All 48 source nose heights, including the top landing, have blocking walking surface"),Matched,48);
            return Ok;
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        TArray<FVector> Path;
        int32 Next=0;
        bool bSelectedStop=false;
        bool bWalking=false;
        double Highest=0.;
        double ClosestInside=DBL_MAX;
        const double Deadline=FPlatformTime::Seconds()+85.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1TowerPlayTest,"FrontRooms.Structures.SP1.Tower.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1TowerPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP1TowerPlay(*this));
    return true;
}

#endif
