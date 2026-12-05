#include "FrontRoomsProceduralWorld.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWallFixturesWorldTest, "FrontRooms.WallFixtures.ChunkParity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWallFixturesWorldTest::RunTest(const FString&)
{
    using namespace frontrooms::wallfixture;
    FString Path;
    const bool bHasOracle = FParse::Value(FCommandLine::Get(),TEXT("WallFixtureOracle="),Path);
    TSharedPtr<FJsonObject> Oracle;
    if (bHasOracle)
    {
        FString Text;
        if (!FFileHelper::LoadFileToString(Text,*Path) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text),Oracle)
            || !Oracle || Oracle->GetStringField(TEXT("schema")) != TEXT("frontrooms.unreal.wall-fixtures-oracle"))
        {
            AddError(TEXT("Could not read the Unity wall fixture oracle"));
            return false;
        }
    }
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Wall fixture world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Map = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!Map) return false;
    Map->Seed=2554;
    Map->Tier=1;
    Map->ChunkRadius=2;
    Map->bFollowPlayer=false;
    Map->bUseAuthoredModules=true;
    Map->bUseReceptionOpening=true;
    Map->bUseExitSequence=true;
    // The seed-2554 oracle entered from title room 2, with physical slot 0 still loaded.
    // UE centimetres: Unity stream centre x=256.5 m, door z=30 m, oldest rear z=-6 m.
    Map->ConfigureTitleHandoff(FVector(2400.,25650.,162.),3000.f,-600.f);
    if (!Map->PrepareOpening()) return false;
    const auto ReadGrid = [](const TSharedPtr<FJsonObject>& Obj) {
        return FIntPoint(Obj->GetIntegerField(TEXT("x")), Obj->GetIntegerField(TEXT("y")));
    };
    FIntPoint Center(18,-7);
    if (Oracle)
    {
        FIntPoint Low(MAX_int32,MAX_int32), High(MIN_int32,MIN_int32);
        for (const auto& V : Oracle->GetArrayField(TEXT("chunks")))
        {
            const auto C=ReadGrid(V->AsObject()->GetObjectField(TEXT("coord")));
            Low.X=FMath::Min(Low.X,C.X); Low.Y=FMath::Min(Low.Y,C.Y);
            High.X=FMath::Max(High.X,C.X); High.Y=FMath::Max(High.Y,C.Y);
        }
        Center=(Low+High)/2;
    }
    const FVector Eye=Map->GetActorTransform().TransformPosition(FVector((Center.Y+.5)*2400.,(Center.X+.5)*2400.,87.5));
    if (!TestTrue(TEXT("Generate entire live campaign footprint"),Map->RefreshAtWorldLocation(Eye))) return false;
    if (!Oracle)
    {
        const auto* Chunk=Map->GetWallDevices(Center);
        return TestTrue(TEXT("Loaded walls actually own planned fixtures and usable meshes"),Chunk && !Chunk->Fixtures.empty()
            && FrontRoomsWallFixtureVisuals::GetCounts(Chunk->Visuals).ResolvedKits>0);
    }

    auto Vec = [](const TSharedPtr<FJsonObject>& O, const TCHAR* Field, Point Actual) {
        const auto& V=O->GetObjectField(Field);
        return FMath::Abs(Actual.x-V->GetNumberField(TEXT("x"))) < .0001 &&
            FMath::Abs(Actual.y-V->GetNumberField(TEXT("y"))) < .0001 && FMath::Abs(Actual.z-V->GetNumberField(TEXT("z"))) < .0001;
    };
    int32 FaceMismatch=0, FixtureMismatch=0, VisibilityMismatch=0, CountMismatch=0;
    int32 FacesChecked=0, FixturesChecked=0, Hidden=0;
    for (const auto& Entry: Oracle->GetArrayField(TEXT("chunks")))
    {
        const auto& Json=Entry->AsObject();
        const FIntPoint C=ReadGrid(Json->GetObjectField(TEXT("coord")));
        const auto* Chunk=Map->GetWallDevices(C);
        if (!Chunk) {++CountMismatch; continue;}
        const auto& RawFaces=Json->GetArrayField(TEXT("faces"));
        const auto& RawIds=Json->GetArrayField(TEXT("faceEdgeIdHex"));
        const auto& RawFixtures=Json->GetArrayField(TEXT("fixtures"));
        const auto& RawMask=Json->GetArrayField(TEXT("visibleMask"));
        if (int32(Chunk->Faces.size()) != RawFaces.Num() || int32(Chunk->Fixtures.size()) != RawFixtures.Num()
            || Chunk->ExtraCount != Json->GetIntegerField(TEXT("extraCount")))
        {
            if (CountMismatch<8) AddInfo(FString::Printf(TEXT("chunk %s faces %d/%d fixtures %d/%d extras %d/%d"),*C.ToString(),
                int32(Chunk->Faces.size()),RawFaces.Num(),int32(Chunk->Fixtures.size()),RawFixtures.Num(),
                Chunk->ExtraCount,Json->GetIntegerField(TEXT("extraCount"))));
            for (int32 K = int32(Chunk->Fixtures.size()) - Chunk->ExtraCount; K < int32(Chunk->Fixtures.size()); ++K)
            {
                const auto& F = Chunk->Fixtures[K];
                AddInfo(FString::Printf(TEXT("extra at chunk %s #%d kit %d face %d local (%.3f,%.3f,%.3f)"),
                    *C.ToString(),K,int(F.kit),F.face,F.position.x,F.position.y,F.position.z));
            }
            ++CountMismatch;
        }
        for (int32 I=0; I<FMath::Min(RawFaces.Num(),int32(Chunk->Faces.size())); ++I)
        {
            const auto& F=Chunk->Faces[I];
            const auto& J=RawFaces[I]->AsObject();
            const auto Eq=[&](const TCHAR* K, float N) {return FMath::Abs(J->GetNumberField(K)-N)<.0001;};
            const auto Cell=ReadGrid(J->GetObjectField(TEXT("cell"))), Zone=ReadGrid(J->GetObjectField(TEXT("zone")));
            if (uint64(F.edgeId)!=FCString::Strtoui64(*RawIds[I]->AsString(),nullptr,16)
                || !Vec(J,TEXT("start"),F.start) || !Vec(J,TEXT("direction"),F.direction) || !Vec(J,TEXT("normal"),F.normal)
                || !Eq(TEXT("length"),F.length) || !Eq(TEXT("openFrom"),F.openFrom) || !Eq(TEXT("openTo"),F.openTo)
                || !Eq(TEXT("openBottom"),F.openBottom) || !Eq(TEXT("openTop"),F.openTop) || !Eq(TEXT("ceiling"),F.ceiling)
                || !Eq(TEXT("baseTop"),F.baseTop) || !Eq(TEXT("side"),F.side) || !Eq(TEXT("kind"),int(F.kind))
                || !Eq(TEXT("theme"),int(F.theme)) || !Eq(TEXT("height"),int(F.height)) || !Eq(TEXT("room"),F.room)
                || Zone!=FIntPoint(F.zone.x,F.zone.y) || Cell!=FIntPoint(F.cell.x,F.cell.y)
                || F.foreign!=J->GetBoolField(TEXT("foreign")) || F.zoneBorder!=J->GetBoolField(TEXT("zoneBorder"))) {
                if (FaceMismatch<3) AddInfo(FString::Printf(TEXT("face mismatch %s #%d: cell %d,%d expected %s, kind %d height %.2f trim %.2f"),
                    *C.ToString(),I,F.cell.x,F.cell.y,*Cell.ToString(),int(F.kind),F.ceiling,F.baseTop));
                ++FaceMismatch;
            }
            ++FacesChecked;
        }
        for (int32 I=0; I<FMath::Min(RawFixtures.Num(),int32(Chunk->Fixtures.size())); ++I)
        {
            const auto& F=Chunk->Fixtures[I];
            const auto& J=RawFixtures[I]->AsObject();
            const auto Eq=[&](const TCHAR* K,float N){return FMath::Abs(J->GetNumberField(K)-N)<.0001;};
            if (!Vec(J,TEXT("position"),F.position) || !Vec(J,TEXT("normal"),F.normal) || !Eq(TEXT("kit"),int(F.kit))
                || !Eq(TEXT("face"),F.face) || !Eq(TEXT("cls"),int(F.cls)) || !Eq(TEXT("plate"),int(F.plate))
                || !Eq(TEXT("device"),int(F.device)) || !Eq(TEXT("flags"),F.flags) || !Eq(TEXT("roll"),F.roll)
                || !Eq(TEXT("tilt"),F.tilt) || !Eq(TEXT("screwRoll"),F.screwRoll) || !Eq(TEXT("along"),F.along))
            {
                if (FixtureMismatch<3) AddInfo(FString::Printf(TEXT("fixture mismatch %s #%d face %d/%d kit %d/%d"),*C.ToString(),I,F.face,
                    J->GetIntegerField(TEXT("face")),int(F.kit),J->GetIntegerField(TEXT("kit"))));
                ++FixtureMismatch;
            }
            bool Visible;
            if (!RawMask[I]->TryGetBool(Visible)) Visible=RawMask[I]->AsNumber()!=0;
            if (Visible==bool(Chunk->Hidden[I])) ++VisibilityMismatch;
            Hidden+=Chunk->Hidden[I]?1:0;
            ++FixturesChecked;
        }
    }
    AddInfo(FString::Printf(TEXT("Compared %d real faces, %d real fixtures, %d occluded"),FacesChecked,FixturesChecked,Hidden));
    TestEqual(TEXT("World chunk face, fixture and extra counts"),CountMismatch,0);
    TestEqual(TEXT("Generated wall geometry, cells, zones and openings"),FaceMismatch,0);
    TestEqual(TEXT("Generated kits, poses, finishes, wear, original order"),FixtureMismatch,0);
    TestEqual(TEXT("Cross-chunk and furniture visibility"),VisibilityMismatch,0);
    return !HasAnyErrors();
}
#endif
