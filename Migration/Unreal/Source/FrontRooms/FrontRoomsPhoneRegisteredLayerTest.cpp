#include "FrontRoomsPhoneRegisteredLayer.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "Camera/CameraComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    constexpr int32 Extent = 288;

    class FReadRegisteredPhone final : public IAutomationLatentCommand
    {
    public:
        FReadRegisteredPhone(FAutomationTestBase& InTest, UWorld& InWorld,
            USceneCaptureComponent2D& InCapture, UMaterialInstanceDynamic& InLayer)
            : Test(InTest), World(InWorld), Capture(InCapture), Layer(InLayer) {}

        ~FReadRegisteredPhone() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (Step == 0) Layer.SetScalarParameterValue(TEXT("PhoneDead"), 1.f);
            if (Step == 4)
            {
                Layer.SetScalarParameterValue(TEXT("PhoneDead"), 0.f);
                Layer.SetScalarParameterValue(TEXT("PhoneLook"), 1.f);
            }
            if (Step == 8) Layer.SetScalarParameterValue(TEXT("PhoneLook"), 0.f);
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            TArray<FLinearColor> Pixels;
            if (!Test.TestTrue(TEXT("Read real after-tonemap LCD render target"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == Extent * Extent))
                return true;
            if (Step == 3) Dead = MoveTemp(Pixels);
            if (Step == 7) Lit = MoveTemp(Pixels);
            if (Step++ < 11) return false;

            const auto Mean = [](const TArray<FLinearColor>& Image, FIntRect Range)
            {
                FLinearColor Accum = FLinearColor::Transparent;
                for (int32 Y = Range.Min.Y; Y < Range.Max.Y; ++Y)
                    for (int32 X = Range.Min.X; X < Range.Max.X; ++X)
                        Accum += Image[Y * Extent + X];
                return Accum / float(Range.Area());
            };
            const FIntRect Ink(100, 100, 160, 160);
            const FIntRect Outside(250, 200, 275, 225);
            const FLinearColor Bright = Mean(Lit, Ink);
            const FLinearColor Dark = Mean(Pixels, Ink);
            const FLinearColor Off = Mean(Dead, Ink);
            Test.TestTrue(TEXT("The post-tonemap layer directly adds the bright cyan dot in linear display space"),
                Bright.G > Off.G + .5f && Bright.R > Off.R + .12f);
            Test.TestTrue(TEXT("The dark dot reduces the bright overlay result"),
                Dark.G + .5f < Bright.G && Dark.R + .12f < Bright.R);
            Test.TestTrue(TEXT("The registered optical layer passes surrounding scene pixels through unchanged"),
                Mean(Dead, Outside).Equals(Mean(Lit, Outside), 1e-4f) &&
                Mean(Dead, Outside).Equals(Mean(Pixels, Outside), 1e-4f));
            Test.AddInfo(FString::Printf(TEXT("Registered LCD central mean: dead=%s bright=%s dark=%s"),
                *Off.ToString(), *Bright.ToString(), *Dark.ToString()));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UMaterialInstanceDynamic& Layer;
        TArray<FLinearColor> Dead, Lit;
        int32 Step = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneRegisteredLayerTest, "FrontRooms.Phone.Display.RegisteredLayer",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneRegisteredLayerTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Registered phone capture world"), World)) return false;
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
    auto* Camera = NewObject<UCameraComponent>(Actor);
    Actor->SetRootComponent(Camera);
    Camera->SetPostProcessBlendWeight(1.f);
    Camera->RegisterComponent();
    FrontRoomsPhoneRegisteredLayer::FState Registration;
    auto* Layer = Registration.Bind(*Camera);
    if (!TestNotNull(TEXT("The normal local camera binds the registered LCD pass"), Layer) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Layer)) return false;

    using namespace FrontRoomsPhoneLcdOptics;
    TArray<uint8> Pixels;
    Pixels.Init(255, Width * Height);
    auto* Dots = MakeMaskTexture(MaskMips(FIntPoint(Width, Height), 1, MoveTemp(Pixels)), 1);
    Pixels.Init(0, (Width * StripScale) * (StripRows * StripScale) * 2);
    auto* Strip = MakeMaskTexture(MaskMips(FIntPoint(Width * StripScale, StripRows * StripScale), 2, MoveTemp(Pixels)), 2);
    if (!TestTrue(TEXT("The compositor uses the native dot and RG strip textures"), Dots && Strip)) return false;
    Layer->SetTextureParameterValue(TEXT("PhoneDots"), Dots);
    Layer->SetTextureParameterValue(TEXT("PhoneStrip"), Strip);
    Layer->SetVectorParameterValue(TEXT("PhoneLayerRect"), FLinearColor(.25f, .15f, .5f, 2.f / 3.f));
    auto* Capture = NewObject<USceneCaptureComponent2D>(Actor);
    Capture->SetupAttachment(Camera);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->CaptureSource = SCS_FinalToneCurveHDR;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->PostProcessSettings = Camera->PostProcessSettings;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(Extent, Extent, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    Registration.Hide();
    TestTrue(TEXT("Lowering the phone removes the full-screen pass from the player camera"),
        Camera->PostProcessSettings.WeightedBlendables.Array.IsEmpty());
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadRegisteredPhone>(*this, *World, *Capture, *Layer));
    bHandedOff = true;
    return true;
}
#endif
