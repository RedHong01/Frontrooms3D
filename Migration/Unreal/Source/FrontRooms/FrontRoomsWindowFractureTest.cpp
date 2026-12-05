#include "FrontRoomsWindowFracture.h"
#include "FrontRoomsGlassFoilMesh.h"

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
    if (!TestTrue(TEXT("A compatible native library generated the authored glass"), Data.IsValid())) return false;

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
        UStaticMesh* Mesh = BuildFrontRoomsGlassStage(GetTransientPackage(), Case.Data, Material, Material);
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
    UStaticMesh* FoilMesh = BuildFrontRoomsGlassStage(GetTransientPackage(), Foiled, Material, Material, Material);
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

#endif
