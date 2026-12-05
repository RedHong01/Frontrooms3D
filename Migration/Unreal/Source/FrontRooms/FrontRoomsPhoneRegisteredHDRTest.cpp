#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneRegisteredLayer.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Camera/CameraComponent.h"
#include "CanvasTypes.h"
#include "ColorManagement/TransferFunctions.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineModule.h"
#include "GameFramework/Actor.h"
#include "LegacyScreenPercentageDriver.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/InverseRotationMatrix.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "RendererInterface.h"
#include "RenderingThread.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"

namespace
{
    constexpr int32 Extent = 288;
    constexpr float PaperWhite = 300.f;

    struct FOutputMode
    {
        EDisplayOutputFormat Format;
        EDisplayColorGamut Gamut;
        const TCHAR* Label;
        float PhoneFieldGreenNits;
    };

    constexpr FOutputMode Modes[] {
        {EDisplayOutputFormat::HDR_ACES_1000nit_ST2084, EDisplayColorGamut::Rec2020_D65, TEXT("PQ Rec.2020"), 176.34f},
        {EDisplayOutputFormat::HDR_ACES_1000nit_ScRGB, EDisplayColorGamut::sRGB_D65, TEXT("linear scRGB"), 185.16f}
    };

    class FPhoneOutputTarget final : public FRenderTarget
    {
    public:
        FPhoneOutputTarget(FTextureRenderTargetResource& InBacking, const FOutputMode& InMode)
            : Backing(InBacking), Mode(InMode) {}

        FIntPoint GetSizeXY() const override { return Backing.GetSizeXY(); }
        const FTextureRHIRef& GetRenderTargetTexture() const override { return Backing.GetRenderTargetTexture(); }
        EDisplayOutputFormat GetDisplayOutputFormat() const override { return Mode.Format; }
        EDisplayColorGamut GetDisplayColorGamut() const override { return Mode.Gamut; }
        bool GetSceneHDREnabled() const override { return true; }
        float GetMinimumLuminanceInNits() const override { return .005f; }
        float GetMaximumLuminanceInNits() const override { return 1000.f; }
        float GetMaximumFullFrameLuminanceInNits() const override { return 1000.f; }
        float GetHDRPaperWhiteInNits() const override { return PaperWhite; }
        const UE::Color::FColorSpace& GetLimitingColorSpace() const override
        {
            return Mode.Gamut == EDisplayColorGamut::Rec2020_D65
                ? UE::Color::FColorSpace::GetRec2020() : UE::Color::FColorSpace::GetSRGB();
        }

    private:
        FTextureRenderTargetResource& Backing;
        const FOutputMode& Mode;
    };

    FLinearColor ReadNits(FLinearColor Device, const FOutputMode& Mode)
    {
        if (Mode.Format == EDisplayOutputFormat::HDR_ACES_1000nit_ST2084)
        {
            const auto Channel = [](float Value) { return UE::Color::DecodeST2084(FMath::Clamp(Value, 0.f, 1.f)); };
            return FLinearColor(Channel(Device.R), Channel(Device.G), Channel(Device.B), 1.f);
        }
        return FLinearColor(Device.R * 80.f, Device.G * 80.f, Device.B * 80.f, 1.f);
    }

    FLinearColor Mean(const TArray<FLinearColor>& Image, FIntRect Rect, const FOutputMode& Mode)
    {
        FLinearColor Sum = FLinearColor::Transparent;
        for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
            for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X)
                Sum += ReadNits(Image[Y * Extent + X], Mode);
        return Sum / static_cast<float>(Rect.Area());
    }

    class FPhoneHDRReadback final : public IAutomationLatentCommand
    {
    public:
        FPhoneHDRReadback(FAutomationTestBase& InTest, UWorld& InWorld, UCameraComponent& InCamera,
            UMaterialInstanceDynamic& InLayer, UStaticMeshComponent& InPlane, UTextureRenderTarget2D& InTarget)
            : Test(InTest), World(InWorld), Camera(InCamera), Layer(InLayer), Plane(InPlane), Target(&InTarget)
        {
            for (auto& ViewState : ViewStates) ViewState.Allocate(World.GetFeatureLevel());
        }

        ~FPhoneHDRReadback() override
        {
            FlushRenderingCommands();
            for (auto& ViewState : ViewStates) ViewState.Destroy();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            const auto& Mode = Modes[ModeIndex];
            if (Frame == 0)
            {
                Plane.SetVisibility(false);
                Layer.SetScalarParameterValue(TEXT("PhoneLayerOpacity"), 1.f);
                Layer.SetScalarParameterValue(TEXT("PhoneDead"), 1.f);
            }
            if (Frame == 5)
            {
                Layer.SetScalarParameterValue(TEXT("PhoneDead"), 0.f);
                Layer.SetScalarParameterValue(TEXT("PhoneLook"), 1.f);
            }
            if (Frame == 10) Layer.SetScalarParameterValue(TEXT("PhoneLook"), 0.f);
            if (Frame == 15)
            {
                Layer.SetScalarParameterValue(TEXT("PhoneLayerOpacity"), 0.f);
                Plane.SetVisibility(true);
            }

            TArray<FLinearColor> Pixels;
            if (!Test.TestTrue(*FString::Printf(TEXT("Read raw %s device values from a real UE render family"), Mode.Label),
                Render(Mode, Pixels))) return true;
            if (Frame == 4) Dead = MoveTemp(Pixels);
            if (Frame == 9) Lit = MoveTemp(Pixels);
            if (Frame == 14) Dark = MoveTemp(Pixels);
            if (Frame++ < 19) return false;

            Verify(Mode, Pixels);
            if (++ModeIndex == UE_ARRAY_COUNT(Modes)) return true;
            Frame = 0;
            return false;
        }

    private:
        bool Render(const FOutputMode& Mode, TArray<FLinearColor>& Pixels)
        {
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            auto* Resource = Target->GameThread_GetRenderTargetResource();
            if (!Resource || !World.Scene) return false;
            FPhoneOutputTarget Output(*Resource, Mode);

            FEngineShowFlags Flags(ESFIM_Game);
            Flags.SetAntiAliasing(false);
            Flags.SetEyeAdaptation(false);
            Flags.SetMotionBlur(false);
            Flags.SetBloom(false);
            FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(&Output, World.Scene, Flags)
                .SetRealtimeUpdate(true).SetTime(World.GetTime()));
            // The two HDR capture sources override the output device with intermediate linear scene color.
            // A normal view keeps the native output format advertised by this target.
            Family.SceneCaptureSource = SCS_FinalColorLDR;
            Family.SetScreenPercentageInterface(new FLegacyScreenPercentageDriver(Family, 1.f));
            Family.ViewExtensions = GEngine->ViewExtensions->GatherActiveExtensions(FSceneViewExtensionContext(World.Scene));
            for (auto& Extension : Family.ViewExtensions) Extension->SetupViewFamily(Family);

            FMinimalViewInfo CameraView;
            Camera.GetCameraView(1.f / 60.f, CameraView);
            FSceneViewInitOptions Init;
            Init.ViewFamily = &Family;
            Init.SceneViewStateInterface = ViewStates[ModeIndex].GetReference();
            Init.PlayerIndex = 0;
            Init.SetViewRectangle(FIntRect(0, 0, Extent, Extent));
            Init.ViewOrigin = CameraView.Location;
            Init.ViewLocation = CameraView.Location;
            Init.ViewRotation = CameraView.Rotation;
            Init.FOV = CameraView.FOV;
            Init.DesiredFOV = CameraView.FOV;
            Init.ViewRotationMatrix = FInverseRotationMatrix(CameraView.Rotation) *
                FMatrix(FPlane(0, 0, 1, 0), FPlane(1, 0, 0, 0), FPlane(0, 1, 0, 0), FPlane(0, 0, 0, 1));
            Init.ProjectionMatrix = CameraView.CalculateProjectionMatrix();
            Init.BackgroundColor = FLinearColor::Black;
            auto* View = new FSceneView(Init);
            Family.Views.Add(View);
            View->StartFinalPostprocessSettings(CameraView.Location);
            View->OverridePostProcessSettings(CameraView.PostProcessSettings, CameraView.PostProcessBlendWeight);
            View->EndFinalPostprocessSettings(Init);
            for (auto& Extension : Family.ViewExtensions) Extension->SetupView(Family, *View);

            FCanvas Canvas(&Output, nullptr, &World, World.GetFeatureLevel());
            GetRendererModule().BeginRenderingViewFamily(&Canvas, &Family);
            FlushRenderingCommands();
            FReadSurfaceDataFlags Read(RCM_MinMax);
            Read.SetLinearToGamma(false);
            return Output.ReadLinearColorPixels(Pixels, Read) && Pixels.Num() == Extent * Extent;
        }

        void Verify(const FOutputMode& Mode, const TArray<FLinearColor>& Physical)
        {
            const FIntRect Dot(115, 115, 165, 165);
            const FIntRect Outside(250, 205, 272, 227);
            const auto Off = Mean(Dead, Dot, Mode);
            const auto Bright = Mean(Lit, Dot, Mode);
            const auto Dim = Mean(Dark, Dot, Mode);
            const auto Field = Mean(Physical, FIntRect(138, 138, 150, 150), Mode);
            const auto OffOutside = Mean(Dead, Outside, Mode);
            const auto LitOutside = Mean(Lit, Outside, Mode);
            const auto DarkOutside = Mean(Dark, Outside, Mode);

            Test.TestTrue(TEXT("Bright cyan ink renders in the authored HDR luminance interval"),
                Bright.G > 100.f && Bright.G < 280.f && Bright.G > Off.G + 100.f && Bright.G > Bright.R + 35.f);
            Test.TestTrue(TEXT("Switching the LCD recipe produces genuine dark dot contrast in linear nits"),
                Dim.G + 70.f < Bright.G && Dim.G < 65.f);
            Test.TestTrue(TEXT("The HDR layer leaves the surrounding lit scene unchanged"),
                OffOutside.G > .15f && OffOutside.Equals(LitOutside, .12f) && OffOutside.Equals(DarkOutside, .12f));

            const auto& Blendables = Camera.PostProcessSettings.WeightedBlendables.Array;
            const auto* Registration = Blendables.IsEmpty() ? nullptr :
                Cast<UFrontRoomsPhoneRegisteredLayer>(Blendables[0].Object.Get());
            Test.TestTrue(TEXT("The normal view supplies a real persistent 3D LUT to the physical panel"),
                Registration && Registration->HasLiveGrade());
            Test.TestTrue(TEXT("With registration hidden, the real emissive panel solves the authored paper-white field"),
                FMath::IsNearlyEqual(Field.G, Mode.PhoneFieldGreenNits, 35.f) && Field.G > Field.R + 30.f);
            Test.AddInfo(FString::Printf(TEXT("%s: output format %d, gamut %d, FP16 target, %.0f nit paper white, "
                "registered field %s, dark %s, off %s and independent physical LCD %s in nits."),
                Mode.Label, static_cast<int32>(Mode.Format), static_cast<int32>(Mode.Gamut), PaperWhite,
                *Bright.ToString(), *Dim.ToString(), *Off.ToString(), *Field.ToString()));
        }

        FAutomationTestBase& Test;
        UWorld& World;
        UCameraComponent& Camera;
        UMaterialInstanceDynamic& Layer;
        UStaticMeshComponent& Plane;
        TStrongObjectPtr<UTextureRenderTarget2D> Target;
        FSceneViewStateReference ViewStates[UE_ARRAY_COUNT(Modes)];
        TArray<FLinearColor> Dead, Lit, Dark;
        int32 ModeIndex = 0;
        int32 Frame = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneRegisteredHDRTest, "FrontRooms.Phone.Display.RegisteredHDR",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneRegisteredHDRTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create an isolated world for the HDR render family"), World)) return false;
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

    auto* Actor = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Spawn the HDR render-camera owner"), Actor)) return false;
    auto* Camera = NewObject<UCameraComponent>(Actor);
    Actor->SetRootComponent(Camera);
    Camera->SetFieldOfView(90.f);
    Camera->AspectRatio = 1.f;
    Camera->SetPostProcessBlendWeight(1.f);
    Camera->PostProcessSettings.bOverride_VignetteType = true;
    Camera->PostProcessSettings.VignetteType = EVignetteType::CosineFourthLaw;
    Camera->PostProcessSettings.bOverride_VignetteIntensity = true;
    Camera->PostProcessSettings.VignetteIntensity = 0.f;
    Camera->RegisterComponent();

    FrontRoomsPhoneRegisteredLayer::FState Registration;
    auto* Layer = Registration.Bind(*Camera);
    auto* PanelParent = FrontRoomsPhoneDockedPanel::Load();
    auto* Shape = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestTrue(TEXT("Load the real baked registered and opaque phone materials"), Layer && PanelParent && Shape)) return false;
    auto* Panel = UMaterialInstanceDynamic::Create(PanelParent, Camera);
    if (!TestNotNull(TEXT("Instance the actual physical panel material"), Panel) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Layer) || !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Panel))
        return false;

    using namespace FrontRoomsPhoneLcdOptics;
    TArray<uint8> Samples;
    Samples.Init(255, Width * Height);
    auto* Dots = MakeMaskTexture(MaskMips(FIntPoint(Width, Height), 1, MoveTemp(Samples)), 1);
    Samples.Init(0, (Width * StripScale) * (StripRows * StripScale) * 2);
    auto* Strip = MakeMaskTexture(MaskMips(FIntPoint(Width * StripScale, StripRows * StripScale), 2, MoveTemp(Samples)), 2);
    if (!TestTrue(TEXT("Create controlled opacity masks sampled by both native phone layers"), Dots && Strip)) return false;
    for (auto* Material : {Panel, Layer})
    {
        Material->SetTextureParameterValue(TEXT("PhoneDots"), Dots);
        Material->SetTextureParameterValue(TEXT("PhoneStrip"), Strip);
        Material->SetScalarParameterValue(TEXT("PhoneDead"), 0.f);
        Material->SetScalarParameterValue(TEXT("PhoneBacklight"), 1.f);
    }
    Layer->SetVectorParameterValue(TEXT("PhoneLayerRect"), FLinearColor(.25f, .15f, .5f, 2.f / 3.f));
    Panel->SetScalarParameterValue(TEXT("PhoneRaisedOptics"), 1.f);
    Panel->SetScalarParameterValue(TEXT("PhoneRaisedWeight"), 0.f);
    Panel->SetScalarParameterValue(TEXT("PhoneLook"), 0.f);
    Registration.SetPanel(Panel);

    const FQuat Facing = FQuat::FindBetweenNormals(FVector::UpVector, -FVector::ForwardVector);
    auto* Receiver = NewObject<UMaterial>(Actor, NAME_None, RF_Transient);
    Receiver->SetShadingModel(MSM_Unlit);
    auto* Emission = NewObject<UMaterialExpressionConstant3Vector>(Receiver);
    Emission->Material = Receiver;
    Emission->Constant = FLinearColor(.02f, .026f, .027f);
    Receiver->GetExpressionCollection().AddExpression(Emission);
    Receiver->GetEditorOnlyData()->EmissiveColor.Connect(0, Emission);
    Receiver->PostEditChange();
    if (!FrontRoomsSurfaceReadbackTest::Prepare(*this, *Receiver)) return false;
    auto* Backdrop = NewObject<UStaticMeshComponent>(Actor);
    Backdrop->SetupAttachment(Camera);
    Backdrop->SetRelativeLocationAndRotation(FVector(180., 0., 0.), Facing);
    Backdrop->SetRelativeScale3D(FVector(6., 6., 1.));
    Backdrop->SetStaticMesh(Shape);
    Backdrop->SetMaterial(0, Receiver);
    Backdrop->SetCastShadow(false);
    Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Backdrop->RegisterComponent();

    auto* Plane = NewObject<UStaticMeshComponent>(Actor);
    Plane->SetupAttachment(Camera);
    Plane->SetRelativeLocationAndRotation(FVector(100., 0., 0.), Facing);
    Plane->SetStaticMesh(Shape);
    Plane->SetMaterial(0, Panel);
    Plane->SetCastShadow(false);
    Plane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Plane->RegisterComponent();
    auto* Target = NewObject<UTextureRenderTarget2D>(Camera);
    Target->InitCustomFormat(Extent, Extent, PF_FloatRGBA, true);
    Target->UpdateResourceImmediate(true);

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FPhoneHDRReadback>(*this, *World, *Camera, *Layer, *Plane, *Target));
    bHandedOff = true;
    return true;
}

#endif

