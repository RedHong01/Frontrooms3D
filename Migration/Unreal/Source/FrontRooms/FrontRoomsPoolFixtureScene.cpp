#include "FrontRoomsPoolFixtureScene.h"
#include "FrontRoomsRuntimeMesh.h"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "FrontRoomsProceduralLighting.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "MaterialCachedData.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsPoolFixtureScene
{
    namespace
    {
        using FrontRoomsPoolRoute::FCell;
        using FrontRoomsPoolRoute::FPlan;
        using FrontRoomsPoolRoute::FRoom;
        using FrontRoomsPoolRoute::ToWorld;
        using frontrooms::migration::MapHash;
        using frontrooms::migration::ModuleLamp;
        using frontrooms::migration::ZoneTheme;
        namespace Lamps = frontrooms::migration::lamps;
        namespace Pool = frontrooms::migration::pool;
        namespace Special = FrontRoomsLampSpecialMaterials;

        constexpr float Metre = 100.f;
        constexpr float LightRadius = 16.f * Metre;
        constexpr float ShadowRadius = 9.f * Metre;
        constexpr float LightFade = 3.f * Metre;
        constexpr float ShadowHold = 1.5f * Metre;
        constexpr float ShadowKeep = .75f;
        constexpr float ShadowFade = .5f;
        constexpr int32 ShadowCap = 16;
        constexpr int32 ShadowSlack = 4;

        const FLinearColor Cool(.86f, .96f, 1.f);
        const FLinearColor Club(.93f, .97f, 1.f);
        const FLinearColor Warm(1.f, .86f, .7f);
        const FLinearColor FireGlow(1.5f, 1.25f, .95f);
        const FLinearColor GlobeGlow(1.6f, 1.38f, 1.1f);
        constexpr TCHAR TrofferFolder[] = TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/");
        constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/");
        constexpr TCHAR TrofferLensMaterialPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_L03_Lens.M_Troffer_L03_Lens");
        constexpr TCHAR PanelLensMaterialPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_Lens.M_Troffer_Lens");
        constexpr TCHAR FireMaterialName[] = TEXT("M_RoutePoolFireLamp");
        constexpr TCHAR GlobeMaterialName[] = TEXT("M_RoutePoolLockerGlobe");

        struct FThemeDrive
        {
            FLinearColor Tint;
            float Power;
        };

        FThemeDrive TrofferTheme(ZoneTheme Theme)
        {
            switch (Theme)
            {
            case ZoneTheme::PoolClub: return {Club, 5.f};
            case ZoneTheme::PoolLevel: return {Cool, 6.f};
            case ZoneTheme::PoolDark: return {Warm, 2.4f};
            case ZoneTheme::Office: return {FLinearColor(.90f, .96f, 1.f), 6.f};
            default: return {FLinearColor(1.f, .96f, .88f), 5.f};
            }
        }

        FLinearColor TrofferEmission(ZoneTheme Theme)
        {
            switch (Theme)
            {
            case ZoneTheme::PoolClub: return Club * 1.8f;
            case ZoneTheme::PoolLevel: return Cool * 1.8f;
            case ZoneTheme::PoolDark: return Warm * 1.8f;
            default: return FLinearColor(1.8f, 1.7181818f, 1.4727273f);
            }
        }

        FLinearColor LensEmission(const FPlacement& Placement, float Level)
        {
            const auto Drive = Placement.Emission * FMath::Max(.04f, Level);
            if (Placement.Kind == EKind::Troffer) return Drive;
            return FrontRoomsLampLens::LinearPropertyBlockEmission(Drive);
        }

        FVector CellCenter(FIntPoint Cell, double Height)
        {
            return ToWorld(FVector((Cell.X + .5) * Pool::CellMeters, Height, (Cell.Y + .5) * Pool::CellMeters));
        }

        FPlacement Spot(const FCell& Cell, const FRoom& Room, EKind Kind, const FVector& Lens, const FVector& Size,
            const FVector& Light, FLinearColor Tint, FLinearColor Glow, float Power, float Range, float Outer, float Inner, int32 Salt)
        {
            return {Kind, Cell.Coord, Room.Index, Salt, Cell.Lamp, Lens, Size, Light, Tint, Glow, Power, Range, Outer, Inner, Salt == 0};
        }

        void PlanCell(TArray<FPlacement>& Out, int32 Seed, const FCell& Cell, const FRoom& Room)
        {
            if (Cell.Terrain.connector == Pool::Connector::Void || Cell.Lamp == ModuleLamp::Off) return;
            const FVector Ceiling = CellCenter(Cell.Coord, Room.CeilingY);
            switch (Room.LampKit)
            {
            case Pool::LampKit::Troffer:
            {
                const auto Theme = TrofferTheme(Room.Theme);
                const bool bTall = Room.CeilingY - Room.BaseY > 4.f;
                Out.Add(Spot(Cell, Room, EKind::Troffer, Ceiling + FVector(30., 0., 0.), FVector::ZeroVector,
                    Ceiling - FVector(0., 0., 6.), Theme.Tint, TrofferEmission(Room.Theme),
                    Theme.Power * (bTall ? 1.6f : 1.f), bTall ? 12.f : 10.f, 162.f, 96.f, 0));
                break;
            }
            case Pool::LampKit::Flush:
            {
                const auto Hash = MapHash::Hash(Seed, Cell.Coord.X, Cell.Coord.Y, 241);
                // Unity Mathf.Round ties to even. The hash's grid offset is always at most half a tile.
                const auto GridOffset = [](uint32 Value)
                {
                    constexpr float TileMetres = .6f;
                    const float Offset = (static_cast<float>(Value) / 255.f - .5f) * TileMetres;
                    return FMath::RoundHalfToEven(Offset / TileMetres) * TileMetres * Metre;
                };
                const auto Lens = Ceiling + FVector(GridOffset((Hash >> 8) & 255u), GridOffset(Hash & 255u), -1.65);
                Out.Add(Spot(Cell, Room, EKind::Flush, Lens, FVector(60., 60., 2.5),
                    Lens - FVector(0., 0., 6.), Cool, TrofferTheme(Room.Theme).Tint * 2.2f, 6.1f, 7.5f, 140.f, 80.f, 0));
                break;
            }
            case Pool::LampKit::Strip:
            {
                const bool bAlongZ = Room.Depth >= Room.Width;
                const FVector Across = bAlongZ ? FVector::RightVector : FVector::ForwardVector;
                const FVector Size = bAlongZ ? FVector(122., 16., 3.) : FVector(16., 122., 3.);
                for (int32 Salt = 0; Salt < 2; ++Salt)
                {
                    const auto Lens = Ceiling + Across * (Salt == 0 ? -75. : 75.) - FVector(0., 0., 2.);
                    Out.Add(Spot(Cell, Room, EKind::Strip, Lens, Size, Lens - FVector(0., 0., 6.),
                        Club, TrofferTheme(Room.Theme).Tint * 2.2f, 2.f, 5.f, 150.f, 100.f, Salt));
                }
                break;
            }
            default:
                break;
            }
        }

        void PlanRoom(TArray<FPlacement>& Out, const FRoom& Room)
        {
            const double Width = Room.Width * Pool::CellMeters;
            const double Depth = Room.Depth * Pool::CellMeters;
            const FVector Corner = ToWorld(FVector(Room.Origin.X * Pool::CellMeters, 0., Room.Origin.Y * Pool::CellMeters));
            const auto Point = [&](EKind Kind, FVector InRoom, FVector SourceSize, FVector LightOffset, FLinearColor Glow,
                float Power, float Range, int32 Salt, ModuleLamp Lamp)
            {
                const FIntPoint Cell = Room.Origin + FIntPoint(FMath::Clamp(static_cast<int32>(InRoom.X / Pool::CellMeters), 0, Room.Width - 1),
                    FMath::Clamp(static_cast<int32>(InRoom.Z / Pool::CellMeters), 0, Room.Depth - 1));
                const FVector Lens = Corner + ToWorld(InRoom);
                Out.Add({Kind, Cell, Room.Index, Salt, Lamp, Lens, ToWorld(SourceSize), Lens + ToWorld(LightOffset),
                    Warm, Glow, Power, Range, 0.f, 0.f, false});
            };
            if (Room.Width <= 0 || Room.Depth <= 0) return;
            if (Room.LampKit == Pool::LampKit::StairLights)
            {
                const FVector Size(.12, .22, .30);
                Point(EKind::Fire, FVector(FMath::Min(2.8, Width - .15), Room.BaseY + 2.4, .8), Size,
                    FVector(-.1, 0., 0.), FireGlow, 1.3f, 5.f, 1, ModuleLamp::Steady);
                Point(EKind::Fire, FVector(.2, Room.BaseY - .3, FMath::Min(6.24, Depth - .2)), Size,
                    FVector(.1, 0., 0.), FireGlow, .7f, 4.f, 2, ModuleLamp::Steady);
            }
            if (Room.Id == TEXT("PC_Lockers"))
                for (int32 Index = 0; Index < 2; ++Index)
                    Point(EKind::LockerGlobe,
                        FVector(Width - 1.5 + (Index == 0 ? -.6 : .6), Room.CeilingY - .35, Depth - 1.5),
                        FVector(.3), FVector::ZeroVector, GlobeGlow, 1.f, 3.6f, 5 + Index, ModuleLamp::Auto);
        }

        template <typename T>
        T* LoadPart(const TCHAR* Folder, const TCHAR* Name)
        {
            const FString Path = FString::Printf(TEXT("%s%s.%s"), Folder, Name, Name);
            return LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        template <typename T>
        T* MakePart(USceneComponent& Root, const FVector& Location)
        {
            auto& Owner = *Root.GetOwner();
            auto* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetupAttachment(&Root);
            Part->SetRelativeLocation(Location);
            return Part;
        }

        void Destroy(USceneComponent* Part)
        {
            if (!Part) return;
            if (auto* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }

        template <typename T>
        T* MakeVisual(USceneComponent& Root, UStaticMesh& Mesh, const FVector& Location)
        {
            auto* Part = MakePart<T>(Root, Location);
            Part->SetStaticMesh(&Mesh);
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->SetAffectDistanceFieldLighting(false);
            return Part;
        }

        ULocalLightComponent* MakeLight(USceneComponent& Root, const FPlacement& Placement, bool bShadow)
        {
            ULocalLightComponent* Light = nullptr;
            if (Placement.Outer > 0.f)
            {
                auto* Spot = MakePart<USpotLightComponent>(Root, Placement.LightPosition);
                Spot->SetOuterConeAngle(Placement.Outer * .5f);
                Spot->SetInnerConeAngle(Placement.Inner * .5f);
                Spot->SetRelativeRotation(FVector::DownVector.Rotation());
                Light = Spot;
            }
            else Light = MakePart<UPointLightComponent>(Root, Placement.LightPosition);
            Light->SetCastShadows(bShadow);
            Light->SetAttenuationRadius(Placement.Range * Metre);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            Light->SetLightColor(Placement.Tint, false);
            Light->SetIntensity(0.f);
            Light->SetIndirectLightingIntensity(0.f);
            Light->SetVolumetricScatteringIntensity(0.f);
            Light->SetVisibility(false);
            Light->RegisterComponent();
            return Light;
        }

        UStaticMesh* PlanarBox(UObject& Owner, const FVector& Size, UMaterialInterface& Material)
        {
            const FVector3f S(Size.Y / Metre, Size.Z / Metre, Size.X / Metre);
            const FVector3f Half = S * .5f;
            const auto Convert = [](FVector3f V) { return FVector3f(V.Z, V.X, V.Y); };
            FMeshDescription Description;
            FStaticMeshAttributes Attributes(Description);
            Attributes.Register();
            const FName MaterialSlot(TEXT("Lens"));
            const auto Group = Description.CreatePolygonGroup();
            Attributes.GetPolygonGroupMaterialSlotNames()[Group] = MaterialSlot;
            auto Positions = Attributes.GetVertexPositions();
            auto Normals = Attributes.GetVertexInstanceNormals();
            auto Tangents = Attributes.GetVertexInstanceTangents();
            auto Signs = Attributes.GetVertexInstanceBinormalSigns();
            auto UVs = Attributes.GetVertexInstanceUVs();
            UVs.SetNumChannels(1);
            const auto Face = [&](FVector3f A, FVector3f B, FVector3f C, FVector3f D, FVector3f Normal, FVector2f UVSize)
            {
                const FVector3f Corners[] = {A * Half, B * Half, C * Half, D * Half};
                const FVector2f Coords[] = {{0.f, 0.f}, {UVSize.X, 0.f}, UVSize, {0.f, UVSize.Y}};
                FVertexInstanceID IDs[4];
                for (int32 Corner = 0; Corner < 4; ++Corner)
                {
                    const auto Vertex = Description.CreateVertex();
                    IDs[Corner] = Description.CreateVertexInstance(Vertex);
                    Positions[Vertex] = Convert(Corners[Corner]) * Metre;
                    Normals[IDs[Corner]] = Convert(Normal);
                    Tangents[IDs[Corner]] = Convert(Corners[1] - Corners[0]).GetSafeNormal();
                    Signs[IDs[Corner]] = -1.f;
                    UVs.Set(IDs[Corner], 0, FVector2f(Coords[Corner].X, 1.f - Coords[Corner].Y));
                }
                const FVertexInstanceID First[] = {IDs[0], IDs[2], IDs[1]};
                const FVertexInstanceID Second[] = {IDs[0], IDs[3], IDs[2]};
                Description.CreateTriangle(Group, MakeArrayView(First));
                Description.CreateTriangle(Group, MakeArrayView(Second));
            };
            Face({-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1}, { 0, 0, 1}, {S.X, S.Y});
            Face({ 1,-1,-1}, {-1,-1,-1}, {-1, 1,-1}, { 1, 1,-1}, { 0, 0,-1}, {S.X, S.Y});
            Face({-1,-1,-1}, {-1,-1, 1}, {-1, 1, 1}, {-1, 1,-1}, {-1, 0, 0}, {S.Z, S.Y});
            Face({ 1,-1, 1}, { 1,-1,-1}, { 1, 1,-1}, { 1, 1, 1}, { 1, 0, 0}, {S.Z, S.Y});
            Face({-1, 1, 1}, { 1, 1, 1}, { 1, 1,-1}, {-1, 1,-1}, { 0, 1, 0}, {S.X, S.Z});
            Face({-1,-1,-1}, { 1,-1,-1}, { 1,-1, 1}, {-1,-1, 1}, { 0,-1, 0}, {S.X, S.Z});
            auto* Mesh = NewObject<UStaticMesh>(&Owner, NAME_None, RF_Transient);
            FStaticMaterial LensSlot(&Material, MaterialSlot);
#if WITH_EDITORONLY_DATA
            LensSlot.ImportedMaterialSlotName = MaterialSlot;
#endif
            Mesh->SetStaticMaterials({LensSlot});
            UStaticMesh::FBuildMeshDescriptionsParams Options;
            Options.bFastBuild = true;
            Options.bBuildSimpleCollision = false;
            Options.bCommitMeshDescription = false;
            Options.bMarkPackageDirty = false;
            FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, {&Description});
            return Mesh->BuildFromMeshDescriptions({&Description}, Options) ? Mesh : nullptr;
        }

        int32 TrofferLensSlot(const UStaticMesh& Mesh)
        {
            const FName LensSlot(TEXT("LampOpt_L03_Lens"));
            const auto& Materials = Mesh.GetStaticMaterials();
            if (Materials.Num() == 1) return 0;
            return Materials.IndexOfByPredicate([LensSlot](const FStaticMaterial& Entry)
            {
#if WITH_EDITORONLY_DATA
                if (Entry.ImportedMaterialSlotName == LensSlot) return true;
#endif
                return Entry.MaterialSlotName == LensSlot;
            });
        }

        Lamps::State Roll(int32 Seed, const FPlacement& Placement, int32 Tier)
        {
            const int32 X = Placement.Kind == EKind::Troffer ? Placement.Cell.X :
                std::bit_cast<int32>(static_cast<uint32>(Placement.Cell.X) * 8u + static_cast<uint32>(Placement.Salt));
            return Lamps::Roll(Seed, {X, Placement.Cell.Y}, Tier, Placement.Lamp);
        }

        void SetIntensity(ULocalLightComponent* Lamp, float Intensity)
        {
            if (!Lamp) return;
            Lamp->SetIntensity(Intensity);
            const bool bVisible = Intensity > 0.f;
            if (Lamp->IsVisible() != bVisible) Lamp->SetVisibility(bVisible);
        }
    }

    TArray<FPlacement> Plan(const FrontRoomsPoolRoute::FPlan& Source)
    {
        TArray<FPlacement> Out;
        for (const auto& Cell : Source.Cells)
            if (const auto* Room = Source.FindRoom(Cell.Room))
                PlanCell(Out, Source.Seed, Cell, *Room);
        for (const auto& Room : Source.Rooms) PlanRoom(Out, Room);
        return Out;
    }

    FState::~FState()
    {
        Reset();
    }

    bool FState::Build(USceneComponent& InRoot, const FrontRoomsPoolRoute::FPlan& Source, int32 Tier)
    {
        Reset();
        if (!InRoot.IsRegistered() || !InRoot.GetOwner()) return false;
        const auto Placements = Plan(Source);
        if (Placements.IsEmpty()) return true;

        const bool bTroffers = Placements.ContainsByPredicate([](const FPlacement& P) { return P.Kind == EKind::Troffer; });
        const auto Uses = [&](EKind Kind) { return Placements.ContainsByPredicate([Kind](const FPlacement& P) { return P.Kind == Kind; }); };
        const bool bPanels = Uses(EKind::Flush) || Uses(EKind::Strip);
        auto* TrofferMat = bTroffers ? LoadObject<UMaterialInterface>(nullptr, TrofferLensMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
        auto* PanelMat = bPanels ? LoadObject<UMaterialInterface>(nullptr, PanelLensMaterialPath, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
        auto* FireMat = Uses(EKind::Fire) ? LoadPart<UMaterialInterface>(MaterialFolder, FireMaterialName) : nullptr;
        auto* GlobeMat = Uses(EKind::LockerGlobe) ? LoadPart<UMaterialInterface>(MaterialFolder, GlobeMaterialName) : nullptr;
        auto* TrofferLens = bTroffers ? LoadPart<UStaticMesh>(TrofferFolder, TEXT("Troffer_L03_Lens")) : nullptr;
        auto* HousingL0 = bTroffers ? LoadPart<UStaticMesh>(TrofferFolder, TEXT("Troffer_L03_Housing_L0")) : nullptr;
        auto* HousingL1 = bTroffers ? LoadPart<UStaticMesh>(TrofferFolder, TEXT("Troffer_L03_Housing_L1")) : nullptr;
        auto* SoilMesh = bTroffers ? Special::LoadMesh(Special::EPart::TrofferSoil) : nullptr;
        auto* SoilMat = bTroffers ? Special::LoadMaterial(Special::EPart::TrofferSoil) : nullptr;
        const int32 LensSlot = TrofferLens ? TrofferLensSlot(*TrofferLens) : INDEX_NONE;
        const int32 SoilSlot = SoilMesh ? Special::FindSlot(*SoilMesh, Special::EPart::TrofferSoil) : INDEX_NONE;
        if ((bTroffers && (!TrofferMat || !TrofferMat->GetCachedExpressionData().bHasPerInstanceCustomData)) ||
            (bPanels && (!PanelMat || !PanelMat->GetCachedExpressionData().bHasPerInstanceCustomData)) ||
            (bTroffers && (!HousingL0 || !HousingL1 || LensSlot == INDEX_NONE || SoilSlot == INDEX_NONE || !SoilMat)) ||
            (Uses(EKind::Fire) && !FireMat) || (Uses(EKind::LockerGlobe) && !GlobeMat))
        {
            UE_LOG(LogTemp, Error, TEXT("Scene 4 requires the baked metre-UV panel coating, fire/globe materials and imported L03 fixture assets."));
            return false;
        }

        Root = &InRoot;
        TrofferHousing[0] = HousingL0;
        TrofferHousing[1] = HousingL1;
        TMap<FVector, UStaticMesh*> PanelMeshes;
        TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Batches;
        Fixtures.Reserve(Placements.Num());
        for (const auto& Placement : Placements)
        {
            const bool bTroffer = Placement.Kind == EKind::Troffer;
            const bool bDriven = bTroffer || Placement.Kind == EKind::Strip || Placement.Kind == EKind::Flush;
            auto* Material = bTroffer ? TrofferMat : PanelMat;
            if (!bDriven) Material = Placement.Kind == EKind::Fire ? FireMat : GlobeMat;
            UStaticMesh* Mesh = TrofferLens;
            if (!bTroffer)
            {
                auto*& Panel = PanelMeshes.FindOrAdd(Placement.LensSize);
                if (!Panel) Panel = PlanarBox(*InRoot.GetOwner(), Placement.LensSize, *Material);
                Mesh = Panel;
            }
            if (!Mesh)
            {
                Reset();
                return false;
            }
            auto*& Batch = Batches.FindOrAdd(Mesh);
            if (!Batch)
            {
                Batch = MakeVisual<UInstancedStaticMeshComponent>(InRoot, *Mesh, FVector::ZeroVector);
                Batch->SetMaterial(bTroffer ? LensSlot : 0, Material);
                if (bDriven) Batch->SetNumCustomDataFloats(FrontRoomsLampLens::ColorChannels);
                Lenses.Add(Batch);
            }

            auto& Fixture = Fixtures.AddDefaulted_GetRef();
            Fixture.Placement = Placement;
            Fixture.State = Roll(Source.Seed, Placement, Tier);
            FVector LensAt = Placement.LensPosition;
            if (bTroffer)
            {
                LensAt.Z -= TrofferLens->GetBoundingBox().Max.Z + .1;
                Fixture.Housing = MakeVisual<UStaticMeshComponent>(InRoot, *HousingL0, LensAt);
                Fixture.Housing->RegisterComponent();
                Fixture.Soil = MakeVisual<UStaticMeshComponent>(InRoot, *SoilMesh, Placement.LensPosition);
                Fixture.Soil->SetMaterial(SoilSlot, SoilMat);
                Fixture.Soil->RegisterComponent();
            }
            Fixture.Lens = Batch;
            Fixture.LensInstance = Batch->AddInstance(FTransform(FQuat::Identity, LensAt));
            if (bDriven)
            {
                const auto Color = LensEmission(Placement, Fixture.State.level);
                const float RGB[] = {Color.R, Color.G, Color.B};
                Batch->SetCustomData(Fixture.LensInstance, MakeArrayView(RGB));
            }
            Fixture.Light = MakeLight(InRoot, Placement, false);
        }
        for (const auto& Batch : Lenses)
            if (auto* Mesh = Batch.Get()) Mesh->RegisterComponent();
        Tick(0.f);
        return true;
    }

    void FState::Tick(float DeltaSeconds, TOptional<FVector> Listener)
    {
        auto* Anchor = Root.Get();
        if (!Anchor) return;
        const float Dt = FMath::Max(0.f, DeltaSeconds);
        Clock += Dt;
        const bool bReduceFlashing = FrontRoomsProceduralLighting::GetReduceFlashing();
        static const float CandelaPerUnityIntensity = (1750.f / 5.f) * ULocalLightComponent::GetUnitsConversionFactor(
            ELightUnits::Lumens, ELightUnits::Candelas, FMath::Cos(FMath::DegreesToRadians(81.f)));

        struct FCandidate
        {
            int32 Index;
            float Score;
        };
        TArray<FCandidate> Candidates;
        TArray<int32> Leaving;
        TBitArray<> Seen(false, Fixtures.Num());
        TSet<UInstancedStaticMeshComponent*> UpdatedLenses;
        for (int32 Index = 0; Index < Fixtures.Num(); ++Index)
        {
            auto& Fixture = Fixtures[Index];
            const auto& Placement = Fixture.Placement;
            const float Level = Lamps::Advance(Fixture.State, Dt, bReduceFlashing);
            const FVector World = Anchor->GetComponentTransform().TransformPosition(Placement.LightPosition);
            const float Distance = Listener ? static_cast<float>(FVector::Dist2D(World, Listener.GetValue())) : 0.f;
            const float Fade = FMath::Clamp((LightRadius - Distance) / LightFade, 0.f, 1.f);
            const bool bLit = Fade > 0.f && Level > .01f;
            Fixture.Intensity = bLit ? CandelaPerUnityIntensity * Placement.Power * Level * Fade : 0.f;
            if (Listener && bLit) Fixture.LastLitAt = Clock;
            if (Listener && Placement.bCanShadow && Distance < ShadowRadius && Clock - Fixture.LastLitAt < ShadowKeep)
            {
                Candidates.Add({Index, Distance - (Fixture.bWantsShadow ? ShadowHold : 0.f)});
                Seen[Index] = true;
            }
            if (auto* Lens = Fixture.Lens.Get(); Lens && (Placement.Kind != EKind::Fire && Placement.Kind != EKind::LockerGlobe))
            {
                const auto Color = LensEmission(Placement, Level);
                const float RGB[] = {Color.R, Color.G, Color.B};
                Lens->SetCustomData(Fixture.LensInstance, MakeArrayView(RGB));
                UpdatedLenses.Add(Lens);
            }
            if (auto* Housing = Fixture.Housing.Get())
            {
                const float LensDistance = Listener ? static_cast<float>(FVector::Dist(Housing->GetComponentLocation(), Listener.GetValue())) : 0.f;
                auto* LOD = TrofferHousing[LensDistance < 1600.f ? 0 : 1].Get();
                if (LOD && Housing->GetStaticMesh() != LOD) Housing->SetStaticMesh(LOD);
                if (auto* Soil = Fixture.Soil.Get())
                    Soil->SetVisibility(LensDistance < Special::TrofferSoilCullCm);
            }
        }
        for (auto* Lens : UpdatedLenses) Lens->MarkRenderStateDirty();

        for (const int32 Index : PreviousShadows)
        {
            if (Seen[Index]) continue;
            auto& Fixture = Fixtures[Index];
            Fixture.bWantsShadow = false;
            if (Fixture.Intensity > 0.f) Leaving.Add(Index);
            else Fixture.ShadowShare = 0.f;
        }
        Candidates.StableSort([&](const FCandidate& A, const FCandidate& B)
        {
            if (A.Score != B.Score) return A.Score < B.Score;
            const auto Left = Fixtures[A.Index].Placement.Cell;
            const auto Right = Fixtures[B.Index].Placement.Cell;
            return Left.X == Right.X ? Left.Y < Right.Y : Left.X < Right.X;
        });

        PreviousShadows.Reset();
        int32 Kept = 0;
        const int32 Count = Candidates.Num() + Leaving.Num();
        for (int32 Order = 0; Order < Count; ++Order)
        {
            const bool bCandidate = Order < Candidates.Num();
            const int32 Index = bCandidate ? Candidates[Order].Index : Leaving[Order - Candidates.Num()];
            auto& Fixture = Fixtures[Index];
            Fixture.bWantsShadow = bCandidate && Order < ShadowCap;
            const float Target = Fixture.bWantsShadow ? 1.f : 0.f;
            const bool bJustLit = Fixture.Intensity > 0.f && !Fixture.bPreviouslyLit;
            Fixture.ShadowShare = bJustLit ? Target :
                FMath::Clamp(Target, Fixture.ShadowShare - Dt / ShadowFade, Fixture.ShadowShare + Dt / ShadowFade);
            if (Fixture.ShadowShare > 0.f && ++Kept > ShadowCap + ShadowSlack) Fixture.ShadowShare = 0.f;
            if (Fixture.ShadowShare > 0.f || Fixture.bWantsShadow) PreviousShadows.Add(Index);
        }

        for (auto& Fixture : Fixtures)
        {
            // UE local lights have no shadow-strength control: distribute one emitter's energy across its two identical cones.
            const float ShadowPower = Fixture.Intensity * Fixture.ShadowShare;
            if (ShadowPower > 0.f && !Fixture.ShadowLight.IsValid()) Fixture.ShadowLight = MakeLight(*Anchor, Fixture.Placement, true);
            SetIntensity(Fixture.ShadowLight.Get(), ShadowPower);
            SetIntensity(Fixture.Light.Get(), Fixture.Intensity - ShadowPower);
            if (Fixture.ShadowShare == 0.f && !Fixture.bWantsShadow && Fixture.ShadowLight.IsValid())
            {
                Destroy(Fixture.ShadowLight.Get());
                Fixture.ShadowLight.Reset();
            }
            Fixture.bPreviouslyLit = Listener.IsSet() && Fixture.Intensity > 0.f;
        }
    }

    void FState::Reset()
    {
        for (auto& Fixture : Fixtures)
        {
            Destroy(Fixture.Light.Get());
            Destroy(Fixture.ShadowLight.Get());
            Destroy(Fixture.Housing.Get());
            Destroy(Fixture.Soil.Get());
        }
        for (const auto& Lens : Lenses) Destroy(Lens.Get());
        Lenses.Reset();
        Fixtures.Reset();
        PreviousShadows.Reset();
        TrofferHousing[0].Reset();
        TrofferHousing[1].Reset();
        Root.Reset();
        Clock = 0.f;
    }

#if WITH_EDITOR
    namespace
    {
        bool GenerateUnlit(const TCHAR* Name, FLinearColor Glow)
        {
            if (LoadPart<UMaterialInterface>(MaterialFolder, Name)) return true;
            const FString PackageName = FString(MaterialFolder) + Name;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone);
            Material->SetShadingModel(MSM_Unlit);
            Material->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes, true);
            auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Material);
            Color->Constant = Glow;
            Color->Material = Material;
            Material->GetExpressionCollection().AddExpression(Color);
            Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Color);
            Material->PostEditChange();
            FAssetRegistryModule::AssetCreated(Material);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Path = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(Package, Material, *Path, Args);
        }
    }

    bool GenerateMaterials()
    {
        return GenerateUnlit(FireMaterialName, FireGlow) && GenerateUnlit(GlobeMaterialName, GlobeGlow);
    }
#endif
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolFixturePlanTest, "FrontRooms.Structures.PoolFixturePlan",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolFixturePlanTest::RunTest(const FString&)
{
    namespace Scene = FrontRoomsPoolFixtureScene;
    using namespace FrontRoomsPoolRoute;
    using frontrooms::migration::ModuleLamp;
    using frontrooms::migration::ZoneTheme;
    namespace Pool = frontrooms::migration::pool;

    FPlan Source;
    Source.Seed = 20261001;
    const auto Room = [&](int32 X, const TCHAR* Id, Pool::LampKit Kit, ZoneTheme Theme, int32 Width, int32 Depth)
    {
        auto& Entry = Source.Rooms.AddDefaulted_GetRef();
        Entry.Index = Source.Rooms.Num() - 1;
        Entry.Origin = {X, 0};
        Entry.Id = Id;
        Entry.LampKit = Kit;
        Entry.Theme = Theme;
        Entry.Width = Width;
        Entry.Depth = Depth;
        Entry.CeilingY = 2.9f;
        auto& Cell = Source.Cells.AddDefaulted_GetRef();
        Cell.Coord = Entry.Origin;
        Cell.Room = Entry.Index;
    };
    Room(0, TEXT("PL_OfficeCeiling"), Pool::LampKit::Troffer, ZoneTheme::PoolLevel, 2, 1);
    Source.Cells[0].Lamp = ModuleLamp::Dead;
    Room(2, TEXT("PL_BasinRoom"), Pool::LampKit::Flush, ZoneTheme::PoolLevel, 2, 1);
    Room(4, TEXT("PC_Lockers"), Pool::LampKit::Strip, ZoneTheme::PoolClub, 2, 3);
    Room(6, TEXT("PL_FireStair"), Pool::LampKit::StairLights, ZoneTheme::PoolLevel, 1, 4);
    auto& DarkCell = Source.Cells.AddDefaulted_GetRef();
    DarkCell.Coord = {1, 0};
    DarkCell.Room = 0;
    DarkCell.Lamp = ModuleLamp::Off;
    const auto Fixtures = Scene::Plan(Source);
    if (!TestEqual(TEXT("Four fitted ceiling lamps and four fitted point sources"), Fixtures.Num(), 8)) return false;
    const auto& Dead = Fixtures[0];
    TestTrue(TEXT("Dead keeps the Troffer housing above an independently centered 162-degree spot"),
        Dead.Lamp == ModuleLamp::Dead && Dead.LensPosition.Equals(FVector(180., 150., 290.), .001) &&
        Dead.LightPosition.Equals(FVector(150., 150., 284.), .001) && Dead.Outer == 162.f && Dead.Inner == 96.f &&
        Dead.Power == 6.f && Dead.Range == 10.f && Dead.bCanShadow);
    TestTrue(TEXT("Flush uses the square source panel and aperture"),
        Fixtures[1].LensSize == FVector(60., 60., 2.5) &&
        Fixtures[1].LightPosition.Equals(FVector(150., 750., 282.35), .001) &&
        Fixtures[1].Outer == 140.f && Fixtures[1].Range == 7.5f && Fixtures[1].bCanShadow &&
        Fixtures[1].Emission.Equals(FLinearColor(.86f, .96f, 1.f) * 2.2f));
    TestTrue(TEXT("Locker aisle lenses follow their room's long axis, with only salt zero casting shadows"),
        Fixtures[2].LensSize == FVector(122., 16., 3.) &&
        Fixtures[3].LensPosition.Y - Fixtures[2].LensPosition.Y == 150. &&
        Fixtures[2].bCanShadow && !Fixtures[3].bCanShadow &&
        Fixtures[2].Emission.Equals(FLinearColor(.93f, .97f, 1.f) * 2.2f) &&
        Fixtures[3].Emission.Equals(Fixtures[2].Emission));
    TestTrue(TEXT("Locker globes are warm, limited-range Auto points"), Fixtures[4].LensSize == FVector(30.) &&
        Fixtures[4].Lamp == ModuleLamp::Auto && Fixtures[4].Range == 3.6f && !Fixtures[4].bCanShadow &&
        Fixtures[5].Salt == 6 && Fixtures[4].Cell == Fixtures[5].Cell);
    TestTrue(TEXT("Fire points have separate authored distances and wall offsets"),
        Fixtures[6].LensSize == FVector(30., 12., 22.) && Fixtures[6].Power == 1.3f &&
        Fixtures[6].LightPosition.Equals(Fixtures[6].LensPosition - FVector(0., 10., 0.), .001) &&
        Fixtures[7].Power == .7f && Fixtures[7].Range == 4.f && Fixtures[7].Lamp == ModuleLamp::Steady &&
        !Fixtures[6].bCanShadow && !Fixtures[7].bCanShadow);
    return true;
}
#endif
