#include "FrontRoomsReadCue.h"

#include "../../../UnrealCore/FrontRoomsReadCue.hpp"
#include "Components/DynamicMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

UDynamicMeshComponent* FrontRoomsReadCue::CreateRule(UPrimitiveComponent& Target, const FTransform& PrintFace,
    UMaterialInterface& Print)
{
    AActor& Owner = *Target.GetOwner();
    auto* Rule = NewObject<UDynamicMeshComponent>(&Owner, NAME_None, RF_Transient);
    Rule->ComponentTags.Add(TEXT("FrontRooms.Reception.KeyLine"));
    Owner.AddInstanceComponent(Rule);
    Rule->SetupAttachment(&Target);
    Rule->SetRelativeTransform(PrintFace.GetRelativeTransform(Target.GetComponentTransform()));
    Rule->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Rule->SetCanEverAffectNavigation(false);
    Rule->SetCastShadow(false);
    Rule->SetMaterial(0, &Print);
    Rule->RegisterComponent();
    return Rule;
}

void FrontRoomsReadCue::DrawRule(UDynamicMeshComponent& Rule, bool bLockedSheet, float Drawn)
{
    using namespace UE::Geometry;
    using namespace frontrooms::migration::read_cue;
    const KeyLine Line = LineForSheet(bLockedSheet);
    const double End = FMath::Lerp(Line.left, Line.right, Drawn);
    const double Top = LineCenter - LineHalfHeight, Bottom = LineCenter + LineHalfHeight;
    const auto Point = [](double X, double Y)
    {
        return FVector3d(Lift * .1, (SheetWidth * .5 - X) * .1, (SheetHeight * .5 - Y) * .1);
    };
    FDynamicMesh3 Mesh;
    Mesh.EnableAttributes();
    auto& Normals = *Mesh.Attributes()->PrimaryNormals();
    auto& UV = *Mesh.Attributes()->PrimaryUV();
    for (const FVector3d Vertex : {Point(Line.left, Top), Point(End, Top), Point(End, Bottom), Point(Line.left, Bottom)})
    {
        Mesh.AppendVertex(Vertex);
        Normals.AppendElement(FVector3f(1.f, 0.f, 0.f));
    }
    for (const FVector2f Texel : {
            FVector2f(KeyLine::U(Line.left), KeyLine::V(StripTop)),
            FVector2f(KeyLine::U(End), KeyLine::V(StripTop)),
            FVector2f(KeyLine::U(End), KeyLine::V(StripBottom)),
            FVector2f(KeyLine::U(Line.left), KeyLine::V(StripBottom))})
        UV.AppendElement(Texel);
    // The Unreal render winding is opposite the geometric cross used for the print normal.
    for (const FIndex3i Face : {FIndex3i(0, 2, 1), FIndex3i(0, 3, 2)})
    {
        const int32 Triangle = Mesh.AppendTriangle(Face);
        Normals.SetTriangle(Triangle, Face);
        UV.SetTriangle(Triangle, Face);
    }
    Rule.SetMesh(MoveTemp(Mesh));
}
