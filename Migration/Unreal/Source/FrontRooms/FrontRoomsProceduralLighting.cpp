#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsWallRows.h"
#include "../../../UnrealCore/FrontRoomsWarningLampHold.hpp"
#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsFixtureDust.h"
#include "FrontRoomsShellMeshAsset.h"
#include "FrontRoomsVariation.h"

#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "../../../UnrealCore/FrontRoomsStairExitPlanner.hpp"
#include "../../../UnrealCore/FrontRoomsStartGroup.hpp"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureLightProfile.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "MaterialCachedData.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"

namespace FrontRoomsProceduralLighting
{
    using namespace frontrooms::migration;

    namespace
    {
        constexpr double CentimetersPerMeter = 100.0;
        constexpr double CellSize = MapConstants::CellSizeMeters * CentimetersPerMeter;
        constexpr double LensNorthOffset = 30.0;
        constexpr double LightDrop = 6.0;
        constexpr double FadeLength = 300.0;

        constexpr float SpotInnerDegrees = FrontRoomsSquareLamps::InnerDegrees;
        constexpr float SpotOuterDegrees = FrontRoomsSquareLamps::OuterDegrees;
        constexpr float TrofferUnityIntensity = 5.f;
        const float BaseLumens = FrontRoomsPhotometry::SpotLumens(TrofferUnityIntensity, SpotOuterDegrees);

        const float TracedLumensShare = FrontRoomsPhotometry::RectLumens(TrofferUnityIntensity) / BaseLumens;
        const float TracedLensShare = TracedLumensShare * .5f * FrontRoomsSquareLamps::TracedGain;
        constexpr double PaintedReach = 1600.0;
        constexpr double TracedReach = 3200.0;
        constexpr int32 MaxActiveLights = FrontRoomsWallRows::PrimaryLampCapacity;
        constexpr int32 MaxForcedExitShadows = 6;
        constexpr double ForcedExitShadowRadius = 1000.0;
        constexpr int32 ForcedExitShadowRefreshFrames = 30;
        constexpr double PendantDrop = 60.0;
        constexpr double PendantMinBottom = 220.0;
        constexpr int32 MaxVolumetricLights = 6;
        constexpr int32 MaxDustShafts = 96;
        constexpr double DustRetentionSeconds = 2.0;

        constexpr TCHAR TrofferLensPath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/Troffer_L03_Lens.Troffer_L03_Lens");
        constexpr TCHAR TrofferHousingPath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/Troffer_L03_Housing_L0.Troffer_L03_Housing_L0");
        constexpr TCHAR PendantLensPath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Pendant/Models/ZL_PEND/ZL_PEND_Lens.ZL_PEND_Lens");
        constexpr TCHAR PendantHousingPath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Pendant/Models/ZL_PEND/ZL_PEND_Housing_L0.ZL_PEND_Housing_L0");
        constexpr TCHAR WrapPath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_WrapFixture_4ft/Kit_WrapFixture_4ft_Kit_WrapFixture_4ft_LOD0.Kit_WrapFixture_4ft_Kit_WrapFixture_4ft_LOD0");
        constexpr TCHAR TrofferLensMaterialPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_L03_Lens.M_Troffer_L03_Lens");
        constexpr TCHAR PendantLensMaterialPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_ZL_PEND_Lens.M_ZL_PEND_Lens");
        constexpr TCHAR WrapLensMaterialPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_ZL_WrapLens_R1.M_ZL_WrapLens_R1");
        constexpr TCHAR SquareLensMaterialPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_L11_Lens.M_Troffer_L11_Lens");

        bool& ReduceFlashingPreference()
        {
            static bool bReduceFlashing = []
            {
                bool bEnabled = false;
                GConfig->GetBool(TEXT("FrontRooms.Comfort"), TEXT("ReduceFlashing"), bEnabled, GGameUserSettingsIni);
                return bEnabled || FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsReduceFlashing"));
            }();
            return bReduceFlashing;
        }

        bool IsBackOfHouse(const ChunkSnapshot& Chunk, const MapGenerator& Generator, int32 X, int32 Y)
        {
            // Later rooms win, including a later generated room without a module.
            for (size_t End = Chunk.rooms.size(); End > 0; --End)
            {
                const size_t RoomIndex = End - 1;
                if (!Chunk.rooms[RoomIndex].Contains(X, Y)) continue;
                const RoomModuleData* Module = Generator.ModuleOf(Chunk, RoomIndex);
                return Module && Module->backOfHouse;
            }
            return false;
        }

        UStaticMesh* LoadMesh(const TCHAR* Path)
        {
            return LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        void RemoveComponent(AActor& Owner, UActorComponent* Component)
        {
            if (Component)
            {
                Owner.RemoveInstanceComponent(Component);
                Component->DestroyComponent();
            }
        }

        /** The source lets the painted ambient carry the rooms beyond 16 m. Traced rooms are lit by their own lamps instead. */
        double LampReach() { return FrontRoomsTracedLight::IsLive() ? TracedReach : PaintedReach; }

        /** The spot's cone, or a square lens's own fall, for a rect light, whose cosine falloff is divided out. */
        UTextureLightProfile* LampBeam(bool bSquare)
        {
            static TWeakObjectPtr<UTextureLightProfile> Profiles[2];
            auto& Shared = Profiles[bSquare ? 1 : 0];
            if (UTextureLightProfile* Ready = Shared.Get()) return Ready;

            constexpr int32 Samples = 256;
            TArray<FFloat16> Beam;
            const float Inner = FMath::Cos(FMath::DegreesToRadians(SpotInnerDegrees));
            const float Outer = FMath::Cos(FMath::DegreesToRadians(SpotOuterDegrees));
            for (int32 Index = 0; Index < Samples; ++Index)
            {
                const float Cosine = FMath::Cos((Index + .5f) / Samples * UE_PI);
                const float Cone = FMath::Square(FMath::Clamp((Cosine - Outer) / (Inner - Outer), 0.f, 1.f));
                const float Sent = bSquare ? FMath::Pow(FMath::Max(Cosine, 0.f), 1.5f) : Cone;
                Beam.Add(Sent > 0.f ? Sent / Cosine : 0.f);
            }

            auto* Data = new FTexturePlatformData;
            Data->SizeX = Samples;
            Data->SizeY = 1;
            Data->SetNumSlices(1);
            Data->PixelFormat = PF_R16F;
            auto* Mip = new FTexture2DMipMap(Samples, 1, 1);
            Data->Mips.Add(Mip);
            Mip->BulkData.Lock(LOCK_READ_WRITE);
            FMemory::Memcpy(Mip->BulkData.Realloc(Beam.NumBytes()), Beam.GetData(), Beam.NumBytes());
            Mip->BulkData.Unlock();

            auto* Profile = NewObject<UTextureLightProfile>(GetTransientPackage(), NAME_None, RF_Transient);
            Profile->SetPlatformData(Data);
            Profile->SRGB = false;
            Profile->NeverStream = true;
            Profile->TextureMultiplier = 1.f;
            Profile->UpdateResource();
            Shared = Profile;
            return Profile;
        }

        void MatchLightFunction(USpotLightComponent& Target, const USpotLightComponent& Source)
        {
            if (Target.LightFunctionMaterial != Source.LightFunctionMaterial)
                FrontRoomsTracedLight::SetLightFunction(Target, Source.LightFunctionMaterial.Get());
            Target.SetLightFunctionFadeDistance(Source.LightFunctionFadeDistance);
            Target.SetLightFunctionDisabledBrightness(Source.DisabledBrightness);
        }

        USpotLightComponent* CreateLight(AActor& Owner, USceneComponent& Root, const FFixture& Fixture,
            bool bShadow, float Intensity, const USpotLightComponent* Optics = nullptr)
        {
            USpotLightComponent* Light = NewObject<USpotLightComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Light);
            Light->SetupAttachment(&Root);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetRelativeLocation(Fixture.RelativeLightLocation);
            Light->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));
            Light->SetIntensityUnits(ELightUnits::Lumens);
            Light->SetOuterConeAngle(SpotOuterDegrees);
            Light->SetInnerConeAngle(SpotInnerDegrees);
            Light->SetAttenuationRadius(Fixture.Range);
            Light->SetLightColor(Fixture.Color);
            Light->SetIntensity(Intensity);
            Light->SetCastShadows(bShadow);
            Light->SetIndirectLightingIntensity(0.f); // The painted ambient stands in for the bounce.
            Light->SetVolumetricScatteringIntensity(0.f);
            if (Optics) MatchLightFunction(*Light, *Optics);
            Light->RegisterComponent();
            return Light;
        }

        URectLightComponent* CreateArea(AActor& Owner, USceneComponent& Root, const FFixture& Fixture, int32 LensInstance)
        {
            const auto* Lens = Fixture.Lens.Get();
            const UStaticMesh* Mesh = Lens ? Lens->GetStaticMesh() : nullptr;
            FTransform Instance;
            if (!Mesh || !Lens->GetInstanceTransform(LensInstance, Instance, true)) return nullptr;
            const FBox Box = Mesh->GetBounds().GetBox().TransformBy(Instance.GetRelativeTransform(Root.GetComponentTransform()));
            const FVector Extent = Box.GetExtent();
            auto* Light = NewObject<URectLightComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Light);
            Light->SetupAttachment(&Root);
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetRelativeLocation(FVector(Box.GetCenter().X, Box.GetCenter().Y, Box.Min.Z - 1.));
            Light->SetRelativeRotation(FRotator(-90.0, 0.0, 0.0));
            Light->SetIntensityUnits(ELightUnits::Lumens);
            Light->SetSourceWidth(2.f * Extent.Y);
            Light->SetSourceHeight(2.f * Extent.X);
            Light->SetBarnDoorAngle(88.f);
            Light->SetBarnDoorLength(0.f);
            Light->SetIESTexture(LampBeam(Fixture.IsPair()));
            Light->SetAttenuationRadius(Fixture.Range);
            Light->SetLightColor(Fixture.Color);
            Light->SetIntensity(0.f);
            Light->SetCastShadows(true);
            Light->SetVolumetricScatteringIntensity(0.f);
            Light->RegisterComponent();
            return Light;
        }

        bool ApplyFixtureLensMaterial(UInstancedStaticMeshComponent& Component, const UStaticMesh& Mesh, EModelKind Kind)
        {
            const TCHAR* Path = TrofferLensMaterialPath;
            FName LensSlot(TEXT("LampOpt_L03_Lens"));
            if (Kind == EModelKind::Pendant)
            {
                Path = PendantLensMaterialPath;
                LensSlot = FName(TEXT("ZL_PEND_Lens"));
            }
            else if (Kind == EModelKind::Wrap)
            {
                Path = WrapLensMaterialPath;
                LensSlot = FName(TEXT("Run_WrapLens"));
            }
            else if (Kind == EModelKind::Square)
            {
                Path = SquareLensMaterialPath;
                LensSlot = FName(TEXT("LampOpt_L11_Lens"));
            }

            const TArray<FStaticMaterial>& Slots = Mesh.GetStaticMaterials();
            int32 Index = Slots.IndexOfByPredicate([LensSlot](const FStaticMaterial& Slot)
            {
#if WITH_EDITORONLY_DATA
                if (Slot.ImportedMaterialSlotName == LensSlot) return true;
#endif
                return Slot.MaterialSlotName == LensSlot;
            });
            // Troffer and pendant have separate lens meshes. The wrap shares its housing.
            if (Index == INDEX_NONE && Kind != EModelKind::Wrap && Slots.Num() == 1) Index = 0;
            if (Index == INDEX_NONE) return false;

            UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (!Material) return false;
            Component.SetMaterial(Index, Material);
            return Material->GetCachedExpressionData().bHasPerInstanceCustomData;
        }

        FLinearColor LensDrive(EModelKind Kind, bool bOffice)
        {
            const FLinearColor ZoneLens = bOffice ? FLinearColor(1.9888183f, 2.121406f, 2.209798f) : FLinearColor(2.2f, 2.1f, 1.8f);
            // FrontRoomsTrofferKit.LensDrive and FrontRoomsLampKit.LensDrive.
            if (Kind == EModelKind::Troffer || Kind == EModelKind::Square) return ZoneLens * (1.8f / 2.2f);
            const float Peak = Kind == EModelKind::Pendant ? 1.4f : 1.8f;
            const float Reference = bOffice ? 2.209798f : 2.2f;
            return FLinearColor(ZoneLens.R / Reference * Peak, ZoneLens.G / Reference * Peak, ZoneLens.B / Reference * Peak);
        }

        void UpdateLens(FFixture& Fixture, bool bExact)
        {
            using namespace FrontRoomsLampSpecialMaterials;
            const auto Drive = [&](UInstancedStaticMeshComponent* Part, int32 Index, float& LastFactor, float Level, bool bGlow = false)
            {
                const float Factor = FMath::Max(.04f, Level);
                if (!Part || Index == INDEX_NONE || Factor == LastFactor || (!bExact && !Fixture.bLook && FMath::Abs(Factor - LastFactor) <= .05f)) return;
                FLinearColor Color = FrontRoomsLampLens::LinearPropertyBlockEmission(Fixture.LensPeak * Factor);
                if (bGlow) Color = RelativeGlowDrive(EPart::PendantGlow, Color);
                const float Channels[FrontRoomsLampLens::ColorChannels] = {Color.R, Color.G, Color.B};
                if (Part->SetCustomData(Index, MakeArrayView(Channels))) LastFactor = Factor;
            };
            Drive(Fixture.Lens.Get(), Fixture.LensInstance, Fixture.LastLensFactor, Fixture.LensLevel());
            Drive(Fixture.Lens.Get(), Fixture.NorthLensInstance, Fixture.LastNorthLensFactor, Fixture.NorthLensLevel());
            Drive(Fixture.Glow.Get(), Fixture.GlowInstance, Fixture.LastGlowFactor, Fixture.LensLevel(), true);
        }

        /** The haze's lamp: half the box around the lens or lenses, east and north. */
        FVector2D MeasureLens(const FFixture& Fixture, const FTransform& Map)
        {
            if (Fixture.IsPair()) return FrontRoomsSquareLamps::PairHalfCm;
            const auto* Lens = Fixture.Lens.Get();
            const UStaticMesh* Mesh = Lens ? Lens->GetStaticMesh() : nullptr;
            FTransform Instance;
            if (!Mesh || !Lens->GetInstanceTransform(Fixture.LensInstance, Instance, true)) return FVector2D::ZeroVector;
            const FVector Extent = Mesh->GetBounds().GetBox().TransformBy(Instance.GetRelativeTransform(Map)).GetExtent();
            return FVector2D(Extent.Y, Extent.X);
        }

        float LensArea(const FFixture& Fixture) { return Fixture.IsPair() ? FrontRoomsSquareLamps::LensAreaM2 : 0.f; }
    }

    bool GetReduceFlashing()
    {
        return ReduceFlashingPreference();
    }

    void SetReduceFlashing(bool bEnabled)
    {
        ReduceFlashingPreference() = bEnabled;
        GConfig->SetBool(TEXT("FrontRooms.Comfort"), TEXT("ReduceFlashing"), bEnabled, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }

    bool HangsSquarePair(const ZoneInfo& Zone, bool bBackOfHouse)
    {
        if (Zone.height == ZoneHeight::Tall || !FrontRoomsSquareLamps::Enabled()) return false;
        return Zone.height == ZoneHeight::Low ? !bBackOfHouse : Zone.theme != ZoneTheme::Office;
    }

    ModuleLamp BurningMode(ModuleLamp Rolled, MapGenerator& Generator, FIntPoint Cell, const ChunkSnapshot* Chunk)
    {
        if (Rolled != ModuleLamp::Dead) return Rolled;
        const GridCoord At{Cell.X, Cell.Y};
        const GridCoord First = Chunk ? MapGenerator::Cell(Chunk->coord, 0, 0) : At;
        const bool bBackOfHouse = Chunk && IsBackOfHouse(*Chunk, Generator, At.x - First.x, At.y - First.y);
        return HangsSquarePair(Generator.ZoneOf(At), bBackOfHouse) ? ModuleLamp::Dim : Rolled;
    }

    void BuildChunk(AActor& Owner, USceneComponent& Root, const ChunkSnapshot& Chunk, MapGenerator& Generator,
        FChunk& Output, const StairFloorReservation* Reservation, const StartGroupLayout* Layout, lamps::SteadyDealer* Dealer)
    {
        auto AirCells = MoveTemp(Output.AirCells);
        DestroyChunk(Owner, Output);
        Output.AirCells = MoveTemp(AirCells);
        Output.AcousticRoot = &Root;
        Output.AcousticSeed = Generator.Seed();
        Output.Fixtures.Reserve(MapConstants::CellsPerChunk);

        UStaticMesh* TrofferLens = LoadMesh(TrofferLensPath);
        UStaticMesh* TrofferHousing = LoadMesh(TrofferHousingPath);
        UStaticMesh* PendantLens = LoadMesh(PendantLensPath);
        UStaticMesh* PendantHousing = LoadMesh(PendantHousingPath);
        UStaticMesh* Wrap = LoadMesh(WrapPath);
        using namespace FrontRoomsLampSpecialMaterials;
        UStaticMesh* PendantGlow = FrontRoomsLampSpecialMaterials::LoadMesh(EPart::PendantGlow);
        UStaticMesh* TrofferSoil = FrontRoomsLampSpecialMaterials::LoadMesh(EPart::TrofferSoil);
        UMaterialInterface* GlowMaterial = LoadMaterial(EPart::PendantGlow);
        UMaterialInterface* SoilMaterial = LoadMaterial(EPart::TrofferSoil);
        const int32 GlowSlot = PendantGlow ? FindSlot(*PendantGlow, EPart::PendantGlow) : INDEX_NONE;
        const int32 SoilSlot = TrofferSoil ? FindSlot(*TrofferSoil, EPart::TrofferSoil) : INDEX_NONE;
        const auto Square = FrontRoomsSquareLamps::Enabled() ? FrontRoomsSquareLamps::LoadKit() : FrontRoomsSquareLamps::FKit();
        struct FMeshBatch
        {
            TArray<FTransform> Transforms;
            TArray<int32> LensFixtures;
            TArray<int32> GlowFixtures;
        };
        TMap<UStaticMesh*, FMeshBatch> MeshBatches;
        for (int32 Y = 0; Y < MapConstants::ChunkCells; ++Y)
        for (int32 X = 0; X < MapConstants::ChunkCells; ++X)
        {
            const int32 Index = LocalIndex(X, Y);
            if (Chunk.lamp[Index] == ModuleLamp::Off) continue;

            const GridCoord Cell = MapGenerator::Cell(Chunk.coord, X, Y);
            const ZoneInfo Zone = Generator.ZoneOf(Cell);
            const ZoneHeight Height = Chunk.height[Index];
            const double Ceiling = MapConstants::CeilingMeters(Height) * CentimetersPerMeter;
            const FVector CeilingCenter((Cell.y + .5) * CellSize, (Cell.x + .5) * CellSize, Ceiling);
            const bool bOffice = Zone.theme == ZoneTheme::Office;
            const bool bOfficeLook = bOffice && !(Layout && Layout->InStation(Cell));

            FFixture& Fixture = Output.Fixtures.AddDefaulted_GetRef();
            Fixture.Cell = FIntPoint(Cell.x, Cell.y);
            Fixture.State = Dealer ? Dealer->Deal(Generator.Seed(), Cell, Chunk.tier, Chunk.lamp[Index]) :
                lamps::Roll(Generator.Seed(), Cell, Chunk.tier, Chunk.lamp[Index]);
            Fixture.RelativeLightLocation = CeilingCenter - FVector(0.0, 0.0, LightDrop);
            const FLinearColor AuthoredTint = bOfficeLook ? FLinearColor(.90f, .96f, 1.f) : FLinearColor(1.f, .96f, .88f);
            // Unity light colors are authored in sRGB. Direct lighting, dust and transported air share the linear tint.
            Fixture.Color = FrontRoomsLampLens::LinearPropertyBlockEmission(AuthoredTint);
            Fixture.Lumens = BaseLumens * (bOfficeLook ? 1.2f : 1.f) * (Height == ZoneHeight::Tall ? 1.6f : 1.f);
            Fixture.Range = Height == ZoneHeight::Tall ? 1200.f : 1000.f;

            UStaticMesh* Lens = TrofferLens;
            UStaticMesh* Housing = TrofferHousing;
            FVector Mount = CeilingCenter + FVector(LensNorthOffset, 0.0, 0.0);
            TOptional<FVector> NorthMount;
            FQuat Rotation = FQuat::Identity;
            if (Zone.height == ZoneHeight::Low && Wrap && IsBackOfHouse(Chunk, Generator, X, Y))
            {
                Fixture.ModelKind = EModelKind::Wrap;
                Lens = Wrap;
                Housing = nullptr;
                Rotation = FRotator(0.0, 90.0, 0.0).Quaternion();
            }
            else if (bOffice && Zone.height == ZoneHeight::Standard && Ceiling - PendantDrop >= PendantMinBottom &&
                PendantLens && PendantHousing)
            {
                Fixture.ModelKind = EModelKind::Pendant;
                Lens = PendantLens;
                Housing = PendantHousing;
                const GridCoord North{Cell.x, Cell.y + 1};
                const auto NorthEdge = Reservation
                    ? Reservation->EffectiveEdge(Cell, North, Chunk.north[Index]) : Chunk.north[Index];
                const bool bAtExit = Reservation && Reservation->exit && Cell == Reservation->exit->front;
                const bool bAtStart = Reservation && (Reservation->IsStart(Cell) || Reservation->IsStart(North));
                const bool bNorthClear = !bAtStart && NorthEdge == EdgeKind::Open && Generator.HeightOf(North) == Height;
                if (!bNorthClear || bAtExit) Mount = CeilingCenter;
                if (bAtExit)
                {
                    // The long axis runs along the EXIT wall so the body leaves the blade sign clear.
                    Rotation = FRotator(0., 90., 0.).Quaternion();
                }
                if (GlowSlot != INDEX_NONE && GlowMaterial)
                {
                    auto& GlowBatch = MeshBatches.FindOrAdd(PendantGlow);
                    GlowBatch.Transforms.Emplace(Rotation, Mount);
                    GlowBatch.GlowFixtures.Add(Output.Fixtures.Num() - 1);
                }
                if (!bAtExit && FrontRoomsShellMeshAsset::IsDetailed())
                {
                    // Hung by hand on two cables: none is quite square or level, but for the one that makes room for the EXIT sign. Its
                    // canopies go up into the tiles, never down out of them, and its light stays where it was.
                    const auto Slip = [&](uint32 Question)
                    {
                        return FrontRoomsVariation::Slip(Generator.Seed(), Fixture.Cell, FrontRoomsVariation::EKind::Pendant, 0, Question);
                    };
                    constexpr double CableCm = 90.;
                    const double Tilt = .25 * Slip(0);
                    Rotation = Rotation * FRotator(Tilt, .9 * Slip(1), .7 * Slip(2)).Quaternion();
                    Mount.Z += CableCm * FMath::Sin(FMath::DegreesToRadians(FMath::Abs(Tilt)));
                }
            }
            else if (Square.IsComplete() && Zone.height != ZoneHeight::Tall)
            {
                Fixture.ModelKind = EModelKind::Square;
                if (Fixture.State.mode == ModuleLamp::Dead)
                {
                    // Two dark square lamps are the Relay's sign. The pair's own Dead burns Dim.
                    Fixture.State.mode = ModuleLamp::Dim;
                    Fixture.State.level = Fixture.State.steady ? lamps::SteadyLevel(Fixture.State.mode) :
                        lamps::BaseWave(Fixture.State.mode, Fixture.State.phase);
                }
                Lens = Square.Lens;
                Housing = Square.HousingNear;
                // The southern lens goes through the common path below.
                const FVector Hang(0.0, 0.0, Lens->GetBoundingBox().Max.Z + 0.1);
                const FVector North = CeilingCenter + FVector(FrontRoomsSquareLamps::HalfOffsetCm, 0.0, 0.0);
                const FVector South = CeilingCenter - FVector(FrontRoomsSquareLamps::HalfOffsetCm, 0.0, 0.0);
                MeshBatches.FindOrAdd(Square.Soil).Transforms.Append({FTransform(South), FTransform(North)});
                Mount = South - Hang;
                NorthMount = North - Hang;
            }
            else if (Lens)
            {
                if (SoilSlot != INDEX_NONE && SoilMaterial)
                    MeshBatches.FindOrAdd(TrofferSoil).Transforms.Emplace(Rotation, Mount);
                // Hang both L03 parts so the highest point of the lens is 1 mm under the ceiling.
                Mount.Z -= Lens->GetBoundingBox().Max.Z + 0.1;
            }

            if (!Lens || (!Housing && Fixture.ModelKind != EModelKind::Wrap))
            {
                ++Output.MissingModelFixtures;
            }
            else
            {
                ++Output.ModelledFixtures;
            }
            if (Lens)
            {
                Fixture.LensPeak = LensDrive(Fixture.ModelKind, bOfficeLook);
                FMeshBatch& Batch = MeshBatches.FindOrAdd(Lens);
                Batch.Transforms.Emplace(Rotation, Mount);
                Batch.LensFixtures.Add(Output.Fixtures.Num() - 1);
                if (NorthMount)
                {
                    Batch.Transforms.Emplace(Rotation, *NorthMount);
                    Batch.LensFixtures.Add(Output.Fixtures.Num() - 1);
                }
            }
            if (Housing)
            {
                FMeshBatch& Batch = MeshBatches.FindOrAdd(Housing);
                Batch.Transforms.Emplace(Rotation, Mount);
                if (NorthMount) Batch.Transforms.Emplace(Rotation, *NorthMount);
            }
        }

        for (auto& Batch : MeshBatches)
        {
            UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Root);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetStaticMesh(Batch.Key);
            Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->SetCastShadow(false);
            const bool bLensBatch = !Batch.Value.LensFixtures.IsEmpty();
            bool bDrivenMaterial = false;
            if (bLensBatch)
            {
                Component->SetNumCustomDataFloats(FrontRoomsLampLens::ColorChannels);
                const auto Kind = Output.Fixtures[Batch.Value.LensFixtures[0]].ModelKind;
                bDrivenMaterial = ApplyFixtureLensMaterial(*Component, *Batch.Key, Kind);
            }

            const bool bGlowBatch = !Batch.Value.GlowFixtures.IsEmpty();
            if (bGlowBatch)
            {
                Component->SetNumCustomDataFloats(FrontRoomsLampLens::ColorChannels);
                Component->SetMaterial(GlowSlot, GlowMaterial);
                Component->SetTranslucentSortPriority(-10);
            }
            else if (Batch.Key == TrofferSoil)
            {
                Component->SetMaterial(SoilSlot, SoilMaterial);
                Component->SetCullDistances(0, TrofferSoilCullCm);
            }
            else if (Batch.Key == Square.Soil)
            {
                Component->SetMaterial(FMath::Max(FindSlot(*Square.Soil, EPart::SquareSoil), 0), Square.SoilMaterial);
                Component->SetCullDistances(0, TrofferSoilCullCm);
            }
            const TArray<int32> Instances = Component->AddInstances(Batch.Value.Transforms, bLensBatch || bGlowBatch, false, false);
            for (int32 Index = 0; Index < Instances.Num(); ++Index)
            {
                const int32 FixtureIndex = bGlowBatch ? Batch.Value.GlowFixtures[Index] : Batch.Value.LensFixtures[Index];
                FFixture& Fixture = Output.Fixtures[FixtureIndex];
                if (bGlowBatch)
                {
                    Fixture.Glow = Component;
                    Fixture.GlowInstance = Instances[Index];
                }
                else
                {
                    Fixture.Lens = Component;
                    (Fixture.LensInstance == INDEX_NONE ? Fixture.LensInstance : Fixture.NorthLensInstance) = Instances[Index];
                    Fixture.bHasDrivenLensMaterial = bDrivenMaterial;
                }
                UpdateLens(Fixture, true);
            }
            Component->RegisterComponent();
            Output.Models.Add(Component);
            Output.MeshInstances += Component->GetInstanceCount();
        }
    }

    void RefreshNearLights(AActor& Owner, USceneComponent& Root, const FVector& FocusWorld,
        TArrayView<FChunk* const> Chunks, FrontRoomsProceduralAir::FState& Air)
    {
        using FrontRoomsProceduralAir::EQuality;
        TArray<FrontRoomsProceduralAir::FCell, TInlineAllocator<2048>> AirCells;
        if (FrontRoomsProceduralAir::GetQuality() != EQuality::Off)
            for (const FChunk* Chunk : Chunks) AirCells.Append(Chunk->AirCells);
        const EQuality AirQuality = Air.Refresh(Owner, Root, FocusWorld, MakeArrayView(AirCells));
        const bool bDust = AirQuality != EQuality::Off && FApp::CanEverRender();
        TSet<FIntPoint> DustCells;
        if (bDust)
        {
            DustCells.Reserve(AirCells.Num());
            for (const auto& Cell : AirCells) DustCells.Add(Cell.Cell);
        }
        const UWorld* World = Owner.GetWorld();
        const double RealTime = World ? World->GetRealTimeSeconds() : 0.0;
        int32 DustShafts = 0;
        struct FCandidate
        {
            FFixture* Fixture;
            double DistanceSquared;
        };
        const FVector Focus = Root.GetComponentTransform().InverseTransformPosition(FocusWorld);
        const double Reach = LampReach();
        TArray<FCandidate, TInlineAllocator<128>> Candidates;
        for (FChunk* Chunk : Chunks)
        for (FFixture& Fixture : Chunk->Fixtures)
        {
            Fixture.bSelected = false;
            Fixture.bDustSelected = false;
            DustShafts += Fixture.Dust.IsValid() ? 1 : 0;
            const double DistanceSquared = FVector::DistSquaredXY(Focus, Fixture.RelativeLightLocation);
            if (DistanceSquared < Reach * Reach)
            {
                Candidates.Add({&Fixture, DistanceSquared});
            }
        }
        Candidates.Sort([](const FCandidate& A, const FCandidate& B)
        {
            if (A.DistanceSquared != B.DistanceSquared) return A.DistanceSquared < B.DistanceSquared;
            if (A.Fixture->Cell.X != B.Fixture->Cell.X) return A.Fixture->Cell.X < B.Fixture->Cell.X;
            return A.Fixture->Cell.Y < B.Fixture->Cell.Y;
        });
        const int32 Selected = FMath::Min(MaxActiveLights, Candidates.Num());
        const bool bTraced = FrontRoomsTracedLight::IsLive();
        for (int32 I = 0; I < Selected; ++I) Candidates[I].Fixture->bSelected = true;

        for (FChunk* Chunk : Chunks)
        for (FFixture& Fixture : Chunk->Fixtures)
        {
            if (!Fixture.bSelected && Fixture.Light.IsValid())
            {
                RemoveComponent(Owner, Fixture.Light.Get());
                RemoveComponent(Owner, Fixture.SoftFill.Get());
                RemoveComponent(Owner, Fixture.Area.Get());
                RemoveComponent(Owner, Fixture.NorthArea.Get());
                Fixture.Area.Reset();
                Fixture.NorthArea.Reset();
                Fixture.Light.Reset();
                Fixture.SoftFill.Reset();
                Fixture.LogicalPower.Reset();
            }
        }

        for (int32 I = 0; I < Selected; ++I)
        {
            const FCandidate& Candidate = Candidates[I];
            FFixture& Fixture = *Candidate.Fixture;
            const double Distance = FMath::Sqrt(Candidate.DistanceSquared);
            const float Fade = static_cast<float>(FMath::Clamp((Reach - Distance) / FadeLength, 0.0, 1.0));
            Fixture.DistanceFade = Fade;
            const float Intensity = Fixture.Level() > .01f ? Fixture.Lumens * Fixture.Level() * Fade : 0.f;
            if (USpotLightComponent* Light = Fixture.Light.Get())
            {
                if (!Fixture.SoftFill.IsValid() && !Fixture.Area.IsValid()) Light->SetIntensity(Intensity * FrontRoomsSquareLamps::CandelaShare(*Light));
                *Fixture.LogicalPower = Intensity;
            }
            else
            {
                Fixture.Light = CreateLight(Owner, Root, Fixture, false, bTraced ? 0.f : Intensity);
                Fixture.LogicalPower = MakeShared<float>(Intensity);
            }
            if (FApp::CanEverRender())
                if (const FVector2D Half = MeasureLens(Fixture, Root.GetComponentTransform()); !Half.IsZero())
                    Air.RecordLens(Fixture.Cell, {Half, LensArea(Fixture)});
            const bool bPair = Fixture.IsPair();
            if (bDust && (bPair || Fixture.ModelKind == EModelKind::Troffer) && Fixture.Lens.IsValid() && DustCells.Contains(Fixture.Cell))
            {
                UStaticMeshComponent* Shaft = Fixture.Dust.Get();
                if (!Shaft && DustShafts < MaxDustShafts)
                {
                    const auto Source = Fixture.RelativeLightLocation / CentimetersPerMeter;
                    const auto Create = [&](double North, FVector2D LensHalf, int32 SeedOffset = 0)
                    {
                        const FVector Lens = Fixture.RelativeLightLocation + FVector(North, 0.0, LightDrop - 3.0);
                        return FrontRoomsFixtureDust::Create(Owner, Root, Lens, Fixture.Color, FVector2D(Source.Y, Source.X), LensHalf, SeedOffset);
                    };
                    using namespace FrontRoomsSquareLamps;
                    Shaft = bPair ? Create(-HalfOffsetCm, DustHalfMetres) : Create(LensNorthOffset, FrontRoomsFixtureDust::LongLensHalfMetres);
                    if (bPair) Fixture.NorthDust = Create(HalfOffsetCm, DustHalfMetres, FrontRoomsFixtureDust::SecondLensSeed);
                    Fixture.Dust = Shaft;
                    DustShafts += Shaft ? 1 : 0;
                }
                if (Shaft)
                {
                    Fixture.DustSeenAt = RealTime;
                    Fixture.bDustSelected = true;
                    FrontRoomsFixtureDust::Drive(*Shaft, Intensity / BaseLumens);
                    if (auto* North = Fixture.NorthDust.Get()) FrontRoomsFixtureDust::Drive(*North, Intensity / BaseLumens);
                }
            }
            UpdateLens(Fixture, true);
        }
    }

    void UpdateDirectLights(AActor& Owner, USceneComponent& Root, const FVector& FocusWorld,
        TArrayView<FChunk* const> Chunks, FrontRoomsProceduralAir::FState& Air, FDirectState& Direct,
        TOptional<FIntPoint> WalkableExit, float DeltaSeconds)
    {
        using FrontRoomsProceduralAir::EQuality;
        using namespace map_shadows;

        struct FCandidate
        {
            FFixture* Fixture;
            double DistanceSquared;
        };
        const auto ByDistance = [](const FCandidate& A, const FCandidate& B)
        {
            if (A.DistanceSquared != B.DistanceSquared) return A.DistanceSquared < B.DistanceSquared;
            if (A.Fixture->Cell.X != B.Fixture->Cell.X) return A.Fixture->Cell.X < B.Fixture->Cell.X;
            return A.Fixture->Cell.Y < B.Fixture->Cell.Y;
        };
        if (Direct.StairCell != WalkableExit || (WalkableExit && (!Direct.bStarted ||
            (DeltaSeconds > 0.f && ++Direct.ForcedRefreshFrames >= ForcedExitShadowRefreshFrames))))
        {
            Direct.StairCell = WalkableExit;
            Direct.ForcedRefreshFrames = 0;
            TArray<FCandidate, TInlineAllocator<32>> ExitCandidates;
            for (FChunk* Chunk : Chunks)
            for (FFixture& Fixture : Chunk->Fixtures)
            {
                Fixture.bForcedShadow = false;
                if (!WalkableExit) continue;
                const double X = Fixture.Cell.X + .5 - WalkableExit->X;
                const double Y = Fixture.Cell.Y + .5 - WalkableExit->Y;
                const double DX = FMath::Max3(-X, 0.0, X - 1.) * CellSize;
                const double DY = FMath::Max3(-Y, 0.0, Y - 2.) * CellSize;
                const double DistanceSquared = DX * DX + DY * DY;
                if (DistanceSquared < FMath::Square(Fixture.Range) && DistanceSquared <= FMath::Square(ForcedExitShadowRadius))
                    ExitCandidates.Add({&Fixture, DistanceSquared});
            }
            ExitCandidates.Sort(ByDistance);
            const int32 Count = FMath::Min(MaxForcedExitShadows, ExitCandidates.Num());
            for (int32 I = 0; I < Count; ++I) ExitCandidates[I].Fixture->bForcedShadow = true;
        }

        TArray<Sample, TInlineAllocator<512>> Samples;
        TArray<FCandidate, TInlineAllocator<MaxActiveLights>> Active;
        const FVector Focus = Root.GetComponentTransform().InverseTransformPosition(FocusWorld);
        const double Reach = LampReach();
        for (FChunk* Chunk : Chunks)
        for (FFixture& Fixture : Chunk->Fixtures)
        {
            if (Fixture.ShadowId == 0) Fixture.ShadowId = Direct.NextFixtureId++;
            const double DistanceSquared = FVector::DistSquaredXY(Focus, Fixture.RelativeLightLocation);
            const double Distance = FMath::Sqrt(DistanceSquared);
            Fixture.DistanceFade = static_cast<float>(FMath::Clamp((Reach - Distance) / FadeLength, 0., 1.));
            const bool bLit = Fixture.DistanceFade > 0.f && Fixture.Level() > .01f;
            Samples.Add({Fixture.ShadowId, {Fixture.Cell.X, Fixture.Cell.Y},
                static_cast<float>(Distance / CentimetersPerMeter), bLit, true, Fixture.bForcedShadow});
            if (Fixture.Light.IsValid()) Active.Add({&Fixture, DistanceSquared});
        }
        Direct.Shadows.Tick(DeltaSeconds, {Samples.GetData(), static_cast<size_t>(Samples.Num())});
        Direct.bStarted |= !Samples.IsEmpty();

        const bool bVolume = Air.GetReport().Effective == EQuality::High;
        if (bVolume) Active.Sort(ByDistance);
        int32 VolumeLights = 0;
        const bool bTraced = FrontRoomsTracedLight::IsLive();
        for (const FCandidate& Candidate : Active)
        {
            FFixture& Fixture = *Candidate.Fixture;
            USpotLightComponent& Light = *Fixture.Light.Get();
            const float Level = Fixture.Level();
            const float Power = Level > .01f ? Fixture.Lumens * Fixture.DistanceFade * Level : 0.f;
            *Fixture.LogicalPower = Power;

            // A traced lamp has its own shadows at any distance. Its spot stays dark as the handle for the air and the lamp state.
            if (bTraced && !Fixture.Area.IsValid())
            {
                Fixture.Area = CreateArea(Owner, Root, Fixture, Fixture.LensInstance);
                if (Fixture.IsPair()) Fixture.NorthArea = CreateArea(Owner, Root, Fixture, Fixture.NorthLensInstance);
            }
            if (!bTraced)
            {
                RemoveComponent(Owner, Fixture.Area.Get());
                RemoveComponent(Owner, Fixture.NorthArea.Get());
            }
            else if (Fixture.Area.IsValid())
            {
                RemoveComponent(Owner, Fixture.SoftFill.Get());
                const bool bScatter = bVolume && Power > 0.f && VolumeLights < MaxVolumetricLights && Air.Contains(Fixture.Cell);
                Light.SetIntensity(0.f);
                FrontRoomsSquareLamps::SetCone(Light, false);
                for (auto* Area : {Fixture.Area.Get(), Fixture.NorthArea.Get()})
                {
                    if (!Area) continue;
                    Area->SetIntensity(Power * (Fixture.IsPair() ? TracedLensShare : TracedLumensShare));
                    if (Fixture.IsPair()) Area->SetIndirectLightingIntensity(FrontRoomsSquareLamps::TracedBounce());
                    Area->SetCastVolumetricShadow(bScatter);
                    Area->SetVolumetricScatteringIntensity(bScatter ? 1.f : 0.f);
                }
                VolumeLights += bScatter ? 1 : 0;
                continue;
            }

            // A pair's spot is brighter than the lamp and even to its edge, so it may only burn so behind the light function that shapes it.
            const bool bDrawsPair = FrontRoomsSquareLamps::DrawsPair(Light);
            const float Share = FrontRoomsSquareLamps::CandelaShare(Light);
            FrontRoomsSquareLamps::SetCone(Light, bDrawsPair);

            const auto* Selection = Direct.Shadows.Find(Fixture.ShadowId);
            const bool bCasts = Power > 0.f && Selection && Selection->castsShadow;
            const float Strength = bCasts ? Selection->strength : 0.f;
            const auto Split = SplitIntensity(Power, Strength);
            const bool bPartial = bCasts && Split.bare > 0.f && Split.shadowed > 0.f;
            auto* SoftFill = Fixture.SoftFill.Get();
            if (bPartial)
            {
                if (!SoftFill)
                {
                    SoftFill = CreateLight(Owner, Root, Fixture, false, Split.bare * Share, &Light);
                    Fixture.SoftFill = SoftFill;
                }
                else
                {
                    MatchLightFunction(*SoftFill, Light);
                    SoftFill->SetIntensity(Split.bare * Share);
                }
                FrontRoomsSquareLamps::SetCone(*SoftFill, bDrawsPair);
            }
            else if (SoftFill)
            {
                RemoveComponent(Owner, SoftFill);
                Fixture.SoftFill.Reset();
            }
            if (Light.CastShadows != bCasts) Light.SetCastShadows(bCasts);
            Light.SetIntensity((bPartial ? Split.shadowed : Power) * Share);

            // The original stock fog slot keeps full fixture power through the shadow fade.
            // The companion is surface-only and shares the original fixture's wall row.
            const bool bScatter = bVolume && bCasts && VolumeLights < MaxVolumetricLights && Air.Contains(Fixture.Cell);
            Light.SetCastVolumetricShadow(bScatter);
            Light.SetVolumetricScatteringIntensity(bScatter ? (bPartial ? Power / Split.shadowed : 1.f) *
                (bDrawsPair ? FrontRoomsSquareLamps::FogShare() : 1.f) : 0.f);
            VolumeLights += bScatter ? 1 : 0;
        }
        Air.SetShadowedFixtures(VolumeLights);
    }

    void TickLights(AActor& Owner, USceneComponent& Root, const FVector& FocusWorld,
        TArrayView<FChunk* const> Chunks, FrontRoomsProceduralAir::FState& Air, FDirectState& Direct,
        TOptional<FIntPoint> WalkableExit, float DeltaSeconds)
    {
        if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds <= 0.f) return;
        const bool bReduceFlashing = GetReduceFlashing();
        for (FChunk* Chunk : Chunks)
        for (FFixture& Fixture : Chunk->Fixtures)
            lamps::AdvanceWithWarningHold(Fixture.State, DeltaSeconds, bReduceFlashing, Fixture.WarningHold.Get());
        UpdateDirectLights(Owner, Root, FocusWorld, Chunks, Air, Direct, WalkableExit, DeltaSeconds);

        USceneComponent* AcousticRoot = !Chunks.IsEmpty() ? Chunks[0]->AcousticRoot.Get() : nullptr;
        UWorld* World = AcousticRoot ? AcousticRoot->GetWorld() : nullptr;
        const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
        const APlayerCameraManager* Camera = Player && Player->IsLocalController() ? Player->PlayerCameraManager.Get() : nullptr;
        const FVector Listener = Camera ? Camera->GetCameraLocation() : FVector::ZeroVector;
        const FTransform AcousticBasis = AcousticRoot ? AcousticRoot->GetComponentTransform() : FTransform::Identity;
        TArray<FFrontRoomsFixtureAudioSample, TInlineAllocator<48>> Fixtures;
        constexpr double AcousticRange = 1200.0;

        for (FChunk* Chunk : Chunks)
        for (FFixture& Fixture : Chunk->Fixtures)
        {
            const float Level = Fixture.Level();
            if (Camera)
            {
                const FVector Location = AcousticBasis.TransformPosition(Fixture.RelativeLightLocation);
                if (FVector::DistSquared(Listener, Location) <= FMath::Square(AcousticRange))
                    Fixtures.Add({ FIntVector(Fixture.Cell.X, Fixture.Cell.Y, Chunk->AcousticSeed), Location, Level });
            }
            if (UStaticMeshComponent* Shaft = Fixture.Dust.Get())
            {
                const double Elapsed = World ? World->GetRealTimeSeconds() - Fixture.DustSeenAt : 0.0;
                if (!Fixture.bDustSelected && Elapsed >= DustRetentionSeconds)
                {
                    RemoveComponent(Owner, Shaft);
                    RemoveComponent(Owner, Fixture.NorthDust.Get());
                    Fixture.Dust.Reset();
                    Fixture.NorthDust.Reset();
                }
                else
                {
                    const float Strength = Fixture.bDustSelected ? Fixture.Lumens / BaseLumens * Fixture.DistanceFade * Level : 0.f;
                    FrontRoomsFixtureDust::Drive(*Shaft, Strength);
                    if (auto* North = Fixture.NorthDust.Get()) FrontRoomsFixtureDust::Drive(*North, Strength);
                }
            }
            UpdateLens(Fixture, Fixture.Light.IsValid());
        }
        if (Camera && AcousticRoot && AcousticRoot->GetOwner())
            UFrontRoomsEnvironmentAudioSubsystem::Submit(*AcousticRoot->GetOwner(), MakeArrayView(Fixtures));
        // No room stands while the next floor is on its way. The lamps of the last one are heard until it is there.
        if (Chunks.IsEmpty()) UFrontRoomsEnvironmentAudioSubsystem::Keep(Owner);
    }

    void AppendDesktopAirFixtures(const FChunk& Chunk, const USceneComponent& Root, FVector FocusWorld,
        TArray<FrontRoomsWallRows::FDesktopFixture>& Out)
    {
        const FTransform Map = Root.GetComponentTransform();
        const FVector Focus = Map.InverseTransformPosition(FocusWorld);
        const FVector Heading = Map.TransformVectorNoScale(FVector::DownVector);
        const double Reach = LampReach();
        const float CosInner = FMath::Cos(FMath::DegreesToRadians(SpotInnerDegrees));
        const float CosOuter = FMath::Cos(FMath::DegreesToRadians(SpotOuterDegrees));
        for (const auto& Fixture : Chunk.Fixtures)
        {
            if (Fixture.Level() <= .01f || Fixture.Range <= 0.f || Fixture.Lumens <= 0.f) continue;
            const double Horizontal = FVector::DistSquaredXY(Focus, Fixture.RelativeLightLocation);
            if (Horizontal >= Reach * Reach) continue;
            const FVector2D Half = MeasureLens(Fixture, Map);
            if (Half.X <= 0. || Half.Y <= 0.) continue;
            const FVector At = Map.TransformPosition(Fixture.RelativeLightLocation);
            const float Fade = static_cast<float>(FMath::Clamp((Reach - FMath::Sqrt(Horizontal)) / FadeLength, 0., 1.));
            Out.Add({Fixture.Cell, At, Heading, Half, Fixture.Color,
                FVector::DistSquared(FocusWorld, At), Fixture.Lumens * Fixture.Level() * Fade, Fixture.Range, CosInner, CosOuter,
                LensArea(Fixture)});
        }
    }

    int32 FChunk::CountActiveLights() const
    {
        int32 Count = 0;
        for (const FFixture& Fixture : Fixtures) Count += Fixture.Light.IsValid() && Fixture.Level() > .01f && Fixture.DistanceFade > 0.f ? 1 : 0;
        return Count;
    }


    FEmissionCheck FChunk::CheckEmissionSynchronization() const
    {
        FEmissionCheck Result;
        for (const FFixture& Fixture : Fixtures)
        {
            const USpotLightComponent* Light = Fixture.Light.Get();
            if (Light)
            {
                ++Result.CheckedLights;
                const auto* SoftFill = Fixture.SoftFill.Get();
                float Power = (Light->Intensity + (SoftFill ? SoftFill->Intensity : 0.f)) / FrontRoomsSquareLamps::CandelaShare(*Light);
                const auto* North = Fixture.NorthArea.Get();
                if (const auto* Area = Fixture.Area.Get())
                    Power += North ? .5f * (Area->Intensity + North->Intensity) / TracedLensShare : Area->Intensity / TracedLumensShare;
                Result.DirectIntensitySum += Power;
                const float Expected = Fixture.Level() > .01f ? Fixture.Lumens * Fixture.DistanceFade * Fixture.Level() : 0.f;
                if (!FMath::IsNearlyEqual(Power, Expected, .001f)) ++Result.Mismatches;
            }

            const UInstancedStaticMeshComponent* Lens = Fixture.Lens.Get();
            if (!Lens) continue;
            ++Result.InstancedLenses;
            Result.LensFactorSum += Fixture.LastLensFactor;
            if (Fixture.bHasDrivenLensMaterial) ++Result.MaterialDrivenLenses;
            const TArray<float>& Data = Lens->PerInstanceSMCustomData;
            const auto Shows = [&](int32 Instance, float Last, float Level)
            {
                if (!FMath::IsNearlyEqual(Last, FMath::Max(.04f, Level), Light ? .00001f : .05001f)) return false;
                const FLinearColor Emission = FrontRoomsLampLens::LinearPropertyBlockEmission(Fixture.LensPeak * Last);
                const int32 First = Instance * FrontRoomsLampLens::ColorChannels;
                return Data.IsValidIndex(First) && Data.IsValidIndex(First + 2) &&
                    FMath::IsNearlyEqual(Data[First], Emission.R) &&
                    FMath::IsNearlyEqual(Data[First + 1], Emission.G) &&
                    FMath::IsNearlyEqual(Data[First + 2], Emission.B);
            };
            if (!Shows(Fixture.LensInstance, Fixture.LastLensFactor, Fixture.LensLevel()) ||
                (Fixture.IsPair() && !Shows(Fixture.NorthLensInstance, Fixture.LastNorthLensFactor, Fixture.NorthLensLevel()))) ++Result.Mismatches;
        }
        return Result;
    }

    void DestroyChunk(AActor& Owner, FChunk& Chunk)
    {
        for (const FFixture& Fixture : Chunk.Fixtures)
        {
            RemoveComponent(Owner, Fixture.SoftFill.Get());
            RemoveComponent(Owner, Fixture.Area.Get());
            RemoveComponent(Owner, Fixture.NorthArea.Get());
            RemoveComponent(Owner, Fixture.Light.Get());
            RemoveComponent(Owner, Fixture.Dust.Get());
            RemoveComponent(Owner, Fixture.NorthDust.Get());
        }
        for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Model : Chunk.Models) RemoveComponent(Owner, Model.Get());
        Chunk = {};
    }
}
