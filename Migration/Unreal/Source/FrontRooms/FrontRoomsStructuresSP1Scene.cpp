#include "FrontRoomsStructuresSP1Scene.h"

#include "FrontRoomsLumenShell.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsPoolLook.h"
#include "FrontRoomsRoomAmbient.h"
#include "FrontRoomsStructuresSP1WallBoxes.h"

#include "FrontRoomsStructuresSP3Flight.hpp"
#include "FrontRoomsStructuresSP1Tower.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsStructuresWellRelayWitness.h"
#include "FrontRoomsLampLensMaterial.h"
#include "../../../UnrealCore/FrontRoomsSP1Flume.hpp"
#include "../../../UnrealCore/FrontRoomsSP1GuardStations.hpp"
#include "../../../UnrealCore/FrontRoomsSP1Night.hpp"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsStructuresSP1
{
    FVector ToWorld(Source::Vec3 Local) { return FVector(Local.z, Local.x, Local.y) * 100.; }
    Source::Vec3 ToLocal(const FVector& World)
    {
        return {static_cast<float>(World.Y * .01), static_cast<float>(World.Z * .01), static_cast<float>(World.X * .01)};
    }
    FRotator View(float Yaw, float DownPitch) { return FRotator(-DownPitch, Yaw, 0.); }

    namespace
    {
        using namespace UE::Geometry;
        using Source::Vec3;
        namespace Night = frontrooms::migration::sp1_night;
        using FrontRoomsPhotometry::CandelaPerUnityIntensity;
        const FName HallLightTag(TEXT("SP1NightHallEmitter"));
        namespace GuardStations = frontrooms::migration::sp1_guard_stations;
        constexpr Vec3 Up{0.f, 1.f, 0.f};
        using Source::Upper;
        constexpr float Lid = 8.7f;
        using Source::UpperLid;
        constexpr float LidSlab = .16f;
        constexpr float GuardHeight = 1.07f;
        constexpr float SlabThick = .20f;

        UMaterialInterface* LoadSurface(const FString& SourceName)
        {
            const FString Name = TEXT("M_") + SourceName;
            const FString Asset = TEXT("/Game/FrontRooms/UnityImported/Materials/") + Name + TEXT(".") + Name;
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Asset));
        }

        template<class T>
        T& Attach(AActor& Owner, USceneComponent& Root, const TCHAR* Name)
        {
            T* Component = NewObject<T>(&Owner, MakeUniqueObjectName(&Owner, T::StaticClass(), FName(Name)), RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Root);
            return *Component;
        }

        FDynamicMesh3 ConvertFlume(const Source::FlumeMesh& Input, FBox& Bounds)
        {
            FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            auto& Attr = *Mesh.Attributes();
            Attr.EnableMaterialID();
            auto& UVs = *Attr.PrimaryUV();
            auto& Normals = *Attr.PrimaryNormals();
            for (const auto& Vertex : Input.vertices)
            {
                const auto  Position = ToWorld(Vertex.position);
                Mesh.AppendVertex(Position);
                Bounds += Position;
                UVs.AppendElement(FVector2f(Vertex.metreUv.x, Vertex.metreUv.y));
                Normals.AppendElement(FVector3f(Vertex.normal.z, Vertex.normal.x, Vertex.normal.y));
            }
            for (int32 Slot = 0; Slot < static_cast<int32>(Input.indices.size()); ++Slot)
            {
                const auto& FaceIndices = Input.indices[Slot];
                for (size_t I = 0; I < FaceIndices.size(); I += 3)
                {
                    // The local axis permutation keeps the geometric cross. UE front faces reverse the source ordering.
                    const FIndex3i Face(FaceIndices[I], FaceIndices[I + 2], FaceIndices[I + 1]);
                    const int32 NewFace = Mesh.AppendTriangle(Face.A, Face.B, Face.C);
                    if (NewFace < 0) continue;
                    UVs.SetTriangle(NewFace, Face);
                    Normals.SetTriangle(NewFace, Face);
                    Attr.GetMaterialID()->SetScalarValue(NewFace, Slot);
                }
            }
            return Mesh;
        }

        int32 SourceSlot(const UMaterialInterface* Material)
        {
            if (!Material) return INDEX_NONE;
            const FString Name = Material->GetName();
            if (Name == TEXT("M_Prop_SlideLensRed")) return 0;
            if (Name == TEXT("M_Prop_SlideLensGreen")) return 1;
            return INDEX_NONE;
        }

        UStaticMesh* LoadSlideKit(const TCHAR* SourceName, int32 Lod)
        {
            const FString Name = FString::Printf(TEXT("%s_%s_LOD%d"), SourceName, SourceName, Lod);
            const FString Asset = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), SourceName, *Name, *Name);
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *Asset));
        }

        struct FRoomBuilder
        {
            AActor& Owner;
            USceneComponent& Root;
            TArray<UMaterialInterface*> Mats;
            FDynamicMesh3 Visible, WalkTop;

            explicit FRoomBuilder(AActor& InOwner, USceneComponent& InRoot) : Owner(InOwner), Root(InRoot)
            {
                Visible.EnableAttributes();
                Visible.Attributes()->EnableMaterialID();
            }

            void Face(Vec3 A, Vec3 B, Vec3 C, Vec3 D, Vec3 N, int32 Slot, bool bOnlyWalk = false)
            {
                if (Source::Dot(Source::Cross(B - A, C - A), N) < 0.f) Swap(B, D);
                FDynamicMesh3& Mesh = bOnlyWalk ? WalkTop : Visible;
                const Vec3 Side = FMath::Abs(N.y) < .9f ? Source::Normalize(Source::Cross(Up, N)) : Vec3{1.f, 0.f, 0.f};
                const Vec3 Height = FMath::Abs(N.y) < .9f ? Up : Vec3{0.f, 0.f, 1.f};
                const auto Origin = ToLocal(SourceSite);
                FIndex4i Verts, Texels, Directions;
                const Vec3 P[] = {A, B, C, D};
                for (int32 I = 0; I < 4; ++I)
                {
                    Verts[I] = Mesh.AppendVertex(ToWorld(P[I]));
                    if (bOnlyWalk) continue;
                    auto& Attr = *Mesh.Attributes();
                    const Vec3 Q = P[I] + Origin;
                    Texels[I] = Attr.PrimaryUV()->AppendElement(FVector2f(Source::Dot(Q, Side), Source::Dot(Q, Height)));
                    Directions[I] = Attr.PrimaryNormals()->AppendElement(FVector3f(N.z, N.x, N.y));
                }
                for (const FIndex3i Tri : {FIndex3i(0, 2, 1), FIndex3i(0, 3, 2)})
                {
                    const int32 Id = Mesh.AppendTriangle(Verts[Tri.A], Verts[Tri.B], Verts[Tri.C]);
                    if (Id < 0 || bOnlyWalk) continue;
                    auto& Attr = *Mesh.Attributes();
                    Attr.PrimaryUV()->SetTriangle(Id, {Texels[Tri.A], Texels[Tri.B], Texels[Tri.C]});
                    Attr.PrimaryNormals()->SetTriangle(Id, {Directions[Tri.A], Directions[Tri.B], Directions[Tri.C]});
                    Attr.GetMaterialID()->SetScalarValue(Id, Slot);
                }
            }

            UBoxComponent* Collider(Vec3 Centre, Vec3 Extent, FRotator Rotation = FRotator::ZeroRotator,
                const TCHAR* Name = TEXT("SP1Solid"), bool bEnabled = true)
            {
                auto& Body = Attach<UBoxComponent>(Owner, Root, Name);
                Body.SetBoxExtent(ToWorld(Extent), false);
                Body.SetRelativeLocationAndRotation(ToWorld(Centre), Rotation);
                Body.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
                if (!bEnabled) Body.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Body.SetGenerateOverlapEvents(false);
                Body.RegisterComponent();
                return &Body;
            }

            void RenderBox(Vec3 Centre, Vec3 Extent, Vec3 S, Vec3 T, Vec3 N, int32 Slot)
            {
                if (Slot < 0) return;
                const auto X = S * Extent.x;
                const auto Y = N * Extent.y;
                const auto Z = T * Extent.z;
                const int32 WallSlot = Slot == 0 ? 1 : Slot;
                Face(Centre - X + Y - Z, Centre - X + Y + Z, Centre + X + Y + Z, Centre + X + Y - Z, N, Slot);
                Face(Centre - X - Y - Z, Centre - X - Y + Z, Centre + X - Y + Z, Centre + X - Y - Z, -N, Slot);
                Face(Centre + X - Y - Z, Centre + X - Y + Z, Centre + X + Y + Z, Centre + X + Y - Z, S, WallSlot);
                Face(Centre - X - Y - Z, Centre - X - Y + Z, Centre - X + Y + Z, Centre - X + Y - Z, -S, WallSlot);
                Face(Centre - X - Y + Z, Centre + X - Y + Z, Centre + X + Y + Z, Centre - X + Y + Z, T, WallSlot);
                Face(Centre - X - Y - Z, Centre + X - Y - Z, Centre + X + Y - Z, Centre - X + Y - Z, -T, WallSlot);
            }

            void Box(float X0, float Y0, float Z0, float X1, float Y1, float Z1, int32 Slot = 0, bool bSolid = true)
            {
                const Vec3 Lo{X0, Y0, Z0}, Hi{X1, Y1, Z1};
                const auto Centre = (Lo + Hi) * .5f;
                const auto Extent = (Hi - Lo) * .5f;
                RenderBox(Centre, Extent, {1.f, 0.f, 0.f}, {0.f, 0.f, 1.f}, Up, Slot);
                if (bSolid) Collider(Centre, Extent);
            }

            void Slab(float X0, float Z0, float X1, float Z1, float Top, float Thick, int32 Slot = 0, bool bSolid = true)
            {
                Box(X0, Top - Thick, Z0, X1, Top, Z1, Slot, bSolid);
            }

            UBoxComponent* Prism(Vec3 A, Vec3 B, float Floor, float Ceiling, float Width,
                int32 Slot = 1, bool bSolid = true, const TCHAR* Name = TEXT("SP1Solid"))
            {
                B.y = A.y = 0.f;
                const float Len = Source::Magnitude(B - A);
                if (Len < 1e-4f || Ceiling - Floor < 1e-4f) return nullptr;
                const Vec3 T = (B - A) / Len;
                const Vec3 Side{T.z, 0.f, -T.x};
                const auto Centre = (A + B) * .5f + Up * ((Floor + Ceiling) * .5f);
                const Vec3 Extent{Width * .5f, (Ceiling - Floor) * .5f, Len * .5f};
                RenderBox(Centre, Extent, Side, T, Up, Slot);
                return bSolid ? Collider(Centre, Extent, ToWorld(T).Rotation(), Name) : nullptr;
            }

            struct FOpening { float From, To, Sill, Top; bool bRound = false; };

            void Wall(Vec3 A, Vec3 B, float Floor, float Top, float Width, int32 Slot, std::initializer_list<FOpening> Openings = {})
            {
                struct FCut { FOpening Opening; float Head; };
                const float Length = Source::Magnitude(B - A);
                const Vec3 T = (B - A) / Length;
                TArray<FCut, TInlineAllocator<4>> Cuts;
                TArray<float, TInlineAllocator<10>> Along{0.f, Length};
                for (const auto& O : Openings)
                {
                    FOpening Clamped = O;
                    Clamped.From = FMath::Max(O.From, 0.f);
                    Clamped.To = FMath::Min(O.To, Length);
                    if (Clamped.To - Clamped.From < 1e-3f) continue;
                    float Head = O.bRound ? Top : O.Top;
                    if (O.bRound)
                        for (const auto& Next : Openings)
                            if (Next.To > O.From + 1e-3f && Next.From < O.To - 1e-3f && Next.Sill > O.Top - 1e-3f)
                                Head = FMath::Min(Head, FMath::Max(O.Top, Next.Sill));
                    Along.Add(Clamped.From);
                    Along.Add(Clamped.To);
                    Cuts.Add({Clamped, Head});
                }
                Along.Sort();
                for (int32 I = 0; I + 1 < Along.Num(); ++I)
                {
                    const float X0 = Along[I], X1 = Along[I + 1];
                    if (X1 - X0 < 1e-4f) continue;
                    const auto Begin = A + T * X0;
                    const auto End = A + T * X1;
                    const float Mid = (X0 + X1) * .5f;
                    TArray<FVector2f, TInlineAllocator<4>> Intervals;
                    for (const auto& C : Cuts)
                        if (Mid >= C.Opening.From && Mid <= C.Opening.To)
                            Intervals.Add({FMath::Max(Floor, C.Opening.Sill), FMath::Min(Top, C.Head)});
                    Intervals.Sort([](const FVector2f& U, const FVector2f& V) { return U.X < V.X; });
                    float At = Floor;
                    for (const auto& Interval : Intervals)
                    {
                        if (Interval.Y <= Interval.X + 1e-4f) continue;
                        if (Interval.X > At + 1e-3f) Prism(Begin, End, At, Interval.X, Width, Slot);
                        At = FMath::Max(At, Interval.Y);
                    }
                    if (At < Top - 1e-3f) Prism(Begin, End, At, Top, Width, Slot);
                }

                for (const auto& C : Cuts)
                {
                    const auto& O = C.Opening;
                    if (!O.bRound || C.Head <= O.Top) continue;
                    const float R = (O.To - O.From) * .5f;
                    const float Mid = O.From + R;
                    const int32 Count = FMath::Clamp(FMath::CeilToInt(PI * R / .08f), 8, 64);
                    const Vec3 Side{T.z, 0.f, -T.x};
                    const auto Offset = Side * (Width * .5f);
                    for (int32 I = 0; I < Count; ++I)
                    {
                        const float P = O.From + (O.To - O.From) * I / Count;
                        const float Q = O.From + (O.To - O.From) * (I + 1) / Count;
                        const auto Arc = [&](float X) { return FMath::Min(C.Head, O.Top + FMath::Sqrt(FMath::Max(0.f, R * R - (X - Mid) * (X - Mid)))); };
                        const auto V = A + T * P;
                        const auto W = A + T * Q;
                        const float VP = Arc(P), WQ = Arc(Q);
                        const float Low = FMath::Max(VP, WQ);
                        if (C.Head - Low > 1e-3f) Prism(V, W, Low, C.Head, Width, INDEX_NONE);
                        if (VP >= C.Head - 1e-4f && WQ >= C.Head - 1e-4f) continue;
                        const auto a = V + Up * VP, b = W + Up * WQ;
                        const auto c = W + Up * C.Head, d = V + Up * C.Head;
                        Face(a + Offset, b + Offset, c + Offset, d + Offset, Side, Slot);
                        Face(a - Offset, b - Offset, c - Offset, d - Offset, -Side, Slot);
                        const Vec3 Centre = A + T * Mid + Up * O.Top;
                        const Vec3 Inward = Source::Normalize(Centre - (a + b) * .5f);
                        Face(a + Offset, b + Offset, b - Offset, a - Offset, Inward, Slot);
                    }
                }
            }

            void RoundHole()
            {
                // SlabRoundHole: separate 48-segment visible top/bottom and a walking collision top.
                for (int32 K = 0; K < 48; ++K)
                {
                    const float A = (360.f * K / 48) * Source::Deg2Rad;
                    const float B = (360.f * (K + 1) / 48) * Source::Deg2Rad;
                    const auto Polar = [](float Angle, bool bSquare)
                    {
                        const float X = FMath::Cos(Angle), Z = FMath::Sin(Angle);
                        const float R = bSquare ? 3.f / FMath::Max(FMath::Abs(X), FMath::Abs(Z)) : 1.8f;
                        return Source::TowerCentre + Vec3{X * R, 0.f, Z * R};
                    };
                    const auto IA = Polar(A, false), IB = Polar(B, false), OA = Polar(A, true), OB = Polar(B, true);
                    const auto Top = Up * Upper, Bottom = Up * Lid;
                    Face(IA + Top, IB + Top, OB + Top, OA + Top, Up, 0);
                    Face(IA + Bottom, IB + Bottom, OB + Bottom, OA + Bottom, -Up, 0);
                    Face(IA + Top, IB + Top, OB + Top, OA + Top, Up, 0, true);
                }
            }

            void Flight(Vec3 Foot, Vec3 Direction, float Width, int32 Risers, float Riser, bool bSolidBase)
            {
                constexpr float Step = .3f;
                const Vec3 S{Direction.z, 0.f, -Direction.x};
                for (int32 K = 1; K < Risers; ++K)
                {
                    const float Top = Foot.y + K * Riser;
                    const auto A = Foot + Direction * ((K - 1) * Step);
                    const auto B = Foot + Direction * (K * Step);
                    Prism(A, B, bSolidBase ? Foot.y : Top - Riser, Top, Width, 0, false);
                }
                using namespace frontrooms::migration::structures_sp3;
                const frontrooms::migration::structures_sp3::Flight Run{
                    {Foot.x * 100., Foot.y * 100., Foot.z * 100.}, {Direction.x, Direction.y, Direction.z},
                    Width * 100., Riser * 100., Step * 100., Risers};
                const auto FromPoint = [](Point P) { return Vec3{float(P.x * .01), float(P.y * .01), float(P.z * .01)}; };
                const auto Start = FromPoint(Run.RampStart());
                const auto End = FromPoint(Run.RampEnd());
                Prism(FromPoint(Run.TopRiserStart()), FromPoint(Run.TopRiserEnd()),
                    Foot.y + (Risers - 1) * Riser, End.y - .002f, Width, 0, false);
                const auto Mount = [&](Vec3 A, Vec3 B, float Thick, const TCHAR* Name, bool bCollision)
                {
                    const auto T = Source::Normalize(B - A);
                    auto Normal = Source::Cross(T, S);
                    if (Normal.y < 0.f) Normal = -Normal;
                    const auto Centre = (A + B) * .5f - Normal * (Thick * .5f);
                    const Vec3 Extents{Width * .5f - (bCollision ? 0.f : .002f), Thick * .5f, Source::Magnitude(B - A) * .5f};
                    if (bCollision)
                        Collider(Centre, Extents, FRotationMatrix::MakeFromXZ(ToWorld(T), ToWorld(Normal)).Rotator(), Name);
                    else RenderBox(Centre, Extents, S, T, Normal, 0);
                };
                if (!bSolidBase) Mount(Foot, End - Up * Riser, .15f, TEXT("SP1Waist"), false);
                Mount(Start, End, float(RampThickness * .01), TEXT("SP1FlightRamp"), true);
            }

            void Finish()
            {
                FrontRoomsLumenShell::Mount(Root, Visible, Mats, TEXT("SP1DistrictShell"), [](UFrontRoomsShellComponent& Skin)
                {
                    Skin.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
                });

                auto& Walk = Attach<UDynamicMeshComponent>(Owner, Root, TEXT("SP1UpperWalkTop"));
                Walk.SetVisibility(false);
                Walk.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
                Walk.SetComplexAsSimpleCollisionEnabled(true, false);
                Walk.SetMesh(MoveTemp(WalkTop));
                Walk.RegisterComponent();
                Walk.UpdateCollision(false);
            }
        };
        bool MountTodayGuardStations(FRoomBuilder& Room,UMaterialInterface& Screen,
            TArray<TWeakObjectPtr<UPrimitiveComponent>>& TodayUpper)
        {
            using GuardStations::TodayFinish;
            auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
            auto* Plain=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")));
            auto* Steel=LoadSurface(TEXT("Prop_StainlessSatin"));
            if (!Cube || !Plain || !Steel)
            {
                UE_LOG(LogTemp,Error,TEXT("SP1 TODAY guard station requires its stock cube, lit material and original stainless."));
                return false;
            }
            const auto Painted=[&](FLinearColor Color)
            {
                auto* Instance=UMaterialInstanceDynamic::Create(Plain,&Room.Owner);
                Instance->SetVectorParameterValue(TEXT("Color"),FrontRoomsLampLens::LinearPropertyBlockEmission(Color));
                Instance->SetScalarParameterValue(TEXT("Roughness"),.7f);
                return Instance;
            };
            UMaterialInterface* Finishes[]{Steel,Room.Mats[1],Painted({.72f,.70f,.63f}),&Screen,Painted({.93f,.93f,.90f})};
            for (const auto& Prop:GuardStations::TodayUpper)
            {
                auto* Material=Finishes[static_cast<int32>(Prop.finish)];
                const FString Name(UTF8_TO_TCHAR(Prop.name));
                UPrimitiveComponent* Draw=nullptr;
                if (Prop.finish==TodayFinish::Tile)
                {
                    // Keep the tiled shelf's original metre projection while the two source solids stay independent.
                    FRoomBuilder Shelf(Room.Owner,Room.Root);
                    Shelf.RenderBox(Prop.centre,Prop.size*.5f,{1,0,0},{0,0,1},Up,1);
                    auto& Skin=Attach<UDynamicMeshComponent>(Room.Owner,Room.Root,*Name);
                    Skin.ConfigureMaterialSet(TArray<UMaterialInterface*>{Material,Material});
                    Skin.SetMesh(MoveTemp(Shelf.Visible));
                    Draw=&Skin;
                }
                else
                {
                    auto& Box=Attach<UStaticMeshComponent>(Room.Owner,Room.Root,*Name);
                    Box.SetStaticMesh(Cube);
                    Box.SetRelativeLocation(ToWorld(Prop.centre));
                    Box.SetRelativeScale3D(ToWorld(Prop.size)*.01);
                    Box.SetMaterial(0,Material);
                    Draw=&Box;
                }
                Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Draw->SetCanEverAffectNavigation(false);
                Draw->SetVisibility(false);
                Draw->RegisterComponent();
                TodayUpper.Add(Draw);
            }
            return true;
        }

        bool MountGuardStations(FRoomBuilder& Room,TArray<TWeakObjectPtr<UPrimitiveComponent>>& NewUpper,
            TArray<TWeakObjectPtr<UPrimitiveComponent>>& TodayUpper)
        {
            auto* Screen=LoadSurface(TEXT("Prop_ScreenCRT_On"));
            if (!Screen)
            {
                UE_LOG(LogTemp, Error, TEXT("SP1 dispatcher requires its original static CRT still material."));
                return false;
            }
            for (int32 PropIndex=0;PropIndex<static_cast<int32>(GuardStations::Props.size());++PropIndex)
            {
                const auto& Kit=GuardStations::Props[PropIndex];
                const FString Name=UTF8_TO_TCHAR(Kit.kit);
                auto* Mesh=LoadSlideKit(*Name,0);
                if (!Mesh)
                {
                    UE_LOG(LogTemp, Error, TEXT("SP1 guard station kit is missing: %s."),*Name);
                    return false;
                }
                auto& Art=Attach<UStaticMeshComponent>(Room.Owner,Room.Root,*Name);
                Art.SetStaticMesh(Mesh);
                Art.SetRelativeLocationAndRotation(ToWorld(Kit.position),View(Kit.yaw,0.f));
                Art.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Art.SetCastShadow(Kit.shadow);
                Art.SetCanEverAffectNavigation(false);
                if (Kit.useScreenStill)
                {
                    int32 ScreenSlots=0;
                    for (int32 I=0;I<Art.GetNumMaterials();++I)
                    {
                        const auto* Material=Art.GetMaterial(I);
                        if (!Material || !Material->GetName().StartsWith(TEXT("M_Prop_ScreenCRT"))) continue;
                        Art.SetMaterial(I,Screen);
                        ++ScreenSlots;
                    }
                    if (ScreenSlots!=1)
                    {
                        UE_LOG(LogTemp, Error, TEXT("SP1 dispatcher requires one authored CRT screen slot."));
                        return false;
                    }
                }
                Art.RegisterComponent();
                if (PropIndex<GuardStations::UpperPropCount) NewUpper.Add(&Art);
            }
            if (!MountTodayGuardStations(Room,*Screen,TodayUpper)) return false;
            for (const auto& Body:GuardStations::UpperBodies)
                Room.Collider(Body.centre,Body.size*.5f,FRotator::ZeroRotator,TEXT("SP1GuardStationSolid"));

            FrontRoomsStructuresWellRelayWitness::FParts Relay;
            if (!FrontRoomsStructuresWellRelayWitness::BuildStandIn(Room.Owner,Room.Root,
                ToWorld(GuardStations::RelayFeet),ToWorld(GuardStations::RelayFacingPoint),Relay))
            {
                UE_LOG(LogTemp, Error, TEXT("SP1 lower hall Relay stand-in: %s"),*Relay.Error);
                return false;
            }
            return true;
        }
    }

    bool FScene::Build(UWorld& World, const Source::Path& Path)
    {
        Reset();
        TArray<UMaterialInterface*> Palette;
        for (const auto Name : Source::FlumeMaterialNames)
        {
            const FString Label = UTF8_TO_TCHAR(Name.data());
            UMaterialInterface* Material = LoadSurface(Label);
            if (!Material)
            {
                UE_LOG(LogTemp, Error, TEXT("SP1 cannot find authored flume material %s."), *Label);
                return false;
            }
            Palette.Add(Material);
        }

        auto* Deck = LoadSurface(TEXT("Prop_PoolTile_Deck"));
        auto* Field = LoadSurface(TEXT("Prop_PoolTile_FieldMesh"));
        auto* Block = LoadSurface(TEXT("Stair_Block"));
        if (!Deck || !Field || !Block) return false;
        auto* Owner = World.SpawnActor<AActor>();
        if (!Owner) return false;
        Site = Owner;
        auto* Root = NewObject<USceneComponent>(Owner, TEXT("SP1SlideDistrict"), RF_Transient);
        Root->SetMobility(EComponentMobility::Static);
        Owner->AddInstanceComponent(Root);
        Owner->SetRootComponent(Root);
        Root->RegisterComponent();
        const auto Tower = Source::TowerCentre;
        const FrontRoomsPoolLook::FRoom Looks[] = {
            {-10.5, 0., 10.5, 21., 0., Lid},
            {-10.5, 0., 4.5, 6., Upper, UpperLid},
            {4.5, 0., 10.5, 3., Upper, UpperLid},
            {Tower.x - 1.8, Tower.z - 1.8, Tower.x + 1.8, Tower.z + 1.8, 0., UpperLid},
            {10.5, 0., 13.5, 9., 0., UpperLid},
            {-19.5, 0., -10.5, 21., -.15, 6.6},
            {-19.5, 21., -4.5, 30., 0., 4.5},
        };
        for (const auto& Look : Looks) FrontRoomsPoolLook::Hang(*Owner, *Root, FrontRoomsGrade::EZone::PoolLevel, Look);
        FrontRoomsRoomAmbient::Want(&World, FrontRoomsRoomAmbient::ESet::DisplayPool);
        FRoomBuilder Room(*Owner, *Root);
        Room.Mats = {Deck, Field, Block};

        // BuildHall and BuildUpper. Preserve the walkable west deck, curved crossing aperture,
        // upper slot and door openings (including the two independent levels of the B3 entrance).
        Room.Slab(-10.5f, 0.f, 10.5f, 12.f, 0.f, .3f);
        Room.Slab(-10.5f, 12.f, -1.5f, 14.53f, 0.f, .3f, 0, false);
        Room.Slab(-10.5f, 15.47f, -1.5f, 18.f, 0.f, .3f, 0, false);
        Room.Slab(-10.5f, 14.53f, -4.62f, 15.47f, 0.f, .3f, 0, false);
        Room.Slab(-4.62f, 14.53f, -1.5f, 15.47f, -.015f, .285f, 0, false);
        Room.Slab(-10.5f, 12.f, -1.5f, 18.f, 0.f, .3f, INDEX_NONE);
        Room.Slab(7.5f, 12.f, 10.5f, 18.f, 0.f, .3f);
        Room.Slab(-10.5f, 18.f, 10.5f, 21.f, 0.f, .3f);
        Room.Wall({-10.5f, 0.f, -.15f}, {-10.5f, 0.f, 21.15f}, -.15f, Upper, .3f, 1,
            {{8.25f, 10.05f, 4.40f, 6.20f}, {12.45f, 14.85f, 1.07f, 3.6f, true}});
        Room.Wall({-10.5f, 0.f, 21.f}, {10.5f, 0.f, 21.f}, 0.f, Upper, .3f, 1,
            {{2.1f, 3.9f, .65f, 2.45f}});
        Room.Wall({-10.65f, 0.f, 0.f}, {13.65f, 0.f, 0.f}, 0.f, UpperLid + LidSlab, .3f, 1);
        Room.Wall({10.5f, 0.f, 0.f}, {10.5f, 0.f, 3.f}, 0.f, UpperLid + LidSlab, .3f, 1,
            {{.6f, 2.4f, 0.f, 2.1f, true}, {.6f, 2.4f, Upper, Upper + 2.2f}});
        Room.Wall({10.5f, 0.f, 3.f}, {10.5f, 0.f, 21.15f}, 0.f, Upper, .3f, 1);
        Room.RoundHole();
        if (!FrontRoomsStructuresSP1Tower::Mount(*Owner,*Root))
        {
            Reset();
            return false;
        }
        Room.Slab(-4.5f, 0.f, 10.5f, 1.8f, Upper, .3f);
        Room.Slab(-4.5f, 4.2f, 10.5f, 6.f, Upper, .3f);
        Room.Slab(1.5f, 1.8f, 10.5f, 4.2f, Upper, .3f);
        Room.Slab(-10.5f, 6.f, 10.5f, 21.f, Upper, .3f);
        Room.Box(4.6f, 0.f, 9.9f, 5.4f, .9f, 10.7f);
        Room.Wall({-10.5f, 0.f, 0.f}, {-10.5f, 0.f, 6.08f}, Upper, UpperLid + LidSlab, .3f, 1);
        Room.Wall({-10.5f, 0.f, 6.f}, {4.58f, 0.f, 6.f}, Upper, UpperLid + LidSlab, .16f, 1);
        Room.Wall({4.5f, 0.f, 0.f}, {4.5f, 0.f, 6.f}, Upper, UpperLid + LidSlab, .16f, 1,
            {{1.f, 2.f, Upper, Upper + 2.1f}});
        Room.Wall({4.5f, 0.f, 3.f}, {10.5f, 0.f, 3.f}, Upper, UpperLid + LidSlab, .16f, 1);
        Room.Box(-10.5f, UpperLid, 0.f, 4.5f, UpperLid + LidSlab, 6.f);
        Room.Box(4.5f, UpperLid, 0.f, 10.5f, UpperLid + LidSlab, 3.f);
        Room.Prism({-4.5f, 0.f, 1.7f}, {1.5f, 0.f, 1.7f}, Upper, Upper + 1.07f, .2f);
        Room.Prism({-4.5f, 0.f, 4.3f}, {1.5f, 0.f, 4.3f}, Upper, Upper + 1.07f, .2f);
        Room.Prism({1.6f, 0.f, 1.6f}, {1.6f, 0.f, 4.4f}, Upper, Upper + 1.07f, .2f);
        if (!MountGuardStations(Room,NewUpper,TodayUpper))
        {
            Reset();
            return false;
        }

        // The pool floor, rim walls, source coping colliders and the exact egress ramp.
        Room.Slab(-1.5f, 12.f, 7.5f, 18.f, -.95f, .25f);
        Room.Box(-1.7f, -1.2f, 11.8f, -1.5f, -.3f, 18.2f, 1);
        Room.Box(7.5f, -1.2f, 11.8f, 7.7f, -.3f, 18.2f, 1);
        Room.Box(-1.5f, -1.2f, 11.8f, 7.5f, -.3f, 12.f, 1);
        Room.Box(-1.5f, -1.2f, 18.f, 7.5f, -.3f, 18.2f, 1);
        const auto CopingCollider = [&Room](Vec3 A, Vec3 B) { Room.Prism(A, B, -.08f, .03f, .32f, INDEX_NONE); };
        CopingCollider({-1.5f, 0.f, 12.f}, {4.5f, 0.f, 12.f});
        CopingCollider({-1.5f, 0.f, 18.f}, {7.5f, 0.f, 18.f});
        CopingCollider({-1.5f, 0.f, 12.f}, {-1.5f, 0.f, 14.4f});
        CopingCollider({-1.5f, 0.f, 15.6f}, {-1.5f, 0.f, 18.f});
        CopingCollider({7.5f, 0.f, 12.f}, {7.5f, 0.f, 18.f});
        Room.Flight({6.f, -.95f, 13.5f}, {0.f, 0.f, -1.f}, 3.f, 6, .158f, true);
        Room.Prism({4.5f, 0.f, 12.f}, {4.5f, 0.f, 13.5f}, -.95f, 0.f, .15f);

        if (!FrontRoomsStructuresSP1EastCourt::Mount(*Owner,*Root))
        {
            Reset();
            return false;
        }

        // BuildCore/CoreB3. Preserve the two switchbacks from deck to +9 m.
        Room.Slab(10.5f, 0.f, 13.5f, 9.f, 0.f, .3f);
        Room.Wall({13.5f, 0.f, -.15f}, {13.5f, 0.f, 9.15f}, 0.f, UpperLid + LidSlab, .3f, 1);
        Room.Wall({10.5f, 0.f, 9.f}, {13.5f, 0.f, 9.f}, 0.f, UpperLid + LidSlab, .3f, 1);
        Room.Box(10.5f, UpperLid, 0.f, 13.5f, UpperLid + LidSlab, 9.f);
        constexpr float X0 = 10.66f, X1 = 13.34f, XM = (X0 + X1) * .5f;
        constexpr float Near = .15f, Far = 8.85f, FootZ = Near + 2.77f;
        constexpr float W = (X1 - X0) * .5f - .05f, FarZ = FootZ + 14 * .3f;
        for (int32 Storey = 0; Storey < 2; ++Storey)
        {
            const float Lo = 4.5f * Storey, Hi = Lo + 4.5f, Half = Lo + 2.25f;
            Room.Flight({(X0 + XM) * .5f, Lo, FootZ}, {0.f, 0.f, 1.f}, W, 15, .15f, false);
            Room.Slab(X0, FarZ, X1, Far, Half, SlabThick);
            Room.Flight({(XM + X1) * .5f, Half, FarZ}, {0.f, 0.f, -1.f}, W, 15, .15f, false);
            Room.Prism({XM, 0.f, FootZ}, {XM, 0.f, FarZ}, Lo, Storey == 1 ? Hi + GuardHeight : Hi - SlabThick, .1f);
            Room.Slab(X0, Near, X1, FootZ, Hi, SlabThick);
            if (Storey == 1) Room.Prism({X0, 0.f, FootZ}, {XM, 0.f, FootZ}, Hi, Hi + GuardHeight, .05f, INDEX_NONE);
        }

        // The crossing room and service void are actual swept-path traversal enclosures.
        Room.Slab(-19.5f, 0.f, -10.5f, 21.f, -.15f, .25f);
        Room.Box(-19.5f, 6.6f, 0.f, -10.5f, 6.76f, 21.f);
        Room.Wall({-19.5f, 0.f, -.15f}, {-19.5f, 0.f, 21.15f}, -.15f, 6.76f, .3f, 1);
        Room.Wall({-19.5f, 0.f, 0.f}, {-10.5f, 0.f, 0.f}, -.15f, 6.76f, .3f, 1);
        Room.Wall({-19.5f, 0.f, 21.f}, {-10.5f, 0.f, 21.f}, -.15f, 6.76f, .3f, 1,
            {{2.1f, 3.9f, 2.60f, 4.40f}});
        Room.Slab(-19.5f, 21.f, -4.5f, 30.f, 0.f, .3f, 2);
        Room.Box(-19.5f, 4.5f, 21.f, -4.5f, 4.66f, 30.f, 2);
        Room.Wall({-19.5f, 0.f, 30.f}, {-4.5f, 0.f, 30.f}, 0.f, 4.66f, .3f, 2);
        Room.Wall({-19.5f, 0.f, 21.f}, {-19.5f, 0.f, 30.15f}, 0.f, 4.66f, .3f, 2);
        Room.Wall({-4.5f, 0.f, 21.f}, {-4.5f, 0.f, 30.15f}, 0.f, 4.66f, .3f, 2);

        // BuildTub. The bar, chain and signal are authored FBX with the original visual anchors.
        // Only the actual slot blocker and conditional Relay blockers collide.
        using namespace Source;
        Room.Box(TubX0, Upper, TubZ0, TubX1, TubSeat, TubZ1);
        Room.Box(TubX0, Upper, TubZ1, TubX1 - .3f, Upper + .15f, TubZ1 + .3f);
        Room.Box(TubX0, Upper, TubZ0 - .2f, TubX1, TubSeat + 1.15f, TubZ0);
        Room.Box(TubX1 - .3f, Upper, TubZ1, TubX1, TubSeat + 1.15f, TubZ1 + .2f);
        Room.Collider({TubX1 + .05f, TubSeat + .9f, (TubZ0 + TubZ1) * .5f}, {.05f, .9f, (TubZ1 - TubZ0) * .5f},
            FRotator::ZeroRotator, TEXT("SP1TubGate"));
        const auto BlockRelay = [&](Vec3 Lo, Vec3 Hi)
        {
            RelayBlockers.Add(Room.Collider((Lo + Hi) * .5f, (Hi - Lo) * .5f, FRotator::ZeroRotator, TEXT("SP1RelayBlocker"), false));
        };
        BlockRelay({TubX0 - .1f, Upper, TubZ0}, {TubX1, Upper + 2.4f, TubZ1 + .6f});
        BlockRelay(TowerCentre + Vec3{.7f, 0.f, .7f}, TowerCentre + Vec3{2.2f, 2.8f, 2.2f});
        BlockRelay(TowerCentre + Vec3{-.5f, Upper - .3f, .3f}, TowerCentre + Vec3{2.f, Upper + 2.4f, 2.1f});
        struct FKit { const TCHAR* Name; Vec3 Position; float Yaw; };
        const FKit Kits[] = {
            {TEXT("Kit_SlideCrossbar"), {TubX1 - .15f, TubSeat + 1.f, (TubZ0 + TubZ1) * .5f}, 90.f},
            {TEXT("Kit_SlideChain"), {-5.4f, TubSeat + .58f, TubZ1 + .1f}, 0.f},
            {TEXT("Kit_SlideTrafficLight"), {TubX1 - .15f, TubSeat + 1.15f, TubZ1 + .1f}, 90.f},
        };
        const FName Emission(SignalEmission);
        for (const auto& Kit : Kits)
        {
            UStaticMesh* Mesh = LoadSlideKit(Kit.Name, 0);
            if (!Mesh)
            {
                UE_LOG(LogTemp, Error, TEXT("SP1 authored %s mesh is missing."), Kit.Name);
                Reset();
                return false;
            }
            auto& Art = Attach<UStaticMeshComponent>(*Owner, *Root, Kit.Name);
            Art.SetStaticMesh(Mesh);
            Art.SetRelativeLocationAndRotation(ToWorld(Kit.Position), View(Kit.Yaw, 0.f));
            Art.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            for (int32 Slot = 0; Slot < Art.GetNumMaterials(); ++Slot)
            {
                auto* Material = Art.GetMaterial(Slot);
                const int32 Lamp = SourceSlot(Material);
                if (Lamp == INDEX_NONE) continue;
                const FString Signal = Material->GetName() + TEXT("_SP1Signal");
                const FString PathName = SignalFolder + Signal + TEXT(".") + Signal;
                UMaterialInterface* Graph = FrontRoomsSurfaceBinding::PrepareForDraw(
                    LoadObject<UMaterialInterface>(nullptr, *PathName, nullptr, LOAD_NoWarn | LOAD_Quiet));
                FLinearColor Default;
                if (!Graph || !Graph->GetVectorParameterValue(FMaterialParameterInfo(Emission), Default))
                {
                    UE_LOG(LogTemp, Error, TEXT("SP1 signal %s needs its authored instance material. Run the SP1 map commandlet."), *Signal);
                    Reset();
                    return false;
                }
                auto* Lens = Art.CreateDynamicMaterialInstance(Slot, Graph);
                (Lamp == 0 ? RedLenses : GreenLenses).Add(Lens);
            }
            Art.RegisterComponent();
        }

        if (RedLenses.IsEmpty() || GreenLenses.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("SP1 signal did not contain both authored lens slots."));
            Reset();
            return false;
        }

        if (!FrontRoomsStructuresSP1Spine::Mount(*Owner,*Root))
        {
            Reset();
            return false;
        }
        for (const auto& B : LowColliders(Path))
            LowBoxes.Add(Room.Prism(B.from, B.to, B.floor, B.top, B.thickness, INDEX_NONE, true, TEXT("SP1LowFlume")));
        Room.Finish();

        if (!WallBoxes.Mount(*Owner, *Root, TodayUpper, NewUpper))
        {
            UE_LOG(LogTemp, Error, TEXT("SP1 requires the two original wall-box appearances and the authored imported materials."));
            Reset();
            return false;
        }

        // Source emitter requests in BuildLamps, in the same native candela convention used by gallery SP3.
        // P1-A lamp/ceiling kit fitting, bounce pairing, temperament and CCT/exposure are a subsequent optical slice.
        const auto Spot = [&](Vec3 Position, Vec3 Direction, float Inner, float Outer, float Intensity, float Range, FLinearColor Typed) -> UFrontRoomsPanelLightComponent&
        {
            auto& Light = Attach<UFrontRoomsPanelLightComponent>(*Owner, *Root, TEXT("SP1SourceEmitter"));
            Light.SetRelativeLocationAndRotation(ToWorld(Position), ToWorld(Direction).Rotation());
            Light.SetInnerConeAngle(Inner);
            Light.SetOuterConeAngle(Outer);
            Light.SetAttenuationRadius(Range * 100.f);
            Light.SetIntensityUnits(ELightUnits::Candelas);
            Light.SetIntensity(Intensity * CandelaPerUnityIntensity);
            Light.SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(Typed));
            Light.SetCastShadows(false);
            Light.RegisterComponent();
            return Light;
        };
        int32 WallIndex = 0;
        const auto Wash = [&](Vec3 Position, Vec3 Outward, float Intensity, float Range)
        {
            auto& Light = Spot(Position + Outward * .14f, Up, 35.f, 55.f, Intensity, Range, FLinearColor(.9f, .97f, 1.f));
            if (WallIndex < Night::HallWallCount) Light.ComponentTags.Add(HallLightTag);
            WallBoxes.BindSpot(WallIndex++, Light);
            FrontRoomsPanelLight::Follow(Light);
        };
        const auto Fill = [&](float X, float H, float Z, float Intensity, float Range) -> auto&
        {
            return Spot({X, H, Z}, -Up, 55.f, 75.f, Intensity, Range, FLinearColor(.92f, .98f, 1.f));
        };
        // Under a lid without wall boxes the source hangs a small flush lamp.
        const auto Down = [&](float X, float H, float Z, float Intensity, float Range)
        {
            Fill(X, H, Z, Intensity, Range).SetLens(30., 30.);
        };
        Wash({-1.5f, 5.4f, .15f}, {0.f, 0.f, 1.f}, 10.f, 15.f);
        Wash({4.5f, 5.4f, .15f}, {0.f, 0.f, 1.f}, 10.f, 15.f);
        Wash({-7.5f, 5.4f, 20.85f}, {0.f, 0.f, -1.f}, 10.f, 15.f);
        Wash({1.5f, 7.2f, 20.85f}, {0.f, 0.f, -1.f}, 10.f, 15.f);
        Wash({-10.35f, 5.4f, 4.5f}, {1.f, 0.f, 0.f}, 10.f, 15.f);
        Wash({-10.35f, 5.4f, 18.f}, {1.f, 0.f, 0.f}, 10.f, 15.f);
        Wash({10.35f, 5.4f, 6.f}, {-1.f, 0.f, 0.f}, 10.f, 15.f);
        Wash({10.35f, 7.2f, 19.5f}, {-1.f, 0.f, 0.f}, 10.f, 15.f);
        Wash({-19.35f, 4.f, 6.f}, {1.f, 0.f, 0.f}, 4.f, 9.f);
        Wash({-19.35f, 4.f, 15.f}, {1.f, 0.f, 0.f}, 4.f, 9.f);
        const auto TrackHall = [this](USpotLightComponent& Light)
        {
            Light.ComponentTags.Add(HallLightTag);
            HallLights.Add({&Light, Light.Intensity});
        };
        for (const FVector2f P : {FVector2f(-1.5f, 4.5f), {4.5f, 4.5f}, {-7.5f, 10.5f}, {-1.5f, 10.5f},
            {4.5f, 10.5f}, {-7.5f, 16.5f}, {-1.5f, 16.5f}, {4.5f, 16.5f}})
        {
            // What the hall's lid throws back from the wall boxes.
            auto& Light = Fill(P.X, Lid - .07f, P.Y, 4.f, 14.f);
            FrontRoomsPanelLight::StandIn(Light);
            TrackHall(Light);
        }
        Down(-2.5f, UpperLid - .07f, 5.2f, 1.6f, 6.f);
        Down(3.f, UpperLid - .07f, 1.f, 1.6f, 6.f);
        Down(7.5f, UpperLid - .07f, 1.5f, 1.4f, 6.f);
        for (const float H : {4.15f, 8.65f, UpperLid - .07f}) Down(12.f, H, 1.4f, 1.4f, 5.f);
        for (const float H : {6.4f, UpperLid - .07f}) Down(12.f, H, 8.f, 1.2f, 5.f);

        for (int32 I = 0; I < static_cast<int32>(Night::TrofferMounts.size()); ++I)
        {
            if (!Night::IsLiveTroffer(I)) continue;
            const auto C = Night::TrofferColor;
            auto& Light = Spot(Night::TrofferEmitter(Night::TrofferMounts[I]), -Up, 48.f, 81.f,
                Night::TrofferIntensity, Night::TrofferRange, FLinearColor(C.x, C.y, C.z));
            Light.SetLens(56., 116.);
            Light.ComponentTags.Add(FName(*FString::Printf(TEXT("SP1GridTroffer%d"), I)));
            TrackHall(Light);
        }
        for (int32 I = 0; I < static_cast<int32>(Night::BounceOrigins.size()); ++I)
        {
            const auto C = Night::BounceColor;
            auto& Light = Spot(Night::BounceEmitter(Night::BounceOrigins[I]), Up, 55.f, 75.f,
                Night::BounceIntensity, Night::BounceRange, FLinearColor(C.x, C.y, C.z));
            FrontRoomsPanelLight::StandIn(Light);
            Light.ComponentTags.Add(FName(*FString::Printf(TEXT("SP1GridBounce%d"), I)));
            TrackHall(Light);
        }
        Night::ForEachLine(Path, [this, Owner, Root](int32 Index, Vec3 Position)
        {
            auto& Light = Attach<UPointLightComponent>(*Owner, *Root, TEXT("SP1SourceNightLine"));
            Light.ComponentTags.Add(FName(*FString::Printf(TEXT("SP1SLANightLine%d"), Index)));
            Light.SetRelativeLocation(ToWorld(Position));
            Light.SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(
                FLinearColor(Night::LineColor.x, Night::LineColor.y, Night::LineColor.z)));
            Light.SetIntensityUnits(ELightUnits::Candelas);
            Light.SetAttenuationRadius(Night::LineRange * 100.f);
            Light.SetIntensity(0.f);
            Light.SetCastShadows(false);
            Light.SetVisibility(false);
            Light.RegisterComponent();
            FrontRoomsPanelLight::Share(Light);
            NightLights.Add(&Light);
        });

        for (const auto& Cluster : BuildFlumeShells(Path))
        {
            auto& Draw = ShellDraws.AddDefaulted_GetRef();
            for (int32 Lod = 0; Lod < 3; ++Lod)
            {
                auto& Shell = Attach<UFrontRoomsShellComponent>(*Owner, *Root, TEXT("SP1GelcoatShell"));
                Shell.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Shell.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
                FrontRoomsLumenShell::FillWhole(Shell, ConvertFlume(Cluster.lods[Lod], Draw.Bounds), Palette);
                Shell.SetVisibility(Lod == 0);
                Shell.RegisterComponent();
                Draw.Lods[Lod] = &Shell;
            }
            Draw.Active = 0;
        }
        SetSignal(true);
        return true;
    }

    void FScene::Reset()
    {
        if (AActor* Owner = Site.Get()) Owner->Destroy();
        Site.Reset();
        ShellDraws.Reset();
        NewUpper.Reset();
        TodayUpper.Reset();
        LowBoxes.Reset();
        RelayBlockers.Reset();
        RedLenses.Reset();
        GreenLenses.Reset();
        LastRed.Reset();
        WallBoxes = {};
        HallLights.Reset();
        NightLights.Reset();
        bNight = false;
    }

    void FScene::SetUpperAssetsToday(bool bToday)
    {
        // The source calls Leave before rebuilding under the structure asset switch.
        if (WallBoxes.IsToday() != bToday) SetNight(false);
        WallBoxes.SelectAssets(bToday);
        const auto* First=TodayUpper.IsEmpty()?nullptr:TodayUpper[0].Get();
        if (!First || First->GetVisibleFlag()==bToday) return;
        for (const auto& Entry:TodayUpper)
            if (auto* Part=Entry.Get()) Part->SetVisibility(bToday);
        for (const auto& Entry:NewUpper)
            if (auto* Part=Entry.Get()) Part->SetVisibility(!bToday);
    }

    void FScene::UpdateWallLampLine(float Now, float DeltaSeconds, bool bHome, bool bShift, bool bGameModes,
        TOptional<float> GalleryMains)
    {
        if (bHome) WallBoxes.Home(Now, bShift);
        WallBoxes.Tick(Now, DeltaSeconds, bGameModes, GalleryMains);
    }

    void FScene::SetNight(bool bEnabled)
    {
        if (bNight == bEnabled) return;
        bNight = bEnabled;
        using FrontRoomsRoomAmbient::ESet;
        if (const auto* Owner = Site.Get())
            FrontRoomsRoomAmbient::Want(Owner->GetWorld(), bNight ? ESet::DisplayPoolNight : ESet::DisplayPool);
        const float Scale = bNight ? Night::HallNightScale : 1.f;
        WallBoxes.SetHallScale(Scale);
        for (const auto& Lamp : HallLights)
            if (auto* Spot = Lamp.Spot.Get()) Spot->SetIntensity(Lamp.DayCandela * Scale);
        for (const auto& Entry : NightLights)
            if (auto* Point = Entry.Get())
            {
                Point->SetIntensity(bNight ? Night::LineIntensity * CandelaPerUnityIntensity : 0.f);
                Point->SetVisibility(bNight);
            }
    }

    void FScene::SetRelayBody(bool bRelay)
    {
        for (const auto& Body : RelayBlockers)
            if (auto* Bound = Body.Get()) Bound->SetCollisionEnabled(bRelay ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    }

    void FScene::SetSignal(bool bRed)
    {
        if (LastRed.IsSet() && LastRed.GetValue() == bRed) return;
        LastRed = bRed;
        const FName Emission(SignalEmission);
        const auto Drive = [&](const auto& Lens, FLinearColor Typed)
        {
            for (auto& Elem : Lens)
                if (auto* MID = Elem.Get()) MID->SetVectorParameterValue(Emission, FrontRoomsLampLens::LinearPropertyBlockEmission(Typed));
        };
        Drive(RedLenses, bRed ? FLinearColor(2.4f, .22f, .09f) : FLinearColor(.025f, .004f, .003f));
        Drive(GreenLenses, bRed ? FLinearColor(.002f, .022f, .012f) : FLinearColor(.1f, 1.9f, .75f));
    }

    bool FScene::ReadSignal(FLinearColor& Red, FLinearColor& Green) const
    {
        if (RedLenses.IsEmpty() || GreenLenses.IsEmpty()) return false;
        const auto* RedLens = RedLenses[0].Get();
        const auto* GreenLens = GreenLenses[0].Get();
        const FMaterialParameterInfo Parameter{FName(SignalEmission)};
        return RedLens && GreenLens && RedLens->GetVectorParameterValue(Parameter, Red) &&
            GreenLens->GetVectorParameterValue(Parameter, Green);
    }

    void FScene::RefreshLod(const FVector& Eye, float TanHalfVerticalFov, float Bias)
    {
        if (TanHalfVerticalFov <= 0.f || Bias <= 0.f) return;
        for (auto& Cluster : ShellDraws)
        {
            // Source LODGroup.RecalculateBounds uses the group's largest local axis.
            // The first native slice preserves selection/cull thresholds. Animated fade uses a later material pass.
            const float Size = Cluster.Bounds.GetSize().GetMax();
            const double Distance = FVector::Distance(Eye, Cluster.Bounds.GetCenter());
            const double Height = Distance > UE_SMALL_NUMBER ? Size * Bias / (2. * Distance * TanHalfVerticalFov) : 1.;
            int32 Selected = INDEX_NONE;
            for (int32 I = 0; I < 3; ++I)
                if (Height >= Source::ShellScreenHeights[I]) { Selected = I; break; }
            if (Selected == Cluster.Active) continue;
            if ((Cluster.Active >= 0 && Cluster.Active < 3) && Cluster.Lods[Cluster.Active].IsValid())
                Cluster.Lods[Cluster.Active]->SetVisibility(false);
            if ((Selected >= 0 && Selected < 3) && Cluster.Lods[Selected].IsValid())
                Cluster.Lods[Selected]->SetVisibility(true);
            Cluster.Active = Selected;
        }
    }
}
