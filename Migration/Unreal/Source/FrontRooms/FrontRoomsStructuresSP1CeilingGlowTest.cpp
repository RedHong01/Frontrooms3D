#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsTracedLight.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace SP1 = FrontRoomsStructuresSP1;
    namespace Gallery = FrontRoomsStructuresGallery;
    namespace Special = FrontRoomsLampSpecialMaterials;
    constexpr int32 GlowCapturePixels = 176;
    constexpr int32 GlowControlMargin = 9;
    constexpr auto WallGlow = Special::EPart::WallBoxGlow;
    const FName GlowTag(TEXT("SP1NewWallBoxCeilingGlow"));

    struct FProof
    {
        int32 Fixture;
        FVector Mount, Forward;
        double Stretch;
    };

    // These three coordinates were read from the original live receivers. UE uses north, east, height in cm.
    const FProof Expected[] = {
        {3, FVector(2084.99755859375, 150., 869.800090789795), -FVector::ForwardVector, 3.6000044},
        {8, FVector(600., -1934.99755859375, 659.800052642822), FVector::RightVector, 6.2400022},
        {9, FVector(1500., -1934.99755859375, 659.800052642822), FVector::RightVector, 6.2400012}
    };

    bool SaveGlow(int32 Id, const TCHAR* Phase, const TArray<FLinearColor>& Pixels)
    {
        FString Output;
        if (!FParse::Value(FCommandLine::Get(), TEXT("SP1CeilingGlowPngFolder="), Output)) return true;
        IFileManager::Get().MakeDirectory(*Output, true);
        TArray64<FColor> Image;
        for (const auto& Pixel : Pixels)
        {
            FColor Color = Pixel.ToFColor(true);
            Color.A = 255;
            Image.Add(Color);
        }
        TArray64<uint8> Png;
        FImageUtils::PNGCompressImageArray(GlowCapturePixels, GlowCapturePixels, Image, Png);
        return FFileHelper::SaveArrayToFile(Png, *(Output/FString::Printf(TEXT("sp1-ceiling-lamp-%02d-%s.png"), Id+1, Phase)));
    }

    bool CaptureGlow(UWorld& World, UStaticMeshComponent& Patch, TArray<FLinearColor>& Show, TArray<FLinearColor>& Hidden)
    {
        auto* Sensor = World.SpawnActor<AActor>();
        if (!Sensor) return false;
        ON_SCOPE_EXIT { Sensor->Destroy(); };
        auto* View = NewObject<USceneCaptureComponent2D>(Sensor);
        Sensor->AddInstanceComponent(View);
        Sensor->SetRootComponent(View);
        View->SetWorldLocationAndRotation(Patch.Bounds.Origin - FVector::UpVector * 220., FRotator(90., 0., 0.));
        View->ProjectionType = ECameraProjectionMode::Orthographic;
        View->OrthoWidth = 2. * FMath::Max(Patch.Bounds.BoxExtent.X, Patch.Bounds.BoxExtent.Y) + 150.;
        View->bUpdateOrthoPlanes = true;
        View->CaptureSource = SCS_FinalColorHDR;
        View->ShowFlags.SetEyeAdaptation(false);
        View->ShowFlags.SetBloom(false);
        View->ShowFlags.SetAntiAliasing(false);
        View->ShowFlags.SetScreenPercentage(false);
        View->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
        View->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
        View->bCaptureEveryFrame = false;
        View->bCaptureOnMovement = false;
        View->TextureTarget = NewObject<UTextureRenderTarget2D>(View);
        View->TextureTarget->InitCustomFormat(GlowCapturePixels, GlowCapturePixels, PF_FloatRGBA, true);
        View->TextureTarget->ClearColor = FLinearColor::Black;
        View->TextureTarget->UpdateResourceImmediate(true);
        View->RegisterComponent();
        auto* Resource = View->TextureTarget->GameThread_GetRenderTargetResource();
        if (!Resource) return false;
        FReadSurfaceDataFlags Flags(RCM_MinMax);
        Flags.SetLinearToGamma(false);
        const auto Read = [&](TArray<FLinearColor>& Pixels)
        {
            for (int32 Pass=0; Pass<6; ++Pass)
            {
                View->CaptureScene();
                if (!Resource->ReadLinearColorPixels(Pixels, Flags)) return false;
            }
            return Pixels.Num()==GlowCapturePixels*GlowCapturePixels;
        };
        if (!Read(Show)) return false;
        View->HideComponent(&Patch);
        return Read(Hidden);
    }

    class FSP1CeilingGlowPlay final : public IAutomationLatentCommand
    {
        const FrontRoomsTracedLight::FPaintedForTest Painted; // The glow stands in for bounced light.
        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds()+95.;
        uint64 NextFrame = 0;
        bool bToday = false;

        bool VerifyRadiance(UWorld& World, UStaticMeshComponent& Patch, int32 Id)
        {
            TArray<FLinearColor> Show, Hidden;
            if (!Test.TestTrue(TEXT("Capture identical real HDR ceiling views with and without the exact registered receiver"),
                CaptureGlow(World, Patch, Show, Hidden) && SaveGlow(Id, TEXT("visible"), Show) &&
                SaveGlow(Id, TEXT("hidden"), Hidden))) return false;
            int32 Lit = 0, ChangedBorder = 0;
            float Peak = 0.f, BorderPeak = 0.f;
            for (int32 Y=0; Y<GlowCapturePixels; ++Y)
                for (int32 X=0; X<GlowCapturePixels; ++X)
                {
                    const int32 Pixel = Y*GlowCapturePixels+X;
                    const auto Delta = Show[Pixel]-Hidden[Pixel];
                    const float Diff = FMath::Max3(FMath::Abs(Delta.R), FMath::Abs(Delta.G), FMath::Abs(Delta.B));
                    const bool bBorder = FMath::Min(FMath::Min(X,Y), GlowCapturePixels-1-FMath::Max(X,Y))<GlowControlMargin;
                    if (bBorder)
                    {
                        BorderPeak = FMath::Max(BorderPeak, Diff);
                        ChangedBorder += Diff>.006f;
                    }
                    else
                    {
                        const float Luma = Delta.GetLuminance();
                        Peak = FMath::Max(Peak, Luma);
                        Lit += Luma>.015f;
                    }
                }
            return Test.TestTrue(FString::Printf(
                TEXT("Original lamp %d adds measured ceiling radiance (%d lit, peak %.6f; outside %d, peak %.6f)"),
                Id+1, Lit, Peak, ChangedBorder, BorderPeak), Lit>250 && Peak>.03f && ChangedBorder<10);
        }

        bool VerifyScene(AActor& Owner, UWorld& World)
        {
            TInlineComponentArray<UStaticMeshComponent*> Draws(&Owner);
            Draws.RemoveAll([](const auto* Draw) { return !Draw->ComponentHasTag(GlowTag); });
            if (!Test.TestEqual(TEXT("The real SP1 scene prepares exactly three authored ceiling receivers"), Draws.Num(), 3))
                return false;
            for (const auto& Proof : Expected)
            {
                const FName Id(*FString::Printf(TEXT("SP1WallBox%d"), Proof.Fixture));
                auto** Found = Draws.FindByPredicate([Id](const auto* Draw) { return Draw->ComponentHasTag(Id); });
                if (!Test.TestNotNull(TEXT("Each original flat-lid receiver keeps its fixture ID"), Found)) return false;
                auto& Part = **Found;
                const UStaticMesh* Mesh = ToRawPtr(Part.GetStaticMesh());
                const int32 Slot = Mesh ? Special::FindSlot(*Mesh, WallGlow) : INDEX_NONE;
                const auto* Mat = Slot==INDEX_NONE ? nullptr : Cast<UMaterialInstanceDynamic>(Part.GetMaterial(Slot));
                FLinearColor Source = FLinearColor::Black;
                if (!Test.TestTrue(TEXT("Real source mesh, glow material, registered transform, variant visibility and no collision"),
                    Mesh && Mesh->GetFName()==TEXT("ZL_WALLBOX_Glow") && Mat && Mat->Parent &&
                    Mat->Parent->GetFName()==TEXT("M_ZL_WALLBOX_Glow") &&
                    Mat->GetVectorParameterValue(FMaterialParameterInfo(TEXT("LampGlowDrive")), Source) &&
                    Source.GetLuminance()>.1f && Part.GetVisibleFlag()!=bToday && Part.IsRegistered() &&
                    Part.GetComponentLocation().Equals(Proof.Mount, .02) &&
                    Part.GetForwardVector().Equals(Proof.Forward, .001) &&
                    Part.GetComponentScale().Equals(FVector(Proof.Stretch, Proof.Stretch, 1.), .001) &&
                    !Part.CastShadow && Part.GetCollisionEnabled()==ECollisionEnabled::NoCollision)) return false;

                const FVector Start = Proof.Mount + Proof.Forward * 45. - FVector::UpVector * 40.;
                FHitResult Hit;
                if (!Test.TestTrue(TEXT("The actual ceiling remains solid and lies two millimetres above the non-physical receiver"),
                    World.LineTraceSingleByChannel(Hit, Start, Start + FVector::UpVector*60., ECC_Pawn,
                        FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP1CeilingGlow), false)) &&
                    Hit.GetActor()==&Owner && Hit.ImpactNormal.Z<-.9 &&
                    FMath::IsNearlyEqual(Hit.ImpactPoint.Z, Proof.Mount.Z+.2, .1))) return false;
                if (!bToday && GDynamicRHI && RHIGetInterfaceType()==ERHIInterfaceType::D3D12 &&
                    !VerifyRadiance(World, Part, Proof.Fixture)) return false;
            }
            return true;
        }

    public:
        explicit FSP1CeilingGlowPlay(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(TEXT("The actual SP1 ceiling receiver test did not complete the TODAY switch."));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (!Mode || !Player || !Player->GetPawn<AFrontRoomsStructuresSP1Walker>() || !Viewport->Viewport) return false;
            if (NextFrame==0)
            {
                if (!Test.TestTrue(TEXT("Enter the real SP1 gallery with NEW assets"), World->URL.HasOption(TEXT("StructuresGallery")) &&
                    !Gallery::AssetsToday(*World))) return true;
                NextFrame=GFrameCounter+12;
                return false;
            }
            if (GFrameCounter<NextFrame) return false;
            if (!Test.TestEqual(TEXT("Real semicolon selects TODAY"), Gallery::AssetsToday(*World), bToday)) return true;
            const auto Shell = Mode->GetScene().Shell();
            auto* Shape = Shell.IsEmpty() ? nullptr : Shell[0].Lods[0].Get();
            if (!Test.TestNotNull(TEXT("Use the live SP1 district"), Shape) || !VerifyScene(*Shape->GetOwner(), *World)) return true;
            if (bToday) return true;
            for (const auto Event : {IE_Pressed, IE_Released})
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    EKeys::Semicolon, Event, FPlatformTime::Cycles64()));
            NextFrame=GFrameCounter+10;
            bToday = true;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1CeilingGlowPlayTest, "FrontRooms.Structures.SP1.CeilingGlow.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1CeilingGlowPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP1CeilingGlowPlay(*this));
    return true;
}

#endif
