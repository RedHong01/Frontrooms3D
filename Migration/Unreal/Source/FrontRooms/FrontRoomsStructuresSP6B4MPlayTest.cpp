#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsViewportAudit.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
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
    using namespace FrontRoomsStructuresSP6;

    class FB4MSpiralPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FB4MSpiralPlay(FAutomationTestBase& InTest):Test(InTest) {}

        bool Update() override
        {
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsStructuresSP6DomeWalker>():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                if (Player && Client->Viewport && bWalking) Walk(*Player,*Client,IE_Released);
                Test.AddError(FString::Printf(TEXT("B4-M did not reach waypoint %d from the source deck, feet %s."),
                    Next,Walker?*Walker->Feet().ToCompactString():TEXT("no walker")));
                return true;
            }
            if (!Mode || !Walker || !Client->Viewport || !Player->IsLocalController() || Player->GetViewTarget()!=Walker)
                return false;
            const bool bGrounded=Walker->GetCharacterMovement()->IsMovingOnGround();
            if (!bChecked)
            {
                if (!bGrounded) return false;
                bToday=FrontRoomsStructuresGallery::AssetsToday(*World);
                if (!Test.TestFalse(TEXT("The original B4-M walk starts with the standing body"),Walker->IsRelay()) ||
                    !CheckSourceMesh(Mode->GetDome())) return true;
                bChecked=true;
            }
            if (Targets.IsEmpty())
            {
                if (!bGrounded) return false;
                if (Walker->SourceStop()!=6)
                {
                    if (RequestedFrom==Walker->SourceStop()) return false;
                    RequestedFrom=Walker->SourceStop();
                    const FKey& Key=RequestedFrom<6?EKeys::RightBracket:EKeys::LeftBracket;
                    Send(*Player,*Client,Key,IE_Pressed);
                    Send(*Player,*Client,Key,IE_Released);
                    return false;
                }
                if (!Test.TestTrue(TEXT("The route starts at actual source stop 6 under the Oculus"),
                    Walker->Feet().Equals(ToWorld(Source::Stops()[1].floor),5.))) return true;
                if (!Entry.Ready(Test,*Client,bToday?TEXT("sp6-b4m-today-dome-deck"):TEXT("sp6-b4m-dome-deck"),0,4)) return false;
                const auto Add=[this](Source::Vec3 P) { Targets.Add(ToWorld(P)); };
                Add({3.40f,Source::Deck,38.60f});
                Add({3.40f,Source::Deck,41.60f});
                Add({6.00f,Source::Deck,41.60f});
                Add({6.00f,Source::Deck,40.45f});
                constexpr float Start=Source::SpiralStart-Source::SpiralStep*.5f;
                constexpr float End=Start+18.f*Source::SpiralStep;
                for (float Angle=Start;Angle<End;Angle+=8.f)
                {
                    const float Elevation=Source::Deck+(Angle-Start)/(End-Start)*(Source::Gallery-Source::Deck);
                    Add(Source::Polar(Source::SpiralAxis,1.45f,Angle,Elevation));
                }
                Add(Source::Polar(Source::SpiralAxis,1.45f,End,Source::Gallery));
                Add({7.45f,Source::Gallery,42.75f});
                return false;
            }
            const FVector Feet=Walker->Feet();
            while (Next<Targets.Num() && FVector::Dist2D(Feet,Targets[Next])<11. &&
                   FMath::Abs(Feet.Z-Targets[Next].Z)<25.)
                ++Next;
            if (Next<Targets.Num())
            {
                Player->SetControlRotation((Targets[Next]-Feet).GetSafeNormal2D().Rotation());
                if (!bWalking) Walk(*Player,*Client,IE_Pressed);
                return false;
            }
            if (bWalking) Walk(*Player,*Client,IE_Released);
            if (!bGrounded || Walker->GetVelocity().Size2D()>4.) return false;
            if (!Test.TestTrue(TEXT("The standing walker climbs the native B4-M stairs and reaches the actual A5 gallery"),
                !Walker->IsRelay() && Walker->SourceStop()==6 && Feet.Equals(Targets.Last(),28.) &&
                FMath::IsNearlyEqual(Feet.Z,120.,5.))) return true;
            Player->SetControlRotation(FRotator(-20.,165.,0.));
            return Top.Ready(Test,*Client,bToday?TEXT("sp6-b4m-today-walked-gallery"):TEXT("sp6-b4m-walked-gallery"),0,4);
        }

    private:
        static void Send(APlayerController& Player,UGameViewportClient& Client,const FKey& Key,EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(Client.Viewport,FInputDeviceId::CreateFromInternalId(0),Key,Event,
                FPlatformTime::Cycles64()));
        }

        void Walk(APlayerController& Player,UGameViewportClient& Client,EInputEvent Event)
        {
            for (const FKey& Key:{EKeys::LeftShift,EKeys::Up}) Send(Player,Client,Key,Event);
            bWalking=Event==IE_Pressed;
        }

        bool CheckSourceMesh(const FrontRoomsStructuresSP6::FScene& Scene)
        {
            const auto* Draw=bToday ? Scene.Spiral.TodayDraw.Get() : Scene.Spiral.NewDraw.Get();
            const auto* Hidden=bToday ? Scene.Spiral.NewDraw.Get() : Scene.Spiral.TodayDraw.Get();
            if (!Test.TestTrue(TEXT("The normal dome scene draws the selected authored B4-M flight only"),
                Draw && Draw->GetVisibleFlag() && Draw->GetMesh() && Draw->GetMesh()->HasAttributes() &&
                Hidden && !Hidden->GetVisibleFlag())) return false;
            const auto* Mesh=Draw->GetMesh();
            const auto* Slots=Mesh->Attributes()->GetMaterialID();
            int32 Triangles[3]{};
            if (!Slots) return false;
            for (int32 Id:Mesh->TriangleIndicesItr())
            {
                const int32 Slot=Slots->GetValue(Id);
                if (Slot>=0 && Slot<UE_ARRAY_COUNT(Triangles)) ++Triangles[Slot];
            }
            const auto* Nosing=Draw->GetMaterial(1);
            const auto* FineTile=Draw->GetMaterial(2);
            const bool bSourceMaterials=bToday
                ? Triangles[0]==1292 && Triangles[1]==204 && Triangles[2]==0 && Draw->GetNumMaterials()==2 &&
                    Nosing && Nosing->GetFName()==TEXT("M_RoutePoolNosing")
                : Triangles[0]==6546 && Triangles[1]==272 && Triangles[2]==242 &&
                    Nosing && Nosing->GetFName()==TEXT("M_Prop_PoolTile_Nosing") &&
                    FineTile && FineTile->GetFName()==TEXT("M_Prop_PoolTile_Field75Mesh");
            return Test.TestTrue(TEXT("The source tread and ribbon parts use their correct material roles and are render-only"),
                bSourceMaterials && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Hidden->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Entry,Top;
        const double Deadline=FPlatformTime::Seconds()+80.;
        TArray<FVector> Targets;
        int32 RequestedFrom=INDEX_NONE,Next=0;
        bool bChecked=false,bWalking=false,bToday=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6B4MPlayTest,"FrontRooms.Structures.SP6.B4M.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP6B4MPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FB4MSpiralPlay(*this));
    return true;
}

#endif
