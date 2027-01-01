#include "FrontRoomsWallFixtureVisuals.h"
#include "FrontRoomsPropForms.h"
#include "Misc/PackageName.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"
#include "UObject/StrongObjectPtr.h"

namespace FrontRoomsWallFixtureVisuals
{
    using namespace frontrooms::wallfixture;

    namespace
    {
        constexpr double MetresToCentimetres = 100.;
        constexpr double MaxReachCm = 4000.;
        constexpr double StrapFirst = .25;
        constexpr double StrapPitch = 1.5;
        constexpr double StrapTopClear = .15;
        constexpr double ConduitAxisCm = 1.15;

        FVector Direction(Point Vector)
        {
            return FVector(Vector.z, Vector.x, Vector.y);
        }

        FVector Position(Point Vector)
        {
            return Direction(Vector) * MetresToCentimetres;
        }

        struct FKitSpec
        {
            const TCHAR* Name;
            FVector LodMetres;
            double PlateHeight;
            TArray<Point, TInlineAllocator<4>> Screws;
            TOptional<Point> Plug;
        };

        // Desktop distances, plate heights and anchors from Assets/Resources/Props/Models/Kit_*.json.
        // The renderer clamps HandyBox to 15 m and an LOD1-only strap ends at 6 m.
        const FKitSpec Kits[] = {
            {nullptr, {}, 0., {}, {}},
            {TEXT("Kit_OutletDuplex"), {1.5,4.,12.}, .1143, {{0,0,.00555f}}, Point{0,.01945f,.0066f}},
            {TEXT("Kit_OutletDuplex_Steel"), {1.5,4.,12.}, .1143, {{0,0,.00465f}}, Point{0,.01945f,.0057f}},
            {TEXT("Kit_OutletDuplex20"), {1.5,4.,12.}, .1143, {{0,0,.00555f}}, Point{0,.01945f,.0066f}},
            {TEXT("Kit_OutletDuplex_Cracked"), {1.5,4.,12.}, .1143, {{0,0,.00555f}}, Point{0,.01945f,.0066f}},
            {TEXT("Kit_OutletDuplex_Jumbo"), {1.5,4.,12.}, .1334, {{0,0,.00645f}}, Point{0,.01945f,.0075f}},
            {TEXT("Kit_OutletDuplex_Scorched"), {1.5,4.,12.}, .1143, {}, {}},
            {TEXT("Kit_OutletBare"), {1.5,4.,12.}, .1067, {}, Point{0,.01945f,.008f}},
            {TEXT("Kit_OutletBlank"), {1.5,4.,12.}, .1143, {{0,.04165f,.0054885922f},{0,-.04165f,.0054885922f}}, {}},
            {TEXT("Kit_OutletToggle1"), {1.5,4.,12.}, .1143, {{0,.03015f,.0055178213f},{0,-.03015f,.0055178213f}}, {}},
            {TEXT("Kit_OutletToggle2"), {1.5,4.,12.}, .1143, {{.023f,.03015f,.005505495f},{.023f,-.03015f,.005505495f},
                {-.023f,.03015f,.005505495f},{-.023f,-.03015f,.005505495f}}, {}},
            {TEXT("Kit_JackPhone"), {1.5,4.,12.}, .1143, {{0,.04165f,.0054885922f},{0,-.04165f,.0054885922f}}, {}},
            {TEXT("Kit_JackData"), {1.5,4.,12.}, .1143, {{0,.04165f,.0054885922f},{0,-.04165f,.0054885922f}}, {}},
            {TEXT("Kit_JackBNC"), {1.5,4.,12.}, .1143, {{0,.04165f,.0054885922f},{0,-.04165f,.0054885922f}}, {}},
            {TEXT("Kit_JackPhone4Prong"), {1.5,4.,12.}, .052, {}, {}},
            {TEXT("Kit_OutletHandyBox"), {2.,6.,15.}, .1026, {}, Point{0,.01945f,.0514f}},
            {TEXT("Kit_FloorBoxTombstone"), {2.,6.,15.}, .067, {}, Point{-.01945f,.031f,.035f}},
            {TEXT("Kit_FloorBoxTombstone2"), {2.,6.,15.}, .076, {}, Point{-.01945f,.034f,.04f}}
        };
        static_assert(UE_ARRAY_COUNT(Kits) == static_cast<int32>(FixtureKit::FloorBox2) + 1);
        const FKitSpec ScrewKit{TEXT("Kit_OutletScrew"), {1.5,1.5,1.5}, 0., {}, {}};
        const FKitSpec ConduitKit{TEXT("Kit_ConduitEMT"), {3.,8.,24.}, 0., {}, {}};
        const FKitSpec StrapKit{TEXT("Kit_ConduitStrap"), {2.,6.,6.}, 0., {}, {}};

        struct FLoadedKit
        {
            TStrongObjectPtr<UStaticMesh> Lod[3];
        };

        const FLoadedKit& LoadKit(const FKitSpec& Spec)
        {
            static TMap<FName, TUniquePtr<FLoadedKit>> KitsByName;
            const FName Key(Spec.Name);
            if (const auto* Saved = KitsByName.Find(Key)) return **Saved;
            auto Kit = MakeUnique<FLoadedKit>();
            for (int32 Lod = 0; Lod < 3; ++Lod)
            {
                const FString Object = &Spec == &ScrewKit ? FString(Spec.Name)
                    : FString::Printf(TEXT("%s_%s_LOD%d"), Spec.Name, Spec.Name, Lod);
                const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Spec.Name, *Object, *Object);
                auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
                if (!Mesh && Lod > 0) Mesh = Kit->Lod[Lod - 1].Get();
                Kit->Lod[Lod].Reset(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh));
                FrontRoomsPropForms::Warm(Kit->Lod[Lod].Get());
                if (!Kit->Lod[Lod].IsValid() || &Spec == &ScrewKit) break;
            }
            return *KitsByName.Add(Key, MoveTemp(Kit));
        }

        const FKitSpec* ResolveKit(FixtureKit Kind)
        {
            const int32 Index = static_cast<int32>(Kind);
            if (Index <= 0 || Index >= UE_ARRAY_COUNT(Kits)) return nullptr;
            const FKitSpec& Spec = Kits[Index];
            if (LoadKit(Spec).Lod[0].IsValid()) return &Spec;
            // The original authored kit fallback chain; Scorched ships through Duplex.
            switch (Kind)
            {
            case FixtureKit::DuplexCracked: case FixtureKit::DuplexJumbo: case FixtureKit::DuplexScorched: case FixtureKit::Bare:
                return ResolveKit(FixtureKit::Duplex);
            case FixtureKit::HandyBox: return ResolveKit(FixtureKit::DuplexSteel);
            case FixtureKit::Toggle2: return ResolveKit(FixtureKit::Toggle1);
            default: return nullptr;
            }
        }

        UMaterialInterface* Material(const TCHAR* Name, const TCHAR* Fallback = nullptr)
        {
            static TMap<FName, TStrongObjectPtr<UMaterialInterface>> MaterialByName;
            if (auto* Saved = MaterialByName.Find(FName(Name))) return Saved->Get();
            const FString Package = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s"), Name);
            UMaterialInterface* Loaded = nullptr;
            if (FPackageName::DoesPackageExist(Package))
            {
                const FString Path = FString::Printf(TEXT("%s.M_%s"), *Package, Name);
                Loaded = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
            }
            if (!Loaded && Fallback) Loaded = Material(Fallback);
            MaterialByName.Add(FName(Name), TStrongObjectPtr<UMaterialInterface>(FrontRoomsSurfaceBinding::PrepareForDraw(Loaded)));
            return Loaded;
        }

        UMaterialInterface* Steel(bool bGalvanized)
        {
            if (auto* FinishMaterial = Material(bGalvanized ? TEXT("Prop_Galvanized") : TEXT("Prop_StainlessBrushed"),
                TEXT("Prop_AluminiumAnodised"))) return FinishMaterial;
            return Material(TEXT("Prop_Aluminium"));
        }

        UMaterialInterface* PlateFinish(Finish FinishValue)
        {
            switch (FinishValue)
            {
            case Finish::IvoryAged: return Material(TEXT("Prop_ThermosetAged"), TEXT("Prop_PlasticPutty_Worn"));
            case Finish::Almond: return Material(TEXT("Prop_ThermosetAlmond"), TEXT("Prop_LaminateBeige"));
            case Finish::White: return Material(TEXT("Prop_CeramicGlaze"));
            case Finish::Brown: return Material(TEXT("Prop_Ceramic"));
            case Finish::Grey: return Material(TEXT("Prop_PlasticPutty"));
            case Finish::Stainless: return Steel(false);
            default: return Material(TEXT("Prop_ThermosetIvory"), TEXT("Prop_PlasticBeige_Worn"));
            }
        }

        UMaterialInterface* DeviceFinish(Finish FinishValue)
        {
            switch (FinishValue)
            {
            case Finish::White: return Material(TEXT("Prop_CeramicGlaze"));
            case Finish::Brown: return Material(TEXT("Prop_Ceramic"));
            case Finish::Grey: return Material(TEXT("Prop_PlasticPutty"));
            case Finish::Orange:
                if (auto* Orange = Material(TEXT("Prop_PlasticOrange"))) return Orange;
                break;
            default: break;
            }
            return Material(TEXT("Prop_NylonIvory"), TEXT("Prop_PlasticPutty_Worn"));
        }

        FString SlotName(const FStaticMaterial& Slot)
        {
            const auto Resolve = [](FName SlotKey)
            {
                FString Label = SlotKey.ToString();
                Label.RemoveFromStart(TEXT("M_"));
                return Label.StartsWith(TEXT("Prop_"), ESearchCase::CaseSensitive) ? Label : FString();
            };
            FString Label = Resolve(Slot.MaterialSlotName);
#if WITH_EDITORONLY_DATA
            if (Label.IsEmpty()) Label = Resolve(Slot.ImportedMaterialSlotName);
#endif
            if (Label.IsEmpty() && Slot.MaterialInterface) Label = Resolve(Slot.MaterialInterface->GetFName());
            return Label;
        }

        FTransform MountPose(const Fixture& FixturePlan, double PlateHeightCm, bool bArt)
        {
            const FVector Normal = Direction(FixturePlan.normal).GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
            const FVector UpAxis = FMath::Abs(Normal.Z) > .99 ? FVector::ForwardVector : FVector::UpVector;
            FQuat Rotation = FRotationMatrix::MakeFromXZ(Normal, UpAxis).ToQuat();
            FVector Origin = Position(FixturePlan.position);
            if (bArt)
            {
                Rotation *= FQuat(FVector::ForwardVector, FMath::DegreesToRadians(static_cast<double>(FixturePlan.roll)));
                const FQuat Tilt(FVector::RightVector, FMath::DegreesToRadians(static_cast<double>(FixturePlan.tilt)));
                const FVector Bottom(0., 0., -.5 * PlateHeightCm);
                Origin += Rotation.RotateVector(Bottom - Tilt.RotateVector(Bottom));
                Rotation *= Tilt;
            }
            return FTransform(Rotation, Origin);
        }

        FBox PlateVolume(const Fixture& FixturePlan, const WallFace* Face)
        {
            double HalfWidth = FixturePlan.kit == FixtureKit::Toggle2 ? 5.795
                : FixturePlan.kit == FixtureKit::DuplexJumbo ? 4.445 : PlateHalfW * 100.;
            double HalfHeight = (FixturePlan.kit == FixtureKit::DuplexJumbo ? JumboHalfH : PlateHalfH) * 100.;
            if ((FixturePlan.flags & FixtureFlags::Horizontal) != 0) Swap(HalfWidth, HalfHeight);
            HalfWidth += 2.;
            const FVector Normal = Direction(FixturePlan.normal);
            const FVector PointCm = Position(FixturePlan.position);
            const FVector Across(FMath::Abs(Normal.Y), FMath::Abs(Normal.X), 0.);
            const FVector Centre = PointCm + Normal * .6;
            const FVector Extents = Across * HalfWidth + FVector::UpVector * HalfHeight + Normal.GetAbs() * .6;
            FBox Volume(Centre - Extents, Centre + Extents);
            if (Face && FixturePlan.kit == FixtureKit::HandyBox)
            {
                Volume += PointCm + Normal * (HandyProud * 100.);
                Volume.Max.Z = FMath::Max(Volume.Max.Z, Face->ceiling * 100.);
            }
            return Volume;
        }

        bool InKeepOut(TConstArrayView<FBox> Obstacles, const FBox& Volume, FVector PointCm, FVector Normal)
        {
            for (const FBox& KeepOut : Obstacles)
            {
                const FVector Delta = KeepOut.GetCenter() - PointCm;
                if (Volume.Min.X < KeepOut.Max.X && Volume.Max.X > KeepOut.Min.X &&
                    Volume.Min.Y < KeepOut.Max.Y && Volume.Max.Y > KeepOut.Min.Y &&
                    Volume.Min.Z < KeepOut.Max.Z && Volume.Max.Z > KeepOut.Min.Z &&
                    Delta.X * Normal.X + Delta.Y * Normal.Y > -5.) return true;
            }
            return false;
        }

        struct FPart
        {
            const FKitSpec* Spec = nullptr;
            FTransform Pose;
            FVector CullPivot = FVector::ZeroVector;
            TWeakObjectPtr<UStaticMeshComponent> Component;
            int32 Lod = INDEX_NONE;
        };

        struct FPlannedFixture
        {
            FPart Plate;
            TArray<FPart, TInlineAllocator<4>> Screws;
            TArray<FPart, TInlineAllocator<8>> Attachments;
            FBox Volume{ForceInit};
            FTransform AimPose;
            TOptional<FTransform> PlugPose;
            TOptional<EFrontRoomsPhoneOutletKind> Outlet;
            FName OutletKey;
            Finish PlateKind = Finish::Ivory;
            Finish DeviceKind = Finish::Ivory;
            bool bWall = false;
            bool bForeign = false;
            bool bFloor = false;
            bool bOffice = false;
            bool bOutletRegistered = false;
        };

        void HidePart(FPart& Part)
        {
            if (auto* Component = Part.Component.Get()) Component->SetVisibility(false);
        }

        void DestroyPart(FPart& Part)
        {
            auto* Component = Part.Component.Get();
            if (!Component) return;
            if (auto* Owner = Component->GetOwner()) Owner->RemoveInstanceComponent(Component);
            Component->DestroyComponent();
        }

        UMaterialInterface* PlateForWall(UMaterialInterface* Wall, bool bOffice)
        {
            if (!Wall) return nullptr;
            const FMaterialParameterInfo Snap(TEXT("FrontRoomsPlanarSnap")), Bump(TEXT("FrontRoomsBumpScale"));
            float CurrentSnap = 0.f, CurrentBump = 0.f;
            if (!Wall->GetScalarParameterValue(Snap, CurrentSnap)) return Wall;
            if (CurrentSnap == 1.f && (!bOffice || (Wall->GetScalarParameterValue(Bump, CurrentBump) && CurrentBump == 0.f)))
                return Wall;
            auto* SourceInstance = Cast<UMaterialInstanceDynamic>(Wall);
            UMaterialInterface* Parent = SourceInstance ? SourceInstance->Parent.Get() : Wall;
            if (!Parent) return Wall;
            // This material can outlive the component while the fixture changes LOD.
            auto* Plate = UMaterialInstanceDynamic::Create(Parent, GetTransientPackage());
            if (!Plate) return Wall;
            if (SourceInstance) Plate->CopyParameterOverrides(SourceInstance);
            Plate->SetScalarParameterValue(Snap.Name, 1.f);
            if (bOffice) Plate->SetScalarParameterValue(Bump.Name, 0.f);
            return Plate;
        }

        void ApplyPartMaterials(FPart& Part, UStaticMeshComponent& Mesh, const FPlannedFixture& FixturePlan, UMaterialInterface* Wall)
        {
            const FString PartName(Part.Spec->Name);
            const bool bScrew = Part.Spec == &ScrewKit;
            const bool bWallMatch = !bScrew && FixturePlan.PlateKind == Finish::WallMatch && Wall;
            const bool bGalvanized = PartName.StartsWith(TEXT("Kit_FloorBox"))
                || PartName.StartsWith(TEXT("Kit_Conduit")) || PartName == TEXT("Kit_OutletHandyBox");
            auto* Plate = bWallMatch ? Wall : PlateFinish(FixturePlan.PlateKind);
            auto* Device = DeviceFinish(FixturePlan.DeviceKind);
            const auto& Slots = Mesh.GetStaticMesh()->GetStaticMaterials();
            for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
            {
                auto* FinishMaterial = Slots[Slot].MaterialInterface.Get();
                const FString Label = SlotName(Slots[Slot]);
                if (Label.StartsWith(TEXT("Prop_Thermoset")))
                {
                    FinishMaterial = Plate;
                }
                else if (Label == TEXT("Prop_NylonIvory") || Label == TEXT("Prop_PlasticOrange")) FinishMaterial = Device;
                else if (Label == TEXT("Prop_Aluminium"))
                {
                    if (auto* Metal = Steel(bGalvanized)) FinishMaterial = Metal;
                }
                if (FinishMaterial) Mesh.SetMaterial(Slot, FinishMaterial);
            }
        }

        bool ShowPart(FPart& Part, AActor& Owner, USceneComponent& Root, const FPlannedFixture& FixturePlan,
            UMaterialInterface* Wall, int32 Lod)
        {
            if (!Part.Spec || Lod == INDEX_NONE)
            {
                HidePart(Part);
                return false;
            }
            auto* Geometry = LoadKit(*Part.Spec).Lod[Lod].Get();
            if (!Geometry) return false;
            auto* Component = Part.Component.Get();
            if (!Component)
            {
                Component = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
                Component->SetupAttachment(&Root);
                Component->SetMobility(EComponentMobility::Movable);
                Component->SetRelativeTransform(Part.Pose);
                Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Component->SetGenerateOverlapEvents(false);
                Component->SetCanEverAffectNavigation(false);
                Component->SetCastShadow(false);
                Component->SetAffectDistanceFieldLighting(false);
                Component->SetReceivesDecals(false);
                Part.Component = Component;
            }
            if (Part.Lod != Lod)
            {
                // Three firms made the receptacles behind one plate.
                Component->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(
                    FrontRoomsPropForms::At(Geometry, FrontRoomsPropForms::InMap(Root, Part.Pose.GetLocation()))));
                Component->EmptyOverrideMaterials();
                ApplyPartMaterials(Part, *Component, FixturePlan, Wall);
                Part.Lod = Lod;
            }
            if (!Component->IsRegistered()) Component->RegisterComponent();
            Component->SetVisibility(true);
            return true;
        }

        int32 SelectLod(const FPart& Part, const FTransform& Root, FVector Eye, double LodScale, double ParentCullMetres)
        {
            if (!Part.Spec) return INDEX_NONE;
            const FVector PointCm = Root.TransformPosition(Part.Pose.TransformPosition(Part.CullPivot));
            const double Range = FVector::Dist(Eye, PointCm);
            if (Range > MaxReachCm) return INDEX_NONE;
            const double Scaled = Range * LodScale / MetresToCentimetres;
            const auto& Lod = Part.Spec->LodMetres;
            if (Scaled >= FMath::Min(Lod.Z, ParentCullMetres)) return INDEX_NONE;
            return Scaled < Lod.X ? 0 : Scaled < Lod.Y ? 1 : 2;
        }
    }

    struct FChunkData
    {
        TWeakObjectPtr<AActor> Owner;
        TWeakObjectPtr<USceneComponent> Root;
        TWeakObjectPtr<UMaterialInterface> Level0Wall;
        TWeakObjectPtr<UMaterialInterface> OfficeWall;
        TStrongObjectPtr<UMaterialInterface> LobbyPlate;
        TStrongObjectPtr<UMaterialInterface> OfficePlate;
        TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> Phone;
        TArray<FPlannedFixture> Fixtures;
        TArray<FBox> KeepOuts;
        TArray<FBox> Occluders;
        FBox FixtureReach{ForceInit};    // around all fixtures, in Root's space
        FBox ObstacleReach{ForceInit};   // around KeepOuts and Occluders
        FCounts Counts;
    };

    void Build(FChunk& Chunk, AActor& Owner, USceneComponent& Root, FIntPoint Coordinate,
        TConstArrayView<WallFace> Faces, TConstArrayView<Fixture> FixturePlans, int32 ExtraCount,
        UMaterialInterface* Level0Wall, UMaterialInterface* OfficeWall)
    {
        Reset(Chunk);
        Chunk.Data = MakeShared<FChunkData>();
        FChunkData& Data = *Chunk.Data;
        Data.Owner = &Owner;
        Data.Root = &Root;
        Data.Level0Wall = Level0Wall;
        Data.OfficeWall = OfficeWall;
        Data.Counts.Fixtures = FixturePlans.Num();
        const int32 FirstExtra = FixturePlans.Num() - FMath::Clamp(ExtraCount, 0, FixturePlans.Num());
        for (int32 Index = 0; Index < FixturePlans.Num(); ++Index)
        {
            const Fixture& Source = FixturePlans[Index];
            const WallFace* Face = Faces.IsValidIndex(Source.face) ? &Faces[Source.face] : nullptr;
            auto& FixturePlan = Data.Fixtures.AddDefaulted_GetRef();
            FixturePlan.Plate.Spec = ResolveKit(Source.kit);
            const auto* Spec = FixturePlan.Plate.Spec;
            FixturePlan.Plate.Pose = MountPose(Source, Spec ? Spec->PlateHeight * 100. : 0., true);
            FixturePlan.AimPose = MountPose(Source, 0., false);
            FixturePlan.Volume = PlateVolume(Source, Face);
            Data.FixtureReach += FixturePlan.Volume;
            FixturePlan.bWall = Face != nullptr;
            FixturePlan.bForeign = Face && Face->foreign;
            FixturePlan.bFloor = Source.cls == FixtureClass::Floor;
            FixturePlan.bOffice = Face && Face->theme == ZoneTheme::Office;
            FixturePlan.PlateKind = Source.plate;
            FixturePlan.DeviceKind = Source.device;

            const auto KitIndex = static_cast<int32>(Source.kit);
            if (KitIndex > 0 && KitIndex < UE_ARRAY_COUNT(Kits))
                FixturePlan.Outlet = UFrontRoomsPlayerPhoneComponent::OutletKindForKit(FName(Kits[KitIndex].Name));
            if (FixturePlan.Outlet && *FixturePlan.Outlet == EFrontRoomsPhoneOutletKind::FloorBox && Index >= FirstExtra)
                FixturePlan.Outlet.Reset();
            if (FixturePlan.Outlet)
            {
                FixturePlan.OutletKey = FName(*FString::Printf(TEXT("WallFixture_%d_%d_%d"), Coordinate.X, Coordinate.Y, Index));
                if (Spec && Spec->Plug)
                {
                    FQuat PlugRotation = FixturePlan.Plate.Pose.GetRotation();
                    if (*FixturePlan.Outlet == EFrontRoomsPhoneOutletKind::FloorBox)
                        PlugRotation *= FQuat(FVector::ForwardVector, UE_HALF_PI);
                    FixturePlan.PlugPose = FTransform(PlugRotation, FixturePlan.Plate.Pose.TransformPosition(Position(*Spec->Plug)));
                }
            }
            if (!Spec)
            {
                ++Data.Counts.UnavailableKits;
                continue;
            }
            ++Data.Counts.ResolvedKits;

            if ((Source.flags & FixtureFlags::NoScrew) == 0 && !Spec->Screws.IsEmpty() && LoadKit(ScrewKit).Lod[0].IsValid())
            {
                const FQuat Roll(FVector::ForwardVector, FMath::DegreesToRadians(static_cast<double>(Source.screwRoll)));
                for (const auto& Screw : Spec->Screws)
                {
                    auto& Part = FixturePlan.Screws.AddDefaulted_GetRef();
                    Part.Spec = &ScrewKit;
                    Part.Pose = FTransform(Roll, Position(Screw)) * FixturePlan.Plate.Pose;
                }
            }
            if (Source.kit == FixtureKit::HandyBox && Spec == &Kits[static_cast<int32>(FixtureKit::HandyBox)] && Face &&
                LoadKit(ConduitKit).Lod[0].IsValid() && LoadKit(StrapKit).Lod[0].IsValid())
            {
                // Kit_OutletHandyBox sidecar conduit_base in Unity metres.
                constexpr double PipeBase = .0926;
                const double Length = Face->ceiling - (Source.position.y + PipeBase);
                if (Length < .1) continue;
                const int32 Tiles = FMath::Max(1, FMath::CeilToInt32(Length - .05));
                for (int32 Tile = 0; Tile < Tiles; ++Tile)
                {
                    const double Scale = Tile < Tiles - 1 ? 1. : Length - (Tiles - 1);
                    auto& Part = FixturePlan.Attachments.AddDefaulted_GetRef();
                    Part.Spec = &ConduitKit;
                    Part.Pose = FTransform(FQuat::Identity, FVector(0., 0., (PipeBase + Tile) * 100.), FVector(1., 1., Scale))
                        * FixturePlan.Plate.Pose;
                    Part.CullPivot = FVector(ConduitAxisCm, 0., 50.);
                }
                for (double Height = StrapFirst; Height < Length - StrapTopClear; Height += StrapPitch)
                {
                    auto& Part = FixturePlan.Attachments.AddDefaulted_GetRef();
                    Part.Spec = &StrapKit;
                    Part.Pose = FTransform(FVector(0., 0., (PipeBase + Height) * 100.)) * FixturePlan.Plate.Pose;
                    Part.CullPivot = FVector(ConduitAxisCm, 0., 0.);
                }
            }
        }
    }

    void SetObstacles(FChunk& Chunk, TConstArrayView<FBox> KeepOuts, TConstArrayView<FBox> Occluders)
    {
        if (!Chunk.Data) return;
        Chunk.Data->KeepOuts.Reset();
        Chunk.Data->KeepOuts.Append(KeepOuts.GetData(), KeepOuts.Num());
        Chunk.Data->Occluders.Reset();
        Chunk.Data->Occluders.Append(Occluders.GetData(), Occluders.Num());
        Chunk.Data->ObstacleReach = FBox(ForceInit);
        for (const FBox& Box : KeepOuts) Chunk.Data->ObstacleReach += Box;
        for (const FBox& Box : Occluders) Chunk.Data->ObstacleReach += Box;
    }

    namespace
    {
        bool MeetsChunkObstacles(const FChunkData& Chunk, FBox Volume, FVector PointCm, FVector Normal,
            const FTransform& TargetRoot, bool bOwnSet, bool bTestKeepOuts, bool bWallUnitOcclusion)
        {
            const bool bTestBoxes = bWallUnitOcclusion && !Chunk.Occluders.IsEmpty();
            bTestKeepOuts = bTestKeepOuts && !Chunk.KeepOuts.IsEmpty();
            if (!bTestBoxes && !bTestKeepOuts) return false;
            if (!bOwnSet)
            {
                const auto* SourceRoot = Chunk.Root.Get();
                if (!SourceRoot) return false;
                const FTransform& SourceTransform = SourceRoot->GetComponentTransform();
                // Unity takes a world AABB, then forms a new AABB in the occluder's root.
                Volume = Volume.TransformBy(TargetRoot).TransformBy(SourceTransform.ToInverseMatrixWithScale());
                PointCm = SourceTransform.InverseTransformPosition(TargetRoot.TransformPosition(PointCm));
                Normal = SourceTransform.InverseTransformVectorNoScale(TargetRoot.TransformVectorNoScale(Normal));
            }
            if (!Chunk.ObstacleReach.Intersect(Volume)) return false;
            if (bTestBoxes)
                for (const FBox& Occluder : Chunk.Occluders)
                    if (Occluder.Intersect(Volume)) return true;
            return bTestKeepOuts && InKeepOut(Chunk.KeepOuts, Volume, PointCm, Normal);
        }
    }

    bool IsOccludedBy(const FChunk& Target, int32 FixtureIndex, const FChunk& Source, bool bWallUnitOcclusion)
    {
        if (!Target.Data || !Source.Data || !Target.Data->Fixtures.IsValidIndex(FixtureIndex)) return false;
        const FPlannedFixture& Plan = Target.Data->Fixtures[FixtureIndex];
        const auto* TargetRoot = Target.Data->Root.Get();
        if (Plan.bFloor || !TargetRoot) return false;
        const bool bOwnSet = Target.Data == Source.Data;
        return MeetsChunkObstacles(*Source.Data, Plan.Volume, Plan.AimPose.GetLocation(), Plan.AimPose.GetUnitAxis(EAxis::X),
            TargetRoot->GetComponentTransform(), bOwnSet, bOwnSet ? Plan.bForeign : Plan.bWall, bWallUnitOcclusion);
    }

    bool MayOcclude(const FChunk& Target, const FChunk& Source)
    {
        if (!Target.Data || !Source.Data) return false;
        if (Target.Data == Source.Data) return true;
        const auto* TargetRoot = Target.Data->Root.Get();
        const auto* SourceRoot = Source.Data->Root.Get();
        if (!TargetRoot || !SourceRoot || !Target.Data->FixtureReach.IsValid || !Source.Data->ObstacleReach.IsValid) return false;
        constexpr double RoundingCm = 1.;
        const FBox Reach = Target.Data->FixtureReach.TransformBy(TargetRoot->GetComponentTransform())
            .TransformBy(SourceRoot->GetComponentTransform().ToInverseMatrixWithScale()).ExpandBy(RoundingCm);
        return Source.Data->ObstacleReach.Intersect(Reach);
    }

    FBox LocalOcclusionBounds(const FChunk& Chunk, int32 FixtureIndex)
    {
        return Chunk.Data && Chunk.Data->Fixtures.IsValidIndex(FixtureIndex) ?
            Chunk.Data->Fixtures[FixtureIndex].Volume : FBox(ForceInit);
    }

    FBox LocalOcclusionBounds(const Fixture& Candidate, TConstArrayView<WallFace> Faces)
    {
        return PlateVolume(Candidate, Faces.IsValidIndex(Candidate.face) ? &Faces[Candidate.face] : nullptr);
    }

    bool OccludesCandidate(const Fixture& Candidate, TConstArrayView<WallFace> Faces,
        const FTransform& TargetRoot, const FChunk& Source)
    {
        if (!Source.Data || Candidate.cls == FixtureClass::Floor) return false;
        const auto* Face = Faces.IsValidIndex(Candidate.face) ? &Faces[Candidate.face] : nullptr;
        return MeetsChunkObstacles(*Source.Data, PlateVolume(Candidate, Face), Position(Candidate.position),
            Direction(Candidate.normal), TargetRoot, false, Face != nullptr, true);
    }

    TOptional<FTransform> LocalPose(const FChunk& Chunk, int32 FixtureIndex)
    {
        if (!Chunk.Data || !Chunk.Data->Fixtures.IsValidIndex(FixtureIndex)) return {};
        return Chunk.Data->Fixtures[FixtureIndex].Plate.Pose;
    }

    void Refresh(FChunk& Chunk, FVector Eye, float VerticalFovDegrees, float LodBias,
        TFunctionRef<bool(int32)> IsOccluded, UFrontRoomsPlayerPhoneComponent* Phone, bool bHoldDetail)
    {
        if (!Chunk.Data) return;
        FChunkData& Data = *Chunk.Data;
        auto* Owner = Data.Owner.Get();
        auto* Root = Data.Root.Get();
        if (!Owner || !Root) return;
        const FTransform& RootTransform = Root->GetComponentTransform();
        const double LodScale = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(VerticalFovDegrees, .1f, 179.f) * .5))
            / (FMath::Tan(FMath::DegreesToRadians(38.)) * FMath::Max(.01, static_cast<double>(LodBias)));

        if (Data.Phone.Get() != Phone)
        {
            auto* Previous = Data.Phone.Get();
            for (auto& Plan : Data.Fixtures)
            {
                if (Previous && Plan.bOutletRegistered) Previous->UnregisterOutlet(Plan.OutletKey);
                Plan.bOutletRegistered = false;
            }
            Data.Phone = Phone;
        }
        auto& Counts = Data.Counts;
        Counts.VisiblePlates = Counts.VisibleScrews = Counts.VisibleAttachments = Counts.RegisteredOutlets = 0;
        for (int32 Index = 0; Index < Data.Fixtures.Num(); ++Index)
        {
            FPlannedFixture& Plan = Data.Fixtures[Index];
            const bool bHidden = IsOccluded(Index);
            if (Phone && Plan.Outlet)
            {
                const FTransform Aim = Plan.AimPose * RootTransform;
                const bool bInReach = FVector::DistSquared(Eye, Aim.GetLocation())
                    <= FMath::Square(UFrontRoomsPlayerPhoneComponent::Reach + 50.);
                const bool bShouldRegister = bInReach && !bHidden;
                if (bShouldRegister && !Plan.bOutletRegistered)
                {
                    TOptional<FTransform> Plug;
                    if (Plan.PlugPose) Plug = *Plan.PlugPose * RootTransform;
                    Phone->RegisterOutlet(Plan.OutletKey, *Plan.Outlet, Aim, Plug, Root);
                }
                else if (!bShouldRegister && Plan.bOutletRegistered)
                    Phone->UnregisterOutlet(Plan.OutletKey);
                Plan.bOutletRegistered = bShouldRegister;
                Counts.RegisteredOutlets += Plan.bOutletRegistered ? 1 : 0;
            }

            if (!Plan.Plate.Spec) continue;
            const double Cull = Plan.Plate.Spec->LodMetres.Z;
            const int32 Lod = bHidden ? INDEX_NONE : bHoldDetail ? 0 : SelectLod(Plan.Plate, RootTransform, Eye, LodScale, Cull);
            auto& Plate = Plan.bOffice ? Data.OfficePlate : Data.LobbyPlate;
            if (Lod != INDEX_NONE && Plan.PlateKind == Finish::WallMatch && !Plate.IsValid())
                Plate.Reset(PlateForWall(Plan.bOffice ? Data.OfficeWall.Get() : Data.Level0Wall.Get(), Plan.bOffice));
            Counts.VisiblePlates += ShowPart(Plan.Plate, *Owner, *Root, Plan, Plate.Get(), Lod) ? 1 : 0;
            for (auto& Screw : Plan.Screws)
                Counts.VisibleScrews += ShowPart(Screw, *Owner, *Root, Plan, nullptr, Lod == 0 ? 0 : INDEX_NONE) ? 1 : 0;
            for (auto& Attachment : Plan.Attachments)
            {
                const int32 AttachLod = bHidden ? INDEX_NONE : bHoldDetail ? 0 :
                    SelectLod(Attachment, RootTransform, Eye, LodScale, Cull);
                Counts.VisibleAttachments += ShowPart(Attachment, *Owner, *Root, Plan, nullptr, AttachLod) ? 1 : 0;
            }
        }
    }

    FCounts GetCounts(const FChunk& Chunk)
    {
        return Chunk.Data ? Chunk.Data->Counts : FCounts{};
    }

    void Reset(FChunk& Chunk)
    {
        if (!Chunk.Data) return;
        auto* Phone = Chunk.Data->Phone.Get();
        for (auto& Plan : Chunk.Data->Fixtures)
        {
            if (Phone && Plan.bOutletRegistered) Phone->UnregisterOutlet(Plan.OutletKey);
            DestroyPart(Plan.Plate);
            for (auto& Screw : Plan.Screws) DestroyPart(Screw);
            for (auto& Attachment : Plan.Attachments) DestroyPart(Attachment);
        }
        Chunk.Data.Reset();
    }
}
