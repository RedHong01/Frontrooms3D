#include "FrontRoomsPoolRouteStandIns.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsPoolRoutePlan.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsPoolRouteStandIns;
    using FrontRoomsPoolRoute::FRoom;
    using UE::Geometry::FDynamicMesh3;

    struct FKitMesh
    {
        FDynamicMesh3 Opaque;
        FDynamicMesh3 Emissive;
        TArray<FBox> Collision;

        FKitMesh(const FRoom& Room, TFunctionRef<float(float, float)> Floor)
        {
            AppendRoom(Room, Floor, Opaque, Emissive, Collision, [](EFinish Finish) { return static_cast<int32>(Finish); });
        }
    };

    FBox Bounds(const FDynamicMesh3& Mesh, EFinish Finish)
    {
        FBox Result(ForceInit);
        for (int32 Index : Mesh.TriangleIndicesItr())
        {
            if (Mesh.Attributes()->GetMaterialID()->GetValue(Index) != static_cast<int32>(Finish)) continue;
            const auto T = Mesh.GetTriangle(Index);
            Result += Mesh.GetVertex(T.A);
            Result += Mesh.GetVertex(T.B);
            Result += Mesh.GetVertex(T.C);
        }
        return Result;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolRouteStandInsTest, "FrontRooms.Pool.StandIns",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolRouteStandInsTest::RunTest(const FString&)
{
    auto Flat = [](float, float) { return 0.f; };

    FRoom Entrance;
    Entrance.Origin = FIntPoint(-2, 4);
    Entrance.StandIns.Add({TEXT("Kit_TowelDesk"), FVector(1., .15, 2.), 90.f, 4.f, true, false});
    FVector2f FloorProbe = FVector2f::ZeroVector;
    FKitMesh Desk(Entrance, [&](float X, float Z)
    {
        FloorProbe = FVector2f(X, Z);
        return 1.25f;
    });
    TestTrue(TEXT("The 90-degree desk samples the floor five centimetres behind its authored point"),
        FloorProbe.Equals(FVector2f(-5.05f, 14.f), .001f));
    TestEqual(TEXT("The actual desk, its top and two towels have four boxes"), Desk.Opaque.TriangleCount(), 48);
    if (TestEqual(TEXT("The desk contributes one source collision box"), Desk.Collision.Num(), 1))
    {
        const FBox& Blocker = Desk.Collision[0];
        TestTrue(TEXT("Desk yaw preserves the counter lip and excludes decorative towels from its collision"),
            Blocker.Min.Equals(FVector(1195., -530., 140.), .01) && Blocker.Max.Equals(FVector(1605., -464., 244.), .01));
    }

    FRoom Hall;
    Hall.BaseY = 1.2f;
    Hall.StandIns.Add({TEXT("Kit_Soffit"), FVector(3., 2.3, 2.), 0.f, 12.f, true, true});
    Hall.StandIns.Add({TEXT("Kit_Beam"), FVector(0., 1.5, 0.), 0.f, 6.f, true, true});
    FKitMesh Soffit(Hall, Flat);
    TestEqual(TEXT("The beam and the two soffit bodies are opaque"), Soffit.Opaque.TriangleCount(), 36);
    TestEqual(TEXT("Both lamps are in the separate non-shadow emissive mesh"), Soffit.Emissive.TriangleCount(), 24);
    TestEqual(TEXT("Beam, soffit and soffit lenses are rendered without introducing collision"), Soffit.Collision.Num(), 0);
    const FBox Lobby = Bounds(Soffit.Opaque, EFinish::LobbyCeiling);
    const FBox Lenses = Bounds(Soffit.Emissive, EFinish::SoffitLens);
    TestTrue(TEXT("The authored lobby ceiling and its two lenses hang at their original heights from the room base"),
        Lobby.IsValid && Lenses.IsValid && FMath::IsNearlyEqual(Lobby.Min.Z, 349.6, .01) &&
        FMath::IsNearlyEqual(Lenses.Min.Z, 347.8, .01));

    FRoom Dark;
    Dark.StandIns.Add({TEXT("Kit_GateBars"), FVector::ZeroVector, 0.f, 0.f, true, false});
    Dark.StandIns.Add({TEXT("Kit_MainDrainGrate"), FVector(3., 0., 1.), 0.f, 0.f, true, false});
    FKitMesh GateAndDrain(Dark, Flat);
    TestEqual(TEXT("Seven four-face gate bars, three crossbars and the actual drain grate remain visible"),
        GateAndDrain.Opaque.TriangleCount(), 164);
    TestEqual(TEXT("The open dark gate and floor drain do not block the route"), GateAndDrain.Collision.Num(), 0);
    FRoom GateRoom;
    GateRoom.StandIns.Add(Dark.StandIns[0]);
    FKitMesh Gate(GateRoom, Flat);
    const FBox GateBounds = Bounds(Gate.Opaque, EFinish::Steel);
    TestTrue(TEXT("The nearest dark gate crossbar stays aside from the 1.2 m opening"),
        GateBounds.IsValid && FMath::IsNearlyEqual(GateBounds.Max.Y, -62., .01));

    FRoom ChairRoom;
    ChairRoom.StandIns.Add({TEXT("Kit_GuardChair"), FVector::ZeroVector, 45.f, 0.f, true, true});
    FKitMesh Chair(ChairRoom, Flat);
    if (TestEqual(TEXT("The rotated guard chair supplies one AABB as the Unity kit does"), Chair.Collision.Num(), 1))
    {
        const FBox& BoundsOfChair = Chair.Collision[0];
        TestTrue(TEXT("The chair collision encloses its rotated solid seat and ends at the top of the backrest"),
            BoundsOfChair.Min.Equals(FVector(-47.376, -47.376, 0.), .01) &&
            BoundsOfChair.Max.Equals(FVector(47.376, 47.376, 240.), .01));
    }

    FRoom Steps;
    Steps.StandIns.Add({TEXT("Kit_PipeRail"), FVector(3., .9, 0.), 0.f, 1.68f, true, false});
    FKitMesh Rail(Steps, [](float X, float) { return X * 2.f; });
    const FBox RailBounds = Bounds(Rail.Opaque, EFinish::Steel);
    TestEqual(TEXT("A 1.68 m rail draws three posts and two spans at authored intervals"), Rail.Opaque.TriangleCount(), 40);
    TestTrue(TEXT("The rail follows the local walking floor, including its last post"),
        RailBounds.IsValid && FMath::IsNearlyEqual(RailBounds.Min.Z, 264., .01) && RailBounds.Max.Z > 690.);
    TestEqual(TEXT("The floor-following rail has no standalone collision"), Rail.Collision.Num(), 0);

    int32 CorrectlyWound = 0;
    for (int32 Triangle : Desk.Opaque.TriangleIndicesItr())
    {
        const auto T = Desk.Opaque.GetTriangle(Triangle);
        const auto N = Desk.Opaque.Attributes()->PrimaryNormals()->GetTriangle(Triangle);
        const FVector Facing(Desk.Opaque.Attributes()->PrimaryNormals()->GetElement(N.A));
        const FVector A = Desk.Opaque.GetVertex(T.A), B = Desk.Opaque.GetVertex(T.B), C = Desk.Opaque.GetVertex(T.C);
        if (FVector::DotProduct(FVector::CrossProduct(B - A, C - A), Facing) < 0.) ++CorrectlyWound;
    }
    TestEqual(TEXT("The rendered fixture faces follow Unreal's clockwise front convention"), CorrectlyWound,
        Desk.Opaque.TriangleCount());
    return true;
}

#endif
