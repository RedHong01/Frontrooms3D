#include "FrontRoomsStreamedWindow.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "PhysicsEngine/BodySetup.h"
#include "../../../UnrealCore/FrontRoomsGlassDebris.hpp"

namespace
{
    using namespace frontrooms::migration;
    constexpr float Cm = 100.f;
    constexpr float SlabCentre = 1.175f;
    constexpr float Sill = 35.05f;

    FVector ToUE(GlassMotionVector V) { return {V.z, V.x, V.y}; }
    FVector ToUE(const FVector3f& V) { return {V.Z, V.X, V.Y}; }
    GlassMotionVector ToSource(FVector V) { return {float(V.Y), float(V.Z), float(V.X)}; }

    uint64 WindowEdgeBits(const FFrontRoomsDoorEdgeKey& Key)
    {
        return (uint64(uint32(Key.Cell.X)) << 33) |
            (uint64(uint32(Key.Cell.Y) & 0x7fffffffu) << 1) | uint64(!Key.bNorth);
    }

    float HardwareRoll(const FFrontRoomsDoorEdgeKey& Key, uint64 Salt)
    {
        uint64 H = WindowEdgeBits(Key) * 0x9E3779B97F4A7C15ull + Salt * 0xBF58476D1CE4E5B9ull;
        H = (H ^ (H >> 31)) * 0x94D049BB133111EBull;
        return float((H ^ (H >> 29)) >> 40) / 16777216.f;
    }

    bool CopyShardMesh(const FFrontRoomsGlassMeshData& Pane, const FFrontRoomsGlassShard& Piece,
        FFrontRoomsGlassMeshData& Mesh)
    {
        const auto Valid = [&Pane](int32 Start, int32 Count)
        {
            return Start >= 0 && Count >= 0 && Start <= Pane.Indices.Num() &&
                Count <= Pane.Indices.Num() - Start && Count % 3 == 0;
        };
        if (!Valid(Piece.SideStart, Piece.SideCount) || !Valid(Piece.FaceStart, Piece.FaceCount)) return false;

        TMap<uint16, uint16> Remapped;
        const auto Copy = [&](int32 Start, int32 Count)
        {
            for (int32 I = Start; I < Start + Count; ++I)
            {
                const uint16 Source = Pane.Indices[I];
                const uint16* Found = Remapped.Find(Source);
                if (Found)
                {
                    Mesh.Indices.Add(*Found);
                    continue;
                }
                FFrontRoomsGlassVertex Vertex = Pane.Vertices[Source];
                Vertex.Position[0] -= Piece.CenterX;
                Vertex.Position[1] -= Piece.CenterY;
                Vertex.Position[2] -= Piece.CenterZ;
                const uint16 Target = static_cast<uint16>(Mesh.Vertices.Add(Vertex));
                Remapped.Add(Source, Target);
                Mesh.Indices.Add(Target);
            }
        };
        Copy(Piece.SideStart, Piece.SideCount);
        Copy(Piece.FaceStart, Piece.FaceCount);
        return !Mesh.Indices.IsEmpty();
    }

    const UPrimitiveComponent* MapCollider(const AFrontRoomsStreamedWindow& Window, const FOverlapResult& Hit)
    {
        const AActor* Actor = Hit.GetActor();
        const UPrimitiveComponent* Component = Hit.GetComponent();
        if (!Actor || Actor == &Window || Actor->IsA<APawn>() || !Component || Component->IsSimulatingPhysics() ||
            Component->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block) return nullptr;
        const AActor* Map = Window.GetOwner();
        if (Map && Actor != Map && !Actor->IsOwnedBy(Map) && !Actor->IsAttachedTo(Map)) return nullptr;
        return Component;
    }

    constexpr float ProbeSide = 250.f, ProbeHeight = 120.f;

    void FindMapColliders(const AFrontRoomsStreamedWindow& Window, FVector Position, FQuat Rotation, FVector Half,
        TArray<FOverlapResult>& Hits)
    {
        FCollisionObjectQueryParams Types;
        Types.AddObjectTypesToQuery(ECC_WorldStatic);
        Types.AddObjectTypesToQuery(ECC_WorldDynamic);
        FCollisionQueryParams Params(SCENE_QUERY_STAT(FrontRoomsGlassNeighbourhood));
        Params.AddIgnoredActor(&Window);
        Window.GetWorld()->OverlapMultiByObjectType(Hits, Position, Rotation, Types, FCollisionShape::MakeBox(Half), Params);
    }

    uint32 GlassNeighbourhood(const AFrontRoomsStreamedWindow& Window)
    {
        const FTransform& Root = Window.GetActorTransform();
        TArray<FOverlapResult> Hits;
        FindMapColliders(Window, Root.TransformPosition(FVector(0.f, 0.f, ProbeHeight)), Root.GetRotation(),
            FVector(ProbeSide, ProbeSide, ProbeHeight), Hits);
        uint32 Hash = 0, Count = 0;
        const auto Q = [](double CmValue) { return static_cast<uint32>(static_cast<int32>(FMath::RoundHalfToEven(CmValue))); };
        for (const auto& Hit : Hits)
        {
            const auto* Component = MapCollider(Window, Hit);
            if (!Component) continue;
            FBoxSphereBounds Bounds = Component->Bounds;
            if (const auto* Instances = Cast<UInstancedStaticMeshComponent>(Component))
            {
                const UStaticMesh* Mesh = Instances->GetStaticMesh();
                FTransform Pose;
                if (Mesh && Instances->GetInstanceTransform(Hit.GetItemIndex(), Pose, true))
                    Bounds = Mesh->GetBounds().TransformBy(Pose);
            }
            const FVector C = Bounds.Origin - Root.GetLocation();
            const FVector S = Bounds.BoxExtent * 2.f;
            const uint32 K = Q(C.Y) * 73856093u ^ Q(C.Z) * 19349663u ^ Q(C.X) * 83492791u ^
                Q(S.Y) * 2654435761u ^ Q(S.Z) * 40503u ^ Q(S.X) * 2246822519u;
            Hash += K * 2654435761u + 0x9E3779B9u;
            ++Count;
        }
        return Hash ^ (Count * 0x85EBCA6Bu);
    }

    bool BlocksRestoredShard(const AFrontRoomsStreamedWindow& Window, FVector LocalMetres, FQuat Rotation, float Area)
    {
        const auto& Root = Window.GetActorTransform();
        const float Half = Cm * FMath::Max(.005f, FMath::Sqrt(Area) * .35f);
        TArray<FOverlapResult> Hits;
        FindMapColliders(Window, Root.TransformPosition(LocalMetres * Cm), Root.GetRotation() * Rotation,
            FVector(.001f * Cm, Half, Half), Hits);
        return Hits.ContainsByPredicate([&](const auto& Hit) { return MapCollider(Window, Hit) != nullptr; });
    }

    void AddHull(UStaticMesh& Mesh, TConstArrayView<FVector3f> Points, FVector Origin)
    {
        UBodySetup* Body = Mesh.GetBodySetup();
        if (!Body) return;
        FKConvexElem Hull;
        for (const auto& Point : Points) Hull.VertexData.Add(ToUE(Point) * Cm - Origin);
        Hull.UpdateElemBox();
        Body->bNeverNeedsCookedCollisionData = false;
        Body->AggGeom.ConvexElems.Add(MoveTemp(Hull));
        Body->InvalidatePhysicsData();
        Body->CreatePhysicsMeshes();
    }
}

struct AFrontRoomsStreamedWindow::FMovingDebris
{
    struct FShard
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FFrontRoomsGlassShard Piece;
        float ReleaseAt = 0.f;
        float Quiet = 0.f;
        bool bReleased = false;
        bool bCollidesWithShards = false;
        bool bSettled = false;
    };
    struct FDrop
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FTransform Start;
        FTransform Rest;
        float EndAt = 0.f;
        float Age = 0.f;
        float InitialUp = 0.f;
        bool bMeetingRail = false;
    };

    TArray<FShard> Shards;
    TWeakObjectPtr<UStaticMeshComponent> FloorGlass;
    TArray<FDrop> SashParts;
    FVector RailCueAt = FVector::ZeroVector;
    int32 Prepared = 0;
    int32 RestoreFrames = 0;
    TOptional<uint32> Environment;
    float ShatterAge = -1.f;
};

void AFrontRoomsStreamedWindow::ResetPreparedShards()
{
    if (!Debris) Debris = MakeShared<FMovingDebris>();
    for (const auto& Shard : Debris->Shards)
        if (auto* Mesh = Shard.Mesh.Get()) Mesh->DestroyComponent();
    Debris->Shards.Reset();
    Debris->Prepared = 0;
    if (Fracture && !Fracture->Shards.IsEmpty()) SetActorTickEnabled(true);
}

void AFrontRoomsStreamedWindow::BeginShardFlight()
{
    if (!Debris) Debris = MakeShared<FMovingDebris>();
    for (TActorIterator<AFrontRoomsStreamedWindow> It(GetWorld()); It; ++It)
        if (*It != this) It->FreezeShards();
    Debris->ShatterAge = 0.f;
    Debris->Environment = GlassNeighbourhood(*this);
    for (auto& Shard : Debris->Shards)
        if (auto* Mesh = Shard.Mesh.Get()) Mesh->SetVisibility(true);
    SetActorTickEnabled(true);
}

FFrontRoomsWindowRest AFrontRoomsStreamedWindow::CaptureStreamedRest()
{
    if (bShatteredLive) FreezeShards(false);
    return Rest;
}

void AFrontRoomsStreamedWindow::FreezeShards(bool bMerge)
{
    if (!Debris || Debris->ShatterAge < 0.f) return;
    for (auto& Shard : Debris->Shards)
    {
        if (Shard.bSettled) continue;
        if (auto* Mesh = Shard.Mesh.Get()) SettleShard(*Mesh, Shard.Piece.Id);
        Shard.bSettled = true;
    }
    Debris->ShatterAge = -1.f;
    bShatteredLive = false;
    if (!Fracture && PendingFracture) Fracture = GenerateFrontRoomsWindowFracture(*PendingFracture);
    if (bMerge) Debris->Environment = GlassNeighbourhood(*this);
    SaveSettledShards();
    if (bMerge) MergeSettledShards();
}

FTransform AFrontRoomsStreamedWindow::ClearRestingShard(FTransform Local, int32 Id) const
{
    FVector Position = Local.GetLocation();
    const bool bInOpening = FMath::Abs(Position.X) <= 5.f && FMath::Abs(Position.Y) <= 60.f &&
        Position.Z >= 39.f && Position.Z <= 190.f;
    if (!bInOpening) return Local;

    const float Side = FMath::Abs(Position.X) > .2f ? FMath::Sign(Position.X) : float(Rest.strikeSide);
    Position.X = Side * (10.f + 22.f * GlassLookRoll(Rest.seed, 171, Id));
    Position.Y = FMath::Clamp(Position.Y, -55.f, 55.f);
    Position.Z = .4f;
    const FVector Normal = Local.GetRotation().GetForwardVector();
    const FVector Up = FVector::UpVector;
    const FQuat Flat = FQuat::FindBetweenNormals(Normal, FVector::DotProduct(Normal, Up) >= 0.0 ? Up : -Up);
    const FQuat Spin(Up, 2.f * PI * GlassLookRoll(Rest.seed, 172, Id));
    Local.SetRotation(Spin * Flat * Local.GetRotation());
    Local.SetLocation(Position);
    return Local;
}

void AFrontRoomsStreamedWindow::SettleShard(UStaticMeshComponent& Mesh, int32 Id)
{
    Mesh.SetSimulatePhysics(false);
    Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
    const FTransform& Opening = GetActorTransform();
    const FTransform Local = Mesh.GetComponentTransform().GetRelativeTransform(Opening);
    Mesh.SetWorldTransform(ClearRestingShard(Local, Id) * Opening, false, nullptr, ETeleportType::TeleportPhysics);
}

void AFrontRoomsStreamedWindow::SaveSettledShards()
{
    if (!Fracture || !Debris || !Rest.settledShards.empty()) return;
    const FTransform& Opening = GetActorTransform();
    TMap<int32, FTransform> Simulated;
    for (const auto& Shard : Debris->Shards)
        if (const auto* Mesh = Shard.Mesh.Get())
            Simulated.Add(Shard.Piece.Id, Mesh->GetComponentTransform().GetRelativeTransform(Opening));
    if (Debris->Environment) Rest.debrisEnvironment = *Debris->Environment;
    Rest.settledShards.reserve(Fracture->Shards.Num());
    for (const auto& Piece : Fracture->Shards)
    {
        if (Piece.Id < 0 || Piece.Id > MAX_uint16) continue;
        const FVector PanePosition(Piece.CenterZ * Cm, Piece.CenterX * Cm, (Piece.CenterY + SlabCentre) * Cm);
        const auto* Found = Simulated.Find(Piece.Id);
        const auto Local = Found ? *Found : ClearRestingShard(FTransform(PanePosition), Piece.Id);
        const auto V = ToSource(Local.GetLocation() / Cm);
        const auto Q = Local.GetRotation();
        Rest.settledShards.push_back(WindowShardRest::Encode(static_cast<uint16>(Piece.Id),
            {V.x, V.y, V.z}, {float(Q.Y), float(Q.Z), float(Q.X), float(Q.W)}));
    }
    Debris->Prepared = Fracture->Shards.Num();
}

void AFrontRoomsStreamedWindow::MergeSettledShards()
{
    if (!Fracture || Rest.settledShards.empty()) return;
    if (!Debris) Debris = MakeShared<FMovingDebris>();
    if (Debris->FloorGlass.IsValid()) return;
    if (Rest.debrisEnvironment && !Debris->Environment)
    {
        // Let freshly streamed collision bodies reach the scene before doing the
        // source's 2.5 m neighbourhood comparison.
        Debris->RestoreFrames = 3;
        SetActorTickEnabled(true);
        return;
    }
    const bool bChanged = Rest.debrisEnvironment && Debris->Environment &&
        *Rest.debrisEnvironment != *Debris->Environment;
    FFrontRoomsGlassMeshData Combined;
    TMap<int32, const FFrontRoomsGlassShard*> ById;
    for (const auto& Piece : Fracture->Shards) ById.Add(Piece.Id, &Piece);
    for (const auto& Saved : Rest.settledShards)
    {
        const auto* Found = ById.Find(Saved.piece);
        if (!Found) continue;
        const auto V = Saved.Position();
        const auto Q = Saved.Rotation();
        const FVector Offset(V[2], V[0], V[1]);
        const FQuat Rotation(Q[2], Q[0], Q[1], Q[3]);
        if (bChanged && BlocksRestoredShard(*this, Offset, Rotation, (*Found)->Area)) continue;
        FFrontRoomsGlassMeshData PieceMesh;
        if (!CopyShardMesh(Fracture->SeparatedPane, **Found, PieceMesh)) continue;
        if (bFoiledWindow && FoilMaterial) AddFrontRoomsGlassFoil(PieceMesh, FoilLayout);
        const int32 FirstVertex = Combined.Vertices.Num();
        if (PieceMesh.Vertices.Num() > MAX_uint16 + 1 - FirstVertex) break;
        for (auto& Vertex : PieceMesh.Vertices)
        {
            const FVector Position = Rotation.RotateVector(FVector(Vertex.Position[2], Vertex.Position[0], Vertex.Position[1])) + Offset;
            const FVector Normal = Rotation.RotateVector(FVector(Vertex.Normal[2], Vertex.Normal[0], Vertex.Normal[1]));
            Vertex.Position[0] = Position.Y;
            Vertex.Position[1] = Position.Z;
            Vertex.Position[2] = Position.X;
            Vertex.Normal[0] = Normal.Y;
            Vertex.Normal[1] = Normal.Z;
            Vertex.Normal[2] = Normal.X;
            Combined.Vertices.Add(Vertex);
        }
        for (const auto Index : PieceMesh.Indices) Combined.Indices.Add(static_cast<uint16>(FirstVertex + Index));
    }

    UStaticMesh* Asset = BuildFrontRoomsGlassStage(this, Combined, GlassSurface, FoilMaterial);
    if (!Asset) return;
    auto* Component = NewObject<UStaticMeshComponent>(this, TEXT("SettledWindowGlass"), RF_Transient);
    Component->SetupAttachment(GetRootComponent());
    Component->SetStaticMesh(Asset);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->SetCanEverAffectNavigation(false);
    Component->SetGenerateOverlapEvents(false);
    Component->SetCastShadow(false);
    AddInstanceComponent(Component);
    Component->RegisterComponent();
    Debris->FloorGlass = Component;
    for (const auto& Shard : Debris->Shards)
        if (auto* Mesh = Shard.Mesh.Get())
        {
            RemoveInstanceComponent(Mesh);
            Mesh->DestroyComponent();
        }
    Debris->Shards.Reset();
}

void AFrontRoomsStreamedWindow::PrepareShard(int32 Index)
{
    const auto& Piece = Fracture->Shards[Index];
    const auto& Hull = Fracture->ShardHullPoints;
    if (Piece.HullStart < 0 || Piece.HullCount < 6 || Piece.HullStart > Hull.Num() ||
        Piece.HullCount > Hull.Num() - Piece.HullStart) return;
    FFrontRoomsGlassMeshData Source;
    if (!CopyShardMesh(Fracture->SeparatedPane, Piece, Source)) return;
    if (bFoiledWindow && FoilMaterial) AddFrontRoomsGlassFoil(Source, FoilLayout);
    UStaticMesh* Asset = BuildFrontRoomsGlassStage(this, Source, GlassSurface, FoilMaterial);
    if (!Asset) return;
    const FVector Offset(Piece.CenterZ * Cm, Piece.CenterX * Cm, Piece.CenterY * Cm);
    AddHull(*Asset, TConstArrayView<FVector3f>(Hull).Slice(Piece.HullStart, Piece.HullCount), Offset);

    if (!ShardPhysicsMaterial)
    {
        ShardPhysicsMaterial = NewObject<UPhysicalMaterial>(this);
        ShardPhysicsMaterial->Friction = .20f;
        ShardPhysicsMaterial->StaticFriction = .25f;
        ShardPhysicsMaterial->Restitution = .08f;
        ShardPhysicsMaterial->FrictionCombineMode = EFrictionCombineMode::Average;
        ShardPhysicsMaterial->RestitutionCombineMode = EFrictionCombineMode::Average;
        ShardPhysicsMaterial->bOverrideFrictionCombineMode = true;
        ShardPhysicsMaterial->bOverrideRestitutionCombineMode = true;
    }
    UStaticMeshComponent* Component = NewObject<UStaticMeshComponent>(this);
    Component->SetupAttachment(GetRootComponent());
    Component->SetRelativeLocation(Offset + FVector(0, 0, SlabCentre * Cm));
    Component->SetStaticMesh(Asset);
    Component->SetCastShadow(false);
    Component->SetCanEverAffectNavigation(false);
    Component->SetGenerateOverlapEvents(false);
    Component->SetCollisionObjectType(ECC_PhysicsBody);
    Component->SetCollisionResponseToAllChannels(ECR_Ignore);
    Component->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
    Component->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Block);
    Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Component->SetPhysMaterialOverride(ShardPhysicsMaterial);
    Component->SetVisibility(Debris->ShatterAge >= 0.f);
    AddInstanceComponent(Component);
    Component->RegisterComponent();
    Debris->Shards.Add({Component, Piece, GlassShardLaunch::ObjectStop + Piece.Milliseconds * .001f});
}

bool AFrontRoomsStreamedWindow::TickShards(float Seconds)
{
    if (!Debris) return false;
    if (Debris->RestoreFrames > 0)
    {
        if (--Debris->RestoreFrames > 0) return true;
        Debris->Environment = GlassNeighbourhood(*this);
        MergeSettledShards();
        return false;
    }
    if (Rest.pried)
    {
        if (!Debris->Shards.IsEmpty()) ResetPreparedShards();
        return false;
    }
    // Spread the cold shell creation over the hold, similarly to the Unity
    // mesh build slices. On a fast final hit increase the per-frame allowance.
    const int32 Available = Fracture ? Fracture->Shards.Num() : 0;
    const int32 Budget = Rest.stage >= 2 ? 18 : 8;
    const int32 End = FMath::Min(Available, Debris->Prepared + Budget);
    while (Debris->Prepared < End) PrepareShard(Debris->Prepared++);
    bool bBusy = Debris->Prepared < Available;
    if (Debris->ShatterAge < 0.f) return bBusy;

    Debris->ShatterAge += Seconds;
    if (!Fracture && Debris->ShatterAge < .5f) return true;
    const FTransform& Opening = GetActorTransform();
    for (auto& Shard : Debris->Shards)
    {
        auto* Mesh = Shard.Mesh.Get();
        if (!Mesh || Shard.bSettled) continue;
        bBusy = true;
        if (!Shard.bReleased)
        {
            if (Debris->ShatterAge < Shard.ReleaseAt) continue;
            Shard.bReleased = true;
            const auto& P = Shard.Piece;
            const auto Strike = ToSource(Opening.InverseTransformVectorNoScale(StrikeDirection * 3.f));
            const auto Launch = PlanGlassShard(Rest.seed, P.Id, P.Wave, P.CentroidX, P.CentroidY, Rest.impactAcross,
                Rest.impactUp - SlabCentre, P.Area, P.Milliseconds, P.Speed, Rest.strikeSide, Strike);
            Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
            Mesh->SetSimulatePhysics(true);
            Mesh->SetUseCCD(true);
            Mesh->SetMassOverrideInKg(NAME_None, FMath::Max(.002f, P.Area * .006f * 2500.f));
            Mesh->SetLinearDamping(.02f);
            Mesh->SetAngularDamping(.15f);
            Mesh->SetPhysicsLinearVelocity(Opening.TransformVectorNoScale(ToUE(Launch.velocity) * Cm));
            Mesh->SetPhysicsAngularVelocityInRadians(Opening.TransformVectorNoScale(ToUE(Launch.spin)));
            GlassBits.Release(static_cast<int32>(&Shard - Debris->Shards.GetData()),
                FVector3f(Launch.velocity.x, Launch.velocity.y, Launch.velocity.z));
            continue;
        }
        if (!Shard.bCollidesWithShards && Debris->ShatterAge >= Shard.ReleaseAt + .10f)
        {
            Mesh->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
            Shard.bCollidesWithShards = true;
        }
        const float Speed = Mesh->GetPhysicsLinearVelocity().Size();
        const float Spin = Mesh->GetPhysicsAngularVelocityInRadians().Size();
        const FVector Local = Opening.InverseTransformPosition(Mesh->GetComponentLocation());
        const bool bInOpening = FMath::Abs(Local.X) <= 5.f && FMath::Abs(Local.Y) <= 60.f &&
            Local.Z >= 39.f && Local.Z <= 190.f;
        if (bInOpening && Debris->ShatterAge >= .6f && Speed < 25.f)
        {
            const float Side = FMath::Abs(Local.X) > .3f ? FMath::Sign(Local.X) : float(Rest.strikeSide);
            Mesh->AddForce(GetActorForwardVector() * (Side * 250.f), NAME_None, true);
        }
        Shard.Quiet = Speed < 5.f && Spin < .6f ? Shard.Quiet + Seconds : 0.f;
        const bool bSlowAtCap = Debris->ShatterAge >= 1.5f && Speed < 15.f && Spin < 1.5f;
        if ((!bInOpening && (Shard.Quiet >= .3f || bSlowAtCap || Debris->ShatterAge >= 2.5f)) ||
            (Debris->ShatterAge >= 2.5f && Speed < 15.f) || Debris->ShatterAge >= 4.f)
        {
            SettleShard(*Mesh, Shard.Piece.Id);
            Shard.bSettled = true;
        }
    }
    if (!bBusy)
    {
        Debris->ShatterAge = -1.f;
        bShatteredLive = false;
        Debris->Environment = GlassNeighbourhood(*this);
        SaveSettledShards();
        MergeSettledShards();
    }
    return bBusy;
}

void AFrontRoomsStreamedWindow::DropSashParts(bool bAnimate, bool bShattered)
{
    if (!bSashPryEnabled) return;
    if (!Debris) Debris = MakeShared<FMovingDebris>();
    const auto Drop = [&](UStaticMeshComponent* Mesh, float Depth, float Across, FQuat Rotation, float UpSpeed, bool bMeetingRail)
    {
        if (!Mesh || Mesh->GetAttachParent() == FoilPivot) return;
        Mesh->AttachToComponent(FoilPivot, FAttachmentTransformRules::KeepWorldTransform);
        const FTransform Start = Mesh->GetRelativeTransform();
        const FVector Half = Start.GetScale3D() * 50.f;
        float Lowest = 0.f;
        for (const float X : {-1.f, 1.f})
            for (const float Y : {-1.f, 1.f})
                for (const float Z : {-1.f, 1.f})
                    Lowest = FMath::Min(Lowest, float(Rotation.RotateVector(FVector(Half.X * X, Half.Y * Y, Half.Z * Z)).Z));
        const FTransform RestPose(Rotation, FVector(Depth, Across, Sill - Lowest), Start.GetScale3D());
        if (!bAnimate)
        {
            Mesh->SetRelativeTransform(RestPose);
            return;
        }
        const float Rise = float(Start.GetLocation().Z - RestPose.GetLocation().Z) / Cm;
        Debris->SashParts.Add({Mesh, Start, RestPose, SashDropSeconds(Rise, UpSpeed), 0.f, UpSpeed, bMeetingRail});
        SetActorTickEnabled(true);
    };
    const auto Turn = [this](uint64 Salt, float Extent)
    {
        return FMath::DegreesToRadians(FMath::Lerp(-Extent, Extent, HardwareRoll(EdgeKey, Salt)));
    };
    const FQuat KeeperTurn = FQuat(FVector::UpVector, Turn(11, 40.f)) * FQuat(FVector::RightVector, PI);
    Drop(SashKeeper, -5.2f, FMath::Lerp(-6.f, 6.f, HardwareRoll(EdgeKey, 13)), KeeperTurn, .3f, false);
    if (!bShattered) return;
    if (LowerMeetingRail && UpperMeetingRail)
        Debris->RailCueAt = (LowerMeetingRail->GetComponentLocation() + UpperMeetingRail->GetComponentLocation()) * .5;
    else if (const auto* RailPart = LowerMeetingRail ? LowerMeetingRail.Get() : UpperMeetingRail.Get())
        Debris->RailCueAt = RailPart->GetComponentLocation();

    const auto Rail = [&](UStaticMeshComponent* Mesh, float Depth, uint64 Salt)
    {
        const FQuat Rotation = FQuat(FVector::UpVector, Turn(Salt, .8f)) * FQuat(FVector::RightVector, Turn(Salt + 1, 5.f));
        Drop(Mesh, Depth, 0.f, Rotation, 0.f, true);
    };
    Rail(LowerMeetingRail, 5.2f, 17);
    Rail(UpperMeetingRail, -5.2f, 19);
}

bool AFrontRoomsStreamedWindow::TickSashParts(float Seconds)
{
    if (!Debris) return false;
    for (int32 I = Debris->SashParts.Num() - 1; I >= 0; --I)
    {
        auto& Drop = Debris->SashParts[I];
        if (auto* Mesh = Drop.Mesh.Get())
        {
            const float PreviousAge = Drop.Age;
            Drop.Age += Seconds;
            const auto From = Drop.Start.GetLocation();
            const auto To = Drop.Rest.GetLocation();
            if (Drop.Age < Drop.EndAt)
            {
                const float U = Drop.Age / Drop.EndAt;
                FVector P = FMath::Lerp(From, To, U);
                P.Z = From.Z + (Drop.InitialUp * Drop.Age - .5f * 9.81f * Drop.Age * Drop.Age) * Cm;
                Mesh->SetRelativeLocationAndRotation(P, FQuat::Slerp(Drop.Start.GetRotation(), Drop.Rest.GetRotation(),
                    U * U * (3.f - 2.f * U)));
                continue;
            }
            Mesh->SetRelativeLocationAndRotation(To + FVector::UpVector * Cm * SashDropBounce(Drop.Age - Drop.EndAt,
                float(From.Z - To.Z) / Cm), Drop.Rest.GetRotation());
            if (Drop.bMeetingRail && PreviousAge < Drop.EndAt)
                EmitHardwareCue(EHardwareCue::SashRailLand, Debris->RailCueAt);
            if (Drop.Age < Drop.EndAt + .10f) continue;
        }
        Debris->SashParts.RemoveAtSwap(I);
    }
    return !Debris->SashParts.IsEmpty();
}
