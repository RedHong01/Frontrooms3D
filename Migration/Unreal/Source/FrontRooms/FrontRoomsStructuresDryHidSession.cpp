#include "FrontRoomsStructuresDryHidSession.h"

#include "Engine/World.h"

namespace Hid = FrontRoomsGalleryDryHid;

void UFrontRoomsStructuresDryHidSession::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    CleanupHandle = FWorldDelegates::OnWorldCleanup.AddUObject(this, &ThisClass::OnWorldCleanup);
}

void UFrontRoomsStructuresDryHidSession::Deinitialize()
{
    FWorldDelegates::OnWorldCleanup.Remove(CleanupHandle);
    Attached.Reset();
    State = Hid::Session{};
    Super::Deinitialize();
}

bool UFrontRoomsStructuresDryHidSession::AttachWorld(UWorld& World, Hid::Entry Entry,
    std::optional<Hid::District> District)
{
    if (!World.IsGameWorld() || World.GetGameInstance() != GetGameInstance()) return false;
    if (Attached.Get() == &World) return true;
    if (const auto* Previous = Attached.Get()) State.ObserveWorldTime(Previous->GetTimeSeconds());
    State.EnterWorld(Entry, District, World.GetTimeSeconds());
    Attached = &World;
    return true;
}

void UFrontRoomsStructuresDryHidSession::SelectBuild(const UWorld& World,
    Hid::District District, Hid::BuildSignature Signature)
{
    if (Observe(World)) State.SelectBuild(District, Signature);
}

bool UFrontRoomsStructuresDryHidSession::Home(const UWorld& World, Hid::District District, bool bShift)
{
    return Observe(World) && State.Home(District, bShift);
}

std::optional<Hid::Frame> UFrontRoomsStructuresDryHidSession::TickFor(
    const UWorld& World, Hid::District District, float DeltaSeconds)
{
    if (!Observe(World)) return std::nullopt;
    return State.TickFor(District, World.IsPaused() ? 0.f : DeltaSeconds);
}

bool UFrontRoomsStructuresDryHidSession::SaveLamp(const UWorld& World, Hid::District District,
    Hid::LampId Lamp, const Hid::LampSnapshot& Snapshot)
{
    return Observe(World) && State.SaveLamp(District, Lamp, Snapshot);
}

std::optional<Hid::LampSnapshot> UFrontRoomsStructuresDryHidSession::RestoreLamp(const UWorld& World,
    Hid::District District, Hid::LampId Lamp) const
{
    if (Attached.Get() != &World) return std::nullopt;
    return State.RestoreLamp(District, Lamp);
}

void UFrontRoomsStructuresDryHidSession::OnWorldCleanup(UWorld* World, bool, bool)
{
    if (World && Attached.Get(true) == World)
    {
        State.ObserveWorldTime(World->GetTimeSeconds());
        State.LeaveWorld();
        Attached.Reset();
    }
}

bool UFrontRoomsStructuresDryHidSession::Observe(const UWorld& World)
{
    if (Attached.Get() != &World) return false;
    State.ObserveWorldTime(World.GetTimeSeconds());
    return true;
}
