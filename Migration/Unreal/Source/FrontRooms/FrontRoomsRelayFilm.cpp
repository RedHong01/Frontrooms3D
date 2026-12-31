// Holds the pursuer still at any moment of a scripted walk through a real doorway, to look at how it is drawn.
//
//   FrontRooms.Relay.Film <straight|side|zig|back|break|turn> <seconds> [toward|away] [far]
//
// It uses the doorway nearest to a point in front of the view and sets its leaf itself; "far" takes the next nearest.
// A later moment of the same walk goes on from the last one, an earlier one starts it over.
// FrontRooms.Relay.Film off puts everything away.

#include "FrontRoomsRelayRehearsal.h"

#if !UE_BUILD_SHIPPING

#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsStreamedDoor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
    struct FRelayFilm
    {
        FFrontRoomsRelayRehearsal Walk;
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
        FString Take;

        void Off()
        {
            Walk.Destroy();
            if (auto* Actor = Door.Get())
            {
                Actor->InitializeDoor(Actor->GetEdgeKey(), nullptr, {}, EFrontRoomsDoorFinish::Lobby, Actor->GetOpeningTopCm());
                Actor->SetActorTickEnabled(true);
            }
            Door.Reset();
            Take.Reset();
        }

        void Show(const TArray<FString>& Args, UWorld* World)
        {
            if (Args.Num() < 2 || !World)
            {
                Off();
                return;
            }
            const float Seconds = FCString::Atof(*Args[1]);
            const bool bAway = Args.Contains(TEXT("away"));
            const int32 Skip = Args.Contains(TEXT("far")) ? 1 : 0;
            const FString Next = FString::Printf(TEXT("%s %d %d"), *Args[0], bAway, Skip);
            const auto* Player = World->GetFirstPlayerController();
            if (!Player || !Player->PlayerCameraManager) return;
            if (Next != Take || !Walk.Body.IsValid() || Seconds < Walk.Seconds)
            {
                Off();
                FVector Eye;
                FRotator Facing;
                Player->PlayerCameraManager->GetCameraViewPoint(Eye, Facing);
                const FVector Middle = Eye + FRotator(0., Facing.Yaw, 0.).Vector() * 330.;
                TArray<AFrontRoomsStreamedDoor*> Doors;
                for (TActorIterator<AFrontRoomsStreamedDoor> It(World); It; ++It) Doors.Add(*It);
                const auto Centre = [](const AFrontRoomsStreamedDoor& At) { return At.GetActorTransform().TransformPosition(FVector(50., 0., 0.)); };
                Doors.Sort([&](const AFrontRoomsStreamedDoor& A, const AFrontRoomsStreamedDoor& B)
                {
                    return FVector::DistSquared2D(Centre(A), Middle) < FVector::DistSquared2D(Centre(B), Middle);
                });
                FString Error;
                if (!Doors.IsValidIndex(Skip) || !Walk.Spawn(*World, Error))
                {
                    UE_LOG(LogTemp, Warning, TEXT("Relay film found no door or no body. %s"), *Error);
                    return;
                }
                auto* Leaf = Doors[Skip];
                Door = Leaf;
                const FVector At = Centre(*Leaf);
                const FVector Normal = Leaf->GetActorRightVector().GetSafeNormal2D();
                const bool bToViewer = (Normal | (Eye - At)) > 0.;
                const FVector Through = bToViewer != bAway ? Normal : -Normal;
                Walk.Doorway = FTransform(Through.Rotation(), At);
                if (!Walk.Begin(Args[0])) return;
                Take = Next;

                // The leaf swings away from the pursuer, as it does in the maze.
                FFrontRoomsStreamedDoorRest Rest;
                Rest.Angle = Walk.LeafDegrees > 0.f ? AFrontRoomsStreamedDoor::StopDegrees : 0.f;
                Rest.SwingDirection = (Through | Normal) > 0. ? 1.f : -1.f;
                Leaf->InitializeDoor(Leaf->GetEdgeKey(), nullptr, Rest, EFrontRoomsDoorFinish::Lobby, Leaf->GetOpeningTopCm());
                Leaf->SetActorTickEnabled(false);
                UE_LOG(LogTemp, Display, TEXT("Relay film at door %s, through %s."), *At.ToCompactString(), *Through.ToCompactString());
            }
            while (Walk.Seconds < Seconds - .001f)
            {
                constexpr float Step = 1.f / 60.f;
                auto* Leaf = Door.Get();
                if (Leaf) Walk.LeafDegrees = Leaf->GetDoorOpenAngle();
                const bool bGoing = Walk.Step(Step);
                if (Leaf)
                {
                    if (Walk.Blow) Leaf->StrikeForRelay(*Walk.Blow, Walk.BlowCount, 1.f);
                    if (Walk.bBroke) Leaf->BreakForRelay(Walk.Owner->GetActorLocation());
                    Leaf->AdvanceMotion(Step);
                }
                if (!bGoing) break;
            }
        }
    };

    FRelayFilm Film;

    FAutoConsoleCommandWithWorldAndArgs ShowFilm(TEXT("FrontRooms.Relay.Film"),
        TEXT("Show the pursuer at one moment of a scripted walk: <straight|side|zig|back|break|turn> <seconds> [toward|away] [far], or off."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { Film.Show(Args, World); }));
}

#endif
