#include "FrontRoomsStreamedDoor.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../../../UnrealCore/FrontRoomsPlayerMovement.hpp"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsBodySqueezeTest, "FrontRooms.Doors.BodySqueeze",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsBodySqueezeTest::RunTest(const FString& Parameters)
{
    using frontrooms::migration::PlayerGait;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Body squeeze world"), World)) return false;
    const auto NewDoor = [&](FFrontRoomsStreamedDoorRest Rest = {})
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(AFrontRoomsStreamedDoor::StaticClass(),
            FTransform::Identity, Spawn);
        if (Door) Door->InitializeDoor({}, nullptr, Rest);
        return Door;
    };
    AFrontRoomsStreamedDoor* Open = NewDoor();
    AFrontRoomsStreamedDoor* Held = NewDoor();
    AFrontRoomsStreamedDoor* Shut = NewDoor({95.f});
    AFrontRoomsStreamedDoor* Latch = NewDoor({9.f});
    AFrontRoomsStreamedDoor* Walk = NewDoor();
    if (!TestTrue(TEXT("Streamed hinge and leaf actors"), Open && Held && Shut && Latch && Walk))
    {
        World->DestroyWorld(false);
        return false;
    }

    const auto Press = [&](AFrontRoomsStreamedDoor& Door, const FFrontRoomsBodyDoorInput& Input) -> float
    {
        const auto Contact = Door.ProbeBodyContact(Input);
        if (!TestTrue(TEXT("Deliberate predicted feet meet this leaf"), Contact.IsSet())) return -1.f;
        return Door.ApplyBodyContact(Input, Contact.GetValue());
    };
    FFrontRoomsBodyDoorInput Push;
    Push.Feet = FVector(52., -20., 0.);
    Push.PredictedFeet = FVector(52., -8., 0.);
    Push.ViewForward = FVector::RightVector;
    Push.DeltaSeconds = .06f;
    Push.RawTilt = 1.f;
    Push.Gait = PlayerGait::Slow;
    FFrontRoomsBodyDoorInput RelayHold = Push;
    RelayHold.RelayFeet = FVector(52., 20., 0.);
    for (int32 Frame = 1; Frame <= 5; ++Frame)
    {
        Push.ClockSeconds = RelayHold.ClockSeconds = Frame * .06;
        const float OpenScale = Press(*Open, Push);
        if (Frame < 5)
        {
            TestEqual(TEXT("The first .24 seconds of a facing slow lean stop the player"), OpenScale, 0.f);
            TestEqual(TEXT("Lean does not turn the leaf"), Open->GetDoorOpenAngle(), 0.f);
        }
        else TestEqual(TEXT("A following leaf gives exactly .8 of this predicted step"), OpenScale, .8f);
        TestEqual(TEXT("A lean or the Relay's body prevents the step"), Press(*Held, RelayHold), 0.f);
    }

    // Original BodyClearAngle at (.52, -.104) metres after scaling the unscaled 12 cm step.
    TestTrue(TEXT("Actor poses the source angle before the character moves"),
        FMath::IsNearlyEqual(Open->GetDoorOpenAngle(), 30.7135f, .001f) && Open->IsFollowingBody());
    TestTrue(TEXT("Relay leaves the actor at its initial three-degree angle and the opening is still blocking"),
        Held->GetDoorOpenAngle() == 3.f && !Held->IsPassable() && !Held->IsLogicallyOpen());
    Open->ReleaseBodyContact();
    const auto Remembered = Open->CaptureStreamedRest();
    Open->InitializeDoor({}, nullptr, Remembered);
    TestTrue(TEXT("Releasing and rebuilding a body-driven door preserves the partial angle"),
        Remembered.bBodyRest && !Open->IsFollowingBody() && Open->GetDoorOpenAngle() == Remembered.Angle &&
        !Open->IsPassable() && !Open->IsLogicallyOpen());

    FFrontRoomsBodyDoorInput Close = Push;
    Close.ClockSeconds = 1.;
    Close.Feet = FVector(-26., 52., 0.);
    Close.PredictedFeet = FVector(-12., 52., 0.);
    Close.ViewForward = FVector::ForwardVector;
    Close.bAllowShut = false;
    TestFalse(TEXT("An EXIT leaf cannot be pushed shut"), Shut->ProbeBodyContact(Close).IsSet());
    Close.bAllowShut = true;
    TestEqual(TEXT("A slow push can move the leaf back without starting a motor"), Press(*Shut, Close), .8f);
    TestTrue(TEXT("Actor uses the original shutter angle and closes the passage at seventy"),
        FMath::IsNearlyEqual(Shut->GetDoorOpenAngle(), 64.8449f, .001f) &&
        Shut->IsFollowingBody() && !Shut->IsPassable() && !Shut->IsLogicallyOpen());
    Shut->ReleaseBodyContact();
    Shut->AdvanceMotion(.2f);
    TestTrue(TEXT("Releasing a closing leaf keeps its exact current pose"),
        FMath::IsNearlyEqual(Shut->GetDoorOpenAngle(), 64.8449f, .001f));

    Close.Feet = FVector(52., 31., 0.);
    Close.PredictedFeet = FVector(52., 17., 0.);
    Close.ViewForward = -FVector::RightVector;
    TestEqual(TEXT("Slow shut arrives below the three-degree latch threshold"), Press(*Latch, Close), .8f);
    TestTrue(TEXT("The last squeeze latches at zero and releases the leaf"),
        Latch->GetDoorOpenAngle() == 0.f && !Latch->IsFollowingBody());
    Close.ClockSeconds += .06;
    TestEqual(TEXT("Continuous pressure after self-latching keeps the passage shut"), Press(*Latch, Close), 1.f);
    TestEqual(TEXT("Continued pressure does not pull the leaf away again"), Latch->GetDoorOpenAngle(), 0.f);

    Push.Gait = PlayerGait::Walk;
    Push.ClockSeconds = 2.;
    TestEqual(TEXT("The existing ordinary push path does not scale the walker"), Press(*Walk, Push), 1.f);
    Push.ClockSeconds += .06;
    TestEqual(TEXT("Ordinary push still uses the authored short lean"), Press(*Walk, Push), 1.f);
    TestTrue(TEXT("Ordinary push uses its existing motor and logical-open intent"),
        Walk->GetDoorMotion() == EFrontRoomsDoorMotion::Swing && Walk->IsLogicallyOpen());

    World->DestroyWorld(false);
    return true;
}

#endif
