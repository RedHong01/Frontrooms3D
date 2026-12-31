#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
// A map that is put up a little every frame must end up exactly like one that is built in one call, and so must one that
// was put up behind the title. The player must never get near a chunk that is not finished yet.

#include "FrontRoomsProceduralStreaming.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsProceduralRun.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsStreamedParts.h"
#include "FrontRoomsStreamedWindow.h"
#include "GameFramework/Pawn.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/Crc.h"
#include "Misc/ScopeExit.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "../../../UnrealCore/FrontRoomsTitleStream.hpp"
#include "../../../UnrealCore/FrontRoomsTitleWarmup.hpp"

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FFrontRoomsStreamedMapTest, "FrontRooms.Streaming.SteppedMap",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FFrontRoomsStreamedMapTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
    Names = {TEXT("Walk20656951"), TEXT("Walk2554"), TEXT("Walk90125"), TEXT("Floor20656951"), TEXT("Floor2554"), TEXT("Run20656951"),
        TEXT("WalkRunRooms20656951"), TEXT("WalkRunRooms2554"), TEXT("WalkRunRooms90125"), TEXT("WalkRunRooms1234567"),
        TEXT("FloorRunRooms20656951"), TEXT("Lobby20656951"), TEXT("Title20656951"), TEXT("Title2554"),
        // the same with the rules that the game modes play
        TEXT("WalkRules20656951"), TEXT("WalkRules2554"), TEXT("FloorRules20656951"), TEXT("LobbyRules20656951"),
        TEXT("TitleRules20656951"), TEXT("FloorRunRoomsRules20656951")};
    Commands = Names;
}

bool FFrontRoomsStreamedMapTest::RunTest(const FString& Case)
{
    using namespace frontrooms::migration;
    constexpr double ChunkCm = MapConstants::ChunkSizeMeters * 100., CellCm = MapConstants::CellSizeMeters * 100.;
    constexpr int32 Side = 5, FrameLimit = 20000;
    const bool bRunRooms = Case.Contains(TEXT("RunRooms")), bRules = Case.Contains(TEXT("Rules"));
    const int32 Seed = FCString::Atoi(*Case.RightChop(Case.FindLastCharByPredicate([](TCHAR C) { return !FChar::IsDigit(C); }) + 1));

    enum class EMode { Whole, ChunkByChunk, Stepped, WholeDash, Dash };
    static const TCHAR* const Modes[] = {TEXT("whole"), TEXT("chunk by chunk"), TEXT("stepped"), TEXT("whole dash"), TEXT("dash")};
    using FQueue = AFrontRoomsProceduralWorld::FStreamQueue;

    // Where the title prepares the first rooms, as AFrontRoomsTitleCamera::BuildWarmupSlot has it.
    const bool bTitle = Case.StartsWith(TEXT("Title"));
    const bool bLobby = Case.StartsWith(TEXT("Lobby"));  // the campaign's first floor, which has a lobby in place of the stairs
    constexpr double DoorNorth = TitleWarmup::SlotDoorMetres * 100.;
    constexpr double RearNorth = DoorNorth - TitleStream::RoomCount * TitleStream::Length * 100.;
    const FVector Parking(0., TitleWarmup::SlotEastMetres * 100., 0.), StandIn(DoorNorth - 300., 25650., 162.);

    const auto Play = [&](EMode Mode, TFunctionRef<bool(UWorld&, AFrontRoomsProceduralWorld&, FQueue&)> Body)
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        if (!TestNotNull(TEXT("World"), World)) return false;
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        ON_SCOPE_EXIT
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
            // A case builds up to five whole maps. They would all stay in memory until every test of the process is through.
            CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
        };
        auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
        if (!TestNotNull(TEXT("Map"), Map)) return false;
        Map->Seed = Seed;
        Map->ChunkRadius = 2;
        Map->bFollowPlayer = false;
        Map->bUseAuthoredModules = true;
        Map->bUseReceptionOpening = true;
        Map->bUseExitSequence = true;
        Map->bUseRunRooms = bRunRooms;
        if (bRunRooms) Map->Tier = 3;
        if (bRules)
        {
            Map->Rules = FFrontRoomsGameRules::Current();
            Map->Rules.bRunRooms = bRunRooms;
        }
        if (bTitle)
        {
            const FVector Away = Mode == EMode::Whole ? FVector::ZeroVector : Parking;
            Map->SetActorLocation(Away);
            Map->ConfigureTitleHandoff(StandIn, DoorNorth, RearNorth, Away);
            return Body(*World, *Map, Map->StreamQueue());
        }
        if (bLobby) Map->ConfigureTitleHandoff(StandIn, DoorNorth, RearNorth, FVector::ZeroVector);
        if (!TestTrue(TEXT("The opening is planned and the first rooms stand"),
            Map->PrepareOpening() && Map->RefreshAtWorldLocation(Map->GetPreviewSpawnWorldLocation()))) return false;
        // From here on every zone that is met for the first time may be dealt a corridor.
        if (bRunRooms) Map->LatchRunRoomFirstSend(true);
        FQueue& Queue = Map->StreamQueue();
        Queue.bInTick = Mode == EMode::Stepped || Mode == EMode::Dash;
        return Body(*World, *Map, Queue);
    };

    // What the tick of the map does for its rooms.
    const auto Follow = [](AFrontRoomsProceduralWorld& Map, FVector Focus)
    {
        Map.RefreshStream(Focus, 1);
        Map.RefreshWallRows();
    };

    const auto CorridorOf = [](const AFrontRoomsProceduralWorld& Map)
    {
        return Map.RuntimeRunRooms && Map.RuntimeRunRooms->Floor ? Map.RuntimeRunRooms->Floor->Planner.Room() : nullptr;
    };

    const auto ChunkOf = [](const AFrontRoomsProceduralWorld& Map, FVector Focus)
    {
        const FVector Local = Map.GetActorTransform().InverseTransformPosition(Focus);
        return FIntPoint(FMath::FloorToInt32(Local.Y / ChunkCm), FMath::FloorToInt32(Local.X / ChunkCm));
    };

    // Everything that stands, what the rules know about it, and what a player would bump into.
    const auto Describe = [&](UWorld& World, AFrontRoomsProceduralWorld& Map)
    {
        // The stock fog stands in for a few frames until the map's own air is ready, however the map was built (see FrontRooms.Air).
        for (int32 Frame = 0; Frame < 4 && !Map.GetAirReport().bMarchTransport; ++Frame)
        {
            if (FApp::CanEverRender()) FlushRenderingCommands();
            Map.RefreshWallRows();
        }
        TArray<FString> Lines = ListFrontRoomsStreamedParts(World, Map.GetActorTransform(), [](const AActor&) { return false; });
        // Dust stays for a while around the lamps the player came past, so it tells about the way and not about the map.
        Lines.RemoveAll([](const FString& Line) { return Line.Contains(TEXT("M_FrontRoomsFixtureDust")); });
        const auto Hash = [](const auto& Values)
        {
            return FCrc::MemCrc32(Values.data(), static_cast<int32>(Values.size() * sizeof(Values[0])));
        };
        for (const auto& Entry : Map.Chunks)
        {
            const auto& Chunk = Entry.Value;
            const ChunkSnapshot& Data = *Chunk.Snapshot;
            const int32* Tier = Map.ChunkGenerationTiers.Find(Entry.Key);
            FString Line = FString::Printf(TEXT("chunk %s revision %d tier %d/%d cells %08x %08x %08x %08x %08x %08x %08x rooms %d/%d"),
                *Entry.Key.ToString(), Data.revision, Data.tier, Tier ? *Tier : -1, Hash(Data.height), Hash(Data.east), Hash(Data.north),
                Hash(Data.west), Hash(Data.south), Hash(Data.lamp), Hash(Data.pillar), static_cast<int32>(Data.rooms.size()), Chunk.AuthoredRooms);
            Line += FString::Printf(TEXT(" shell %d props %d furniture %d trim %d grades %d west %d south %d doors %d windows %d terminal %d"),
                Chunk.Components.Num(), Chunk.ModuleProps.Num(), Chunk.FurnishedProps.Num(), Chunk.OfficeTransitionParts.Num(),
                Chunk.OfficeGrades.Num(), Chunk.WestPerimeter.Num(), Chunk.SouthPerimeter.Num(), Chunk.DoorEdges.Num(),
                Chunk.WindowEdges.Num(), Chunk.OfficeTerminal != nullptr);
            for (const FVector& Relay : Chunk.RelayEntries) Line += TEXT(" entry ") + Relay.ToString();
            for (const auto& Marker : Chunk.RoomMarkers.Placements)
                Line += FString::Printf(TEXT(" marker %s %d %.3f"), *Marker.Cell.ToString(), Marker.Tile, Marker.Yaw);
            Lines.Add(Line);
            for (const auto& Lamp : Chunk.Lighting.Fixtures)
                Lines.Add(FString::Printf(TEXT("lamp %s %s %s lumens %.3f range %.3f fade %.3f group %d gain %.3f"), *Lamp.Cell.ToString(),
                    *Lamp.RelativeLightLocation.ToString(), *Lamp.Color.ToString(), Lamp.Lumens, Lamp.Range, Lamp.DistanceFade,
                    Lamp.StartGroup, Lamp.StartGain));
            // Only those within 24 m of the player have parts.
            for (int32 Index = 0; Index < Chunk.WallDevices.Hidden.Num(); ++Index)
            {
                const auto& Device = Chunk.WallDevices.Fixtures[Index];
                Lines.Add(FString::Printf(TEXT("device %s kit %d class %d at %.4f,%.4f,%.4f facing %.3f,%.3f,%.3f roll %.4f tilt %.4f/%.4f finish %d/%d flags %d hidden %d"),
                    *Entry.Key.ToString(), static_cast<int32>(Device.kit), static_cast<int32>(Device.cls), Device.position.x, Device.position.y,
                    Device.position.z, Device.normal.x, Device.normal.y, Device.normal.z, Device.roll, Device.tilt, Device.screwRoll,
                    static_cast<int32>(Device.plate), static_cast<int32>(Device.device), Device.flags, Chunk.WallDevices.Hidden[Index] ? 1 : 0));
            }
        }
        for (const auto& Entry : Map.LoadedDoors)
            Lines.Add(FString::Printf(TEXT("door %s%s at %s locked %d"), *Entry.Key.Cell.ToString(), Entry.Key.bNorth ? TEXT("N") : TEXT("E"),
                *Entry.Value->GetActorTransform().GetRelativeTransform(Map.GetActorTransform()).ToString(), Entry.Value->IsOpeningLocked()));
        for (const auto& Entry : Map.LoadedWindows)
            Lines.Add(FString::Printf(TEXT("window %s%s at %s"), *Entry.Key.Cell.ToString(), Entry.Key.bNorth ? TEXT("N") : TEXT("E"),
                *Entry.Value->GetActorTransform().GetRelativeTransform(Map.GetActorTransform()).ToString()));
        if (const auto* Room = CorridorOf(Map))
            Lines.Add(FString::Printf(TEXT("corridor of %d cells from %d,%d to %d,%d, built %d"), static_cast<int32>(Room->cells.size()),
                Room->cells.front().x, Room->cells.front().y, Room->Goal().x, Room->Goal().y, Map.IsRunRoomBuilt()));
        // From the middle of every cell: down to the floor and one cell each way.
        const FIntPoint First = Map.ActiveChunk - FIntPoint(Side / 2, Side / 2);
        for (int32 Y = 0; Y < Side * MapConstants::ChunkCells; ++Y)
        for (int32 X = 0; X < Side * MapConstants::ChunkCells; ++X)
        {
            const FIntPoint Cell = First * MapConstants::ChunkCells + FIntPoint(X, Y);
            const FVector From((Cell.Y + .5) * CellCm, (Cell.X + .5) * CellCm, 100.);
            FString Line = TEXT("hit ") + Cell.ToString();
            for (const FVector& Way : {FVector(0, 0, -150), FVector(CellCm, 0, 0), FVector(-CellCm, 0, 0), FVector(0, CellCm, 0), FVector(0, -CellCm, 0)})
            {
                FHitResult Hit;
                const bool bHit = World.LineTraceSingleByChannel(Hit, Map.GetActorTransform().TransformPosition(From),
                    Map.GetActorTransform().TransformPosition(From + Way), ECC_Pawn);
                Line += bHit ? FString::Printf(TEXT(" %.1f"), Hit.Distance) : TEXT(" -");
            }
            Lines.Add(Line);
        }
        Lines.Sort();
        return Lines;
    };

    const auto Same = [&](const FString& What, const TArray<FString>& Expected, const TArray<FString>& Actual)
    {
        int32 Differences = 0;
        TMap<FString, int32> Kinds;
        const auto Report = [&](const TCHAR* Side_, const FString& Line)
        {
            ++Differences;
            FString Kind;
            for (const TCHAR Letter : Line)
                if (!FChar::IsDigit(Letter) && Letter != TEXT('-') && Kind.Len() < 160) Kind += Letter;
            if (++Kinds.FindOrAdd(Kind) <= 2 && Kinds.Num() <= 12)
                AddError(FString::Printf(TEXT("%s, only in the %s map: %s"), *What, Side_, *Line.Left(420)));
        };
        int32 A = 0, B = 0;
        while (A < Expected.Num() || B < Actual.Num())
        {
            const int32 Order = A == Expected.Num() ? 1 : B == Actual.Num() ? -1 : Expected[A].Compare(Actual[B], ESearchCase::CaseSensitive);
            if (Order == 0) { ++A; ++B; }
            else if (Order < 0) Report(TEXT("whole"), Expected[A++]);
            else Report(TEXT("other"), Actual[B++]);
        }
        TestEqual(What + TEXT(": lines that differ"), Differences, 0);
        return Differences == 0;
    };

    // The map keeps the baked wall rows of its lamps. They must be the ones that a bake from scratch gives.
    const auto CheckWallRows = [&](const FString& What, AFrontRoomsProceduralWorld& Map)
    {
        if (!FApp::CanEverRender()) return;
        const auto Read = [&Map]
        {
            TArray<FFloat16Color> Texels;
            const UTexture2D* Rows = Map.WallRows.AirWallRows();
            if (const FTextureResource* Resource = Rows ? Rows->GetResource() : nullptr)
            {
                const FIntRect Used(0, 0, Rows->GetSizeX(), Map.WallRows.BoundLamps());
                ENQUEUE_RENDER_COMMAND(FrontRoomsReadWallRows)([&Texels, Resource, Used](FRHICommandListImmediate& Commands)
                {
                    Commands.ReadSurfaceFloatData(Resource->GetTexture2DRHI(), Used, Texels, CubeFace_PosX, 0, 0);
                });
                FlushRenderingCommands();
            }
            return Texels;
        };
        const auto Kept = Map.WallRows;
        const auto Expected = Read();
        Map.WallRows = {};
        Map.RefreshWallRows();
        const auto Fresh = Read();
        Map.WallRows.Reset();
        Map.WallRows = Kept;
        TestTrue(What + TEXT(": lamps have wall rows"), !Expected.IsEmpty());
        TestTrue(What + TEXT(": the kept wall rows equal fresh ones"), Expected.Num() == Fresh.Num() &&
            FMemory::Memcmp(Expected.GetData(), Fresh.GetData(), Fresh.Num() * sizeof(FFloat16Color)) == 0);
    };

    // The map asks only the neighbours whose furniture comes near whether it covers a wall device. Here all of them are asked.
    const auto CheckWallDevices = [&](const FString& What, const AFrontRoomsProceduralWorld& Map)
    {
        int32 Wrong = 0;
        for (const auto& Entry : Map.Chunks)
        {
            const auto& Devices = Entry.Value.WallDevices;
            for (int32 Index = 0; Index < Devices.Hidden.Num(); ++Index)
            {
                bool bCovered = false;
                for (const auto& Other : Map.Chunks)
                    bCovered |= FrontRoomsWallFixtureVisuals::IsOccludedBy(Devices.Visuals, Index, Other.Value.WallDevices.Visuals);
                Wrong += bCovered != Devices.Hidden[Index];
            }
        }
        TestEqual(What + TEXT(": wall devices with a wrong cover"), Wrong, 0);
    };

    // What stands can be used: no chunk is there in part.
    const auto IsWhole = [](const AFrontRoomsProceduralWorld& Map)
    {
        for (const auto& Entry : Map.Chunks)
        {
            const auto& Chunk = Entry.Value;
            if (!Chunk.Snapshot || Chunk.Components.IsEmpty() ||
                Chunk.Components.ContainsByPredicate([](const auto& Part) { return !IsValid(Part) || !Part->IsRegistered(); })) return false;
        }
        return true;
    };

    const auto StandsAround = [&](const AFrontRoomsProceduralWorld& Map, FVector Focus)
    {
        for (int32 Y = -1; Y <= 1; ++Y)
            for (int32 X = -1; X <= 1; ++X)
                if (!Map.Chunks.Contains(ChunkOf(Map, Focus) + FIntPoint(X, Y))) return false;
        return true;
    };

    // Walks on until the place where the player arrived is given back, and turns round at once. The rooms around it were made
    // for it, so they must be gone by then.
    const auto TurnRound = [&](AFrontRoomsProceduralWorld& Map, FQueue& Queue, FVector From, TFunctionRef<bool(FVector)> IsGivenBack)
    {
        const auto Go = [&](FVector Here)
        {
            if (Queue.bInTick) Follow(Map, Map.WalkableStairStreamFocus(Here));
            else Map.RefreshAtWorldLocation(Map.WalkableStairStreamFocus(Here));
        };
        for (int32 Way = 1; Way <= 8; ++Way)
        {
            const FVector Here = From + Map.GetActorForwardVector() * Way * ChunkCm, Back = Here - Map.GetActorForwardVector() * ChunkCm;
            int32 Frame = 0;
            do
            {
                Go(Here);
                if (!IsGivenBack(Here)) continue;
                TestEqual(TEXT("Frames until the place of arrival is given back"), Frame, 0);
                for (int32 More = 0; More < 2; ++More) Go(Here);
                do Go(Back);
                while (!Queue.IsIdle() && ++Frame < FrameLimit);
                return TestTrue(TEXT("The queue runs dry"), Queue.IsIdle() && Queue.Waiting.IsEmpty());
            }
            while (!Queue.IsIdle() && ++Frame < FrameLimit);
        }
        return TestTrue(TEXT("The place of arrival is given back"), false);
    };

    if (Case.StartsWith(TEXT("Walk")))
    {
        // Chunks from the start. After the walk a corridor map jumps to its corridor, and every map further than it reaches.
        TArray<FIntPoint> Legs = {{1, 0}, {2, 1}, {1, 1}, {1, 2}};
        const int32 Walked = Legs.Num();
        TArray<TArray<FString>> Expected;
        for (const EMode Mode : {EMode::Whole, EMode::ChunkByChunk, EMode::Stepped, EMode::WholeDash, EMode::Dash})
        {
            const bool bDash = Mode == EMode::WholeDash || Mode == EMode::Dash;
            // Where corridors are dealt a dash would be another walk, because it meets other zones.
            if (bDash && bRunRooms) continue;
            // The way to a place decides about the lamps and the small parts near the player. Both dashes take the same one.
            if (Mode == EMode::WholeDash) Expected.Reset();
            const bool bPlayed = Play(Mode, [&](UWorld& World, AFrontRoomsProceduralWorld& Map, FQueue& Queue)
            {
                if (Mode == EMode::Stepped) Queue.FixedBudget = 0.;
                int32 Partial = 0;
                const FVector Start = Map.GetPreviewSpawnWorldLocation();
                const auto At = [&](FIntPoint Leg)
                {
                    return Start + (Map.GetActorForwardVector() * Leg.Y + Map.GetActorRightVector() * Leg.X) * ChunkCm;
                };
                // What is left for half a minute comes back rearranged. Not where the player turns round half-way: there more
                // rooms have been met.
                const bool bTimePasses = bDash || bRunRooms;
                int32 Rearranged = 0;
                for (int32 Leg = 0; Leg < Legs.Num(); ++Leg)
                {
                    if (bTimePasses) World.TimeSeconds += 40.;
                    const FVector Focus = At(Legs[Leg]);
                    if (Mode == EMode::Whole) Map.RefreshAtWorldLocation(Focus);
                    else if (Mode == EMode::ChunkByChunk)
                        for (int32 Frame = 0; Frame < Side * Side + 1; ++Frame) Map.RefreshStream(Focus, 1);
                    else if (bDash)
                    {
                        // Faster than anybody runs: the first rooms of a row are needed before its last ones are planned.
                        constexpr double StepCm = 100.;
                        const FVector From = Leg ? At(Legs[Leg - 1]) : Start;
                        const int32 Steps = FMath::CeilToInt32(FVector::Dist2D(From, Focus) / StepCm);
                        int32 Step = 0;
                        while (++Step <= Steps || (!Queue.IsIdle() && Step < FrameLimit))
                        {
                            const FVector Here = FMath::Lerp(From, Focus, FMath::Min(1., static_cast<double>(Step) / Steps));
                            if (Mode == EMode::Dash) Follow(Map, Here);
                            else Map.RefreshAtWorldLocation(Here);
                            Map.RefreshWallDevices(false);
                            Partial += Map.GetLoadedChunkCount() < Side * Side;
                            if (!IsWhole(Map) || !StandsAround(Map, Here))
                            {
                                AddError(FString::Printf(TEXT("Leg %d: an unfinished chunk near the player in step %d."), Leg, Step));
                                return false;
                            }
                        }
                        TestTrue(TEXT("The queue runs dry"), Queue.IsIdle() && Queue.Waiting.IsEmpty() && Queue.DoorsAhead.IsEmpty() &&
                            Queue.WindowsAhead.IsEmpty());
                    }
                    else
                    {
                        // Turn round half-way a few times: what was begun must not leave anything behind. Where corridors
                        // are dealt this would be another walk, because it meets other zones.
                        if (!bRunRooms && Leg < Walked)
                            for (const auto& [Way, Frames] : {TPair<FIntPoint, int32>(Legs[Leg], 40), {Leg ? Legs[Leg - 1] : FIntPoint::ZeroValue, 9},
                                {Legs[Leg] + FIntPoint(0, 1), 25}, {Legs[Leg], 3}, {Legs[Leg] + FIntPoint(1, 0), 60}})
                                for (int32 Frame = 0; Frame < Frames; ++Frame)
                                {
                                    Follow(Map, At(Way));
                                    if (!IsWhole(Map))
                                    {
                                        AddError(FString::Printf(TEXT("Leg %d: an unfinished chunk stands."), Leg));
                                        return false;
                                    }
                                }
                        // In play garbage goes between two frames. Nothing that a half-built room still needs may go with it.
                        const bool bCollects = Case == TEXT("WalkRunRooms20656951") && Leg == Walked;
                        int32 Frame = 0, Collected = 0;
                        do
                        {
                            Follow(Map, Focus);
                            if (!bCollects || Frame % 5) continue;
                            CollectGarbage(RF_NoFlags);     // as outside the editor, which keeps every asset it has loaded
                            ++Collected;
                        }
                        while (!Queue.IsIdle() && ++Frame < FrameLimit);
                        AddInfo(FString::Printf(TEXT("Leg %d took %d more frames, garbage was collected %d times."), Leg, Frame, Collected));
                        TestTrue(TEXT("The queue runs dry"), Queue.IsIdle() && Queue.Waiting.IsEmpty() && Queue.DoorsAhead.IsEmpty() &&
                            Queue.WindowsAhead.IsEmpty());
                    }
                    TestEqual(TEXT("Loaded chunks"), Map.GetLoadedChunkCount(), Side * Side);
                    if (bRunRooms && Leg == Walked) TestTrue(TEXT("The corridor stands"), Map.IsRunRoomBuilt());
                    for (const auto& Entry : Map.Chunks) Rearranged += Entry.Value.Snapshot->revision > 0;
                    auto Lines = Describe(World, Map);
                    if (Mode == EMode::Whole || Mode == EMode::WholeDash)
                    {
                        for (const FString& Line : Lines)
                            if (Line.StartsWith(TEXT("corridor"))) AddInfo(FString::Printf(TEXT("Leg %d: %s"), Leg, *Line));
                        Expected.Add(MoveTemp(Lines));
                        if (Mode == EMode::Whole && Leg == Walked - 1)
                        {
                            const auto* Room = CorridorOf(Map);
                            if (bRunRooms && !TestNotNull(TEXT("The walk was dealt a corridor"), Room)) return false;
                            if (Room) Legs.Add(FIntPoint(Room->chunkA.x, Room->chunkA.y) - ChunkOf(Map, Start));
                            Legs.Add({-6, 9});
                        }
                    }
                    else
                    {
                        const FString What = FString::Printf(TEXT("Leg %d, %s"), Leg, Modes[static_cast<int32>(Mode)]);
                        Same(What, Expected[Leg], Lines);
                        CheckWallDevices(What, Map);
                        CheckWallRows(What, Map);
                    }
                }
                if (bTimePasses) TestTrue(TEXT("Some rooms came back rearranged"), Rearranged > 0);
                if (Mode == EMode::Dash)
                {
                    AddInfo(FString::Printf(TEXT("A part of the new rooms stood alone in %d steps."), Partial));
                    TestTrue(TEXT("Rooms that are needed join before the rest of their row"), Partial > 0);
                }
                return true;
            });
            if (!bPlayed) return false;
        }
        AddInfo(FString::Printf(TEXT("%d lines compared after the first leg."), Expected[0].Num()));
        return !HasAnyErrors();
    }

    if (Case.StartsWith(TEXT("Floor")) || bLobby)
    {
        TArray<FString> Expected, ExpectedBack;
        for (const EMode Mode : {EMode::Whole, EMode::Stepped})
        {
            const bool bPlayed = Play(Mode, [&](UWorld& World, AFrontRoomsProceduralWorld& Map, FQueue& Queue)
            {
                auto& State = *Map.Opening;
                if (!TestTrue(TEXT("The first floor has its way down"),
                    bLobby ? State.OutgoingVestibule.has_value() : State.StairExit.has_value())) return false;
                if (Mode == EMode::Stepped) Queue.FixedBudget = 0.;
                auto* Pawn = World.SpawnActor<APawn>();
                auto* Root = NewObject<USceneComponent>(Pawn);
                Pawn->SetRootComponent(Root);
                Root->RegisterComponent();
                const auto Below = State.Reservation.exit->exit;
                Pawn->SetActorLocation(Map.GetActorTransform().TransformPosition(
                    FVector((Below.y + .5) * CellCm, (Below.x + .5) * CellCm, 80.)));
                // The door falls shut. One of the two floors is planned meanwhile, the other when it is needed.
                using FQuestion = FFrontRoomsLowerFloorPlan::FQuestion;
                State.PlanAhead(Map.ModuleCatalog, Map.Tier, Map.GetLiveTier(), Map.WantsRunRooms(), Map.Rules.bExitOnFoot);
                FQuestion Asked;
                if (Mode == EMode::Stepped) Asked = State.NextFloorPlan.GetResult().Asked;
                else State.NextFloorPlan = {};
                if (bLobby) Map.ChangeFloorFromVestibule(*Pawn);
                else
                {
                    // The door has fallen shut and latched. From here on the lower door follows its own rules.
                    State.Transition.OnSealRequested(true);
                    State.Transition.OnExitLatched();
                    State.Transition.TickExit(WalkableStairTransition::LatchToChange, true);
                    Map.ChangeFloorFromStair(*Pawn);
                }
                if (Mode == EMode::Stepped)
                    TestTrue(TEXT("The plan that was made meanwhile is the one that is needed"), Asked == FQuestion{State.FloorSeed, Map.Tier,
                        Map.GetLiveTier(), State.Reservation.startArea, State.Reservation.startDoor, State.bVestibuleRun, false, Map.WantsRunRooms()});
                const FVector Focus = Map.WalkableStairStreamFocus(Pawn->GetActorLocation());
                if (Mode == EMode::Stepped)
                {
                    int32 Frame = 0;
                    while (!Queue.IsIdle() && ++Frame < FrameLimit)
                    {
                        Follow(Map, Focus);
                        const int32 Standing = Map.GetLoadedChunkCount();
                        if (Standing != 0 && Standing != Side * Side)
                        {
                            AddError(FString::Printf(TEXT("Only %d chunks of the next floor stand in frame %d."), Standing, Frame));
                            return false;
                        }
                    }
                    AddInfo(FString::Printf(TEXT("The next floor took %d frames."), Frame));
                    TestTrue(TEXT("The queue runs dry"), Queue.IsIdle() && Queue.Waiting.IsEmpty() && Queue.DoorsAhead.IsEmpty());
                }
                TestEqual(TEXT("Floor"), Map.GetOpeningFloor(), 2);
                TestEqual(TEXT("Loaded chunks"), Map.GetLoadedChunkCount(), Side * Side);
                auto Lines = Describe(World, Map);
                if (Mode == EMode::Whole) Expected = MoveTemp(Lines);
                else Same(TEXT("Next floor"), Expected, Lines);
                // Where corridors are dealt, turning round is another walk, because it meets other zones.
                if (bRunRooms) return true;

                // Out of the door, which falls shut behind the player.
                const auto Stand = [&](FVector Feet, float Seconds)
                {
                    Pawn->SetActorLocation(Feet);
                    Map.UpdateWalkableStair(*Pawn, Seconds);
                };
                FVector Outside;
                if (bLobby)
                {
                    const auto& Scene = State.IncomingVestibule->Scene;
                    Outside = Scene.NorthThreshold() + Map.GetActorForwardVector() * 450.;
                    Stand(Pawn->GetActorLocation(), VestibuleTransition::BlackoutSeconds + .05f);
                    Stand(Outside, .1f);
                    auto* Door = Scene.NorthDoor();
                    for (int32 Step = 0; Step < 600 && Door->GetDoorMotion() != EFrontRoomsDoorMotion::Rest; ++Step) Door->AdvanceMotion(1.f / 60.f);
                    Stand(Outside, .1f);
                    if (!TestTrue(TEXT("The lobby is shut"), State.IncomingVestibule->Transition.Phase() == VestibulePhase::ExitSealed)) return false;
                }
                else
                {
                    const auto& Scene = State.Incoming->Scene;
                    Outside = Scene.ToWorld({0, WalkableStairGeometry::FarY, -4.1f});
                    Stand(Scene.ToWorld(WalkableStairGeometry::Waypoints[4]), .1f);
                    Stand(Outside, .1f);
                    Stand(Outside, WalkableStairTransition::LatchTimeout + 1.f);
                    if (!TestTrue(TEXT("The stairs are shut"), State.Incoming->Transition.Phase() == StairPhase::FarDoorShut)) return false;
                }
                if (!TurnRound(Map, Queue, Outside, [&](FVector Here)
                {
                    Stand(Here, .016f);
                    return !State.Incoming && !State.IncomingVestibule;
                })) return false;
                Lines = Describe(World, Map);
                if (Mode == EMode::Whole) ExpectedBack = MoveTemp(Lines);
                else Same(TEXT("Back where the player arrived"), ExpectedBack, Lines);
                return true;
            });
            if (!bPlayed) return false;
        }
        return !HasAnyErrors();
    }

    if (bTitle)
    {
        // The player starts right behind the door, or late, when the camera is still in the chunk before it.
        for (const double Late : {0., 2300.})
        {
            const FVector Eye = StandIn - FVector::ForwardVector * Late;
            TArray<FString> Expected, ExpectedBack;
            for (const EMode Mode : {EMode::Whole, EMode::Stepped})
            {
                const bool bPlayed = Play(Mode, [&](UWorld& World, AFrontRoomsProceduralWorld& Map, FQueue& Queue)
                {
                    if (Mode == EMode::Whole)
                    {
                        if (!TestTrue(TEXT("The opening is planned"), Map.PrepareOpening())) return false;
                        Map.RefreshAtWorldLocation(Map.GetPreviewSpawnWorldLocation());
                        Map.RefreshAtWorldLocation(Map.GetPreviewSpawnWorldLocation() - FVector::ForwardVector * Late);
                    }
                    else
                    {
                        Queue.FixedBudget = 0.;
                        int32 Frame = 0;
                        do
                            if (!Map.AdvanceTitlePrebuild()) return TestTrue(TEXT("The title can prepare the rooms"), false);
                        while (Map.GetLoadedChunkCount() < Side * Side && ++Frame < FrameLimit);
                        const int32 Hollow = Queue.Hollow.Num();
                        if (!TestTrue(TEXT("The prepared rooms are handed over"),
                            Map.ActivateTitlePrebuild(Eye, DoorNorth, RearNorth))) return false;
                        const FVector Focus = Map.GetPreviewSpawnWorldLocation();
                        TestTrue(TEXT("The prepared rooms go on as they are"), Map.ContinueAt(Focus));
                        Queue.bInTick = true;
                        const FVector Local = Map.GetActorTransform().InverseTransformPosition(Focus);
                        int32 Followed = 0;
                        do
                        {
                            Follow(Map, Focus);
                            const bool bOpen = Queue.Hollow.ContainsByPredicate([&Local](const auto& Part)
                            {
                                const FBox2D Area(FVector2D(Part.Key.Y, Part.Key.X) * ChunkCm, FVector2D(Part.Key.Y + 1, Part.Key.X + 1) * ChunkCm);
                                return Area.ComputeSquaredDistanceToPoint(FVector2D(Local.X, Local.Y)) < FMath::Square(400.);
                            });
                            if (!TestFalse(TEXT("The rooms next to the player miss their collision"), bOpen)) return false;
                        }
                        while (!Queue.IsIdle() && ++Followed < FrameLimit);
                        AddInfo(FString::Printf(TEXT("%.0f cm late: prepared in %d frames, %d parts without collision, %d frames after the start."),
                            Late, Frame, Hollow, Followed));
                        TestTrue(TEXT("Nothing had collision behind the title and all has it now"), Hollow > 0 && Queue.Hollow.IsEmpty());
                    }
                    TestEqual(TEXT("Loaded chunks"), Map.GetLoadedChunkCount(), Side * Side);
                    auto Lines = Describe(World, Map);
                    if (Mode == EMode::Whole) Expected = MoveTemp(Lines);
                    else
                    {
                        const FString What = FString::Printf(TEXT("%.0f cm late"), Late);
                        Same(What, Expected, Lines);
                        CheckWallDevices(What, Map);
                        CheckWallRows(What, Map);
                    }
                    if (Late > 0.) return true;

                    // In through the entrance, which falls shut behind the player.
                    const FVector Door = Map.GetEntranceWorldLocation(), North = Map.GetActorForwardVector();
                    Map.UpdateOpeningEntrance(Door - North * 148., .1f);
                    Map.UpdateOpeningEntrance(Door - North * 90., .1f);
                    for (int32 Step = 0; Step < 12; ++Step) Map.UpdateOpeningEntrance(Door - North * 45., .1f);
                    for (int32 Step = 0; Step < 14; ++Step) Map.UpdateOpeningEntrance(Door + North * 450., .1f);
                    if (!TestTrue(TEXT("The entrance is shut"), Map.IsEntranceSealed())) return false;
                    if (!TurnRound(Map, Queue, Door + North * 450., [&](FVector)
                    {
                        if (!Map.IsTitleStartAreaBuilt()) Map.ReturnTitleStartArea();
                        return Map.Opening->bTitleStartAreaReturned;
                    })) return false;
                    Lines = Describe(World, Map);
                    if (Mode == EMode::Whole) ExpectedBack = MoveTemp(Lines);
                    else Same(TEXT("Back where the title was"), ExpectedBack, Lines);
                    return true;
                });
                if (!bPlayed) return false;
            }
        }
        return !HasAnyErrors();
    }

    // Six chunks at the player's running speed with the budget of the game.
    const double OldDelta = FApp::GetDeltaTime();
    ON_SCOPE_EXIT { FApp::SetDeltaTime(OldDelta); };
    constexpr double RunSpeed = 550., Frame = 1. / 60.;
    FApp::SetDeltaTime(Frame);
    return Play(EMode::Stepped, [&](UWorld&, AFrontRoomsProceduralWorld& Map, FQueue& Queue)
    {
        const FVector Start = Map.GetPreviewSpawnWorldLocation();
        double Nearest = MAX_dbl, Longest = 0.;
        TArray<double> Times;
        for (double Way = 0.; Way < 6. * ChunkCm; Way += RunSpeed * Frame)
        {
            const FVector Focus = Start + Map.GetActorForwardVector() * Way;
            const double Before = FPlatformTime::Seconds();
            Follow(Map, Focus);
            Times.Add(FPlatformTime::Seconds() - Before);
            Longest = FMath::Max(Longest, Times.Last());
            if (!IsWhole(Map) || !StandsAround(Map, Focus))
            {
                AddError(FString::Printf(TEXT("An unfinished chunk near the player after %.0f cm."), Way));
                return false;
            }
            const FVector Local = Map.GetActorTransform().InverseTransformPosition(Focus);
            for (int32 Y = -Side / 2; Y <= Side / 2; ++Y)
                for (int32 X = -Side / 2; X <= Side / 2; ++X)
                {
                    const FIntPoint Coord = Map.ActiveChunk + FIntPoint(X, Y);
                    if (Map.Chunks.Contains(Coord)) continue;
                    const FBox2D Area(FVector2D(Coord.Y, Coord.X) * ChunkCm, FVector2D(Coord.Y + 1, Coord.X + 1) * ChunkCm);
                    Nearest = FMath::Min(Nearest, FMath::Sqrt(Area.ComputeSquaredDistanceToPoint(FVector2D(Local.X, Local.Y))));
                }
        }
        Times.Sort();
        AddInfo(FString::Printf(TEXT("Nearest missing chunk %.0f cm away. Frames: median %.2f ms, 95%% %.2f ms, longest %.2f ms."), Nearest,
            Times[Times.Num() / 2] * 1000., Times[Times.Num() * 95 / 100] * 1000., Longest * 1000.));
        // The Relay sees 46 m. Once a chunk is that near, each frame finishes one of those that come before it, and it.
        TestTrue(TEXT("Rooms stand before anyone could see them"), Nearest > 4600. - Side * RunSpeed * Frame);
        return !HasAnyErrors();
    });
}
#endif
