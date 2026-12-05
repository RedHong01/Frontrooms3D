#include "FrontRoomsSidecarImporter.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSidecarLodTest, "FrontRooms.Migration.SidecarLod",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSidecarLodTest::RunTest(const FString& Parameters)
{
    const FString Directory = FPaths::ProjectIntermediateDir() / TEXT("SidecarTests") / FGuid::NewGuid().ToString();
    if (!IFileManager::Get().MakeDirectory(*Directory, true))
    {
        AddError(TEXT("Could not create the sidecar fixture directory"));
        return false;
    }
    ON_SCOPE_EXIT { IFileManager::Get().DeleteDirectory(*Directory, false, true); };
    const FString Sidecar = Directory / TEXT("CradleFixture.json");
    const FString Fields = TEXT("{\"name\":\"CradleFixture\",\"frontAxis\":\"+Z\",\"placement\":\"DeskTop\",")
        TEXT("\"boundsMin\":[-0.048,0,-0.069],\"boundsMax\":[0.048,0.08,0.055],")
        TEXT("\"footprintCentre\":[0,-0.007],\"footprintSize\":[0.096,0.124],\"triangles\":1876,")
        TEXT("\"noCollider\":true,\"colliders\":[],\"anchors\":[],");
    TArray<FFrontRoomsSidecarRecord> Records;
    FFrontRoomsSidecarImportReport Report;
    auto LoadFixture = [&](const TCHAR* LodFields)
    {
        if (!FFileHelper::SaveStringToFile(Fields + LodFields + TEXT("}"), *Sidecar))
        {
            AddError(TEXT("Could not write the sidecar fixture"));
            return false;
        }
        return FFrontRoomsSidecarImporter::LoadDirectory(Directory, Records, Report, 1);
    };

    if (TestTrue(TEXT("Distance-only phone metadata loads"), LoadFixture(TEXT("\"lodDistances\":[1.5,4,16]"))))
    {
        TestEqual(TEXT("All distances are retained"), Records[0].LodDistances.Num(), 3);
        TestTrue(TEXT("No screen size ratios are synthesized"), Records[0].LodRatios.IsEmpty());
    }
    if (TestTrue(TEXT("Legacy ratios and null sentinels load"),
        LoadFixture(TEXT("\"lodDistances\":[1.5,4,null],\"lodRatios\":[1,0.25,null]"))))
    {
        TestEqual(TEXT("Authored ratio is retained"), Records[0].LodRatios[1], 0.25f);
        TestEqual(TEXT("Null distance is retained as the infinite distance sentinel"), Records[0].LodDistances[2], -1.0f);
        TestEqual(TEXT("Null ratio is retained as the non-exported LOD sentinel"), Records[0].LodRatios[2], -1.0f);
    }
    TestTrue(TEXT("Zero is a legacy cull sentinel"), LoadFixture(TEXT("\"lodDistances\":[3,9,0]")));
    TestFalse(TEXT("Ratios alone are invalid"), LoadFixture(TEXT("\"lodRatios\":[0.25]")));
    TestFalse(TEXT("A negative trailing distance is invalid"), LoadFixture(TEXT("\"lodDistances\":[1.5,-0.5],\"lodRatios\":[0.25]")));
    return true;
}

#endif
