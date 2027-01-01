#include "FrontRoomsCartons.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsOfficeKitLod.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "StaticMeshResources.h"

/**
 * The records boxes come in several forms. Whatever form a place picks, the player must meet the same obstacle there, at every visit and
 * at every level of detail.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCartonsTest, "FrontRooms.Office.Cartons",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsCartonsTest::RunTest(const FString&)
{
    const auto Load = [](const FString& Kit, int32 Level, const TCHAR* Node = nullptr)
    {
        const FString Name = FString::Printf(TEXT("%s_%s_LOD%d"), *Kit, Node ? Node : *Kit, Level);
        return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), *Kit, *Name, *Name));
    };
    const auto Triangles = [](const UStaticMesh& Mesh) { return Mesh.GetRenderData() ? Mesh.GetRenderData()->LODResources[0].GetNumTriangles() : 0; };
    int32 Models = 0;
    for (const auto& [Kit, Count] : {MakeTuple(TEXT("Kit_RecordsCarton"), 4), MakeTuple(TEXT("Kit_RecordsCarton_LidOff"), 2), MakeTuple(TEXT("Kit_RecordsCarton_Stack3"), 3),
        MakeTuple(TEXT("Kit_RecordsCarton_Stack5"), 3), MakeTuple(TEXT("Kit_RecordsCarton_Sagging"), 3), MakeTuple(TEXT("Kit_RecordsCarton_Plain"), 2)})
    {
        // The moving box stands in the title's stock rooms only, and they bring their own obstacles.
        const bool bOffice = FCString::Strcmp(Kit, TEXT("Kit_RecordsCarton_Plain")) != 0;
        // What the furnishing plan believes of a model is in its sidecar, and that is still Unity's.
        FString Text;
        TSharedPtr<FJsonObject> Sidecar;
        if (bOffice && !TestTrue(FString::Printf(TEXT("%s has its sidecar"), Kit),
            FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Office") / (FString(Kit) + TEXT(".json")))) &&
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Sidecar) && Sidecar)) return false;
        const auto Corner = [&](const TCHAR* Key)
        {
            const auto& At = Sidecar->GetArrayField(Key);
            return FVector(At[2]->AsNumber(), At[0]->AsNumber(), At[1]->AsNumber()) * 100.;
        };
        const FBox Room = bOffice ? FBox(Corner(TEXT("boundsMin")), Corner(TEXT("boundsMax"))).ExpandBy(FVector(.85, .85, .05)) : FBox(FVector(-25.), FVector(50.));
        const auto Forms = FrontRoomsCartons::FormsOf(FName(Kit));
        TestEqual(FString::Printf(TEXT("Forms of %s"), Kit), Forms.Num(), Count);
        const UStaticMesh* First = nullptr;
        for (const FName Form : Forms)
        {
            const FString Name = Form.ToString();
            int32 Before = MAX_int32;
            for (int32 Level = 0; Level < 3; ++Level, ++Models)
            {
                const UStaticMesh* Mesh = Load(Name, Level);
                if (!TestNotNull(FString::Printf(TEXT("%s, level %d"), *Name, Level), Mesh)) return false;
                TestTrue(Name + TEXT(" wears the boxes' own finish and nothing else"), Mesh->GetStaticMaterials().Num() == 1 && FrontRoomsCartons::WearsOwn(Mesh->GetMaterial(0)));
                TestTrue(Name + TEXT(" can fade"), Mesh->GetMaterial(0) && FPackageName::DoesPackageExist(FrontRoomsOfficeKitLod::FadeMaterialPath(*Mesh->GetMaterial(0)).GetLongPackageName()));
                TestTrue(Name + TEXT(" says of its faces what they are"), Mesh->GetNumUVChannels(0) >= 3);
                const int32 Now = Triangles(*Mesh);
                TestTrue(FString::Printf(TEXT("%s is lighter at level %d (%d, then %d)"), *Name, Level, Before, Now), Now > 0 && Now < Before);
                Before = Now;
                const FBox Size = Mesh->GetBoundingBox();
                TestTrue(FString::Printf(TEXT("%s, level %d, stays where the plan left room (%s in %s)"), *Name, Level, *Size.ToString(), *Room.ToString()),
                    Room.IsInsideOrOn(Size.Min) && Room.IsInsideOrOn(Size.Max));
            }
            if (!bOffice) continue;
            const UStaticMesh* Mesh = Load(Name, 0);
            if (!First) First = Mesh;
            const auto& Boxes = Mesh->GetBodySetup()->AggGeom.BoxElems;
            const auto& Same = First->GetBodySetup()->AggGeom.BoxElems;
            const auto& Authored = Sidecar->GetArrayField(TEXT("colliders"));
            TestTrue(Name + TEXT(" stops the player exactly like the first form"), Boxes.Num() == Authored.Num() && Boxes.Num() == Same.Num());
            for (int32 Index = 0; Index < FMath::Min3(Boxes.Num(), Same.Num(), Authored.Num()); ++Index)
            {
                const auto& Centre = Authored[Index]->AsObject()->GetArrayField(TEXT("centre"));
                const auto& Extent = Authored[Index]->AsObject()->GetArrayField(TEXT("size"));
                const auto Is = [&](const FKBoxElem& Box)
                {
                    return Box.Center.Equals(FVector(Centre[2]->AsNumber(), Centre[0]->AsNumber(), Centre[1]->AsNumber()) * 100., .01) &&
                        FVector(Box.X, Box.Y, Box.Z).Equals(FVector(Extent[2]->AsNumber(), Extent[0]->AsNumber(), Extent[1]->AsNumber()) * 100., .01);
                };
                TestTrue(FString::Printf(TEXT("%s, collision box %d is Unity's"), *Name, Index), Is(Boxes[Index]) && Is(Same[Index]));
            }
        }

        // Every place picks one, all of them come up, and a place never changes its mind or its form with the distance.
        TMap<FString, int32> Seen;
        UStaticMesh* Near = Load(Kit, 0);
        UStaticMesh* Far = Load(Kit, 2);
        constexpr int32 Side = 40;
        for (int32 X = 0; X < Side; ++X)
            for (int32 Y = 0; Y < Side; ++Y)
            {
                const FVector Place(X * 137.3 - 2011.7, Y * 151.9 + 23004.1, 0.);
                const UStaticMesh* Mesh = FrontRoomsCartons::At(Near, Place);
                FString Form = Mesh->GetName(), Away = FrontRoomsCartons::At(Far, Place)->GetName();
                ++Seen.FindOrAdd(Form);
                if (Mesh != FrontRoomsCartons::At(Near, Place) || !Form.RemoveFromEnd(TEXT("_LOD0")) || !Away.RemoveFromEnd(TEXT("_LOD2")) || Form != Away)
                    AddError(FString::Printf(TEXT("%s at %s is %s near by and %s far off"), Kit, *Place.ToString(), *Form, *Away));
            }
        TestEqual(FString::Printf(TEXT("Forms of %s that come up"), Kit), Seen.Num(), Count);
        for (const auto& Form : Seen)
            TestTrue(FString::Printf(TEXT("%s comes up %d times in %d places"), *Form.Key, Form.Value, Side * Side), Form.Value * Count > Side * Side * .8 && Form.Value * Count < Side * Side * 1.2);
    }
    UStaticMesh* Desk = Load(TEXT("Kit_OfficeDesk"), 0);
    TestTrue(TEXT("Nothing else changes"), Desk && FrontRoomsCartons::At(Desk, FVector(1., 2., 3.)) == Desk && FrontRoomsCartons::FormsOf(TEXT("Kit_OfficeDesk")).IsEmpty());
    AddInfo(FString::Printf(TEXT("%d meshes of boxes"), Models));
    return !HasAnyErrors();
}

#endif
