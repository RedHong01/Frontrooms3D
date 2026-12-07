#include "FrontRoomsStreamedWindow.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsWindowFoilMaterials.h"
#include "FrontRoomsWindowFoilMeshes.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "../../../UnrealCore/FrontRoomsGlassDebris.hpp"

namespace
{
    using namespace UE::Geometry;
    using namespace frontrooms::migration;
    constexpr float Cm = 100.f;
    constexpr double StopX = .6835, StopFace = .022, StopMiddle = .6915, Glass = .003;
    constexpr double Rail = .6385, Room = .0205, Hall = .0105, Contact = 1.125;
    constexpr double Radius = .00055, BlockLength = .032, BlockDepth = .019, BlockHeight = .0055;
    constexpr double ClampHeight = BlockHeight + .00095, ClampOffset = .0085, Width = .0127;
    constexpr double MagnetX = .67245, MagnetBody = .036, MagnetEar = .006, MagnetHeight = .010;
    constexpr double ShearLift = 1.9835 - (Contact + MagnetBody * .5 + MagnetEar) - .001;

    FVector Axes(FVector Value) { return {Value.Z, Value.X, Value.Y}; }
    FQuat Axes(FQuat Value) { return {Value.Z, Value.X, Value.Y, Value.W}; }
    FQuat Roll(double Degrees) { return FQuat(FVector::UpVector, FMath::DegreesToRadians(Degrees)); }

    float HardwareRoll(const FFrontRoomsDoorEdgeKey& Key, uint64 Salt)
    {
        const uint64 Edge = (uint64(uint32(Key.Cell.X)) << 33) |
            (uint64(uint32(Key.Cell.Y) & 0x7fffffffu) << 1) | uint64(!Key.bNorth);
        uint64 H = Edge * 0x9E3779B97F4A7C15ull + Salt * 0xBF58476D1CE4E5B9ull;
        H = (H ^ (H >> 31)) * 0x94D049BB133111EBull;
        return float((H ^ (H >> 29)) >> 40) / 16777216.f;
    }

    double Length(TConstArrayView<FVector> Points)
    {
        double Result = 0.0;
        for (int32 I = 1; I < Points.Num(); ++I) Result += FVector::Distance(Points[I - 1], Points[I]);
        return Result;
    }

    TArray<FVector> Resample(TConstArrayView<FVector> Path)
    {
        const double Total = Length(Path);
        const int32 Count = FMath::Clamp(FMath::CeilToInt(Total / .0025) + 2, 12, 96);
        TArray<FVector> Result;
        Result.Reserve(Count);
        int32 I = 0;
        double Previous = 0.0;
        double Segment = FVector::Distance(Path[0], Path[1]);
        for (int32 Sample = 0; Sample < Count; ++Sample)
        {
            const double Target = Total * Sample / (Count - 1);
            while (I < Path.Num() - 2 && Previous + Segment < Target)
            {
                Previous += Segment;
                ++I;
                Segment = FVector::Distance(Path[I], Path[I + 1]);
            }
            const double Alpha = Segment > 1e-7 ? FMath::Clamp((Target - Previous) / Segment, 0.0, 1.0) : 0.0;
            Result.Add(FMath::Lerp(Path[I], Path[I + 1], Alpha));
        }
        return Result;
    }

    struct FClamps
    {
        FVector A, B;
        FVector ForConductor(FVector Origin, FVector Side, double Offset) const
        {
            const bool bABeforeB = FVector::DotProduct(A - Origin, Side) < FVector::DotProduct(B - Origin, Side);
            return ((Offset < 0.0) == bABeforeB ? A : B) - (Origin + Side * Offset);
        }
    };

    void DrawLead(UDynamicMeshComponent& Lead, TConstArrayView<FVector> Path,
        const TOptional<FClamps>& Start, const TOptional<FClamps>& End)
    {
        constexpr int32 Sides = 8;
        const auto Points = Resample(Path);
        const int32 Count = Points.Num();
        TArray<FVector> Normals, Binormals;
        TArray<double> Arc;
        Normals.SetNumUninitialized(Count);
        Binormals.SetNumUninitialized(Count);
        Arc.SetNumUninitialized(Count);
        Arc[0] = 0.0;
        FVector Previous = FVector::RightVector;
        for (int32 I = 0; I < Count; ++I)
        {
            const FVector Delta = Points[FMath::Min(I + 1, Count - 1)] - Points[FMath::Max(0, I - 1)];
            const FVector Tangent = Delta.SizeSquared() > 1e-12 ? Delta.GetSafeNormal(1e-12) : FVector::RightVector;
            if (I == 0)
            {
                const FVector Reference = FMath::Abs(Tangent.Z) < .9 ? FVector::UpVector : FVector::ForwardVector;
                Normals[I] = (Reference - Tangent * FVector::DotProduct(Reference, Tangent)).GetSafeNormal();
            }
            else
            {
                Normals[I] = FQuat::FindBetweenNormals(Previous, Tangent).RotateVector(Normals[I - 1]).GetSafeNormal();
                Arc[I] = Arc[I - 1] + FVector::Distance(Points[I - 1], Points[I]);
            }
            Binormals[I] = FVector::CrossProduct(Tangent, Normals[I]);
            Previous = Tangent;
        }

        FDynamicMesh3 Mesh;
        Mesh.EnableAttributes();
        auto* Attributes = Mesh.Attributes();
        Attributes->EnableMaterialID();
        auto* NormalOverlay = Attributes->PrimaryNormals();
        auto* UVOverlay = Attributes->PrimaryUV();
        for (const double Offset : {-Radius, Radius})
        {
            const FVector AtStart = Start ? Start->ForConductor(Points[0], Binormals[0], Offset) : FVector::ZeroVector;
            const FVector AtEnd = End ? End->ForConductor(Points.Last(), Binormals.Last(), Offset) : FVector::ZeroVector;
            const int32 Base = Mesh.VertexCount();
            for (int32 I = 0; I < Count; ++I)
            {
                constexpr double Split = .007;
                const double First = Start ? 1.0 - FMath::SmoothStep(0.0, Split, Arc[I]) : 0.0;
                const double Last = End ? FMath::SmoothStep(Arc.Last() - Split, Arc.Last(), Arc[I]) : 0.0;
                const FVector Center = Points[I] + Binormals[I] * Offset + AtStart * First + AtEnd * Last;
                for (int32 S = 0; S <= Sides; ++S)
                {
                    const double Angle = 2.0 * UE_DOUBLE_PI * S / Sides;
                    const FVector Normal = Normals[I] * FMath::Cos(Angle) + Binormals[I] * FMath::Sin(Angle);
                    Mesh.AppendVertex(Axes(Center + Normal * Radius) * Cm);
                    NormalOverlay->AppendElement(FVector3f(Axes(Normal)));
                    UVOverlay->AppendElement(FVector2f(Arc[I], Angle * Radius));
                }
            }
            const auto AddTriangle = [&](FIndex3i Indices, int32 Material)
            {
                const int32 Triangle = Mesh.AppendTriangle(Indices);
                if (Triangle < 0) return;
                NormalOverlay->SetTriangle(Triangle, Indices);
                UVOverlay->SetTriangle(Triangle, Indices);
                Attributes->GetMaterialID()->SetValue(Triangle, Material);
            };
            for (int32 I = 0; I < Count - 1; ++I)
                for (int32 S = 0; S < Sides; ++S)
                {
                    const int32 A = Base + I * (Sides + 1) + S;
                    const int32 B = A + Sides + 1;
                    const int32 Material = I == 0 || I == Count - 2 ? 1 : 0;
                    AddTriangle({A, B, A + 1}, Material);
                    AddTriangle({B, B + 1, A + 1}, Material);
                }
        }
        Lead.SetMesh(MoveTemp(Mesh));
    }
}

struct AFrontRoomsStreamedWindow::FFoilHardware
{
    struct FLead
    {
        TWeakObjectPtr<USceneComponent> Block;
        TWeakObjectPtr<UDynamicMeshComponent> Mesh;
        TArray<FVector> Attached, From, To;
        FClamps Terminal;
        FVector Home, Hang;
        FQuat HomeFacing, HangFacing;
        float Surface = 0.f, HangFactor = .9f, Age = -1.f, Seconds = 0.f;
        int32 Clip = 0, Joint = -1, FrameFix = 0;
        bool bTorn = false, bHanging = false;

        FClamps Screws(FVector Point, FQuat Rotation) const
        {
            return {Point + Rotation.RotateVector(FVector(0, -ClampOffset, ClampHeight)),
                Point + Rotation.RotateVector(FVector(0, ClampOffset, ClampHeight))};
        }

        void Show(TConstArrayView<FVector> Path, FVector Position, FQuat Rotation) const
        {
            if (auto* Component = Mesh.Get())
                DrawLead(*Component, Path, bTorn ? TOptional<FClamps>{} : Screws(Position, Rotation), Terminal);
        }

        void Pose(FVector Position, FQuat Rotation) const
        {
            if (auto* Component = Block.Get())
                Component->SetRelativeLocationAndRotation(Axes(Position) * Cm, Axes(Rotation));
        }
    };

    TArray<FLead> Leads;
    TWeakObjectPtr<USceneComponent> Magnet;
    TWeakObjectPtr<UMaterialInterface> Pvc, Copper;
    double Side = 1.0;
    double MagnetFaceDownDepth = MagnetHeight;
    FVector MagnetStart, MagnetEnd;
    TOptional<FVector> MagnetCueAt;
    FQuat MagnetTurn;
    float MagnetAge = -1.f, MagnetSeconds = 0.f;
    bool bPrying = false, bMagnetLoose = false;

    UDynamicMeshComponent* CreateLead(AActor& WindowActor, USceneComponent& Parent, FName Label) const
    {
        auto* Cable = NewObject<UDynamicMeshComponent>(&WindowActor, MakeUniqueObjectName(&WindowActor,
            UDynamicMeshComponent::StaticClass(), Label), RF_Transient);
        Cable->SetupAttachment(&Parent);
        Cable->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Cable->SetGenerateOverlapEvents(false);
        Cable->SetCanEverAffectNavigation(false);
        Cable->SetCastShadow(false);
        Cable->SetCullDistance(800.f);
        Cable->SetMaterial(0, Pvc.Get());
        Cable->SetMaterial(1, Copper.Get());
        WindowActor.AddInstanceComponent(Cable);
        Cable->RegisterComponent();
        return Cable;
    }

    void Tear(AActor& WindowActor, USceneComponent& Rider, FLead& Lead, bool bAnimate)
    {
        if (Lead.bTorn || Lead.Joint < 0) return;
        Lead.bTorn = true;
        if (bAnimate)
        {
            const auto Sash = TConstArrayView<FVector>(Lead.Attached).Slice(0, Lead.Joint + 1);
            auto* Cable = CreateLead(WindowActor, Rider, TEXT("FoilSashLead"));
            DrawLead(*Cable, Sash, Lead.Screws(Lead.Home, Lead.HomeFacing), {});
        }
        Lead.From = TArray<FVector>(Lead.Attached.GetData() + Lead.Joint, Lead.Attached.Num() - Lead.Joint);
        Lead.To = Lead.From;
        const int32 Held = Lead.FrameFix - Lead.Joint;
        const FVector Anchor = Lead.From[Held];
        const double HangLength = Length(TConstArrayView<FVector>(Lead.From).Slice(0, Held + 1));
        for (int32 I = 0; I <= Held; ++I)
        {
            const double U = double(Held - I) / Held;
            Lead.To[I] = Anchor + FVector(Side * .0008 * U, -HangLength * U, .003 * FMath::Sin(U * UE_DOUBLE_PI) + .0012 * U);
        }
        Lead.Seconds = .45f;
        Lead.Age = bAnimate ? 0.f : -1.f;
        Lead.Show(bAnimate ? Lead.From : Lead.To, Lead.Home, Lead.HomeFacing);
    }

    void Hang(FLead& Lead, int32 Index, const FFrontRoomsDoorEdgeKey& Key, bool bAnimate)
    {
        if (Lead.bHanging) return;
        Lead.bHanging = true;
        const FVector Clip = Lead.Attached[Lead.Clip];
        const double LengthToClip = Length(TConstArrayView<FVector>(Lead.Attached).Slice(0, Lead.Clip + 1)) * Lead.HangFactor;
        Lead.HangFacing = Roll(FMath::Lerp(-14.f, 14.f, HardwareRoll(Key, 41 + Index))) * Lead.HomeFacing;
        const FVector TopLocal(0, Lead.HangFacing.RotateVector(FVector::RightVector).Y >= 0.0 ? ClampOffset : -ClampOffset, 0);
        Lead.Hang = FVector(Clip.X - Side * .0015, Clip.Y - LengthToClip, Lead.Surface + .0005) - Lead.HangFacing.RotateVector(TopLocal);
        const FVector Top = Lead.Hang + Lead.HangFacing.RotateVector(TopLocal + FVector(0, 0, ClampHeight));
        Lead.From = Lead.Attached;
        Lead.To = Lead.Attached;
        for (int32 I = 0; I <= Lead.Clip; ++I)
        {
            const double U = double(I) / Lead.Clip;
            Lead.To[I] = FMath::Lerp(Top, Clip, U) + FVector(0, 0, .0025 * FMath::Sin(U * UE_DOUBLE_PI));
        }
        Lead.Seconds = .55f;
        Lead.Age = bAnimate ? 0.f : -1.f;
        if (!bAnimate)
        {
            Lead.Pose(Lead.Hang, Lead.HangFacing);
            Lead.Show(Lead.To, Lead.Hang, Lead.HangFacing);
        }
    }

    void Shear(const FFrontRoomsDoorEdgeKey& Key, bool bAnimate)
    {
        auto* Part = Magnet.Get();
        if (!Part || bMagnetLoose) return;
        bMagnetLoose = true;
        const auto P = Part->GetRelativeLocation() / Cm;
        MagnetStart = {P.Y, P.Z, P.X};
        const double Yaw = FMath::Lerp(-60.f, 60.f, HardwareRoll(Key, 47));
        const double Face = HardwareRoll(Key, 53) < .5f ? 90.0 : -90.0;
        MagnetTurn = FQuat(FVector::RightVector, FMath::DegreesToRadians(Yaw)) *
            FQuat(FVector::ForwardVector, FMath::DegreesToRadians(Face));
        MagnetEnd = FVector(Side * FMath::Lerp(.60f, .66f, HardwareRoll(Key, 59)), .3505, .062);
        double Low = 0.0;
        const double Depth = Face > 0.0 ? MagnetFaceDownDepth : MagnetHeight;
        for (const double X : {-.5 * Width, .5 * Width})
            for (const double Y : {-.5 * MagnetBody - MagnetEar, .5 * MagnetBody + MagnetEar})
                for (const double Z : {0.0, Depth})
                    Low = FMath::Min(Low, MagnetTurn.RotateVector(FVector(X, Y, Z)).Y);
        MagnetEnd.Y -= Low;
        if (!bAnimate) Part->SetRelativeLocationAndRotation(Axes(MagnetEnd) * Cm, Axes(MagnetTurn));
        else
        {
            // The Unity sound director preserves the emitter's position at shear until landing.
            MagnetCueAt = Part->GetComponentLocation();
            MagnetAge = 0.f;
            MagnetSeconds = SashDropSeconds(float(MagnetStart.Y - MagnetEnd.Y), -.6f);
        }
    }
};

void AFrontRoomsStreamedWindow::BuildFoilHardware(float Side, UMaterialInterface* Plastic, UMaterialInterface* Metal)
{
    FoilHardware = MakeShared<FFoilHardware>();
    auto& Hardware = *FoilHardware;
    Hardware.Side = Side;
    using namespace FrontRoomsWindowFoilMaterials;
    Hardware.Pvc = Load(ELeadFinish::Pvc);
    Hardware.Copper = Load(ELeadFinish::Copper);
    if (!Hardware.Pvc.IsValid()) Hardware.Pvc = Plastic;
    if (!Hardware.Copper.IsValid()) Hardware.Copper = Metal;
    const auto NewNode = [this](USceneComponent& Parent, FName Name, FVector Position)
    {
        auto* Node = NewObject<USceneComponent>(this, MakeUniqueObjectName(this, USceneComponent::StaticClass(), Name), RF_Transient);
        Node->SetupAttachment(&Parent);
        Node->SetRelativeLocation(Axes(Position) * Cm);
        AddInstanceComponent(Node);
        Node->RegisterComponent();
        return Node;
    };
    const auto Box = [this](USceneComponent& Parent, FVector A, FVector B, UMaterialInterface* Material)
    {
        return AddSashPiece(Parent, Axes(A) * Cm, Axes(B) * Cm, Material);
    };
    using FrontRoomsWindowFoilMeshes::EPart;
    const auto AttachSourcePart = [this](USceneComponent& Parent, EPart Part, const TCHAR* Tag, bool bClip = false)
        -> UStaticMeshComponent*
    {
        UStaticMesh* Mesh = FrontRoomsWindowFoilMeshes::Load(Part);
        if (!Mesh) return nullptr;
        auto* Draw = NewObject<UStaticMeshComponent>(this,
            MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), TEXT("WindowFoilSourceMesh")), RF_Transient);
        Draw->SetupAttachment(&Parent);
        Draw->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh));
        Draw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Draw->SetGenerateOverlapEvents(false);
        Draw->SetCanEverAffectNavigation(false);
        Draw->SetCastShadow(!bClip);
        if (bClip) Draw->SetCullDistance(400.f);
        Draw->ComponentTags.Add(TEXT("FrontRoomsFoilSource"));
        Draw->ComponentTags.Add(FName(Tag));
        AddInstanceComponent(Draw);
        Draw->RegisterComponent();
        return Draw;
    };

    // Both frame parts start at the stop face. The fixed window mounts a terminal
    // in place of the switch and has no magnet or separate clip meshes.
    const FVector FrameAt(Side * StopMiddle, Contact, StopFace);
    const EPart FramePart = bSashPryEnabled ? EPart::ContactSwitch : EPart::Terminal;
    auto* FrameUnit = NewNode(*FoilPivot, bSashPryEnabled ? TEXT("FoilContactSwitch") : TEXT("FoilTerminal"), FrameAt);
    if (!AttachSourcePart(*FrameUnit, FramePart, bSashPryEnabled ? TEXT("FoilSource_ContactSwitch") : TEXT("FoilSource_Terminal")))
    {
        const double BodyLength = bSashPryEnabled ? .044 : .026;
        const double BodyDepth = bSashPryEnabled ? .011 : .008;
        Box(*FrameUnit, {-.5 * Width, -.5 * BodyLength, 0}, {.5 * Width, .5 * BodyLength, BodyDepth}, Plastic);
        for (const double End : {-.0065, .0065})
            Box(*FrameUnit, {-.0017, End - .0017, .01025}, {.0017, End + .0017, .01175}, Metal);
    }

    const double BlockX = Side * ((bSashPryEnabled ? Rail : StopX) - .0254 - .0047625);
    const auto AddLead = [&](double Height, double Surface) -> FFoilHardware::FLead&
    {
        auto& Lead = Hardware.Leads.AddDefaulted_GetRef();
        Lead.Home = {BlockX, Height, Glass};
        Lead.HomeFacing = Roll(Side < 0.f ? 180.f : 0.f);
        Lead.Surface = Surface;
        // Keep the block outside the moving tape parent so it can hang when
        // the glass disappears, and explicitly carry it on the rising sash.
        Lead.Block = NewNode(*FoilPivot, TEXT("FoilBlock"), Lead.Home);
        Lead.Pose(Lead.Home, Lead.HomeFacing);
        if (!AttachSourcePart(*Lead.Block.Get(), EPart::Block, TEXT("FoilSource_Block")))
        {
            Box(*Lead.Block.Get(), {-.5 * BlockDepth, -.5 * BlockLength, 0}, {.5 * BlockDepth, .5 * BlockLength, BlockHeight}, Plastic);
            for (const double Y : {-ClampOffset, ClampOffset})
                Box(*Lead.Block.Get(), {-.0052, Y - .005, BlockHeight}, {.0052, Y + .005, ClampHeight}, Metal);
        }
        Lead.Mesh = Hardware.CreateLead(*this, *FoilPivot, TEXT("FoilTwinLead"));
        return Lead;
    };

    if (!bSashPryEnabled)
    {
        auto& Lead = AddLead(Contact, StopFace);
        Lead.Attached = {
            {BlockX + Side * (.5 * BlockDepth + .0008), Contact, Glass + BlockHeight + .0009},
            {BlockX + Side * (.5 * BlockDepth + .0055), Contact, Glass + Radius},
            {Side * (StopX - .003), Contact, Glass + Radius}, {Side * (StopX - .0006), Contact, Glass + .0012},
            {Side * (StopX - .0006), Contact, StopFace - .0015}, {Side * (StopX + .0012), Contact, StopFace + Radius},
            {Side * (StopMiddle - .5 * Width - .0012), Contact, StopFace + Radius},
            {Side * (StopMiddle - .5 * Width + .0008), Contact, StopFace + .008 + .0009}};
        Lead.Clip = 5;
        Lead.Terminal = {{Side * (StopMiddle - .0016), Contact - .0065, StopFace + .0087},
            {Side * (StopMiddle - .0016), Contact + .0065, StopFace + .0087}};
        Lead.Show(Lead.Attached, Lead.Home, Lead.HomeFacing);
        return;
    }

    auto* Magnet = NewNode(*FoilPivot, TEXT("FoilReedMagnet"), {Side * MagnetX, Contact, Room});
    Hardware.Magnet = Magnet;
    if (const auto* Draw = AttachSourcePart(*Magnet, EPart::Magnet, TEXT("FoilSource_Magnet")))
    {
        // The hero bound contains both authored LODs. Mesh X is the original depth from the mounting face.
        Hardware.MagnetFaceDownDepth = Draw->GetStaticMesh()->GetBoundingBox().Max.X / Cm;
    }
    else
    {
        Box(*Magnet, {-.5 * Width, -.5 * MagnetBody, 0}, {.5 * Width, .5 * MagnetBody, MagnetHeight}, Plastic);
        for (const double Sign : {-1.0, 1.0})
        {
            const double A = Sign * (.5 * MagnetBody - .0005);
            const double B = Sign * (.5 * MagnetBody + MagnetEar);
            const double Screw = Sign * (.5 * MagnetBody + .5 * MagnetEar);
            Box(*Magnet, {-.004, FMath::Min(A, B), 0}, {.004, FMath::Max(A, B), .0028}, Plastic);
            Box(*Magnet, {-.0024, Screw - .0024, .0028}, {.0024, Screw + .0024, .003}, Metal);
        }
    }

    const auto Clip = [&](USceneComponent& Parent, FVector At, bool bAlongUp)
    {
        auto* ClipRoot = NewNode(Parent, TEXT("FoilLeadClip"), At - FVector(0, 0, Radius));
        if (bAlongUp) ClipRoot->SetRelativeRotation(Axes(Roll(90.f)));
        if (AttachSourcePart(*ClipRoot, EPart::Clip, TEXT("FoilSource_Clip"), true)) return;
        Box(*ClipRoot, {-.0016, -.003, .0011}, {.0016, .003, .0019}, Plastic)->SetCullDistance(400.f);
        Box(*ClipRoot, {-.0016, .0021, 0}, {.0016, .003, .0019}, Plastic)->SetCullDistance(400.f);
        Box(*ClipRoot, {-.0016, -.003, 0}, {.0016, -.0021, .0019}, Plastic)->SetCullDistance(400.f);
        Box(*ClipRoot, {-.0011, .0031, 0}, {.0011, .0053, .00045}, Metal)->SetCullDistance(400.f);
    };
    constexpr double LowerY = 1.088, UpperY = 1.262, LowerLeadY = 1.085, UpperLeadY = 1.262;
    constexpr double PostLow = Contact - .022 - .0045, PostHigh = Contact + .022 + .0045;
    constexpr double TabTop = StopFace + .004;
    const double LeadX = Side * (StopMiddle + .006);
    for (const bool bUpper : {false, true})
    {
        const double BlockY = bUpper ? UpperY : LowerY;
        const double Y = bUpper ? UpperLeadY : LowerLeadY;
        const double Surface = bUpper ? Hall : Room;
        auto& Lead = AddLead(BlockY, Surface);
        Lead.Attached = {
            {BlockX + Side * (.5 * BlockDepth + .0008), BlockY, Glass + BlockHeight + .0009},
            {BlockX + Side * (.5 * BlockDepth + .0055), Y + (bUpper ? 0.0 : .001), Glass + Radius},
            {Side * (Rail - .003), Y, Glass + Radius}, {Side * (Rail - .0006), Y, Glass + .0012},
            {Side * (Rail - .0006), Y, Surface - .0015}, {Side * (Rail + .0015), Y, Surface + Radius},
            {Side * (Rail + .0075), Y, Surface + Radius}, {Side * (StopX - .0008), Y, Surface + Radius}};
        if (bUpper)
        {
            Lead.Attached.Append({{Side * (StopX - .0005), Y, Hall + .002},
                {Side * (StopX - .0005), Y, StopFace - .0015}, {Side * (StopX + .0012), Y, StopFace + Radius},
                {LeadX, Y - .003, StopFace + Radius}, {LeadX, 1.212, StopFace + Radius},
                {LeadX, PostHigh + .0075, StopFace + Radius}, {Side * (StopMiddle + .0028), PostHigh + .0058, StopFace + .0012},
                {Side * (StopMiddle + .0018), PostHigh + .0049, TabTop + .0007}});
            Lead.HangFactor = .75f;
        }
        else
        {
            Lead.Attached.Append({{Side * (StopX + .0012), Y, StopFace + Radius},
                {LeadX, Y + .002, StopFace + Radius}, {LeadX, PostLow - .0075, StopFace + Radius},
                {Side * (StopMiddle + .0028), PostLow - .0058, StopFace + .0012},
                {Side * (StopMiddle + .0018), PostLow - .0049, TabTop + .0007}});
        }
        Lead.Clip = 6;
        Lead.Joint = 7;
        Lead.FrameFix = bUpper ? 11 : 9;
        const double TerminalY = bUpper ? PostHigh + .0012 : PostLow - .0012;
        Lead.Terminal = {{Side * StopMiddle + .0016, TerminalY, TabTop + .0009},
            {Side * StopMiddle - .0016, TerminalY, TabTop + .0009}};
        Clip(*FoilMoving, Lead.Attached[Lead.Clip], false);
        if (bUpper) Clip(*FoilPivot, Lead.Attached[11], true);
        Lead.Show(Lead.Attached, Lead.Home, Lead.HomeFacing);
    }
}

void AFrontRoomsStreamedWindow::SetFoilHardwareRest(bool bAnimate)
{
    if (!FoilHardware) return;
    auto& Hardware = *FoilHardware;
    if (Rest.pried)
    {
        Hardware.bPrying = bAnimate;
        if (bAnimate) return;
        for (auto& Lead : Hardware.Leads)
        {
            Hardware.Tear(*this, *FoilMoving, Lead, false);
            if (auto* Block = Lead.Block.Get()) Block->SetVisibility(false, true);
        }
        Hardware.Shear(EdgeKey, false);
        return;
    }
    for (int32 I = 0; I < Hardware.Leads.Num(); ++I)
    {
        auto& Lead = Hardware.Leads[I];
        const bool bWasHanging = Lead.bHanging;
        Hardware.Hang(Lead, I, EdgeKey, bAnimate);
        if (bAnimate && !bWasHanging && Lead.bHanging)
            if (const auto* Block = Lead.Block.Get(); Block && Lead.Mesh.IsValid())
                EmitHardwareCue(EHardwareCue::FoilBlock, Block->GetComponentLocation());
    }
    if (bAnimate) SetActorTickEnabled(true);
}

bool AFrontRoomsStreamedWindow::TickFoilHardware(float Seconds, float LiftCm)
{
    if (!FoilHardware) return false;
    auto& Hardware = *FoilHardware;
    const float Dt = FMath::Min(Seconds, .05f);
    const double Lift = LiftCm / Cm;
    bool bBusy = false;
    if (auto* Magnet = Hardware.Magnet.Get(); Magnet && !Hardware.bMagnetLoose)
    {
        const float Strain = Rest.pried ? 1.f : FMath::Clamp(Rest.latchHold / WindowUnits::PryHold, 0.f, 1.f);
        Magnet->SetRelativeLocation(Axes(FVector(Hardware.Side * MagnetX,
            Contact + Lift + .004 * FMath::SmoothStep(0.f, 1.f, Strain), Room)) * Cm);
        if (Hardware.bPrying && Lift >= ShearLift) Hardware.Shear(EdgeKey, true);
    }
    if (Hardware.bPrying && Lift >= .012)
    {
        for (auto& Lead : Hardware.Leads)
        {
            Hardware.Tear(*this, *FoilMoving, Lead, true);
            Lead.Pose(Lead.Home + FVector(0, Lift, 0), Lead.HomeFacing);
            if (LiftCm >= 166.f)
                if (auto* Block = Lead.Block.Get()) Block->SetVisibility(false, true);
        }
        if (Hardware.bMagnetLoose && LiftCm >= 166.f) Hardware.bPrying = false;
    }
    if (Hardware.MagnetAge >= 0.f)
    {
        Hardware.MagnetAge += Dt;
        const float T = Hardware.MagnetAge;
        const float Total = Hardware.MagnetSeconds;
        const float U = FMath::Clamp(T / Total, 0.f, 1.f);
        FVector At = FMath::Lerp(Hardware.MagnetStart, Hardware.MagnetEnd, U);
        const double Bounce = FMath::Clamp((T - Total) / .1f, 0.f, 1.f);
        const double BounceMetres = FMath::Min(.006, .06 * (Hardware.MagnetStart.Y - Hardware.MagnetEnd.Y));
        At.Y = T < Total ? FMath::Max(Hardware.MagnetEnd.Y, Hardware.MagnetStart.Y - .6 * T - .5 * 9.81 * T * T) :
            Hardware.MagnetEnd.Y + FMath::Sin(Bounce * UE_DOUBLE_PI) * BounceMetres;
        const FQuat Turn = FQuat::Slerp(FQuat::Identity, Hardware.MagnetTurn, FMath::SmoothStep(0.f, 1.f, U));
        if (auto* Magnet = Hardware.Magnet.Get())
        {
            Magnet->SetRelativeLocationAndRotation(Axes(At) * Cm, Axes(Turn));
            if (T >= Total && Hardware.MagnetCueAt)
            {
                EmitHardwareCue(EHardwareCue::FoilMagnet, Hardware.MagnetCueAt.GetValue());
                Hardware.MagnetCueAt.Reset();
            }
        }
        if (T < Total + .1f) bBusy = true;
        else Hardware.MagnetAge = -1.f;
    }

    for (auto& Lead : Hardware.Leads)
    {
        if (Lead.Age < 0.f) continue;
        Lead.Age += Dt;
        const double U = FMath::Clamp(double(Lead.Age / Lead.Seconds), 0.0, 1.0);
        FVector Position = Lead.Home;
        FQuat Facing = Lead.HomeFacing;
        if (Lead.bHanging)
        {
            const double Fall = 1.0 - FMath::Square(1.0 - U);
            const double Swing = FMath::Exp(-6.0 * U) * FMath::Sin(U * 19.0) * (1.0 - U);
            Position = FMath::Lerp(Lead.Home, Lead.Hang, Fall);
            Position.Z += .012 * FMath::Sin(FMath::Min(1.0, U * 2.0) * UE_DOUBLE_PI);
            Position.X += Hardware.Side * .006 * Swing;
            Facing = FQuat::Slerp(Lead.HomeFacing, Lead.HangFacing, FMath::SmoothStep(0.0, .7, U)) *
                FQuat(FVector::RightVector, FMath::DegreesToRadians(10.0 * Swing));
            Lead.Pose(Position, Facing);
        }
        const double E = U >= 1.0 ? 1.0 : 1.0 - FMath::Exp(-5.0 * U) * FMath::Cos(U * 11.0);
        TArray<FVector> Path;
        Path.Reserve(Lead.From.Num());
        for (int32 I = 0; I < Lead.From.Num(); ++I) Path.Add(FMath::Lerp(Lead.From[I], Lead.To[I], E));
        Lead.Show(Path, Position, Facing);
        if (U < 1.0) bBusy = true;
        else Lead.Age = -1.f;
    }
    return bBusy;
}
