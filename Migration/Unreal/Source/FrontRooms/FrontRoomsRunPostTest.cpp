#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsRunPost.h"

#include "Camera/CameraTypes.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "SceneView.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunPostTest, "FrontRooms.Run.Post.RoomGrade",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunPostTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Native post-process fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Room = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Room);
    Room->SetRootComponent(Root);
    Room->AddInstanceComponent(Root);
    Root->RegisterComponent();
    const FTransform Pose(FRotator(0., 90., 0.), FVector(115., -750., 290.));
    auto Volumes = FrontRoomsRunPost::Attach(*Room, *Root, Pose, 2700.f, 70.f);
    if (!TestEqual(TEXT("The body and both hand-over mouths are registered"), Volumes.Num(), 3)) return false;

    const auto Sample = [World, &Pose](FVector Point)
    {
        FEngineShowFlags Flags(ESFIM_Game);
        FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(nullptr, World->Scene, Flags));
        FSceneViewInitOptions Options;
        Options.ViewFamily = &Family;
        Options.ViewOrigin = Pose.TransformPosition(Point);
        Options.ViewLocation = Options.ViewOrigin;
        Options.SetViewRectangle(FIntRect(0, 0, 64, 64));
        Options.ViewRotationMatrix = FMatrix::Identity;
        Options.ProjectionMatrix = FMinimalViewInfo().CalculateProjectionMatrix();
        FSceneView View(Options);
        View.StartFinalPostprocessSettings(Options.ViewLocation);
        return View.FinalPostProcessSettings;
    };

    const auto Stock = Sample({900., 400., 160.});
    const auto Full = Sample({900., 0., 160.});
    const FrontRoomsGrade::FLook& Run = FrontRoomsGrade::Look(FrontRoomsGrade::EZone::Run);
    TestTrue(TEXT("The room takes the source's fixed exposure, saturation and contrast"),
        Full.AutoExposureMethod == AEM_Manual && FMath::IsNearlyEqual(Full.AutoExposureBias, -.1f, 1.e-6f) &&
        FMath::IsNearlyEqual(Full.ColorSaturation.W, .9, 1.e-6) && FMath::IsNearlyEqual(Full.ColorContrast.W, 1.12, 1.e-6));
    TestTrue(TEXT("It takes the whole look: bloom and vignette too"),
        FMath::IsNearlyEqual(Full.BloomThreshold, Run.BloomThreshold, 1.e-6f) &&
        FMath::IsNearlyEqual(Full.BloomIntensity, Run.BloomIntensity, 1.e-6f) &&
        FMath::IsNearlyEqual(Full.VignetteIntensity, Run.Vignette, 1.e-6f));
    for (int32 Zone = 0; Zone < int32(FrontRoomsGrade::EZone::Count); ++Zone)
    {
        FPostProcessSettings Settings;
        FrontRoomsGrade::Write(Settings, FrontRoomsGrade::Look(FrontRoomsGrade::EZone(Zone)));
        TestTrue(TEXT("No zone lets the exposure adapt"),
            Settings.bOverride_AutoExposureMethod && Settings.AutoExposureMethod == AEM_Manual);
    }

    struct FProbe { const TCHAR* Label; FVector Point; double SourceWeight; };
    const FProbe Probes[] = {
        {TEXT("Main room"), {900., 0., 160.}, 1.},
        {TEXT("Long wall mid-blend"), {900., 165., 160.}, .75},
        {TEXT("Adjacent Level 0 at the wall cutoff"), {900., 180., 160.}, 0.},
        {TEXT("Entrance mid-blend: 50cm away from the wall"), {-58., 0., 160.}, .75},
        {TEXT("Goal mid-blend: 50cm into the next room"), {2758., 0., 160.}, .75},
        {TEXT("Goal outside the aperture: squared two-axis distance"), {2758., 89., 160.}, .5979},
        {TEXT("Overlapping entrance and body weights"), {-17., 0., 160.}, 1. - (289. / 900.) * (81. / 10000.)},
        {TEXT("Next room beyond the mouth cutoff"), {2810., 0., 160.}, 0.},
        {TEXT("Floor above outside the bounded volume"), {900., 0., 335.}, 0.}
    };
    for (const auto& Probe : Probes)
    {
        const auto Actual = Sample(Probe.Point);
        const float Bias = FMath::Lerp(Stock.AutoExposureBias, Run.Exposure, float(Probe.SourceWeight));
        const float Vignette = FMath::Lerp(Stock.VignetteIntensity, Run.Vignette, float(Probe.SourceWeight));
        TestTrue(Probe.Label, FMath::IsNearlyEqual(Actual.AutoExposureBias, Bias, 1.e-6f) &&
            FMath::IsNearlyEqual(Actual.VignetteIntensity, Vignette, 1.e-6f));
    }

    FrontRoomsRunPost::Remove(Volumes);
    const auto FormerRoom = Sample({900., 0., 160.});
    TestTrue(TEXT("Unloading the Run! room removes every post-process override"),
        Volumes.IsEmpty() && FormerRoom.AutoExposureBias == Stock.AutoExposureBias &&
        FormerRoom.ColorSaturation == Stock.ColorSaturation && FormerRoom.VignetteIntensity == Stock.VignetteIntensity);
    return true;
}

#endif