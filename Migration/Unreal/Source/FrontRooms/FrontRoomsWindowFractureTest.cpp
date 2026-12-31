#include "FrontRoomsWindowFracture.h"
#include "FrontRoomsGlassFoilMesh.h"
#include "../../../UnrealCore/FrontRoomsGlassFracture.hpp"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/StaticMesh.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowFractureTest, "FrontRooms.Windows.Fracture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWindowFractureTest::RunTest(const FString& Parameters)
{
    // g09 is the authored desktop Annealed6 lab strike at (0, 1.62) m.
    const FFrontRoomsWindowFractureInput Input{4242u, FVector2d(0.0, 1.62), 64.2, 1, 8.f, 2.f};
    const auto Data = GenerateFrontRoomsWindowFracture(Input);
    if (!TestTrue(TEXT("The authored strike breaks the pane"), Data.IsValid())) return false;

    struct FCase
    {
        const TCHAR* Label;
        const FFrontRoomsGlassMeshData& Data;
        int32 Vertices;
        int32 Triangles;
    };
    const FCase Cases[] = {
        {TEXT("First crack fins and crater"), Data->CrackFins, 697, 299},
        {TEXT("Second crack posed pane"), Data->SeparatedPane, 17760, 8300},
        {TEXT("Shattered pane retained teeth"), Data->FrameTeeth, 17760, 1320}
    };
    UMaterialInterface* Material = UMaterial::GetDefaultMaterial(MD_Surface);
    for (const FCase& Case : Cases)
    {
        TestEqual(FString::Printf(TEXT("%s authored vertices"), Case.Label), Case.Data.Vertices.Num(), Case.Vertices);
        TestEqual(FString::Printf(TEXT("%s authored triangles"), Case.Label), Case.Data.Indices.Num() / 3, Case.Triangles);
        UStaticMesh* Mesh = BuildFrontRoomsGlassStage(GetTransientPackage(), Case.Data, Material);
        if (!TestNotNull(Case.Label, Mesh)) continue;
        const FStaticMeshRenderData* Render = Mesh->GetRenderData();
        if (!TestTrue(TEXT("Runtime mesh has one LOD"), Render && Render->LODResources.Num() == 1)) continue;
        const FStaticMeshLODResources& LOD = Render->LODResources[0];
        TestEqual(FString::Printf(TEXT("%s rendered triangles"), Case.Label), LOD.GetNumTriangles(), Case.Triangles);

        FBox Expected(ForceInit);
        for (const uint16 Index : Case.Data.Indices)
        {
            const auto& P = Case.Data.Vertices[Index].Position;
            Expected += FVector(P[2], P[0], P[1]) * 100.0;
        }
        TestTrue(FString::Printf(TEXT("%s authored bounds in UE centimetres"), Case.Label),
            Mesh->GetBounds().Origin.Equals(Expected.GetCenter(), .02) &&
            Mesh->GetBounds().BoxExtent.Equals(Expected.GetExtent(), .02));
    }
    TestEqual(TEXT("Author's pose contains 115 loose shards"), Data->Shards.Num(), 115);
    TestTrue(TEXT("Each released shard has the authored convex prism"), Data->ShardHullPoints.Num() > 1000);
    auto Foiled = Data->SeparatedPane;
    AddFrontRoomsGlassFoil(Foiled, {false, 1.f, 1.f});
    TestTrue(TEXT("Foil projects into the moving shard faces"), Foiled.Indices.Num() > Data->SeparatedPane.Indices.Num());
    UStaticMesh* FoilMesh = BuildFrontRoomsGlassStage(GetTransientPackage(), Foiled, Material, Material);
    if (TestNotNull(TEXT("Foil projection is rendered"), FoilMesh))
    {
        TestTrue(TEXT("Foil has its own aligned material section"),
            FoilMesh->GetStaticMaterials().ContainsByPredicate([](const FStaticMaterial& Slot)
            {
                return Slot.MaterialSlotName == FName(TEXT("WindowFoil"));
            }));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowFractureRecordsTest, "FrontRooms.Windows.FractureRecords",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWindowFractureRecordsTest::RunTest(const FString& Parameters)
{
    // The saved patterns g00 to g14 of the original's generator. Sum adds up every piece's middle, x and twice y, times its place
    // in the list, so another order or another crack changes it.
    struct FRecord
    {
        uint32 Seed;
        double Across, Up, Rotation;
        int32 Side, Shards, Teeth, FirstChips, SecondChips;
        double Crater, Sum;
    };
    const FRecord Records[] = {
        {1820189501u, -.4, .9, 152.5665131, 1, 97, 30, 8, 11, .01258, -2705.169},
        {1106464837u, 0., .9, 92.7428055, 1, 114, 32, 10, 15, .01230, -661.262},
        {1508157824u, .4, .9, 126.4123154, 1, 106, 30, 7, 15, .01196, 829.782},
        {2727719976u, -.4, 1.3, 228.6348419, 1, 115, 34, 10, 15, .01276, -925.782},
        {2000091388u, 0., 1.3, 167.6457062, 1, 92, 30, 10, 18, .01278, 806.012},
        {2942729777u, .4, 1.3, 246.6567535, 1, 106, 29, 8, 12, .01266, 845.486},
        {2984571525u, -.4, 1.65, 250.1638794, 1, 105, 35, 10, 11, .01298, 2290.047},
        {3634527256u, 0., 1.65, 304.6425476, 1, 113, 34, 9, 17, .01279, 1824.643},
        {1323404635u, .4, 1.65, 110.9264908, 1, 99, 31, 8, 20, .01289, 2320.977},
        {4242u, 0., 1.62, 64.2, 1, 115, 30, 11, 18, .01261, 2559.905},
        {4242u, .4, .9, 64.2, 1, 111, 38, 11, 18, .01261, -533.173},
        {4242u, -.4835, 1.3, 64.2, 1, 115, 34, 11, 18, .01261, -236.015},
        {1990u, 0., 1.62, 199., -1, 98, 34, 6, 14, .01280, 1737.725},
        {7u, .6, .4, 123.4, 1, 93, 34, 9, 17, .01216, -300.239},
        {8u, -.6, 1.95, 301.7, 1, 104, 34, 9, 14, .01267, 2887.100}
    };
    using FPiece = frontrooms::migration::glass_fracture::Piece;
    for (const FRecord& Record : Records)
    {
        const FString Name = FString::Printf(TEXT("Seed %u at %.2f, %.2f: "), Record.Seed, Record.Across, Record.Up);
        const auto Data = GenerateFrontRoomsWindowFracture(
            {Record.Seed, FVector2d(Record.Across, Record.Up), Record.Rotation, Record.Side, 8.f, 2.f});
        if (!TestTrue(Name + TEXT("breaks"), Data.IsValid())) continue;
        const auto& Pattern = *Data->Pattern;
        double Sum = 0.;
        int32 Teeth = 0, Place = 0;
        for (const FPiece& Piece : Pattern.pieces)
        {
            Teeth += Piece.kind == FPiece::Kind::Tooth;
            Sum += ++Place * (Piece.centre.x + 2. * Piece.centre.y);
        }
        TestEqual(Name + TEXT("shards"), Data->Shards.Num(), Record.Shards);
        TestEqual(Name + TEXT("teeth"), Teeth, Record.Teeth);
        TestEqual(Name + TEXT("chips of the first blow"), static_cast<int32>(Pattern.firstChips.size()), Record.FirstChips);
        TestEqual(Name + TEXT("chips of the second blow"), static_cast<int32>(Pattern.secondChips.size()), Record.SecondChips);
        TestEqual(Name + TEXT("crater"), Pattern.craterRadius, Record.Crater, 1.e-5);
        TestEqual(Name + TEXT("places"), Sum, Record.Sum, 2.e-3);
    }
    return true;
}

#endif
