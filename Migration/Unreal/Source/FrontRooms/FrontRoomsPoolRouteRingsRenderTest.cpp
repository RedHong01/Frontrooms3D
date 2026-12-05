#include "FrontRoomsPoolRouteWater.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "FrontRoomsSurfaceReadbackTest.h"
#include "../../../UnrealCore/FrontRoomsPoolPlayerRings.hpp"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "StaticMeshSceneProxyDesc.h"

namespace
{
    using namespace FrontRoomsPoolRouteWater;
    namespace Rings = frontrooms::migration::pool_rings;
    constexpr int32 ViewSize = 96;
    constexpr float EmissionClock = 2.f;
    constexpr float RingAge = .27f;

    struct FProbe
    {
        const TCHAR* Name;
        FVector LocationCm;
        EKind Kind;
        bool bReceivesRing;
    };

    const FProbe Probes[] = {
        {TEXT("Owning registered sheet"), FVector(0., -8., 0.), EKind::Level, true},
        {TEXT("Adjacent registered sheet"), FVector(0., 9.5, 0.), EKind::Club, true},
        {TEXT("Unregistered water surface"), FVector(14., -4., 0.), EKind::Level, false},
        {TEXT("Water surface at the wrong height"), FVector(0., -8., 25.), EKind::Level, false}
    };

    const FRingSheet Sheets[] = {
        {FVector4f(-.3f, -.12f, .03f, .07f), 0.f, 17},
        {FVector4f(.03f, -.12f, .3f, .07f), 0.f, 18}
    };

    class FReadPlayerRing final : public IAutomationLatentCommand
    {
    public:
        FReadPlayerRing(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture)
            : Test(InTest), World(InWorld), Capture(InCapture) {}

        ~FReadPlayerRing() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Prepare(AActor& Owner, USceneComponent& Root, UStaticMesh& Plane)
        {
            auto* Level = LoadSurface(EKind::Level);
            auto* Club = LoadSurface(EKind::Club);
            if (!Test.TestTrue(TEXT("Both production optical water materials are baked"), Level && Club) ||
                !FrontRoomsSurfaceReadbackTest::Prepare(Test, *Level) ||
                !FrontRoomsSurfaceReadbackTest::Prepare(Test, *Club)) return false;

            auto* LevelMid = Frame.Bind(*Level, Owner);
            auto* ClubMid = Frame.Bind(*Club, Owner);
            UTexture* Upload = nullptr;
            if (!Test.TestTrue(TEXT("The water draws from the live frame texture"),
                LevelMid && ClubMid && LevelMid->GetTextureParameterValue(
                    FMaterialParameterInfo(TEXT("PoolRouteRingFrame")), Upload) && Upload && Upload->GetFName() !=
                    FName(TEXT("T_RouteWaterRingFrame")))) return false;

            for (const FProbe& Probe : Probes)
            {
                auto* Patch = NewObject<UStaticMeshComponent>(&Owner);
                Owner.AddInstanceComponent(Patch);
                Patch->SetupAttachment(&Root);
                Patch->SetStaticMesh(&Plane);
                Patch->bDisallowNanite = true;
                Patch->SetMaterial(0, Probe.Kind == EKind::Club ? ClubMid : LevelMid);
                Patch->SetRelativeLocation(Probe.LocationCm);
                Patch->RegisterComponent();
                Patches.Add(Patch);
            }

            const Rings::WaterBody Bodies[] = {
                {17, -.3f, -.12f, .03f, .07f, 0.f},
                {18, .03f, -.12f, .3f, .07f, 0.f}
            };
            Rings::PlayerContact Foot;
            Foot.Report({-.5f, -.14f, 0.f}, EmissionClock - .1f, Bodies, false);
            const auto Footstep = Foot.Report({-.03f, -.14f, 0.f}, EmissionClock, Bodies, false);
            if (!Test.TestTrue(TEXT("The source player contact creates a footstep owned by the first sheet"),
                Footstep && Footstep->kind == Rings::Kind::Footstep && Footstep->waterId == 17)) return false;

            // The nearby footstep sits in slot 16. The others are too far away for their fronts to reach the probes.
            const auto& Event = *Footstep;
            for (int32 Index = 0; Index < 16; ++Index)
            {
                const float X = Event.point.x + (Index == 15 ? 0.f : 5.f + Index);
                Active.Add({FVector4f(X, Event.point.z, RingAge, Event.volume),
                    FVector4f(Event.radius, Event.splashRadius, Event.splashShare, Event.agitation),
                    FVector4f(0.f, 0.f, 0.f, static_cast<float>(Event.waterId))});
            }
            return true;
        }

        bool Update() override
        {
            if (ProbeIndex == UE_ARRAY_COUNT(Probes)) return true;
            const FProbe& Probe = Probes[ProbeIndex];
            auto* Patch = Patches[ProbeIndex];
            if (Warmup == 0)
            {
                Capture.ClearShowOnlyComponents();
                Capture.ShowOnlyComponent(Patch);
                Capture.SetWorldLocationAndRotation(Probe.LocationCm + FVector(0., 0., 70.), FRotator(-90., 0., 0.));
                if (!Test.TestTrue(Probe.Name, Frame.Update(bActive ? TConstArrayView<FRingSlot>(Active)
                    : TConstArrayView<FRingSlot>(), Sheets, EmissionClock + RingAge))) return true;
                ++Warmup;
                return false;
            }

            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Patch->GetSceneProxy() || FStaticMeshSceneProxyDesc(Patch).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() <= 10.f) return false;
                Test.AddError(FString::Printf(TEXT("%s never acquired its production water render proxy."), Probe.Name));
                return true;
            }

            Capture.CaptureScene();
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the optical water GBuffer"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == ViewSize * ViewSize)) return true;
            if (++Warmup < 5) return false;
            Warmup = 0;

            if (!bActive)
            {
                Baseline = MoveTemp(Pixels);
                bActive = true;
            }
            else
            {
                Analyze(Probe, Pixels);
                bActive = false;
                ++ProbeIndex;
            }
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        FRingFrame Frame;
        TArray<UStaticMeshComponent*> Patches;
        TArray<FRingSlot> Active;
        TArray<FLinearColor> Baseline;
        int32 ProbeIndex = 0;
        int32 Warmup = 0;
        bool bActive = false;

        void Analyze(const FProbe& Probe, const TArray<FLinearColor>& Pixels)
        {
            constexpr int32 Border = 8;
            constexpr int32 Side = ViewSize - 2 * Border;
            int32 Covered = 0;
            double Total = 0.;
            float Maximum = 0.f;
            for (int32 Y = Border; Y < ViewSize - Border; ++Y)
            for (int32 X = Border; X < ViewSize - Border; ++X)
            {
                const int32 Index = Y * ViewSize + X;
                const FLinearColor& Before = Baseline[Index];
                const FLinearColor& After = Pixels[Index];
                const float LengthSquared = FMath::Square(After.R) + FMath::Square(After.G) + FMath::Square(After.B);
                if (Before.B > .55f && LengthSquared > .9f && LengthSquared < 1.1f) ++Covered;
                const float Delta = FMath::Max(FMath::Abs(Before.R - After.R), FMath::Abs(Before.G - After.G));
                Total += Delta;
                Maximum = FMath::Max(Maximum, Delta);
            }
            const double Mean = Total / (Side * Side);
            Test.AddInfo(FString::Printf(TEXT("%s ring normal mean %.6f max %.6f, %d/%d water pixels"),
                Probe.Name, Mean, Maximum, Covered, Side * Side));
            Test.TestTrue(FString::Printf(TEXT("%s covers the capture with visible water"), Probe.Name),
                Covered >= (.95 * Side * Side));
            Test.TestTrue(FString::Printf(TEXT("%s has the source's ripple response"), Probe.Name),
                Probe.bReceivesRing ? Mean > .0005 && Maximum > .006f : Maximum <= .0005f);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolPlayerRingRender, "FrontRooms.PoolRoute.PlayerRingRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolPlayerRingRender::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Scene 4 player rings are measured in the native water GBuffer."));
        return true;
    }

    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("Player ring fixture plane"), Plane)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Player ring fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Player ring fixture actor"), Owner))
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        return false;
    }
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Root);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 8.f;
    Capture->CaptureSource = ESceneCaptureSource::SCS_Normal;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->bUpdateOrthoPlanes = true;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ViewSize, ViewSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    auto Command = MakeShared<FReadPlayerRing>(*this, *World, *Capture);
    if (!Command->Prepare(*Owner, *Root, *Plane)) return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(Command);
    return true;
}

#endif
