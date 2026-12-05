#include "FrontRoomsTitleDoor.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Components/BoxComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/PlatformTime.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

namespace
{
    using namespace FrontRoomsTitleDoor;
    using frontrooms::migration::TitleDoorLook;
    using frontrooms::migration::TitleDoorZone;

    const FName DarkParameter(TEXT("LiteDark"));
    constexpr int32 Pixels = 96;
    const FLinearColor RearEmitter(.65f, .04f, .02f);
    constexpr TitleDoorLook LobbyDoor{TitleDoorZone::Level0, 0};
    constexpr TitleDoorLook PoolDoor{TitleDoorZone::Pool, 1};

    struct FPaneProbe
    {
        UStaticMeshComponent* Mesh = nullptr;
        UMaterialInstanceDynamic* Material = nullptr;
    };

    TArray<FPaneProbe> Panes(AActor& Owner)
    {
        TInlineComponentArray<UStaticMeshComponent*> Components;
        Owner.GetComponents(Components);
        TArray<FPaneProbe> Result;
        for (auto* Mesh : Components)
        {
            auto* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
            float Value;
            if (Material && Material->GetScalarParameterValue(FMaterialParameterInfo(DarkParameter), Value))
                Result.Add({Mesh, Material});
        }
        return Result;
    }

    USceneComponent* SpawnFixtureRoot(UWorld& World)
    {
        auto* Owner = World.SpawnActor<AActor>();
        if (!Owner) return nullptr;
        auto* Root = NewObject<USceneComponent>(Owner);
        Owner->SetRootComponent(Root);
        Root->RegisterComponent();
        return Root;
    }

    class FReadTitleLite final : public IAutomationLatentCommand
    {
    public:
        FReadTitleLite(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InRed, UStaticMeshComponent& InBlack, UStaticMeshComponent& InOpaque,
            TSharedPtr<FInstance> InPair, FPaneProbe InGlass, float InExpectedLive)
            : Test(InTest), World(InWorld), Capture(InCapture), RedPatch(InRed), BlackPatch(InBlack), OpaquePane(InOpaque),
              Pair(MoveTemp(InPair)), Glass(InGlass), ReadyFrame(GFrameCounter + 2), ExpectedLive(InExpectedLive) {}

        ~FReadTitleLite() override
        {
            Pair->Destroy();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyFrame) return false;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (PassFrames == 0)
            {
                Capture.ClearShowOnlyComponents();
                Capture.ShowOnlyComponent(&RedPatch);
                Capture.ShowOnlyComponent(&BlackPatch);
                if (Pass == Opaque) Capture.ShowOnlyComponent(&OpaquePane);
                else if (Pass != Bare) Capture.ShowOnlyComponent(Glass.Mesh);
            }

            if ((Pass == Prime || Pass == Dark) && !Pair->AreLiteProxiesReady())
            {
                if (ProxyWaitStart == 0.) ProxyWaitStart = FPlatformTime::Seconds();
                if (FPlatformTime::Seconds() - ProxyWaitStart > 10.)
                {
                    Test.AddError(FString::Printf(TEXT("The title door pair never became drawable (proxy %d, PSO pending %d)."),
                        Glass.Mesh->GetSceneProxy() != nullptr, Glass.Mesh->IsPSOPrecaching()));
                    return true;
                }

                // CaptureScene flushes this world's deferred render-state updates without waiting on other materials.
                Capture.CaptureScene();
                ReadyFrame = GFrameCounter + 1;
                return false;
            }
            const int32 Warmup = Pass <= Opaque ? 12 : 8;
            if (PassFrames < Warmup)
            {
                Capture.CaptureScene();
                auto* Resource = Capture.TextureTarget->GameThread_GetRenderTargetResource();
                TArray<FColor> Sync;
                if (Resource) Resource->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                ++PassFrames;
                ReadyFrame = GFrameCounter + 1;
                return false;
            }

            auto* Resource = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> PixelsRead;
            FReadSurfaceDataFlags Read(RCM_MinMax);
            Read.SetLinearToGamma(false);
            if (!Resource || !Resource->ReadLinearColorPixels(PixelsRead, Read) || PixelsRead.Num() != Pixels * Pixels)
            {
                Test.AddError(TEXT("Could not read the real D3D title door pane."));
                return true;
            }
            if (Pass == Prime)
            {
                PrimedPixels = MoveTemp(PixelsRead);
                PrimedProxy = Glass.Mesh->GetSceneProxy();
            }
            else if (Pass == Bare) BarePixels = MoveTemp(PixelsRead);
            else if (Pass == Opaque)
            {
                DumpControls(BarePixels, PixelsRead);
                if (!Calibrate(BarePixels, PixelsRead)) return true;
                const float PrimedRed = Average(PrimedPixels, LitPixel).R - Average(PrimedPixels, UnlitPixel).R;
                const float BareRed = Lit[Bare].R - Unlit[Bare].R;
                Test.AddInfo(FString::Printf(TEXT("Title pane prime pass transmits %.2f%% of the calibrated bare red contrast."),
                    100.f * PrimedRed / BareRed));
            }
            else
            {
                Lit[Pass] = Average(PixelsRead, LitPixel);
                Unlit[Pass] = Average(PixelsRead, UnlitPixel);
            }

            if (Pass == Dark)
            {
                const bool bRecentlyRendered = Glass.Mesh->WasRecentlyRendered(.25f);
                Test.AddInfo(FString::Printf(TEXT("The measured title pane has render proxy %d, PSO pending %d, recent render %d, and unchanged primed proxy %d."),
                    Glass.Mesh->GetSceneProxy() != nullptr, Glass.Mesh->IsPSOPrecaching(), bRecentlyRendered,
                    Glass.Mesh->GetSceneProxy() == PrimedProxy));
                Test.TestTrue(TEXT("The pane was rendered before its readiness change"), bRecentlyRendered);
                Pair->TickLites(true, .2f);
                Test.TestEqual(TEXT("A visible glass pane is exactly half dark after .20 seconds"),
                    Glass.Material->K2_GetScalarParameterValue(DarkParameter), .5f, .002f);
                Pair->TickLites(true, .2f);
                Test.TestEqual(TEXT("The visible glass pane reaches LIVE in .40 seconds"),
                    Glass.Material->K2_GetScalarParameterValue(DarkParameter), 0.f, .001f);
            }
            else if (Pass == Live)
            {
                Verify();
                return true;
            }
            ++Pass;
            PassFrames = 0;
            ReadyFrame = GFrameCounter + 2;
            return false;
        }

    private:
        enum EPass { Prime, Bare, Opaque, Dark, Live, PassCount };

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& RedPatch;
        UStaticMeshComponent& BlackPatch;
        UStaticMeshComponent& OpaquePane;
        TSharedPtr<FInstance> Pair;
        FPaneProbe Glass;
        uint64 ReadyFrame;
        float ExpectedLive;
        double ProxyWaitStart = 0.;
        int32 PassFrames = 0;
        int32 Pass = Prime;
        const FPrimitiveSceneProxy* PrimedProxy = nullptr;
        TArray<FLinearColor> PrimedPixels;
        TArray<FLinearColor> BarePixels;
        FIntPoint LitPixel{};
        FIntPoint UnlitPixel{};
        FLinearColor Lit[PassCount];
        FLinearColor Unlit[PassCount];

        static FLinearColor Average(const TArray<FLinearColor>& Data, FIntPoint Point)
        {
            FLinearColor Sum(0.f, 0.f, 0.f, 0.f);
            for (int32 Y = Point.Y - 1; Y <= Point.Y + 1; ++Y)
                for (int32 X = Point.X - 1; X <= Point.X + 1; ++X)
                    Sum += Data[Y * Pixels + X];
            return Sum * (1.f / 9.f);
        }

        void DumpControls(const TArray<FLinearColor>& BareImage, const TArray<FLinearColor>& OpaqueImage)
        {
            const FString Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() /
                TEXT("RuntimeParity/TitleDoorOptics") / FGuid::NewGuid().ToString(EGuidFormats::Digits));
            IFileManager::Get().MakeDirectory(*Directory, true);
            const auto Save = [&Directory](const TCHAR* Name, const TArray<FLinearColor>& Image)
            {
                TArray<FColor> Output;
                Output.Reserve(Image.Num());
                for (const FLinearColor& Pixel : Image) Output.Add(Pixel.ToFColorSRGB());
                return FFileHelper::CreateBitmap(*(Directory / Name), Pixels, Pixels, Output.GetData());
            };
            if (Save(TEXT("bare.bmp"), BareImage) && Save(TEXT("opaque.bmp"), OpaqueImage))
                Test.AddInfo(FString::Printf(TEXT("Title door control images saved in %s."), *Directory));
            else
                Test.AddWarning(FString::Printf(TEXT("Could not save both title door control images under %s."), *Directory));
        }

        bool Calibrate(const TArray<FLinearColor>& BareImage, const TArray<FLinearColor>& OpaqueImage)
        {
            TOptional<FIntPoint> Red;
            TOptional<FIntPoint> Black;
            int32 RedDistance = MAX_int32;
            int32 BlackDistance = MAX_int32;
            FLinearColor BareMax = FLinearColor::Black;
            FLinearColor OpaqueMax = FLinearColor::Black;
            for (int32 i = 0; i < BareImage.Num(); ++i)
            {
                BareMax.R = FMath::Max(BareMax.R, BareImage[i].R);
                OpaqueMax.G = FMath::Max(OpaqueMax.G, OpaqueImage[i].G);
            }
            // Every retained 3x3 patch sits inside the visible cover, away from the rear checker seam.
            for (int32 Y = Pixels / 2 - 10; Y <= Pixels / 2 + 10; ++Y)
            {
                for (int32 X = Pixels / 2 - 10; X <= Pixels / 2 + 10; ++X)
                {
                    const FIntPoint Point(X, Y);
                    const auto Cover = Average(OpaqueImage, Point);
                    if (Cover.G < .050f || Cover.G < Cover.R + .035f) continue;
                    const auto Rear = Average(BareImage, Point);
                    const int32 Distance = FMath::Abs(Y - Pixels / 2) * 4 + FMath::Abs(FMath::Abs(X - Pixels / 2) - 5);
                    if (Rear.R >= .20f && Rear.R > Rear.G + .10f && Cover.R <= Rear.R * .10f && Distance < RedDistance)
                    {
                        Red = Point;
                        RedDistance = Distance;
                    }
                    else if (Rear.R < .025f && Rear.G < .025f && Rear.B < .025f && Distance < BlackDistance)
                    {
                        Black = Point;
                        BlackDistance = Distance;
                    }
                }
            }
            Test.AddInfo(FString::Printf(TEXT("Title door full controls maxima: rear red %.5f, cover green %.5f."),
                BareMax.R, OpaqueMax.G));
            if (!Test.TestTrue(TEXT("The bare rear checker and opaque author pane provide matched lit/unlit pixels"),
                Red.IsSet() && Black.IsSet())) return false;
            LitPixel = Red.GetValue();
            UnlitPixel = Black.GetValue();
            Lit[Bare] = Average(BareImage, LitPixel);
            Unlit[Bare] = Average(BareImage, UnlitPixel);
            Lit[Opaque] = Average(OpaqueImage, LitPixel);
            Unlit[Opaque] = Average(OpaqueImage, UnlitPixel);
            Test.AddInfo(FString::Printf(TEXT("Title door calibration: lit %s %s -> %s, unlit %s %s -> %s."),
                *LitPixel.ToString(), *Lit[Bare].ToString(), *Lit[Opaque].ToString(),
                *UnlitPixel.ToString(), *Unlit[Bare].ToString(), *Unlit[Opaque].ToString()));
            return true;
        }

        void Verify()
        {
            const auto Contrast = [this](EPass Stage) { return Lit[Stage] - Unlit[Stage]; };
            const float Reference = Contrast(Bare).R;
            Test.AddInfo(FString::Printf(
                TEXT("Calibrated rear red contrast: bare %.5f, opaque %.5f, DARK %.5f (%.2f%%), LIVE %.5f (%.2f%%)."),
                Reference, Contrast(Opaque).R, Contrast(Dark).R, 100.f * Contrast(Dark).R / Reference,
                Contrast(Live).R, 100.f * Contrast(Live).R / Reference));
            Test.TestTrue(TEXT("The opaque original pane covers both checker patches"),
                Unlit[Opaque].G > Unlit[Bare].G + .035f && FMath::Abs(Contrast(Opaque).R) <= Reference * .10f);
            Test.TestEqual(TEXT("The closed LIVE lite has the calibrated transmission for its face count"),
                Contrast(Live).R / Reference, ExpectedLive, .04f);
            Test.TestTrue(TEXT("The closed DARK lite blocks the direct rear emitter on the same pixels"),
                FMath::Abs(Contrast(Dark).R) <= Reference * .10f);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleDoorGeometryTest, "FrontRooms.Title.DoorGeometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleDoorGeometryTest::RunTest(const FString&)
{
    FString Error;
    const auto Catalog = FCatalog::Load(Error);
    if (!TestTrue(FString::Printf(TEXT("The authored title door catalog loads (%s)"), *Error), Catalog.IsValid())) return false;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Title door test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Root = SpawnFixtureRoot(*World);
    if (!TestNotNull(TEXT("Title door fixture root"), Root)) return false;

    const TitleDoorLook Looks[] = {
        {TitleDoorZone::Level0, 0}, {TitleDoorZone::Office, 1}, {TitleDoorZone::NightPost, -1},
        {TitleDoorZone::NightPost, 1}, {TitleDoorZone::BackOfHouse, 1}, {TitleDoorZone::Run, 1}, {TitleDoorZone::Pool, 1}
    };
    for (const TitleDoorLook Look : Looks)
    {
        FInstance Pair;
        ON_SCOPE_EXIT { Pair.Destroy(); };
        const FString Label = FString::Printf(TEXT("Zone %d side %d"), static_cast<int32>(Look.zone), Look.side);
        if (!TestTrue(*Label, Catalog->Attach(*Root->GetOwner(), *Root, FVector::ZeroVector, Look, Pair))) return false;
        if (Look.zone == TitleDoorZone::Level0)
        {
            TInlineComponentArray<UStaticMeshComponent*> Draws;
            Root->GetOwner()->GetComponents(Draws);
            int32 VeneerLeaves = 0;
            int32 WalnutFrames = 0;
            for (const auto* Draw : Draws)
            {
                const auto* Surface = Draw->GetMaterial(0);
                if (!Surface || !Draw->IsRegistered() || !Draw->IsVisible()) continue;
                VeneerLeaves += Surface->GetFName() == FName(TEXT("M_Door_Veneer")) ? 1 : 0;
                WalnutFrames += Surface->GetFName() == FName(TEXT("M_Door_FrameU")) ? 1 : 0;
            }
            TestEqual(TEXT("Both title door leaves render the imported veneer"), VeneerLeaves, 2);
            TestEqual(TEXT("The title door lining renders its original walnut frame"), WalnutFrames, 1);
        }
        const auto Glass = Panes(*Root->GetOwner());
        if (!TestTrue(TEXT("A complete native pair has two genuine local glass materials"), Pair.HasLites() && Glass.Num() == 2))
            return false;
        const double FirstClosedX = Glass[0].Mesh->Bounds.Origin.X;
        const double ClosedY = Glass[0].Mesh->Bounds.Origin.Y;
        const double ActualLiteZ = Glass[0].Mesh->Bounds.Origin.Z;
        const double ExpectedLiteZ = Look.zone == TitleDoorZone::Pool ? 139.7 :
            Look.zone == TitleDoorZone::Run ? 138.43 :
            Look.zone == TitleDoorZone::Office || Look.zone == TitleDoorZone::BackOfHouse ? 152.4 : 175.26;
        TestEqual(TEXT("The imported lite has its authored floor-relative centre"), ActualLiteZ, ExpectedLiteZ, .02);
        for (const auto& Pane : Glass)
        {
            TestEqual(TEXT("A fresh title lite is DARK"), Pane.Material->K2_GetScalarParameterValue(DarkParameter), 1.f);
            const FVector InsidePane = Pane.Mesh->Bounds.Origin;
            FHitResult Hit;
            TestTrue(TEXT("The rendering-only lite keeps the source leaf's solid physical collision"),
                World->LineTraceSingleByChannel(Hit, InsidePane - FVector(40., 0., 0.), InsidePane + FVector(40., 0., 0.), ECC_Visibility)
                && Cast<UBoxComponent>(Hit.GetComponent()) != nullptr);
        }

        if (Look.zone == TitleDoorZone::NightPost)
        {
            Pair.SelectDetail(FVector(-50., 0., 75.), 76.);
            TInlineComponentArray<UStaticMeshComponent*> Draws;
            Root->GetOwner()->GetComponents(Draws);
            int32 AuthoredGuardDraws = 0, VisibleGuardDraws = 0;
            for (auto* Draw : Draws)
            {
                const UStaticMesh* Mesh = Draw->GetStaticMesh().Get();
                if (!Mesh || !Mesh->GetName().StartsWith(TEXT("Kit_DoorGuard_Casing51"))) continue;
                ++AuthoredGuardDraws;
                if (Draw->IsVisible()) ++VisibleGuardDraws;
                TestTrue(TEXT("The Night Post guard is attached on the family's real side"), Draw->GetComponentLocation().X * Look.side > 0.);
            }
            TestEqual(TEXT("Two Night Post guards retain all three original LOD meshes"), AuthoredGuardDraws, 6);
            TestEqual(TEXT("Each Night Post guard shows only its selected LOD"), VisibleGuardDraws, 2);
        }

        Pair.Pose(.5f, 1.f);
        TestTrue(TEXT("Both real leaves swing toward the positive hinge face"), Glass[0].Mesh->Bounds.Origin.X > 25. &&
            Glass[1].Mesh->Bounds.Origin.X > 25.);
        Pair.Pose(0.f, -1.f);
        TestEqual(TEXT("Changing barrel side preserves the closed pane plane"), Glass[0].Mesh->Bounds.Origin.X, FirstClosedX, .02);
        TestEqual(TEXT("Changing barrel side preserves the closed pane lateral position"), Glass[0].Mesh->Bounds.Origin.Y, ClosedY, .02);
        Pair.Pose(.5f, -1.f);
        TestTrue(TEXT("Both real leaves swing toward the negative hinge face"), Glass[0].Mesh->Bounds.Origin.X < -25. &&
            Glass[1].Mesh->Bounds.Origin.X < -25.);
    }
    return true;
}

static bool MeasureTitleLite(FAutomationTestBase& Test, TitleDoorLook Look, bool bTwoSidedProbe, bool bFarFace)
{
    if (!FApp::CanEverRender())
    {
        Test.AddInfo(TEXT("Title door transmission is measured under Direct3D 12."));
        return true;
    }
    FString Error;
    const auto Catalog = FCatalog::Load(Error, bTwoSidedProbe);
    if (!Test.TestTrue(*Error, Catalog.IsValid())) return false;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!Test.TestNotNull(TEXT("Title door glass test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    bool bAsync = false;
    ON_SCOPE_EXIT
    {
        if (!bAsync)
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };
    auto* Root = SpawnFixtureRoot(*World);
    if (!Test.TestNotNull(TEXT("Title glass test fixture"), Root)) return false;
    auto* Owner = Root->GetOwner();
    const auto Pair = MakeShared<FInstance>();
    if (!Test.TestTrue(TEXT("The authored optical door pair builds"),
        Catalog->Attach(*Owner, *Root, FVector::ZeroVector, Look, *Pair))) return false;
    const auto Glass = Panes(*Owner);
    if (!Test.TestEqual(TEXT("The pair has both physical vision lites"), Glass.Num(), 2)) return false;
    const FPaneProbe Pane = Glass[0];
    const bool bPoolPorthole = Look.zone == TitleDoorZone::Pool;
    if (bPoolPorthole)
    {
        // The 32-sided source disk spans 42.34 cm. The calibrated pixel patches stay inside its cutout.
        const FVector HalfSize = Pane.Mesh->GetStaticMesh()->GetBoundingBox().GetExtent();
        if (!Test.TestEqual(TEXT("The Pool glass has its authored porthole radius across the leaf"), HalfSize.Y, 21.17, .05) ||
            !Test.TestEqual(TEXT("The Pool glass has its authored porthole radius up the leaf"), HalfSize.Z, 21.17, .05)) return false;
    }
    const FVector Centre = Pane.Mesh->Bounds.Origin;
    const double Axis = bFarFace ? -1. : 1.;

    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Test.TestNotNull(TEXT("The rear checker mesh"), Cube)) return false;
    auto* Marker = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FrontRooms/UnityImported/TitleLenses/M_TitleLens_Troffer_L03_Lens.M_TitleLens_Troffer_L03_Lens"));
    if (!Test.TestNotNull(TEXT("The baked linear emission control material"), Marker)) return false;
    const auto MakeMarker = [&](FLinearColor Color)
    {
        auto* Material = UMaterialInstanceDynamic::Create(Marker, Owner);
        Material->SetVectorParameterValue(TEXT("TitleLensEmission"), Color);
        return Material;
    };
    auto* Red = MakeMarker(RearEmitter);
    auto* Black = MakeMarker(FLinearColor::Black);
    auto* Green = MakeMarker(FLinearColor(.03f, 1.f, .03f));
    FAssetCompilingManager::Get().FinishAllCompilation();
    const auto AddPatch = [&](double Y, UMaterialInterface& Material)
    {
        auto* Patch = NewObject<UStaticMeshComponent>(Owner);
        Owner->AddInstanceComponent(Patch);
        Patch->SetupAttachment(Root);
        Patch->SetMobility(EComponentMobility::Movable);
        Patch->SetStaticMesh(Cube);
        Patch->SetRelativeLocation(Centre + FVector(60. * Axis, Y * Axis, 0.));
        Patch->SetRelativeScale3D(FVector(.12, .4, .5));
        Patch->SetMaterial(0, &Material);
        Patch->RegisterComponent();
        return Patch;
    };
    auto* RedPatch = AddPatch(20., *Red);
    auto* BlackPatch = AddPatch(-20., *Black);

    auto* OpaquePane = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(OpaquePane);
    OpaquePane->SetupAttachment(Root);
    OpaquePane->SetMobility(EComponentMobility::Movable);
    OpaquePane->SetStaticMesh(Pane.Mesh->GetStaticMesh());
    OpaquePane->SetRelativeTransform(Pane.Mesh->GetComponentTransform().GetRelativeTransform(Root->GetComponentTransform()));
    OpaquePane->SetMaterial(0, Green);
    OpaquePane->RegisterComponent();

    const auto AddCapture = [&]
    {
        auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
        auto* Target = NewObject<UTextureRenderTarget2D>(Capture);
        Target->InitCustomFormat(Pixels, Pixels, PF_FloatRGBA, true);
        Target->UpdateResourceImmediate(true);
        Owner->AddInstanceComponent(Capture);
        Capture->SetupAttachment(Root);
        Capture->SetRelativeLocation(Centre - FVector(160. * Axis, 0., 0.));
        Capture->SetRelativeRotation(FVector(Axis, 0., 0.).Rotation());
        Capture->FOVAngle = 32.f;
        Capture->TextureTarget = Target;
        Capture->CaptureSource = SCS_FinalColorHDR;
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = true;
        Capture->ShowFlags.SetEyeAdaptation(false);
        Capture->ShowFlags.SetPostProcessing(true);
        Capture->ShowFlags.SetTonemapper(true);
        Capture->ShowFlags.SetColorGrading(false);
        Capture->ShowFlags.SetDepthOfField(false);
        Capture->ShowFlags.SetBloom(false);
        Capture->ShowFlags.SetAntiAliasing(false);
        Capture->ShowFlags.SetTemporalAA(false);
        Capture->ShowFlags.SetMotionBlur(false);
        Capture->ShowFlags.SetTranslucency(true);
        Capture->ShowFlags.SetFog(false);
        Capture->ShowFlags.SetVolumetricFog(false);
        Capture->ShowFlags.SetGlobalIllumination(false);
        Capture->ShowFlags.SetLumenGlobalIllumination(false);
        Capture->ShowFlags.SetLumenReflections(false);
        Capture->ShowFlags.SetScreenSpaceReflections(false);
        auto& Exposure = Capture->PostProcessSettings;
        Exposure.bOverride_AutoExposureMethod = true;
        Exposure.AutoExposureMethod = AEM_Manual;
        Exposure.bOverride_AutoExposureBias = true;
        Exposure.AutoExposureBias = 0.f;
        Exposure.bOverride_ToneCurveAmount = true;
        Exposure.ToneCurveAmount = 0.f;
        Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
        Exposure.AutoExposureApplyPhysicalCameraExposure = false;
        Capture->bUseRayTracingIfEnabled = false;
        Capture->RegisterComponent();
        return Capture;
    };
    auto* Capture = AddCapture();
    const FVector CameraOrigin = Capture->GetComponentLocation();
    const auto* BaseMaterial = Pane.Material->GetMaterial();
    const TCHAR* ExpectedFolder = bTwoSidedProbe ? TEXT("/Game/FrontRooms/UnityImported/TitleDoorsProbe/Materials/TwoSided/")
        : TEXT("/Game/FrontRooms/UnityImported/TitleDoors/Materials/");
    const TCHAR* ExpectedMaterial = bPoolPorthole ? TEXT("M_TitleDoorTempered") : TEXT("M_TitleDoorWired");
    const FString ExpectedPath = FString(ExpectedFolder) + ExpectedMaterial + TEXT(".") + ExpectedMaterial;
    if (!Test.TestTrue(TEXT("The measured pane uses its exact authored native material package"),
        BaseMaterial && BaseMaterial->GetPathName() == ExpectedPath)) return false;
    Test.AddInfo(FString::Printf(TEXT("Title pane optical %s %s uses mesh %s and base material %s at local camera %s."),
        bTwoSidedProbe ? TEXT("two-sided control") : TEXT("runtime"), bFarFace ? TEXT("far") : TEXT("near"),
        *Pane.Mesh->GetStaticMesh()->GetPathName(), BaseMaterial ? *BaseMaterial->GetPathName() : TEXT("(unresolved)"),
        *Pane.Mesh->GetComponentTransform().InverseTransformPosition(CameraOrigin).ToString()));
    Test.TestTrue(TEXT("The checker patches occupy opposite sides of the capture axis"),
        FVector::DotProduct(RedPatch->GetComponentLocation() - CameraOrigin, Capture->GetRightVector()) > 10.
        && FVector::DotProduct(BlackPatch->GetComponentLocation() - CameraOrigin, Capture->GetRightVector()) < -10.);
    bAsync = true;
    // Tempered source glass has .14 face-on opacity and no wire coverage.
    const float ExpectedSingleFace = bPoolPorthole ? .86f : .80f;
    const float ExpectedLive = bTwoSidedProbe ? .64f : ExpectedSingleFace;
    ADD_LATENT_AUTOMATION_COMMAND(FReadTitleLite(Test, *World, *Capture, *RedPatch, *BlackPatch, *OpaquePane, Pair, Pane, ExpectedLive));
    return true;
}
IMPLEMENT_COMPLEX_AUTOMATION_TEST(FFrontRoomsTitleDoorGlassRenderTest, "FrontRooms.Title.DoorGlassRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FFrontRoomsTitleDoorGlassRenderTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
    Names = {TEXT("Near"), TEXT("Far")};
    Commands = Names;
}

bool FFrontRoomsTitleDoorGlassRenderTest::RunTest(const FString& Case)
{
    return MeasureTitleLite(*this, LobbyDoor, false, Case == TEXT("Far"));
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FFrontRoomsTitleDoorPoolPortholeTest, "FrontRooms.Title.DoorPoolPorthole",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FFrontRoomsTitleDoorPoolPortholeTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
    Names = {TEXT("Near"), TEXT("Far")};
    Commands = Names;
}

bool FFrontRoomsTitleDoorPoolPortholeTest::RunTest(const FString& Case)
{
    return MeasureTitleLite(*this, PoolDoor, false, Case == TEXT("Far"));
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FFrontRoomsTitleDoorTwoSidedProbeTest, "FrontRooms.Probes.TitleDoorTwoSided",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

void FFrontRoomsTitleDoorTwoSidedProbeTest::GetTests(TArray<FString>& Names, TArray<FString>& Commands) const
{
    Names = {TEXT("Near"), TEXT("Far")};
    Commands = Names;
}

bool FFrontRoomsTitleDoorTwoSidedProbeTest::RunTest(const FString& Case)
{
    return MeasureTitleLite(*this, LobbyDoor, true, Case == TEXT("Far"));
}

#endif
