#include "FrontRoomsCampaign.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/SceneCaptureComponent2D.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionSingleLayerWaterMaterialOutput.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    constexpr int32 ReadSize = 112;
    const FName MotionTag(TEXT("FrontRooms.TitleWaterRippleTest"));
    enum class EPhase : uint8 { LitStart, LitAdvance, LitFreeze, DarkStart, DarkAdvance, DarkFreeze, Count };

    class FReadTitleWater final : public IAutomationLatentCommand
    {
    public:
        FReadTitleWater(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            IConsoleVariable& InMotion, TFunction<void(EPhase)> InBegin)
            : Test(InTest), World(InWorld), Capture(InCapture), Motion(InMotion), Begin(MoveTemp(InBegin))
        {
            Start();
        }

        ~FReadTitleWater() override
        {
            Motion.Unset(ECVF_SetByConsole, MotionTag);
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("Native title pool normal render target"), Target)) return true;
            Capture.CaptureScene();
            TArray<FColor> Fence;
            Target->ReadPixels(Fence, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
            if (++Warmup <= 5)
            {
                ReadyAt = GFrameCounter + 1;
                return false;
            }

            auto& Frame = Samples[Phase];
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the real title water normal GBuffer"),
                Target->ReadLinearColorPixels(Frame, Flags) && Frame.Num() == ReadSize * ReadSize)) return true;
            if (++Phase == int32(EPhase::Count))
            {
                Compare(EPhase::LitStart, EPhase::LitAdvance, EPhase::LitFreeze, TEXT("lit"));
                Compare(EPhase::DarkStart, EPhase::DarkAdvance, EPhase::DarkFreeze, TEXT("dark"));
                return true;
            }
            Start();
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        IConsoleVariable& Motion;
        TFunction<void(EPhase)> Begin;
        TArray<FLinearColor> Samples[int32(EPhase::Count)];
        int32 Phase = 0;
        int32 Warmup = 0;
        uint64 ReadyAt = 0;

        void Start()
        {
            Begin(static_cast<EPhase>(Phase));
            Warmup = 0;
            ReadyAt = GFrameCounter + 2;
        }

        void Compare(EPhase Start, EPhase Advance, EPhase Freeze, const TCHAR* Name)
        {
            const auto& Before = Samples[int32(Start)];
            const auto& Moving = Samples[int32(Advance)];
            const auto& Still = Samples[int32(Freeze)];
            int32 Coverage = 0;
            double Changed = 0., Frozen = 0.;
            constexpr int32 Border = 14;
            for (int32 Y = Border; Y < ReadSize - Border; ++Y)
            for (int32 X = Border; X < ReadSize - Border; ++X)
            {
                const int32 Index = Y * ReadSize + X;
                if (FMath::Min3(Before[Index].B, Moving[Index].B, Still[Index].B) < .7f) continue;
                ++Coverage;
                Changed += FMath::Abs(Before[Index].R - Moving[Index].R) + FMath::Abs(Before[Index].G - Moving[Index].G);
                Frozen += FMath::Abs(Moving[Index].R - Still[Index].R) + FMath::Abs(Moving[Index].G - Still[Index].G);
            }
            Changed /= FMath::Max(Coverage, 1);
            Frozen /= FMath::Max(Coverage, 1);
            Test.AddInfo(FString::Printf(TEXT("Title %s basin: %d water-normal pixels, advancing delta %.7f, frozen delta %.7f."),
                Name, Coverage, Changed, Frozen));
            Test.TestTrue(TEXT("The actual basin water fills the normal sampling area"), Coverage > 6000);
            Test.TestTrue(TEXT("The production title water visibly advances at the next texture frames"), Changed > .001);
            Test.TestTrue(TEXT("Turning camera motion off keeps the current rendered ripple phase"), Frozen < .00035);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleWaterRippleTest, "FrontRooms.Title.AmbientWaterRipples",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleWaterRippleTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    using frontrooms::migration::TitleFamily;
    FString Error;
    const auto Catalog = FrontRoomsTitleVignetteArt::FCatalog::Load(Error);
    if (!TestTrue(*FString::Printf(TEXT("Load the native title art catalog (%s)"), *Error), Catalog.IsValid())) return false;

    auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (!TestNotNull(TEXT("The normal camera motion setting controls water"), Motion)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Native title water fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    bool bHandedOff = false;
    ON_SCOPE_EXIT
    {
        if (!bHandedOff)
        {
            Motion->Unset(ECVF_SetByConsole, MotionTag);
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };

    auto* Title = World->SpawnActor<AFrontRoomsTitleCamera>();
    if (!TestNotNull(TEXT("The production title runtime actor"), Title)) return false;
    const TitleFamily Families[] = {TitleFamily::Pool, TitleFamily::DarkPool};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Families); ++Index)
    {
        auto& Room = Title->Rooms[Index];
        auto* Root = NewObject<USceneComponent>(Title);
        Title->AddInstanceComponent(Root);
        Root->SetupAttachment(Title->GetRootComponent());
        Root->SetRelativeLocation(FVector(Index * 1800., 0., 0.));
        Root->RegisterComponent();
        Room.Root = Root;
        if (!TestTrue(TEXT("Attach an original fenced title pool vignette"),
            Catalog->Attach(*Title, *Root, Families[Index], nullptr, Room.Art))) return false;
        auto* Part = Room.Art.Water.Get();
        auto* Bound = Room.Art.WaterRipple.Get();
        float Seconds = -1.f;
        if (!TestTrue(TEXT("The authored water slot owns the phase-driven native material"),
            Part && Bound && Part->GetMaterial(0) == Bound && !Part->IsVisible() &&
            Bound->GetScalarParameterValue(FMaterialParameterInfo(FrontRoomsTitleVignetteArt::WaterRippleClockParameter), Seconds)
            && Seconds == 0.f)) return false;
        const auto* Material = Bound->GetMaterial();
        const auto* Data = Material->GetEditorOnlyData();
        if (!TestTrue(TEXT("The same desktop driver writes normal and perceptual roughness on real single-layer water"),
            Material->GetShadingModels().HasShadingModel(MSM_SingleLayerWater) &&
            Data->Normal.Expression && Data->Normal.Expression == Data->Roughness.Expression &&
            Data->Normal.OutputIndex == 0 && Data->Roughness.OutputIndex == 1)) return false;
        bool bAbsorptionMatches = false;
        for (const UMaterialExpression* Expression : Material->GetExpressions())
        {
            const auto* Optical = Cast<UMaterialExpressionSingleLayerWaterMaterialOutput>(Expression);
            if (!Optical) continue;
            const auto* Absorption = Cast<UMaterialExpressionConstant3Vector>(Optical->AbsorptionCoefficients.Expression);
            bAbsorptionMatches = Absorption && Absorption->Constant.Equals(FLinearColor(.0116f, .00192f, .00024f), .000001f);
        }
        if (!TestTrue(TEXT("The source deep turquoise absorption stays on both title variants"), bAbsorptionMatches))
            return false;
    }

    auto& Lit = Title->Rooms[0].Art;
    auto& Dark = Title->Rooms[1].Art;
    Motion->Set(1.f, ECVF_SetByConsole, MotionTag);
    Title->UpdateWaterRipples(.3f);
    TestEqual(TEXT("No hidden water advances the title clock"), Title->TitleWaterSeconds, 0.);
    Lit.SetWaterVisible(true);
    Dark.SetWaterVisible(true);
    Title->UpdateWaterRipples(.25f);

    const auto ReadPhase = [](const auto& Art)
    {
        return Art.WaterRipple->K2_GetScalarParameterValue(FrontRoomsTitleVignetteArt::WaterRippleClockParameter);
    };
    if (!TestTrue(TEXT("Two visible basins receive the same single frame advance"),
        Title->TitleWaterSeconds == .25 && ReadPhase(Lit) == .25f && ReadPhase(Dark) == .25f)) return false;

    auto* Capture = NewObject<USceneCaptureComponent2D>(Title);
    Title->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Title->GetRootComponent());
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 124.f;
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_Normal;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ReadSize, ReadSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    const auto Begin = [this, Title, Capture, Motion, ReadPhase](EPhase Phase)
    {
        const bool bLit = Phase < EPhase::DarkStart;
        auto& Basin = Title->Rooms[bLit ? 0 : 1].Art;
        const bool bFreeze = Phase == EPhase::LitFreeze || Phase == EPhase::DarkFreeze;
        const bool bAdvance = Phase == EPhase::LitAdvance || Phase == EPhase::DarkAdvance;
        if (Phase == EPhase::DarkStart) Title->Rooms[0].Art.SetWaterVisible(false);
        Motion->Set(bFreeze ? 0.f : 1.f, ECVF_SetByConsole, MotionTag);
        const float Previous = ReadPhase(Basin);
        Title->UpdateWaterRipples(bAdvance ? .093f : bFreeze ? .6f : 0.f);
        const float Next = ReadPhase(Basin);
        if (bFreeze) TestEqual(TEXT("The visible sheet retains its exact phase under reduced motion"), Next, Previous);
        if (bAdvance) TestTrue(TEXT("At least one visible sheet advances the shared title clock"), Next > Previous);
        auto* Part = Basin.Water.Get();
        Capture->ClearShowOnlyComponents();
        Capture->ShowOnlyComponent(Part);
        // The original basins run X 150..1050 cm and lie on either side of the Y ±125 cm causeway.
        const FVector Focus = Part->GetComponentTransform().TransformPosition(FVector(600., 285., -5.));
        Capture->SetWorldLocationAndRotation(Focus + FVector(0., 0., 180.), FRotator(-90., 0., 0.));
    };
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadTitleWater>(*this, *World, *Capture, *Motion, Begin));
    bHandedOff = true;
    return true;
}

#endif
