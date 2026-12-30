#include "FrontRoomsLampSpecialMaterials.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsProceduralLighting.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "../../../UnrealCore/FrontRoomsStairExitPlanner.hpp"
#include "../../../UnrealCore/FrontRoomsStartGroup.hpp"
#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"

#include "Misc/AutomationTest.h"
#include "StaticMeshAttributes.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

namespace
{
    using namespace FrontRoomsProceduralLighting;

    constexpr int32 Resolution = 128;
    constexpr float ViewWidth = 560.f;
    constexpr float CameraDistance = 450.f;
    FVector ImportedNormal(const UStaticMesh& Mesh, const FTransform& Transform)
    {
        const FMeshDescription* MeshData = Mesh.GetMeshDescription(0);
        if (!MeshData) return FVector::ZeroVector;
        const auto Normals = FStaticMeshConstAttributes(*MeshData).GetVertexInstanceNormals();
        FVector Normal = FVector::ZeroVector;
        for (const FVertexInstanceID Vertex : MeshData->VertexInstances().GetElementIDs())
            Normal += FVector(Normals[Vertex]);
        return Transform.TransformVectorNoScale(Normal.GetSafeNormal());
    }
    constexpr float PartLevel = .40f;

    class FReadOfficeGlow final : public IAutomationLatentCommand
    {
    public:
        FReadOfficeGlow(FAutomationTestBase& InTest, UWorld& InWorld, AActor& InOwner, USceneComponent& InRoot,
            USceneCaptureComponent2D& InCapture, FChunk&& InChunk, FVector InCenter, FVector InControl)
            : Test(InTest), World(InWorld), Owner(InOwner), Root(InRoot), Capture(InCapture), Chunk(MoveTemp(InChunk)),
              Points{InCenter, InControl}, FrameReady(GFrameCounter + 2) {}

        ~FReadOfficeGlow() override
        {
            Air.Reset(Owner);
            DestroyChunk(Owner, Chunk);
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < FrameReady) return false;
            if (CaptureCount < 5)
            {
                World.Tick(LEVELTICK_All, 1.f / 60.f);
                Capture.CaptureScene();
                if (auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource())
                {
                    TArray<FColor> Sync;
                    Target->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                }
                ++CaptureCount;
                FrameReady = GFrameCounter + 1;
                return false;
            }
            if (!Read()) return true;
            if (++Pass == PassCount)
            {
                Verify();
                return true;
            }

            FFixture& Fixture = Chunk.Fixtures[0];
            Fixture.State.level = Levels[Pass];
            FChunk* Chunks[] = {&Chunk};
            RefreshNearLights(Owner, Root, Fixture.RelativeLightLocation, MakeArrayView(Chunks), Air);
            if (auto* Light = Fixture.Light.Get()) Light->SetVisibility(false);
            Fixture.Glow->SetVisibility(true);
            FrameReady = GFrameCounter + 2;
            CaptureCount = 0;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        AActor& Owner;
        USceneComponent& Root;
        USceneCaptureComponent2D& Capture;

        FChunk Chunk;
        FrontRoomsProceduralAir::FState Air;
        FVector Points[2];

        enum EPass : uint8 { NoGlow, AtMinimum, AtPart, AtFull, PassCount };
        inline static const TCHAR* Labels[] = {TEXT("Hidden"), TEXT("Off (4% lens floor)"), TEXT("40%"), TEXT("100%")};
        inline static constexpr float Levels[] = { 0.f, 0.f, PartLevel, 1.f };
        FLinearColor Pixels[PassCount][2]{};
        uint64 FrameReady;
        int32 CaptureCount = 0;
        int32 Pass = NoGlow;

        bool Read()
        {
            TArray<FLinearColor> Image;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Target || !Target->ReadLinearColorPixels(Image, Flags) || Image.Num() != Resolution * Resolution)
            {
                Test.AddError(TEXT("Could not read the native Office glow render target."));
                return false;
            }
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Points); ++Index)
            {
                const FVector Offset = Points[Index] - Capture.GetComponentLocation();
                const double ProjectedWidth = ViewWidth * FVector::DotProduct(Offset, Capture.GetForwardVector()) / CameraDistance;
                const double U = .5 + FVector::DotProduct(Offset, Capture.GetRightVector()) / ProjectedWidth;
                const double V = .5 - FVector::DotProduct(Offset, Capture.GetUpVector()) / ProjectedWidth;
                const int32 X = FMath::Clamp(FMath::FloorToInt32(U * Resolution), 1, Resolution - 2);
                const int32 Y = FMath::Clamp(FMath::FloorToInt32(V * Resolution), 1, Resolution - 2);
                FLinearColor Average = FLinearColor::Black;
                for (int32 DY = -1; DY <= 1; ++DY)
                    for (int32 DX = -1; DX <= 1; ++DX)
                        Average += Image[(Y + DY) * Resolution + X + DX] * (1.f / 9.f);
                Pixels[Pass][Index] = Average;
                Test.AddInfo(FString::Printf(TEXT("%s Office %s [%d, %d] linear RGB = (%.6f, %.6f, %.6f)"),
                    Labels[Pass], Index == 0 ? TEXT("glow") : TEXT("ceiling control"), X, Y, Average.R, Average.G, Average.B));
            }
            return true;
        }

        void Verify()
        {
            const auto Magnitude = [](FLinearColor Color)
            {
                return FVector3f(Color.R, Color.G, Color.B).GetAbsMax();
            };
            const FLinearColor Background = Pixels[NoGlow][0];
            if (!Test.TestTrue(TEXT("The physically lit underside of the ceiling is visible in both baseline probes"),
                Background.R > .002f && Pixels[NoGlow][1].R > .002f)) return;
            const FLinearColor Full = Pixels[AtFull][0] - Background;
            const FLinearColor Part = Pixels[AtPart][0] - Background;
            const FLinearColor Minimum = Pixels[AtMinimum][0] - Background;
            // The source sets the level on a gamma color, so the light falls faster than the level.
            const auto AtLevel = [&](float Level)
            {
                const FLinearColor Peak = FrontRoomsLampLens::LinearPropertyBlockEmission(Chunk.Fixtures[0].LensPeak);
                const FLinearColor Now = FrontRoomsLampLens::LinearPropertyBlockEmission(Chunk.Fixtures[0].LensPeak * Level);
                return FLinearColor(Full.R * Now.R / Peak.R, Full.G * Now.G / Peak.G, Full.B * Now.B / Peak.B);
            };
            // Permit a few half-float bins around each sample, plus 2% of full output.
            const float Tolerance = 4.f / 4096.f + .02f * Magnitude(Full);
            Test.TestTrue(TEXT("The streamed Office pendant adds visible RGB with its cool authored emission"),
                Full.B > .02f && Full.B > Full.G && Full.G > Full.R && Full.R > .01f);
            Test.TestTrue(TEXT("Changing the lamp level drives the authored additive RGB in the same rendered pixel"),
                Part.B > .005f && Magnitude(Part - AtLevel(PartLevel)) <= Tolerance);
            Test.TestTrue(TEXT("The off lamp keeps its authored 4% glow, visibly different from a hidden part"),
                Minimum.B > .0005f && Magnitude(Minimum - AtLevel(.04f)) <= Tolerance);
            for (int32 Index = AtMinimum; Index <= AtFull; ++Index)
                Test.TestTrue(TEXT("The adjacent opaque ceiling outside the authored quad keeps its base color"),
                    Magnitude(Pixels[Index][1] - Pixels[NoGlow][1]) <= 2.f / 4096.f);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficePendantGlowRender, "FrontRooms.Air.OfficePendantGlowRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficePendantGlowRender::RunTest(const FString& Parameters)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Office pendant glow readback requires a graphics RHI."));
        return true;
    }

    using namespace frontrooms::migration;
    MapGenerator Generator(2554);
    TOptional<GridCoord> ZoneChunk;
    FIntPoint Local = FIntPoint::ZeroValue;
    for (int32 Y = -12; Y <= 12 && !ZoneChunk; ++Y)
        for (int32 X = -12; X <= 12 && !ZoneChunk; ++X)
        for (int32 DY = 0; DY < MapConstants::ChunkCells && !ZoneChunk; ++DY)
        for (int32 DX = 0; DX < MapConstants::ChunkCells && !ZoneChunk; ++DX)
        {
            const ZoneInfo Zone = Generator.ZoneOf(MapGenerator::Cell({X, Y}, DX, DY));
            if (Zone.theme == ZoneTheme::Office && Zone.height == ZoneHeight::Standard)
            {
                ZoneChunk = GridCoord{X, Y};
                Local = FIntPoint(DX, DY);
            }
        }
    if (!TestTrue(TEXT("Find a standard-height Office cell in the procedural source seed"), ZoneChunk.IsSet()))
        return false;
    auto Snapshot = Generator.Generate(*ZoneChunk);
    Snapshot.lamp.fill(ModuleLamp::Off);
    Snapshot.height[LocalIndex(Local.X, Local.Y)] = ZoneHeight::Standard;
    Snapshot.lamp[LocalIndex(Local.X, Local.Y)] = ModuleLamp::Steady;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Office glow render world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    bool bHandedOff = false;
    ON_SCOPE_EXIT
    {
        if (!bHandedOff)
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };

    auto* Owner = World->SpawnActor<AActor>();
    auto* Slab = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("Office fixture owner"), Owner) || !TestNotNull(TEXT("Physical ceiling test slab"), Slab))
        return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    const GridCoord Front = MapGenerator::Cell(*ZoneChunk, Local.X, Local.Y);
    StairFloorReservation Reservation;
    Reservation.exit = WalkableStairExit{};
    Reservation.exit->front = Front;
    Reservation.exit->exit = {Front.x, Front.y + 1};
    Reservation.exit->area = {Front.x, Front.y + 1, 1, 1};

    FChunk Chunk;
    BuildChunk(*Owner, *Root, Snapshot, Generator, Chunk, &Reservation);
    if (!TestTrue(TEXT("The production Office chunk creates one fixture"),
        Chunk.Fixtures.Num() == 1 && Chunk.Fixtures[0].ModelKind == EModelKind::Pendant)) return false;
    const auto& Fixture = Chunk.Fixtures[0];

    StartGroupLayout Station;
    Station.station = {Front.x, Front.y, 1, 1};
    FChunk StationFixtures;
    BuildChunk(*Owner, *Root, Snapshot, Generator, StationFixtures, nullptr, &Station);
    if (TestEqual(TEXT("The Office-themed station cell has one fixture"), StationFixtures.Fixtures.Num(), 1))
    {
        const auto& WarmFixture = StationFixtures.Fixtures[0];
        TestTrue(TEXT("The station keeps the Office pendant assembly and its driven emissive lens"),
            WarmFixture.ModelKind == EModelKind::Pendant && WarmFixture.bHasDrivenLensMaterial);
        TestTrue(TEXT("The station emitter uses Level 0 color and base power"),
            WarmFixture.Color.Equals(FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.f, .96f, .88f)), .0001f) &&
            FMath::IsNearlyEqual(Fixture.Lumens, WarmFixture.Lumens * 1.2f, .001f));
        TestTrue(TEXT("The station lens uses Level 0 warm emission on the same pendant"),
            WarmFixture.LensPeak.Equals(FLinearColor(1.4f, 2.1f / 2.2f * 1.4f, 1.8f / 2.2f * 1.4f), .0001f) &&
            Fixture.LensPeak.B > Fixture.LensPeak.R);
    }
    DestroyChunk(*Owner, StationFixtures);

    auto* Glow = Fixture.Glow.Get();
    FTransform Transform;
    if (!TestTrue(TEXT("The real imported ceiling patch has a production instance"),
        Glow && Glow->GetStaticMesh() && Glow->GetInstanceTransform(Fixture.GlowInstance, Transform, true))) return false;

    FTransform LensMount;
    auto* Lens = Fixture.Lens.Get();
    const double CellCm = MapConstants::CellSizeMeters * 100.;
    const FVector CellCenter((Front.y + .5) * CellCm, (Front.x + .5) * CellCm,
        MapConstants::CeilingMeters(ZoneHeight::Standard) * 100.);
    const FQuat QuarterTurn = FRotator(0., 90., 0.).Quaternion();
    TestTrue(TEXT("The EXIT pendant and its glow turn together on the ceiling cell center"),
        Lens && Lens->GetInstanceTransform(Fixture.LensInstance, LensMount, true) &&
        LensMount.GetLocation().Equals(CellCenter, .01) && Transform.GetLocation().Equals(CellCenter, .01) &&
        LensMount.GetRotation().Equals(QuarterTurn, .001) && Transform.GetRotation().Equals(QuarterTurn, .001));
    TestTrue(TEXT("The direct emitter stays centered below the ceiling when the visual turns"),
        Fixture.RelativeLightLocation.Equals(CellCenter - FVector(0., 0., 6.), .01));

    const auto GlowBounds = Glow->GetStaticMesh()->GetBoundingBox().TransformBy(Transform);
    const auto GlowCenter = GlowBounds.GetCenter();
    const FVector Center(GlowCenter.X, GlowCenter.Y, Transform.GetLocation().Z);
    const FVector Normal = ImportedNormal(*Glow->GetStaticMesh(), Transform);
    TestTrue(TEXT("The authored single-sided glow faces the room and sits 2 mm below the ceiling"),
        Normal.Z < -.999 && FMath::IsNearlyEqual(Center.Z - GlowBounds.Max.Z, .2, .005));
    const FVector Control = Center + FVector(ViewWidth * .40, 0., 0.);
    if (!TestTrue(TEXT("Adjacent ceiling control is outside the actual imported glow quad"),
        Control.X > GlowBounds.Max.X + 5.)) return false;

    auto* Ceiling = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Ceiling);
    Ceiling->SetupAttachment(Root);
    Ceiling->SetStaticMesh(Slab);
    Ceiling->SetWorldLocation(Center + FVector(0., 0., 8.));
    Ceiling->SetWorldScale3D(FVector(8., 8., .16));
    Ceiling->RegisterComponent();
    const auto CeilingBounds = Slab->GetBoundingBox().TransformBy(Ceiling->GetComponentTransform());
    TestTrue(TEXT("The solid 16 cm ceiling underside is at the production ceiling altitude"),
        FMath::IsNearlyEqual(CeilingBounds.Min.Z, Center.Z, .005));

    auto* Key = NewObject<UDirectionalLightComponent>(Owner);
    Owner->AddInstanceComponent(Key);
    Key->SetWorldRotation(FRotator(90., 0., 0.));
    Key->SetMobility(EComponentMobility::Movable);
    Key->SetIntensity(1.f);
    Key->SetCastShadows(false);
    Key->SetIndirectLightingIntensity(0.f);
    Key->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetWorldLocationAndRotation(Center - FVector(0., 0., CameraDistance), FRotator(90., 0., 0.));
    Capture->FOVAngle = FMath::RadiansToDegrees(2.f * FMath::Atan(ViewWidth / (2.f * CameraDistance)));
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowOnlyComponent(Ceiling);
    Capture->ShowOnlyComponent(Glow);

    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetPostProcessing(true);
    Capture->ShowFlags.SetTonemapper(true);
    Capture->ShowFlags.SetDepthOfField(false);
    Capture->ShowFlags.SetTranslucency(true);
    Capture->ShowFlags.SetSeparateTranslucency(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetVolumetricFog(false);
    Capture->ShowFlags.SetColorGrading(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetMotionBlur(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    auto& Exposure = Capture->PostProcessSettings;
    Exposure.bOverride_AutoExposureMethod = true;
    Exposure.AutoExposureMethod = AEM_Manual;
    Exposure.bOverride_AutoExposureBias = true;
    Exposure.AutoExposureBias = 0.f;
    Exposure.bOverride_ToneCurveAmount = true;
    Exposure.ToneCurveAmount = 0.f;
    Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Exposure.AutoExposureApplyPhysicalCameraExposure = false;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(Resolution, Resolution, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    Glow->SetVisibility(false);

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadOfficeGlow>(
        *this, *World, *Owner, *Root, *Capture, MoveTemp(Chunk), Center, Control));
    bHandedOff = true;
    return true;
}

#endif

