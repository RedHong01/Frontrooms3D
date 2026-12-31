// Shows the caught television in the running game and holds it at one moment, to look at how it is drawn.
//
//   FrontRooms.Caught.Film <cart|station|office> <seconds> [seconds after TRY AGAIN] [a line for the log, as RULE: IT COMES TO SOUND.]
//   FrontRooms.Caught.Film off
//
// The frame of the catch is what the camera sees when a set is first asked for. A later moment of the same set goes on from the last one.
// The run is not caught: TRY AGAIN shows the channels, but no new run comes.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Engine/World.h"
#include "FrontRoomsCaughtTv.h"
#include "FrontRoomsProceduralWorld.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

namespace
{
    void ShowCaughtFilm(const TArray<FString>& Args, UWorld* World)
    {
        static FString Shown;
        auto* Television = UFrontRoomsCaughtTv::Get(World);
        auto* Player = World ? World->GetFirstPlayerController() : nullptr;
        auto* Hold = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Caught.TvHold"));
        if (!Television || !Player || !Hold) return;
        const bool bOff = Args.IsEmpty() || Args[0] == TEXT("off");
        if (bOff || (Television->IsOn() && Args[0] != Shown))
        {
            Television->Drop();
            Player->SetPause(false);
            Shown.Reset();
            Hold->SetWithCurrentPriority(0.f);
        }
        if (bOff) return;

        const float Seconds = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f, Back = Args.Num() > 2 ? FCString::Atof(*Args[2]) : 0.f;
        Hold->SetWithCurrentPriority(FMath::Max(Back > 0.f ? Back : Seconds, .001f));
        if (!Television->IsOn())
        {
            using ESet = frontrooms::migration::caughtTv::Set;
            const bool bOffice = Args[0] == TEXT("office");
            UFrontRoomsCaughtTv::PlaceIs(World, bOffice ? ESet::Office : Args[0] == TEXT("station") ? ESet::Station : ESet::Cart);
            UFrontRoomsCaughtTv::FCatch Catch;
            Catch.Facts = FrontRoomsCaughtTvFactsOf({bOffice ? 4 : 1, 86, 37, 1, 2}, bOffice ? EFrontRoomsCaughtVenue::Office : EFrontRoomsCaughtVenue::Maze);
            if (Args.Num() > 3) Catch.Facts.Tell(FString::Join(MakeArrayView(Args).RightChop(3), TEXT(" ")));
            Catch.Key = [] { return FString(TEXT("R")); };
            Catch.Card = FSimpleDelegate::CreateLambda([] { UE_LOG(LogTemp, Warning, TEXT("Caught film: the paper card was asked for.")); });
            if (!Television->Take(*Player, MoveTemp(Catch))) return;
            Shown = Args[0];
        }
        if (Back > 0.f) Television->TryAgain();
    }

    FAutoConsoleCommandWithWorldAndArgs ShowFilm(TEXT("FrontRooms.Caught.Film"),
        TEXT("Show one moment of the caught television: <cart|station|office> <seconds> [seconds after TRY AGAIN] [log line], or off."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ShowCaughtFilm));
}

#endif
