#include "FrontRoomsStructuresSP5Scene.h"

#include "FrontRoomsGrade.h"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsRoomAmbient.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsStructuresWellRelayWitness.h"
#include "FrontRoomsStructuresSP5SignHardware.h"
#include "FrontRoomsStructuresSP5BladeInk.h"
#include "FrontRoomsStructuresSP5PlacardInk.h"
#include "FrontRoomsProceduralLighting.h"
#include "../../../UnrealCore/FrontRoomsSP5TodayArt.hpp"

#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsStructuresSP5
{
    FVector ToWorld(Source::Vec3 Metres)
    {
        return FVector(Metres.z, Metres.x, Metres.y) * 100.;
    }

    Source::Vec3 ToLocal(const FVector& Position)
    {
        return {float(Position.Y * .01), float(Position.Z * .01), float(Position.X * .01)};
    }

    FRotator View(const Source::Stop& Stop)
    {
        return FRotator(-Stop.pitch, Stop.yaw, 0.);
    }

    namespace
    {
        namespace Art = frontrooms::migration::sp5_art;
        namespace Today = frontrooms::migration::sp5_today;
        using Source::Vec3;
        using namespace UE::Geometry;

        bool IsNewClosetKit(const ANSICHAR* Name)
        {
            const FAnsiStringView Kit(Name);
            return Kit == "Kit_DoorWedge" || Kit == "Kit_MopSink" ||
                Kit == "Kit_MopRack" || Kit == "Kit_FloorMachine";
        }

        FVector Axis(Vec3 V) { return FVector(V.z, V.x, V.y); }

        FQuat Rotation(Vec3 Forward, Vec3 Up)
        {
            return FRotationMatrix::MakeFromXZ(Axis(Forward), Axis(Up)).ToQuat();
        }

        template<class T>
        T& Attach(AActor& Actor, USceneComponent& Parent, const TCHAR* Label)
        {
            auto* Out = NewObject<T>(&Actor, MakeUniqueObjectName(&Actor, T::StaticClass(), FName(Label)), RF_Transient);
            Actor.AddInstanceComponent(Out);
            Out->SetupAttachment(&Parent);
            return *Out;
        }

        UBoxComponent& AddCollider(AActor& Actor, USceneComponent& Root, const FVector& Centre, const FVector& Size,
            const FQuat& Orientation, const TCHAR* Label, bool bMoving = false)
        {
            auto& Collider = Attach<UBoxComponent>(Actor, Root, Label);
            Collider.SetMobility(bMoving ? EComponentMobility::Movable : EComponentMobility::Static);
            Collider.SetRelativeLocationAndRotation(Centre, Orientation);
            Collider.InitBoxExtent(Size * .5);
            Collider.SetCollisionProfileName(bMoving ? UCollisionProfile::BlockAllDynamic_ProfileName : UCollisionProfile::BlockAll_ProfileName);
            Collider.SetGenerateOverlapEvents(false);
            Collider.SetCanEverAffectNavigation(false);
            Collider.RegisterComponent();
            return Collider;
        }

        // The actual Unity planar rule (FrontRoomsStructuresMesh.Planar), including its source site offset.
        Art::Uv Planar(Vec3 Local, Vec3 Normal)
        {
            const Vec3 P = Local + Source::Site;
            const float X = FMath::Abs(Normal.x), Y = FMath::Abs(Normal.y), Z = FMath::Abs(Normal.z);
            if (X >= Y && X >= Z) return {P.z, P.y};
            if (Y >= X && Y >= Z) return {P.x, P.z};
            return {P.x, P.y};
        }

        class FDraw
        {
        public:
            FDraw()
            {
                Mesh.EnableAttributes();
                Mesh.Attributes()->EnableMaterialID();
            }

            void Face(const Vec3 (&P)[4], const Art::Uv (&Uv)[4], Vec3 Normal, int32 Material)
            {
                auto& Attr = *Mesh.Attributes();
                auto& Normals = *Attr.PrimaryNormals();
                auto& Texels = *Attr.PrimaryUV();
                int32 Vertices[4], NormalIds[4], UvIds[4];
                for (int I = 0; I < 4; ++I)
                {
                    Vertices[I] = Mesh.AppendVertex(ToWorld(P[I]));
                    NormalIds[I] = Normals.AppendElement(FVector3f(Axis(Normal)));
                    UvIds[I] = Texels.AppendElement(FVector2f(Uv[I].u, Uv[I].v));
                }
                // The source normals face out. UE mesh indices wind clockwise on that visible face.
                const bool bClockwise = Source::Dot(Source::Cross(P[1] - P[0], P[2] - P[0]), Normal) < 0.f;
                auto Triangle = [&](int32 B, int32 C)
                {
                    if (!bClockwise) Swap(B, C);
                    const int32 Index = Mesh.AppendTriangle(Vertices[0], Vertices[B], Vertices[C]);
                    if (Index < 0) return;
                    Normals.SetTriangle(Index, FIndex3i(NormalIds[0], NormalIds[B], NormalIds[C]));
                    Texels.SetTriangle(Index, FIndex3i(UvIds[0], UvIds[B], UvIds[C]));
                    Attr.GetMaterialID()->SetScalarValue(Index, Material);
                };
                Triangle(1, 2);
                Triangle(2, 3);
            }

            void Box(Vec3 Centre, Vec3 Size, Vec3 Forward, Vec3 Up, int32 Material, bool bPrimitiveUv = false)
            {
                const Vec3 Right = Source::Unit(Source::Cross(Up, Forward));
                const Vec3 X = Right * (Size.x * .5f);
                const Vec3 Y = Up * (Size.y * .5f);
                const Vec3 Z = Forward * (Size.z * .5f);
                auto Side = [&](Vec3 C, Vec3 U, Vec3 V, Vec3 N)
                {
                    const Vec3 Points[] = {C - U - V, C + U - V, C + U + V, C - U + V};
                    if (bPrimitiveUv)
                    {
                        const Art::Uv Uv[] = {{0.f, 0.f}, {1.f, 0.f}, {1.f, 1.f}, {0.f, 1.f}};
                        Face(Points, Uv, N, Material);
                    }
                    else
                    {
                        const Art::Uv Uv[] = {Planar(Points[0], N), Planar(Points[1], N), Planar(Points[2], N), Planar(Points[3], N)};
                        Face(Points, Uv, N, Material);
                    }
                };
                Side(Centre + X, Z, Y, Right);
                Side(Centre - X, Z, Y, -Right);
                Side(Centre + Y, X, Z, Up);
                Side(Centre - Y, X, Z, -Up);
                Side(Centre + Z, X, Y, Forward);
                Side(Centre - Z, X, Y, -Forward);
            }

            void Mount(AActor& Actor, USceneComponent& Parent, const TArray<UMaterialInterface*>& Materials,
                bool bShadows, const TCHAR* Label, bool bMoving = false)
            {
                if (Mesh.TriangleCount() == 0) return;
                FrontRoomsLumenShell::Mount(Parent, Mesh, Materials, Label, [=](UFrontRoomsShellComponent& Piece)
                {
                    Piece.SetMobility(bMoving ? EComponentMobility::Movable : EComponentMobility::Static);
                    Piece.SetCastShadow(bShadows);
                });
            }

        private:
            FDynamicMesh3 Mesh;
        };
    }

    bool FScene::Build(UWorld& World, bool bAuthoredLights, int32 FirstShadowOrdinal, EClosetVariant Closet, bool bTodayDry)
    {
        Reset();
        const bool bTodayCloset = Closet == EClosetVariant::Today;
        UMaterialInterface* TodayWedge = nullptr;
        if (bTodayCloset && !bTodayDry)
        {
            TodayWedge = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Structures/SP5/M_SP5ClosetTodayWedge.M_SP5ClosetTodayWedge")));
            if (!TodayWedge)
            {
                UE_LOG(LogTemp, Error, TEXT("SP5 TODAY closet requires the -ClosetTodayMaterialOnly source wedge bake."));
                return false;
            }
        }
        const TConstArrayView<Art::Surface> Surfaces = bTodayDry ?
            MakeArrayView(Today::Surfaces) : MakeArrayView(Art::Surfaces);
        const TConstArrayView<Art::Asset> Assets = bTodayDry ?
            MakeArrayView(Today::Assets) : MakeArrayView(Art::Assets);
        const TConstArrayView<Art::LocalCollider> Colliders = bTodayDry ?
            MakeArrayView(Today::Colliders) : MakeArrayView(Art::Colliders);
        const TConstArrayView<Art::Placement> Placements = bTodayDry ?
            MakeArrayView(Today::Placements) : MakeArrayView(Art::Placements);
        TArray<UMaterialInterface*> Materials;
        for (const auto& Surface : Surfaces)
        {
            auto* Mat = FrontRoomsSurfaceBinding::PrepareForDraw(
                LoadObject<UMaterialInterface>(nullptr, UTF8_TO_TCHAR(Surface.objectPath)));
            if (!Mat)
            {
                UE_LOG(LogTemp, Error, TEXT("SP5 missing authored surface %hs at %hs"), Surface.unityName, Surface.objectPath);
                return false;
            }
            Materials.Add(Mat);
        }
        TArray<UStaticMesh*> Meshes;
        for (const auto& Asset : Assets)
        {
            if (bTodayCloset && IsNewClosetKit(Asset.unityName))
            {
                Meshes.Add(nullptr);
                continue;
            }
            auto* Mesh = FrontRoomsSurfaceBinding::PrepareMeshForDraw(
                LoadObject<UStaticMesh>(nullptr, UTF8_TO_TCHAR(Asset.objectPath)));
            if (!Mesh)
            {
                UE_LOG(LogTemp, Error, TEXT("SP5 missing authored kit %hs at %hs"), Asset.unityName, Asset.objectPath);
                return false;
            }
            Meshes.Add(Mesh);
        }
        FActorSpawnParameters Spawn;
        Spawn.Name = MakeUniqueObjectName(&World, AActor::StaticClass(), TEXT("StructuresSP5AuthoredRun"));
        Spawn.ObjectFlags |= RF_Transient;
        auto* Actor = World.SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
        if (!Actor) return false;
        Owner = Actor;
        auto* Root = NewObject<USceneComponent>(Actor, TEXT("DistrictRoot"), RF_Transient);
        Actor->AddInstanceComponent(Root);
        Actor->SetRootComponent(Root);
        Root->SetMobility(EComponentMobility::Static);
        Root->RegisterComponent();
        UFrontRoomsGradeVolume::Attach(*Actor, *Root, TEXT("RunLook"), FrontRoomsGrade::EZone::Run,
            FTransform(FVector(2200., 150., -60.)), FVector(2300., 600., 400.), 250.f, 1.f);

        // Actual solid topology is separate from decorative render faces and from kit UStaticMesh body setups.
        auto MountBody = [&](const Source::Box& Body)
        {
            AddCollider(*Actor, *Root, ToWorld(Body.centre), ToWorld(Body.size), Rotation(Body.forward, Body.up), TEXT("DrySolid"));
            ++CollisionCount;
        };
        if (bTodayDry)
        {
            for (const auto& Body : Today::Bodies) MountBody(Body);
        }
        else
        {
            for (const auto& Body : Source::Build().boxes) MountBody(Body);
        }

        FDraw Shell[7][2];
        const TConstArrayView<Art::Box> Boxes = bTodayDry ? MakeArrayView(Today::Boxes) : MakeArrayView(Art::Boxes);
        const TConstArrayView<Art::Quad> Quads = bTodayDry ? MakeArrayView(Today::Quads) : MakeArrayView(Art::Quads);
        for (const auto& B : Boxes)
            Shell[B.section][B.shadows].Box(B.centre, B.size, B.forward, B.up, B.material);
        if (bTodayDry)
        {
            for (const auto& B : Today::Cubes)
            {
                if (B.material == Today::WedgeSurface)
                {
                    FDraw Wedge;
                    Wedge.Box(B.centre, B.size, B.forward, B.up, 0, true);
                    Wedge.Mount(*Actor, *Root, {Materials[B.material]}, B.shadows, TEXT("SP5ClosetTodayWedge"));
                }
                else
                    Shell[B.section][B.shadows].Box(B.centre, B.size, B.forward, B.up, B.material, true);
            }
        }
        for (const auto& Face : Quads)
            Shell[Face.section][Face.shadows].Face(Face.vertices, Face.uv, Face.normal, Face.material);
        const TCHAR* Shelves[] = {TEXT("Spine"), TEXT("CompartmentWalls"), TEXT("Shaft"), TEXT("Head"), TEXT("Goal"), TEXT("DockRoom"), TEXT("Outside")};
        for (int32 Room = 0; Room < UE_ARRAY_COUNT(Shelves); ++Room)
            for (int32 Shadows = 0; Shadows < 2; ++Shadows)
                Shell[Room][Shadows].Mount(*Actor, *Root, Materials, Shadows != 0, Shelves[Room]);

        TMap<int32, UInstancedStaticMeshComponent*> Groups;
        for (const auto& Kit : Placements)
        {
            const auto& Asset = Assets[Kit.asset];
            if (bTodayCloset && !bTodayDry && IsNewClosetKit(Asset.unityName)) continue;
            const FTransform Placement(Rotation(Kit.forward, Kit.up), ToWorld(Kit.position), Axis(Kit.scale));
            const bool bStockDock = bTodayDry && Kit.section == static_cast<unsigned>(Source::Section::DockRoom) &&
                FAnsiStringView(Asset.unityName) != "Kit_HandTruck_Cartons";
            if (bStockDock)
            {
                auto& Draw = Attach<UStaticMeshComponent>(*Actor, *Root, TEXT("SP5TodayDockKit"));
                Draw.SetMobility(EComponentMobility::Static);
                Draw.SetStaticMesh(Meshes[Kit.asset]);
                Draw.SetCastShadow(Kit.shadows);
                Draw.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Draw.SetCanEverAffectNavigation(false);
                Draw.SetRelativeTransform(Placement);
                Draw.RegisterComponent();
            }
            else
            {
                const int32 GroupKey = int32(Kit.asset) * 2 + int32(Kit.shadows);
                auto*& Group = Groups.FindOrAdd(GroupKey);
                if (!Group)
                {
                    Group = &Attach<UInstancedStaticMeshComponent>(*Actor, *Root, UTF8_TO_TCHAR(Asset.unityName));
                    Group->SetMobility(EComponentMobility::Static);
                    Group->SetStaticMesh(Meshes[Kit.asset]);
                    Group->SetCastShadow(Kit.shadows);
                    // The steel round the wire goes with it: a mesh is in the rays' scene whole or not at all.
                    if (FrontRoomsLumenShell::HasWire(*Meshes[Kit.asset])) Group->SetVisibleInRayTracing(false);
                    Group->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Group->SetCanEverAffectNavigation(false);
                }
                Group->AddInstance(Placement);
            }
            ++KitCount;
            if (Kit.sidecarCollision)
            {
                for (unsigned I = 0; I < Asset.colliderCount; ++I)
                {
                    const auto& Shape = Colliders[Asset.colliderStart + I];
                    AddCollider(*Actor, *Root, Placement.TransformPosition(ToWorld(Shape.centre)),
                        ToWorld(Shape.size) * Axis(Kit.scale), Placement.GetRotation(), TEXT("AuthorKitSolid"));
                    ++CollisionCount;
                }
            }
        }
        for (const auto& Item : Groups) Item.Value->RegisterComponent();
        if (TodayWedge)
        {
            // Source BuildHead: a nonblocking greybox shim under the open door.
            FDraw Wedge;
            Wedge.Box({-2.4f, .02f, 2.3f}, {.08f, .04f, .14f}, {0.f, 0.f, 1.f}, {0.f, 1.f, 0.f}, 0);
            Wedge.Mount(*Actor, *Root, {TodayWedge}, true, TEXT("SP5ClosetTodayWedge"));
        }

        for (const auto& Pose : Source::RelayWitnesses)
        {
            FrontRoomsStructuresWellRelayWitness::FParts Witness;
            if (!FrontRoomsStructuresWellRelayWitness::BuildStandIn(*Actor,*Root,ToWorld(Pose.feet),ToWorld(Pose.facing),Witness))
            {
                UE_LOG(LogTemp,Error,TEXT("SP5 could not mount its source Relay stand-in: %s"),*Witness.Error);
                Reset();
                return false;
            }
            CollisionCount += 2;
        }

        using ESign = FrontRoomsStructuresSP5SignHardware::EVariant;
        const ESign SignVariant = bTodayCloset ? ESign::Today : ESign::New;
        if (!FrontRoomsStructuresSP5SignHardware::Build(*Actor, *Root, SignVariant))
        {
            UE_LOG(LogTemp, Error, TEXT("SP5 could not mount the original sign panels and measurement hardware."));
            Reset();
            return false;
        }
        ++CollisionCount; // Only the thin wall placard board has source collision.
        if (!FrontRoomsStructuresSP5BladeInk::Mount(*Actor))
            UE_LOG(LogTemp, Warning, TEXT("SP5 could not load its source blade fonts or keyline asset."));
        if (!FrontRoomsStructuresSP5PlacardInk::Mount(*Actor, SignVariant))
            UE_LOG(LogTemp, Warning, TEXT("SP5 could not load its source placard fonts or rules."));

        auto& Pivot = Attach<USceneComponent>(*Actor, *Root, TEXT("GoalDoorHinge"));
        Pivot.SetMobility(EComponentMobility::Movable);
        Pivot.SetRelativeLocation(ToWorld(Source::GoalHinge));
        Pivot.RegisterComponent();
        Hinge = &Pivot;
        GoalCollision = &AddCollider(*Actor, Pivot, ToWorld(Source::GoalCentreInHinge), ToWorld(Source::GoalSize),
            FQuat::Identity, TEXT("GoalDoorUse"), true);
        if (bTodayDry)
        {
            FDraw Goal;
            for (const auto& Part : Today::GoalPrimitives)
                Goal.Box(Part.centre, Part.size, Source::Ahead, Source::Up, Part.material, true);
            Goal.Mount(*Actor, Pivot, Materials, true, TEXT("GoalDoorTodayPrimitive"), true);
        }
        else
        {
            auto MountedGoalKit = [&](unsigned AssetIndex, Vec3 Position, float Yaw)
            {
                auto& Part = Attach<UStaticMeshComponent>(*Actor, Pivot, UTF8_TO_TCHAR(Art::Assets[AssetIndex].unityName));
                Part.SetMobility(EComponentMobility::Movable);
                Part.SetRelativeLocationAndRotation(ToWorld(Position), FRotator(0., Yaw, 0.));
                Part.SetStaticMesh(Meshes[AssetIndex]);
                Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Part.SetCanEverAffectNavigation(false);
                Part.RegisterComponent();
                ++KitCount;
            };
            MountedGoalKit(Art::GoalLeafAsset, {}, Source::GoalLeafYaw);
            MountedGoalKit(Art::GoalCrossbarAsset, Source::GoalBarInHinge, Source::GoalBarYaw);
            FDraw Lite;
            Lite.Box(Source::GoalLiteInHinge, Source::GoalLiteSize, Source::Ahead, Source::Up, 0);
            TArray<UMaterialInterface*> LiteMaterial{Materials[Art::GoalLiteSurface]};
            Lite.Mount(*Actor, Pivot, LiteMaterial, true, TEXT("GoalDoorAuthoredLite"), true);
        }

        if (bAuthoredLights && !Lamps.Build(*Actor,*Root,FirstShadowOrdinal))
        {
            UE_LOG(LogTemp,Error,TEXT("%s"),*Lamps.Error());
            Reset();
            return false;
        }

        UE_LOG(LogTemp, Display, TEXT("SP5 %s mounted %d authored kit instances and %d static collision bodies"),
            bTodayDry ? TEXT("TODAY") : TEXT("NEW"), KitCount, CollisionCount);
        return true;
    }

    void FScene::Tick(float LongitudinalMetres,float DeltaSeconds,const FVector& Eye,bool bGameModes)
    {
        State.Tick(LongitudinalMetres,IsBuilt());
        using FrontRoomsRoomAmbient::ESet;
        if (const auto* Actor=Owner.Get())
            FrontRoomsRoomAmbient::Want(Actor->GetWorld(),State.Tripped()?ESet::RunTripped:ESet::Run);
        Lamps.Tick(State,DeltaSeconds,Eye,FrontRoomsProceduralLighting::GetReduceFlashing(),bGameModes);
    }

    void FScene::Reset()
    {
        Lamps.Reset();
        if (auto* Actor = Owner.Get()) Actor->Destroy();
        Owner.Reset();
        Hinge.Reset();
        GoalCollision.Reset();
        KitCount = 0;
        CollisionCount = 0;
        State = Source::State{};
    }

    void FScene::Restore(const Source::State& Previous)
    {
        State = Previous;
        if (auto* Pivot = Hinge.Get()) Pivot->SetRelativeRotation(FRotator(0., State.DoorYaw(), 0.));
    }

    bool FScene::HitsGoal(const AActor& Pawn, const FVector& Eye, const FVector& Forward) const
    {
        if (!GoalCollision.IsValid() || !Pawn.GetWorld()) return false;
        FHitResult Hit;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontRoomsSP5Goal), false, &Pawn);
        return Pawn.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Forward.GetSafeNormal() * (Source::UseReach * 100.f),
            ECC_Visibility, Params) && Hit.GetComponent() == GoalCollision.Get();
    }

    Source::GoalPrompt FScene::Describe(const AActor& Pawn, const FVector& Eye, const FVector& Forward) const
    {
        return State.Describe(HitsGoal(Pawn, Eye, Forward));
    }

    bool FScene::Use(const AActor& Pawn, const FVector& Eye, const FVector& Forward)
    {
        if (!Hinge.IsValid() || !State.Use(HitsGoal(Pawn, Eye, Forward))) return false;
        Hinge->SetRelativeRotation(FRotator(0., State.DoorYaw(), 0.));
        return true;
    }

    const UBoxComponent* FScene::GetGoalCollision() const { return GoalCollision.Get(); }
}
