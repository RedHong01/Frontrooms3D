// Shows in the running game what furniture does to whoever walks into it. Everything is held at one moment, to look at.
//
//   FrontRooms.Relay.DeskFilm where                         logs the ways nearby that have furniture across them
//   FrontRooms.Relay.DeskFilm <way> <old|new> <seconds>     the pursuer that far along one of them, sliding only or going round
//   FrontRooms.Relay.DeskFilm off
//   FrontRooms.Chairs.Film where                            logs the nearest task chairs
//   FrontRooms.Chairs.Film <seconds> [yaw]                  the task chair in front of the view, pushed at a walk for so long, away or that way

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayRehearsal.h"
#include "FrontRoomsRelayTestAccess.h"
#include "FrontRoomsRollingChairs.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
    using FPursuer = FFrontRoomsRelayBraceTestAccess;
    constexpr double Tile = 300.;
    constexpr float Frame = 1.f / 60.f, ChaseSpeedCm = 430.f;

    FVector Toward(FIntPoint From, FIntPoint To) { return FVector(To.Y - From.Y, To.X - From.X, 0.); }
    // The campaign's map does not start at the world's origin.
    FIntPoint CellAt(const AFrontRoomsProceduralWorld& Map, FVector Where)
    {
        const FVector Local = Map.GetActorTransform().InverseTransformPosition(Where);
        return {FMath::FloorToInt32(Local.Y / Tile), FMath::FloorToInt32(Local.X / Tile)};
    }

    bool ReadView(UWorld* World, FVector& Eye, FVector& Ahead)
    {
        const auto* Player = World ? World->GetFirstPlayerController() : nullptr;
        if (!Player || !Player->PlayerCameraManager) return false;
        FRotator Facing;
        Player->PlayerCameraManager->GetCameraViewPoint(Eye, Facing);
        Ahead = FRotator(0., Facing.Yaw, 0.).Vector();
        return true;
    }

    struct FDeskFilm
    {
        struct FWay
        {
            FIntPoint From, Room, To;
            FString Furniture;
            TArray<FVector> Feet[2];    // sliding only, and going round
        };
        TArray<FWay> Ways;
        FFrontRoomsRelayRehearsal Puppet;
        FString Take;
        int32 Shown = 0;

        void Off()
        {
            Puppet.Destroy();
            Take.Reset();
            Shown = 0;
        }

        void Find(AFrontRoomsProceduralWorld& Map, FVector Eye)
        {
            Ways.Reset();
            auto* Plain = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Relay.PlainWalk"));
            auto* Body = Map.GetWorld()->SpawnActor<AFrontRoomsRelayActor>();
            if (!Plain || !Body) return;
            int32 Open = 0, Blocked = 0;
            FPursuer::Aside(Map, [&]
            {
                FPursuer::StageWalk(Map, *Body, Eye * FVector(1., 1., 0.), FVector::ForwardVector);
                const FIntPoint Centre = CellAt(Map, Eye), Steps[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                constexpr int32 Reach = 8;
                for (int32 Y = -Reach; Y <= Reach; ++Y)
                    for (int32 X = -Reach; X <= Reach; ++X)
                        for (const FIntPoint A : Steps)
                            for (const FIntPoint B : Steps)
                            {
                                const FIntPoint Room = Centre + FIntPoint(X, Y);
                                if (A == B || !FPursuer::CanWalk(Map, Room + A, Room) || !FPursuer::CanWalk(Map, Room, Room + B)) continue;
                                ++Open;
                                const FVector From = FPursuer::Crossing(Map, Room + A, Room) + Toward(Room + A, Room) * 35.;
                                const FVector To = FPursuer::Crossing(Map, Room, Room + B) + Toward(Room, Room + B) * 35.;
                                FWay Way{Room + A, Room, Room + B};
                                if (!FPursuer::Fits(Map, From, true) || FPursuer::IsClear(Map, From, To, true, &Way.Furniture) ||
                                    !FPursuer::IsClear(Map, From, To, false)) continue;
                                ++Blocked;
                                for (int32 Round = 0; Round < 2; ++Round)
                                {
                                    Plain->Set(Round == 0, ECVF_SetByCode);
                                    FPursuer::StageWalk(Map, *Body, From, Toward(Way.From, Way.Room));
                                    FPursuer::PlanWalk(Map, FPursuer::Crossing(Map, Way.Room, Way.To) + Toward(Way.Room, Way.To) * 60.);
                                    auto& Feet = Way.Feet[Round];
                                    Feet.Add(From);
                                    while (Feet.Num() < 300 && CellAt(Map, Feet.Last()) != Way.To)
                                    {
                                        FPursuer::Walk(Map, ChaseSpeedCm, Frame);
                                        Feet.Add(Body->GetActorLocation());
                                    }
                                }
                                Plain->Set(0, ECVF_SetByCode);
                                if (CellAt(Map, Way.Feet[0].Last()) != Way.To && CellAt(Map, Way.Feet[1].Last()) == Way.To) Ways.Add(MoveTemp(Way));
                            }
            });
            Body->Destroy();
            UE_LOG(LogTemp, Display, TEXT("Desk film: %d ways through the rooms nearby, %d with furniture across them, %d of those stop the old walk."), Open, Blocked, Ways.Num());
            Ways.Sort([&](const FWay& A, const FWay& B)
            {
                return FVector::DistSquared2D(A.Feet[0].Last(), Eye) < FVector::DistSquared2D(B.Feet[0].Last(), Eye);
            });
        }

        void Show(const TArray<FString>& Args, UWorld* World)
        {
            const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsProceduralPreviewMode>() : nullptr;
            auto* Map = Mode ? Mode->GetRuntimeWorld() : nullptr;
            FVector Eye, Ahead;
            if (Args.IsEmpty() || Args[0] == TEXT("off") || !Map || !ReadView(World, Eye, Ahead))
            {
                Off();
                return;
            }
            if (Args[0] == TEXT("where"))
            {
                Find(*Map, Eye);
                for (int32 Index = 0; Index < Ways.Num(); ++Index)
                {
                    const FWay& Way = Ways[Index];
                    UE_LOG(LogTemp, Display, TEXT("Desk film: way %d past %s from %s to %s, sliding stops at %s, going round takes %.2f s."), Index,
                        *Way.Furniture, *Way.Feet[0][0].ToCompactString(), *Way.Feet[1].Last().ToCompactString(),
                        *Way.Feet[0].Last().ToCompactString(), Way.Feet[1].Num() * Frame);
                }
                return;
            }
            const int32 Index = FCString::Atoi(*Args[0]);
            if (!Ways.IsValidIndex(Index) || Args.Num() < 3) return;
            const auto& Feet = Ways[Index].Feet[Args[1] == TEXT("new")];
            const FString Next = Args[0] + Args[1];
            const int32 Until = FMath::RoundToInt32(FCString::Atof(*Args[2]) / Frame);
            FString Error;
            if (Next != Take || !Puppet.Body.IsValid() || Until < Shown)
            {
                Off();
                if (!Puppet.Spawn(*World, Error)) return;
                FHitResult Above;
                const FVector Start = Feet[0] + FVector::UpVector * 150.;
                Puppet.CeilingCm = World->LineTraceSingleByChannel(Above, Start, Start + FVector::UpVector * 800., ECC_Visibility) ?
                    float(Above.ImpactPoint.Z - Feet[0].Z) : 290.f;
                Puppet.Owner->SetActorLocationAndRotation(Feet[0], (Feet[1] - Feet[0]).GetSafeNormal2D().Rotation());
                Puppet.Body->ResetArrival(Puppet.CeilingCm);
                Take = Next;
            }
            while (Shown < Until)
            {
                ++Shown;
                const FVector Before = Puppet.Owner->GetActorLocation(), Now = Feet[FMath::Min(Shown, Feet.Num() - 1)];
                const bool bMoves = !Now.Equals(Before, .1);
                Puppet.Owner->SetActorLocationAndRotation(Now, bMoves ? (Now - Before).GetSafeNormal2D().Rotation() : Puppet.Owner->GetActorRotation());
                FFrontRoomsRelayBodyInput Input;
                Input.DeltaSeconds = Frame;
                Input.CeilingCm = Puppet.CeilingCm;
                Input.bMoving = bMoves;
                Input.State = EFrontRoomsRelayRigState::Chase;
                Input.bRunning = true;
                Input.Stage.Emplace().CeilingCm = Puppet.CeilingCm;
                Puppet.Body->UpdateBody(Input);
            }
        }
    };

    FDeskFilm DeskFilm;

    FAutoConsoleCommandWithWorldAndArgs ShowDeskFilm(TEXT("FrontRooms.Relay.DeskFilm"),
        TEXT("Show the pursuer on a way with furniture across it: where, <way> <old|new> <seconds>, or off."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { DeskFilm.Show(Args, World); }));

    void ShowChairFilm(const TArray<FString>& Args, UWorld* World)
    {
        FVector Eye, Ahead;
        if (Args.IsEmpty() || !ReadView(World, Eye, Ahead)) return;
        auto* Rule = World->GetSubsystem<UFrontRoomsRollingChairs>();
        auto* Walker = Cast<ACharacter>(World->GetFirstPlayerController()->GetPawn());
        const bool bWhere = Args[0] == TEXT("where");
        const FVector Middle = Eye + Ahead * (bWhere ? 0. : 260.);
        TArray<UStaticMeshComponent*> Chairs;
        for (TActorIterator<AFrontRoomsProceduralWorld> Map(World); Map; ++Map)
            Map->ForEachComponent<UStaticMeshComponent>(false, [&](UStaticMeshComponent* Part)
            {
                if (Part->GetStaticMesh() && Part->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_TaskChair"))) Chairs.Add(Part);
            });
        Chairs.Sort([&](const UStaticMeshComponent& A, const UStaticMeshComponent& B)
        {
            return FVector::DistSquared(A.GetComponentLocation(), Middle) < FVector::DistSquared(B.GetComponentLocation(), Middle);
        });
        for (int32 Index = 0; bWhere && Index < FMath::Min(12, Chairs.Num()); ++Index)
            UE_LOG(LogTemp, Display, TEXT("Chair film: %s stands at %s."), *Chairs[Index]->GetStaticMesh()->GetName(),
                *Chairs[Index]->GetComponentLocation().ToCompactString());
        if (bWhere || !Rule || !Walker || Chairs.IsEmpty()) return;
        UStaticMeshComponent* Chair = Chairs[0];
        const FTransform Stood = Walker->GetActorTransform();
        const bool bSolid = Walker->GetActorEnableCollision();      // a camera that flies about has none
        Walker->SetActorEnableCollision(true);
        const FVector Was = Chair->GetComponentLocation();
        const FVector Way = Args.Num() > 1 ? FRotator(0., FCString::Atod(*Args[1]), 0.).Vector() : (Was - Eye).GetSafeNormal2D();
        FVector At = Was - Way * 90.;
        At.Z = Was.Z + Walker->GetSimpleCollisionHalfHeight() + 2.;
        const auto Tick = [&](FVector Velocity)
        {
            At += Velocity * Frame;
            Walker->SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
            Walker->GetCharacterMovement()->Velocity = Velocity;
            Rule->Tick(Frame);
        };
        for (int32 Wait = 0; Wait < 20; ++Wait) Tick(FVector::ZeroVector);
        for (int32 Left = FMath::RoundToInt32(FCString::Atof(*Args[0]) / Frame); Left > 0; --Left) Tick(Way * 140.);
        for (int32 Wait = 0; Wait < 90; ++Wait) Tick(FVector::ZeroVector);
        Walker->SetActorTransform(Stood, false, nullptr, ETeleportType::TeleportPhysics);
        Walker->SetActorEnableCollision(bSolid);
        UE_LOG(LogTemp, Display, TEXT("Chair film: %s went from %s to %s."), *Chair->GetStaticMesh()->GetName(), *Was.ToCompactString(),
            *Chair->GetComponentLocation().ToCompactString());
    }

    FAutoConsoleCommandWithWorldAndArgs ShowChairs(TEXT("FrontRooms.Chairs.Film"),
        TEXT("Push the task chair in front of the view along at a walk for so many seconds, or where."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ShowChairFilm));
}

#endif
