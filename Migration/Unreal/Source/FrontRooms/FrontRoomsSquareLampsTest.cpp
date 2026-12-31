#include "FrontRoomsSquareLamps.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPairStrip.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsTitleSquareLamps.h"
#include "FrontRoomsTitleVignetteArt.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsWallRows.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"

#include "Algo/Accumulate.h"
#include "Algo/AnyOf.h"
#include "Algo/Count.h"
#include "Algo/Find.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Dom/JsonObject.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "MaterialCachedData.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    using namespace frontrooms::migration;
    using namespace FrontRoomsProceduralLighting;

    UStaticMesh* TrofferPart(const TCHAR* Kit, const TCHAR* Part)
    {
        const FString Name = FString::Printf(TEXT("Troffer_%s_%s"), Kit, Part);
        return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_%s/%s.%s"),
            Kit, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

    /** The source's fitted light of a pair over its lamp's intensity (FrontRoomsPairLight.hlsl). Metres in the source's axes. */
    float SourcePair(const FVector3f& D, const FVector3f& N, float Range)
    {
        const float Squared = FMath::Max(D.SizeSquared(), 1e-4f);
        const float Window = FMath::Square(FMath::Clamp(1.f - FMath::Square(Squared / (Range * Range)), 0.f, 1.f));
        const float Cone = FMath::Clamp((D.Y / FMath::Sqrt(Squared) - .156434f) / (.207912f - .156434f), 0.f, 1.f);
        const float InCone = Cone * Cone * (3.f - 2.f * Cone);
        const float Y = D.Y + .06f;
        FVector3f Sum = FVector3f::ZeroVector;
        for (const float Z : {D.Z - .6f, D.Z + .6f})
        {
            const FVector3f ToLens(D.X, Y, Z);
            if (N.Dot(ToLens) <= 0.f) continue;
            const float Distance = FMath::Sqrt(ToLens.SizeSquared() + .12f);
            Sum += ToLens * (FMath::Pow(FMath::Clamp(Y / Distance, 0.f, 1.f), 1.25f) / (Distance * Distance * Distance));
        }
        const float Lit = FMath::Max(N.Dot(Sum * (.5f * 1.274f * Window)), 0.f);
        const float Flat = D.X * D.X + D.Z * D.Z;
        const bool bTop = N.Y > -.95f && Flat < 36.f && D.Y > -.1f && D.Y < 1.f;
        return Lit * InCone + (bTop ? FMath::Min(Lit, 1.f) * (1.f - InCone) * FMath::Clamp((1.f - D.Y - .06f) * 4.f, 0.f, 1.f) *
            FMath::Clamp((36.f - Flat) / 14.f, 0.f, 1.f) : 0.f);
    }

    /**
     * What the engine makes of the painted pair: the spot's candela and cone, the light function, the surface's cosine, distance and range,
     * and the ambient's strip below the ceiling.
     */
    float PaintedPair(const FVector3f& D, const FVector3f& N, float Range)
    {
        const auto Cosine = [](float Degrees) { return FMath::Cos(FMath::DegreesToRadians(Degrees)); };
        const float Edge = Cosine(FrontRoomsSquareLamps::OuterDegrees), Even = Cosine(FrontRoomsSquareLamps::PairInnerDegrees);
        const float Squared = FMath::Max(D.SizeSquared(), 1e-4f);
        const float Cone = FMath::Square(FMath::Clamp((D.Y / FMath::Sqrt(Squared) - Edge) / (Even - Edge), 0.f, 1.f));
        const float Window = FMath::Square(FMath::Clamp(1.f - FMath::Square(Squared / (Range * Range)), 0.f, 1.f));
        return FrontRoomsSquareLamps::Headroom * FrontRoomsSquareLamps::Share(D, N) * Cone *
            FMath::Max(N.Dot(D) / FMath::Sqrt(Squared), 0.f) / Squared * Window + FrontRoomsSquareLamps::Strip(D, N, Range);
    }

    /** The lowest shadow quality draws no light functions. */
    struct FNoLightFunctions : FNoncopyable
    {
        IConsoleVariable* const Quality = IConsoleManager::Get().FindConsoleVariable(TEXT("r.LightFunctionQuality"));
        const FName Tag{TEXT("FrontRooms.NoLightFunctions")};

        FNoLightFunctions() { Quality->Set(0, IConsoleVariable::FSetContext(ECVF_SetByConsole, Tag)); }
        ~FNoLightFunctions() { Quality->Unset(ECVF_SetByConsole, Tag); }
    };

    struct FLampWorld
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
        AActor* Owner = nullptr;
        USceneComponent* Root = nullptr;

        FLampWorld()
        {
            if (!World) return;
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Owner = World->SpawnActor<AActor>();
            Root = NewObject<USceneComponent>(Owner);
            Owner->SetRootComponent(Root);
            Root->RegisterComponent();
        }
        ~FLampWorld()
        {
            if (!World) return;
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSquareKit, "FrontRooms.Lamps.SquareKit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSquareKit::RunTest(const FString&)
{
    const auto Kit = FrontRoomsSquareLamps::LoadKit();
    if (!TestTrue(TEXT("The L11 kit is imported and its materials are baked"), Kit.IsComplete())) return false;
    TestTrue(TEXT("The square lamps are on by default"), FrontRoomsSquareLamps::Enabled());
    struct FPart
    {
        const TCHAR* Name;
        FVector Size;
        double Top;
        const TCHAR* Material;
    };
    const FPart Parts[] = {
        {TEXT("Lens"), FVector(52.4, 51., 1.95), 2.05, TEXT("M_Troffer_L11_Lens")},
        {TEXT("Housing_L0"), FVector(62.4, 62.4, 4.73), 4.5, TEXT("M_Troffer_Trim")},
        {TEXT("Housing_L1"), FVector(62.4, 62.4, 0.), 0., TEXT("M_Troffer_Trim")},
        {TEXT("Housing_L2"), FVector(62.4, 62.4, 0.), 0., TEXT("M_Troffer_Trim")},
        {TEXT("Phone"), FVector(62.4, 62.4, 0.), 0., nullptr},
        {TEXT("Soil"), FVector(74.4, 92.4, 0.), -.1, TEXT("M_Troffer_L11_Soil")}
    };
    for (const auto& Part : Parts)
    {
        const auto* Mesh = TrofferPart(TEXT("L11"), Part.Name);
        const auto* Long = TrofferPart(TEXT("L03"), Part.Name);
        if (!TestTrue(FString::Printf(TEXT("%s is imported"), Part.Name), Mesh && Long)) continue;
        const FBox Box = Mesh->GetBoundingBox();
        const FVector Size = Box.GetSize();
        AddInfo(FString::Printf(TEXT("%s: %s cm, top %.3f, %d triangles, long lamp %d."), Part.Name, *Size.ToString(), Box.Max.Z,
            Mesh->GetNumTriangles(0), Long->GetNumTriangles(0)));
        TestTrue(FString::Printf(TEXT("%s keeps the source's size and stands over its own middle"), Part.Name),
            FMath::IsNearlyEqual(Size.X, Part.Size.X, .02) && FMath::IsNearlyEqual(Size.Y, Part.Size.Y, .02) &&
            FMath::Abs(Box.GetCenter().X) < .02 && FMath::Abs(Box.GetCenter().Y) < .02 &&
            (Part.Top == 0. || (FMath::IsNearlyEqual(Size.Z, Part.Size.Z, .02) && FMath::IsNearlyEqual(Box.Max.Z, Part.Top, .02))));
        TestEqual(FString::Printf(TEXT("%s has the long lamp's detail"), Part.Name), Mesh->GetNumTriangles(0), Long->GetNumTriangles(0));
        const auto* Body = Mesh->GetBodySetup();
        TestTrue(FString::Printf(TEXT("%s has no collision, like the source"), Part.Name), !Body || Body->AggGeom.GetElementCount() == 0);
        const auto* Material = Mesh->GetMaterial(0);
        TestTrue(FString::Printf(TEXT("%s has one slot with its own material"), Part.Name), Mesh->GetStaticMaterials().Num() == 1 &&
            (!Part.Material || (Material && Material->GetName() == Part.Material)));
    }
    TestTrue(TEXT("The lens takes each lamp's own light"), Kit.LensMaterial->GetCachedExpressionData().bHasPerInstanceCustomData);
    for (const auto& [Name, bSrgb] : {TPair<const TCHAR*, bool>(TEXT("Troffer_L11_LensDepth"), true), TPair<const TCHAR*, bool>(TEXT("Troffer_L11_LensGain"), false)})
    {
        const auto* Found = Algo::FindByPredicate(Kit.LensMaterial->GetReferencedTextures(),
            [Name](const auto& Item) { return Item && Item->GetFName() == Name; });
        const auto* Map = Found ? Cast<UTexture2D>(Found->Get()) : nullptr;
        if (!TestNotNull(FString::Printf(TEXT("The lens draws its inside from %s"), Name), Map)) continue;
        TestTrue(FString::Printf(TEXT("%s keeps the source's form"), Name), Map->SRGB == bSrgb && Map->CompressionSettings == TC_EditorIcon &&
            Map->GetNumMips() == 1 && Map->AddressX == TA_Clamp && Map->AddressY == TA_Clamp);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSquareCells, "FrontRooms.Lamps.SquareCells",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSquareCells::RunTest(const FString&)
{
    const FLampWorld Test;
    if (!TestNotNull(TEXT("Square lamp test world"), Test.World)) return false;
    AActor& Owner = *Test.Owner;
    USceneComponent& Root = *Test.Root;
    const auto Instance = [](const FFixture& Fixture, int32 Index, FVector& Location, TArray<float>& Drive)
    {
        const auto* Lens = Fixture.Lens.Get();
        FTransform At;
        if (!Lens || !Lens->GetInstanceTransform(Index, At)) return false;
        Location = At.GetLocation();
        const int32 Floats = Lens->NumCustomDataFloats;
        Drive = TArray<float>(Lens->PerInstanceSMCustomData.GetData() + Index * Floats, Floats);
        return At.GetRotation().IsIdentity(1e-4);
    };

    int32 Pairs = 0, Rekindled = 0, Tall = 0, LowOffice = 0;
    int32 Kinds = 0, Places = 0, States = 0, Lenses = 0, Hangs = 0, Parts = 0;
    for (const int32 Seed : {2554, 20388, 20656951})
    {
        MapGenerator Generator(Seed);
        for (int32 Y = -2; Y <= 2; ++Y)
        for (int32 X = -2; X <= 2; ++X)
        {
            const ChunkSnapshot Snapshot = Generator.Generate(GridCoord{X, Y});
            FChunk Square, Long;
            ON_SCOPE_EXIT
            {
                DestroyChunk(Owner, Square);
                DestroyChunk(Owner, Long);
            };
            {
                const FrontRoomsSquareLamps::FForTest Lamps(false);
                BuildChunk(Owner, Root, Snapshot, Generator, Long);
            }
            const FrontRoomsSquareLamps::FForTest Lamps(true);
            BuildChunk(Owner, Root, Snapshot, Generator, Square);
            if (!TestEqual(TEXT("Both lamps hang over the same cells"), Square.Fixtures.Num(), Long.Fixtures.Num())) return false;
            int32 InChunk = 0;
            for (int32 Index = 0; Index < Square.Fixtures.Num(); ++Index)
            {
                const auto& A = Square.Fixtures[Index];
                const auto& B = Long.Fixtures[Index];
                const ZoneInfo Zone = Generator.ZoneOf(GridCoord{A.Cell.X, A.Cell.Y});
                const bool bPair = B.ModelKind == EModelKind::Troffer && Zone.height != ZoneHeight::Tall;
                Kinds += A.ModelKind != (bPair ? EModelKind::Square : B.ModelKind) || B.IsPair() ||
                    HangsSquarePair(Zone, B.ModelKind == EModelKind::Wrap) != bPair;
                // The lamp's one light, its colour and its power do not move.
                Places += A.Cell != B.Cell || A.RelativeLightLocation != B.RelativeLightLocation || A.Color != B.Color ||
                    A.Lumens != B.Lumens || A.Range != B.Range || A.LensPeak != B.LensPeak;
                const bool bRekindled = bPair && B.State.mode == ModuleLamp::Dead;
                States += A.State.mode != (bRekindled ? ModuleLamp::Dim : B.State.mode) || A.State.phase != B.State.phase ||
                    A.State.nextEvent != B.State.nextEvent || A.State.rng != B.State.rng || (!bRekindled && A.State.level != B.State.level) ||
                    (bRekindled && A.State.level <= .1f) || BurningMode(B.State.mode, Generator, A.Cell, &Snapshot) != A.State.mode;
                Tall += B.ModelKind == EModelKind::Troffer && !bPair;
                LowOffice += bPair && Zone.theme == ZoneTheme::Office;
                Rekindled += bRekindled;
                if (!bPair)
                {
                    Lenses += A.NorthLensInstance != INDEX_NONE;
                    continue;
                }
                ++Pairs;
                ++InChunk;
                FVector South, North;
                TArray<float> SouthDrive, NorthDrive;
                Lenses += !Instance(A, A.LensInstance, South, SouthDrive) || !Instance(A, A.NorthLensInstance, North, NorthDrive) ||
                    SouthDrive != NorthDrive || SouthDrive.Num() != 3 || SouthDrive[0] <= 0.f || !A.bHasDrivenLensMaterial;
                // The top of a lens is 1 mm under the ceiling, the light 60 mm.
                Hangs += !South.Equals(A.RelativeLightLocation + FVector(-60., 0., 3.85), .02) ||
                    !North.Equals(A.RelativeLightLocation + FVector(60., 0., 3.85), .02);
            }
            const auto Kit = FrontRoomsSquareLamps::LoadKit();
            for (const auto* Mesh : {Kit.Lens, Kit.HousingNear, Kit.Soil})
            {
                const int32 Drawn = Algo::TransformAccumulate(Square.Models, [Mesh](const auto& Part)
                    { return Part.IsValid() && Part->GetStaticMesh() == Mesh ? Part->GetInstanceCount() : 0; }, 0);
                Parts += Drawn != 2 * InChunk;
            }
            for (const auto& Part : Square.Models)
                Parts += !Part.IsValid() || Part->CastShadow || Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision;
        }
    }
    AddInfo(FString::Printf(TEXT("%d pairs, %d of them in low offices, %d dark ones relit, %d long lamps in tall halls."),
        Pairs, LowOffice, Rekindled, Tall));
    TestTrue(TEXT("The maps hold pairs, relit ones and tall halls"), Pairs > 1000 && Rekindled > 0 && Tall > 0);
    TestEqual(TEXT("A pair hangs exactly where a long lamp hung below a tall ceiling"), Kinds, 0);
    TestEqual(TEXT("A pair is one lamp in the long lamp's place"), Places, 0);
    TestEqual(TEXT("Every lamp keeps its state, only a pair's own Dead burns Dim"), States, 0);
    TestEqual(TEXT("Both lenses follow the lamp"), Lenses, 0);
    TestEqual(TEXT("The lenses hang 60 cm either side of the light, 1 mm under the ceiling"), Hangs, 0);
    TestEqual(TEXT("Each lens has one housing and one stain, without shadow or collision"), Parts, 0);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSquareMath, "FrontRooms.Lamps.SquareMath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSquareMath::RunTest(const FString&)
{
    TestTrue(TEXT("Fog and lenses get the plain spot's light"),
        FMath::IsNearlyEqual(FrontRoomsSquareLamps::FogShare(), .3965f, .0005f) &&
        FMath::IsNearlyEqual(FrontRoomsSquareLamps::TracedGain, 1.2544f, .0005f));

    // What reaches the room at the map's intensity 5: the source's own numbers, 1.42 m from the lamp for the walls.
    struct FRow
    {
        FVector3f Point, Normal;
        float Expected[2];
    };
    const FVector3f Up(0.f, 1.f, 0.f), South(0.f, 0.f, -1.f), West(-1.f, 0.f, 0.f);
    const FRow Rows[] = {
        {{0.f, 0.f, 0.f}, Up, {.664f, .927f}}, {{0.f, 0.f, .6f}, Up, {.622f, .856f}}, {{1.4f, 0.f, 0.f}, Up, {.432f, .516f}},
        {{0.f, 0.f, 1.4f}, Up, {.468f, .594f}}, {{0.f, .75f, 0.f}, Up, {1.113f, 1.655f}},
        {{0.f, .8f, 1.42f}, South, {.363f, .557f}}, {{0.f, 1.2f, 1.42f}, South, {.510f, .798f}}, {{0.f, 1.6f, 1.42f}, South, {.729f, 1.090f}},
        {{0.f, 1.9f, 1.42f}, South, {.948f, 1.118f}}, {{0.f, 2.2f, 1.42f}, South, {1.139f, .555f}},
        {{1.42f, .8f, 0.f}, West, {.374f, .518f}}, {{1.42f, 1.2f, 0.f}, West, {.488f, .616f}}, {{1.42f, 1.6f, 0.f}, West, {.598f, .602f}},
        {{1.42f, 1.9f, 0.f}, West, {.632f, .444f}}, {{1.42f, 2.2f, 0.f}, West, {.566f, .167f}}};
    // Beyond the cone the ambient lights the strip below the ceiling.
    const auto InStrip = [](const FVector3f& D) { return D.Y < FMath::Cos(FMath::DegreesToRadians(FrontRoomsSquareLamps::OuterDegrees)) * D.Size(); };
    float Worst = 0.f;
    int32 Strip = 0;
    for (int32 Room = 0; Room < 2; ++Room)
    {
        const FVector3f Light(0.f, (Room == 0 ? 2.9f : 2.4f) - .06f, 0.f);
        for (const auto& Row : Rows)
        {
            const float Source = 5.f * SourcePair(Light - Row.Point, Row.Normal, 10.f);
            const float Painted = 5.f * PaintedPair(Light - Row.Point, Row.Normal, 10.f);
            Strip += InStrip(Light - Row.Point);
            Worst = FMath::Max(Worst, FMath::Abs(Painted / Source - 1.f));
            TestTrue(FString::Printf(TEXT("Room %d, point %s: the source's pair lights %.3f, expected %.3f"), Room, *Row.Point.ToString(),
                Source, Row.Expected[Room]), FMath::IsNearlyEqual(Source, Row.Expected[Room], .006f));
        }
    }
    AddInfo(FString::Printf(TEXT("The painted pair is within %.2f %% of the source at the measured points."), Worst * 100.f));
    TestTrue(TEXT("The painted pair lights the same points as the source's"), Worst < .015f && Strip == 2);

    // And over whole floors and walls, up to the ceiling. The ceiling itself gets nothing.
    int32 Points = 0, Off = 0, High = 0;
    double Source = 0., Painted = 0.;
    for (const float Ceiling : {2.4f, 2.9f})
    for (float A = -4.45f; A < 4.5f; A += .1f)
    for (float B = .05f; B < 4.5f; B += .1f)
    for (int32 Face = 0; Face < 3; ++Face)
    {
        if (Face > 0 && B > Ceiling) continue;
        const FVector3f Point = Face == 0 ? FVector3f(A, 0.f, B) : Face == 1 ? FVector3f(A, B, 1.42f) : FVector3f(1.42f, B, A);
        const FVector3f D = FVector3f(0.f, Ceiling - .06f, 0.f) - Point;
        const FVector3f Normal = Face == 0 ? Up : Face == 1 ? South : West;
        const float Want = SourcePair(D, Normal, 10.f), Got = PaintedPair(D, Normal, 10.f);
        if (Face == 0 && FrontRoomsSquareLamps::Strip(FVector3f(A, -.05f, B), -Up, 10.f) != 0.f) ++Off;
        High += InStrip(D) && Want > .01f;
        ++Points;
        Off += FMath::Abs(Got - Want) > .02f * Want + .0005f;
        Source += Want;
        Painted += Got;
    }
    AddInfo(FString::Printf(TEXT("%d of %d points off by more than 2 %%, %d lit above the cone, total light %.4f of the source's."),
        Off, Points, High, Painted / Source));
    TestTrue(TEXT("The painted pair follows the source over floors and walls"),
        Off < Points / 100 && High > 100 && FMath::IsNearlyEqual(Painted / Source, 1., .01));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSquarePainted, "FrontRooms.Lamps.SquarePainted",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSquarePainted::RunTest(const FString&)
{
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
    {
        AddInfo(TEXT("The native light function in this test requires Direct3D 12."));
        return true;
    }
    const FrontRoomsTracedLight::FPaintedForTest Painted;
    const FLampWorld Test;
    if (!TestNotNull(TEXT("Painted pair test world"), Test.World)) return false;
    AActor& Owner = *Test.Owner;
    USceneComponent& Root = *Test.Root;

    using namespace FrontRoomsProceduralAir;
    const EQuality PreviousQuality = GetQuality();
    SetQuality(EQuality::Low, false);
    ON_SCOPE_EXIT { SetQuality(PreviousQuality, false); };

    MapGenerator Generator(2554);
    ChunkSnapshot Snapshot = Generator.Generate(GridCoord{0, 0});
    Snapshot.lamp.fill(ModuleLamp::Steady);
    Snapshot.height.fill(ZoneHeight::Standard);
    constexpr double Edge = MapConstants::CellSizeMeters * MapConstants::ChunkCells * 100.;
    const FVector Middle(Edge * .5, Edge * .5, 162.);

    int32 Casters[2]{}, Spots[2]{};
    for (const bool bSquare : {false, true})
    {
        const FrontRoomsSquareLamps::FForTest Lamps(bSquare);
        FChunk Chunk;
        FState Air;
        FDirectState Direct;
        FrontRoomsWallRows::FState Walls;
        ON_SCOPE_EXIT
        {
            Walls.Reset();
            Air.Reset(Owner);
            DestroyChunk(Owner, Chunk);
        };
        BuildChunk(Owner, Root, Snapshot, Generator, Chunk);
        for (FFixture& Fixture : Chunk.Fixtures) Fixture.State.level = 1.f;
        FChunk* Chunks[] = {&Chunk};
        TArray<FrontRoomsWallRows::FCell> Cells;
        for (const FFixture& Fixture : Chunk.Fixtures)
        {
            auto& Cell = Cells.AddDefaulted_GetRef();
            Cell.X = Fixture.Cell.X;
            Cell.Y = Fixture.Cell.Y;
            Cell.Built = 1;
            Cell.EastKind = Cell.NorthKind = FrontRoomsWallRows::EEdge::Open;
        }
        const auto Bind = [&]
        {
            TArray<FrontRoomsWallRows::FLamp> Rows;
            for (const FFixture& Fixture : Chunk.Fixtures)
                if (Fixture.Light.IsValid())
                    Rows.Add({Fixture.Light.Get(), Fixture.Cell, Fixture.Range, Fixture.Lumens, Fixture.LogicalPower, Fixture.IsPair()});
            Walls.Refresh(Root, Cells, Rows);
        };
        // The map binds the rows after each of the two.
        const auto Update = [&](FVector Focus, float Seconds, bool bBind = true)
        {
            RefreshNearLights(Owner, Root, Focus, MakeArrayView(Chunks), Air);
            if (bBind) Bind();
            UpdateDirectLights(Owner, Root, Focus, MakeArrayView(Chunks), Air, Direct, {}, Seconds);
            if (bBind) Bind();
        };
        const auto Plain = [](const FFixture& Fixture)
        {
            const auto* Light = Fixture.Light.Get();
            return Light && Light->OuterConeAngle == FrontRoomsSquareLamps::OuterDegrees && Light->InnerConeAngle == FrontRoomsSquareLamps::InnerDegrees &&
                Light->bAffectTranslucentLighting && (Fixture.SoftFill.IsValid() || Light->Intensity == *Fixture.LogicalPower);
        };
        // How many lamps light the strip below the ceiling.
        const auto InStrip = [&Walls]
        {
            UPostProcessComponent* Presentation = nullptr;
            auto* Ambient = Walls.AirMapAmbient(Presentation);
            return Ambient ? static_cast<int32>(Ambient->K2_GetVectorParameterValue(FrontRoomsPairStrip::Parameter).B) : INDEX_NONE;
        };
        Update(Middle, 0.f, false);
        const int32 Lit = Algo::CountIf(Chunk.Fixtures, [](const FFixture& Fixture) { return Fixture.Light.IsValid(); });
        TestTrue(TEXT("A lamp without its light function is a plain spot at its own power"),
            Lit > 1 && int32(Algo::CountIf(Chunk.Fixtures, Plain)) == Lit);

        Bind();
        TestEqual(TEXT("Each lamp binds one wall row"), Walls.BoundLamps(), Lit);

        const float Lumens = FrontRoomsSquareLamps::Headroom;
        const auto Bad = [&](const FFixture& Fixture)
        {
            const auto* Light = Fixture.Light.Get();
            const auto* Fill = Fixture.SoftFill.Get();
            if (!Light) return false;
            const bool bPair = Fixture.IsPair();
            const float Power = Light->Intensity + (Fill ? Fill->Intensity : 0.f);
            if (FrontRoomsSquareLamps::DrawsPair(*Light) != bPair || !FMath::IsNearlyEqual(Power, *Fixture.LogicalPower * (bPair ? Lumens : 1.f), .01f))
                return true;
            for (const auto* Spot : {Light, Fill})
                if (Spot && (Spot->OuterConeAngle != FrontRoomsSquareLamps::OuterDegrees ||
                    Spot->InnerConeAngle != (bPair ? FrontRoomsSquareLamps::PairInnerDegrees : FrontRoomsSquareLamps::InnerDegrees) ||
                    Spot->bAffectTranslucentLighting == bPair || Spot->LightFunctionMaterial.Get() != Light->LightFunctionMaterial.Get())) return true;
            return false;
        };
        int32 Wrong = 0, Mismatches = 0, Split = 0;
        // Walk through the chunk, so that shadows fade in and out on the way.
        for (int32 Step = 0; Step < 40; ++Step)
        {
            Update(Middle + FVector((Step - 20) * 60., 0., 0.), .1f);
            Wrong += Algo::CountIf(Chunk.Fixtures, Bad);
            Mismatches += Chunk.CheckEmissionSynchronization().Mismatches;
            Split += Algo::CountIf(Chunk.Fixtures, [](const FFixture& Fixture) { return Fixture.SoftFill.IsValid(); });
        }
        TestTrue(TEXT("The walk splits lamps between a shadowed and a bare spot"), Split > 0);
        TestEqual(TEXT("Behind its function a pair's spots are evened and brightened together, a single lamp's never"), Wrong, 0);
        TestEqual(TEXT("Lens and light agree all the way"), Mismatches, 0);
        for (int32 Step = 0; Step < 20; ++Step) Update(Middle, .1f);
        const auto Burns = [&](auto Is) { return int32(Algo::CountIf(Chunk.Fixtures, [&](const FFixture& Fixture)
            { return Fixture.Light.IsValid() && *Fixture.LogicalPower > 0.f && Is(Fixture); })); };
        const int32 Pairs = Burns([](const FFixture& Fixture) { return Fixture.IsPair(); });
        TestTrue(TEXT("Every burning pair lights the strip below the ceiling with the ambient, a single lamp never"),
            InStrip() == Pairs && (Pairs > 0) == bSquare);
        {
            const FNoLightFunctions Lowest;
            Update(Middle, .1f);
            TestTrue(TEXT("Without light functions a pair is one plain spot at its own power, and there is no strip"),
                Burns(Plain) == Burns([](const FFixture&) { return true; }) && InStrip() == 0 && Chunk.CheckEmissionSynchronization().Mismatches == 0);
        }
        Update(Middle, .1f);
        TestTrue(TEXT("The pairs come back with the light functions"), InStrip() == Pairs && !Algo::AnyOf(Chunk.Fixtures, Bad));
        // The dust of a breaking door takes a single lamp from the engine's light volume, and must not count it twice.
        const auto* Lamp = Algo::FindByPredicate(Chunk.Fixtures, [bSquare](const FFixture& Fixture)
            { return Fixture.IsPair() == bSquare && Fixture.Light.IsValid() && !Fixture.SoftFill.IsValid() && *Fixture.LogicalPower > 0.f; });
        if (TestNotNull(TEXT("A burning lamp of the kind"), Lamp))
        {
            const auto Dust = FrontRoomsSquareLamps::PaintedLight(*Test.World,
                Root.GetComponentTransform().TransformPosition(Lamp->RelativeLightLocation - FVector(0., 0., 150.)), nullptr);
            const float Sum = Dust.Sum.GetLuminance();
            const float Own = Lamp->Light->GetColoredLightBrightness().GetLuminance() / (FrontRoomsSquareLamps::Headroom * 1e4f * UE_PI) *
                PaintedPair(FVector3f(0.f, 1.5f, 0.f), FVector3f::YAxisVector, Lamp->Range * .01f);
            TestTrue(TEXT("Dust in the air is lit by the pairs from above, though their spots leave the light volume alone"),
                bSquare ? Sum > .999f * Own && Sum < 2.f * Own && Dust.Pull.Z > .9 * Own : Dust.Sum == FLinearColor::Transparent);
        }
        for (const USpotLightComponent* Spot : TInlineComponentArray<USpotLightComponent*>(&Owner))
        {
            Spots[bSquare] += Spot->IsRegistered();
            Casters[bSquare] += Spot->IsRegistered() && Spot->CastShadows;
        }
    }
    AddInfo(FString::Printf(TEXT("Long lamps: %d spots, %d with shadows. Pairs: %d and %d."), Spots[0], Casters[0], Spots[1], Casters[1]));
    TestTrue(TEXT("Pairs cost no further spot and no further shadow"), Casters[0] > 0 && Spots[1] == Spots[0] && Casters[1] == Casters[0]);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSquareTitleRooms, "FrontRooms.Lamps.SquareTitleRooms",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSquareTitleRooms::RunTest(const FString&)
{
    using FObject = TSharedPtr<FJsonObject>;
    FString Text;
    FObject Data;
    if (!TestTrue(TEXT("The baked title rooms"), FFileHelper::LoadFileToString(Text,
            *(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/title-vignettes.json"))) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data))) return false;
    const auto Packages = [&Data](const TCHAR* Field)
    {
        TArray<FString> Out;
        for (const auto& Row : Data->GetArrayField(Field)) Out.Add(Row->AsObject()->GetStringField(TEXT("package")));
        return Out;
    };
    TArray<FString> Meshes = Packages(TEXT("meshes")), Materials = Packages(TEXT("materials"));
    const auto Node = [](const FJsonObject& Family, int32 Index) { return Family.GetArrayField(TEXT("nodes"))[Index]->AsObject(); };
    const auto Int = [](const FObject& Row, const TCHAR* Key) { return static_cast<int32>(Row->GetNumberField(Key)); };
    const auto North = [](const FObject& Row) { return Row->GetObjectField(TEXT("position"))->GetNumberField(TEXT("z")); };
    const auto Drawn = [&](const FJsonObject& Family, const TCHAR* Kit)
    {
        TMap<FString, int32> Out;
        for (const auto& Entry : Family.GetArrayField(TEXT("nodes")))
        {
            const int32 Mesh = Int(Entry->AsObject(), TEXT("mesh"));
            if (Meshes.IsValidIndex(Mesh) && Meshes[Mesh].Contains(Kit)) ++Out.FindOrAdd(FPaths::GetExtension(Meshes[Mesh]).RightChop(12));
        }
        return Out;
    };

    int32 Rehung = 0;
    for (const auto& Entry : Data->GetArrayField(TEXT("families")))
    {
        FJsonObject Family(*Entry->AsObject());
        const FJsonObject Before = Family;
        const int32 Kind = static_cast<int32>(Family.GetNumberField(TEXT("family")));
        const auto Old = Drawn(Before, TEXT("Troffer_L03"));
        FrontRoomsTitleSquareLamps::Rehang(Family, Meshes, Materials);
        const FString Room = FString::Printf(TEXT("Title family %d"), Kind);
        const auto& OldNodes = Before.GetArrayField(TEXT("nodes"));
        const auto& Nodes = Family.GetArrayField(TEXT("nodes"));
        if (Old.IsEmpty())
        {
            TestTrue(Room + TEXT(" has no long lamp and stays"), Nodes.Num() == OldNodes.Num() && Nodes[0] == OldNodes[0]);
            continue;
        }
        ++Rehung;
        auto Now = Drawn(Family, TEXT("Troffer_L11"));
        bool bTwice = Drawn(Family, TEXT("Troffer_L03")).IsEmpty() && Now.Num() == Old.Num();
        for (const auto& Part : Old) bTwice &= Now.FindRef(Part.Key) == 2 * Part.Value;
        TestTrue(Room + TEXT(" draws two square lamps for each long one, part by part"), bTwice && Old.Contains(TEXT("Lens")));

        bool bParents = true;
        for (int32 Index = 0; Index < Nodes.Num(); ++Index) bParents &= Int(Nodes[Index]->AsObject(), TEXT("parent")) < Index;
        TestTrue(Room + TEXT(" lists every parent before its children"), bParents);

        int32 Lamps = 0, Wide = 0, Marked = 0, Wrong = 0;
        for (const auto& Value : Family.GetArrayField(TEXT("lamps")))
        {
            const FObject Row = Value->AsObject();
            const FObject Lens = Node(Family, Int(Row, TEXT("lens"))), Second = Node(Family, Int(Row, TEXT("second")));
            const FObject Light = Node(Family, Int(Row, TEXT("light")));
            const int32 Frame = Int(Lens, TEXT("parent"));
            const FObject Spot = Light->GetObjectField(TEXT("light"));
            const bool bWide = FMath::IsNearlyEqual(Spot->GetNumberField(TEXT("spotAngle")), 162., .01);
            ++Lamps;
            Wide += bWide;
            Wrong += !Row->HasField(FrontRoomsTitleSquareLamps::PairField) || Int(Second, TEXT("parent")) != Frame || Int(Light, TEXT("parent")) != Frame ||
                !FMath::IsNearlyEqual(North(Lens), -.6, .001) || !FMath::IsNearlyEqual(North(Second), .6, .001) ||
                !FMath::IsNearlyZero(North(Light), .001) || !Meshes[Int(Second, TEXT("mesh"))].EndsWith(TEXT("Troffer_L11_Lens")) ||
                !FMath::IsNearlyEqual(North(Node(Family, Frame)), North(Node(Before, Frame)) - .3, .001) ||
                Spot->HasField(FrontRoomsTitleSquareLamps::PairField) != bWide;
        }
        for (const auto& Value : Nodes) Marked += Value->AsObject()->GetObjectField(TEXT("light"))->HasField(FrontRoomsTitleSquareLamps::PairField);
        TestEqual(Room + TEXT(" hangs both lenses 60 cm either side of its one light, 30 cm south of the long lamp"), Wrong, 0);
        AddInfo(FString::Printf(TEXT("%s: %d lamps, %d of them light as a pair."), *Room, Lamps, Wide));
        TestTrue(Room + TEXT(" lights as pairs all but the tight shadow lamps, with one spot each"), Marked == Wide && Wide > Lamps / 2 && Wide < Lamps);
        TestEqual(Room + TEXT(" drives both lenses"), static_cast<int32>(Family.GetNumberField(TEXT("secondDrive"))), 1);
        for (const auto& Value : Family.GetArrayField(TEXT("lods")))
            for (const auto& Level : Value->AsObject()->GetArrayField(TEXT("levels")))
                for (const auto& Renderer : Level->AsObject()->GetArrayField(TEXT("renderers")))
                    Lamps -= !Nodes.IsValidIndex(static_cast<int32>(Renderer->AsNumber()));
        TestEqual(Room + TEXT(" keeps every detail level on real parts"), Lamps, Family.GetArrayField(TEXT("lamps")).Num());
    }
    TestEqual(TEXT("Waiting and Training hung long lamps"), Rehung, 2);
    TestTrue(TEXT("The square lamps brought their own materials"), Materials.ContainsByPredicate([](const FString& Path)
        { return Path.EndsWith(TEXT("M_Troffer_L11_Lens")); }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSwitchedOffTitleLamps, "FrontRooms.Lamps.SwitchedOffTitleLamps",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSwitchedOffTitleLamps::RunTest(const FString&)
{
    const FLampWorld Test;
    if (!TestNotNull(TEXT("Title lamp test world"), Test.World)) return false;
    struct FRoom
    {
        TitleFamily Family;
        const TCHAR* Name;
        int32 Off;
        float Glimmer;
    };
    // The training room's row in front of its screen, one lamp of the waiting room's last row, and the dark pool's wall boxes.
    const FRoom Rooms[] = {{TitleFamily::Training, TEXT("Training"), 4, .02f}, {TitleFamily::Waiting, TEXT("Waiting"), 1, .02f},
        {TitleFamily::DarkPool, TEXT("Dark pool"), 4, 0.f}, {TitleFamily::Pool, TEXT("Pool"), 0, .02f},
        {TitleFamily::Dock, TEXT("Dock"), 0, .02f}, {TitleFamily::Office, TEXT("Office"), 0, .02f}};
    for (const bool bSquare : {false, true})
    {
        const FrontRoomsSquareLamps::FForTest Lamps(bSquare);
        FString Error;
        const auto Catalog = FrontRoomsTitleVignetteArt::FCatalog::Load(Error);
        if (!TestTrue(FString::Printf(TEXT("The title rooms load (%s)"), *Error), Catalog.IsValid())) return false;
        for (const FRoom& Room : Rooms)
        {
            FrontRoomsTitleVignetteArt::FInstance Art;
            ON_SCOPE_EXIT { Art.Destroy(); };
            if (!TestTrue(FString::Printf(TEXT("%s is built"), Room.Name), Catalog->Attach(*Test.Owner, *Test.Root, Room.Family, nullptr, Art))) continue;
            TSet<const UPrimitiveComponent*> Driven;
            for (const auto& Lamp : Art.Lamps) Driven.Append({Lamp.Lens.Get(), Lamp.Second.Get()});
            int32 Off = 0, Wrong = 0, Housings = 0;
            for (const auto& Entry : Art.Parts)
            {
                const auto* Part = Cast<UStaticMeshComponent>(Entry.Get());
                if (!Part || Driven.Contains(Part) || !Part->GetStaticMesh()) continue;
                const auto* Drive = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
                if (!Part->GetStaticMesh()->GetName().EndsWith(TEXT("_Lens")))
                {
                    Housings += Drive && Drive->GetMaterial()->GetName().StartsWith(TEXT("M_TitleLens_"));
                    continue;
                }
                FLinearColor Emission;
                ++Off;
                Wrong += !Drive || !Drive->GetVectorParameterValue(FMaterialParameterInfo(TEXT("TitleLensEmission")), Emission) ||
                    !Emission.Equals(Art.LampColor * Room.Glimmer, 1e-5f);
            }
            const int32 Each = bSquare && (Room.Family == TitleFamily::Training || Room.Family == TitleFamily::Waiting) ? 2 : 1;
            TestEqual(FString::Printf(TEXT("%s hangs the source's switched off lamps"), Room.Name), Off, Room.Off * Each);
            TestEqual(FString::Printf(TEXT("%s shows none of them lit"), Room.Name), Wrong, 0);
            TestEqual(FString::Printf(TEXT("%s keeps the housings as they are"), Room.Name), Housings, 0);
        }
    }
    return true;
}

#endif
