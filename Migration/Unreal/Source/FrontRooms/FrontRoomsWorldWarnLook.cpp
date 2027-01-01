#include "FrontRoomsProceduralWarnLook.h"
#include "FrontRoomsProceduralWayfinding.h"
#include "FrontRoomsProceduralWorld.h"

#include "Components/PointLightComponent.h"
#include "Engine/World.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayBody.h"
#include "GameFramework/PlayerController.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "../../../UnrealCore/FrontRoomsWarnLook.hpp"

namespace Look = frontrooms::migration::warn_look;
using frontrooms::migration::GridCoord;

namespace
{
    Look::Map ReadLookMap(const AFrontRoomsProceduralWorld& World)
    {
        const FFrontRoomsWarnMap Read(World);
        Look::Map Map;
        Map.built = [Read](GridCoord Cell) { return Read.IsBuilt({Cell.x, Cell.y}); };
        Map.passage = [Read](GridCoord From, GridCoord To) { return Read.PassageOf({From.x, From.y}, {To.x, To.y}); };
        Map.opening = [Read](GridCoord Cell, int Side)
        {
            const FVector2f Opening = Read.OpeningOn({Cell.x, Cell.y}, Side);
            return Look::Opening{Opening.X, Opening.Y};
        };
        Map.ceiling = [Read](GridCoord Cell) { return Read.CeilingOf({Cell.x, Cell.y}); };
        Map.printed = [Read](GridCoord Cell) { return Read.IsPapered({Cell.x, Cell.y}); };
        Map.lampShare = [Read](GridCoord Cell) { return Read.LampShareOf({Cell.x, Cell.y}); };
        Map.station = [&World](GridCoord Cell) { return World.IsFirstRoomCell({Cell.x, Cell.y}); };
        Map.way = [&World] { return World.ReadRelayWay(); };
        return Map;
    }
}

/** The look in one run: its rules on this world's map, and the small cool light they give the Relay in the dark it makes itself. */
struct FFrontRoomsWorldWarnLook
{
    explicit FFrontRoomsWorldWarnLook(const AFrontRoomsProceduralWorld& World) : Rules(ReadLookMap(World)) { Rules.Begin(); }
    ~FFrontRoomsWorldWarnLook()
    {
        if (auto* Lamp = Light.Get()) Lamp->DestroyComponent();
    }

    // In front of its lens and in Unity's units, so that no darkness ever hides it. 0 or no body: off at once.
    void Shine(AActor& World, const AFrontRoomsRelayActor* Relay, float Intensity)
    {
        FVector Lens, Forward;
        const auto* Body = Relay && Intensity > 0.f && !Relay->IsHidden() ? Relay->FindComponentByClass<UFrontRoomsRelayBodyComponent>() : nullptr;
        if (!Body || !Body->GetBodyLocator(TEXT("lens"), Lens, Forward))
        {
            if (auto* Lamp = Light.Get()) Lamp->SetVisibility(false);
            return;
        }
        if (!Light.IsValid())
        {
            auto* Lamp = NewObject<UPointLightComponent>(&World, NAME_None, RF_Transient);
            Lamp->SetupAttachment(World.GetRootComponent());
            Lamp->SetMobility(EComponentMobility::Movable);
            Lamp->SetIntensityUnits(ELightUnits::Candelas);
            Lamp->SetLightColor(FLinearColor::FromSRGBColor(FColor(199, 219, 255)));
            Lamp->SetAttenuationRadius(240.f);
            Lamp->SetCastShadows(false);
            Lamp->SetVolumetricScatteringIntensity(0.f);
            Lamp->RegisterComponent();
            Light = Lamp;
        }
        Light->SetWorldLocation(Lens + Forward * 25.);
        Light->SetIntensity(Intensity * FrontRoomsPhotometry::CandelaPerUnityIntensity);
        Light->SetVisibility(true);
    }

    Look::WarnLook Rules;
    TWeakObjectPtr<UPointLightComponent> Light;
};

const Look::WarnLook* AFrontRoomsProceduralWorld::ReadWarnLook() const
{
    return WarnLook ? &WarnLook->Rules : nullptr;
}

void AFrontRoomsProceduralWorld::TickWarnLook(const FFrontRoomsWayfindingFrame& Frame, FVector PlayerFeet, float DeltaSeconds, bool bReduceMotion)
{
    if (!Rules.bWarnLook || !RelayRun) return;
    TRACE_CPUPROFILER_EVENT_SCOPE(FrontRoomsWarnLookRules);
    if (!WarnLook) WarnLook = MakeShared<FFrontRoomsWorldWarnLook>(*this);

    const FTransform& Map = GetActorTransform();
    const auto Metres = [](FVector Local) { return frontrooms::migration::relay::Point{float(Local.Y * .01), float(Local.Z * .01), float(Local.X * .01)}; };
    Look::Input Now;
    Now.seconds = DeltaSeconds;
    Now.revision = static_cast<int>(Frame.TopologyRevision);
    Now.playerAt = Metres(Map.InverseTransformPosition(PlayerFeet));
    bool bWalks = false;
    // Floor 1's scene behind the glass is seen as the Relay itself is: the hall turns with it.
    const auto* Staged = GetStagedRelay();
    if (const auto* Relay = Staged ? Staged : GetRelayOnFloor(&bWalks))
    {
        Now.staged = Staged != nullptr;
        Now.relayAt = Metres(Map.InverseTransformPosition(Relay->GetActorLocation()));
        Now.heading = Metres(Map.InverseTransformVectorNoScale(Relay->GetActorForwardVector()) * 100.);
        Now.walking = bWalks;
        Now.hasBody = !Relay->IsHidden();
        Now.ownLamp = RelayLampLevel(FFrontRoomsWarnMap(*this).CellAt(Relay->GetActorLocation()));
    }
    Now.phoneRaise = Phone ? Phone->GetLift() : 0.f;
    Now.reduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
    Now.reduceMotion = bReduceMotion;
    Now.lampsFail = IsRelayInLamps();
    WarnLook->Rules.Tick(Now);
}

void AFrontRoomsProceduralWorld::ShowWarnLook(float DeltaSeconds)
{
    if (!WarnLook) return;
    TRACE_CPUPROFILER_EVENT_SCOPE(FrontRoomsWarnLookRecord);
    using FPicture = UFrontRoomsWarnLookSubsystem;
    using FSquare = FrontRoomsAirRenderer::FWarnSquare;
    const Look::Record& Now = WarnLook->Rules.Now();
    const auto* Relay = GetStagedRelay() ? GetStagedRelay() : GetRelayOnFloor();
    WarnLook->Shine(*this, Relay, FPicture::IsEnabled() ? Now.relayLight : 0.f);

    auto* Picture = GetWorld()->GetSubsystem<FPicture>();
    const auto* Player = GetWorld()->GetFirstPlayerController();
    if (!Picture || !Player || (Now.inUse == 0 && !Now.HasScreen())) return;
    FVector Eye;
    FRotator Facing;
    Player->GetPlayerViewPoint(Eye, Facing);

    FPicture::FRecord Record;
    Record.MapCorner = FPicture::PictureMetres(GetActorLocation());
    Record.MiddleSquare = FIntPoint(Now.middle.x, Now.middle.y);
    Record.Clock = Now.clock;
    Record.bReduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
    Record.PursuerLoss = Now.relayLoss;
    if (Relay) Record.PursuerLight = FPicture::PursuerLight(*Relay);
    Record.Age = Now.age;
    Record.Tube = Now.tube;
    Record.Bend = Now.bend;
    Picture->TurnBed(Record, Facing.Vector(), DeltaSeconds);
#if !UE_BUILD_SHIPPING
    Record.Debug = Picture->Stage.Debug;
#endif
    if (Now.inUse > 0)
    {
        // The rules lay their squares out as the shader reads them. How bright the lamps are and what the walls' arrows show is known here only.
        static_assert(sizeof(FSquare) == sizeof(Look::Square) && FPicture::FRecord::Side * FPicture::FRecord::Side == frontrooms::migration::wayfinding::Slots);
        static_assert(STRUCT_OFFSET(FSquare, Arrow) == offsetof(Look::Square, arrow) && STRUCT_OFFSET(FSquare, Cell) == offsetof(Look::Square, cell));
        Record.Squares.SetNumUninitialized(static_cast<int32>(Now.squares.size()));
        FMemory::Memcpy(Record.Squares.GetData(), Now.squares.data(), Record.Squares.NumBytes());
        for (const auto& Chunk : Chunks)
            for (const auto& Lamp : Chunk.Value.Lighting.Fixtures)
                if (FSquare& Square = Record.Squares[FPicture::FRecord::Index(Lamp.Cell)]; Square.Cell == Lamp.Cell)
                    Square.LampCeiling = (Square.LampCeiling & 0xFFFF0000u) | Look::Share16(Lamp.Level());
        if (const auto Arrows = GetWallArrows(); Arrows.Num() == Record.Squares.Num())
            for (int32 Slot = 0; Slot < Arrows.Num(); ++Slot)
                if (Record.Squares[Slot].Sides & Look::Square::InUse)
                {
                    const FColor Arrow = Arrows[Slot];
                    Record.Squares[Slot].Arrow = Arrow.R | uint32(Arrow.G) << 8 | uint32(Arrow.B) << 16 | uint32(Arrow.A) << 24;
                }
    }
    if (Now.age > 0.f && Now.age < Now.ageSeconds) Picture->FillScreenLamps(Record, *this, Eye);
    Picture->Show(MoveTemp(Record));
}

void AFrontRoomsProceduralWorld::ResetWarnLook(bool bNewRun)
{
    if (!WarnLook) return;
    // The next floor's squares are other squares: nothing of this one may lie on it for a moment.
    if (bNewRun) WarnLook.Reset();
    else
    {
        WarnLook->Rules.Clear();
        WarnLook->Shine(*this, nullptr, 0.f);
    }
    if (auto* Picture = GetWorld() ? GetWorld()->GetSubsystem<UFrontRoomsWarnLookSubsystem>() : nullptr) Picture->Hide();
}
