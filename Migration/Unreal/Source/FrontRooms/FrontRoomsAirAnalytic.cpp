#include "FrontRoomsAirAnalytic.h"
#include "FrontRoomsHighAirView.h"
#include "../../../UnrealCore/FrontRoomsAirMarchTransport.hpp"
#include "../../../UnrealCore/FrontRoomsDesktopAirSlots.hpp"
#include "../../../UnrealCore/FrontRoomsAirMoteMath.hpp"
#include "Engine/VolumeTexture.h"
#include "FrontRoomsAirAnalyticMaterial.h"
#include "FrontRoomsCreaseShade.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsWallRows.h"
#include "../../../UnrealCore/FrontRoomsAirTransport.hpp"
#include "../../../UnrealCore/FrontRoomsMapData.hpp"

#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace FrontRoomsAirAnalytic
{
    namespace
    {
        using namespace frontrooms::migration::air;
        constexpr float Tile = frontrooms::migration::MapConstants::CellSizeMeters;
        int32 ConfiguredWorldMotes()
        {
            static const int32 Count = []
            {
                int32 Value = MoteCountDefault;
                FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsMotes="), Value);
                return FMath::Clamp(Value, 0, MaximumMoteCount);
            }();
            return Count;
        }

        constexpr int32 MaxLamps = static_cast<int32>(PortableLampSlots);
        constexpr int32 ExpandedLamps = static_cast<int32>(DesktopLampSlots);
        constexpr int32 LampColumns = 4;
        constexpr int32 Window = 24;
        constexpr int32 MaxCellLamps = 16;
        constexpr int32 CellColumns = MaxCellLamps / 4;
        constexpr float ReachExtra = 2.2f;

        struct FLamp
        {
            FVector3f Position = FVector3f::ZeroVector;
            FVector3f Heading = FVector3f::ZeroVector;
            FVector2f Lens = FVector2f::ZeroVector;
            FVector3f Color = FVector3f::ZeroVector;
            float AreaRadiusSquared = 0.f;
            float Range = 0.f;
            float CosInner = 1.f;
            float CosOuter = 1.f;

            float Score(FVector3f At) const
            {
                if (Range <= 0.f) return 0.f;
                const FVector3f Delta = At - Position;
                const float DistanceSquared = Delta.SizeSquared();
                const float RangeSquared = Range * Range;
                if (DistanceSquared >= RangeSquared) return 0.f;
                const FVector3f Ray(Delta.X - FMath::Clamp(Delta.X, -Lens.X, Lens.X), Delta.Y,
                    Delta.Z - FMath::Clamp(Delta.Z, -Lens.Y, Lens.Y));
                const float LensDistanceSquared = Ray.SizeSquared();
                const float RangeFraction = FMath::Max(.04f, DistanceSquared) / RangeSquared;
                const float RangeGain = FMath::Clamp(1.f - RangeFraction * RangeFraction, 0.f, 1.f);
                const float CosAngle = FVector3f::DotProduct(Heading, Ray) / FMath::Sqrt(FMath::Max(1e-8f, LensDistanceSquared));
                const float AngleGain = FMath::Clamp((CosAngle - CosOuter) / FMath::Max(.001f, CosInner - CosOuter), 0.f, 1.f);
                return FMath::Square(RangeGain * AngleGain) / FMath::Max(.04f, LensDistanceSquared + AreaRadiusSquared);
            }
        };

        struct FHitLamp
        {
            float Score = 0.f;
            int32 Index = 0;
        };

        // Map coordinates are Unity's X/Y-up/Z, with Y kept at its absolute height for the existing wall rows.
        FVector3f ToMap(FVector World, const FTransform& Root)
        {
            const FVector Local = Root.InverseTransformPosition(World) * .01;
            return FVector3f(Local.Y, World.Z * .01, Local.X);
        }

        void BuildCells(TConstArrayView<FLamp> Lamps, FIntPoint Anchor, float Floor, TArray<FLinearColor>& Out)
        {
            const FVector3f Offsets[] = {
                {0.f, 1.2f, 0.f}, {.9f, 1.2f, 0.f}, {-.9f, 1.2f, 0.f},
                {0.f, 1.2f, .9f}, {0.f, 1.2f, -.9f}, {0.f, 2.3f, 0.f}
            };
            Out.Init(FLinearColor(-1.f, -1.f, -1.f, -1.f), Window * Window * CellColumns);
            for (int32 Y = 0; Y < Window; ++Y)
                for (int32 X = 0; X < Window; ++X)
                {
                    const FVector3f Centre((Anchor.X + X + .5f) * Tile, Floor, (Anchor.Y + Y + .5f) * Tile);
                    TArray<FHitLamp, TInlineAllocator<MaxLamps>> Scores;
                    for (int32 Index = 0; Index < Lamps.Num(); ++Index)
                    {
                        const auto& Lamp = Lamps[Index];
                        if (Lamp.Range <= 0.f ||
                            FVector2f(Lamp.Position.X - Centre.X, Lamp.Position.Z - Centre.Z).SizeSquared() >
                                FMath::Square(Lamp.Range + ReachExtra)) continue;
                        float Score = 0.f;
                        for (const FVector3f Offset : Offsets) Score = FMath::Max(Score, Lamp.Score(Centre + Offset));
                        if (Score > 0.f) Scores.Add({Score, Index});
                    }
                    Scores.Sort([](const FHitLamp& A, const FHitLamp& B)
                    {
                        return A.Score != B.Score ? A.Score > B.Score : A.Index < B.Index;
                    });
                    for (int32 Slot = 0; Slot < FMath::Min(MaxCellLamps, Scores.Num()); ++Slot)
                        Out[(Y * Window + X) * CellColumns + Slot / 4].Component(Slot % 4) =
                            static_cast<float>(Scores[Slot].Index);
                }
        }

        uint32 AddColor(uint32 Hash, const FLinearColor& Color)
        {
            return HashCombineFast(HashCombineFast(HashCombineFast(HashCombineFast(Hash,
                GetTypeHash(Color.R)), GetTypeHash(Color.G)), GetTypeHash(Color.B)), GetTypeHash(Color.A));
        }
    }

    bool Upload(TStrongObjectPtr<UTexture2D>& Texture, int32 Width, int32 Height, TConstArrayView<FLinearColor> Data)
    {
        check(Data.Num() == Width * Height);
        const int32 BytesPerPixel = sizeof(FLinearColor);
        const int32 Bytes = Data.Num() * BytesPerPixel;
        if (!Texture.IsValid() || Texture->GetSizeX() != Width || Texture->GetSizeY() != Height)
        {
            auto* Created = UTexture2D::CreateTransient(Width, Height, PF_A32B32G32R32F, NAME_None,
                TConstArrayView<uint8>(reinterpret_cast<const uint8*>(Data.GetData()), Bytes));
            if (!Created) return false;
            Created->SRGB = false;
            Created->Filter = TF_Nearest;
            Created->AddressX = TA_Clamp;
            Created->AddressY = TA_Clamp;
            Created->NeverStream = true;
            Created->UpdateResource();
            Texture.Reset(Created);
            return true;
        }
        if (!Texture->GetResource()) return false;
        auto* Copy = new uint8[Bytes];
        FMemory::Memcpy(Copy, Data.GetData(), Bytes);
        auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Width, Height);
        Texture->UpdateTextureRegions(0, 1, Region, Width * BytesPerPixel, BytesPerPixel, Copy,
            [](uint8* Buffer, const FUpdateTextureRegion2D* UploadedRegion)
            {
                delete[] Buffer;
                delete UploadedRegion;
            });
        return true;
    }

    namespace
    {
        TStaticArray<FLinearColor, 18> PackTitleGate(const frontrooms::migration::TitleLightGate& Gate, FVector3f Offset)
        {
            TStaticArray<FLinearColor, 18> Data(InPlace, FLinearColor::Transparent);
            Data[0] = FLinearColor(Gate.center + Offset.X, Gate.lines[0] + Offset.Z, Gate.count,
                Gate.outsideAtTerminal ? 1.f : 0.f);
            Data[1] = FLinearColor(Gate.tone ? Gate.toneFloor : -1.f, Gate.gate ? 1.f : 0.f, 0.f, 0.f);
            for (int32 I = 0; I <= Gate.count; ++I)
                Data[2 + I] = FLinearColor(Gate.lines[I] + Offset.Z, static_cast<float>(Gate.doors[I]), 0.f, 0.f);
            for (int32 I = 0; I < Gate.count; ++I)
            {
                const auto& Room = Gate.rooms[I];
                Data[8 + I] = FLinearColor(Room.sideGapCenter, Room.sideGapHalf, Room.sideGapBottom, Room.sideGapTop);
                Data[13 + I] = FLinearColor(Room.fill, Room.tint.x, Room.tint.y, Room.tint.z);
            }
            return Data;
        }
    }

    UVolumeTexture* CreateMarchNoiseTexture(TConstArrayView<uint8> Voxels)
    {
        using namespace frontrooms::migration::air;
        if (Voxels.Num() != NoiseSize * NoiseSize * NoiseSize) return nullptr;
        auto* Texture = UVolumeTexture::CreateTransient(NoiseSize, NoiseSize, NoiseSize, PF_G8);
        auto* Platform = Texture ? Texture->GetPlatformData() : nullptr;
        if (!Platform || Platform->Mips.Num() != 1) return nullptr;
        auto& Mip = Platform->Mips[0];
        if (Mip.BulkData.GetBulkDataSize() != Voxels.Num()) return nullptr;
        void* Data = Mip.BulkData.Lock(LOCK_READ_WRITE);
        if (!Data)
        {
            Mip.BulkData.Unlock();
            return nullptr;
        }
        FMemory::Memcpy(Data, Voxels.GetData(), Voxels.Num());
        Mip.BulkData.Unlock();
        Texture->SRGB = false;
        Texture->AddressMode = TA_Wrap;
        Texture->Filter = TF_Bilinear;
        Texture->NeverStream = true;
        Texture->UpdateResource();
        return Texture;
    }

    bool FView::Update(USceneComponent& Root, FVector Focus, const FrontRoomsWallRows::FState& Walls,
        const TMap<FIntPoint, FrontRoomsProceduralAir::FLens>& Lenses, bool bMarch, bool bMotesOnly, const FTitleFrame* Title)
    {
        return UpdateView(Root, Focus, &Walls, Lenses, bMarch, bMotesOnly, Title);
    }

    bool FView::UpdateTitle(USceneComponent& Root, FVector Focus, const FTitleFrame& Title, bool bMarch, bool bMotesOnly)
    {
        return UpdateView(Root, Focus, nullptr, {}, bMarch, bMotesOnly, &Title);
    }

    bool FView::UpdateView(USceneComponent& Root, FVector Focus, const FrontRoomsWallRows::FState* Walls,
        const TMap<FIntPoint, FrontRoomsProceduralAir::FLens>& Lenses, bool bMarch, bool bMotesOnly, const FTitleFrame* Title)
    {
        using namespace FrontRoomsAirAnalyticMaterial;
        if (!FApp::CanEverRender() || !Root.GetWorld() || !Root.GetOwner()) return false;
        const FTransform Transform = Root.GetComponentTransform();
        if (!Transform.GetScale3D().Equals(FVector::OneVector, .001) || Transform.GetUnitAxis(EAxis::Z).Z < .9999) return false;
        FIntPoint ToneAnchor = FIntPoint::ZeroValue;
        auto* Tone = Walls ? Walls->AirRoomTone(ToneAnchor) : nullptr;
        const bool bTitle = Title && (Title->Gate.gate || (Tone && Title->Gate.tone)) &&
            Title->Gate.count > 0 && Transform.GetUnitAxis(EAxis::X).X > .9999;
        auto* Rows = Walls ? Walls->AirWallRows() : nullptr;
        const int32 Motes = ConfiguredWorldMotes();
        if ((!bTitle && (!Rows || (!bMotesOnly && !Tone))) || (bMotesOnly && Motes == 0)) return false;

        const FVector3f View = ToMap(Focus, Transform);
        const FIntPoint CameraCell(FMath::FloorToInt32(View.X / Tile), FMath::FloorToInt32(View.Z / Tile));
        if (!bMotesOnly && !bTitle && !Walls->GetRoomTone(CameraCell).IsSet()) return false;
        UTexture2D* GateTexture = nullptr;
        if (bTitle)
        {
            const auto Pixels = PackTitleGate(Title->Gate, ToMap(FVector::ZeroVector, Transform));
            uint32 Key = 0;
            for (const auto& Pixel : Pixels) Key = AddColor(Key, Pixel);
            if (!GateKey || *GateKey != Key)
            {
                if (!Upload(TitleGate, Pixels.Num(), 1, MakeArrayView(Pixels.GetData(), Pixels.Num()))) return false;
                GateKey = Key;
            }
            GateTexture = TitleGate.Get();
        }
        if (!bMarch && !bMotesOnly && (!Radiance.IsValid() || !Composite.IsValid()))
        {
            auto* Post = Volume.Get();
            const bool bFirstBind = Post == nullptr;
            if (bFirstBind)
            {
                auto* Owner = Root.GetOwner();
                Post = NewObject<UPostProcessComponent>(Owner, NAME_None, RF_Transient);
                Post->SetupAttachment(&Root);
                Post->bUnbound = true;
                Post->bEnabled = false;
                Owner->AddInstanceComponent(Post);
                Post->RegisterComponent();
                Volume = Post;
            }
            // On a cold editor start, finish only the two Low raster material maps once.
            // Keep the volume disabled while a later update retries any unavailable pass.
#if WITH_EDITOR
            const auto Live = Bind(*Post, bFirstBind);
#else
            const auto Live = Bind(*Post);
#endif
            if (!Live.IsValid()) return false;
            Radiance = Live.Radiance;
            Composite = Live.Composite;
        }
        const FIntPoint Anchor = CameraCell - FIntPoint(Window / 2, Window / 2);
        const float Floor = static_cast<float>(Transform.GetLocation().Z * .01);
        TConstArrayView<FrontRoomsWallRows::FDesktopFixture> Desktop;
        if (Walls && bMarch)
            if (auto* Wider = Walls->ReadDesktopAir(Desktop)) Rows = Wider;
        const int32 Capacity = Desktop.IsEmpty() && !bTitle ? MaxLamps : ExpandedLamps;
        TArray<FrontRoomsWallRows::FLamp> Primary;
        if (Rows && Desktop.IsEmpty()) Walls->ReadAirLamps(Primary);

        TArray<const FTitleLamp*, TInlineAllocator<40>> TitleSpots;
        if (bTitle && Title->Gate.gate)
        {
            for (const auto& Lamp : Title->Lamps)
                if (const auto* Spot = Lamp.Spot.Get(); Spot && Spot->IsRegistered() &&
                    Spot->IsVisible() && Lamp.UnityIntensity > 0.f &&
                    FVector::DistSquared(Focus, Spot->GetComponentLocation()) <=
                        FMath::Square(double(Spot->AttenuationRadius) + frontrooms::migration::air::MaxPath * 100.))
                    TitleSpots.Add(&Lamp);
            if (TitleSpots.Num() > Capacity)
            {
                TitleSpots.StableSort([&](const FTitleLamp& A, const FTitleLamp& B)
                {
                    return FVector::DistSquared(Focus, A.Spot->GetComponentLocation()) <
                        FVector::DistSquared(Focus, B.Spot->GetComponentLocation());
                });
                TitleSpots.SetNum(Capacity, EAllowShrinking::No);
            }
        }

        const int32 MapCount = FMath::Min(Desktop.IsEmpty() ? Primary.Num() : Desktop.Num(), Capacity - TitleSpots.Num());
        TArray<FLamp, TInlineAllocator<ExpandedLamps>> Optics;
        Optics.SetNum(MapCount + TitleSpots.Num());
        TArray<FLinearColor, TInlineAllocator<ExpandedLamps * LampColumns>> LightData;
        LightData.Init(FLinearColor::Transparent, Capacity * LampColumns);
        uint32 NextCellKey = HashCombineFast(HashCombineFast(GetTypeHash(Anchor), GetTypeHash(Floor)), GetTypeHash(Capacity));
        uint32 NextLightKey = 0;
        NumLamps = 0;
        NumBeyondPrimary = 0;

        const auto WriteOptics = [&](int32 Index, FVector Position, FVector Facing, const FrontRoomsProceduralAir::FLens& Source,
            const FLinearColor& Tint, float Lumens, float RangeCm, float CosInner, float CosOuter, bool bStream = false)
        {
            const FVector2D LensCm = Source.HalfCm;
            auto& Lamp = Optics[Index];
            Lamp.Position = ToMap(Position, Transform);
            const FVector LocalFacing = Transform.InverseTransformVectorNoScale(Facing);
            Lamp.Heading = FVector3f(LocalFacing.Y, Facing.Z, LocalFacing.X);
            const FLinearColor Color = Tint * static_cast<float>(Lumens * UnityUnitPerLumen);
            Lamp.Color = FVector3f(Color.R, Color.G, Color.B);
            Lamp.Range = RangeCm * .01f;
            const FVector2D Lens = LensCm * .01;
            Lamp.Lens = FVector2f(FMath::Clamp(Lens.X, 0., 1.6), FMath::Clamp(Lens.Y, 0., 1.6));
            Lamp.AreaRadiusSquared = Source.AreaM2 > 0.f ? Source.AreaM2 / Pi : static_cast<float>(4. * Lamp.Lens.X * Lamp.Lens.Y / Pi);
            Lamp.CosInner = CosInner;
            Lamp.CosOuter = CosOuter;
            const int32 Slot = Index * LampColumns;
            LightData[Slot] = FLinearColor(Lamp.Position.X, Lamp.Position.Y, Lamp.Position.Z, Lamp.Range);
            LightData[Slot + 1] = FLinearColor(Lamp.Color.X, Lamp.Color.Y, Lamp.Color.Z, bStream ? -1.f : 0.f);
            LightData[Slot + 2] = FLinearColor(Lamp.Heading.X, Lamp.Heading.Y, Lamp.Heading.Z, Lamp.CosInner);
            LightData[Slot + 3] = FLinearColor(Lamp.Lens.X, Lamp.Lens.Y, Lamp.AreaRadiusSquared, Lamp.CosOuter);
            NextCellKey = HashCombineFast(NextCellKey, GetTypeHash(Index));
            NextCellKey = AddColor(AddColor(AddColor(NextCellKey, LightData[Slot]), LightData[Slot + 2]), LightData[Slot + 3]);
            NextLightKey = AddColor(NextLightKey, LightData[Slot + 1]);
            ++NumLamps;
            if (Index >= MaxLamps && LensCm.X > 0. && LensCm.Y > 0.) ++NumBeyondPrimary;
        };
        // The haze sees a square pair's own cone, however far its spot is opened.
        const auto Cones = [](const USpotLightComponent& Spot)
        {
            const bool bPair = FrontRoomsSquareLamps::DrawsPair(Spot);
            return FVector2f(FMath::Cos(FMath::DegreesToRadians(bPair ? FrontRoomsSquareLamps::InnerDegrees : Spot.InnerConeAngle)),
                FMath::Cos(FMath::DegreesToRadians(bPair ? FrontRoomsSquareLamps::OuterDegrees : Spot.OuterConeAngle)));
        };
        for (int32 Index = 0; Index < MapCount; ++Index)
        {
            if (!Desktop.IsEmpty())
            {
                const auto& Source = Desktop[Index];
                if (Source.RangeCm > 0.f && Source.Lumens > .001f)
                    WriteOptics(Index, Source.WorldPosition, Source.WorldHeading, {Source.LensHalfCm, Source.LensAreaM2},
                        Source.Color, Source.Lumens, Source.RangeCm, Source.CosInner, Source.CosOuter);
                continue;
            }
            const auto& Source = Primary[Index];
            const auto* Light = Cast<USpotLightComponent>(Source.Light);
            const float Power = Source.ReadDirectPower();
            if (!Light || Power <= .001f || Source.RangeCm <= 0.f) continue;
            const FVector2f Cone = Cones(*Light);
            WriteOptics(Index, Light->GetComponentLocation(), Light->GetForwardVector(), Lenses.FindRef(Source.Cell),
                Light->GetLightColor(), Power, Source.RangeCm, Cone.X, Cone.Y);
        }
        for (int32 Index = 0; Index < TitleSpots.Num(); ++Index)
        {
            const auto& Source = *TitleSpots[Index];
            const auto& Spot = *Source.Spot.Get();
            const FVector2f Cone = Cones(Spot);
            WriteOptics(MapCount + Index, Spot.GetComponentLocation(), Spot.GetForwardVector(), {Source.LensHalfCm, Source.LensAreaM2},
                Spot.GetLightColor(), static_cast<float>(Source.UnityIntensity / UnityUnitPerLumen), Spot.AttenuationRadius,
                Cone.X, Cone.Y, true);
        }
        NextLightKey = HashCombineFast(NextLightKey, NextCellKey);
        if (!LightKey || *LightKey != NextLightKey)
        {
            if (!Upload(Lamps, LampColumns, Capacity, LightData)) return false;
            LightKey = NextLightKey;
        }
        if (!CellKey || *CellKey != NextCellKey)
        {
            TArray<FLinearColor> Refreshed;
            BuildCells(Optics, Anchor, Floor, Refreshed);
            if (!Upload(Cells, Window * CellColumns, Window, Refreshed)) return false;
            CellKey = NextCellKey;
        }


        if (!Rows) Rows = GateTexture;
        const FPasses Live{Radiance.Get(), Composite.Get()};
        if (!bMarch && !bMotesOnly)
        {
            if (!Live.IsValid()) return false;
            SetGrid(Live, Transform, Tone ? *Tone : *GateTexture, ToneAnchor, Tone != nullptr);
            SetLights(Live, *Rows, *Lamps, *Cells, Anchor);
            SetTitleGate(Live, GateTexture, *Rows);
        }
        if (bMarch && !DensityNoise.IsValid())
        {
            const auto Voxels = frontrooms::migration::air::MakeMarchNoise();
            DensityNoise.Reset(CreateMarchNoiseTexture(MakeArrayView(Voxels.data(), Voxels.size())));
            if (!DensityNoise.IsValid()) return false;
        }

        if (bMarch || Motes > 0)
        {
            using namespace FrontRoomsAirRenderer;
            using namespace frontrooms::migration::air;
            if (!High) High = FSceneViewExtensions::NewExtension<FHighView>(Root.GetWorld());
            UPostProcessComponent* Presentation = nullptr;
            UMaterialInstanceDynamic* AmbientMaterial = !bMotesOnly && Walls ? Walls->AirMapAmbient(Presentation) : nullptr;
            auto* TitleMaterial = !bMotesOnly && bTitle ? Title->Ambient.Get() : nullptr;
            auto* TitlePresentation = TitleMaterial ? Title->Presentation.Get() : nullptr;
            if (bTitle || bMotesOnly || (AmbientMaterial && Presentation))
            {
                const FVector East = Transform.GetUnitAxis(EAxis::Y);
                const FVector North = Transform.GetUnitAxis(EAxis::X);
                FInputs Inputs;
                Inputs.Haze = bMarch ? EHaze::March : bMotesOnly ? EHaze::Off : EHaze::Analytic;
                Inputs.RoomTone = Tone ? Tone : GateTexture;
                Inputs.TitleGate = GateTexture;
                Inputs.LampTable = Lamps.Get();
                Inputs.WallRows = Rows;
                Inputs.CellTable = Cells.Get();
                Inputs.DensityNoise = DensityNoise.Get();
                Inputs.AmbientBeforeAir = AmbientMaterial;
                Inputs.TitleAmbientBeforeAir = TitlePresentation ? TitleMaterial : nullptr;
                auto* Creases = Root.GetWorld()->GetSubsystem<UFrontRoomsCreaseShade>();
                Inputs.ShadeBeforeAir = Creases ? Creases->GetSurface() : nullptr;
                Inputs.LowWriter = Live.Radiance;
                Inputs.LowComposite = Live.Composite;
                Inputs.OriginCm = Transform.GetLocation();
                Inputs.Axes = FVector4f(East.X, East.Y, North.X, North.Y);
                if (Tone) Inputs.ToneGrid = FVector4f(ToneAnchor.X, ToneAnchor.Y, Tone->GetSizeX(), Tone->GetSizeY());
                Inputs.LampGrid = FVector4f(Anchor.X, Anchor.Y, Cells->GetSizeY(), Rows->GetSizeX());
                Inputs.Sky = FVector3f(Ambient[0], Ambient[1], Ambient[2]);
                Inputs.WorldSeconds = Root.GetWorld()->GetTimeSeconds();
                Inputs.MoteCount = Motes;
                if (High->Publish(Inputs))
                {
                    if (Creases) Creases->LeaveToAir();
                    if (auto* Previous = MapAmbient.Get(); Previous && Previous != Presentation) Previous->bEnabled = true;
                    if (auto* Previous = TitleAmbient.Get(); Previous && Previous != TitlePresentation) Previous->bEnabled = true;
                    if (auto* AnalyticVolume = Volume.Get()) AnalyticVolume->bEnabled = false;
                    MapAmbient = Presentation;
                    TitleAmbient = TitlePresentation;
                    if (Presentation) Presentation->bEnabled = false;
                    if (TitlePresentation) TitlePresentation->bEnabled = false;
                    NumWorldMotes = Motes;
                    return true;
                }
            }
        }
        Deactivate();
        if (bMarch || bMotesOnly) return false;
        Volume->bEnabled = true;
        return true;
    }

    void FView::Deactivate()
    {
        if (High) High->Clear();
        if (auto* Post = Volume.Get()) Post->bEnabled = false;
        if (auto* AmbientVolume = MapAmbient.Get()) AmbientVolume->bEnabled = true;
        if (auto* AmbientVolume = TitleAmbient.Get()) AmbientVolume->bEnabled = true;
        MapAmbient.Reset();
        TitleAmbient.Reset();
        NumWorldMotes = 0;
    }

    void FView::Reset()
    {
        Deactivate();
        High.Reset();
        DensityNoise.Reset();
        if (auto* Post = Volume.Get())
        {
            if (auto* Owner = Post->GetOwner()) Owner->RemoveInstanceComponent(Post);
            Post->DestroyComponent();
        }
        Volume.Reset();
        Composite.Reset();
        Radiance.Reset();
        Cells.Reset();
        Lamps.Reset();
        TitleGate.Reset();
        GateKey.Reset();
        CellKey.Reset();
        LightKey.Reset();
        NumLamps = 0;
        NumBeyondPrimary = 0;
    }
}
