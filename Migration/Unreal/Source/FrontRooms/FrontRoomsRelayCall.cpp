#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayRuntime.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
    // For pictures and trials: nobody has to wait for the Relay to come by itself.
    FAutoConsoleCommandWithWorldAndArgs RelayCallCommand(TEXT("FrontRooms.Relay.Call"),
        TEXT("Calls the Relay to the place this many metres in front of the player, as a noise there would (0: to the player)."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
        {
            const auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (!Player || !Player->GetPawn()) return;
            const FVector Ahead = Player->GetControlRotation().Vector().GetSafeNormal2D() * 100. * (Args.IsEmpty() ? 0. : FCString::Atod(*Args[0]));
            for (TActorIterator<AFrontRoomsProceduralWorld> Map(World); Map; ++Map)
            {
                Map->GetRelay()->HoldFirstCall(false);
                const bool bCalled = Map->GetRelay()->ForceCall(Player->GetPawn()->GetActorLocation() + Ahead, 0,
                    frontrooms::migration::relay::Cause::Device, true);
                UE_LOG(LogTemp, Display, TEXT("FrontRooms Relay: %s"), bCalled ? TEXT("called") : TEXT("takes no call now"));
            }
        }));
}

#endif
