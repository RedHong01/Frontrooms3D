#include "FrontRoomsWallRows.h"
#include "../../../UnrealCore/FrontRoomsDesktopAirRows.hpp"
#include "FrontRoomsAmbientToneMaterial.h"
#include "FrontRoomsPairStrip.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsWallRowStore.h"
#include "../../../UnrealCore/FrontRoomsMapRoomTone.hpp"

#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformProcess.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/Crc.h"
#include "Misc/Paths.h"
#include "Math/Float16Color.h"
#include "RHITypes.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsWallRows
{
    namespace
    {
        TAutoConsoleVariable<float> CVarDarkShare(TEXT("FrontRooms.Ambient.DarkShare"), .3f,
            TEXT("Painted ambient kept by a room with its lamps out."));
        TAutoConsoleVariable<float> CVarLitShare(TEXT("FrontRooms.Ambient.LitShare"), .1f,
            TEXT("Painted ambient kept by a lit room while Lumen bounces its light."));

        float ReadLampPower(const ULightComponent* Light, const TSharedPtr<const float>& LogicalPower)
        {
            if (!Light || !Light->IsVisible()) return 0.f;
            return LogicalPower ? *LogicalPower : Light->Intensity;
        }

        constexpr TCHAR PackagePath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_MapFixtureWalls");
        constexpr TCHAR MaterialPath[] =
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_MapFixtureWalls.M_MapFixtureWalls");
        constexpr int32 Bins = 512;
        constexpr int32 GridSide = 128;
        constexpr double MetresPerCm = .01;
        constexpr double Tile = 3.;
        const FName LampParameter(TEXT("FixtureLamp"));

        struct FRow
        {
            int32 Side;
            int32 StartX;
            int32 StartY;
            float LampX;
            float LampY;
            float LampHeight;
            float Cap;
        };

        static_assert(sizeof(FCell) == 56);
        static_assert(STRUCT_OFFSET(FCell, East) == 8);
        static_assert(STRUCT_OFFSET(FCell, Built) == 48);
        static_assert(sizeof(FRow) == 28);

        using FVersion = uint32 (*)();
        using FBake = int32 (*)(const FCell*, int32, const FRow*, int32, uint16*, int32, float);
        using FBakeWithRaw = int32 (*)(const FCell*, int32, const FRow*, int32, uint16*, int32, float, float*, int32);

        struct FSolver
        {
            FBake Bake = nullptr;
            FBakeWithRaw BakeWithRaw = nullptr;
        };

        FSolver LoadSolver()
        {
#if PLATFORM_WINDOWS
            const FString File = TEXT("FrontRoomsWallRowsNative.dll");
            const FString Locations[] = {
                FPaths::ProjectSavedDir() / TEXT("WallRowsNative/win-x64") / File,
                FPaths::ProjectDir() / TEXT("Binaries/Win64") / File
            };
            for (const FString& Location : Locations)
            {
                const FString Absolute = FPaths::ConvertRelativePathToFull(Location);
                if (!FPaths::FileExists(Absolute)) continue;
                void* Library = FPlatformProcess::GetDllHandle(*Absolute);
                if (!Library) continue;
                auto* Version = reinterpret_cast<FVersion>(FPlatformProcess::GetDllExport(Library, TEXT("FrontRoomsWallRowsAbiVersion")));
                auto* Solver = reinterpret_cast<FBake>(FPlatformProcess::GetDllExport(Library, TEXT("FrontRoomsWallRowsBake")));
                if (Version && Version() == 1 && Solver)
                    return {Solver, reinterpret_cast<FBakeWithRaw>(FPlatformProcess::GetDllExport(Library, TEXT("FrontRoomsWallRowsBakeWithRaw")))};
                FPlatformProcess::FreeDllHandle(Library);
            }
#endif
            return {};
        }

        int32 CellSlot(int32 X, int32 Y)
        {
            return (X & (GridSide - 1)) + (Y & (GridSide - 1)) * GridSide;
        }

        // The rows change every few steps. Writing them into the texture that is there already spares a wait for the
        // render thread and a new binding of every lamp. The new rows and what refers to them arrive in the same frame.
        UTexture2D* WriteRows(UTexture2D* Current, int32 Capacity, int32 Used, TConstArrayView<uint8> Bytes)
        {
            constexpr int32 TexelBytes = 4 * sizeof(uint16);
            constexpr int32 RowBytes = Bins * TexelBytes;
            check(Used <= Capacity && Bytes.Num() == Capacity * RowBytes);
            if (Current && Current->GetResource())
            {
                if (Used == 0) return Current;
                auto* Data = new uint8[Used * RowBytes];
                FMemory::Memcpy(Data, Bytes.GetData(), Used * RowBytes);
                Current->UpdateTextureRegions(0, 1, new FUpdateTextureRegion2D(0, 0, 0, 0, Bins, Used), RowBytes, TexelBytes, Data,
                    [](uint8* Buffer, const FUpdateTextureRegion2D* Region)
                    {
                        delete[] Buffer;
                        delete Region;
                    });
                return Current;
            }
            // Passing the bytes along would create the resource twice.
            UTexture2D* Next = UTexture2D::CreateTransient(Bins, Capacity, PF_FloatRGBA);
            if (!Next) return nullptr;
            FTexture2DMipMap& Mip = Next->GetPlatformData()->Mips[0];
            FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Bytes.GetData(), Bytes.Num());
            Mip.BulkData.Unlock();
            Next->SRGB = false;
            Next->Filter = TF_Nearest;
            Next->AddressX = TA_Clamp;
            Next->AddressY = TA_Clamp;
            Next->NeverStream = true;
            Next->UpdateResource();
            return Next;
        }

        uint32 GetFingerprint(TConstArrayView<FCell> Cells, TConstArrayView<FLamp> Lamps, const FTransform& Transform)
        {
            uint32 Hash = GetTypeHash(Transform.GetTranslation());
            for (const FCell& Cell : Cells)
            {
                Hash = HashCombineFast(Hash, GetTypeHash(FIntPoint(Cell.X, Cell.Y)));
                Hash = HashCombineFast(Hash, FCrc::MemCrc32(&Cell.East, sizeof(FOpening) * 2u));
                const uint32 State = Cell.Built | (static_cast<uint32>(Cell.EastKind) << 8) |
                    (static_cast<uint32>(Cell.NorthKind) << 16) | (static_cast<uint32>(Cell.EastOpen) << 24) |
                    (static_cast<uint32>(Cell.NorthOpen) << 25) | (static_cast<uint32>(Cell.Theme) << 26);
                Hash = HashCombineFast(Hash, State);
            }
            for (const FLamp& Lamp : Lamps)
            {
                Hash = HashCombineFast(Hash, GetTypeHash(Lamp.Cell));
                Hash = HashCombineFast(Hash, GetTypeHash(Lamp.RangeCm));
                Hash = HashCombineFast(Hash, GetTypeHash(Lamp.BaseLumens));
                Hash = HashCombineFast(Hash, PointerHash(Lamp.Light));
                Hash = HashCombineFast(Hash, GetTypeHash(Lamp.bPair));
                if (Lamp.Light) Hash = HashCombineFast(Hash, GetTypeHash(Lamp.Light->GetComponentLocation()));
            }
            return Hash;
        }
    }

    struct FState::FRowStore final
    {
        bool Read(const FSolver& Solver, TConstArrayView<FCell> Cells, TConstArrayView<FCell> Grid, TConstArrayView<FRow> Rows,
            float RootHeight, TArrayView<uint16> Pixels, TArrayView<float> Raw)
        {
            return Store.Read(Cells, Rows, RootHeight, Pixels, Raw, [&](const FRow& Row, TArrayView<uint16> Halves, TArrayView<float> Metres)
            {
                return (Solver.BakeWithRaw
                    ? Solver.BakeWithRaw(Grid.GetData(), Grid.Num(), &Row, 1, Halves.GetData(), Halves.Num(), RootHeight, Metres.GetData(), Metres.Num())
                    : Solver.Bake(Grid.GetData(), Grid.Num(), &Row, 1, Halves.GetData(), Halves.Num(), RootHeight)) == 0;
            });
        }

        TRowStore<FRow, Bins * 4, GridSide> Store;
    };

    float FLamp::ReadDirectPower() const
    {
        return ReadLampPower(Light, LogicalPower);
    }

    struct FState::FRoomTone final
    {
        struct FProbeLamp
        {
            TWeakObjectPtr<ULightComponent> Light;
            FIntPoint Cell;
            float BaseLumens;
            float RangeCm;
            TSharedPtr<const float> LogicalPower;
            frontrooms::migration::MapRoomToneProbes Probes;
        };

        struct FToneCell
        {
            uint8 Theme = 0;
            float Fill = 0.f;
            float Sum = 0.f;

            FLinearColor Color() const
            {
                const auto RGB = frontrooms::migration::MapRoomToneAmbient(Fill, static_cast<frontrooms::migration::ZoneTheme>(Theme));
                return FLinearColor(RGB[0], RGB[1], RGB[2], 1.f + FMath::Clamp(Fill, 0.f, 1.f));
            }
        };

        TArray<FProbeLamp> Lamps;
        TMap<FIntPoint, FToneCell> Cells;
        FIntPoint GridAnchor = FIntPoint::ZeroValue;
        TWeakObjectPtr<UPostProcessComponent> Volume;
        TWeakObjectPtr<UMaterialInstanceDynamic> Blendable;
        TStrongObjectPtr<UTexture2D> Texture;
        bool bNeedsUpload = false;

        // Lumen's bounce replaces most of the painted ambient in a lit room. Rooms with their lamps out keep it all.
        void ShareAmbient()
        {
            const FVector2f Next(CVarDarkShare.GetValueOnGameThread(),
                FrontRoomsTracedLight::IsLive() ? CVarLitShare.GetValueOnGameThread() : 1.f);
            auto* Material = Blendable.Get();
            if (!Material || Next == Share) return;
            FrontRoomsAmbientToneMaterial::UpdateShare(*Material, Next.X, Next.Y);
            Share = Next;
        }

        FVector2f Share = FVector2f(-1.f);

        void Update(bool bChangedCells)
        {
            ShareAmbient();
            using namespace frontrooms::migration;
            for (auto& Entry : Cells) Entry.Value.Sum = 0.f;
            for (const FProbeLamp& Lamp : Lamps)
            {
                const float Power = ReadLampPower(Lamp.Light.Get(), Lamp.LogicalPower);
                if (Power <= 0.f) continue;
                AccumulateMapRoomToneLamp({Lamp.Cell.X, Lamp.Cell.Y}, Lamp.Probes, Power, Lamp.BaseLumens,
                    [this](GridCoord At, float Gain)
                    {
                        if (auto* Entry = Cells.Find(FIntPoint(At.x, At.y))) Entry->Sum += Gain;
                    });
            }

            bNeedsUpload |= bChangedCells || !Texture.IsValid();
            for (auto& Entry : Cells)
            {
                auto& Cell = Entry.Value;
                const float Next = RetainMapRoomToneFill(Cell.Fill, MapRoomToneFill(Cell.Sum));
                bNeedsUpload |= Next != Cell.Fill;
                Cell.Fill = Next;
            }
            if (!bNeedsUpload || (Texture.IsValid() && !Texture->GetResource())) return;

            TArray<FFloat16Color> Pixels;
            Pixels.Init(FFloat16Color(FLinearColor::Transparent), GridSide * GridSide);
            for (const auto& Entry : Cells)
            {
                const FIntPoint At = Entry.Key - GridAnchor;
                if (At.X >= 0 && At.Y >= 0 && At.X < GridSide && At.Y < GridSide)
                    Pixels[At.X + At.Y * GridSide] = FFloat16Color(Entry.Value.Color());
            }

            const int32 PixelBytes = sizeof(FFloat16Color);
            const int32 ByteCount = Pixels.Num() * PixelBytes;
            if (!Texture.IsValid())
            {
                const TConstArrayView<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels.GetData()), ByteCount);
                UTexture2D* Created = UTexture2D::CreateTransient(GridSide, GridSide, PF_FloatRGBA, NAME_None, Bytes);
                if (!Created) return;
                Created->SRGB = false;
                Created->Filter = TF_Nearest;
                Created->NeverStream = true;
                Created->UpdateResource();
                Texture.Reset(Created);
                bNeedsUpload = false;
                return;
            }

            bNeedsUpload = false;
            auto* Data = new uint8[ByteCount];
            FMemory::Memcpy(Data, Pixels.GetData(), ByteCount);
            auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, GridSide, GridSide);
            Texture->UpdateTextureRegions(0, 1, Region, GridSide * PixelBytes, PixelBytes, Data,
                [](uint8* Buffer, const FUpdateTextureRegion2D* UploadedRegion)
                {
                    delete[] Buffer;
                    delete UploadedRegion;
                });
        }

        bool bRunVariant = false;
        FLinearColor RunWeights = FLinearColor::Transparent;
        FrontRoomsPairStrip::FTable Strip;

        // A lamp's place in the list is its wall row. The spot of a traced lamp is dark: its lenses light the strip themselves.
        void DrawStrip(UTexture2D* Rows)
        {
            auto* Material = Blendable.Get();
            if (!Material || !Rows) return;
            Strip.Begin();
            for (int32 Row = 0; Row < Lamps.Num(); ++Row)
            {
                const FProbeLamp& Lamp = Lamps[Row];
                const auto* Spot = Cast<USpotLightComponent>(Lamp.Light.Get());
                if (Spot && Spot->Intensity > 0.f)
                    Strip.Add(*Spot, ReadLampPower(Spot, Lamp.LogicalPower) / FrontRoomsPhotometry::SpotSolidAngle(Spot->OuterConeAngle),
                        FrontRoomsPairStrip::SlotOf(Lamp.Cell - GridAnchor), Row);
            }
            Material->SetTextureParameterValue(RowParameter, Rows);
            Strip.End(*Material);
        }

        void BindPresentation(const USceneComponent& Root)
        {
            AActor* Owner = Root.GetOwner();
            if (!Owner || !Texture.IsValid()) return;
            if (!Volume.IsValid())
            {
                auto* Post = NewObject<UPostProcessComponent>(Owner, NAME_None, RF_Transient);
                using FrontRoomsAmbientToneMaterial::ERegion;
                UMaterialInstanceDynamic* Material = nullptr;
                if (FrontRoomsRunD9::PrototypeEnabled())
                    Material = FrontRoomsAmbientToneMaterial::Bind(*Post,ERegion::MapRun);
                bRunVariant = Material != nullptr;
                if (!Material) Material = FrontRoomsAmbientToneMaterial::Bind(*Post,ERegion::Map);
                if (!Material) return;
                Post->bUnbound = true;
                Owner->AddInstanceComponent(Post);
                Post->RegisterComponent();
                Blendable = Material;
                Volume = Post;
                Share = FVector2f(-1.f);
                ShareAmbient();
            }
            if (auto* Material = Blendable.Get())
            {
                const auto Transform = Root.GetComponentTransform();
                constexpr double TileCm = Tile / MetresPerCm;
                const FVector Origin = Transform.TransformPosition(FVector(GridAnchor.Y * TileCm, GridAnchor.X * TileCm, 0.));
                const FVector X = Transform.InverseTransformVector(FVector::XAxisVector) / TileCm;
                const FVector Y = Transform.InverseTransformVector(FVector::YAxisVector) / TileCm;
                FrontRoomsAmbientToneMaterial::UpdateMap(*Material, Texture.Get(), FVector2D(Origin.X, Origin.Y),
                    FVector2D(X.Y, Y.Y), FVector2D(X.X, Y.X));
            }
        }

        void RemovePresentation()
        {
            if (auto* Post = Volume.Get())
            {
                if (auto* Owner = Post->GetOwner()) Owner->RemoveInstanceComponent(Post);
                Post->DestroyComponent();
            }
        }
    };

    void FState::SetRunAmbient(FLinearColor Weights)
    {
        if (!RoomTone || !RoomTone->bRunVariant || Weights == RoomTone->RunWeights) return;
        if (auto* Material = RoomTone->Blendable.Get())
        {
            FrontRoomsAmbientToneMaterial::UpdateRun(*Material,Weights);
            RoomTone->RunWeights = Weights;
        }
    }

    void FState::SetTitleRoomToneMask(const frontrooms::migration::TitleLightGate& Gate)
    {
        if (RoomTone)
            if (auto* Material = RoomTone->Blendable.Get()) FrontRoomsAmbientToneMaterial::UpdateTitle(*Material, Gate, true);
    }

    TOptional<FLinearColor> FState::GetRoomTone(FIntPoint Cell) const
    {
        if (!RoomTone) return {};
        if (const auto* Found = RoomTone->Cells.Find(Cell)) return Found->Color();
        return {};
    }

    UTexture2D* FState::AirRoomTone(FIntPoint& GridAnchor) const
    {
        if (!RoomTone) return nullptr;
        GridAnchor = RoomTone->GridAnchor;
        return RoomTone->Texture.Get();
    }

    UMaterialInstanceDynamic* FState::AirMapAmbient(UPostProcessComponent*& Presentation) const
    {
        Presentation = RoomTone ? RoomTone->Volume.Get() : nullptr;
        return RoomTone ? RoomTone->Blendable.Get() : nullptr;
    }

    void FState::ReadAirLamps(TArray<FLamp>& Out) const
    {
        Out.Reset();
        if (!RoomTone || !Texture.IsValid()) return;
        const int32 Count = FMath::Min(RoomTone->Lamps.Num(), static_cast<int32>(frontrooms::migration::air::PortableLampSlots));
        Out.Reserve(Count);
        // Keep the compact row indices, including any streamed-light holes.
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const auto& Lamp = RoomTone->Lamps[Index];
            Out.Add({Lamp.Light.Get(), Lamp.Cell, Lamp.RangeCm, Lamp.BaseLumens, Lamp.LogicalPower});
        }
    }

    struct FState::FDesktopAir final
    {
        frontrooms::migration::air::DesktopAirSlots Slots;
        TArray<FDesktopFixture> Fixtures;
        TOptional<uint32> Fingerprint;
        TStrongObjectPtr<UTexture2D> Rows;
    };

    UTexture2D* FState::ReadDesktopAir(TConstArrayView<FDesktopFixture>& Fixtures) const
    {
        Fixtures = DesktopAir && DesktopAir->Rows.IsValid() ? MakeArrayView(DesktopAir->Fixtures) : TConstArrayView<FDesktopFixture>{};
        return DesktopAir ? DesktopAir->Rows.Get() : nullptr;
    }

    void FState::RefreshDesktopAir(const USceneComponent& Root, TConstArrayView<FCell> Cells,
        TConstArrayView<FDesktopFixture> Visible)
    {
        using namespace frontrooms::migration::air;
        if (Cells.IsEmpty() || Visible.IsEmpty())
        {
            DesktopAir.Reset();
            return;
        }

        static const FSolver Solver = LoadSolver();
        if (!Solver.Bake) return;
        if (!DesktopAir) DesktopAir = MakeShared<FDesktopAir>();
        auto& State = *DesktopAir;
        const FTransform Transform = Root.GetComponentTransform();

        TArray<FCell> Grid;
        Grid.SetNumZeroed(GridSide * GridSide);
        for (const FCell& Cell : Cells) Grid[CellSlot(Cell.X, Cell.Y)] = Cell;
        TArray<VisibleAirLamp, TInlineAllocator<DesktopVisibleCandidateCap>> Candidates;
        for (int32 Index = 0; Index < Visible.Num(); ++Index)
        {
            const auto& Fixture = Visible[Index];
            const auto& TileCell = Grid[CellSlot(Fixture.Cell.X, Fixture.Cell.Y)];
            if (!TileCell.Built || TileCell.X != Fixture.Cell.X || TileCell.Y != Fixture.Cell.Y) continue;
            const uint64 Id = (uint64(uint32(Fixture.Cell.X)) << 32u) | uint32(Fixture.Cell.Y);
            // Bias the packed value so the legitimate cell (-1,-1) never uses the empty marker.
            Candidates.Add({Id ^ 0x8000000000000000ull, Fixture.DistanceSquared, static_cast<size_t>(Index)});
        }
        auto Slots = State.Slots;
        const auto Bindings = Slots.Assign({Candidates.GetData(), static_cast<size_t>(Candidates.Num())}, DesktopLampSlots);
        TArray<FDesktopFixture> NextFixtures;
        NextFixtures.SetNum(static_cast<int32>(DesktopLampSlots));
        uint32 AtlasKey = GetFingerprint(Cells, {}, Transform);
        for (const auto Bound : Bindings)
            NextFixtures[static_cast<int32>(Bound.Slot)] = Visible[static_cast<int32>(Bound.SourceIndex)];
        for (int32 Index = 0; Index < NextFixtures.Num(); ++Index)
        {
            const auto& Fixture = NextFixtures[Index];
            if (Fixture.RangeCm <= 0.f) continue;
            AtlasKey = HashCombineFast(AtlasKey, GetTypeHash(Index));
            AtlasKey = HashCombineFast(AtlasKey, GetTypeHash(Fixture.Cell));
            AtlasKey = HashCombineFast(AtlasKey, GetTypeHash(Fixture.WorldPosition));
            AtlasKey = HashCombineFast(AtlasKey, GetTypeHash(Fixture.RangeCm));
        }
        if (State.Rows.IsValid() && State.Fingerprint == AtlasKey)
        {
            State.Fixtures = MoveTemp(NextFixtures);
            return;
        }

        std::vector<DesktopAirWallRow<FRow>> Requests;
        Requests.reserve(Bindings.size());
        for (const auto Bound : Bindings)
        {
            const auto& Fixture = NextFixtures[static_cast<int32>(Bound.Slot)];
            const FVector Local = Transform.InverseTransformPosition(Fixture.WorldPosition) * MetresPerCm;
            const int32 Radius = FMath::Clamp(FMath::CeilToInt((Fixture.RangeCm * MetresPerCm + 1.) / Tile), 1, 7);
            const int32 X = Fixture.Cell.X - Radius;
            const int32 Y = Fixture.Cell.Y - Radius;
            Requests.push_back({Bound.Slot, {2 * Radius + 1, X, Y,
                static_cast<float>(Local.Y - X * Tile), static_cast<float>(Local.X - Y * Tile),
                static_cast<float>(Local.Z), static_cast<float>(Fixture.RangeCm * MetresPerCm + 1.)}});
        }
        const float RootHeight = static_cast<float>(Transform.GetTranslation().Z * MetresPerCm);
        if (!Baked) Baked = MakeShared<FRowStore>();
        const auto Bake = [&](std::span<const FRow> Rows, std::span<uint16> Output)
        {
            return Baked->Read(Solver, Cells, Grid, MakeArrayView(Rows.data(), static_cast<int32>(Rows.size())), RootHeight,
                MakeArrayView(Output.data(), static_cast<int32>(Output.size())), {});
        };
        const auto Pixels = BakeDesktopAirWalls<FRow>(Requests, Bake);
        if (!Pixels)
        {
            State.Rows.Reset();
            State.Fingerprint.Reset();
            return;
        }
        const TConstArrayView<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels->data()), Pixels->size() * sizeof(uint16));
        auto* Next = WriteRows(State.Rows.Get(), static_cast<int32>(DesktopLampSlots), static_cast<int32>(DesktopLampSlots), Bytes);
        if (!Next)
        {
            State.Rows.Reset();
            State.Fingerprint.Reset();
            return;
        }

        State.Fingerprint = AtlasKey;
        State.Slots = MoveTemp(Slots);
        State.Fixtures = MoveTemp(NextFixtures);
        State.Rows.Reset(Next);
    }

    void FState::Refresh(const USceneComponent& Root, TConstArrayView<FCell> Cells, TConstArrayView<FLamp> Lamps)
    {
        if (!FApp::CanEverRender()) return;
        if (Cells.IsEmpty())
        {
            Reset();
            return;
        }

        static const FSolver Solver = LoadSolver();
        if (!Solver.Bake) return;
        const FTransform Transform = Root.GetComponentTransform();
        const uint32 NextFingerprint = GetFingerprint(Cells, Lamps, Transform);
        if (Fingerprint.IsSet() && *Fingerprint == NextFingerprint)
        {
            if (RoomTone)
            {
                RoomTone->Update(false);
                RoomTone->DrawStrip(Texture.Get());
            }
            return;
        }
        TArray<FCell> Grid;
        Grid.SetNumZeroed(GridSide * GridSide);
        for (const FCell& Cell : Cells) Grid[CellSlot(Cell.X, Cell.Y)] = Cell;
        TArray<FRow> Rows;
        TArray<FLamp> Lights;
        TArray<FVector> LampLocations;
        const int32 Reservation = FMath::Min(Lamps.Num(), PrimaryLampCapacity);
        Rows.Reserve(Reservation);
        Lights.Reserve(Reservation);
        LampLocations.Reserve(Reservation);
        for (const FLamp& Lamp : Lamps)
        {
            if (Rows.Num() == PrimaryLampCapacity) break;
            if (!Lamp.Light || Lamp.RangeCm <= 0.f) continue;
            const auto& Cell = Grid[CellSlot(Lamp.Cell.X, Lamp.Cell.Y)];
            if (!Cell.Built || Cell.X != Lamp.Cell.X || Cell.Y != Lamp.Cell.Y) continue;
            const FVector Local = Transform.InverseTransformPosition(Lamp.Light->GetComponentLocation()) * MetresPerCm;
            const int32 Radius = FMath::Clamp(FMath::CeilToInt((Lamp.RangeCm * MetresPerCm + 1.) / Tile), 1, 7);
            const int32 OriginX = Lamp.Cell.X - Radius;
            const int32 OriginY = Lamp.Cell.Y - Radius;
            Rows.Add({2 * Radius + 1, OriginX, OriginY,
                static_cast<float>(Local.Y - OriginX * Tile), static_cast<float>(Local.X - OriginY * Tile),
                static_cast<float>(Local.Z), static_cast<float>(Lamp.RangeCm * MetresPerCm + 1.)});
            Lights.Add(Lamp);
            LampLocations.Add(Local);
        }

        TArray<float> RawBins;
        if (!Rows.IsEmpty())
        {
            UMaterialInterface* Parent = LoadObject<UMaterialInterface>(nullptr, MaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (!Parent) return;
            constexpr int32 WordsPerRow = Bins * 4;
            TArray<uint16> Pixels;
            Pixels.SetNumZeroed(WordsPerRow * PrimaryLampCapacity);
            if (Solver.BakeWithRaw) RawBins.SetNumUninitialized(Rows.Num() * WordsPerRow);
            const float RootHeight = static_cast<float>(Transform.GetTranslation().Z * MetresPerCm);
            // Both outputs share the same offsets, and the rows on screen stay as they are until every row has succeeded.
            if (!Baked) Baked = MakeShared<FRowStore>();
            if (!Baked->Read(Solver, Cells, Grid, Rows, RootHeight, Pixels, RawBins)) return;

            const TConstArrayView<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(uint16));
            UTexture2D* Next = WriteRows(Texture.Get(), PrimaryLampCapacity, Rows.Num(), Bytes);
            if (!Next) return;

            for (int32 Index = 0; Index < Lights.Num(); ++Index)
            {
                auto* Light = Lights[Index].Light;
                auto* Material = Cast<UMaterialInstanceDynamic>(Light->LightFunctionMaterial);
                if (!Material || Material->Parent != Parent)
                {
                    Material = UMaterialInstanceDynamic::Create(Parent, Light);
                    FrontRoomsTracedLight::SetLightFunction(*Light, Material);
                    Light->SetLightFunctionFadeDistance(30000.f);
                    Light->SetLightFunctionDisabledBrightness(1.f);
                }
                const FVector Location = Light->GetComponentLocation() * MetresPerCm;
                Material->SetVectorParameterValue(LampParameter, FLinearColor(Location.Y, Location.Z, Location.X, Index));
                Material->SetTextureParameterValue(RowParameter, Next);
                FrontRoomsSquareLamps::SetFunction(*Material, Lights[Index].bPair);
            }
            if (!Texture.IsValid())
                UE_LOG(LogTemp, Display, TEXT("FrontRooms wall rows bound %d lamps across %d occupied cells."), Lights.Num(), Cells.Num());
            Texture.Reset(Next);
        }
        else
        {
            Texture.Reset();
        }
        Fingerprint = NextFingerprint;
        NumBound = Lights.Num();
        if (!Solver.BakeWithRaw) return;

        using namespace frontrooms::migration;
        const bool bFirstTone = !RoomTone;
        if (bFirstTone) RoomTone = MakeShared<FRoomTone>();
        TMap<FIntPoint, FRoomTone::FToneCell> ToneCells;
        ToneCells.Reserve(Cells.Num());
        FIntPoint Anchor(MAX_int32, MAX_int32);
        for (const FCell& Cell : Cells)
        {
            if (!Cell.Built) continue;
            const FIntPoint At(Cell.X, Cell.Y);
            Anchor.X = FMath::Min(Anchor.X, At.X);
            Anchor.Y = FMath::Min(Anchor.Y, At.Y);
            const auto* Existing = RoomTone->Cells.Find(At);
            ToneCells.Add(At, {Cell.Theme, Existing ? Existing->Fill : 0.f, 0.f});
        }
        RoomTone->GridAnchor = Anchor;
        RoomTone->Cells = MoveTemp(ToneCells);
        RoomTone->Lamps.Reset(Lights.Num());
        for (int32 Index = 0; Index < Lights.Num(); ++Index)
        {
            const auto& Lamp = Lights[Index];
            const FVector& Local = LampLocations[Index];
            const std::span<const float, MapRoomToneRowFloatCount> Probes(
                RawBins.GetData() + Index * MapRoomToneRowFloatCount, MapRoomToneRowFloatCount);
            RoomTone->Lamps.Add({Lamp.Light, Lamp.Cell, Lamp.BaseLumens, Lamp.RangeCm, Lamp.LogicalPower,
                ComputeMapRoomToneProbes(Probes, {Lamp.Cell.X, Lamp.Cell.Y},
                    static_cast<float>(Local.Y), static_cast<float>(Local.X), static_cast<float>(Local.Z))});
        }
        RoomTone->Update(true);
        RoomTone->BindPresentation(Root);
        RoomTone->DrawStrip(Texture.Get());
        if (bFirstTone)
            UE_LOG(LogTemp, Display, TEXT("FrontRooms room tone computed from %d unquantized lamp rows for %d occupied cells."),
                RoomTone->Lamps.Num(), RoomTone->Cells.Num());
    }

    void FState::Reset()
    {
        if (RoomTone) RoomTone->RemovePresentation();
        RoomTone.Reset();
        DesktopAir.Reset();
        Baked.Reset();
        Texture.Reset();
        Fingerprint.Reset();
        NumBound = 0;
    }

#if WITH_EDITOR
    const TCHAR* const ShaderText = TEXT(R"FR(
struct FFixtureRows
{
    float Visibility(Texture2D rows, float3 p, float3 lamp, int row)
    {
        float3 delta = p - lamp;
        float rad = length(delta.xz);
        if (rad < .0001) return 1.0;
        float angle = atan2(delta.z, delta.x);
        int bin = min(511, (int)(frac(angle / 6.28318530718) * 512.0));
        float4 limits = rows.Load(int3(bin, row, 0));
        float gain = 1.0 - smoothstep(limits.x - .02, limits.x + .06, rad);
        if (rad > limits.y && limits.y < 9999.0)
        {
            float y = lamp.y + delta.y * (limits.y / rad);
            gain *= smoothstep(limits.w - .015, limits.w + .015, y) *
                (1.0 - smoothstep(limits.z - .015, limits.z + .015, y));
        }
        return gain;
    }
};
FFixtureRows walls;
)FR");

    namespace
    {
        constexpr TCHAR Shader[] = TEXT(R"FR(
float3 p = LWCToFloat(WorldCm).yzx * .01;
FSquarePair lenses;
float pair = lenses.Light(FixtureLamp.xyz - p, Parameters.ScreenPosition, LampPair);
// Only faces that look at the lamp can be lit, so its side is the outside. The view-relative position keeps the derivative exact.
float3 local = LWCToFloat(LWCSubtract(LWCWorldCm, LWCCameraCm)).yzx * .01;
float3 surface = cross(ddx(local), ddy(local));
float norm2 = dot(surface, surface);
if (norm2 > 1e-20)
    p += surface * (rsqrt(norm2) * (dot(surface, FixtureLamp.xyz - p) >= 0.0 ? .05 : -.05));
return pair * walls.Visibility(FixtureWalls, p, FixtureLamp.xyz, (int)FixtureLamp.w);
)FR");

        template<typename T>
        T* Add(UMaterial& Material, int32 X, int32 Y)
        {
            auto* Node = NewObject<T>(&Material);
            Node->MaterialExpressionEditorX = X;
            Node->MaterialExpressionEditorY = Y;
            Material.GetExpressionCollection().AddExpression(Node);
            return Node;
        }

        void Wire(UMaterialExpressionCustom& ShaderNode, FName Name, UMaterialExpression& Source, int32 Pin = 0)
        {
            auto& Input = ShaderNode.Inputs.AddDefaulted_GetRef();
            Input.InputName = Name;
            Input.Input.Connect(Pin, &Source);
        }
    }

    bool Generate()
    {
        UPackage* Package = CreatePackage(PackagePath);
        auto* Material = LoadObject<UMaterial>(nullptr, MaterialPath, nullptr, LOAD_NoWarn);
        const bool bNew = Material == nullptr;
        if (bNew) Material = NewObject<UMaterial>(Package, FName(TEXT("M_MapFixtureWalls")), RF_Public | RF_Standalone);
        Material->PreEditChange(nullptr);
        Material->MaterialDomain = MD_LightFunction;
        Material->SetShadingModel(MSM_Unlit);
        Material->GetExpressionCollection().Empty();
        auto* ShaderNode = Add<UMaterialExpressionCustom>(*Material, -100, 0);
        ShaderNode->OutputType = CMOT_Float1;
        ShaderNode->Description = TEXT("FrontRooms fixture wall and aperture visibility");
        ShaderNode->Code = FString(FrontRoomsSquareLamps::ShaderText) + ShaderText + Shader;
        Wire(*ShaderNode, TEXT("WorldCm"), *Add<UMaterialExpressionWorldPosition>(*Material, -400, -230));
        Wire(*ShaderNode, TEXT("CameraCm"), *Add<UMaterialExpressionCameraPositionWS>(*Material, -400, -90));
        auto* Lamp = Add<UMaterialExpressionVectorParameter>(*Material, -400, 65);
        Lamp->ParameterName = LampParameter;
        Wire(*ShaderNode, LampParameter, *Lamp, 5);
        auto* Pair = Add<UMaterialExpressionVectorParameter>(*Material, -400, 420);
        Pair->ParameterName = FrontRoomsSquareLamps::FunctionParameter;
        Pair->DefaultValue = FLinearColor::Transparent;
        Wire(*ShaderNode, FrontRoomsSquareLamps::FunctionParameter, *Pair, 5);
        auto* Rows = Add<UMaterialExpressionTextureObjectParameter>(*Material, -400, 220);
        Rows->ParameterName = RowParameter;
        Rows->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
        if (!Rows->Texture) return false;
        Rows->SamplerType = SAMPLERTYPE_Color;
        Wire(*ShaderNode, RowParameter, *Rows);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, ShaderNode);
        Material->PostEditChange();
        if (bNew) FAssetRegistryModule::AssetCreated(Material);
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, Material,
            *FPackageName::LongPackageNameToFilename(PackagePath, FPackageName::GetAssetPackageExtension()), Args);
    }
#endif
}
