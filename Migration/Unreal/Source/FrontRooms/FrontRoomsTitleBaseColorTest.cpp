#include "FrontRoomsSurfaceBinding.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    constexpr int32 ViewSize = 128;
    struct FLayer
    {
        const TCHAR* Name;
        const TCHAR* Material;
        const TCHAR* Texture;
        float TileWidth;
    };
    constexpr FLayer Layers[] = {
        {TEXT("carpet"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_L0_Carpet.M_L0_Carpet"),
            TEXT("/Game/FrontRooms/UnityImported/Textures/Carpet_LoopPile_A.Carpet_LoopPile_A"), 100.f},
        {TEXT("ceiling"), TEXT("/Game/FrontRooms/UnityImported/Materials/M_L0_Ceiling.M_L0_Ceiling"),
            TEXT("/Game/FrontRooms/UnityImported/Textures/Ceiling_Fissured_A.Ceiling_Fissured_A"), 120.f}
    };

    struct FColorStats
    {
        FLinearColor Sum = FLinearColor::Transparent;
        double EvenGreen = 0.;
        double OddGreen = 0.;
        int32 SampleCount = 0;
        int32 EvenCount = 0;
        int32 OddCount = 0;

        void Add(FLinearColor Color, bool bEven)
        {
            Sum += Color;
            ++SampleCount;
            if (bEven) { EvenGreen += Color.G; ++EvenCount; }
            else { OddGreen += Color.G; ++OddCount; }
        }

        float Contrast() const
        {
            return static_cast<float>(FMath::Abs(EvenGreen / EvenCount - OddGreen / OddCount));
        }

        float Chroma() const
        {
            return (Sum.R - Sum.B) / FMath::Max(Sum.R + Sum.B, 1e-6f);
        }

        FLinearColor Mean() const
        {
            return Sum / static_cast<float>(SampleCount);
        }
    };

    bool ReadImportedAlbedo(UTexture2D& Texture, FColorStats& Stats)
    {
        TArray64<uint8> Bytes;
        if (!Texture.SRGB || Texture.Source.GetFormat() != TSF_BGRA8 || !Texture.Source.GetMipData(Bytes, 0))
            return false;
        const int64 Width = Texture.Source.GetSizeX(), Height = Texture.Source.GetSizeY();
        if (Width <= 0 || Height <= 0 || Bytes.Num() < Width * Height * int64(sizeof(FColor))) return false;
        const auto* Source = reinterpret_cast<const FColor*>(Bytes.GetData());
        for (int64 Y = 7; Y < Height; Y += 23)
        for (int64 X = 7; X < Width; X += 23)
            Stats.Add(FLinearColor(Source[Y * Width + X]), (Y < Height / 2) == (X < Width / 2));
        return Stats.EvenCount > 0 && Stats.OddCount > 0;
    }

    class FTitleBaseColorCapture final : public IAutomationLatentCommand
    {
    public:
        FTitleBaseColorCapture(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InReceiver)
            : Test(InTest), World(InWorld), Capture(InCapture), Receiver(InReceiver) {}

        ~FTitleBaseColorCapture() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (!bStarted && !Prepare()) return true;
            if (GFrameCounter < ReadyAt) return false;
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (Warmup < 5)
            {
                World.Tick(LEVELTICK_All, 1.f / 60.f);
                Capture.CaptureScene();
                if (Target)
                {
                    TArray<FColor> Sync;
                    Target->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                }
                ++Warmup;
                ReadyAt = GFrameCounter + 1;
                return false;
            }

            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read raw GBuffer BaseColor"), Target && Target->ReadLinearColorPixels(Pixels, Flags)
                && Pixels.Num() == ViewSize * ViewSize)) return true;

            FColorStats Native;
            constexpr int32 Half = ViewSize / 4;
            for (int32 Y = 0; Y < ViewSize; ++Y)
            for (int32 X = 0; X < ViewSize; ++X)
            {
                // Ignore a small band around proxy checker edges and compare the interior of each half-tile.
                if (X % Half < 6 || X % Half >= Half - 6 || Y % Half < 6 || Y % Half >= Half - 6) continue;
                Native.Add(Pixels[Y * ViewSize + X], ((X / Half + Y / Half) & 1) == 0);
            }
            const auto& Layer = Layers[Index];
            Test.AddInfo(FString::Printf(TEXT("L0 %s source mean %s and visible BaseColor %s, source/native chroma %.4f/%.4f, checker contrast %.4f/%.4f."),
                Layer.Name, *Source.Mean().ToString(), *Native.Mean().ToString(), Source.Chroma(), Native.Chroma(),
                Source.Contrast(), Native.Contrast()));
            Test.TestTrue(*FString::Printf(TEXT("%s visible color retains the original linear albedo's chroma"), Layer.Name),
                Native.Mean().G > .035f && FMath::Abs(Native.Chroma() - Source.Chroma()) < .075f);
            Test.TestTrue(*FString::Printf(TEXT("%s visible base color has no strong proxy checker"), Layer.Name),
                Native.Contrast() < FMath::Max(.075f, Source.Contrast() + .035f));
            if (++Index == UE_ARRAY_COUNT(Layers)) return true;
            return !Prepare();
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& Receiver;
        FColorStats Source;
        uint64 ReadyAt = 0;
        int32 Warmup = 0;
        int32 Index = 0;
        bool bStarted = false;

        bool Prepare()
        {
            const auto& Layer = Layers[Index];
            auto* Texture = LoadObject<UTexture2D>(nullptr, Layer.Texture);
            auto* Material = LoadObject<UMaterialInterface>(nullptr, Layer.Material);
            Source = {};
            if (!Test.TestTrue(*FString::Printf(TEXT("Load the baked %s material and its original encoded albedo"), Layer.Name),
                Texture && Material && ReadImportedAlbedo(*Texture, Source))) return false;
            const bool bInitiallyPending = Texture->IsDefaultTexture();
            Receiver.SetMaterial(0, FrontRoomsSurfaceBinding::PrepareForDraw(Material));
            Test.AddInfo(FString::Printf(TEXT("L0 %s native texture %d x %d, proxy before/after PrepareForDraw: %d/%d."),
                Layer.Name, Texture->GetSizeX(), Texture->GetSizeY(), bInitiallyPending, Texture->IsDefaultTexture()));
            Test.TestFalse(*FString::Printf(TEXT("%s albedo has its authored resource at first draw"), Layer.Name),
                Texture->IsDefaultTexture());

            // Both receiver and its 2×2-tile viewport use whole physical periods, centered on the origin.
            Receiver.SetWorldScale3D(FVector(2.5f * Layer.TileWidth / 100.f, 2.5f * Layer.TileWidth / 100.f, .24f));
            Capture.OrthoWidth = 2.f * Layer.TileWidth;
            Warmup = 0;
            ReadyAt = GFrameCounter + 2;
            bStarted = true;
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleBaseColorTest, "FrontRooms.Title.Level0BaseColor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleBaseColorTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The title texture comparison requires a graphics RHI."));
        return true;
    }
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestNotNull(TEXT("Title shell primitive"), Cube)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Title base color test world"), World)) return false;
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

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Title shell actor"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    auto* Receiver = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Receiver);
    Receiver->SetupAttachment(Root);
    Receiver->SetStaticMesh(Cube);
    Receiver->SetRelativeLocation(FVector(0., 0., -12.));
    Receiver->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Root);
    Capture->SetWorldLocationAndRotation(FVector(0., 0., 325.), FRotator(-90., 0., 0.));
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ViewSize, ViewSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FTitleBaseColorCapture>(*this, *World, *Capture, *Receiver));
    bHandedOff = true;
    return true;
}

#endif
