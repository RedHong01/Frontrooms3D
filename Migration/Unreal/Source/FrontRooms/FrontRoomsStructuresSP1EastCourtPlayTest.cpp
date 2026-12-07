#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsViewportAudit.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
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

    class FSP1EastCourtPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP1EastCourtPlay(FAutomationTestBase& Test):Test(Test) {}

        bool Update() override
        {
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsStructuresSP1Walker>():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                if (bWalking && Player && Client->Viewport) Stop(*Player,*Client);
                Test.AddError(FString::Printf(TEXT("SP1 east court timed out at stop %d, waypoint %d (%s)."),
                    Walker?Walker->GetStop():-1,Next,Walker?*Walker->GetSlideFeet().ToCompactString():TEXT("no walker")));
                return true;
            }
            if (!Mode || !Walker || !Player->IsLocalController() || Player->GetViewTarget()!=Walker ||
                !Client->Viewport) return false;
            const bool bGrounded=Walker->GetCharacterMovement()->IsMovingOnGround();
            if (!bSceneChecked)
            {
                if (!bGrounded) return false;
                if (!Test.TestEqual(TEXT("SP1 starts at the authored lower arrival"),Walker->GetStop(),0) ||
                    !CheckInstalled(Mode->GetScene())) return true;
                bSceneChecked=true;
            }
            if (!bEastStarted)
            {
                if (!bGrounded) return false;
                if (Walker->GetStop()<2)
                {
                    RequestNextStop(*Player,*Client,Walker->GetStop());
                    return false;
                }
                if (!Test.TestTrue(TEXT("The real stop control starts the east walk from the original pool edge"),
                    Walker->GetStop()==2 && Walker->GetSlideFeet().Equals(ToWorld(Source::Stops()[2].floor),5.))) return true;
                bEastStarted=true;
            }
            while (Next<UE_ARRAY_COUNT(EastPoints))
            {
                if (!GoTo(*Walker,*Player,*Client,ToWorld(EastPoints[Next]))) return false;
                ++Next;
            }
            if (!bSouthFinished)
            {
                Stop(*Player,*Client);
                if (!bGrounded || Walker->GetVelocity().Size2D()>4.) return false;
                if (!Test.TestTrue(TEXT("The native walker reaches the 2.4 m south rim via the original east stair arm"),
                    Walker->GetSlideFeet().Equals(ToWorld(EastPoints[UE_ARRAY_COUNT(EastPoints)-1]),30.)))
                    return true;
                Player->SetControlRotation(View(-12.f,8.f));
                if (!South.Ready(Test,*Client,TEXT("sp1-east-court-south-rim"),0,4)) return false;
                bSouthFinished=true;
                RequestNextStop(*Player,*Client,Walker->GetStop());
                return false;
            }
            if (Walker->GetStop()!=3) return false;
            if (!bNorthStarted)
            {
                if (!bGrounded) return false;
                if (!Test.TestTrue(TEXT("Original stop 3 physically grounds on the authored north T4 rim"),
                    Walker->GetSlideFeet().Equals(ToWorld(Source::Stops()[3].floor),5.))) return true;
                if (!North.Ready(Test,*Client,TEXT("sp1-east-court-original-stop3"),0,4)) return false;
                bNorthStarted=true;
            }
            const FVector NorthWalk=ToWorld({9.83f,2.4f,20.2f});
            if (!bNorthStopping)
            {
                if (!GoTo(*Walker,*Player,*Client,NorthWalk)) return false;
                bNorthStopping=true;
                Stop(*Player,*Client);
            }
            if (!bGrounded || Walker->GetVelocity().Size2D()>4.) return false;
            return Test.TestTrue(TEXT("Normal walking movement stays supported along the north rim without using the basin"),
                Walker->GetSlideFeet().Equals(NorthWalk,22.));
        }

    private:
        static void Input(APlayerController& Player,UGameViewportClient& Client,const FKey& Key,EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Client.Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Event,
                FPlatformTime::Cycles64()));
        }

        void RequestNextStop(APlayerController& Player,UGameViewportClient& Client,int32 From)
        {
            if (RequestedFrom==From) return;
            RequestedFrom=From;
            Input(Player,Client,EKeys::RightBracket,IE_Pressed);
            Input(Player,Client,EKeys::RightBracket,IE_Released);
        }

        bool GoTo(AFrontRoomsStructuresSP1Walker& Walker,APlayerController& Player,UGameViewportClient& Client,
            FVector Target)
        {
            const FVector Difference=Target-Walker.GetSlideFeet();
            if (Difference.Size2D()<13. && FMath::Abs(Difference.Z)<16.) return true;
            Player.SetControlRotation(Difference.GetSafeNormal2D().Rotation());
            if (!bWalking)
            {
                Input(Player,Client,EKeys::LeftShift,IE_Pressed);
                Input(Player,Client,EKeys::Up,IE_Pressed);
                bWalking=true;
            }
            return false;
        }

        void Stop(APlayerController& Player,UGameViewportClient& Client)
        {
            if (!bWalking) return;
            Input(Player,Client,EKeys::Up,IE_Released);
            Input(Player,Client,EKeys::LeftShift,IE_Released);
            bWalking=false;
        }

        bool CheckInstalled(const FrontRoomsStructuresSP1::FScene& Scene)
        {
            const auto Shell=Scene.Shell();
            const auto* Shared=Shell.IsEmpty()?nullptr:Shell[0].Lods[0].Get();
            if (!Test.TestTrue(TEXT("The real SP1 district is mounted"),Shared && Shared->GetOwner())) return false;
            TInlineComponentArray<UDynamicMeshComponent*> Parts(Shared->GetOwner());
            const auto Find=[&](const TCHAR* Prefix)
            {
                return Parts.FindByPredicate([&](const UDynamicMeshComponent* Part)
                    { return Part->GetName().StartsWith(Prefix); });
            };
            const auto* Draw=Find(TEXT("SP1EastCourtAuthoredTile"));
            const auto* Solid=Find(TEXT("SP1EastCourtDryCollision"));
            if (!Test.TestTrue(TEXT("The original court mesh and dry collider are mounted independently"),
                Draw && Solid && (*Draw)->GetMesh() && (*Solid)->GetMesh())) return false;
            bool Ok=Test.TestTrue(TEXT("The source tiled court, stair nosings and dry weir moulding use their native assets"),
                (*Draw)->GetMesh()->TriangleCount()==3070 && (*Draw)->GetNumMaterials()==4 &&
                (*Draw)->GetMaterial(0) && (*Draw)->GetMaterial(0)->GetFName()==TEXT("M_Prop_PoolTile_WeirLip") &&
                (*Draw)->GetMaterial(1) && (*Draw)->GetMaterial(1)->GetFName()==TEXT("M_Prop_PoolTile_Nosing") &&
                (*Draw)->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                (*Solid)->GetMesh()->TriangleCount()==180 && (*Solid)->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);
            const auto Hit=[&](Source::Vec3 Start,Source::Vec3 End,FHitResult& Result)
            {
                return (*Solid)->LineTraceComponent(Result,ToWorld(Start),ToWorld(End),
                    FCollisionQueryParams(SCENE_QUERY_STAT(SP1EastCourt),true));
            };
            const auto Floor=[&](Source::Vec3 Sample)
            {
                FHitResult Result;
                return Hit({Sample.x,Sample.y+.07f,Sample.z},{Sample.x,Sample.y-.07f,Sample.z},Result) &&
                    FMath::IsNearlyEqual(Result.ImpactPoint.Z,Sample.y*100.,.7);
            };
            Ok &= Test.TestTrue(TEXT("Both T4 rims retain +2.4 m and the intervening bed stays at +2.12 m"),
                Floor({9.2f,2.4f,17.2f}) && Floor({9.2f,2.12f,18.75f}) &&
                Floor(Source::Stops()[3].floor) && Floor({7.58f,2.3f,18.75f}));
            int32 Ramps=0;
            for (const auto Sample:RampMidpoints) if (Floor(Sample)) ++Ramps;
            Ok &= Test.TestEqual(TEXT("All five original 0.6 m step runs have continuous sloped collision"),Ramps,5);
            int32 Guards=0;
            for (const auto Sample:GuardMidpoints)
            {
                FHitResult Result;
                if (Hit({7.35f,Sample.y,Sample.z},{7.91f,Sample.y,Sample.z},Result)) ++Guards;
            }
            Ok &= Test.TestEqual(TEXT("Each of the three original west-edge tiled guards blocks at torso height"),Guards,3);
            return Ok;
        }

        static constexpr Source::Vec3 EastPoints[]={{6.18f,0.f,10.75f},{9.75f,.6f,10.75f},
            {9.75f,1.2f,12.32f},{9.75f,1.8f,14.12f},{9.75f,2.4f,17.f}};
        static constexpr Source::Vec3 RampMidpoints[]={{9.f,.3f,8.4f},{6.9f,.3f,10.75f},
            {9.75f,.9f,11.4f},{9.75f,1.5f,13.2f},{9.75f,2.1f,15.6f}};
        static constexpr Source::Vec3 GuardMidpoints[]={{7.6f,1.8f,12.9f},
            {7.6f,2.4f,15.f},{7.6f,3.f,17.1f}};

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame South,North;
        const double Deadline=FPlatformTime::Seconds()+75.;
        int32 Next=0,RequestedFrom=INDEX_NONE;
        bool bSceneChecked=false,bEastStarted=false,bWalking=false,bSouthFinished=false;
        bool bNorthStarted=false,bNorthStopping=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1EastCourtPlayTest,"FrontRooms.Structures.SP1.EastCourt.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1EastCourtPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP1EastCourtPlay(*this));
    return true;
}

#endif
