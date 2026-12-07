#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsViewportAudit.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsStructuresSP6;

    class FDomeAssetsPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FDomeAssetsPlay(FAutomationTestBase& InTest):Test(InTest) {}

        bool Update() override
        {
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Local=Client?GEngine->GetFirstGamePlayer(Client):nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsStructuresSP6DomeWalker>():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP6 D4 live switch timed out at stop %d after %d toggle(s)."),
                    Walker?Walker->SourceStop():INDEX_NONE,Switches));
                return true;
            }
            if (ViewportPlayer.IsValid() && (!Local || Local->PlayerController!=ViewportPlayer.Get()))
            {
                Test.AddError(TEXT("Semicolon replaced the actual gallery viewport controller."));
                return true;
            }
            if (!Walker || !Mode || !Local || Local->PlayerController!=Player || !Client->Viewport ||
                !Walker->GetCharacterMovement()->IsMovingOnGround() || GFrameCounter<NextFrame) return false;
            ViewportPlayer=Player;
            if (!Test.TestTrue(TEXT("Real SP6 gallery uses the production terrain mode and gallery input"),
                Mode->HasApproach() && World->URL.HasOption(TEXT("StructuresGallery")))) return true;
            const auto Tap=[&](const FKey& Key)
            {
                for (auto Event:{IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Client->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        Key,Event,FPlatformTime::Cycles64()));
                NextFrame=GFrameCounter+4;
            };
            if (!bAimed)
            {
                if (Walker->SourceStop()!=6)
                {
                    Tap(EKeys::RightBracket);
                    return false;
                }
                FVector Eye;
                FRotator View;
                Player->GetPlayerViewPoint(Eye,View);
                Player->SetControlRotation((ToWorld({1.5f,5.65f,43.5f})-Eye).Rotation());
                bAimed=true;
                NextFrame=GFrameCounter+4;
                return false;
            }
            const bool bToday=FrontRoomsStructuresGallery::AssetsToday(*World);
            const auto& Scene=Mode->GetDome();
            if (!bMeasured)
            {
                FirstToday=bToday;
                Feet=Walker->Feet();
                Facing=Player->GetControlRotation();
                OriginalContact=Scene.Vault.SlabContact;
                OriginalBlockers=Scene.RelayBlockers;
                bMeasured=true;
            }
            if (bToday!=(Switches==1?!FirstToday:FirstToday)) return false;
            if (!CheckVariants(*World,*Walker,Scene,bToday) || !CheckSpiral(*World,*Walker,Scene,bToday) ||
                !Test.TestTrue(TEXT("D4 changes retain the original camera, supported dry feet and Relay-only gates"),
                    ToLocal(Feet).y<-.1f && Feet.Equals(Walker->Feet(),1.) && Player->GetControlRotation().Equals(Facing,.1) &&
                    Scene.RelayBlockers==OriginalBlockers && Walker->SourceStop()==6)) return true;
            if (Switches<2 && !Audit.Ready(Test,*Client,bToday?TEXT("sp6-d4-vault-today"):TEXT("sp6-d4-vault-new"),0,8))
                return false;
            if (Switches==2) return true;
            ++Switches;
            Tap(EKeys::Semicolon);
            return false;
        }

    private:
        bool CheckVariants(UWorld& World,const AFrontRoomsStructuresSP6DomeWalker& Walker,const FrontRoomsStructuresSP6::FScene& Scene,bool bToday)
        {
            const auto& Art=Scene.Vault;
            const auto* New=Art.Draw.Get();
            const auto* Old=Art.TodayDraw.Get();
            const auto* Contact=Art.SlabContact.Get();
            if (!Test.TestTrue(TEXT("The D4 shell and oculus switch appearance with one unchanged collision component"),
                New && Old && Contact && Contact==OriginalContact.Get() && !Contact->GetVisibleFlag() &&
                New->IsRegistered() && New->GetVisibleFlag()!=bToday && New->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Old->IsRegistered() && Old->GetVisibleFlag()==bToday && Old->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Old->GetMesh() && Old->GetMesh()->TriangleCount()==1912 && New->GetMesh() && New->GetMesh()->TriangleCount()==12854))
                return false;
            const auto Trace=[&](double Radius,double Angle,FHitResult& Hit)
            {
                const FVector Start((42.+Radius*FMath::Sin(Angle))*100.,(3.+Radius*FMath::Cos(Angle))*100.,800.);
                return World.LineTraceSingleByChannel(Hit,Start,FVector(Start.X,Start.Y,320.),ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(SP6D4VaultLive),false,&Walker));
            };
            FHitResult Slab,Hole;
            const double MidWedge=6.5*(2.*UE_DOUBLE_PI/48.);
            return Test.TestTrue(TEXT("Actual D4 tile-ring support and the non-solid centre stay the same with either shell"),
                Trace(6.2,MidWedge,Slab) && Slab.GetComponent()==Contact &&
                FMath::IsNearlyEqual(Slab.ImpactPoint.Z,376.,.02) && !Trace(0.,0.,Hole));
        }

        bool CheckSpiral(UWorld& World,const AFrontRoomsStructuresSP6DomeWalker& Walker,const FrontRoomsStructuresSP6::FScene& Scene,bool bToday)
        {
            const auto* New=Scene.Spiral.NewDraw.Get();
            const auto* Old=Scene.Spiral.TodayDraw.Get();
            if (!Test.TestTrue(TEXT("The same semicolon switches the original B4-M tread and ribbon draw"),
                New && New->GetVisibleFlag()!=bToday && New->GetMesh() && New->GetMesh()->TriangleCount()==7060 &&
                Old && Old->GetVisibleFlag()==bToday && Old->GetMesh() && Old->GetMesh()->TriangleCount()==1496 &&
                New->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Old->GetCollisionEnabled()==ECollisionEnabled::NoCollision)) return false;

            const auto Plan=Source::Build(false);
            int32 Supported=0;
            for (const auto& T:Plan.treads)
            {
                const auto Foot=Source::Polar(Source::SpiralAxis,1.45f,(T.a+T.b)*.5f,T.top);
                FHitResult Hit;
                if (!World.LineTraceSingleByChannel(Hit,ToWorld(Foot+Source::Up*.12f),ToWorld(Foot-Source::Up*.12f),
                    ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(SP6SpiralAssetsLive),false,&Walker))) continue;
                auto* Component=Hit.GetComponent();
                if (!Component || !Component->GetName().StartsWith(TEXT("B4MWalkTop")) ||
                    FMath::Abs(ToLocal(Hit.ImpactPoint).y-T.top)>=.02f) continue;
                if (!OriginalRamp.IsValid()) OriginalRamp=Component;
                if (Component==OriginalRamp.Get()) ++Supported;
            }
            return Test.TestEqual(TEXT("One unchanged B4-M slope supports all 17 tread centres through both real toggles"),Supported,17);
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline=FPlatformTime::Seconds()+75.;
        TWeakObjectPtr<APlayerController> ViewportPlayer;
        TWeakObjectPtr<UDynamicMeshComponent> OriginalContact;
        TWeakObjectPtr<UPrimitiveComponent> OriginalRamp;
        TArray<TWeakObjectPtr<UBoxComponent>> OriginalBlockers;
        FVector Feet;
        FRotator Facing;
        int32 Switches=0;
        uint64 NextFrame=0;
        bool bAimed=false,bMeasured=false,FirstToday=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP6DomeAssetsPlay,"FrontRooms.Structures.SP6.DomeAssets.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FSP6DomeAssetsPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDomeAssetsPlay(*this));
    return true;
}

#endif
