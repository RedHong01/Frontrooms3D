#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStreamedDoor.h"
#include "../../../UnrealCore/FrontRoomsPlayerMovement.hpp"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorAnimatorPass,"FrontRooms.Doors.AnimatorPass",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorAnimatorPass::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Ordinary door motion test world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    const auto NewDoor=[World]()
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Door=World->SpawnActor<AFrontRoomsStreamedDoor>(
            AFrontRoomsStreamedDoor::StaticClass(),FTransform::Identity,Spawn);
        if (Door) Door->InitializeDoor({},nullptr,{});
        return Door;
    };
    auto* Hand=NewDoor();
    auto* Body=NewDoor();
    auto* Relay=NewDoor();
    auto* Blocked=NewDoor();
    if (!TestTrue(TEXT("Spawn real streamed leaves"),Hand && Body && Relay && Blocked)) return false;

    const FVector PlayerFeet(52.,-80.,0.);
    const auto AngleIs=[&](const TCHAR* Label,const AFrontRoomsStreamedDoor& Door,float Expected)
    {
        return TestTrue(FString::Printf(TEXT("%s expects %.5f degrees, measured %.5f"),
            Label,Expected,Door.GetDoorOpenAngle()),FMath::IsNearlyEqual(Door.GetDoorOpenAngle(),Expected,.018f));
    };
    const auto Advance=[](AFrontRoomsStreamedDoor& Door,int32 Steps,TOptional<FVector> Feet={})
    {
        for (int32 Step=0;Step<Steps;++Step) Door.AdvanceMotion(.01f,Feet);
    };

    bool bGood=TestTrue(TEXT("Stationary hand opener uses the normal Use entry"),Hand->TryLegacyUse(PlayerFeet,false));
    Advance(*Hand,10);
    bGood&=AngleIs(TEXT("The original lever wait"),*Hand,0.f);
    Advance(*Hand,4);
    bGood&=AngleIs(TEXT("Hand starts from rest and increases to source launch"),*Hand,1.3460789f);
    Advance(*Hand,4);
    bGood&=AngleIs(TEXT("Raised cosine hand movement at 80 ms"),*Hand,9.126586f);

    FFrontRoomsBodyDoorInput Push;
    Push.Feet=FVector(52.,-20.,0.);
    Push.PredictedFeet=FVector(52.,-8.,0.);
    Push.ViewForward=FVector::RightVector;
    Push.DeltaSeconds=.06f;
    Push.RawTilt=1.f;
    Push.Gait=frontrooms::migration::PlayerGait::Walk;
    for (int32 Index=1;Index<=2;++Index)
    {
        Push.ClockSeconds=Index*.06;
        if (const auto Contact=Body->ProbeBodyContact(Push))
            bGood&=TestEqual(TEXT("Standard walking keeps its actual contact movement scale"),Body->ApplyBodyContact(Push,Contact.GetValue()),1.f);
        else
            bGood&=TestTrue(TEXT("Standard predicted capsule contacts the closed leaf"),false);
    }
    Advance(*Body,4);
    bGood&=AngleIs(TEXT("Body pressure leaves at its original impulse ahead of the capsule"),*Body,13.777451f);

    bGood&=TestTrue(TEXT("Normal Relay can OPEN the ordinary leaf"),Relay->OpenAjarForRelay(PlayerFeet));
    Advance(*Relay,20);
    bGood&=AngleIs(TEXT("Relay OPEN has a gentle quintic start"),*Relay,1.7376001f);
    Advance(*Relay,81);
    bGood&=AngleIs(TEXT("Relay OPEN keeps the one second authored ending"),*Relay,30.f);
    bGood&=TestTrue(TEXT("Relay shoves its genuinely ajar leaf"),Relay->PushAjarForRelay(PlayerFeet));
    Advance(*Relay,10);
    Relay->AdvanceMotion(.005f);
    bGood&=AngleIs(TEXT("Relay shove angle just before passage"),*Relay,68.321846f);
    bGood&=TestFalse(TEXT("70 degree passage is still blocked at 105 ms"),Relay->IsPassable());
    Relay->AdvanceMotion(.005f);
    bGood&=AngleIs(TEXT("Relay shove angle just after passage"),*Relay,70.48758f);
    bGood&=TestTrue(TEXT("The body can pass by 110 ms while the leaf remains logically Ajar"),
        Relay->IsPassable() && Relay->IsRelayAjar() && !Relay->IsLogicallyOpen());
    Advance(*Relay,13);
    bGood&=AngleIs(TEXT("After its 190 ms contact the leaf is on the original damped return arc"),*Relay,91.94529f);
    bGood&=TestTrue(TEXT("The stop rebound is still an Ajar-edge motion"),Relay->GetDoorMotion()==EFrontRoomsDoorMotion::Settle &&
        Relay->IsRelayAjar() && !Relay->IsLogicallyOpen());
    Advance(*Relay,71);
    bGood&=AngleIs(TEXT("Unobstructed Relay stop comes fully to rest"),*Relay,95.f);
    bGood&=TestTrue(TEXT("Relay uses authored settle-to-Ajar"),Relay->SettleAjarForRelay());
    Advance(*Relay,20);
    bGood&=AngleIs(TEXT("Relay settle eases in from rest in the existing clock"),*Relay,91.2352f);
    Advance(*Relay,81);
    bGood&=AngleIs(TEXT("Relay settle is at Ajar after its source one second clock"),*Relay,30.f);

    bGood&=TestTrue(TEXT("A fresh ordinary leaf can reach a stop before touching a body on rebound"),
        Blocked->TryLegacyUse(PlayerFeet,false));
    Advance(*Blocked,46);
    const float Bearing=FMath::DegreesToRadians(64.f);
    const FVector BlockingFeet(73.*FMath::Cos(Bearing),73.*FMath::Sin(Bearing),0.);
    for (int32 Frame=0;Frame<6 && Blocked->GetDoorMotion()!=EFrontRoomsDoorMotion::ReturnToStop;++Frame)
        Blocked->AdvanceMotion(.01f,BlockingFeet);
    bGood&=AngleIs(TEXT("The original swept leaf clamps at the capsule tangent during rebound"),*Blocked,94.f);
    bGood&=TestTrue(TEXT("A blocked rebound switches to rest-to-stop rather than repeating a knock"),
        Blocked->GetDoorMotion()==EFrontRoomsDoorMotion::ReturnToStop);
    Advance(*Blocked,4);
    bGood&=AngleIs(TEXT("Unblocked leaf returns on the authored damped approach spring"),*Blocked,94.35542f);
    Advance(*Blocked,25);
    bGood&=AngleIs(TEXT("The blocked leaf finishes on the original stop"),*Blocked,95.f);
    return bGood;
}

#endif
