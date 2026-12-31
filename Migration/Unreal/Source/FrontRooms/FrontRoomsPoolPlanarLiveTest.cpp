#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolPlanarRoute.h"
#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsViewportAudit.h"

#include "Components/BoxReflectionCaptureComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHI.h"
#include "SceneView.h"
#include "UObject/Package.h"

namespace
{
    using FrontRoomsPoolPlanarCapture::FPublishedPlane;
    using FrontRoomsPoolPlanarCapture::FWaterSheet;
    namespace Rules = frontrooms::migration::pool_planar;
    enum class EStep : uint8 { Start, Traced, HallA, DualUltra, High, HallB, ProbeLow, ProbeMedium };

    bool Retired(TConstArrayView<TWeakObjectPtr<USceneCaptureComponent2D>> Before)
    {
        return !Before.ContainsByPredicate([](const auto& Capture) { return Capture.IsValid() && Capture->IsRegistered(); });
    }

    void CaptureComponents(const AActor& Route, TArray<TWeakObjectPtr<USceneCaptureComponent2D>>& Out)
    {
        TArray<USceneCaptureComponent2D*> Components;
        Route.GetComponents(Components);
        Out.Reset();
        for (auto* Capture : Components) Out.Add(Capture);
    }

    bool HasLitReflection(UTextureRenderTarget2D& Image)
    {
        auto* Resource = Image.GameThread_GetRenderTargetResource();
        FReadSurfaceDataFlags Flags(RCM_MinMax);
        Flags.SetLinearToGamma(false);
        TArray<FLinearColor> Pixels;
        if (!Resource || !Resource->ReadLinearColorPixels(Pixels, Flags)) return false;
        int32 Lit = 0;
        for (const auto& Pixel : Pixels)
            if (Pixel.GetLuminance() > .001f) ++Lit;
        return Lit > 32;
    }

    bool HasWaterClip(const FPublishedPlane& Plane, TConstArrayView<FWaterSheet> Sheets)
    {
        for (const auto& Sheet : Sheets)
        {
            if (frontrooms::migration::pool_planar::HeightKey(static_cast<float>(Sheet.SurfaceZ * .01)) != Plane.HeightMillimetres) continue;
            const FVector P = Sheet.DrawableBounds.GetCenter() + FVector(0., 0., .5);
            const FVector4 Clip = Plane.WorldToClip.TransformFVector4(FVector4(P, 1.));
            if (FMath::Abs(Clip.W) > UE_SMALL_NUMBER && FMath::Abs(Clip.Z / Clip.W - 1.) < .001) return true;
        }
        return false;
    }

    class FLivePlanarRoute final : public IAutomationLatentCommand
    {
    public:
        explicit FLivePlanarRoute(FAutomationTestBase& InTest) : Test(InTest), Deadline(FPlatformTime::Seconds() + 40.) {}
        ~FLivePlanarRoute() override
        {
            if (auto* Quality = UGameUserSettings::GetGameUserSettings(); Quality && OriginalReflection.IsSet())
                Quality->SetReflectionQuality(OriginalReflection.GetValue());
        }

        bool Update() override
        {
            const auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Route = Mode ? Mode->GetRoute() : nullptr;
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Scene4 planar live test timed out at stage %d; captures %d, sheets %d."),
                    static_cast<int32>(Step), LastPlanes, LastSheets));
                return true;
            }
            auto* Walker = Player ? Cast<AFrontRoomsPoolRouteWalker>(Player->GetPawn()) : nullptr;
            if (!Route || !Walker || !Route->CurrentPlan()) return false;
            if (!Test.TestEqual(TEXT("The ordinary Scene4_Live game is loaded"), World->GetOutermost()->GetName(),
                FString(TEXT("/Game/FrontRooms/PoolRoute/Scene4_Live")))) return true;
            const auto* Current = Route->CurrentPlanarReflection();
            if (!Test.TestNotNull(TEXT("Scene4 selected its ready planar water materials"), Current)) return true;

            const auto& Plan = *Route->CurrentPlan();
            if (Step == EStep::Start)
            {
                auto* Quality = UGameUserSettings::GetGameUserSettings();
                if (!Test.TestNotNull(TEXT("The local graphics preset exists"), Quality)) return true;
                OriginalReflection = Quality->GetReflectionQuality();
                Quality->SetReflectionQuality(3);
                const int32 HallDeck = Plan.Focus.IndexOfByPredicate([](const auto& Focus)
                    { return Focus.Name == TEXT("Hall from the SW deck"); });
                if (!Test.TestTrue(TEXT("The accepted source route opens on A and has the authored wet hall focus"),
                    Plan.Variant == 0 && HallDeck != INDEX_NONE && Route->StandAt(*Player, HallDeck))) return true;
                Step = EStep::Traced;
                return false;
            }

            const auto Planes = Current->Captured();
            const auto Sheets = Current->Selected();
            LastPlanes = Planes.Num();
            LastSheets = Sheets.Num();
            if (Step == EStep::Traced)
            {
                if (FrontRoomsTracedLight::IsLive())
                {
                    if (++Warmup < 8) return false;
                    Test.TestTrue(TEXT("Traced reflections need no mirror of the pool"), Planes.IsEmpty());
                    Warmup = 0;
                }
                Painted.Emplace();
                Step = EStep::HallA;
                return false;
            }
            if (Step == EStep::ProbeLow || Step == EStep::ProbeMedium)
            {
                if (!Planes.IsEmpty()) return false;
                TArray<UBoxReflectionCaptureComponent*> Probes;
                Route->GetComponents(Probes);
                if (!Test.TestTrue(TEXT("Both probe-only quality tiers retain the authored box captures"),
                    Probes.ContainsByPredicate([](const auto* Probe) { return Probe->IsRegistered(); }))) return true;

                if (Step == EStep::ProbeLow)
                {
                    UGameUserSettings::GetGameUserSettings()->SetReflectionQuality(1);
                    Step = EStep::ProbeMedium;
                    return false;
                }
                CaptureComponents(*Route, LastComponents);
                Test.TestTrue(TEXT("The real route can run EndPlay after releasing its mirrors"), Route->Destroy());
                Test.TestTrue(TEXT("All independent SceneCapture components retire on EndPlay"), Retired(LastComponents));
                return true;
            }
            if (Step == EStep::High)
            {
                if (!CheckHigh(*Player, Planes)) return false;
                CaptureComponents(*Route, ComponentsA);
                UGameUserSettings::GetGameUserSettings()->SetReflectionQuality(3);
                Route->ChangeVariant(*Player);
                Step = EStep::HallB;
                return false;
            }

            if (Step == EStep::DualUltra &&
                (Planes.Num() != 2 || !Planes.ContainsByPredicate([](const auto& P) { return P.HeightMillimetres == -30; }) ||
                !Planes.ContainsByPredicate([](const auto& P) { return P.HeightMillimetres == -450; })))
            {
                Warmup = 0;
                return false;
            }
            if (Planes.IsEmpty()) { Warmup = 0; return false; }
            if (++Warmup < 4) return false;
            Warmup = 0;
            if (!Test.TestTrue(TEXT("There are only two possible captures for the original 12 selected sheets"),
                Planes.Num() <= 2 && Sheets.Num() > 0 && Sheets.Num() <= 12)) return true;

            auto* Receiver = FindObjectFast<UDynamicMeshComponent>(Route, TEXT("RoutePlanarReceivers"));
            auto* Other = FindObjectFast<UDynamicMeshComponent>(Route, TEXT("RouteWaterAndGlazing"));
            if (!Test.TestTrue(TEXT("Receivers split without consuming the glazing, drops, or ceiling overlays"),
                Receiver && Other && Receiver != Other && Receiver->IsRegistered() && Other->IsRegistered())) return true;

            CaptureComponents(*Route, LastComponents);
            for (const auto& Handle : LastComponents)
            {
                const auto* Component = Handle.Get();
                if (!Test.TestTrue(TEXT("Mirror exclusion hides the water receiver and keeps surrounding glazing"),
                    Component && Component->HiddenComponents.Contains(Receiver) && !Component->HiddenComponents.Contains(Other)))
                    return true;
            }
            for (const auto& Plane : Planes)
            {
                if (!Test.TestTrue(TEXT("Published HDR texture, source 5mm clip and camera matrix still describe the same captured frame"),
                    Plane.Texture && Plane.ImageSize.X == Plane.Texture->SizeX && Plane.ImageSize.Y == Plane.Texture->SizeY &&
                    Plane.CaptureFrame <= GFrameCounter && GFrameCounter - Plane.CaptureFrame <= 2 &&
                    HasWaterClip(Plane, Sheets))) return true;
            }
            for (const auto& Plane : Planes)
                if (!HasLitReflection(*Plane.Texture)) return false;

            Test.AddInfo(FString::Printf(TEXT("Scene4 real variant %d: %d rendered planar views, %d source-selected sheets, first actual capture %dx%d"),
                Plan.Variant, Planes.Num(), Sheets.Num(), Planes[0].ImageSize.X, Planes[0].ImageSize.Y));
            if (Step == EStep::HallA)
            {
                if (!Audit.Ready(Test, *Viewport, TEXT("scene4-pool-hall-a"), Plan.Seed)) return false;
                // PL_Leisure at seed 20261001 places ankle water at (9,36) and its lower basin at (9,37).
                const auto* Shallow = Plan.FindCell(FIntPoint(9, 36));
                const auto* Deep = Plan.FindCell(FIntPoint(9, 37));
                if (!Test.TestTrue(TEXT("The accepted A layout contains the two original Leisure water elevations"),
                    Plan.Variant == 0 && Plan.Seed == 20261001 && Shallow && Deep &&
                    Rules::HeightKey(Shallow->Terrain.waterY) == -30 && Rules::HeightKey(Deep->Terrain.waterY) == -450))
                    return true;
                const FTransform& Transform = Route->GetActorTransform();
                const double FootZ = Shallow->Terrain.FloorAt(1.5f, .5f) * 100.;
                const FVector LocalFoot(10850., 2850., FootZ);
                const FVector Start = Transform.TransformPosition(LocalFoot) + FVector::UpVector *
                    (Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.);
                Walker->GetCharacterMovement()->StopMovementImmediately();
                if (!Test.TestTrue(TEXT("The pawn reaches the source Leisure shoreline witness"),
                    Walker->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics)))
                    return true;
                Player->SetControlRotation(Transform.TransformRotation(FRotator(-35., 0., 0.).Quaternion()).Rotator());
                Step = EStep::DualUltra;
                return false;
            }

            if (Step == EStep::DualUltra)
            {
                if (!Audit.Ready(Test, *Viewport, TEXT("scene4-pool-shoreline-a"), Plan.Seed)) return false;
                Test.AddInfo(TEXT("Ultra rendered simultaneous -30mm ankle and -450mm basin captures from the real Leisure shoreline."));
                UGameUserSettings::GetGameUserSettings()->SetReflectionQuality(2);
                Step = EStep::High;
                return false;
            }

            Test.TestTrue(TEXT("Normal A to B swap replaced the route and retired its old reflection cameras"),
                Plan.Variant == 1 && Retired(ComponentsA));
            UGameUserSettings::GetGameUserSettings()->SetReflectionQuality(0);
            Step = EStep::ProbeLow;
            return false;
        }

    private:
        bool CheckHigh(const APlayerController& Player, TConstArrayView<FPublishedPlane> Planes)
        {
            const auto* Local = Player.GetLocalPlayer();
            FSceneViewProjectionData View;
            if (!Local || !Local->ViewportClient || !Local->ViewportClient->Viewport ||
                !Local->GetProjectionData(Local->ViewportClient->Viewport, View)) return false;
            const auto ViewportExtent = View.GetConstrainedViewRect().Size();
            const auto Expected = Rules::TargetSize(Rules::Tier::High, ViewportExtent.X, ViewportExtent.Y);
            if (Planes.Num() != 1 || Planes[0].ImageSize != FIntPoint(Expected.width, Expected.height)) return false;
            const auto& Capture = Planes[0];

            if (LastHighFrame.IsSet() && Capture.CaptureFrame == LastHighFrame.GetValue())
            {
                if (GFrameCounter != HighObservedAt)
                {
                    bHeldHigh = true;
                    Test.TestTrue(TEXT("High retains the exact capture image and projection on the intervening frame"),
                        Capture.Texture == HighTexture.Get() && Capture.WorldToClip.Equals(HighProjection, 0.));
                }
                return false;
            }

            if (LastHighFrame.IsSet() && bHeldHigh)
            {
                Test.TestEqual(TEXT("High keeps the nearest shallow Leisure surface"), Capture.HeightMillimetres, -30);
                const uint64 Gap = Capture.CaptureFrame - LastHighFrame.GetValue();
                Test.TestEqual(TEXT("High refreshes on alternate rendered frames"), Gap, uint64{2});
                Test.AddInfo(FString::Printf(TEXT("High rendered one actual %dx%d Leisure capture with one held frame and capture gap %llu."),
                    Capture.ImageSize.X, Capture.ImageSize.Y, static_cast<unsigned long long>(Gap)));
                return true;
            }
            LastHighFrame = Capture.CaptureFrame;
            HighObservedAt = GFrameCounter;
            HighTexture = Capture.Texture;
            HighProjection = Capture.WorldToClip;
            return false;
        }

        FAutomationTestBase& Test;
        TOptional<FrontRoomsTracedLight::FPaintedForTest> Painted;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline;
        TArray<TWeakObjectPtr<USceneCaptureComponent2D>> ComponentsA, LastComponents;
        TOptional<int32> OriginalReflection;
        TOptional<uint64> LastHighFrame;
        TWeakObjectPtr<UTextureRenderTarget2D> HighTexture;
        FMatrix HighProjection = FMatrix::Identity;
        uint64 HighObservedAt = 0;
        EStep Step = EStep::Start;
        int32 Warmup = 0, LastPlanes = 0, LastSheets = 0;
        bool bHeldHigh = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolPlanarLiveTest, "FrontRooms.Pool.PlanarLiveViews",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolPlanarLiveTest::RunTest(const FString&)
{
    if (!TestTrue(TEXT("A standalone Scene4 client is using the default reflection policy"),
        !GIsEditor && !GUsingNullRHI && FApp::CanEverRender() &&
        !FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPoolPlanarReflection")) &&
        !FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPoolAuthoredProbes")) &&
        !FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPoolProbeOnly"))))
        return false;
    ADD_LATENT_AUTOMATION_COMMAND(FLivePlanarRoute(*this));
    return true;
}
#endif
