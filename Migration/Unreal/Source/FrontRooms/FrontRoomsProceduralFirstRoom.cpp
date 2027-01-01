#include "FrontRoomsProceduralWorld.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsFirstRoom.h"
#include "FrontRoomsHallScene.h"
#include "FrontRoomsOfficeTerminal.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationTv.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
    namespace Desk = frontrooms::migration::first_room;
    using frontrooms::migration::GridCoord;
    using frontrooms::migration::MapConstants;

    /** Along the handset from its foot, above its back: the point that is aimed at. */
    FVector PhonePoint(const UStaticMeshComponent& Handset)
    {
        return Handset.GetComponentTransform().TransformPosition(FVector(0., 0., 100. * Desk::PhoneMiddle));
    }
}

void AFrontRoomsProceduralWorld::OpenDesk()
{
    auto Room = MakeShared<FFrontRoomsFirstRoom>(Rules.bRaiseSignsIn);
    Opening->FirstRoom = Room;
    Phone->LeaveLying();
    Reception->UseTerminal();
    FString Error;
    Room->ShownPages = Room->Desk.Pages();
    auto* Monitor = Opening->Station.DeskMonitor.Get();
    auto* Terminal = Monitor ? UFrontRoomsOfficeTerminalComponent::Attach(*Monitor, Room->ShownPages, Error) : nullptr;
    if (!Terminal)
    {
        UE_LOG(LogTemp, Warning, TEXT("FrontRooms reception: no terminal on the desk, so the stair key opens the door. %s"), *Error);
        return;
    }
    Room->Terminal = Terminal;
    Terminal->OnMemoOpened.AddUObject(this, &AFrontRoomsProceduralWorld::OpenDeskPage);
    Terminal->SetDisplayActive(false, Error);   // It comes on when it is near and in view, as the offices' terminals do.
    ShowDeskWords();
}

void AFrontRoomsProceduralWorld::CloseDesk()
{
    if (!Opening || !Opening->FirstRoom) return;
    if (auto* Terminal = Opening->FirstRoom->Terminal.Get()) Terminal->Detach();
    Opening->FirstRoom.Reset();
}

const Desk::Desk* AFrontRoomsProceduralWorld::GetDesk() const
{
    return Opening && Opening->FirstRoom ? &Opening->FirstRoom->Desk : nullptr;
}

UFrontRoomsOfficeTerminalComponent* AFrontRoomsProceduralWorld::GetDeskTerminal() const
{
    return Opening && Opening->FirstRoom ? Opening->FirstRoom->Terminal.Get() : nullptr;
}

Desk::Place AFrontRoomsProceduralWorld::DeskPlace(FVector World) const
{
    const FVector Local = GetActorTransform().InverseTransformPosition(World) / 100.;
    const auto& Room = Opening->Plan.layout.station;
    return {float(Local.Y - Room.x * MapConstants::CellSizeMeters), float(Local.Z), float(Local.X - Room.y * MapConstants::CellSizeMeters)};
}

FTransform AFrontRoomsProceduralWorld::GetStandingEye(const APlayerController& Player) const
{
    const APawn* Pawn = Player.GetPawn();
    if (const auto* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr) return Camera->GetComponentTransform();
    FVector Eye;
    FRotator View;
    Player.GetPlayerViewPoint(Eye, View);
    return FTransform(View, Eye);
}

void AFrontRoomsProceduralWorld::TickDesk(APlayerController& Player, float DeltaSeconds)
{
    if (!Opening || !Opening->FirstRoom || Opening->Floor != 1) return;
    auto& Room = *Opening->FirstRoom;
    auto* Terminal = Room.Terminal.Get();
    if (!Terminal && ExitInteraction->IsStairKeyTaken()) Room.Desk.OpenWithoutTerminal();

    const bool bReaches = Terminal && Desk::ReachesReader(DeskPlace(GetStandingEye(Player).GetLocation()),
        DeskPlace(Terminal->GetScreenPose().GetLocation()));
    Room.Desk.Hold(Phone->IsRaised(), Room.bRaiseToShow, bReaches, DeltaSeconds);
    Room.Desk.FloorCheck(Opening->HallScene && Opening->HallScene->Scene.Playing(), DeltaSeconds);
    if (Room.bRaiseToShow)
    {
        Room.bRaiseToShow = false;
        Phone->RaiseOnMap(1);
    }
    ApplyDeskNews();
}

void AFrontRoomsProceduralWorld::OpenDeskPage(int32 Memo)
{
    if (!Opening || !Opening->FirstRoom || Opening->FirstRoom->ShownPages != Desk::PagesAfter) return;
    Opening->FirstRoom->Desk.OpenMemo(Memo, ExitInteraction->IsStairKeyTaken());
    if (const auto* Player = GetWorld()->GetFirstPlayerController(); Memo == Desk::CallMemo && Opening->HallScene && Player && Player->GetPawn())
        CallHall(*Player);
    ApplyDeskNews();
    ShowDeskWords();
}

void AFrontRoomsProceduralWorld::ApplyDeskNews()
{
    auto& Room = *Opening->FirstRoom;
    const auto News = Room.Desk.TakeNews();
    if (News.signedIn)
    {
        // The pass puts the way out of the lobby on the phone, as reading the plan on the wall does.
        FileReadStationPlan();
        Phone->FileStationPlan(1, Reception->IsLockedSheet());
        UE_LOG(LogTemp, Display, TEXT("FrontRooms reception: signed in, %s."), News.byRaise ? TEXT("the phone held up") : TEXT("at the terminal"));
    }
    if (News.refused) UE_LOG(LogTemp, Display, TEXT("FrontRooms reception: the lobby door was asked for without the stair key."));
    if (News.held) UE_LOG(LogTemp, Display, TEXT("FrontRooms reception: the lobby door waits for the floor check."));
    Reception->SetFloorCheck(Room.Desk.Waiting());
    if (News.opened)
    {
        Reception->UnlockByTerminal();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms reception: the lobby door is open%s."),
            !News.waited ? TEXT("") : *News.waited ? TEXT(", after the longest wait") : TEXT(", after the floor check"));
    }

    auto* Terminal = Room.Terminal.Get();
    if (!Terminal) return;
    if (const int32 Pages = Room.Desk.Pages(); Pages != Room.ShownPages && !Terminal->IsReading())
    {
        FString Error;
        if (Terminal->ShowContent(Pages, Error)) ShowDeskWords();
        else UE_LOG(LogTemp, Warning, TEXT("FrontRooms reception terminal: %s"), *Error);
        Room.ShownPages = Pages;
    }
    else if (News.opened || News.held) ShowDeskWords();
}

void AFrontRoomsProceduralWorld::ShowDeskWords()
{
    auto& Room = *Opening->FirstRoom;
    auto* Terminal = Room.Terminal.Get();
    if (!Terminal) return;
    Terminal->SetWord(TEXT("LOBBY_DOOR"), UTF8_TO_TCHAR(Desk::Words(Room.Desk.Door())));
    Terminal->SetWord(TEXT("LINE_214"), Opening->HallScene && Opening->HallScene->Scene.LineRings() ? TEXT("Ringing.") : TEXT("No answer."));
}

bool AFrontRoomsProceduralWorld::AimDeskPhone(FVector Eye, FVector Forward, const APawn* Viewer) const
{
    const auto* Handset = Opening && Opening->FirstRoom && Opening->FirstRoom->Desk.PhoneOnDesk() ? Opening->Station.DeskPhone.Get() : nullptr;
    if (!Handset || !GetWorld()) return false;
    const FVector At = PhonePoint(*Handset), To = At - Eye;
    const double Along = FVector::DotProduct(To, Forward.GetSafeNormal());
    if (Along <= 0. || To.SizeSquared() > FMath::Square(UFrontRoomsPlayerPhoneComponent::Reach) ||
        To.SizeSquared() - Along * Along > FMath::Square(100. * Desk::PhoneOffRay)) return false;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsDeskPhoneAim), false, Viewer);
    return !GetWorld()->LineTraceTestByChannel(Eye, At + FVector::UpVector * 3., ECC_Visibility, Query);
}

bool AFrontRoomsProceduralWorld::TakeDeskPhone()
{
    if (!Opening || !Opening->FirstRoom || !Opening->FirstRoom->Desk.TakePhone()) return false;
    if (auto* Handset = Opening->Station.DeskPhone.Get()) Handset->SetVisibility(false);
    Phone->TakeLying();
    // The room it is taken in goes on it now, so that a plan filed below names that room.
    LastPhoneCell.Reset();
    if (const auto* Player = GetWorld()->GetFirstPlayerController(); Player && Player->GetPawn())
        TrackPhoneLocation(Player->GetPawn()->GetActorLocation(), 0.f);
    Opening->FirstRoom->bRaiseToShow = true;
    UE_LOG(LogTemp, Display, TEXT("FrontRooms reception: the guard's phone was taken."));
    ApplyDeskNews();
    return true;
}

const TCHAR* AFrontRoomsProceduralWorld::DescribeTerminalUse(const UFrontRoomsOfficeTerminalComponent& Terminal) const
{
    const auto* Room = &Terminal == GetDeskTerminal() ? Opening->FirstRoom.Get() : nullptr;
    if (!Room || Room->Desk.SignedIn()) return TEXT("READ SCREEN");
    return Room->bAskedForRaise && Room->Desk.AsksForRaise() ? TEXT("HOLD UP THE VISITOR PHONE") : TEXT("SIGN IN");
}

bool AFrontRoomsProceduralWorld::UseDeskTerminal(const UFrontRoomsOfficeTerminalComponent& Terminal)
{
    if (&Terminal != GetDeskTerminal()) return false;
    if (Opening->FirstRoom->Desk.AsksForRaise())
    {
        Opening->FirstRoom->bAskedForRaise = true;
        return true;
    }
    // Its first use silences the television; the picture plays on.
    if (auto* Tv = Opening->Station.Television.Get()) Tv->Mute();
    return false;
}

bool AFrontRoomsProceduralWorld::IsOutOfFirstRoom(FIntPoint Cell) const
{
    const auto& Layout = Opening->Plan.layout;
    if (Layout.InStation({Cell.X, Cell.Y})) return false;
    for (const FIntPoint Step : {FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1)})
    {
        const FIntPoint Next = Cell + Step;
        if (!Layout.InStation({Next.X, Next.Y})) continue;
        const auto Way = RelayPassage(Cell, Next);
        if (Way.kind != frontrooms::migration::EdgeKind::Window && Way.cost <= 0.f) return false;
    }
    return true;
}
