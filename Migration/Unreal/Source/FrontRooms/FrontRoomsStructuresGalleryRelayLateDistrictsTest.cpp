#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsRunStudy.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "Camera/CameraTypes.h"
#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Gallery=FrontRoomsStructuresGallery;

    struct FStop
    {
        int32 District;
        bool bRelay;
        FKey Next;
        int32 Focus=INDEX_NONE,Variant=0;
    };

    const FStop Stops[]={
        {0,false,EKeys::C}, {0,true,EKeys::Seven},
        {7,true,EKeys::C,0}, {7,false,EKeys::C,0}, {7,true,EKeys::RightBracket,0},
        {7,true,EKeys::V,1}, {7,true,EKeys::Zero,1,1},
        {0,true,EKeys::Nine}, {9,true,EKeys::C}, {9,false,EKeys::Zero}, {0,false,EKeys::Invalid}
    };

    bool RelayFitsExit(FAutomationTestBase& Test,AFrontRoomsPoolRouteWorld& Route,ACharacter& Walker)
    {
        const auto* Plan=Route.CurrentPlan();
        AFrontRoomsStreamedDoor* Door=nullptr;
        for (TActorIterator<AFrontRoomsStreamedDoor> It(Route.GetWorld());It;++It)
            if (It->GetOwner()==&Route && It->GetEdgeKey().Cell==Plan->FrontCell && It->GetEdgeKey().bNorth)
            {
                Door=*It;
                break;
            }
        if (!Test.TestNotNull(TEXT("Pool B has the normal south EXIT leaf"),Door)) return false;
        const auto Centre=[&](FIntPoint Cell,double Height)
        {
            return Route.GetActorTransform().TransformPosition(FVector((Cell.Y+.5)*300.,(Cell.X+.5)*300.,Height));
        };
        const auto* Capsule=Walker.GetCapsuleComponent();
        const float Half=Capsule->GetScaledCapsuleHalfHeight();
        if (!Test.TestTrue(TEXT("The existing EXIT door accepts the original feet-based use"),
            Door->TryLegacyUse(Centre(Plan->FrontCell,0.),false))) return false;
        for (int32 Frame=0;Frame<100 && Door->GetDoorOpenAngle()<90.f;++Frame) Door->AdvanceMotion(.02f);
        if (!Test.TestTrue(TEXT("The existing Pool EXIT opens before the Relay clearance sweep"),Door->GetDoorOpenAngle()>=90.f))
            return false;
        const auto Body=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Half);
        const auto Front=Centre(Plan->FrontCell,Half+2.);
        const auto Well=Centre(Plan->ExitCell,Half+2.);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(PoolRouteGalleryRelayExit),false,&Walker);
        FHitResult Hit;
        return Test.TestFalse(TEXT("A 205 cm Relay capsule crosses the real 210 cm EXIT head"),
            Route.GetWorld()->SweepSingleByChannel(Hit,Front,Well,FQuat::Identity,ECC_Pawn,Body,Query)) &&
            Test.TestTrue(TEXT("The independent far well boundary still blocks the Relay"),
                Route.GetWorld()->SweepSingleByChannel(Hit,Well,Well+Route.GetActorForwardVector()*300.,
                    FQuat::Identity,ECC_Pawn,Body,Query));
    }

    class FRelayLateDistricts final : public IAutomationLatentCommand
    {
    public:
        explicit FRelayLateDistricts(FAutomationTestBase& Test):Test(Test),Deadline(FPlatformTime::Seconds()+210.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<ACharacter>():nullptr;
            const auto& Stop=Stops[Index];
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Late gallery Relay travel stalled at step %d in %s"),
                    Index,World?*World->GetName():TEXT("no world")));
                return true;
            }
            if (!Walker || !Viewport->Viewport || World->GetOutermost()->GetName()!=Gallery::DistrictPath(Stop.District))
            {
                StableFrames=0;
                return false;
            }
            if (++StableFrames<6) return false;
            StableFrames=0;

            const auto* Capsule=Walker->GetCapsuleComponent();
            const FVector Feet=Walker->GetActorLocation()-FVector::UpVector*Capsule->GetScaledCapsuleHalfHeight();
            FMinimalViewInfo Eye;
            Walker->CalcCamera(0.f,Eye);
            const float Height=Stop.bRelay?205.f:175.f;
            if (!Test.TestTrue(FString::Printf(TEXT("District %d keeps its intended body and 162 cm viewing height"),Stop.District),
                FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleHalfHeight()*2.f,Height) &&
                FMath::IsNearlyEqual(Capsule->GetUnscaledCapsuleRadius(),30.f) &&
                FMath::IsNearlyEqual(Eye.Location.Z-Feet.Z,162.,.35))) return true;

            if (Stop.District==7)
            {
                const auto* Mode=World->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>();
                auto* Route=Mode?Mode->GetRoute():nullptr;
                const auto* Plan=Route?Route->CurrentPlan():nullptr;
                if (!Test.TestTrue(TEXT("Pool entry, right bracket and V retain the current plan, focus and body"),
                    Plan && Plan->Variant==Stop.Variant && Plan->Focus.IsValidIndex(Stop.Focus) &&
                    Feet.Equals(Route->GetActorTransform().TransformPosition(FrontRoomsPoolRoute::ToWorld(Plan->Focus[Stop.Focus].Position)),3.5)))
                    return true;
                if (Stop.Variant==1 && !RelayFitsExit(Test,*Route,*Walker)) return true;
            }
            if (Stop.District==9)
            {
                if (!Test.TestNotNull(TEXT("The original gallery key enters native SP7"),World->GetAuthGameMode<AFrontRoomsRunStudyMode>())) return true;
                if (Stop.bRelay) SP7Feet=Feet;
                else if (!Test.TestTrue(TEXT("The actual SP7 C key restores 175 cm at the same feet"),Feet.Equals(SP7Feet,3.)))
                    return true;
            }
            if (!Stop.Next.IsValid()) return true;
            for (const auto Phase:{IE_Pressed,IE_Released})
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Stop.Next,Phase,FPlatformTime::Cycles64()));
            ++Index;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        const double Deadline;
        int32 Index=0,StableFrames=0;
        FVector SP7Feet=FVector::ZeroVector;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGalleryRelayLateDistricts,"FrontRooms.Structures.Hub.RelayLateDistricts",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsGalleryRelayLateDistricts::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FRelayLateDistricts(*this));
    return true;
}

#endif
