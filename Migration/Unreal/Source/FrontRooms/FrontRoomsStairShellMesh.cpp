#include "FrontRoomsStairShellMesh.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
    // The axes only change places in a circle, so cross products mean the same on both sides.
    FVector Axes(const FVector& P) { return FVector(P.Z, P.X, P.Y); }

    const FVector Upward(0., 1., 0.);
}

FFrontRoomsStairMesh::FFrontRoomsStairMesh()
{
    Mesh.EnableAttributes();
    Mesh.Attributes()->EnableTangents();
}

int32 FFrontRoomsStairMesh::Corner(const FVector& Position, const FVector& Normal, const FVector& Along,
    const FVector2D& Metres)
{
    auto& Attributes = *Mesh.Attributes();
    const int32 Index = Mesh.AppendVertex(Axes(Position) * 100.);
    Attributes.PrimaryNormals()->AppendElement(FVector3f(Axes(Normal)));
    // The imported surfaces read V as one minus the metres up the face, so the mesh's own V runs down it.
    Attributes.PrimaryUV()->AppendElement(FVector2f(Metres.X, 1. - Metres.Y));
    Attributes.PrimaryTangents()->AppendElement(FVector3f(Axes(Along)));
    Attributes.PrimaryBiTangents()->AppendElement(FVector3f(Axes(Along ^ Normal)));
    return Index;
}

void FFrontRoomsStairMesh::Triangle(int32 A, int32 B, int32 C, const FVector& Normal)
{
    const FVector Origin = Mesh.GetVertex(A);
    if ((((Mesh.GetVertex(B) - Origin) ^ (Mesh.GetVertex(C) - Origin)) | Axes(Normal)) > 0.) Swap(B, C);
    const UE::Geometry::FIndex3i Corners(A, B, C);
    const int32 Index = Mesh.AppendTriangle(Corners);
    if (Index < 0) return;
    auto& Attributes = *Mesh.Attributes();
    Attributes.PrimaryUV()->SetTriangle(Index, Corners);
    for (int32 Layer = 0; Layer < Attributes.NumNormalLayers(); ++Layer)
        Attributes.GetNormalLayer(Layer)->SetTriangle(Index, Corners);
}

void FFrontRoomsStairMesh::Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D,
    const FVector& Normal)
{
    // The same frame as the shader's world projection: courses are level on every wall.
    const FVector Along = FMath::Abs(Normal.Y) > .5 ? FVector(1., 0., 0.) : (Upward ^ Normal).GetSafeNormal();
    const FVector Up = Normal ^ Along;
    const auto Add = [&](const FVector& P) { return Corner(P, Normal, Along, FVector2D(P | Along, P | Up)); };
    const int32 First = Add(A);
    Add(B);
    Add(C);
    Add(D);
    Triangle(First, First + 1, First + 2, Normal);
    Triangle(First, First + 2, First + 3, Normal);
}

void FFrontRoomsStairMesh::Box(const FVector& Centre, const FVector& Size)
{
    const FVector Half = Size * .5;
    for (int32 Axis = 0; Axis < 3; ++Axis)
        for (const double Side : {-1., 1.})
        {
            FVector Normal = FVector::ZeroVector, U = FVector::ZeroVector, V = FVector::ZeroVector;
            Normal[Axis] = Side;
            U[(Axis + 1) % 3] = Half[(Axis + 1) % 3];
            V[(Axis + 2) % 3] = Half[(Axis + 2) % 3];
            const FVector Face = Centre + Normal * Half[Axis];
            Quad(Face - U - V, Face + U - V, Face + U + V, Face - U + V, Normal);
        }
}

void FFrontRoomsStairMesh::Cylinder(const FVector& From, const FVector& To, double Radius, int32 Sides)
{
    const FVector Axis = (To - From).GetSafeNormal();
    const FVector Side = (Axis ^ (FMath::Abs(Axis.Y) > .9 ? FVector(0., 0., 1.) : Upward)).GetSafeNormal();
    const FVector Round = Axis ^ Side;
    const double Length = FVector::Distance(From, To);
    const auto Out = [&](int32 Step)
    {
        const double Angle = UE_DOUBLE_TWO_PI * Step / Sides;
        return Side * FMath::Cos(Angle) + Round * FMath::Sin(Angle);
    };

    for (int32 Step = 0; Step <= Sides; ++Step)
    {
        const FVector Normal = Out(Step);
        const double Turned = -UE_DOUBLE_TWO_PI * Step / Sides * Radius;
        const int32 Foot = Corner(From + Normal * Radius, Normal, Axis, {0., Turned});
        Corner(To + Normal * Radius, Normal, Axis, {Length, Turned});
        if (Step == 0) continue;
        Triangle(Foot - 2, Foot - 1, Foot, Normal);
        Triangle(Foot - 1, Foot + 1, Foot, Normal);
    }
    for (const double End : {-1., 1.})
    {
        const FVector Normal = Axis * End;
        const FVector Centre = End < 0. ? From : To;
        const FVector Up = Normal ^ Side;
        const int32 Hub = Corner(Centre, Normal, Side, FVector2D::ZeroVector);
        for (int32 Step = 0; Step <= Sides; ++Step)
        {
            const FVector Rim = Out(Step) * Radius;
            Corner(Centre + Rim, Normal, Side, {Rim | Side, Rim | Up});
            if (Step > 0) Triangle(Hub, Hub + Step, Hub + Step + 1, Normal);
        }
    }
}

UDynamicMeshComponent* FFrontRoomsStairMesh::Mount(AActor& Owner, USceneComponent& Parent, UMaterialInterface* Surface,
    FName Tag, EFrontRoomsStairMeshUse Use, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
{
    auto* Part = NewObject<UDynamicMeshComponent>(&Owner, NAME_None, RF_Transient);
    Owner.AddInstanceComponent(Part);
    Part->SetupAttachment(&Parent);
    Part->SetMobility(EComponentMobility::Movable);
    Part->ComponentTags.Add(Tag);
    Part->SetMesh(MoveTemp(Mesh));
    if (Surface) Part->SetMaterial(0, FrontRoomsSurfaceBinding::PrepareForDraw(Surface));
    Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Part->SetCanEverAffectNavigation(false);
    Part->SetLightingChannels(false, true, false);
    // A dynamic mesh only gets Lumen cards on this path. Without them it is black in bounced light and reflections.
    Part->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
    Part->SetCastShadow(Use == EFrontRoomsStairMeshUse::Solid);
    Part->SetVisibleInRayTracing(Use != EFrontRoomsStairMeshUse::ThinTrim);
    Part->RegisterComponent();
    Parts.Add(Part);
    return Part;
}

UMaterialInterface* FindFrontRoomsStairSurface(const TCHAR* Name)
{
    for (const TCHAR* Suffix : {TEXT("_StairInside"), TEXT("")})
    {
        const FString Asset = FString::Printf(TEXT("M_%s%s"), Name, Suffix);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), *Asset, *Asset);
        if (auto* Surface = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet)) return Surface;
    }
    return nullptr;
}

UStaticMeshComponent* MountFrontRoomsStairKit(AActor& Owner, USceneComponent& Parent, const TCHAR* Name,
    const FTransform& Pose, FName Tag, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
{
    const FString Object = FString::Printf(TEXT("%s_%s_LOD0"), Name, Name);
    const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Name, *Object, *Object);
    UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    if (!Mesh) return nullptr;
    auto* Part = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
    Owner.AddInstanceComponent(Part);
    Part->SetupAttachment(&Parent);
    Part->SetMobility(EComponentMobility::Movable);
    Part->ComponentTags.Add(Tag);
    Part->SetStaticMesh(Mesh);
    Part->SetRelativeTransform(Pose);
    Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
    Part->SetCanEverAffectNavigation(false);
    Part->SetLightingChannels(false, true, false);
    const auto& Slots = Mesh->GetStaticMaterials();
    for (int32 Index = 0; Index < Slots.Num(); ++Index)
    {
        FName Slot = Slots[Index].MaterialSlotName;
#if WITH_EDITORONLY_DATA
        if (!Slots[Index].ImportedMaterialSlotName.IsNone()) Slot = Slots[Index].ImportedMaterialSlotName;
#endif
        if (auto* Surface = FindFrontRoomsStairSurface(*Slot.ToString()))
            Part->SetMaterial(Index, FrontRoomsSurfaceBinding::PrepareForDraw(Surface));
    }
    Part->RegisterComponent();
    Parts.Add(Part);
    return Part;
}
