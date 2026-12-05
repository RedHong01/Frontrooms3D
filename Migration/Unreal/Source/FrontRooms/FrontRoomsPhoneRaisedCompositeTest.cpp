#include "FrontRoomsPhoneDockedPanel.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshSceneProxyDesc.h"

namespace
{
    constexpr int32 ImageSize = 832;

    UMaterial* BuildPhoneProbe(UObject& Outer, UMaterial& Optics)
    {
        auto* Probe = DuplicateObject<UMaterial>(&Optics, &Outer);
        Probe->ClearFlags(RF_Public | RF_Standalone);
        Probe->SetFlags(RF_Transient);
        auto& Graph = *Probe->GetEditorOnlyData();
        auto* Filter = Cast<UMaterialExpressionCustom>(Graph.ClearCoat.Expression);
        if (!Filter || !Filter->Inputs.ContainsByPredicate([](const FCustomInput& Input)
            { return Input.InputName == TEXT("Raised"); }))
            return nullptr;
        // Sample the production emission and coat outputs before exposure or lighting.
        auto* Channels = NewObject<UMaterialExpressionCustom>(Probe);
        Channels->Material = Probe;
        Channels->OutputType = CMOT_Float3;
        Channels->Code = TEXT("return float3(Panel.r, Reflection, 0.0);");
        Channels->Inputs.SetNum(2);
        Channels->Inputs[0].InputName = TEXT("Panel");
        Channels->Inputs[0].Input.Connect(0, Filter);
        Channels->Inputs[1].InputName = TEXT("Reflection");
        Channels->Inputs[1].Input.Connect(Graph.ClearCoat.OutputIndex, Filter);
        Probe->GetExpressionCollection().AddExpression(Channels);
        Probe->SetShadingModel(MSM_DefaultLit);
        Graph.BaseColor.Connect(0, Channels);
        Graph.EmissiveColor = {};
        Probe->PostEditChange();
        return Probe;
    }

    UTexture2D* PhoneDots(uint8 Coverage)
    {
        using namespace FrontRoomsPhoneLcdOptics;
        TArray<uint8> Pixels;
        Pixels.Init(Coverage, Width * Height);
        return MakeMaskTexture(MaskMips(FIntPoint(Width, Height), 1, MoveTemp(Pixels)), 1);
    }

    UTexture2D* PhoneStrip(bool bAuthored)
    {
        using namespace FrontRoomsPhoneLcdOptics;
        const FIntPoint Size(Width * StripScale, StripRows * StripScale);
        TArray<uint8> Pixels;
        if (bAuthored)
        {
            FFrontRoomsPhoneLcdFrame Frame;
            Frame.Date = 102;
            Frame.SolidBars = 5;
            Frame.Segments = 2;
            Pixels = FrontRoomsPhoneDockedPanel::DockedStrip(Frame);
        }
        else
        {
            Pixels.Init(0, Size.X * Size.Y * 2);
        }
        return MakeMaskTexture(MaskMips(Size, 2, MoveTemp(Pixels)), 2);
    }

    class FReadPhoneOptics final : public IAutomationLatentCommand
    {
    public:
        FReadPhoneOptics(FAutomationTestBase& InTest, UWorld& InWorld, UStaticMeshComponent& InPanel,
            USceneCaptureComponent2D& InCapture, UMaterialInstanceDynamic& InSurface)
            : Test(InTest), World(InWorld), Panel(InPanel), Capture(InCapture), Surface(InSurface),
              Blank(PhoneDots(0)), Ink(PhoneDots(255)), BlankStrip(PhoneStrip(false)), RealStrip(PhoneStrip(true)) {}

        ~FReadPhoneOptics() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (Step == INDEX_NONE)
            {
                if (!Test.TestTrue(TEXT("Build the native mask mips and actual authored strip"),
                    Blank.Get() && Ink.Get() && BlankStrip.Get() && RealStrip.Get()))
                    return true;
                Begin(0);
            }
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Panel.GetSceneProxy() || FStaticMeshSceneProxyDesc(&Panel).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() < 12.f) return false;
                Test.AddError(TEXT("The optical probe did not receive its raster mesh proxy."));
                return true;
            }
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            Capture.CaptureScene();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (Settling++ < 3)
            {
                Target->ReadLinearColorPixels(Pixels, Flags, FIntRect(0,0,1,1));
                return false;
            }
            if (!Test.TestTrue(TEXT("Read the SM6 LCD outputs through the native Base Color capture"),
                Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == ImageSize * ImageSize))
                return true;

            if (Step == 0) Bare = MoveTemp(Pixels);
            if (Step == 1)
            {
                Grain = MoveTemp(Pixels);
                const int32 N = CountChanges(Bare, Grain, true);
                Test.TestTrue(TEXT("Only raised glass has visible static per-pixel grain"), N > 1000);
                Test.AddInfo(FString::Printf(TEXT("LCD grain: %d changed central pixels"), N));
            }
            if (Step == 2)
            {
                const int32 N = CountChanges(Grain, Pixels, false);
                Test.TestTrue(TEXT("The optical filter renders the independent authored RG strip"), N > 100);
                Test.AddInfo(FString::Printf(TEXT("LCD strip: %d changed pixels"), N));
                Bare.Reset();
                Grain.Reset();
            }
            if (Step == 3)
            {
                DockedInk = Average(Pixels);
                Test.TestTrue(TEXT("Docked LCD keeps its native reflection through dark dots"), DockedInk.G > .99f);
            }
            if (Step == 4)
            {
                const FLinearColor RaisedInk = Average(Pixels);
                Test.TestTrue(TEXT("At 3.75 px per dot the raised gap closes and darkens ink while rejecting glare"),
                    RaisedInk.R + .005f < DockedInk.R && RaisedInk.G > .005f && RaisedInk.G < .08f);
                Test.AddInfo(FString::Printf(TEXT("LCD dark dots (red, coat): docked=(%.5f, %.5f) raised=(%.5f, %.5f)"),
                    DockedInk.R, DockedInk.G, RaisedInk.R, RaisedInk.G));
            }
            if (Step == 5)
            {
                const FLinearColor RaisedLight = Average(Pixels);
                Test.TestTrue(TEXT("Bright dots retain native coat and backlight"), RaisedLight.R > .12f && RaisedLight.G > .99f);
                return true;
            }
            Begin(Step + 1);
            return false;
        }

    private:
        void Begin(int32 Next)
        {
            Step = Next;
            Settling = 0;
            Surface.SetTextureParameterValue(TEXT("PhoneDots"), Step >= 3 ? Ink.Get() : Blank.Get());
            Surface.SetTextureParameterValue(TEXT("PhoneStrip"), Step == 2 ? RealStrip.Get() : BlankStrip.Get());
            Surface.SetScalarParameterValue(TEXT("PhoneRaisedOptics"), Step == 0 || Step == 3 ? 0.f : 1.f);
            Surface.SetScalarParameterValue(TEXT("PhoneLook"), Step == 5 ? 1.f : 0.f);
        }

        static int32 CountChanges(TConstArrayView<FLinearColor> A, TConstArrayView<FLinearColor> B, bool bCentral)
        {
            const int32 Lo = bCentral ? ImageSize * 3 / 8 : 0;
            const int32 Hi = bCentral ? ImageSize * 5 / 8 : ImageSize;
            int32 Count = 0;
            for (int32 Y = Lo; Y < Hi; ++Y)
                for (int32 X = Lo; X < Hi; ++X)
                {
                    const int32 At = Y * ImageSize + X;
                    Count += FMath::Abs(A[At].R - B[At].R) > (bCentral ? .002f : .03f);
                }
            return Count;
        }

        static FLinearColor Average(TConstArrayView<FLinearColor> Pixels)
        {
            constexpr int32 Lo = ImageSize * 3 / 8, Hi = ImageSize * 5 / 8;
            FLinearColor Result = FLinearColor::Transparent;
            for (int32 Y = Lo; Y < Hi; ++Y)
                for (int32 X = Lo; X < Hi; ++X)
                    Result += Pixels[Y * ImageSize + X];
            return Result / float((Hi - Lo) * (Hi - Lo));
        }

        FAutomationTestBase& Test;
        UWorld& World;
        UStaticMeshComponent& Panel;
        USceneCaptureComponent2D& Capture;
        UMaterialInstanceDynamic& Surface;
        TStrongObjectPtr<UTexture2D> Blank, Ink, BlankStrip, RealStrip;
        int32 Step = INDEX_NONE, Settling = 0;
        TArray<FLinearColor> Bare, Grain;
        FLinearColor DockedInk = FLinearColor::Transparent;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneRaisedCompositeTest, "FrontRooms.Phone.Display.RaisedComposite",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneRaisedCompositeTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* Optics = Cast<UMaterial>(FrontRoomsPhoneDockedPanel::Load());
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestTrue(TEXT("Load the real LCD material and a controlled UV patch"), Optics && Plane)) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("LCD capture world"), World)) return false;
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
    if (!TestNotNull(TEXT("LCD capture owner"), Actor)) return false;
    auto* Panel = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Panel);
    Panel->SetStaticMesh(Plane);
    // The screen's 42x56 active opening within the 46x60 window resolves 144x192 dots at 3.75 pixels each.
    Panel->SetWorldScale3D(FVector(144.0 * 3.75 * 46.0 / (42.0 * ImageSize),
        192.0 * 3.75 * 60.0 / (56.0 * ImageSize), 1.0));
    auto* Material = BuildPhoneProbe(*Panel, *Optics);
    if (!TestNotNull(TEXT("The diagnostic reads the generated production optical graph"), Material) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Material)) return false;
    auto* Surface = UMaterialInstanceDynamic::Create(Material, Panel);
    Panel->SetMaterial(0, Surface);
    Panel->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Actor);
    Capture->SetupAttachment(Panel);
    Capture->SetWorldLocationAndRotation(FVector(0, 0, 200), FRotator(-90, 0, 0));
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 100.f;
    Capture->CaptureSource = SCS_BaseColor;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ImageSize, ImageSize, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadPhoneOptics>(*this, *World, *Panel, *Capture, *Surface));
    bHandedOff = true;
    return true;
}
#endif
