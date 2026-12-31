#include "FrontRoomsStreamedDoor.h"

#include "FrontRoomsDoorBreakKits.h"
#include "FrontRoomsProceduralWorld.h"

// What a door sheds, and what it needs at hand, when the pursuer breaks it down.

// FrontRoomsDoorBreakRecords: the edge as one number, and its rolls by salt. 1 picks the split, 2 the throw, 3 the dust.
uint64 AFrontRoomsStreamedDoor::BreakEdge() const
{
    return (static_cast<uint64>(static_cast<uint32>(EdgeKey.Cell.X)) << 33) |
        (static_cast<uint64>(static_cast<uint32>(EdgeKey.Cell.Y) & 0x7fffffffu) << 1) | uint64(!EdgeKey.bNorth);
}

uint32 AFrontRoomsStreamedDoor::BreakRoll(uint64 Edge, uint64 Salt)
{
    uint64 Mix = Edge * 0x9E3779B97F4A7C15ull ^ Salt * 0xC2B2AE3D27D4EB4Full;
    Mix = (Mix ^ (Mix >> 30)) * 0xBF58476D1CE4E5B9ull;
    Mix = (Mix ^ (Mix >> 27)) * 0x94D049BB133111EBull;
    return static_cast<uint32>(Mix ^ (Mix >> 31));
}

void AFrontRoomsStreamedDoor::PrepareBreak() const
{
    if (!bHasAuthoredAppearance || bRelayProtected || bBroken) return;
    UFrontRoomsDoorBreakKits::FDoor Door;
    const bool bOffice = DoorFinish == EFrontRoomsDoorFinish::Office, bBackOfHouse = DoorFinish == EFrontRoomsDoorFinish::BackOfHouse;
    Door.bWard = IsRunGoal();
    Door.bWoodFrame = !bOffice && !bBackOfHouse && !Door.bWard;
    Door.Bodies.Add(bBackOfHouse ? TEXT("Kit_DoorLeafBreak_SteelLouvre_DA") : Door.bWard ? TEXT("Kit_DoorLeafBreak_Ward_DA")
        : TEXT("Kit_DoorLeafBreak_Veneer_DA"));
    Door.Face = bBackOfHouse ? TEXT("Door_BackOfHouse_Map") : Door.bWard ? TEXT("Prop_WoodLaminate")
        : bOffice ? TEXT("Door_Veneer_OfficeMap") : TEXT("Door_Veneer");
    Door.Family = UsesSteelBreakFamily() ? EFrontRoomsDoorDebrisFamily::Steel : EFrontRoomsDoorDebrisFamily::Veneer;
    const uint64 Edge = BreakEdge();
    Door.Motif = BreakRoll(Edge, 1) % 3u;
    Door.Throw = FFrontRoomsDoorDebris::ThrowVariant(Edge, Door.Family);
    UFrontRoomsDoorBreakKits::Prepare(GetWorld(), Door);
}

bool AFrontRoomsStreamedDoor::ShedsDust() const
{
    // A leaf that never shows its damage sheds nothing either.
    return bHasAuthoredAppearance && (DoorFinish != EFrontRoomsDoorFinish::Reception ||
        frontrooms::migration::reception_door::IsTall(OpeningTopCm));
}

FFrontRoomsDoorDust::FDoor AFrontRoomsStreamedDoor::DustDoor() const
{
    const uint64 Edge = BreakEdge();
    const auto* Map = Cast<AFrontRoomsProceduralWorld>(GetOwner());
    FFrontRoomsDoorDust::FDoor Door;
    Door.Family = UsesSteelBreakFamily() ? EFrontRoomsDoorDebrisFamily::Steel : EFrontRoomsDoorDebrisFamily::Veneer;
    Door.Motif = BreakRoll(Edge, 1) % 3u;
    Door.Seed = BreakRoll(Edge, 3) ^ static_cast<uint32>(Map ? Map->GetOpeningFloorSeed() : 0);
    Door.BurstSign = DamageSourceSide == 0.f ? SwingDirection : -DamageSourceSide;
    Door.OpeningTopCm = OpeningTopCm;
    Door.bWoodFrame = DoorFinish == EFrontRoomsDoorFinish::Lobby;
    Door.bLaminate = IsRunGoal();
    return Door;
}

void AFrontRoomsStreamedDoor::RestoreDust()
{
    if (RelayDamage < 1 || !ShedsDust()) return;
    DoorDust.Restore(*GetRootComponent(), DustDoor(), RelayDamage, bBroken, Angle);
    SetActorTickEnabled(true);
}
