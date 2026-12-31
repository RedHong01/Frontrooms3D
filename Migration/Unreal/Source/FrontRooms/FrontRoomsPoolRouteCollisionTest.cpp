#include "FrontRoomsPoolRouteWorld.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsPoolRouteWater.h"
#include "FrontRoomsPoolRouteMaterials.h"
#include "FrontRoomsPoolFixtureScene.h"
#include "FrontRoomsPoolNicheScene.h"
#include "FrontRoomsPoolValanceScene.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsTracedLight.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

namespace
{
    constexpr double CellCm = 300.;
    constexpr double CapsuleRadius = 30.;
    constexpr double CapsuleHalfHeight = 87.5;

    FVector CellCenter(FIntPoint Cell, double Floor)
    {
        return FVector(Cell.Y * CellCm + CellCm * .5, Cell.X * CellCm + CellCm * .5, Floor);
    }

    bool CheckFloorProbes(FAutomationTestBase& Test, AFrontRoomsPoolRouteWorld& Route, UWorld& World)
    {
        const auto* Plan = Route.CurrentPlan();
        if (!Plan) return false;
        auto* Mesh = FindObjectFast<UDynamicMeshComponent>(&Route, TEXT("RouteWalkableCollision"));
        if (!Test.TestNotNull(TEXT("The route owns its native collision mesh"), Mesh)) return false;
        Test.TestTrue(TEXT("The route has a live pawn-blocking triangle body"),
            Mesh->IsPhysicsStateCreated() && Mesh->ContainsPhysicsTriMeshData(false) && Mesh->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(PoolRouteTest), false);
        int32 Matched = 0;
        int32 StairMatched = 0;
        int32 Failures = 0;
        for (const auto& Probe : Plan->FloorProbes)
        {
            const float Inset = FMath::Min(FMath::Min(Probe.U, Probe.V), FMath::Min(3.f - Probe.U, 3.f - Probe.V));
            if (Inset < .10f)
                continue; // Avoid the authored wall thickness when a sample sits on a cell seam.
            const auto* Cell = Plan->FindCell(Probe.Cell);
            if (!Cell || Cell->Terrain.connector == frontrooms::migration::pool::Connector::Void) continue;
            const FVector Local((Probe.Cell.Y + Probe.V / 3.f) * CellCm,
                (Probe.Cell.X + Probe.U / 3.f) * CellCm, Probe.FloorY * 100.);
            const FVector Expected = Route.GetActorTransform().TransformPosition(Local);
            FHitResult Hit;
            const bool bHit = World.LineTraceSingleByChannel(Hit, Expected + FVector::UpVector * 12.,
                Expected - FVector::UpVector * 12., ECC_Pawn, Query);
            if (bHit && Hit.GetComponent() == Mesh && FMath::Abs(Hit.ImpactPoint.Z - Expected.Z) <= 1.)
            {
                ++Matched;
                if (Cell->Terrain.HasStair()) ++StairMatched;
                continue;
            }
            if (Failures++ < 5)
                Test.AddError(FString::Printf(TEXT("Pool variant %d floor %s (%.2f, %.2f) expected Z %.2f, hit %s."),
                    Plan->Variant, *Probe.Cell.ToString(), Probe.U, Probe.V, Expected.Z,
                    bHit ? *FString::SanitizeFloat(Hit.ImpactPoint.Z) : TEXT("nothing")));
        }
        Test.AddInfo(FString::Printf(TEXT("Pool variant %d: %d native floor hits at Unity heights, including %d ramp samples, %d disagreements."),
            Plan->Variant, Matched, StairMatched, Failures));
        return Test.TestTrue(TEXT("The native deck, basin floor, and physical stair ramp match the authored probes"),
            Matched > 0 && StairMatched > 0 && Failures == 0);
    }

    TWeakObjectPtr<USpotLightComponent> CheckValances(FAutomationTestBase& Test, AFrontRoomsPoolRouteWorld& Route)
    {
        const auto* State = Route.CurrentValances();
        if (!Test.TestNotNull(TEXT("The route owns its live pool valances"), State)) return {};
        const auto* Plan = Route.CurrentPlan();
        using frontrooms::migration::ModuleLamp;
        auto Planned = FrontRoomsPoolValanceScene::Plan(*Plan);
        Planned.RemoveAll([](const auto& V) { return !V.bHung || V.Lamp == ModuleLamp::Off; });
        const auto Fixtures = State->GetFixtures();
        const bool bKnownSeed = Plan->Seed == 20261001 || Plan->Seed == 20261002 || Plan->Seed == 26;
        if (bKnownSeed) Test.TestEqual(TEXT("Unity's accepted valance count"), Fixtures.Num(), Plan->Variant == 0 ? 37 : 40);
        if (!Test.TestEqual(TEXT("Every accepted placement has a live valance"), Fixtures.Num(), Planned.Num()) || Fixtures.IsEmpty())
            return {};

        int32 Registered = 0;
        for (int32 Index = 0; Index < Fixtures.Num(); ++Index)
        {
            const auto& Fixture = Fixtures[Index];
            const auto& Expected = Planned[Index];
            const auto* Housing = Fixture.Housing.Get();
            const auto* Strip = Fixture.Strip.Get();
            const auto* Up = Fixture.Up.Get();
            const auto* Bounce = Fixture.Bounce.Get();
            if (!Housing || !Strip || !Up || !Bounce) continue;
            if (Housing->IsRegistered() && Strip->IsRegistered() && Up->IsRegistered() && Bounce->IsRegistered() &&
                Housing->GetRelativeLocation().Equals(Expected.Center, .01) &&
                Housing->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                Strip->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                Up->GetForwardVector().Equals(Route.GetActorUpVector(), .001) &&
                Bounce->GetForwardVector().Equals(-Route.GetActorUpVector(), .001))
                ++Registered;
        }
        Test.TestEqual(TEXT("Each assembly registers two opposite spots and non-blocking, fitted housing"),
            Registered, Fixtures.Num());
        Test.AddInfo(FString::Printf(TEXT("Pool variant %d: %d live valances with two lights each."), Plan->Variant, Registered));
        return Fixtures[0].Up;
    }

    TWeakObjectPtr<ULocalLightComponent> CheckFixtures(FAutomationTestBase& Test, AFrontRoomsPoolRouteWorld& Route)
    {
        namespace Lights = FrontRoomsPoolFixtureScene;
        const auto* State = Route.CurrentFixtures();
        if (!Test.TestNotNull(TEXT("The route owns its live interior fixture state"), State)) return {};
        const auto* Plan = Route.CurrentPlan();
        const auto Fixtures = State->GetFixtures();
        const bool bKnownSeed = Plan->Seed == 20261001 || Plan->Seed == 20261002 || Plan->Seed == 26;
        if (bKnownSeed)
            Test.TestEqual(TEXT("Unity's interior fixture count"), Fixtures.Num(), Plan->Variant == 0 ? 127 : 115);
        if (!Test.TestEqual(TEXT("Every planned interior fixture is mounted"), Fixtures.Num(), Lights::Plan(*Plan).Num()) ||
            Fixtures.IsEmpty()) return {};

        int32 Registered = 0;
        int32 DeadTroffers = 0;
        int32 EligibleSpots = 0;
        for (const auto& Fixture : Fixtures)
        {
            const auto& Spec = Fixture.Placement;
            const auto* Lens = Fixture.Lens.Get();
            const auto* Light = Fixture.Light.Get();
            if (Lens && Lens->IsRegistered() && Lens->IsValidInstance(Fixture.LensInstance) && Light && Light->IsRegistered() &&
                Light->GetRelativeLocation().Equals(Spec.LightPosition, .01) &&
                FMath::IsNearlyEqual(Light->AttenuationRadius, Spec.Range * 100.f, .01f))
                ++Registered;
            if (Spec.Kind == Lights::EKind::Troffer &&
                Spec.Lamp == frontrooms::migration::ModuleLamp::Dead &&
                Fixture.Housing.IsValid() && FMath::IsNearlyZero(Fixture.Intensity))
                ++DeadTroffers;
            if (Spec.bCanShadow && Cast<USpotLightComponent>(Light)) ++EligibleSpots;
        }
        Test.TestEqual(TEXT("Every mounted source lens owns its registered light at the authored distance"), Registered, Fixtures.Num());
        if (bKnownSeed)
        {
            Test.TestEqual(TEXT("All 12 dead troffers retain their housings while dark"), DeadTroffers, 12);
            Test.TestEqual(TEXT("Only the authored spots are shadow eligible"), EligibleSpots, Plan->Variant == 0 ? 117 : 105);
        }
        Test.AddInfo(FString::Printf(TEXT("Pool variant %d: %d live interior fixtures, %d dead troffers, %d shadow-eligible spots."),
            Plan->Variant, Registered, DeadTroffers, EligibleSpots));
        return Fixtures[0].Light;
    }

    TWeakObjectPtr<USpotLightComponent> CheckNiches(FAutomationTestBase& Test, AFrontRoomsPoolRouteWorld& Route)
    {
        const auto* State = Route.CurrentNiches();
        if (!Test.TestNotNull(TEXT("The pool owns its underwater niche components"), State)) return {};
        const auto* Plan = Route.CurrentPlan();
        const auto Fixtures = State->GetFixtures();
        if (Plan->Seed == 20261001)
            Test.TestEqual(TEXT("Unity's full-size and step niches"), Fixtures.Num(), 42);
        if (!Test.TestEqual(TEXT("The mounted underwater fixtures match the layout"),
            Fixtures.Num(), FrontRoomsPoolNicheScene::Plan(*Plan).Num()) || Fixtures.IsEmpty()) return {};

        int32 Mounted = 0;
        int32 Steps = 0;
        for (const auto& Fixture : Fixtures)
        {
            const auto& Spec = Fixture.Placement;
            Steps += Spec.bStep ? 1 : 0;
            const auto* Light = Fixture.Light.Get();
            const auto* Housing = Fixture.Housing.Get();
            const auto* Lens = Fixture.Lens.Get();
            if (Light && Light->IsRegistered() && Housing && Housing->IsRegistered() && Lens && Lens->IsRegistered() &&
                Fixture.LensDrive.IsValid() && Housing->GetRelativeLocation().Equals(Spec.Ring, .01) &&
                Light->GetRelativeLocation().Equals(Spec.Source, .01) && Light->CastShadows == FrontRoomsTracedLight::IsLive() &&
                Light->GetForwardVector().Equals(Route.GetActorTransform().TransformVectorNoScale(Spec.Aim), .001) &&
                FMath::IsNearlyEqual(Light->AttenuationRadius, Spec.Range * 100.f, .01f))
                ++Mounted;
        }
        Test.TestEqual(TEXT("Every underground lens retains its native bezel, aim, range and live lens drive"),
            Mounted, Fixtures.Num());
        if (Plan->Seed == 20261001) Test.TestEqual(TEXT("Two spa steps use the narrower underwater fixture"), Steps, 2);
        Test.AddInfo(FString::Printf(TEXT("Pool variant %d: %d mounted underwater niches, including %d small spa-step fixtures."),
            Plan->Variant, Mounted, Steps));
        return Fixtures[0].Light;
    }

    void CheckNosingRaster(FAutomationTestBase& Test, AFrontRoomsPoolRouteWorld& Route,
        TConstArrayView<USceneComponent*> Pieces, FVector Edge, FVector Descent, int32 Variant)
    {
        if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12) return;
        const FTransform Transform = Route.GetActorTransform();
        const FVector Target = Transform.TransformPosition(Edge - Descent * 2.5 + FVector::UpVector * .20);
        const FVector Eye = Target - Transform.TransformVectorNoScale(Descent) * 23. + FVector::UpVector * 46.;
        constexpr int32 Size = 192;
        auto* Capture = NewObject<USceneCaptureComponent2D>(&Route);
        Route.AddInstanceComponent(Capture);
        ON_SCOPE_EXIT { Capture->DestroyComponent(); };
        Capture->CaptureSource = SCS_BaseColor;
        Capture->ProjectionType = ECameraProjectionMode::Perspective;
        Capture->FOVAngle = 32.f;
        Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        for (auto* Piece : Pieces) Capture->ShowOnlyComponent(Cast<UPrimitiveComponent>(Piece));
        Capture->ShowFlags.SetAntiAliasing(false);
        Capture->ShowFlags.SetScreenPercentage(false);
        Capture->ShowFlags.SetPostProcessing(false);
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = true;
        Capture->SetWorldLocationAndRotation(Eye, (Target - Eye).Rotation());
        Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
        Capture->TextureTarget->InitCustomFormat(Size, Size, PF_FloatRGBA, true);
        Capture->TextureTarget->UpdateResourceImmediate(true);
        Capture->RegisterComponent();
        auto* Resource = Capture->TextureTarget->GameThread_GetRenderTargetResource();
        if (!Test.TestNotNull(TEXT("The in-place Scene4 stair camera has a render target"), Resource)) return;
        FReadSurfaceDataFlags Flags(RCM_MinMax);
        Flags.SetLinearToGamma(false);
        TArray<FLinearColor> Pixels;
        for (int32 Frame = 0; Frame < 7; ++Frame)
        {
            Capture->CaptureScene();
            if (!Resource->ReadLinearColorPixels(Pixels, Flags)) return;
        }
        if (!Test.TestEqual(TEXT("Scene4 nosing produces a complete native base-color image"), Pixels.Num(), Size * Size)) return;
        const FLinearColor Slate = FLinearColor::FromSRGBColor(FColor(61, 69, 79));
        int32 NosingPixels = 0, TreadPixels = 0;
        for (int32 Y = 30; Y < Size - 30; ++Y)
            for (int32 X = 30; X < Size - 30; ++X)
            {
                const FLinearColor& Pixel = Pixels[Y * Size + X];
                NosingPixels += Pixel.Equals(FLinearColor(Slate.R, Slate.G, Slate.B, Pixel.A), .009f);
                TreadPixels += Pixel.R > .50f && Pixel.G > .50f && Pixel.B > .50f;
            }
        Test.AddInfo(FString::Printf(TEXT("Scene4 variant %d actual stair raster: %d dark nosing pixels, %d glazed tread pixels."),
            Variant, NosingPixels, TreadPixels));
        Test.TestTrue(TEXT("The original slate stair nosing and light glazed tread are both visible in the real route"),
            NosingPixels > 150 && TreadPixels > 200);

        FString Folder;
        if (FParse::Value(FCommandLine::Get(), TEXT("PoolNosingProbeFolder="), Folder))
        {
            IFileManager::Get().MakeDirectory(*Folder, true);
            TArray64<FColor> RGB;
            RGB.Reserve(Pixels.Num());
            for (const auto& Pixel : Pixels)
            {
                FColor Color = Pixel.ToFColor(true);
                Color.A = 255;
                RGB.Add(Color);
            }
            TArray64<uint8> PNG;
            FImageUtils::PNGCompressImageArray(Size, Size, RGB, PNG);
            const FString Path = Folder / FString::Printf(TEXT("Scene4-nosing-%c.png"), static_cast<TCHAR>('A' + Variant));
            Test.TestTrue(TEXT("Save the actual in-place Scene4 stair base-color capture"), FFileHelper::SaveArrayToFile(PNG, *Path));
        }
    }

    void CheckNosing(FAutomationTestBase& Test, AFrontRoomsPoolRouteWorld& Route)
    {
        const auto* Plan = Route.CurrentPlan();
        auto* Surface = Cast<UDynamicMeshComponent>(Route.GetDefaultSubobjectByName(TEXT("RouteArchitecture")));
        const auto* Nosing = FrontRoomsPoolRouteMaterials::Load(FrontRoomsPoolRouteMaterials::EFinish::Nosing);
        if (!Test.TestNotNull(TEXT("The built route has its rendered architecture and original plain nosing material"),
            Surface && Nosing ? Surface : nullptr)) return;
        TArray<USceneComponent*> Pieces;
        Surface->GetChildrenComponents(false, Pieces);
        Test.TestTrue(TEXT("The whole architecture is drawn in its pieces"), Pieces.Num() > 1 && !Surface->GetMesh()->TriangleCount());
        int32 Rounded = 0, Flat = 0;
        TArray<FVector> ExpectedRoundMidpoints;
        TOptional<FVector> CameraEdge;
        FVector CameraDescent = FVector::ZeroVector;
        const FVector Descent[] = {FVector::ForwardVector, FVector::RightVector, FVector::BackwardVector, FVector::LeftVector};
        const FVector Width[] = {FVector::RightVector, FVector::ForwardVector, FVector::RightVector, FVector::ForwardVector};
        for (const auto& Cell : Plan->Cells)
        {
            const auto& Stair = Cell.Terrain;
            if (!Stair.HasStair()) continue;
            const int32 Dir = Stair.stairDir & 3;
            FVector Corner(Cell.Coord.Y * CellCm, Cell.Coord.X * CellCm, 0.);
            if (Dir >= 2) Corner -= Descent[Dir] * CellCm;
            for (int32 Step = 0; Step < Stair.stairRisers; ++Step)
            {
                if (Stair.stairRise <= .03f || Stair.stairRun <= .06f || (Step == 0 && Stair.stairFrom < .005f))
                {
                    ++Flat;
                    continue;
                }
                ++Rounded;
                const FVector Edge = Corner + Descent[Dir] * (100. * (Stair.stairFrom + Step * Stair.stairRun)) +
                    FVector::UpVector * (100. * (Stair.floorY - Step * Stair.stairRise));
                // 45-degree point of the source tile-radius 9.5 mm plus 2 mm proud sweep.
                const double Mid = FMath::Sqrt(.5) * 1.15 - .95;
                ExpectedRoundMidpoints.Add(Edge + (Descent[Dir] + FVector::UpVector) * Mid);
                if (!CameraEdge.IsSet())
                {
                    CameraEdge = Edge + Width[Dir] * (CellCm * .5);
                    CameraDescent = Descent[Dir];
                }
            }
        }

        int32 ActualTriangles = 0, SourceUVTriangles = 0;
        TBitArray<> Found(false, ExpectedRoundMidpoints.Num());
        for (auto* Entry : Pieces)
        if (auto* Piece = Cast<UDynamicMeshComponent>(Entry))
        Piece->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
        {
            const auto& Attr = *Mesh.Attributes();
            const auto& Normals = *Attr.PrimaryNormals();
            const auto& UVs = *Attr.PrimaryUV();
            for (const int32 Id : Mesh.TriangleIndicesItr())
            {
                if (Piece->GetMaterial(Attr.GetMaterialID()->GetValue(Id)) != Nosing) continue;
                ++ActualTriangles;
                const auto Vertices = Mesh.GetTriangle(Id);
                const auto UV = UVs.GetTriangle(Id);
                const FVector3f Normal = Normals.GetElement(Normals.GetTriangle(Id).A);
                bool bSourceUv = true;
                for (int32 Vertex = 0; Vertex < 3; ++Vertex)
                {
                    const FVector Pos = Mesh.GetVertex(Vertices[Vertex]);
                    const FVector2f Expected = FMath::Abs(Normal.Z) > .5f ? FVector2f(Pos.Y * .01, Pos.X * .01)
                        : FVector2f((FMath::Abs(Normal.X) > .5f ? Pos.Y : Pos.X) * .01, Pos.Z * .01);
                    bSourceUv &= UVs.GetElement(UV[Vertex]).Equals(Expected, .00002f);
                    for (int32 Step = 0; Step < Found.Num(); ++Step)
                        if (!Found[Step] && Pos.Equals(ExpectedRoundMidpoints[Step], .002))
                            Found[Step] = true;
                }
                SourceUVTriangles += bSourceUv;
            }
        });
        const int32 MatchedRounds = Found.CountSetBits();
        Test.AddInfo(FString::Printf(TEXT("Scene4 variant %d stair geometry: %d/%d original midpoints, %d flat noses, %d projected triangles."),
            Plan->Variant, MatchedRounds, Rounded, Flat, SourceUVTriangles));
        Test.TestTrue(TEXT("The built source balconies and stairs have rounded nosing features to inspect"), Rounded > 0);
        Test.TestEqual(TEXT("Every rounded nose follows the original 2 mm proud, six-segment shell in place"), MatchedRounds, Rounded);
        Test.TestEqual(TEXT("The rounded and flat nosing triangles match the original ribbon, rims and caps"), ActualTriangles, 52 * Rounded + 24 * Flat);
        Test.TestEqual(TEXT("Every rendered nosing triangle uses the original absolute metre face projection"), SourceUVTriangles, ActualTriangles);
        if (CameraEdge.IsSet()) CheckNosingRaster(Test, Route, Pieces, CameraEdge.GetValue(), CameraDescent, Plan->Variant);
    }

    void CheckWaterGeometry(FAutomationTestBase& Test, AFrontRoomsPoolRouteWorld& Route)
    {
        namespace Liquids = FrontRoomsPoolRouteWater;
        using frontrooms::migration::EdgeKind;
        using frontrooms::migration::ZoneTheme;

        const auto* Plan = Route.CurrentPlan();
        auto* Component = FindObjectFast<UDynamicMeshComponent>(&Route, TEXT("RouteWaterAndGlazing"));
        if (!Test.TestNotNull(TEXT("The live pool plan is available for water checks"), Plan) ||
            !Test.TestNotNull(TEXT("The route owns its native water and glazing mesh"), Component)) return;

        const auto WetRoom = [&](const FrontRoomsPoolRoute::FCell* Cell)
        {
            return Cell && Cell->Terrain.connector != frontrooms::migration::pool::Connector::Void &&
                Cell->Terrain.HasWater() ? Plan->FindRoom(Cell->Room) : nullptr;
        };
        const auto Zone = [](ZoneTheme Theme)
        {
            if (Theme == ZoneTheme::PoolClub) return Liquids::EKind::Club;
            if (Theme == ZoneTheme::PoolDark) return Liquids::EKind::Dark;
            return Liquids::EKind::Level;
        };
        constexpr Liquids::EKind Zones[] = {Liquids::EKind::Level, Liquids::EKind::Club, Liquids::EKind::Dark};
        int32 Surface[UE_ARRAY_COUNT(Zones)]{};
        int32 Drop[UE_ARRAY_COUNT(Zones)]{};
        for (const auto& Cell : Plan->Cells)
            if (const auto* Room = WetRoom(&Cell))
                Surface[static_cast<uint8>(Zone(Room->Theme))] += 2;

        const auto CountDrop = [&](const auto& Edge)
        {
            if (Edge.Kind != EdgeKind::Open) return;
            const auto* A = Plan->FindCell(Edge.A);
            const auto* B = Plan->FindCell(Edge.B);
            const auto* RoomA = WetRoom(A);
            const auto* RoomB = WetRoom(B);
            if (!RoomA || !RoomB || RoomA->Theme < ZoneTheme::PoolClub || RoomB->Theme < ZoneTheme::PoolClub ||
                FMath::Abs(A->Terrain.waterY - B->Terrain.waterY) <= .01f) return;

            const auto* LowerRoom = A->Terrain.waterY < B->Terrain.waterY ? RoomA : RoomB;
            Drop[static_cast<uint8>(Zone(LowerRoom->Theme))] += 2;
        };
        for (const auto& Edge : Plan->Edges)
            CountDrop(Edge);
        for (const auto& Edge : Plan->OutsideEdges)
            if (!Plan->FindEdge(Edge.A, Edge.B))
                CountDrop(Edge);

        struct FMaterialTriangles
        {
            FString Label;
            const UMaterialInterface* Material;
            int32 Expected;
            int32 Actual = 0;
        };
        TArray<FMaterialTriangles> Counts;
        constexpr const TCHAR* ZoneNames[] = {TEXT("Level"), TEXT("Club"), TEXT("Dark")};
        for (const auto Kind : Zones)
        {
            const auto Index = static_cast<uint8>(Kind);
            Counts.Add({FString::Printf(TEXT("%s water surface"), ZoneNames[Index]),
                Liquids::LoadSurface(Kind), Surface[Index]});
            Counts.Add({FString::Printf(TEXT("%s graybox water drop"), ZoneNames[Index]),
                Liquids::LoadSurface(Kind, true), Drop[Index]});
        }
        Counts.Add({TEXT("Level/Club ceiling caustics"), Liquids::LoadCeilingCaustics(Liquids::EKind::Level),
            Surface[static_cast<uint8>(Liquids::EKind::Level)] + Surface[static_cast<uint8>(Liquids::EKind::Club)]});
        Counts.Add({TEXT("Dark ceiling caustics"), Liquids::LoadCeilingCaustics(Liquids::EKind::Dark),
            Surface[static_cast<uint8>(Liquids::EKind::Dark)]});

        TMap<const UMaterial*, int32> WaterMaterials;
        for (int32 Index = 0; Index < Counts.Num(); ++Index)
        {
            const auto& Count = Counts[Index];
            if (Count.Expected > 0)
                Test.TestNotNull(FString::Printf(TEXT("Pool variant %d has the baked %s material"), Plan->Variant,
                    *Count.Label), Count.Material);
            if (Count.Material)
                WaterMaterials.Add(Count.Material->GetMaterial(), Index);
        }

        Component->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
        {
            const auto* MaterialIDs = Mesh.HasAttributes() ? Mesh.Attributes()->GetMaterialID() : nullptr;
            if (!Test.TestNotNull(TEXT("Water and glazing triangles record material IDs"), MaterialIDs)) return;
            for (const int32 Triangle : Mesh.TriangleIndicesItr())
            {
                const auto* Material = Component->GetMaterial(MaterialIDs->GetValue(Triangle));
                if (const int32* Index = WaterMaterials.Find(Material ? Material->GetMaterial() : nullptr))
                    ++Counts[*Index].Actual;
            }
        });

        for (const auto& Count : Counts)
        {
            const FString Label = FString::Printf(TEXT("Pool variant %d %s triangles"), Plan->Variant, *Count.Label);
            Test.TestEqual(Label, Count.Actual, Count.Expected);
            Test.AddInfo(FString::Printf(TEXT("%s: %d/%d."), *Label, Count.Actual, Count.Expected));
        }
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolRouteCollisionTest, "FrontRooms.Structures.PoolRouteCollision",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolRouteCollisionTest::RunTest(const FString&)
{
    const auto* DefaultWalkMesh = FindObjectFast<UDynamicMeshComponent>(GetMutableDefault<AFrontRoomsPoolRouteWorld>(),
        TEXT("RouteWalkableCollision"));
    if (!TestTrue(TEXT("The empty route archetype has no serialized walk collision BodySetup"),
        DefaultWalkMesh && DefaultWalkMesh->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
        !DefaultWalkMesh->GetBodySetup())) return false;

    const bool bValidateWater = FParse::Param(FCommandLine::Get(), TEXT("ValidatePoolWaterGeometry"));
    const bool bValidateNosing = FParse::Param(FCommandLine::Get(), TEXT("ValidatePoolNosing"));
    const bool bValidateValances = FParse::Param(FCommandLine::Get(), TEXT("ValidatePoolValances"));
    const bool bValidateFixtures = FParse::Param(FCommandLine::Get(), TEXT("ValidatePoolFixtures"));
    const bool bValidateNiches = FParse::Param(FCommandLine::Get(), TEXT("ValidatePoolNiches"));
    FString Package = TEXT("/Game/FrontRooms/PoolRoute/Scene4_PoolRoute");
    FParse::Value(FCommandLine::Get(), TEXT("PoolRouteMap="), Package);
    const FString Path = Package + TEXT(".") + FPackageName::GetShortName(Package);
    auto* SourceWorld = LoadObject<UWorld>(nullptr, *Path, nullptr, LOAD_NoWarn);
    if (!TestNotNull(TEXT("The generated Scene 4 route map loads"), SourceWorld) || !SourceWorld->PersistentLevel) return false;
    AFrontRoomsPoolRouteWorld* Template = nullptr;
    for (AActor* Actor : SourceWorld->PersistentLevel->Actors)
        if (auto* Route = Cast<AFrontRoomsPoolRouteWorld>(Actor))
        {
            Template = Route;
            break;
        }
    if (!TestNotNull(TEXT("The map has a serialized A/B route actor"), Template)) return false;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A standalone game world was created"), World)) return false;
    auto* Game = NewObject<UGameInstance>(GEngine);
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.OwningGameInstance = Game;
    Context.SetCurrentWorld(World);
    World->SetGameInstance(Game);
    Game->Init();
    ON_SCOPE_EXIT
    {
        World->EndPlay(EEndPlayReason::Quit);
        Game->Shutdown();
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    FActorSpawnParameters Params;
    Params.Template = Template;
    Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    auto* Route = World->SpawnActor<AFrontRoomsPoolRouteWorld>(AFrontRoomsPoolRouteWorld::StaticClass(),
        Template->GetActorTransform(), Params);
    if (!TestNotNull(TEXT("The saved plan is instantiated in the standalone world"), Route)) return false;
    World->GetWorldSettings()->DefaultGameMode = AFrontRoomsPoolRouteGameMode::StaticClass();
    FURL URL;
    World->SetGameMode(URL);
    auto* Mode = World->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>();
    if (!TestNotNull(TEXT("The standalone Pool mode owns startup"), Mode)) return false;
    World->InitializeActorsForPlay(URL);
    if (!TestNotNull(TEXT("Variant A is built through normal initialization"), Route->CurrentPlan())) return false;
    const auto* WalkMesh = FindObjectFast<UDynamicMeshComponent>(Route, TEXT("RouteWalkableCollision"));
    const auto WalkCollisionReady = [&]
    {
        return WalkMesh && WalkMesh->IsRegistered() && WalkMesh->IsPhysicsStateCreated() &&
            WalkMesh->GetCollisionResponseToChannel(ECC_Visibility) == ECR_Block &&
            WalkMesh->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
    };
    if (!TestTrue(TEXT("A's physical walk and sensor collision exists before spawning the pawn"), WalkCollisionReady())) return false;
    World->BeginPlay();
    auto* Controller = World->SpawnActor<APlayerController>();
    if (!TestNotNull(TEXT("The pool player controller is spawned"), Controller)) return false;
    Mode->RestartPlayer(Controller);
    const auto* Pawn = Cast<AFrontRoomsPoolRouteWalker>(Controller->GetPawn());
    if (!TestNotNull(TEXT("Startup possesses the native route walker"), Pawn)) return false;
    const FVector ExpectedSpawn = Route->FocusTransform().GetLocation();
    TestTrue(FString::Printf(TEXT("The original floor-level start is %s (pawn %s)"),
        *ExpectedSpawn.ToString(), *Pawn->GetActorLocation().ToString()), Pawn->GetActorLocation().Equals(ExpectedSpawn, .05));
    TestEqual(TEXT("The walker has the source capsule radius"), Pawn->GetCapsuleComponent()->GetUnscaledCapsuleRadius(), 30.f);
    TestEqual(TEXT("The walker has the source capsule height"), Pawn->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(), 87.5f);
    CheckFloorProbes(*this, *Route, *World);
    if (bValidateWater) CheckWaterGeometry(*this, *Route);
    if (bValidateNosing) CheckNosing(*this, *Route);

    const auto OldValance = bValidateValances ? CheckValances(*this, *Route) : TWeakObjectPtr<USpotLightComponent>();
    const auto OldFixture = bValidateFixtures ? CheckFixtures(*this, *Route) : TWeakObjectPtr<ULocalLightComponent>();
    const auto OldNiche = bValidateNiches ? CheckNiches(*this, *Route) : TWeakObjectPtr<USpotLightComponent>();
    const auto* PlanA = Route->CurrentPlan();
    const FIntPoint Front = PlanA->FrontCell;
    const FIntPoint Exit = PlanA->ExitCell;
    AFrontRoomsStreamedDoor* ExitDoor = nullptr;
    for (TActorIterator<AFrontRoomsStreamedDoor> It(World); It; ++It)
        if (It->GetOwner() == Route && It->GetEdgeKey().Cell == Front && It->GetEdgeKey().bNorth)
        {
            ExitDoor = *It;
            break;
        }
    if (!TestNotNull(TEXT("The original south EXIT leaf is interactive"), ExitDoor)) return false;
    TestFalse(TEXT("Scene 4 does not lock its south EXIT leaf"), ExitDoor->IsOpeningLocked());
    const FVector FrontFeet = Route->GetActorTransform().TransformPosition(CellCenter(Front, 0.));
    TestTrue(TEXT("The original EXIT leaf responds to legacy use"), ExitDoor->TryLegacyUse(FrontFeet, false));
    for (int32 Index = 0; Index < 100 && ExitDoor->GetDoorOpenAngle() < 90.f; ++Index)
        ExitDoor->AdvanceMotion(.02f);
    TestTrue(FString::Printf(TEXT("The south EXIT leaf opens fully into the classic well (angle %.2f degrees)"),
        ExitDoor->GetDoorOpenAngle()), ExitDoor->GetDoorOpenAngle() >= 90.f);

    const FVector Well = Route->GetActorTransform().TransformPosition(CellCenter(Exit, CapsuleHalfHeight + 2.));
    const FVector FrontCapsule = FrontFeet + FVector::UpVector * (CapsuleHalfHeight + 2.);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(PoolRouteExitCapsule), false, Pawn);
    const FCollisionShape Body = FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight);
    FHitResult Hit;
    TestFalse(TEXT("The source capsule passes the open south EXIT"),
        World->SweepSingleByChannel(Hit, FrontCapsule, Well, FQuat::Identity, ECC_Pawn, Body, Query));
    TestTrue(TEXT("The classic shell does not open into another floor"),
        World->SweepSingleByChannel(Hit, Well, Well + Route->GetActorForwardVector() * CellCm,
            FQuat::Identity, ECC_Pawn, Body, Query));

    Route->ChangeVariant(*Controller);
    if (!Route->CurrentPlan() || !TestEqual(TEXT("The real variant switch builds B"), Route->CurrentPlan()->Variant, 1))
        return false;
    if (!TestTrue(TEXT("B republishes physical walk and sensor collision during the variant switch"), WalkCollisionReady())) return false;
    CheckFloorProbes(*this, *Route, *World);
    if (bValidateWater) CheckWaterGeometry(*this, *Route);
    if (bValidateNosing) CheckNosing(*this, *Route);
    if (bValidateValances)
    {
        const auto* OldLight = OldValance.Get();
        TestTrue(TEXT("Variant switches retire previous valance components"), !OldLight || !OldLight->IsRegistered());
        CheckValances(*this, *Route);
    }
    if (bValidateFixtures)
    {
        const auto* OldLight = OldFixture.Get();
        TestTrue(TEXT("Variant switches retire the previous interior lights"), !OldLight || !OldLight->IsRegistered());
        CheckFixtures(*this, *Route);
    }
    if (bValidateNiches)
    {
        const auto* OldLight = OldNiche.Get();
        TestTrue(TEXT("A/B switches retire the previous underwater lights"), !OldLight || !OldLight->IsRegistered());
        CheckNiches(*this, *Route);
    }
    return true;
}

#endif
