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

    class FSP1SpinePlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP1SpinePlay(FAutomationTestBase& Test):Test(Test) {}

        bool Update() override
        {
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsStructuresSP1Walker>():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                if (bWalking && Player && Client->Viewport) Walk(*Player,*Client,IE_Released);
                Test.AddError(FString::Printf(TEXT("SP1 west arch walkthrough timed out at %s."),
                    Walker?*Walker->GetSlideFeet().ToCompactString():TEXT("no walker")));
                return true;
            }
            if (!Mode || !Walker || !Player->IsLocalController() || Player->GetViewTarget()!=Walker ||
                !Client->Viewport || !Walker->GetCharacterMovement()->IsMovingOnGround()) return false;
            const auto Feet=ToLocal(Walker->GetSlideFeet());
            if (!bStarted)
            {
                if (!Test.TestTrue(TEXT("The native support gate starts from the original west arrival"),
                    Walker->GetStop()==0 && FMath::Abs(Feet.x+9.f)<.04f && FMath::Abs(Feet.z-13.5f)<.04f))
                    return true;
                if (!CheckSpine(Mode->GetScene())) return true;
                Player->SetControlRotation(View(180.f,0.f));
                if (!ArrivalFrame.Ready(Test,*Client,TEXT("sp1-spine-west-arch"),0,4)) return false;
                Walk(*Player,*Client,IE_Pressed);
                bStarted=bWalking=true;
                return false;
            }
            if (Feet.z>7.85f) return false;
            if (bWalking)
            {
                Walk(*Player,*Client,IE_Released);
                bWalking=false;
            }
            if (Walker->GetVelocity().Size2D()>4.) return false;
            if (!Test.TestTrue(TEXT("The normal walker passes under the original bay 12 arch on the dry deck"),
                FMath::Abs(Feet.x+9.f)<.1f && FMath::Abs(Feet.y)<.05f &&
                Feet.z>7.f && Feet.z<8.f && Walker->GetStop()==0)) return true;
            Player->SetControlRotation(View(0.f,-9.f));
            return BeyondFrame.Ready(Test,*Client,TEXT("sp1-spine-through-west-arch"),0,4);
        }

    private:
        static void Walk(APlayerController& Player,UGameViewportClient& Client,EInputEvent Event)
        {
            for (const auto& Key:{EKeys::LeftShift,EKeys::Up})
                Player.InputKey(FInputKeyEventArgs(Client.Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Event,FPlatformTime::Cycles64()));
        }

        bool CheckSpine(const FrontRoomsStructuresSP1::FScene& Scene)
        {
            const auto Skin=Scene.Shell();
            const auto* Flume=Skin.IsEmpty()?nullptr:Skin[0].Lods[0].Get();
            if (!Flume || !Flume->GetOwner()) return false;
            TInlineComponentArray<UDynamicMeshComponent*> Parts(Flume->GetOwner());
            const auto Get=[&](const TCHAR* Prefix)
            {
                return Parts.FindByPredicate([&](const UDynamicMeshComponent* Part) { return Part->GetName().StartsWith(Prefix); });
            };
            auto* Draw=Get(TEXT("SP1SpineAuthoredTile"));
            auto* Solid=Get(TEXT("SP1SpineArchCollision"));
            if (!Test.TestTrue(TEXT("The world mounts authored walls and separate collision with the SP1 flume"),
                Draw && Solid && (*Draw)->GetMesh() && (*Solid)->GetMesh())) return false;
            bool Ok=Test.TestTrue(TEXT("The original tiled faces and rubber seats are bound, with separate exact source collision"),
                (*Draw)->GetMesh()->TriangleCount()==69570 && (*Draw)->GetNumMaterials()==11 &&
                (*Draw)->GetMaterial(2) && (*Draw)->GetMaterial(2)->GetFName()==TEXT("M_Prop_Rubber") &&
                (*Draw)->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                (*Solid)->GetMesh()->TriangleCount()==23400 && (*Solid)->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block);
            Ok &= Test.TestEqual(TEXT("The four original low-flume blocks remain separately installed only once"),
                Scene.LowPrisms().Num(),4);
            const auto Blocks=[&](Source::Vec3 A,Source::Vec3 B)
            {
                FHitResult Hit;
                return (*Solid)->LineTraceComponent(Hit,ToWorld(A),ToWorld(B),FCollisionQueryParams(SCENE_QUERY_STAT(SP1Spine),true));
            };
            Ok &= Test.TestTrue(TEXT("The source west arch clears a standing capsule and retains both jambs and the curved head"),
                !Blocks({-9.f,.88f,10.2f},{-9.f,.88f,7.8f}) &&
                Blocks({-7.62f,.88f,10.2f},{-7.62f,.88f,7.8f}) &&
                Blocks({-10.38f,.88f,10.2f},{-10.38f,.88f,7.8f}) &&
                Blocks({-9.f,3.85f,10.2f},{-9.f,3.85f,7.8f}));
            Ok &= Test.TestTrue(TEXT("The source bay 16 sight opening clears the eye but closes beneath its 0.92 m sill"),
                !Blocks({-15.6f,1.5f,13.5f},{-17.4f,1.5f,13.5f}) &&
                Blocks({-15.6f,.5f,13.5f},{-17.4f,.5f,13.5f}) &&
                Blocks({-15.6f,2.7f,13.5f},{-17.4f,2.7f,13.5f}));
            return Ok;
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame ArrivalFrame,BeyondFrame;
        const double Deadline=FPlatformTime::Seconds()+65.;
        bool bStarted=false,bWalking=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1SpinePlayTest,"FrontRooms.Structures.SP1.Spine.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1SpinePlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP1SpinePlay(*this));
    return true;
}

#endif
