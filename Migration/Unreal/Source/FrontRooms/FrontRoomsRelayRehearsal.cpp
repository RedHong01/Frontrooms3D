#include "FrontRoomsRelayRehearsal.h"

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "GameFramework/Actor.h"

bool FFrontRoomsRelayRehearsal::Spawn(UWorld& World, FString& Error)
{
    AActor* Actor = World.SpawnActor<AActor>();
    if (!Actor) return false;
    Owner = Actor;
    auto* Root = NewObject<USceneComponent>(Actor);
    Actor->AddInstanceComponent(Root);
    Actor->SetRootComponent(Root);
    Root->RegisterComponent();
    auto* Mesh = NewObject<UFrontRoomsRelayBodyComponent>(Actor);
    Actor->AddInstanceComponent(Mesh);
    Mesh->SetupAttachment(Root);
    Mesh->RegisterComponent();
    Body = Mesh;
    return Mesh->InitializeBody(Error);
}

void FFrontRoomsRelayRehearsal::Destroy()
{
    if (AActor* Actor = Owner.Get()) Actor->Destroy();
    Owner.Reset();
    Body.Reset();
}

bool FFrontRoomsRelayRehearsal::Begin(const FString& Scene)
{
    bShut = Scene == TEXT("break");
    if (Scene == TEXT("straight")) Way = {{-415., 0.}, {-265., 0.}, {PastWallCm, 0.}, {335., 0.}};
    else if (Scene == TEXT("side")) Way = {{-150., -400.}, {-150., -115.}, {PastWallCm, 0.}, {335., 0.}};
    else if (Scene == TEXT("zig")) Way = {{-150., -400.}, {-150., -115.}, {PastWallCm, 0.}, {150., 185.}, {150., 400.}};
    else if (Scene == TEXT("back")) Way = {{-150., 400.}, {-150., 115.}, {PastWallCm, 0.}, {150., 185.}, {150., 400.}};
    else if (bShut) Way = {{-365., 0.}, {-DoorStopCm, 0.}, {PastWallCm, 0.}, {335., 0.}};
    else if (Scene == TEXT("turn")) Way = {{-220., -200.}, {-220., 0.}, {-420., 0.}, {-420., 200.}};
    else return false;
    if (bMirrored)
        for (FVector2D& Point : Way) Point.Y = -Point.Y;

    LeafDegrees = bShut ? 0.f : 90.f;
    Next = 1;
    Feet = Way[0];
    Heading = FMath::RadiansToDegrees(FMath::Atan2(Way[1].Y - Way[0].Y, Way[1].X - Way[0].X));
    DoorClock = -1.f;
    StandSeconds = Seconds = 0.f;
    Struck = 0;
    bGone = bBroke = false;
    Blow.Reset();
    if (!Owner.IsValid() || !Body.IsValid()) return false;
    Owner->SetActorTransform(FTransform(FRotator(0., Heading, 0.), FVector(Feet, 0.)) * Doorway);
    Body->ResetArrival(CeilingCm);
    return true;
}

bool FFrontRoomsRelayRehearsal::Step(float DeltaSeconds, bool bStage)
{
    if (!Owner.IsValid() || !Body.IsValid() || !Way.IsValidIndex(Next)) return false;
    Seconds += DeltaSeconds;
    Blow.Reset();
    bBroke = false;
    const FVector2D Before = Feet;
    const bool bAtDoor = bShut && !bGone && Feet.X >= -DoorStopCm - .1;
    if (bAtDoor)
    {
        // The clock and the blows of AdvanceRelayDoorBreak.
        DoorClock = DoorClock < 0.f ? 0.f : DoorClock + DeltaSeconds;
        const float Time = DoorClock + .0001f;
        const float Last = BreakSeconds - .1f;
        const int32 Final = BlowCount - 1;
        const int32 Due = Time >= Last ? Final : Time >= Last - .3f ? Final - 1 : FMath::Min(Final - 1, FMath::FloorToInt32(Time / .5f) - 1);
        while (Struck <= Due) Blow = Struck++;
        bBroke = Time >= BreakSeconds && Time - DeltaSeconds < BreakSeconds;
        bGone = Time >= BreakSeconds + .30f;
    }
    else
    {
        double Left = (bRunning ? RunSpeedCm : WalkSpeedCm) * DeltaSeconds;
        while (Left > 0. && Way.IsValidIndex(Next))
        {
            const FVector2D Offset = Way[Next] - Feet;
            const double Length = Offset.Length();
            if (Length > .01) Heading = FMath::RadiansToDegrees(FMath::Atan2(Offset.Y, Offset.X));
            if (Length > Left)
            {
                Feet += Offset * (Left / Length);
                break;
            }
            Feet = Way[Next];
            Left -= Length;
            if (bShut && !bGone && Next == 1)
            {
                ++Next;
                break;
            }
            ++Next;
        }
    }

    const FTransform Ground = FTransform(FRotator(0., Heading, 0.), FVector(Feet, 0.)) * Doorway;
    Owner->SetActorTransform(Ground);
    Input = {};
    Input.DeltaSeconds = DeltaSeconds;
    Input.CeilingCm = CeilingCm;
    Input.bMoving = !Feet.Equals(Before, .1);
    Input.State = bAtDoor && !bGone ? EFrontRoomsRelayRigState::BreakDoor :
        bRunning ? EFrontRoomsRelayRigState::Chase : EFrontRoomsRelayRigState::Hunt;
    Input.bRunning = Input.State == EFrontRoomsRelayRigState::Chase;
    if (Input.State == EFrontRoomsRelayRigState::BreakDoor)
    {
        Input.DoorWeight = 1.f;
        Input.DoorTravelCm = FMath::Sin(2.f * UE_PI * DoorClock / .5f) * 30.f;
    }
    if (bStage)
    {
        auto& Stage = Input.Stage.Emplace();
        Stage.CeilingCm = CeilingCm;
        auto& Opening = Stage.Openings.AddDefaulted_GetRef();
        Opening.Centre = Doorway.GetLocation();
        Opening.Through = Doorway.TransformVectorNoScale(FVector::ForwardVector);
        Opening.HalfCm = HalfCm;
        Opening.LeafDegrees = LeafDegrees;
        Opening.bAhead = Feet.X < 0. && Way.Last().X > 0.;
        if (Input.State == EFrontRoomsRelayRigState::BreakDoor)
            Stage.Blows = FFrontRoomsRelayBlows::Read(Struck, BlowCount, BreakSeconds, 0.f, DoorClock);
    }
    Body->UpdateBody(Input);
    return Way.IsValidIndex(Next);
}

#endif
