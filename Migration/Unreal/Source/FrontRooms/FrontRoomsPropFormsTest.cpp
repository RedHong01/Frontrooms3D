#include "FrontRoomsPropForms.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FrontRoomsOfficeKitLod.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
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
        const auto Forms = FrontRoomsPropForms::FormsOf(FName(Kit));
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
                TestTrue(Name + TEXT(" wears the boxes' own finish and nothing else"), Mesh->GetStaticMaterials().Num() == 1 && FrontRoomsPropForms::WearsOwn(Mesh->GetMaterial(0)));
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
                const UStaticMesh* Mesh = FrontRoomsPropForms::At(Near, Place);
                FString Form = Mesh->GetName(), Away = FrontRoomsPropForms::At(Far, Place)->GetName();
                ++Seen.FindOrAdd(Form);
                if (Mesh != FrontRoomsPropForms::At(Near, Place) || !Form.RemoveFromEnd(TEXT("_LOD0")) || !Away.RemoveFromEnd(TEXT("_LOD2")) || Form != Away)
                    AddError(FString::Printf(TEXT("%s at %s is %s near by and %s far off"), Kit, *Place.ToString(), *Form, *Away));
            }
        TestEqual(FString::Printf(TEXT("Forms of %s that come up"), Kit), Seen.Num(), Count);
        for (const auto& Form : Seen)
            TestTrue(FString::Printf(TEXT("%s comes up %d times in %d places"), *Form.Key, Form.Value, Side * Side), Form.Value * Count > Side * Side * .8 && Form.Value * Count < Side * Side * 1.2);
    }
    UStaticMesh* Desk = Load(TEXT("Kit_TentCard"), 0);
    TestTrue(TEXT("Nothing else changes"), Desk && FrontRoomsPropForms::At(Desk, FVector(1., 2., 3.)) == Desk && FrontRoomsPropForms::FormsOf(TEXT("Kit_TentCard")).IsEmpty());
    AddInfo(FString::Printf(TEXT("%d meshes of boxes"), Models));
    return !HasAnyErrors();
}

/**
 * Everything else that comes in forms: each has the levels, the sockets, the obstacle and the room of the model whose place it takes, and
 * can fade between its levels. What is made for this build alone is held to Unity's sidecar as well.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPropFormsTest, "FrontRooms.Office.PropForms",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPropFormsTest::RunTest(const FString&)
{
    const FString Root = TEXT("/Game/FrontRooms/UnityImported/Props/");
    TArray<FString> Folders;
    IFileManager::Get().FindFiles(Folders, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/UnityImported/Props/Kit_*__B")), false, true);
    TestTrue(TEXT("There are models with forms"), Folders.Num() > 6);
    const auto Levels = [&](const FString& Name)
    {
        TArray<UStaticMesh*> Found;
        for (int32 Level = 0; Level < 3; ++Level)
        {
            FString Asset = FString::Printf(TEXT("%s_%s_LOD%d"), *Name, *Name, Level);
            if (!FPackageName::DoesPackageExist(Root + Name / Asset))
            {
                // The same model in another colour keeps the first one's name inside.
                TArray<FString> Inside;
                IFileManager::Get().FindFiles(Inside, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/UnityImported/Props") / Name / FString::Printf(TEXT("%s_*_LOD%d.uasset"), *Name, Level)), true, false);
                if (Inside.Num() != 1) break;
                Asset = FPaths::GetBaseFilename(Inside[0]);
            }
            Found.Add(LoadObject<UStaticMesh>(nullptr, *(Root + Name / Asset + TEXT(".") + Asset)));
        }
        if (Found.IsEmpty()) Found.Add(LoadObject<UStaticMesh>(nullptr, *(Root + Name / Name + TEXT(".") + Name)));
        return Found;
    };
    int32 Meshes = 0;
    for (const FString& Folder : Folders)
    {
        const FString Kit = Folder.LeftChop(3);
        const TArray<FName> Forms = FrontRoomsPropForms::FormsOf(FName(Kit));
        if (!TestTrue(Kit + TEXT(" has forms"), Forms.Num() > 1)) continue;
        const TArray<UStaticMesh*> First = Levels(Kit);
        if (!TestTrue(Kit + TEXT(" is there"), !First.Contains(nullptr))) continue;
        FString Text;
        TSharedPtr<FJsonObject> Sidecar;
        if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Office") / (Kit + TEXT(".json")))))
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Sidecar);
        for (const FName Form : Forms)
        {
            const FString Name = Form.ToString();
            const TArray<UStaticMesh*> Same = Levels(Name);
            if (!TestTrue(FString::Printf(TEXT("%s has %d levels, %s %d"), *Name, Same.Num(), *Kit, First.Num()), Same.Num() == First.Num() && !Same.Contains(nullptr))) continue;
            for (int32 Level = 0; Level < Same.Num(); ++Level, ++Meshes)
            {
                const UStaticMesh* Mesh = Same[Level];
                for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
                {
                    if (!TestTrue(FString::Printf(TEXT("%s, level %d, has its finish %s"), *Name, Level, *Slot.MaterialSlotName.ToString()), Slot.MaterialInterface && !Slot.MaterialInterface->GetName().StartsWith(TEXT("WorldGrid")))) continue;
                    if (Sidecar && Same.Num() > 1)
                        TestTrue(FString::Printf(TEXT("%s can fade in %s"), *Name, *Slot.MaterialInterface->GetName()),
                            FPackageName::DoesPackageExist(FrontRoomsOfficeKitLod::FadeMaterialPath(*Slot.MaterialInterface).GetLongPackageName()));
                }
                if (Sidecar)
                {
                    const auto Corner = [&](const TCHAR* Key)
                    {
                        const auto& At = Sidecar->GetArrayField(Key);
                        return FVector(At[2]->AsNumber(), At[0]->AsNumber(), At[1]->AsNumber()) * 100.;
                    };
                    const FBox Size = Mesh->GetBoundingBox(), Room = FBox(Corner(TEXT("boundsMin")), Corner(TEXT("boundsMax"))).ExpandBy(FVector(2.6, 2.6, .6));
                    TestTrue(FString::Printf(TEXT("%s, level %d, stays where the plan left room (%s in %s)"), *Name, Level, *Size.ToString(), *Room.ToString()),
                        Room.IsInsideOrOn(Size.Min) && Room.IsInsideOrOn(Size.Max));
                }
            }
            const UStaticMesh* Mesh = Same[0];
            const auto Boxes = [](const UStaticMesh* Of) { return Of->GetBodySetup() ? Of->GetBodySetup()->AggGeom.BoxElems : TArray<FKBoxElem>(); };
            const TArray<FKBoxElem> Mine = Boxes(Mesh), Theirs = Boxes(First[0]);
            bool bSame = Mine.Num() == Theirs.Num();
            for (int32 Index = 0; bSame && Index < Mine.Num(); ++Index)
                bSame = Mine[Index].Center.Equals(Theirs[Index].Center, .01) && FVector(Mine[Index].X, Mine[Index].Y, Mine[Index].Z).Equals(FVector(Theirs[Index].X, Theirs[Index].Y, Theirs[Index].Z), .01);
            TestTrue(Name + TEXT(" stops the player exactly like the first form"), bSame);
            if (Sidecar) TestEqual(Name + TEXT(" has Unity's collision boxes"), Mine.Num(), Sidecar->GetArrayField(TEXT("colliders")).Num());
            bool bSockets = Mesh->Sockets.Num() == First[0]->Sockets.Num();
            for (const UStaticMeshSocket* Socket : First[0]->Sockets)
            {
                const UStaticMeshSocket* Found = Mesh->FindSocket(Socket->SocketName);
                bSockets &= Found && Found->RelativeLocation.Equals(Socket->RelativeLocation, .01) && Found->RelativeRotation.Equals(Socket->RelativeRotation, .01);
            }
            TestTrue(Name + TEXT(" has the sockets of the first form"), bSockets);
        }
        // All of them come up, and a place shows the same one from near and from far.
        TSet<FString> Seen;
        for (int32 Index = 0; Index < 240; ++Index)
        {
            const FVector Place((Index % 16) * 137.3 - 2011.7, (Index / 16) * 151.9 + 23004.1, 0.);
            const FString Near = FPackageName::GetShortName(FPackageName::GetLongPackagePath(FrontRoomsPropForms::At(First[0], Place)->GetOutermost()->GetName()));
            const FString Far = FPackageName::GetShortName(FPackageName::GetLongPackagePath(FrontRoomsPropForms::At(First.Last(), Place)->GetOutermost()->GetName()));
            if (Near != Far) AddError(FString::Printf(TEXT("%s is %s near by and %s far off"), *Kit, *Near, *Far));
            Seen.Add(Near);
        }
        TestEqual(FString::Printf(TEXT("Forms of %s that come up"), *Kit), Seen.Num(), Forms.Num());
    }
    AddInfo(FString::Printf(TEXT("%d models with forms, %d meshes"), Folders.Num(), Meshes));
    return !HasAnyErrors();
}

/**
 * Every model that was made anew for this build (its FBX lies in SourceArt) against what Unity knows of the model whose place it takes:
 * the same obstacle, the same sockets, the same room, as many levels, and a finish on every slot. The layout, the ways through and the
 * lines of sight are made from those numbers.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPropModelsTest, "FrontRooms.Office.PropModels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPropModelsTest::RunTest(const FString&)
{
    const FString Root = TEXT("/Game/FrontRooms/UnityImported/Props/"), Unity = FPaths::ProjectDir() / TEXT("../../Assets/Resources/Props/Models");
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files, *(FPaths::ProjectDir() / TEXT("SourceArt/Assets/Resources/Props/Models/Kit_*.fbx")), true, false);
    TestTrue(TEXT("There are models made for this build"), Files.Num() > 40);
    int32 Checked = 0;
    for (const FString& File : Files)
    {
        const FString Name = FPaths::GetBaseFilename(File);
        FString Kit = Name, Text;
        if (int32 At; Kit.FindLastChar(TEXT('_'), At) && Name.Mid(At - 1, 2) == TEXT("__")) Kit.LeftInline(At - 1);
        TSharedPtr<FJsonObject> Sidecar;
        // Some are pieces that only this build has.
        if (!FFileHelper::LoadFileToString(Text, *(Unity / (Kit + TEXT(".json")))) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Sidecar) || !Sidecar) continue;
        const auto Number = [&](const TCHAR* Key) { double Value = 0.; Sidecar->TryGetNumberField(Key, Value); return Value; };
        const int32 Wanted = 1 + (Number(TEXT("trianglesLod1")) > 0.) + (Number(TEXT("trianglesLod2")) > 0.);
        TArray<UStaticMesh*> Levels;
        for (int32 Level = 0; Level < 3; ++Level)
        {
            FString Asset = FString::Printf(TEXT("%s_%s_LOD%d"), *Name, *Name, Level);
            if (!FPackageName::DoesPackageExist(Root + Name / Asset))
            {
                // The same model in another colour keeps the first one's name inside.
                TArray<FString> Found;
                IFileManager::Get().FindFiles(Found, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/UnityImported/Props") / Name / FString::Printf(TEXT("%s_*_LOD%d.uasset"), *Name, Level)), true, false);
                if (Found.Num() == 1) Asset = FPaths::GetBaseFilename(Found[0]);
            }
            if (FPackageName::DoesPackageExist(Root + Name / Asset)) Levels.Add(LoadObject<UStaticMesh>(nullptr, *(Root + Name / Asset + TEXT(".") + Asset)));
        }
        if (Levels.IsEmpty() && FPackageName::DoesPackageExist(Root + Name / Name)) Levels.Add(LoadObject<UStaticMesh>(nullptr, *(Root + Name / Name + TEXT(".") + Name)));
        if (!TestTrue(FString::Printf(TEXT("%s has %d levels, Unity %d"), *Name, Levels.Num(), Wanted), Levels.Num() == Wanted && !Levels.Contains(nullptr))) continue;
        ++Checked;
        const auto Point = [](const TArray<TSharedPtr<FJsonValue>>& At) { return FVector(At[2]->AsNumber(), At[0]->AsNumber(), At[1]->AsNumber()) * 100.; };
        FBox Room = FBox(Point(Sidecar->GetArrayField(TEXT("boundsMin"))), Point(Sidecar->GetArrayField(TEXT("boundsMax")))).ExpandBy(FVector(2.6, 2.6, .9));
        // Its middle board reaches over the short piece beside it (BOARDS in unreal_station_counter.py).
        if (Kit == TEXT("Kit_StationCounter_Run120")) Room.Min.Y -= 28.;
        const double Unitys[] = {Number(TEXT("triangles")), Number(TEXT("trianglesLod1")), Number(TEXT("trianglesLod2"))};
        int32 Before = MAX_int32;
        for (int32 Level = 0; Level < Levels.Num(); ++Level)
        {
            const int32 Now = Levels[Level]->GetRenderData() ? Levels[Level]->GetRenderData()->LODResources[0].GetNumTriangles() : 0;
            TestTrue(FString::Printf(TEXT("%s is lighter at level %d (%d, then %d)"), *Name, Level, Before, Now), Now > 0 && (Now < Before || Level > 0 && Now == Before && Unitys[Level] == Unitys[Level - 1]));
            Before = Now;
            const FBox Size = Levels[Level]->GetBoundingBox();
            TestTrue(FString::Printf(TEXT("%s, level %d, stays in Unity's room (%s in %s)"), *Name, Level, *Size.ToString(), *Room.ToString()), Room.IsInsideOrOn(Size.Min) && Room.IsInsideOrOn(Size.Max));
            for (const FStaticMaterial& Slot : Levels[Level]->GetStaticMaterials())
            {
                TestTrue(FString::Printf(TEXT("%s, level %d, has the finish %s"), *Name, Level, *Slot.MaterialSlotName.ToString()),
                    Slot.MaterialInterface && Slot.MaterialInterface->GetPathName().StartsWith(TEXT("/Game/")));
                if (FrontRoomsPropForms::WearsOwn(Slot.MaterialInterface))
                    TestTrue(FString::Printf(TEXT("%s, level %d, has the channels that %s reads"), *Name, Level, *Slot.MaterialSlotName.ToString()), Levels[Level]->GetNumUVChannels(0) >= 3);
            }
        }
        const UStaticMesh* Near = Levels[0];
        const TArray<FKBoxElem> Boxes = Near->GetBodySetup() ? Near->GetBodySetup()->AggGeom.BoxElems : TArray<FKBoxElem>();
        const auto& Authored = Sidecar->GetArrayField(TEXT("colliders"));
        bool bSame = Boxes.Num() == Authored.Num();
        for (int32 Index = 0; bSame && Index < Boxes.Num(); ++Index)
        {
            const FVector Extent = Point(Authored[Index]->AsObject()->GetArrayField(TEXT("size")));
            bSame = Boxes[Index].Center.Equals(Point(Authored[Index]->AsObject()->GetArrayField(TEXT("centre"))), .05) && FVector(Boxes[Index].X, Boxes[Index].Y, Boxes[Index].Z).Equals(Extent, .05);
        }
        TestTrue(FString::Printf(TEXT("%s stops the player like Unity's (%d boxes, Unity %d)"), *Name, Boxes.Num(), Authored.Num()), bSame);
        const TArray<TSharedPtr<FJsonValue>>* Anchors = nullptr;
        if (Sidecar->TryGetArrayField(TEXT("anchors"), Anchors))
            for (const auto& Value : *Anchors)
            {
                const FString Anchor = Value->AsObject()->GetStringField(TEXT("name"));
                const UStaticMeshSocket* Socket = Near->FindSocket(FName(Anchor));
                TestTrue(FString::Printf(TEXT("%s has Unity's socket %s"), *Name, *Anchor), Socket && Socket->RelativeLocation.Equals(Point(Value->AsObject()->GetArrayField(TEXT("pos"))), .05));
            }
    }
    AddInfo(FString::Printf(TEXT("%d of %d models held against Unity's"), Checked, Files.Num()));
    return !HasAnyErrors();
}

#endif
