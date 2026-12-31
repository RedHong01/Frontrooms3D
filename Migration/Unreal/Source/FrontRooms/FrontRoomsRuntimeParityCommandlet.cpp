#include "FrontRoomsRuntimeParityCommandlet.h"

#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsRuleGoldens.h"
#if WITH_EDITOR
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FileHelpers.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReceptionSmoke.h"
#include "FrontRoomsExitSmoke.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsStationEnvironment.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Physics/Experimental/PhysScene_Chaos.h"
#include "StaticMeshCompiler.h"
#endif
#include "Dom/JsonObject.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    using namespace frontrooms::migration;
    using FObject = TSharedPtr<FJsonObject>;
    using FValues = TArray<TSharedPtr<FJsonValue>>;

    bool CompareRuleGoldens(const FString& Folder)
    {
        bool bPassed = true;
        auto Files = FrontRoomsRuleGoldens::CompareMaps(Folder);
        Files.Append(FrontRoomsRuleGoldens::CompareFloors(Folder));
        Files.Append(FrontRoomsRuleGoldens::ComparePace(Folder));
        Files.Append(FrontRoomsRuleGoldens::CompareWays(Folder));
        for (const auto& File : Files)
        {
            for (const FString& Line : File.First) UE_LOG(LogTemp, Display, TEXT("  %s"), *Line);
            UE_LOG(LogTemp, Display, TEXT("Rule goldens, %s: %d records, %d different. %s"),
                *File.Name, File.Records, File.Different, *File.Error);
            bPassed &= File.Passed();
        }
        return bPassed;
    }

    struct FMetric
    {
        int32 Compared = 0;
        int32 Mismatches = 0;
        FString FirstMismatch;

        void Check(bool bMatch, const FString& Location)
        {
            ++Compared;
            if (bMatch) return;
            ++Mismatches;
            if (FirstMismatch.IsEmpty()) FirstMismatch = Location;
        }
    };

    struct FParity
    {
        TMap<FString, FMetric> Field;
        int32 Seeds = 0;
        int32 Chunks = 0;
        int32 ModulePlacements = 0;
        TArray<TSharedPtr<FJsonValue>> OracleFiles;
    };

    FObject ReadObject(const FString& Path)
    {
        FString Content;
        FObject Result;
        if (FFileHelper::LoadFileToString(Content, *Path))
        {
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Content), Result);
        }
        return Result;
    }

    bool ReadInt(const FObject& Object, const TCHAR* Key, int32& Result)
    {
        double Value;
        if (!Object || !Object->TryGetNumberField(Key, Value) || Value < MIN_int32 ||
            Value > MAX_int32 || Value != static_cast<int32>(Value)) return false;
        Result = static_cast<int32>(Value);
        return true;
    }

    bool CompareCoord(const FObject& Expected, GridCoord Actual)
    {
        int32 X, Y;
        return ReadInt(Expected, TEXT("x"), X) && ReadInt(Expected, TEXT("y"), Y) && X == Actual.x && Y == Actual.y;
    }

    const FObject& GetObject(const FObject& Parent, const TCHAR* Key)
    {
        static const FObject Empty;
        const FObject* Value = nullptr;
        return Parent && Parent->TryGetObjectField(Key, Value) ? *Value : Empty;
    }

    bool MatchNumber(const TSharedPtr<FJsonValue>& Expected, double Actual)
    {
        double Value;
        return Expected && Expected->TryGetNumber(Value) && FMath::IsNearlyEqual(Value, Actual, 0.0001);
    }

    template <typename Range, typename Compare>
    void CompareArray(FParity& Parity, const FObject& Expected, const TCHAR* Key, const Range& Values,
        const FString& ChunkName, Compare IsEqual)
    {
        FMetric& Metric = Parity.Field.FindOrAdd(Key);
        const FValues* ExpectedValues = nullptr;
        if (!Expected->TryGetArrayField(Key, ExpectedValues) || ExpectedValues->Num() != static_cast<int32>(Values.size()))
        {
            Metric.Check(false, ChunkName + TEXT(" array length"));
            return;
        }
        for (int32 Index = 0; Index < ExpectedValues->Num(); ++Index)
        {
            const bool bMatch = IsEqual((*ExpectedValues)[Index], Values[Index]);
            Metric.Check(bMatch, bMatch ? FString() : FString::Printf(TEXT("%s index %d"), *ChunkName, Index));
        }
    }

    void CompareModulePlacements(FParity& Parity, const FObject& Expected, const ChunkSnapshot& Actual,
        const FFrontRoomsModuleCatalog& Catalog, const FString& Name)
    {
        CompareArray(Parity, Expected, TEXT("roomModulePresent"), Actual.roomModules, Name,
            [](const TSharedPtr<FJsonValue>& Value, RoomModuleRef Ref)
            {
                bool bPresent;
                return Value && Value->TryGetBool(bPresent) && bPresent == (Ref.libraryIndex >= 0);
            });
        CompareArray(Parity, Expected, TEXT("lamp"), Actual.lamp, Name,
            [](const TSharedPtr<FJsonValue>& Value, ModuleLamp Lamp) { return MatchNumber(Value, static_cast<int>(Lamp)); });

        FMetric& Placements = Parity.Field.FindOrAdd(TEXT("modulePlacements"));
        const FValues* ExpectedPlacements;
        if (!Expected->TryGetArrayField(TEXT("modulePlacements"), ExpectedPlacements))
        {
            Placements.Check(false, Name + TEXT(" missing placements"));
            return;
        }
        int32 Index = 0;
        for (size_t Room = 0; Room < Actual.roomModules.size(); ++Room)
        {
            const RoomModuleRef Ref = Actual.roomModules[Room];
            if (Ref.libraryIndex < 0) continue;

            ++Parity.ModulePlacements;
            const FString Where = FString::Printf(TEXT("%s room %d"), *Name, static_cast<int32>(Room));
            if (!ExpectedPlacements->IsValidIndex(Index) || static_cast<size_t>(Ref.libraryIndex) >= Catalog.Modules.size())
            {
                Placements.Check(false, Where + TEXT(" unexpected placement"));
                continue;
            }
            const FObject Item = (*ExpectedPlacements)[Index++]->AsObject();
            const CellRect& Rect = Actual.rooms[Room];
            int32 RoomIndex, ModuleIndex, Turn, X, Y, W, H;
            FString Id;
            Placements.Check(
                ReadInt(Item, TEXT("roomIndex"), RoomIndex) && RoomIndex == static_cast<int32>(Room) &&
                ReadInt(Item, TEXT("moduleIndex"), ModuleIndex) && ModuleIndex == Ref.libraryIndex &&
                Item->TryGetStringField(TEXT("moduleId"), Id) && Id == UTF8_TO_TCHAR(Catalog.Modules[Ref.libraryIndex].id.c_str()) &&
                ReadInt(Item, TEXT("quarterTurns"), Turn) && Turn == Ref.quarterTurns &&
                ReadInt(Item, TEXT("x"), X) && ReadInt(Item, TEXT("y"), Y) &&
                ReadInt(Item, TEXT("w"), W) && ReadInt(Item, TEXT("h"), H) &&
                X == Rect.x && Y == Rect.y && W == Rect.w && H == Rect.h, Where);
        }
        if (Index != ExpectedPlacements->Num()) Placements.Check(false, Name + TEXT(" missing placement"));
    }

    void CompareChunk(FParity& Parity, const FObject& Expected, const ChunkSnapshot& Actual, const FString& Name,
        const FFrontRoomsModuleCatalog* Catalog)
    {
        const FObject ExpectedZone = GetObject(Expected, TEXT("ownZone"));
        const ZoneInfo& Zone = Actual.ownZone;
        Parity.Field.FindOrAdd(TEXT("ownZone")).Check(
            CompareCoord(ExpectedZone, Zone.id) && ExpectedZone &&
            MatchNumber(ExpectedZone->TryGetField(TEXT("height")), static_cast<int>(Zone.height)) &&
            MatchNumber(ExpectedZone->TryGetField(TEXT("theme")), static_cast<int>(Zone.theme)) &&
            MatchNumber(ExpectedZone->TryGetField(TEXT("siteX")), Zone.siteX) &&
            MatchNumber(ExpectedZone->TryGetField(TEXT("siteZ")), Zone.siteZ), Name);

        const auto EnumOrByte = [](const TSharedPtr<FJsonValue>& Value, auto Item)
        {
            return MatchNumber(Value, static_cast<int>(Item));
        };
        CompareArray(Parity, Expected, TEXT("zone"), Actual.zone, Name,
            [](const TSharedPtr<FJsonValue>& Value, GridCoord Coord) { return CompareCoord(Value->AsObject(), Coord); });
        CompareArray(Parity, Expected, TEXT("height"), Actual.height, Name, EnumOrByte);
        CompareArray(Parity, Expected, TEXT("east"), Actual.east, Name, EnumOrByte);
        CompareArray(Parity, Expected, TEXT("north"), Actual.north, Name, EnumOrByte);
        CompareArray(Parity, Expected, TEXT("west"), Actual.west, Name, EnumOrByte);
        CompareArray(Parity, Expected, TEXT("south"), Actual.south, Name, EnumOrByte);
        CompareArray(Parity, Expected, TEXT("pillar"), Actual.pillar, Name,
            [](const TSharedPtr<FJsonValue>& Value, bool Pillar)
            {
                bool ExpectedPillar;
                return Value->TryGetBool(ExpectedPillar) && ExpectedPillar == Pillar;
            });
        CompareArray(Parity, Expected, TEXT("pillarStyle"), Actual.pillarStyle, Name, EnumOrByte);

        CompareArray(Parity, Expected, TEXT("rooms"), Actual.rooms, Name,
            [](const TSharedPtr<FJsonValue>& Value, const CellRect& Room)
            {
                const FObject Object = Value->AsObject();
                int32 X, Y, W, H;
                return ReadInt(Object, TEXT("x"), X) && ReadInt(Object, TEXT("y"), Y) &&
                    ReadInt(Object, TEXT("w"), W) && ReadInt(Object, TEXT("h"), H) &&
                    X == Room.x && Y == Room.y && W == Room.w && H == Room.h;
            });

        bool bExpectedKey;
        Parity.Field.FindOrAdd(TEXT("hasKey")).Check(
            Expected->TryGetBoolField(TEXT("hasKey"), bExpectedKey) && bExpectedKey == Actual.hasKey, Name);
        if (Expected->TryGetBoolField(TEXT("hasKey"), bExpectedKey) && bExpectedKey && Actual.hasKey)
        {
            Parity.Field.FindOrAdd(TEXT("keyCell")).Check(CompareCoord(GetObject(Expected, TEXT("keyCell")), Actual.keyCell), Name);
        }
        if (Catalog)
        {
            CompareModulePlacements(Parity, Expected, Actual, *Catalog, Name);
            Parity.Field.FindOrAdd(TEXT("keySiteCell")).Check(
                !Actual.hasKey || CompareCoord(GetObject(Expected, TEXT("keySiteCell")), Actual.keySiteCell), Name);
            bool bKeySpot;
            FString KeyHost;
            Parity.Field.FindOrAdd(TEXT("keySpot")).Check(
                Expected->TryGetBoolField(TEXT("keySpot"), bKeySpot) && bKeySpot == Actual.keySpot &&
                (!Actual.keySpot || (
                    MatchNumber(Expected->TryGetField(TEXT("keyX")), Actual.keyX) &&
                    MatchNumber(Expected->TryGetField(TEXT("keyY")), Actual.keyY) &&
                    MatchNumber(Expected->TryGetField(TEXT("keyZ")), Actual.keyZ) &&
                    MatchNumber(Expected->TryGetField(TEXT("keyYaw")), Actual.keyYaw) &&
                    Expected->TryGetStringField(TEXT("keyHost"), KeyHost) && KeyHost == UTF8_TO_TCHAR(Actual.keyHost.c_str()))),
                Name);
        }
        ++Parity.Chunks;
    }

    void CompareSeams(FParity& Parity, int32 Seed, const TMap<FIntPoint, ChunkSnapshot>& Chunks)
    {
        constexpr int32 Side = MapConstants::ChunkCells;
        for (const auto& Pair : Chunks)
        {
            const FIntPoint& Coord = Pair.Key;
            const ChunkSnapshot& Chunk = Pair.Value;
            const ChunkSnapshot* East = Chunks.Find(Coord + FIntPoint(1, 0));
            const ChunkSnapshot* North = Chunks.Find(Coord + FIntPoint(0, 1));
            for (int32 Index = 0; Index < Side; ++Index)
            {
                if (East)
                {
                    Parity.Field.FindOrAdd(TEXT("eastWestSeam")).Check(
                        Chunk.east[LocalIndex(Side - 1, Index)] == East->west[Index],
                        FString::Printf(TEXT("seed %d chunk %d,%d border cell %d"), Seed, Coord.X, Coord.Y, Index));
                }
                if (North)
                {
                    Parity.Field.FindOrAdd(TEXT("northSouthSeam")).Check(
                        Chunk.north[LocalIndex(Index, Side - 1)] == North->south[Index],
                        FString::Printf(TEXT("seed %d chunk %d,%d border cell %d"), Seed, Coord.X, Coord.Y, Index));
                }
            }
        }
    }

#if WITH_EDITOR
    bool InstallRuntimeCatalog(const FString& CatalogPath, const FString& SidecarPath, const FObject& Report)
    {
        const FObject Catalog = ReadObject(CatalogPath);
        const FObject Sidecar = ReadObject(SidecarPath);
        const FValues* Props = nullptr;
        const FValues* Assets = nullptr;
        bool bValid = false;
        if (!Catalog || !Sidecar || !Sidecar->TryGetBoolField(TEXT("valid"), bValid) || !bValid ||
            !Sidecar->TryGetArrayField(TEXT("appliedAssets"), Assets) ||
            !Catalog->TryGetArrayField(TEXT("propKits"), Props) || Props->IsEmpty()) return false;

        TMap<FString, TArray<FString>> AssetsByFolder;
        const FString Prefix = TEXT("/Game/FrontRooms/UnityImported/Props/");
        for (const auto& Value : *Assets)
        {
            FString Path;
            if (!Value->TryGetString(Path) || !Path.StartsWith(Prefix)) continue;
            const FString Folder = FPackageName::GetLongPackagePath(FPackageName::ObjectPathToPackageName(Path));
            AssetsByFolder.FindOrAdd(Folder).AddUnique(Path);
        }
        for (const auto& Value : *Props)
        {
            const FObject Row = Value->AsObject();
            FString Kit;
            if (!Row || !Row->TryGetStringField(TEXT("kit"), Kit)) return false;
            const TArray<FString>* Meshes = AssetsByFolder.Find(Prefix + Kit);
            if (!Meshes || Meshes->Num() != 1 || !LoadObject<UStaticMesh>(nullptr, *(*Meshes)[0]))
            {
                UE_LOG(LogTemp, Error, TEXT("Resolve one imported sidecar-verified static mesh for room prop %s."), *Kit);
                return false;
            }
            Row->SetStringField(TEXT("unrealMesh"), (*Meshes)[0]);
        }

        // Leave the acceptance-only reference rotations in the Unity export.
        const FValues* Modules = nullptr;
        if (!Catalog->TryGetArrayField(TEXT("modules"), Modules)) return false;
        for (const auto& Value : *Modules) Value->AsObject()->RemoveField(TEXT("turns"));

        FString Json;
        const FString Path = FFrontRoomsModuleCatalog::DefaultPath();
        if (!FJsonSerializer::Serialize(Catalog.ToSharedRef(), TJsonWriterFactory<>::Create(&Json)) ||
            !IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true) ||
            !FFileHelper::SaveStringToFile(Json, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return false;
        Report->SetNumberField(TEXT("modulePropKitsInstalled"), Props->Num());
        Report->SetStringField(TEXT("runtimeCatalog"), FPaths::ConvertRelativePathToFull(Path));
        return true;
    }

    AFrontRoomsStreamedDoor* OpenSmokeDoor(UWorld& World, bool& bLeanGated)
    {
        for (TActorIterator<AFrontRoomsStreamedDoor> It(&World); It; ++It)
        {
            AFrontRoomsStreamedDoor* Door = *It;
            const FVector Feet = Door->GetActorTransform().TransformPosition(FVector(50, -40, 0));
            const FVector Move = Door->GetActorTransform().TransformVectorNoScale(FVector(0, 14.4, 0));
            if (!Door->BodyOpenContact(Feet, Move, 0.06f, false, 1).IsSet()) continue;
            const FVector View = Move.GetSafeNormal();
            const bool bOpenedBeforeLean = Door->PressBodyOpen(Feet, Move, View, 0.06f, false, 1, 0.06);
            const bool bOpenedAfterLean = Door->PressBodyOpen(Feet, Move, View, 0.06f, false, 1, 0.12);
            bLeanGated = !bOpenedBeforeLean && bOpenedAfterLean;
            if (!bLeanGated) return nullptr;
            for (int32 Step = 0; Step < 180 && Door->GetDoorMotion() != EFrontRoomsDoorMotion::Rest; ++Step)
                Door->AdvanceMotion(1.0f / 60);
            return Door->IsPassable() ? Door : nullptr;
        }
        return nullptr;
    }

    bool TestStreaming(const FString& PreviewLevel, const FObject& Report, bool bAuthored)
    {
        UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
        if (!World) return false;
        AFrontRoomsProceduralWorld* Streamer = World->SpawnActor<AFrontRoomsProceduralWorld>();
        if (!Streamer) return false;
        Streamer->Seed = 2554;
        Streamer->bUseAuthoredModules = bAuthored;
        Streamer->bFollowPlayer = false;
        Streamer->ChunkRadius = 1;

        const FVector Start = Streamer->GetPreviewSpawnWorldLocation();
        const FVector Movement(0, 3 * MapConstants::ChunkSizeMeters * 100, 0);
        const bool bStarted = Streamer->RefreshAtWorldLocation(Start);
        const int32 Initial = Streamer->GetLoadedChunkCount();
        TArray<UInstancedStaticMeshComponent*> Instances;
        Streamer->GetComponents(Instances);
        int32 ShellInstances = 0;
        TMap<FName, int32> SurfaceInstances;
        for (const auto* Component : Instances)
        {
            const int32 Count = Component->GetInstanceCount();
            ShellInstances += Count;
            if (const UMaterialInterface* Surface = Component->GetMaterial(0))
                SurfaceInstances.FindOrAdd(Surface->GetFName()) += Count;
        }
        FObject SurfaceResults = MakeShared<FJsonObject>();
        bool bSurfacesPassed = true;
        for (const TCHAR* Name : {TEXT("M_L0_Carpet"), TEXT("M_L0_Wallpaper"), TEXT("M_L0_Ceiling"),
                                 TEXT("M_Office_Carpet"), TEXT("M_Office_Wall"), TEXT("M_Office_Ceiling")})
        {
            const int32 Count = SurfaceInstances.FindRef(FName(Name));
            SurfaceResults->SetNumberField(Name, Count);
            bSurfacesPassed &= Count > 0;
        }
        const FIntPoint Origin = Streamer->GetActiveChunk();
        const int32 AuthoredRooms = Streamer->GetLoadedAuthoredRoomCount();
        const int32 ModuleProps = Streamer->GetLoadedModulePropCount();
        const FFrontRoomsLoadedLighting Lights = Streamer->GetLoadedLighting();
        const int32 Doors = Streamer->GetLoadedDoorCount();
        int32 ModelledDoors = 0;
        for (TActorIterator<AFrontRoomsStreamedDoor> It(World); It; ++It)
            if (It->HasAuthoredAppearance()) ++ModelledDoors;
        bool bLeanGated = false;
        AFrontRoomsStreamedDoor* TestDoor = OpenSmokeDoor(*World, bLeanGated);
        const FFrontRoomsDoorEdgeKey DoorKey = TestDoor ? TestDoor->GetEdgeKey() : FFrontRoomsDoorEdgeKey{};
        const FFrontRoomsStreamedDoorRest OpenRest = TestDoor ? TestDoor->CaptureStreamedRest() : FFrontRoomsStreamedDoorRest{};
        const bool bMoved = Streamer->RefreshAtWorldLocation(Start + Movement);
        const int32 Moved = Streamer->GetLoadedChunkCount();
        const bool bOriginRetired = !Streamer->IsChunkLoaded(Origin);
        const bool bNewActive = Streamer->GetActiveChunk() == Origin + FIntPoint(3, 0) &&
            Streamer->IsChunkLoaded(Streamer->GetActiveChunk());
        const bool bDoorRetired = TestDoor && !Streamer->FindLoadedDoor(DoorKey);
        const bool bReturned = Streamer->RefreshAtWorldLocation(Start);
        AFrontRoomsStreamedDoor* Restored = TestDoor ? Streamer->FindLoadedDoor(DoorKey) : nullptr;
        const FFrontRoomsStreamedDoorRest ReloadedRest = Restored ? Restored->CaptureStreamedRest() : FFrontRoomsStreamedDoorRest{};
        const bool bDoorRestored = Restored && Restored->IsPassable() &&
            FMath::IsNearlyEqual(OpenRest.Angle, ReloadedRest.Angle) && OpenRest.SwingDirection == ReloadedRest.SwingDirection;
        const bool bDoorArtPassed = !bAuthored || (ModelledDoors == Doors && Restored && Restored->HasAuthoredAppearance() &&
            Restored->GetVisualPivotWorldLocation().Equals(Restored->GetActorTransform().TransformPosition(FVector(3.6, 0, 0)), 0.1));
        const bool bModulePropsReloaded = !bAuthored ||
            (ModuleProps > 0 && AuthoredRooms > 0 && Streamer->GetLoadedModulePropCount() == ModuleProps &&
                Streamer->GetLoadedAuthoredRoomCount() == AuthoredRooms);
        const FFrontRoomsLoadedLighting ReloadedLights = Streamer->GetLoadedLighting();
        const int32 ExpectedFixtures = 9 * MapConstants::CellsPerChunk - 1; // The seed 2554 room stamps contain one Off cell.
        const bool bLightingReloaded = !bAuthored || (Lights.Fixtures == ExpectedFixtures &&
            Lights.MissingModels == 0 && Lights.MeshInstances >= Lights.Fixtures && Lights.ActiveLights > 0 &&
            Lights.Fixtures == ReloadedLights.Fixtures && Lights.MeshInstances == ReloadedLights.MeshInstances &&
            Lights.ActiveLights == ReloadedLights.ActiveLights && ReloadedLights.MissingModels == 0);
        const bool bReseeded = Streamer->SetMapSeed(20388) && Streamer->GetLoadedChunkCount() == 9;
        const bool bPassed = bStarted && Initial == 9 && ShellInstances > 0 &&
            bMoved && Moved == 9 && bOriginRetired && bNewActive && bReturned && bReseeded &&
            bLeanGated && bDoorRetired && bDoorRestored && bModulePropsReloaded && bLightingReloaded &&
            (!bAuthored || bSurfacesPassed) && bDoorArtPassed;
        Report->SetBoolField(TEXT("passed"), bPassed);
        Report->SetNumberField(TEXT("initialChunks"), Initial);
        Report->SetNumberField(TEXT("movedChunks"), Moved);
        Report->SetNumberField(TEXT("initialInstancedMeshes"), ShellInstances);
        Report->SetObjectField(TEXT("surfaceInstances"), SurfaceResults);
        Report->SetBoolField(TEXT("originRetired"), bOriginRetired);
        Report->SetBoolField(TEXT("newActiveChunkLoaded"), bNewActive);
        Report->SetBoolField(TEXT("secondSeedLoaded"), bReseeded);
        Report->SetNumberField(TEXT("initialAuthoredRooms"), AuthoredRooms);
        Report->SetNumberField(TEXT("initialModuleProps"), ModuleProps);
        Report->SetBoolField(TEXT("modulePropsReloaded"), bModulePropsReloaded);
        Report->SetNumberField(TEXT("fixtureCount"), Lights.Fixtures);
        Report->SetNumberField(TEXT("fixtureMeshInstances"), Lights.MeshInstances);
        Report->SetNumberField(TEXT("missingFixtureModels"), Lights.MissingModels);
        Report->SetNumberField(TEXT("activeFixtureLights"), Lights.ActiveLights);
        Report->SetBoolField(TEXT("fixturesReloaded"), bLightingReloaded);
        Report->SetNumberField(TEXT("initialDoors"), Doors);
        Report->SetNumberField(TEXT("initialModelledDoors"), ModelledDoors);
        Report->SetBoolField(TEXT("doorArtAndPivotReloaded"), bDoorArtPassed);
        Report->SetBoolField(TEXT("doorWalkLeanGate"), bLeanGated);
        Report->SetBoolField(TEXT("doorRetired"), bDoorRetired);
        Report->SetBoolField(TEXT("doorResumedOpenOnSameSide"), bDoorRestored);
        Streamer->Destroy();
        if (!bPassed || PreviewLevel.IsEmpty()) return bPassed;

        if (!PreviewLevel.StartsWith(TEXT("/Game/FrontRooms/UnityMapped/")) ||
            !FPackageName::IsValidLongPackageName(PreviewLevel) || FPackageName::DoesPackageExist(PreviewLevel)) return false;
        World->GetWorldSettings()->DefaultGameMode = AFrontRoomsProceduralPreviewMode::StaticClass();
        const bool bSaved = UEditorLoadingAndSavingUtils::SaveMap(World, PreviewLevel);
        if (bSaved) Report->SetStringField(TEXT("previewLevel"), PreviewLevel);
        return bSaved;
    }
#endif

#if WITH_EDITOR
    bool TestWindows(FJsonObject& Report)
    {
        UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
        if (!World) return false;
        FActorSpawnParameters Parameters;
        Parameters.ObjectFlags |= RF_Transient;
        auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>(Parameters);
        if (!Runtime) return false;
        Runtime->bFollowPlayer = false;
        Runtime->bUseAuthoredModules = true;
        Runtime->Seed = 2554;
        const FVector Start(450, 450, 0);
        if (!Runtime->RefreshAtWorldLocation(Start)) return false;
        if (FPhysScene* Scene = World->GetPhysicsScene()) Scene->ProcessDeferredCreatePhysicsState();
        Report.SetNumberField(TEXT("loadedWindows"), Runtime->GetLoadedWindowCount());

        TWeakObjectPtr<AFrontRoomsStreamedWindow> Candidate;
        FHitResult PaneHit;
        FVector Eye = FVector::ZeroVector, Forward = FVector::ForwardVector;
        for (TActorIterator<AFrontRoomsStreamedWindow> It(World); It && !Candidate.IsValid(); ++It)
        {
            if (!It->HasAuthoredFrame()) continue;
            const FVector Center = It->OpeningCenterWorld();
            for (const float Side : {1.f, -1.f})
            {
                Forward = It->GetActorForwardVector() * Side;
                Eye = Center - Forward * 85.0;
                if (World->LineTraceSingleByChannel(PaneHit, Eye, Center + Forward * 10.0, ECC_Visibility) &&
                    PaneHit.GetActor() == *It && It->AimTarget(PaneHit.GetComponent()) == EFrontRoomsWindowTarget::Pane)
                {
                    Candidate = *It;
                    break;
                }
            }
        }
        const bool bIntact = Candidate.IsValid() && !Candidate->IsOpen();
        Report.SetBoolField(TEXT("authoredFrameAndIntactCollision"), bIntact);
        if (!bIntact)
        {
            Runtime->Destroy();
            return false;
        }

        const FFrontRoomsDoorEdgeKey Edge = Candidate->GetEdgeKey();
        const bool bStarted = Candidate->BeginInteraction(EFrontRoomsWindowTarget::Pane, PaneHit.ImpactPoint, Eye, Forward);
        const auto First = Candidate->AdvanceInteraction(EFrontRoomsWindowTarget::Pane, .36f);
        Candidate->ReleaseInteraction();
        const FVector Far(96000, 96000, 0);
        const bool bRetired = Runtime->RefreshAtWorldLocation(Far) && !Runtime->FindLoadedWindow(Edge);
        const bool bReturned = Runtime->RefreshAtWorldLocation(Start);
        auto* Reloaded = Runtime->FindLoadedWindow(Edge);
        const bool bResumed = bReturned && Reloaded && Reloaded->HasAuthoredFrame() &&
            Reloaded->CaptureStreamedRest().stage == 1 && !Reloaded->IsOpen();
        Report.SetBoolField(TEXT("strikeRestPersistsAcrossUnstream"), bStarted && First.eventCount == 1 && bRetired && bResumed);
        if (!bResumed)
        {
            Runtime->Destroy();
            return false;
        }

        Reloaded->BeginInteraction(EFrontRoomsWindowTarget::Pane, PaneHit.ImpactPoint, Eye, Forward);
        const auto Second = Reloaded->AdvanceInteraction(EFrontRoomsWindowTarget::Pane, .65f);
        FHitResult After;
        const bool bStillBlocked = World->LineTraceSingleByChannel(After, Eye,
            Reloaded->OpeningCenterWorld() + Forward * 10.0, ECC_Visibility) && After.GetActor() == Reloaded;
        const auto Vault = Runtime->FindWindowVault(Reloaded->GetActorLocation() - Forward * 75.0, Forward);
        const bool bOpened = Second.eventCount == 2 && Runtime->IsWindowOpen(Edge) && !bStillBlocked;
        Report.SetBoolField(TEXT("shatterRemovesOnlyGlassCollision"), bOpened && Reloaded->HasAuthoredFrame());
        const bool bVault = Vault && FMath::IsNearlyEqual(Vault->EyeDropCm(.3f), 55.0, 0.01);
        Report.SetBoolField(TEXT("directedVaultUsesSameWindow"), bVault);
        const bool bPassed = bIntact && bStarted && First.eventCount == 1 && bRetired && bResumed && bOpened && bVault;
        Runtime->Destroy();
        return bPassed;
    }

    bool TestTitleHandoff(const FString& PreviewLevel, FJsonObject& Report)
    {
        UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
        if (!World) return false;
        if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
            FStaticMeshCompilingManager::Get().FinishCompilation({&Cube, 1});
        FActorSpawnParameters Params;
        Params.ObjectFlags |= RF_Transient;
        auto* Title = World->SpawnActor<AFrontRoomsTitleCamera>(Params);
        if (!Title || !Title->InitializeStream()) return false;

        const FVector Idle = Title->GetCrawlEye();
        const auto Cold = Title->FindHandoff();
        const bool bColdTitle = Cold && Cold->terminal == 0 && Cold->doorLine == 6.0f &&
            Cold->rearLine == -6.0f && Idle.Equals(FVector(0, 25650, 162));
        Report.SetBoolField(TEXT("startsInAuthoredTitleRoom"), bColdTitle);
        if (!bColdTitle) return false;

        for (int32 Frame = 0; Frame < 160; ++Frame) Title->Tick(0.016f);
        const auto Handoff = Title->FindHandoff();
        const FVector Eye = Title->GetCrawlEye();
        const bool bNextClosed = Handoff && Handoff->terminal == 1 && Handoff->doorLine == 18.0f &&
            FMath::IsNearlyEqual(Eye.X, 294.4, 0.01);
        Report.SetBoolField(TEXT("selectsNextClosedDoorWhenFirstDoorIsMoving"), bNextClosed);
        if (!bNextClosed) return false;

        auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>(Params);
        if (!Runtime) return false;
        Runtime->bFollowPlayer = false;
        Runtime->bUseAuthoredModules = true;
        Runtime->bUseReceptionOpening = true;
        Runtime->bUseExitSequence = true;
        Runtime->Seed = 20656951;
        Runtime->ConfigureTitleHandoff(Eye, Handoff->doorLine * 100.0f, Handoff->rearLine * 100.0f);
        if (!Runtime->PrepareOpening() || !Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation())) return false;

        Title->FinishTitle(*Runtime);
        // Body instances for mesh-only architecture can finish registration after the engine frame.
        // The commandlet places and tests the complete corridor within the same frame.
        if (FPhysScene* Scene = World->GetPhysicsScene()) Scene->ProcessDeferredCreatePhysicsState();
        const bool bSeamless = (Runtime->GetPreviewSpawnWorldLocation() + FVector::UpVector * 74.5).Equals(Eye, 0.01) &&
            Runtime->GetEntranceWorldLocation().Equals(FVector(1800, 25650, 0), 0.01) && !Title->FindHandoff();
        const FVector Threshold = Runtime->GetEntranceWorldLocation();
        FHitResult TitleFloor, StationFloor, EntranceWall;
        const auto TraceFloor = [&](FVector At, FHitResult& Hit)
        {
            return World->LineTraceSingleByChannel(Hit, At + FVector::UpVector * 25, At - FVector::UpVector * 25, ECC_Visibility);
        };
        const bool bRetainedTitleFloor = TraceFloor(FVector(Eye.X, Eye.Y, 0), TitleFloor) && TitleFloor.GetActor() == Title;
        const bool bStationStreamed = TraceFloor(Threshold + FVector(150, 0, 0), StationFloor) && StationFloor.GetActor() == Runtime;
        const bool bFacade = World->LineTraceSingleByChannel(EntranceWall, Threshold + FVector(-60, 700, 130),
            Threshold + FVector(60, 700, 130), ECC_Visibility) && EntranceWall.GetActor() == Title;
        Report.SetBoolField(TEXT("playerEyeAndMapThresholdAlignAtHandoff"), bSeamless);
        Report.SetBoolField(TEXT("retainedTitleFloorHasCollision"), bRetainedTitleFloor);
        Report.SetBoolField(TEXT("authoredStationFloorMeetsTitle"), bStationStreamed);
        Report.SetBoolField(TEXT("wideTitleFacadeHasCollision"), bFacade);
        Report.SetNumberField(TEXT("terminalDoorNorthCm"), Threshold.X);
        Report.SetStringField(TEXT("titleFloorTrace"), GetNameSafe(TitleFloor.GetComponent()));
        Report.SetStringField(TEXT("stationFloorTrace"), GetNameSafe(StationFloor.GetComponent()));
        Report.SetStringField(TEXT("titleFacadeTrace"), GetNameSafe(EntranceWall.GetComponent()));
        const auto* Station = Runtime->GetOpeningStation();
        const bool bLinerInPlace = Runtime->IsTitleStartAreaBuilt() && Station && Station->RoomTrim.IsLinerActive();
        const FVector North = Runtime->GetActorForwardVector();
        Runtime->UpdateOpeningEntrance(Threshold - North * 148., .10f);
        Runtime->UpdateOpeningEntrance(Threshold - North * 90., .10f);
        for (int32 Frame = 0; Frame < 12; ++Frame)
            Runtime->UpdateOpeningEntrance(Threshold - North * 45., .10f);
        const bool bDoorOpened = Runtime->IsEntrancePassable();
        for (int32 Frame = 0; Frame < 14; ++Frame)
            Runtime->UpdateOpeningEntrance(Threshold + North * 450., .10f);

        const bool bDoorSealed = Runtime->IsEntranceSealed();
        Title->Tick(.016f);
        Title->Tick(.60f);
        const bool bLinerSurvivesHalfFade = Station && Station->RoomTrim.IsLinerActive() && IsValid(Title);
        Title->Tick(.60f);
        for (int32 Frame = 0; Frame < 16 && IsValid(Title); ++Frame) Title->Tick(.016f);
        const bool bKeepsTerminalWhileBuilt = IsValid(Title) && Runtime->IsTitleStartAreaBuilt() &&
            Station && Station->RoomTrim.IsLinerActive();

        const FVector Far = Threshold + FVector(64000., 0., 0.);
        const bool bRingUnloaded = Runtime->RefreshAtWorldLocation(Far) && !Runtime->IsTitleStartAreaBuilt();
        if (IsValid(Title)) Title->Tick(.016f);
        const bool bReturned = !IsValid(Title) && Station && !Station->RoomTrim.IsLinerActive() &&
            Runtime->IsEntranceSealed() && !Runtime->IsEntrancePassable();

        const bool bRebuilt = Runtime->RefreshAtWorldLocation(Threshold + North * 180.);
        if (FPhysScene* Scene = World->GetPhysicsScene()) Scene->ProcessDeferredCreatePhysicsState();
        FHitResult DataWall;
        const FVector EyeAtDoor = Threshold + FVector::UpVector * 130.;
        const bool bReplacedBySolidWall = World->LineTraceSingleByChannel(DataWall, EyeAtDoor + North * 70.,
            EyeAtDoor - North * 70., ECC_Visibility) && DataWall.GetActor() == Runtime &&
            FMath::IsNearlyEqual(FVector::DotProduct(DataWall.ImpactPoint - EyeAtDoor, North), 8., .25);
        Report.SetBoolField(TEXT("borrowedStripHasVisibleLiner"), bLinerInPlace);
        Report.SetBoolField(TEXT("terminalDoorOpensAndSeals"), bDoorOpened && bDoorSealed);
        Report.SetBoolField(TEXT("linerStaysDuringTitleLightFade"), bLinerSurvivesHalfFade);
        Report.SetBoolField(TEXT("terminalStaysWhileAnyChunkTouchesStrip"), bKeepsTerminalWhileBuilt);
        Report.SetBoolField(TEXT("ringUnloadReturnsStripAndSwapsLiner"), bRingUnloaded && bReturned);
        Report.SetBoolField(TEXT("returningToStationBuildsSolidWallAtOriginalDepth"), bRebuilt && bReplacedBySolidWall);

        bool bDetailedLockedEntrance = true;
        if (Station && Station->RoomTrim.GetEntranceDress().IsMounted())
        {
            const auto& Art = Station->RoomTrim.GetEntranceDress();
            const auto Leaves = Art.GetLockedLeaves();
            bDetailedLockedEntrance = bReturned && bRebuilt && Leaves.Num() == 2;
            for (int32 Index = 0; bDetailedLockedEntrance && Index < Leaves.Num(); ++Index)
            {
                const auto* Lock = Leaves[Index].LockPoint.Get();
                if (!Lock)
                {
                    bDetailedLockedEntrance = false;
                    break;
                }
                const FVector At = Lock->GetComponentLocation();
                const FVector From = At + North * 120.;
                FHitResult Wall;
                const bool bPhysicalWall = World->LineTraceSingleByChannel(Wall, From, At - North * 80., ECC_Visibility);
                const auto Leaf = Runtime->FindTitleEntranceLeaf(From, -North, Wall.Distance);
                const bool bReachesOnlyBeforeWall = bPhysicalWall && Leaf.Get(INDEX_NONE) == Index &&
                    !Runtime->FindTitleEntranceLeaf(From, -North, 60.);
                bDetailedLockedEntrance = bReachesOnlyBeforeWall && Runtime->RattleTitleEntranceLeaf(Index, From) &&
                    Art.IsLockedRattling(Index) && !Runtime->RattleTitleEntranceLeaf(Index, From);
            }
            Report.SetBoolField(TEXT("bothDetailedLeavesRattleWithinReachAndEnforceCooldown"), bDetailedLockedEntrance);
        }
        Runtime->Destroy();
        if (IsValid(Title)) Title->Destroy();
        const bool bPassed = bSeamless && bRetainedTitleFloor && bStationStreamed && bFacade && bLinerInPlace &&
            bDoorOpened && bDoorSealed && bLinerSurvivesHalfFade && bKeepsTerminalWhileBuilt && bRingUnloaded &&
            bReturned && bRebuilt && bReplacedBySolidWall && bDetailedLockedEntrance;
        if (!bPassed || PreviewLevel.IsEmpty()) return bPassed;
        if (!PreviewLevel.StartsWith(TEXT("/Game/FrontRooms/UnityMapped/")) ||
            !FPackageName::IsValidLongPackageName(PreviewLevel) || FPackageName::DoesPackageExist(PreviewLevel)) return false;
        World->GetWorldSettings()->DefaultGameMode = AFrontRoomsCampaignMode::StaticClass();
        const bool bSaved = UEditorLoadingAndSavingUtils::SaveMap(World, PreviewLevel);
        if (bSaved) Report.SetStringField(TEXT("previewLevel"), PreviewLevel);
        return bSaved;
    }
#endif

    bool CompareSeed(FParity& Parity, const FString& Path, const FFrontRoomsModuleCatalog* Catalog)
    {
        const FObject Oracle = ReadObject(Path);
        int32 Seed;
        const FValues* ExpectedChunks = nullptr;
        if (!ReadInt(Oracle, TEXT("seed"), Seed) || !Oracle->TryGetArrayField(TEXT("chunks"), ExpectedChunks) ||
            ExpectedChunks->IsEmpty()) return false;

        if (Catalog)
        {
            FString Schema, Commit, UnityVersion;
            int32 Version;
            if (!Oracle->TryGetStringField(TEXT("schema"), Schema) || Schema != TEXT("frontrooms.unreal.authored-chunks") ||
                !ReadInt(Oracle, TEXT("schemaVersion"), Version) || Version != 1 ||
                !Oracle->TryGetStringField(TEXT("sourceCommit"), Commit) || Commit != Catalog->SourceCommit ||
                !Oracle->TryGetStringField(TEXT("unityVersion"), UnityVersion) || UnityVersion != Catalog->UnityVersion) return false;
        }

        // Chunk output is read by the verifier alone. The generator receives its settings and authored module inputs.
        MapGenerator Generator = Catalog ? MapGenerator(Catalog->Settings(Seed), Catalog->Modules) : MapGenerator(Seed);
        TMap<FIntPoint, ChunkSnapshot> Chunks;
        for (const auto& Value : *ExpectedChunks)
        {
            const FObject Expected = Value->AsObject();
            int32 X, Y, Revision, Tier;
            if (!ReadInt(Expected, TEXT("x"), X) || !ReadInt(Expected, TEXT("y"), Y) ||
                !ReadInt(Expected, TEXT("revision"), Revision) || !ReadInt(Expected, TEXT("tier"), Tier)) return false;
            const FIntPoint Coord(X, Y);
            if (Chunks.Contains(Coord)) return false;
            const ChunkSnapshot Actual = Generator.Generate(GridCoord{X, Y}, Revision, Tier);
            CompareChunk(Parity, Expected, Actual,
                FString::Printf(TEXT("seed %d, chunk %d,%d, revision %d"), Seed, X, Y, Revision), Catalog);
            Chunks.Add(Coord, Actual);
        }
        CompareSeams(Parity, Seed, Chunks);
        Parity.OracleFiles.Add(MakeShared<FJsonValueString>(FPaths::GetCleanFilename(Path)));
        ++Parity.Seeds;
        return true;
    }
}

UFrontRoomsRuntimeParityCommandlet::UFrontRoomsRuntimeParityCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UFrontRoomsRuntimeParityCommandlet::Main(const FString& Params)
{
    FString RuleGoldens;
    if (FParse::Value(*Params, TEXT("RuleGoldens="), RuleGoldens)) return CompareRuleGoldens(RuleGoldens) ? 0 : 2;

    FString GoldenRoot, ReportPath, CatalogPath;
    FParse::Value(*Params, TEXT("GoldenRoot="), GoldenRoot);
    FParse::Value(*Params, TEXT("Report="), ReportPath);
    if (GoldenRoot.IsEmpty() || ReportPath.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("Pass -GoldenRoot=<Unity oracle folder> and -Report=<output JSON>."));
        return 1;
    }

    FParse::Value(*Params, TEXT("ModuleCatalog="), CatalogPath);
    FFrontRoomsModuleCatalog Catalog;
    const bool bAuthored = !CatalogPath.IsEmpty();
    if (bAuthored)
    {
        FString Error;
        if (!FFrontRoomsModuleCatalog::Load(CatalogPath, Catalog, Error, true))
        {
            UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
            return 1;
        }
    }

    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files, *(GoldenRoot / TEXT("seed-*.json")), true, false);
    if (Files.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("No Unity golden seeds at %s."), *GoldenRoot);
        return 1;
    }
    Files.Sort();
    FParity Parity;
    for (const FString& File : Files)
    {
        if (!CompareSeed(Parity, GoldenRoot / File, bAuthored ? &Catalog : nullptr))
        {
            UE_LOG(LogTemp, Error, TEXT("Invalid Unity oracle: %s"), *File);
            return 1;
        }
    }

    int32 Compared = 0;
    int32 Mismatches = 0;
    FObject Fields = MakeShared<FJsonObject>();
    for (const auto& Pair : Parity.Field)
    {
        const FMetric& Metric = Pair.Value;
        FObject Record = MakeShared<FJsonObject>();
        Record->SetNumberField(TEXT("compared"), Metric.Compared);
        Record->SetNumberField(TEXT("mismatches"), Metric.Mismatches);
        if (!Metric.FirstMismatch.IsEmpty()) Record->SetStringField(TEXT("firstMismatch"), Metric.FirstMismatch);
        Fields->SetObjectField(Pair.Key, Record);
        Compared += Metric.Compared;
        Mismatches += Metric.Mismatches;
    }
    FObject Report = MakeShared<FJsonObject>();
    Report->SetStringField(TEXT("schema"), TEXT("frontrooms.unreal.runtime-generator-parity"));
    bool bRuntimePassed = true;
#if WITH_EDITOR
    if (FParse::Param(*Params, TEXT("InstallModuleCatalog")))
    {
        FString SidecarPath;
        FParse::Value(*Params, TEXT("SidecarReport="), SidecarPath);
        bRuntimePassed = bAuthored && Mismatches == 0 && InstallRuntimeCatalog(CatalogPath, SidecarPath, Report);
        if (!bRuntimePassed) UE_LOG(LogTemp, Error, TEXT("Installing the catalog requires matching authored fixtures and -SidecarReport=<valid import report>."));
    }
    if (bRuntimePassed && FParse::Param(*Params, TEXT("StreamingSmoke")))
    {
        FString PreviewLevel;
        FParse::Value(*Params, TEXT("PreviewLevel="), PreviewLevel);
        FObject Streaming = MakeShared<FJsonObject>();
        bRuntimePassed = TestStreaming(PreviewLevel, Streaming, bAuthored);
        Report->SetObjectField(TEXT("streaming"), Streaming);
    }
#endif
#if WITH_EDITOR
    if (bRuntimePassed && FParse::Param(*Params, TEXT("ReceptionSmoke")))
    {
        FString PreviewLevel;
        FParse::Value(*Params, TEXT("ReceptionPreviewLevel="), PreviewLevel);
        FObject Reception = MakeShared<FJsonObject>();
        bRuntimePassed = TestFrontRoomsReception(PreviewLevel, *Reception);
        Reception->SetBoolField(TEXT("passed"), bRuntimePassed);
        Report->SetObjectField(TEXT("reception"), Reception);
    }
#endif

#if WITH_EDITOR
    if (bRuntimePassed && FParse::Param(*Params, TEXT("ExitSmoke")))
    {
        FString PreviewLevel;
        FParse::Value(*Params, TEXT("ExitPreviewLevel="), PreviewLevel);
        FString FloorOraclePath;
        FParse::Value(*Params, TEXT("FloorOracle="), FloorOraclePath);
        FObject Exit = MakeShared<FJsonObject>();
        bRuntimePassed = TestFrontRoomsExit(PreviewLevel, *Exit, FloorOraclePath);
        Exit->SetBoolField(TEXT("passed"), bRuntimePassed);
        Report->SetObjectField(TEXT("exit"), Exit);
    }
    FString VestibuleOraclePath;
    if (bRuntimePassed && FParse::Value(*Params, TEXT("VestibuleOracle="), VestibuleOraclePath))
    {
        FObject Vestibule = MakeShared<FJsonObject>();
        bRuntimePassed = TestFrontRoomsVestibule(VestibuleOraclePath, *Vestibule);
        Vestibule->SetBoolField(TEXT("passed"), bRuntimePassed);
        Report->SetObjectField(TEXT("vestibule"), Vestibule);
    }
    if (bRuntimePassed && FParse::Param(*Params, TEXT("WindowSmoke")))
    {
        FObject Windows = MakeShared<FJsonObject>();
        bRuntimePassed = TestWindows(*Windows);
        Windows->SetBoolField(TEXT("passed"), bRuntimePassed);
        Report->SetObjectField(TEXT("windows"), Windows);
    }
    if (bRuntimePassed && FParse::Param(*Params, TEXT("TitleSmoke")))
    {
        FString PreviewLevel;
        FParse::Value(*Params, TEXT("CampaignPreviewLevel="), PreviewLevel);
        FObject Title = MakeShared<FJsonObject>();
        bRuntimePassed = TestTitleHandoff(PreviewLevel, *Title);
        Title->SetBoolField(TEXT("passed"), bRuntimePassed);
        Report->SetObjectField(TEXT("title"), Title);
    }
#endif

    Report->SetStringField(TEXT("status"), Mismatches == 0 && bRuntimePassed ? TEXT("passed") : TEXT("partial"));
    Report->SetStringField(TEXT("coverage"), TEXT("Portable generator fields and two-way chunk seams; see fields for exact comparisons."));
    Report->SetArrayField(TEXT("oracleFiles"), Parity.OracleFiles);
    Report->SetNumberField(TEXT("seeds"), Parity.Seeds);
    Report->SetNumberField(TEXT("chunks"), Parity.Chunks);
    if (bAuthored)
    {
        int32 Rotations = 0;
        for (const RoomModuleData& Module : Catalog.Modules) Rotations += Module.allowRotate ? 4 : 1;
        Report->SetStringField(TEXT("sourceCommit"), Catalog.SourceCommit);
        Report->SetStringField(TEXT("unityVersion"), Catalog.UnityVersion);
        Report->SetNumberField(TEXT("authoredModules"), Catalog.Modules.size());
        Report->SetNumberField(TEXT("moduleRotationsMatched"), Rotations);
        Report->SetNumberField(TEXT("modulePlacements"), Parity.ModulePlacements);
    }
    Report->SetNumberField(TEXT("compared"), Compared);
    Report->SetNumberField(TEXT("mismatches"), Mismatches);
    Report->SetObjectField(TEXT("fields"), Fields);
    FString Json;
    if (!FJsonSerializer::Serialize(Report.ToSharedRef(), TJsonWriterFactory<>::Create(&Json)) ||
        !FFileHelper::SaveStringToFile(Json, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return 1;
    UE_LOG(LogTemp, Display, TEXT("Runtime generator parity: %d seeds, %d chunks, %d mismatches in %d comparisons. Report: %s"),
        Parity.Seeds, Parity.Chunks, Mismatches, Compared, *ReportPath);
    return Mismatches == 0 && bRuntimePassed ? 0 : 2;
}
