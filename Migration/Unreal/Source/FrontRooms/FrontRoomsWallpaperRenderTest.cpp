#include "FrontRoomsPrintMaterialState.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsSurfaceReadbackTest.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2DArray.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "RenderingThread.h"
#include "TextureResource.h"

namespace
{
    constexpr int32 ViewSize = 256;
    constexpr int32 Columns = FFrontRoomsPrintMaterialState::Side;
    const FColor Frames[] = {
        FColor(0, 0, 0, 0),
        FColor(3, 3, 0, 4),
        FColor(3, 3, 0, 5),
        FColor(3, 3, 0, 6),
        FColor(0, 3, 128, 4),
        FColor(0, 0, 0, 0)
    };

    double Difference(const TArray<FLinearColor>& A, const TArray<FLinearColor>& B, bool bRight)
    {
        double Sum = 0.;
        int32 Count = 0;
        const int32 Start = bRight ? ViewSize / 2 + 8 : 20;
        const int32 Stop = bRight ? ViewSize - 20 : ViewSize / 2 - 8;
        for (int32 Y = 20; Y < ViewSize - 20; ++Y)
            for (int32 X = Start; X < Stop; ++X)
            {
                const int32 Index = Y * ViewSize + X;
                const auto Delta = A[Index] - B[Index];
                Sum += FMath::Abs(Delta.R) + FMath::Abs(Delta.G) + FMath::Abs(Delta.B);
                ++Count;
            }
        return Sum / Count;
    }

    bool PrepareWallpaper(FAutomationTestBase& Test, UMaterialInterface& Material)
    {
        if (!FrontRoomsSurfaceReadbackTest::Prepare(Test, Material)) return false;
        TArray<UTexture*> Textures;
        Material.GetUsedTextures(Textures, {}, GMaxRHIShaderPlatform);
        for (auto* Texture : Textures)
            if (auto* Array = Cast<UTexture2DArray>(Texture))
            {
                Array->BlockOnAnyAsyncBuild();
                Array->WaitForStreaming();
                if (!Test.TestFalse(*FString::Printf(TEXT("The authored frame array %s has a resolved resource"), *Array->GetName()),
                    Array->IsDefaultTexture())) return false;
            }
        FlushRenderingCommands();
        return true;
    }

    class FReadWallpaper final : public IAutomationLatentCommand
    {
    public:
        FReadWallpaper(FAutomationTestBase& Test, UWorld& World, USceneCaptureComponent2D& Capture,
            TSharedRef<FFrontRoomsPrintMaterialState> Materials)
            : Test(Test), World(World), Capture(Capture), Materials(MoveTemp(Materials)) {}

        ~FReadWallpaper() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (Settle == 0)
            {
                TArray<FColor> Table;
                Table.Init(FColor(0, 0, 0, 0), Columns * Columns);
                // The wall normal shifts each half into row zero. Its left half
                // lives in Unity column -1 and exercises the wrapped texel.
                Table[0] = Table[Columns - 1] = Frames[Phase];
                const FLinearColor Clock = Phase == 5 ? FLinearColor(3.f, 8.f, 0.f, 1.f) : FLinearColor::Transparent;
                Materials->Update(FVector::ZeroVector, Table, Clock);
                // Submit this phase's texture upload before the capture uses its MID.
                FlushRenderingCommands();
            }

            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();
            if (++Settle <= 3) return false;

            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            TArray<FLinearColor> Pixels;
            if (!Test.TestTrue(TEXT("Native printed wall has a readable Base Color buffer"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == ViewSize * ViewSize))
                return true;

            auto& Previous = PixelFrames[Phase];
            const double Drift = Previous.Num() == Pixels.Num()
                ? FMath::Max(Difference(Previous, Pixels, false), Difference(Previous, Pixels, true)) : 1.;
            Previous = MoveTemp(Pixels);
            if (Drift > .0001)
            {
                if (Settle < 12) return false;
                Test.AddError(FString::Printf(TEXT("Wallpaper Base Color did not settle during phase %d (RGB drift %.6f)."),
                    Phase, Drift));
                return true;
            }
            Settle = 0;
            if (++Phase < UE_ARRAY_COUNT(Frames)) return false;

            const double Left = Difference(PixelFrames[0], PixelFrames[1], false);
            const double Right = Difference(PixelFrames[0], PixelFrames[1], true);
            const double Across = FMath::Max(Difference(PixelFrames[0], PixelFrames[2], false),
                Difference(PixelFrames[0], PixelFrames[2], true));
            const double Reverse = Difference(PixelFrames[1], PixelFrames[3], true);
            const double Fading = Difference(PixelFrames[0], PixelFrames[4], true);
            const double Ambient = Difference(PixelFrames[0], PixelFrames[5], true);
            Test.AddInfo(FString::Printf(TEXT("Wallpaper working-space RGB differences: wrapped %.5f, direct %.5f, across %.5f, reverse %.5f, crossfade %.5f, ambient %.5f."),
                Left, Right, Across, Reverse, Fading, Ambient));
            Test.TestTrue(TEXT("The same texel state changes the original wall on both sides of cell zero"), Left > .003 && Right > .003);
            Test.TestTrue(TEXT("A direction across a wall retains its baseline pigment"), Across < .001);
            Test.TestTrue(TEXT("Reversing the route uses the opposite cue frames"), Reverse > .003);
            Test.TestTrue(TEXT("A half fade lies between the baseline and the turned frame"), Fading > .001 && Fading < Right);
            Test.TestTrue(TEXT("Ambient print reads its own authored frame when the cue is inactive"), Ambient > .001);
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        TSharedRef<FFrontRoomsPrintMaterialState> Materials;
        TArray<FLinearColor> PixelFrames[UE_ARRAY_COUNT(Frames)];
        int32 Phase = 0;
        int32 Settle = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWallpaperCuePixels, "FrontRooms.Wallpaper.CuePixels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWallpaperCuePixels::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* Surface = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_L0_Wallpaper.M_L0_Wallpaper"));
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("The authored campaign wallpaper is baked"), Surface) ||
        !TestNotNull(TEXT("The viewport test wall has geometry"), Cube)) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("The wallpaper render world exists"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Owner = World->SpawnActor<AActor>();
    auto Materials = MakeShared<FFrontRoomsPrintMaterialState>();
    auto* Material = Materials->ForSurface(Surface);
    if (!TestNotNull(TEXT("The original wallpaper receives a world-local cue binding"), Cast<UMaterialInstanceDynamic>(Material)) ||
        !PrepareWallpaper(*this, *Material))
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
        return false;
    }

    auto* Wall = NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Wall);
    Owner->AddInstanceComponent(Wall);
    Wall->SetStaticMesh(Cube);
    Wall->SetMaterial(0, Material);
    Wall->SetWorldLocation(FVector(150., 0., 150.));
    Wall->SetWorldScale3D(FVector(.10, 3., 3.));
    Wall->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Wall);
    Capture->SetWorldLocationAndRotation(FVector(-145., 0., 150.), FRotator::ZeroRotator);
    Capture->FOVAngle = 49.f;
    Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ViewSize, ViewSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadWallpaper>(*this, *World, *Capture, Materials));
    return true;
}

#endif
