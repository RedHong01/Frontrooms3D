// Plays an unlock in the running game and holds the world at one moment of it, to look at how it is drawn.
//
//   FrontRooms.Unlock.Film <exit|reception> <seconds>
//   FrontRooms.Unlock.Film where
//   FrontRooms.Unlock.Film off
//
// Stand at the locked door and look at its lock. The keys are taken by the use a player makes, wherever they lie. A later
// moment of the same unlock goes on from the last one. "where" writes to the log where to stand.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStreamedDoor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    struct FUnlockFilm
    {
        TWeakObjectPtr<UWorld> World;
        FDelegateHandle Watch;
        FString Take;
        double StartedAt = 0.;
        double HoldAt = 0.;

        static FHitResult On(UPrimitiveComponent& Part, FVector At)
        {
            FHitResult Hit(Part.GetOwner(), &Part, At, FVector::UpVector);
            Hit.bBlockingHit = true;
            return Hit;
        }

        void Off()
        {
            if (Watch.IsValid()) FWorldDelegates::OnWorldPostActorTick.Remove(Watch);
            Watch.Reset();
            if (const auto* At = World.Get()) UGameplayStatics::SetGlobalTimeDilation(At, 1.f);
            World.Reset();
            Take.Reset();
        }

        static void Where(const AFrontRoomsProceduralWorld& Map, const TCHAR* Name, FFrontRoomsDoorEdgeKey Edge)
        {
            constexpr double Tile = 300.;
            const FVector Middle((Edge.Cell.Y + .5) * Tile + (Edge.bNorth ? Tile * .5 : 0.),
                (Edge.Cell.X + .5) * Tile + (Edge.bNorth ? 0. : Tile * .5), 0.);
            const FVector At = Map.GetActorTransform().TransformPosition(Middle);
            const auto* Door = Map.FindLoadedDoor(Edge);
            const FVector Normal = Door ? Door->GetActorRightVector() : FVector(Edge.bNorth ? 1. : 0., Edge.bNorth ? 0. : 1., 0.);
            UE_LOG(LogTemp, Display, TEXT("Unlock film: %s door at %s, its +Y is %s, %s. Handle side %s."), Name, *At.ToCompactString(),
                *Normal.ToCompactString(), Door ? TEXT("loaded") : TEXT("not loaded"),
                Door ? *Door->GetActorTransform().TransformPosition(FVector(92., 0., 100.)).ToCompactString() : TEXT("unknown"));
        }

        void Show(const TArray<FString>& Args, UWorld* InWorld)
        {
            if (Args.IsEmpty() || !InWorld || Args[0] == TEXT("off"))
            {
                Off();
                return;
            }
            AFrontRoomsProceduralWorld* Map = nullptr;
            for (TActorIterator<AFrontRoomsProceduralWorld> It(InWorld); It; ++It) Map = *It;
            auto* Player = InWorld->GetFirstPlayerController();
            auto* Gate = Map ? Map->GetExitInteraction() : nullptr;
            auto* Reception = Map ? Map->GetReception() : nullptr;
            if (!Gate || !Reception || !Player || !Player->PlayerCameraManager) return;
            if (Args[0] == TEXT("where"))
            {
                Where(*Map, TEXT("exit"), Map->GetExitDoorEdge());
                Where(*Map, TEXT("reception"), Map->GetReceptionEdge(0));
                return;
            }

            const bool bExit = Args[0] == TEXT("exit");
            const double Seconds = Args.Num() > 1 ? FCString::Atod(*Args[1]) : 0.;
            const bool bGoesOn = World.Get() == InWorld && Take == Args[0] && Seconds >= HoldAt;
            if (!bGoesOn)
            {
                Off();
                auto* Door = Map->FindLoadedDoor(bExit ? Map->GetExitDoorEdge() : Map->GetReceptionEdge(0));
                const auto* Station = Map->GetOpeningStation();
                const auto* Environment = Map->GetExitEnvironment();
                if (!Door || !Station || !Environment)
                {
                    UE_LOG(LogTemp, Warning, TEXT("Unlock film: that door is not loaded here."));
                    return;
                }
                const auto Take1 = [](UPrimitiveComponent* Target, TFunctionRef<void(FVector, const FHitResult&)> Use)
                {
                    if (!Target) return;
                    const FVector At = Target->Bounds.Origin;
                    Use(At + FVector::UpVector * 40., On(*Target, At));
                };
                if (bExit && !Gate->HasStairKey())
                    Take1(Environment->StairKeyTarget.Get(), [&](FVector Eye, const FHitResult& Hit) { Gate->HandleUse(nullptr, Eye, Hit); });
                if (!bExit && !Reception->HasKey())
                {
                    Take1(Station->PlacardTarget.Get(), [&](FVector Eye, const FHitResult& Hit)
                    {
                        Reception->HandleUse(nullptr, Eye, -FVector::UpVector, Hit);
                        Reception->TickPlayer(nullptr, Eye, -FVector::UpVector, Hit, 0.f, 5.f);
                        Reception->HandleUse(nullptr, Eye, -FVector::UpVector, Hit);
                    });
                    Take1(Station->KeyTarget.Get(), [&](FVector Eye, const FHitResult& Hit)
                    {
                        Reception->HandleUse(nullptr, Eye, -FVector::UpVector, Hit);
                    });
                }
                FVector Eye;
                FRotator Facing;
                Player->PlayerCameraManager->GetCameraViewPoint(Eye, Facing);
                auto* Leaf = Door->FindComponentByClass<UPrimitiveComponent>();
                if (!Leaf) return;
                FHitResult Hit = On(*Leaf, Door->GetActorTransform().TransformPosition(FVector(90., 0., 100.)));
                Hit.HitObjectHandle = FActorInstanceHandle(Door);
                const bool bUsed = bExit ? Gate->HandleUse(Player, Eye, Hit) : Reception->HandleUse(Player, Eye, Facing.Vector(), Hit);
                if (!bUsed || !(bExit ? Gate->IsUnlockInProgress() : Reception->IsUnlockInProgress()))
                {
                    UE_LOG(LogTemp, Warning, TEXT("Unlock film: the lock does not turn (key %d, eye %s, lock %s)."),
                        bExit ? Gate->HasStairKey() : Reception->HasKey(), *Eye.ToCompactString(), *Hit.ImpactPoint.ToCompactString());
                    return;
                }
                World = InWorld;
                Take = Args[0];
                StartedAt = InWorld->GetTimeSeconds();
                Watch = FWorldDelegates::OnWorldPostActorTick.AddLambda([this](UWorld* Ticked, ELevelTick, float)
                {
                    if (Ticked == World.Get() && Ticked->GetTimeSeconds() - StartedAt >= HoldAt - .001)
                        UGameplayStatics::SetGlobalTimeDilation(Ticked, .0001f);
                });
            }
            HoldAt = Seconds;
            UGameplayStatics::SetGlobalTimeDilation(InWorld, 1.f);
        }
    };

    FUnlockFilm Film;

    FAutoConsoleCommandWithWorldAndArgs ShowFilm(TEXT("FrontRooms.Unlock.Film"),
        TEXT("Show one moment of an unlock: <exit|reception> <seconds>, where, or off."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World) { Film.Show(Args, World); }));
}

#endif
