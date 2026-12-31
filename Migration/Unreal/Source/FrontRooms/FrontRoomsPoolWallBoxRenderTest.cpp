#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPoolWallBoxScene.h"
#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "FrontRoomsTracedLight.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/PackageName.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshAttributes.h"

namespace
{
    using namespace FrontRoomsPoolWallBoxScene;
    constexpr int32 Resolution = 128;
    const FName ReferenceLevel(TEXT("ReferenceLevel"));

    UMaterial* NeutralProbe(bool bUnlit)
    {
        auto* Material = NewObject<UMaterial>(GetTransientPackage());
        Material->SetShadingModel(bUnlit ? MSM_Unlit : MSM_DefaultLit);
        auto& Graph = *Material->GetEditorOnlyData();
        if (bUnlit)
        {
            auto* Value = NewObject<UMaterialExpressionScalarParameter>(Material);
            Value->ParameterName = ReferenceLevel;
            Value->DefaultValue = .5f;
            Material->GetExpressionCollection().AddExpression(Value);
            Graph.EmissiveColor.Connect(0, Value);
        }
        else
        {
            const auto Scalar = [Material](float Magnitude)
            {
                auto* Value = NewObject<UMaterialExpressionConstant>(Material);
                Value->R = Magnitude;
                Material->GetExpressionCollection().AddExpression(Value);
                return Value;
            };
            Graph.BaseColor.Connect(0, Scalar(.5f));
            Graph.Roughness.Connect(0, Scalar(1.f));
            Graph.Metallic.Connect(0, Scalar(0.f));
            Graph.Specular.Connect(0, Scalar(0.f));
        }
        Material->PostEditChange();
        return Material;
    }

    float MaxDifference(FLinearColor A, FLinearColor B)
    {
        return FVector3f(A.R - B.R, A.G - B.G, A.B - B.B).GetAbsMax();
    }

    TOptional<FVector> WorldPointAtUv(const UStaticMeshComponent& Component, FVector2f Uv)
    {
        const auto* Source = Component.GetStaticMesh()->GetMeshDescription(0);
        if (!Source) return {};
        const FStaticMeshConstAttributes Attributes(*Source);
        const auto Positions = Attributes.GetVertexPositions();
        const auto Texcoords = Attributes.GetVertexInstanceUVs();
        const auto Cross = [](FVector2f A, FVector2f B) { return A.X * B.Y - A.Y * B.X; };
        for (const FTriangleID Triangle : Source->Triangles().GetElementIDs())
        {
            const auto Corners = Source->GetTriangleVertexInstances(Triangle);
            const FVector2f Origin = Texcoords.Get(Corners[0], 0);
            const FVector2f AB = Texcoords.Get(Corners[1], 0) - Origin;
            const FVector2f AC = Texcoords.Get(Corners[2], 0) - Origin;
            const float Area = Cross(AB, AC);
            if (FMath::IsNearlyZero(Area)) continue;
            const FVector2f D = Uv - Origin;
            const float U = Cross(D, AC) / Area;
            const float V = Cross(AB, D) / Area;
            if (U < 0.f || V < 0.f || U + V > 1.f) continue;
            const FVector3f A = Positions[Source->GetVertexInstanceVertex(Corners[0])];
            const FVector3f B = Positions[Source->GetVertexInstanceVertex(Corners[1])];
            const FVector3f C = Positions[Source->GetVertexInstanceVertex(Corners[2])];
            return Component.GetComponentTransform().TransformPosition(FVector(A + (B - A) * U + (C - A) * V));
        }
        return {};
    }

    class FWallBoxReadback final : public IAutomationLatentCommand
    {
    public:
        FWallBoxReadback(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InReceiver, FVector InHotSpot, FVector InOutside, TUniquePtr<FState> InState,
            UMaterial* Neutral = nullptr, UMaterialInstanceDynamic* Ramp = nullptr)
            : Test(InTest), World(InWorld), Capture(InCapture), Receiver(InReceiver), HotSpot(InHotSpot), Outside(InOutside),
              State(MoveTemp(InState)), NeutralProbeMaterial(Neutral), LinearRamp(Ramp), Pass(Ramp ? ProofQuarter : GlowHidden)
        {}

        ~FWallBoxReadback() override
        {
            State.Reset();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            if (Warmup == 0) Setup();
            auto* Output = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("WallBox HDR target"), Output)) return true;

            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();
            TArray<FLinearColor> Colors;
            FReadSurfaceDataFlags ReadFlags(RCM_MinMax);
            ReadFlags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Render the real pool fixture and receiver in linear HDR"),
                Output->ReadLinearColorPixels(Colors, ReadFlags) && Colors.Num() == Resolution * Resolution))
                return true;
            ReadyAt = GFrameCounter + 1;
            if (++Warmup <= 5) return false;

            auto& Signal = Signals[Pass];
            Signal = FLinearColor::Transparent;
            for (int32 Y = 52; Y < 76; ++Y)
                for (int32 X = 52; X < 76; ++X)
                    Signal += Colors[Y * Resolution + X];
            Signal /= 24.f * 24.f;

            Warmup = 0;
            if (++Pass < (LinearRamp ? Count : NativeCount)) return false;
            if (LinearRamp) VerifyCalibration();
            else Verify();
            return true;
        }

    private:
        enum EPass
        {
            GlowHidden, GlowUnit, GlowLit, GlowQuartz, OutsideHidden, OutsideActive, CeilingOff, CeilingUp, DeckOff, DeckBounce, NativeCount,
            ProofQuarter = NativeCount, ProofHalf, ProofOne, UpBefore, UpOn, UpAfter, DownBefore, DownOn, DownAfter, Count
        };
        FAutomationTestBase& Test;
        const FrontRoomsTracedLight::FPaintedForTest Painted;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& Receiver;
        FVector HotSpot, Outside;
        TUniquePtr<FState> State;
        TStrongObjectPtr<UMaterial> NeutralProbeMaterial;
        TStrongObjectPtr<UMaterialInstanceDynamic> LinearRamp;
        FLinearColor Signals[Count];
        uint64 ReadyAt = GFrameCounter + 2;
        int32 Warmup = 0;
        int32 Pass;

        void SetupCalibration()
        {
            const auto& First = State->GetFixtures()[0];
            auto& Up = *First.Up.Light.Get();
            auto& Bounce = *First.Bounce.Light.Get();
            if (Pass == ProofQuarter)
            {
                State->Tick(31.f, [](GridCoord)
                {
                    FDrive Drive;
                    Drive.ModeOverride = ModuleLamp::Steady;
                    return Drive;
                });
                for (const auto& Fixture : State->GetFixtures())
                {
                    Fixture.Up.Light->SetVisibility(false);
                    Fixture.Bounce.Light->SetVisibility(false);
                }
                Test.AddInfo(FString::Printf(TEXT("WallBox calibration committed cd up=%.6f down=%.6f; tint %s; range (%.3f, %.3f) cm."),
                    Up.Intensity, Bounce.Intensity, *Up.GetLightColor().ToString(), Up.AttenuationRadius, Bounce.AttenuationRadius));
            }
            Up.SetVisibility(Pass == UpOn);
            Bounce.SetVisibility(Pass == DownOn);
            if (Pass <= ProofOne)
            {
                constexpr float Proof[] = {.25f, .5f, 1.f};
                LinearRamp->SetScalarParameterValue(ReferenceLevel, Proof[Pass - ProofQuarter]);
                Receiver.SetMaterial(0, LinearRamp.Get());
            }
            else Receiver.SetMaterial(0, NeutralProbeMaterial.Get());

            const bool bCeiling = Pass < DownBefore;
            const auto Axis = Up.GetForwardVector();
            const auto LampPosition = Up.GetComponentLocation();
            const double Ceiling = First.Glow->GetComponentLocation().Z + .2;
            const FVector Target = bCeiling ? LampPosition + Axis * ((Ceiling - LampPosition.Z) / Axis.Z)
                : FVector(Bounce.GetComponentLocation().X, Bounce.GetComponentLocation().Y, 0.);
            Receiver.SetWorldLocationAndRotation(Target, bCeiling ? FRotator(0., 0., 180.) : FRotator::ZeroRotator);
            Capture.OrthoWidth = 75.;
            Capture.SetWorldLocationAndRotation(Target + FVector::UpVector * (bCeiling ? -110. : 110.),
                FRotator(bCeiling ? 90. : -90., 0., 0.));
            Capture.ClearShowOnlyComponents();
            Capture.ShowOnlyComponent(&Receiver);
            FlushRenderingCommands();
        }

        void VerifyCalibration()
        {
            const auto RGB = [](const FLinearColor& V)
            {
                return FString::Printf(TEXT("%.7f %.7f %.7f"), V.R, V.G, V.B);
            };
            const auto Up = Signals[UpOn] - (Signals[UpBefore] + Signals[UpAfter]) * .5f;
            const auto Down = Signals[DownOn] - (Signals[DownBefore] + Signals[DownAfter]) * .5f;
            Test.AddInfo(FString::Printf(TEXT("WallBox calibration linear ramp [.25 %.7f] [.50 %.7f] [1 %.7f], ceiling RGB %s, deck RGB %s."),
                Signals[ProofQuarter].R, Signals[ProofHalf].R, Signals[ProofOne].R, *RGB(Up), *RGB(Down)));
            for (int32 Index = ProofQuarter; Index <= ProofOne; ++Index)
            {
                const float Expected = .25f * float(1 << (Index - ProofQuarter));
                Test.TestTrue(TEXT("The neutral receiver readback is a linear-unity HDR domain"),
                    MaxDifference(Signals[Index], FLinearColor(Expected, Expected, Expected, 1.f)) < .015f);
            }
            Test.TestTrue(TEXT("The isolated off samples agree before and after each beam"),
                MaxDifference(Signals[UpBefore], Signals[UpAfter]) < .001f &&
                MaxDifference(Signals[DownBefore], Signals[DownAfter]) < .001f);
            const FLinearColor UnityUp(.51699233f, .64062667f, .66070390f);
            const FLinearColor UnityDown(.02423117f, .03002686f, .03096845f);
            const auto MatchesSource = [](const FLinearColor& Measured, const FLinearColor& Reference)
            {
                return MaxDifference(Measured / Reference, FLinearColor::White) <= .015f;
            };
            Test.TestTrue(TEXT("The white WallBox beam matches the original ceiling illumination on the same neutral receiver"),
                MatchesSource(Up, UnityUp));
            Test.TestTrue(TEXT("The separate bounce also matches the original deck illumination"),
                MatchesSource(Down, UnityDown));
        }

        void Setup()
        {
            if (LinearRamp) SetupCalibration();
            else SetupAuthoredReadback();
        }

        void SetupAuthoredReadback()
        {
            const auto& First = State->GetFixtures()[0];
            auto* Uplight = First.Up.Light.Get();
            auto* Bounce = First.Bounce.Light.Get();
            auto* Glow = First.Glow.Get();
            const FVector Listener = Uplight->GetComponentLocation() - FVector::UpVector * 200.;
            const auto NormalLine = [](GridCoord) { return FDrive{}; };
            if (Pass == GlowUnit)
                FrontRoomsLampSpecialMaterials::SetGlowDrive(*First.GlowDrive.Get(),
                    FrontRoomsLampSpecialMaterials::EPart::WallBoxGlow, FLinearColor::White);
            if (Pass == GlowLit) State->Tick(0.f, NormalLine, Listener);
            if (Pass == GlowQuartz)
                State->Tick(1.f, [](GridCoord) { FDrive Drive; Drive.Mains = .60f; return Drive; }, Listener);
            if (Pass == OutsideHidden)
            {
                State->Tick(7.f, NormalLine, Listener);
                State->Tick(24.f, NormalLine, Listener);
            }

            for (const auto& Fixture : State->GetFixtures())
            {
                Fixture.Up.Light->SetVisibility(false);
                Fixture.Bounce.Light->SetVisibility(false);
            }

            Capture.ClearShowOnlyComponents();
            if (Pass < CeilingOff)
            {
                const FVector Target = Pass >= OutsideHidden ? Outside : HotSpot;
                // Render the additive quad over a real opaque underside at its authored 2 mm separation.
                Receiver.SetWorldLocationAndRotation(Target + FVector::UpVector * .2, FRotator(0., 0., 180.));
                Capture.OrthoWidth = 14.f;
                Capture.SetWorldLocationAndRotation(Target + FVector::DownVector * 105., FRotator(90., 0., 0.));
                Capture.ShowOnlyComponent(&Receiver);
                if (Pass != GlowHidden && Pass != OutsideHidden) Capture.ShowOnlyComponent(Glow);
            }
            else
            {
                const bool bCeiling = Pass == CeilingOff || Pass == CeilingUp;
                const FVector Axis = Uplight->GetForwardVector();
                const double Ceiling = Glow->GetComponentLocation().Z + .2;
                const FVector Target = bCeiling ? Uplight->GetComponentLocation() + Axis *
                    ((Ceiling - Uplight->GetComponentLocation().Z) / Axis.Z)
                    : FVector(Bounce->GetComponentLocation().X, Bounce->GetComponentLocation().Y, 0.);
                Receiver.SetWorldLocationAndRotation(Target, bCeiling ? FRotator(0., 0., 180.) : FRotator::ZeroRotator);
                Capture.OrthoWidth = 75.f;
                Capture.SetWorldLocationAndRotation(Target + FVector::UpVector * (bCeiling ? -110. : 110.),
                    FRotator(bCeiling ? 90. : -90., 0., 0.));
                Capture.ShowOnlyComponent(&Receiver);
                if (Pass == CeilingUp) Uplight->SetVisibility(true);
                if (Pass == DeckBounce) Bounce->SetVisibility(true);
            }
        }

        void Verify()
        {
            constexpr float SourceUnit = .29994f;
            const FLinearColor LitUnity(.68546f, .84411f, .86970f);
            const FLinearColor QuartzUnity(.01219f, .00878f, .00497f);
            const auto Unit = Signals[GlowUnit] - Signals[GlowHidden];
            const auto Lit = Signals[GlowLit] - Signals[GlowHidden];
            const auto Quartz = Signals[GlowQuartz] - Signals[GlowHidden];
            const auto OutsideDelta = Signals[OutsideActive] - Signals[OutsideHidden];
            const auto CeilingDelta = Signals[CeilingUp] - Signals[CeilingOff];
            const auto DeckDelta = Signals[DeckBounce] - Signals[DeckOff];
            Test.AddInfo(FString::Printf(TEXT("Wall box HDR unit patch %s, lit %s, quartz %s, painted ceiling beam delta %s, painted deck bounce delta %s."),
                *Unit.ToString(), *Lit.ToString(), *Quartz.ToString(), *CeilingDelta.ToString(), *DeckDelta.ToString()));
            // A same-pixel unit-color control measures the renderer's HDR conversion over the identical ceiling.
            if (Test.TestTrue(TEXT("The native patch's unit drive has the measured source hotspot gain"),
                MaxDifference(Unit, FLinearColor(SourceUnit, SourceUnit, SourceUnit)) < .045f && FMath::Min3(Unit.R, Unit.G, Unit.B) > .25f))
                Test.TestTrue(TEXT("The imported additive patch agrees with the normalized Unity HDR hotspot and quartz reference"),
                    MaxDifference(Lit / Unit * SourceUnit, LitUnity) < .025f &&
                    MaxDifference(Quartz / Unit * SourceUnit, QuartzUnity) < .0015f);
            Test.TestTrue(TEXT("The paint beyond the actual glow mesh receives no additive color"),
                MaxDifference(OutsideDelta, FLinearColor::Black) < .001f);
            Test.TestTrue(TEXT("The fitted 30-degree up spot lights the original painted ceiling receiver"),
                CeilingDelta.R > .02f && CeilingDelta.G > .02f && CeilingDelta.B > .02f);
            Test.TestTrue(TEXT("The independent downward bounce lights the same finish from above"),
                DeckDelta.R > .005f && DeckDelta.G > .005f && DeckDelta.B > .005f);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolWallBoxRenderTest, "FrontRooms.Pool.WallBoxRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolWallBoxRenderTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The wall box beam and overlay require an actual graphics renderer."));
        return true;
    }

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create the wall box renderer fixture world"), World)) return false;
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
    if (!TestNotNull(TEXT("Spawn the source PC_Hall wall box assembly"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    constexpr Source::Room Hall{{1, 24}, 5, 8, 0.f, 5.4f};
    constexpr Source::StandIn StandIns[] = {
        {Source::StandInKind::Soffit, 7.5f, 1.5f, 0.f, 15.f},
        {Source::StandInKind::Beam, 7.5f, 6.f, 0.f, 15.f},
        {Source::StandInKind::Beam, 7.5f, 12.f, 0.f, 15.f},
        {Source::StandInKind::Beam, 7.5f, 18.f, 0.f, 15.f}
    };
    const FrontRoomsTracedLight::FPaintedForTest Painted;
    auto State = MakeUnique<FState>();
    if (!TestTrue(TEXT("Use the real eight WallBox lenses, ceiling overlays and light pairs"),
        State->Build(*Root, Hall, StandIns, 20261001, 3, [](GridCoord) { return ModuleLamp::Off; }) &&
        State->GetFixtures().Num() == 8)) return false;
    const auto& First = State->GetFixtures()[0];
    if (!TestTrue(TEXT("The test measures the actual baked lens and WallBox glow packages"),
        First.Lens.IsValid() && First.Glow.IsValid() && First.Lens->GetMaterial(0) && First.Glow->GetMaterial(0) &&
        FrontRoomsSurfaceReadbackTest::Prepare(*this, *First.Lens->GetMaterial(0)) &&
        FrontRoomsSurfaceReadbackTest::Prepare(*this, *First.Glow->GetMaterial(0)))) return false;

    constexpr TCHAR PaintPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Office_Wall_Fresh.M_Office_Wall_Fresh");
    auto* Paint = LoadObject<UMaterialInterface>(nullptr, PaintPath);
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestTrue(TEXT("Use the source Rig ceiling paint as the beam receiver"),
        Plane && Paint && FrontRoomsSurfaceReadbackTest::Prepare(*this, *Paint))) return false;
    auto* Receiver = NewObject<UStaticMeshComponent>(Owner);
    Receiver->SetupAttachment(Root);
    Receiver->SetStaticMesh(Plane);
    Receiver->SetMaterial(0, Paint);
    Receiver->SetRelativeScale3D(FVector(3., 3., 1.));
    Receiver->SetCastShadow(false);
    Receiver->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Root);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->bUpdateOrthoPlanes = true;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    auto* Output = NewObject<UTextureRenderTarget2D>(Capture);
    Output->InitCustomFormat(Resolution, Resolution, PF_FloatRGBA, true);
    Output->ClearColor = FLinearColor::Black;
    Output->UpdateResourceImmediate(true);
    Capture->TextureTarget = Output;
    Capture->RegisterComponent();

    if (FParse::Param(FCommandLine::Get(), TEXT("WallBoxNeutralCalibration")))
    {
        auto* Neutral = NeutralProbe(false);
        auto* RampParent = NeutralProbe(true);
        auto* Ramp = UMaterialInstanceDynamic::Create(RampParent, Receiver);
        if (!FrontRoomsSurfaceReadbackTest::Prepare(*this, *Neutral) ||
            !FrontRoomsSurfaceReadbackTest::Prepare(*this, *RampParent)) return false;
        Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
        Capture->ShowFlags.SetPostProcessing(false);
        Capture->ShowFlags.SetScreenSpaceReflections(false);
        FAutomationTestFramework::Get().EnqueueLatentCommand(
            MakeShared<FWallBoxReadback>(*this, *World, *Capture, *Receiver, FVector::ZeroVector, FVector::ZeroVector,
                MoveTemp(State), Neutral, Ramp));
        bHandedOff = true;
        return true;
    }

    const auto HotSpot = WorldPointAtUv(*First.Glow.Get(), FVector2f(.5f, .7f));
    if (!TestTrue(TEXT("Find the source glow peak via the imported quad's flipped mesh UV"), HotSpot.IsSet())) return false;
    FVector Outside = HotSpot.GetValue();
    Outside.X = First.Glow->Bounds.GetBox().Max.X + 30.;
    AddInfo(FString::Printf(TEXT("WallBox mesh bounds %s, material peak %s, outside control %s."),
        *First.Glow->Bounds.GetBox().ToString(), *HotSpot->ToString(), *Outside.ToString()));
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FWallBoxReadback>(*this, *World, *Capture, *Receiver, HotSpot.GetValue(), Outside, MoveTemp(State)));
    bHandedOff = true;
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolWallBoxLiveTest, "FrontRooms.Pool.WallBoxLive",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolWallBoxLiveTest::RunTest(const FString&)
{
    const FrontRoomsTracedLight::FPaintedForTest Painted;
    FString Map = TEXT("/Game/FrontRooms/PoolRoute/Scene4_Live");
    FParse::Value(FCommandLine::Get(), TEXT("PoolRouteMap="), Map);
    const FString Asset = Map + TEXT(".") + FPackageName::GetShortName(Map);
    const auto* Source = LoadObject<UWorld>(nullptr, *Asset);
    if (!TestTrue(TEXT("Load the generated native Scene 4 A/B level"), Source && Source->PersistentLevel)) return false;
    AFrontRoomsPoolRouteWorld* Template = nullptr;
    for (AActor* Actor : Source->PersistentLevel->Actors)
        if ((Template = Cast<AFrontRoomsPoolRouteWorld>(Actor))) break;
    if (!TestNotNull(TEXT("The current Scene 4 map contains its route actor"), Template)) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create a game world for the mounted route"), World)) return false;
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
    if (!TestNotNull(TEXT("Spawn the current route with its authored world settings"), Route)) return false;
    World->GetWorldSettings()->DefaultGameMode = AFrontRoomsPoolRouteGameMode::StaticClass();
    FURL Url;
    World->SetGameMode(Url);
    auto* Mode = World->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>();
    if (!TestNotNull(TEXT("The native game mode starts the Scene 4 route"), Mode)) return false;
    World->InitializeActorsForPlay(Url);
    World->BeginPlay();
    auto* Controller = World->SpawnActor<APlayerController>();
    if (!TestNotNull(TEXT("Spawn the actual route controller"), Controller)) return false;
    Mode->RestartPlayer(Controller);
    auto* Pawn = Controller->GetPawn<APawn>();
    if (!TestNotNull(TEXT("The route starts the native walker whose position drives lamp clipping"), Pawn)) return false;
    if (!TestTrue(TEXT("The route uses the real game controller and registers its normal tick"),
        World->GetFirstPlayerController() == Controller && Route->IsActorTickEnabled() && Route->CanEverTick())) return false;

    using namespace FrontRoomsPoolWallBoxScene;
    struct FCapture { TWeakObjectPtr<USpotLightComponent> Up, Bounce; };
    const auto ReadVariant = [&](int32 Variant)
    {
        FCapture Result;
        const auto* Plan = Route->CurrentPlan();
        if (!TestTrue(TEXT("The built route is on the expected variant and floor"),
            Plan && Plan->Variant == Variant && Plan->Floor == 3))
            return Result;
        const auto* Hall = Plan->Rooms.FindByPredicate([](const auto& Room) { return Room.Id == TEXT("PC_Hall"); });
        if (!TestNotNull(TEXT("The route carries the actual PC_Hall"), Hall)) return Result;
        const auto ToWorld = [&](FVector Metres)
        {
            return Route->GetActorTransform().TransformPosition(
                FVector(Hall->Origin.Y * 300. + Metres.X * 100., Hall->Origin.X * 300. + Metres.Y * 100., Metres.Z * 100.));
        };
        TInlineComponentArray<UStaticMeshComponent*> Meshes(Route);
        TInlineComponentArray<USpotLightComponent*> Spots(Route);
        const auto FindMesh = [&](const TCHAR* Name, FVector At)
        {
            return Meshes.ContainsByPredicate([&](const UStaticMeshComponent* Mesh)
            {
                return Mesh && Mesh->IsRegistered() && Mesh->GetStaticMesh() &&
                    Mesh->GetStaticMesh()->GetFName() == FName(Name) && Mesh->GetComponentLocation().Equals(At, .02);
            });
        };
        const auto FindSpot = [&](FVector At, float Outer, float Inner, float Range) -> USpotLightComponent*
        {
            auto** Found = Spots.FindByPredicate([&](const USpotLightComponent* Spot)
            {
                return Spot && Spot->IsRegistered() && Spot->GetComponentLocation().Equals(At, .02) &&
                    Spot->OuterConeAngle == Outer && Spot->InnerConeAngle == Inner && Spot->AttenuationRadius == Range;
            });
            return Found ? *Found : nullptr;
        };
        int32 Mounts = 0;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const float Across = Side == 0 ? .08f : 14.92f;
            const float Inward = Side == 0 ? 1.f : -1.f;
            for (const double Bay : {4.375, 9., 15., 21.125})
            {
                const FVector Mount = ToWorld(FVector(Bay, Across, 3.4));
                auto* Up = FindSpot(ToWorld(FVector(Bay, Across + Inward * .16, 3.62)), 55.f, 35.f, 1100.f);
                auto* Bounce = FindSpot(ToWorld(FVector(Bay, Across + Inward * 1.2, 5.35)), 85.f, 65.f, 800.f);
                if (FindMesh(TEXT("ZL_WALLBOX_Lens"), Mount) && FindMesh(TEXT("ZL_WALLBOX_Housing_L0"), Mount) &&
                    FindMesh(TEXT("ZL_WALLBOX_Glow"), ToWorld(FVector(Bay, Across, 5.398))) &&
                    Up && Bounce && !Up->CastShadows && !Bounce->CastShadows)
                    ++Mounts;
                if (Side == 0 && Bay == 4.375) Result = {Up, Bounce};
            }
        }
        TestEqual(TEXT("All eight Unity oracle mounts have production art, paired spots and the original apertures"), Mounts, 8);
        AddInfo(FString::Printf(TEXT("Live PC_Hall variant %d, plan %s, matched mounts %d."), Variant, *Plan->PlanHash, Mounts));
        return Result;
    };

    const auto CheckDistance = [&](const FCapture& Fixture)
    {
        auto* Up = Fixture.Up.Get();
        auto* Bounce = Fixture.Bounce.Get();
        if (!TestTrue(TEXT("The real room mounted an upward and a downward beam"), Up && Bounce)) return;
        const FVector Near = Up->GetComponentLocation() - FVector::UpVector * 200.;
        const FVector Out = FVector(Up->GetForwardVector().X, Up->GetForwardVector().Y, 0.).GetSafeNormal() * -1.;
        const auto Move = [&](FVector Position)
        {
            Pawn->SetActorLocation(Position, false, nullptr, ETeleportType::TeleportPhysics);
            // The automation world can suspend scheduled actor ticks. Invoke the route's ordinary virtual tick.
            static_cast<AActor*>(Route)->Tick(1.f / 60.f);
            AddInfo(FString::Printf(TEXT("Live WallBox walker distance %.2f cm; up %.4f cd, bounce %.4f cd."),
                FVector::Dist2D(Pawn->GetActorLocation(), Up->GetComponentLocation()), Up->Intensity, Bounce->Intensity));
        };
        Move(Near);
        const float NearUp = Up->Intensity;
        const float NearBounce = Bounce->Intensity;
        if (!TestTrue(TEXT("Both mounted beams are lit near the normal route walker"),
            NearUp > 0.f && NearBounce > 0.f)) return;
        Move(Near + Out * 1450.);
        TestTrue(TEXT("The actual route drives the independent 14.5 m Unity distance fades from its player position"),
            FMath::IsNearlyEqual(Up->Intensity / NearUp, .5f, .0001f) &&
            FMath::IsNearlyEqual(Bounce->Intensity / NearBounce, .1533333f, .0001f));
        Move(Near + Out * 1700.);
        TestTrue(TEXT("The actual route switches off both lights when the player leaves the 16 m radius"),
            !Up->IsVisible() && !Bounce->IsVisible() && Up->Intensity == 0.f && Bounce->Intensity == 0.f);
    };

    const auto A = ReadVariant(0);
    CheckDistance(A);
    Route->ChangeVariant(*Controller);
    TestTrue(TEXT("Switching the actual route unregisters the previous variant's wall boxes"),
        !A.Up.IsValid() || !A.Up->IsRegistered());
    CheckDistance(ReadVariant(1));
    return true;
}

#endif
