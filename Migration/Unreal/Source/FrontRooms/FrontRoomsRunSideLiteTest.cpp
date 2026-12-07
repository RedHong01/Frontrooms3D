#include "FrontRoomsRunSideLite.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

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
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    using namespace FrontRoomsRunSideLite;
    constexpr int32 SideLiteReadSize = 128;
    constexpr int32 SideLiteReadRadius = 9;
    const EPlate Plates[] = {EPlate::Electrical,EPlate::Staff,EPlate::NotExit};
    enum class EView : uint8 { Straight, OffAxis, Darkened, BackingOnly };

    class FReadSideLite final : public IAutomationLatentCommand
    {
    public:
        FReadSideLite(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InLeaf, UStaticMeshComponent& InWall)
            : Test(InTest), World(InWorld), Capture(InCapture), Leaf(InLeaf), Wall(InWall) {}
        ~FReadSideLite() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            if (bNewView && !SetView()) return true;
            World.Tick(LEVELTICK_All,1.f/60.f);
            Capture.CaptureScene();
            auto* Resource = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("Native HDR target"),Resource)) return true;
            TArray<FColor> Fence;
            Resource->ReadPixels(Fence,FReadSurfaceDataFlags(),FIntRect(0,0,1,1));
            if (++Warmup < 6)
            {
                ReadyAt = GFrameCounter+1;
                return false;
            }
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read native SceneColor at the F5 aperture"),
                Resource->ReadLinearColorPixels(Pixels,Flags) && Pixels.Num() == SideLiteReadSize*SideLiteReadSize)) return true;

            auto& Sample = Captures[static_cast<uint8>(View)];
            Sample.Reset();
            for (int32 Y = SideLiteReadSize/2-SideLiteReadRadius; Y < SideLiteReadSize/2+SideLiteReadRadius; ++Y)
                for (int32 X = SideLiteReadSize/2-SideLiteReadRadius; X < SideLiteReadSize/2+SideLiteReadRadius; ++X)
                {
                    const FLinearColor Pixel = Pixels[Y*SideLiteReadSize+X];
                    Sample.Add(.2126f*Pixel.R+.7152f*Pixel.G+.0722f*Pixel.B);
                }

            bNewView = true;
            if (View != EView::BackingOnly)
            {
                View = static_cast<EView>(static_cast<uint8>(View)+1);
                return false;
            }

            const auto MeanDiff = [](const TArray<float>& Left,const TArray<float>& Right)
            {
                float Sum = 0.f;
                for (int32 I = 0; I < Left.Num(); ++I) Sum += FMath::Abs(Left[I]-Right[I]);
                return Sum/Left.Num();
            };
            const auto& Front = Captures[static_cast<uint8>(EView::Straight)];
            const auto& Oblique = Captures[static_cast<uint8>(EView::OffAxis)];
            const auto& Dark = Captures[static_cast<uint8>(EView::Darkened)];
            const auto& WallOnly = Captures[static_cast<uint8>(EView::BackingOnly)];
            const float Lit = MeanDiff(Front,WallOnly);
            const float Unlit = MeanDiff(Dark,WallOnly);
            const float Parallax = MeanDiff(Front,Oblique);
            Test.AddInfo(FString::Printf(TEXT("RN-K plate=%d native aperture light %.7f dark %.7f angular texture %.7f"),
                Plate,Lit,Unlit,Parallax));
            Test.TestTrue(TEXT("The authored room atlas is visible in front of the original solid wall"), Lit > .004f);
            Test.TestTrue(TEXT("A view change samples a visibly different part of the room through the same aperture"),
                Parallax > .0009f && Parallax > Lit*.055f);
            Test.TestTrue(TEXT("Removing direct and bounce light dims the room to its authored floor"),
                Unlit < .18f * Lit);

            View = EView::Straight;
            return ++Plate == UE_ARRAY_COUNT(Plates);
        }

    private:
        bool SetView()
        {
            Warmup = 0;
            bNewView = false;
            if (View == EView::Straight)
            {
                for (auto Part : PaneParts) if (Part.IsValid()) Part->DestroyComponent();
                PaneParts.Reset();
                Pane = Attach(*Leaf.GetOwner(),Leaf,Plates[Plate],PaneParts);
                if (!Test.TestTrue(TEXT("Attach the authored pane to the original locked leaf"),
                    Pane && Pane->GetAttachParent() == &Leaf && Pane->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
                    return false;
                const FVector A = Pane->GetComponentTransform().InverseTransformPosition(Pane->Bounds.Origin);
                Test.TestTrue(TEXT("The visible pane is 1.2 mm in front of the wall's face"),
                    FMath::IsNearlyEqual(A.Y,2.12,.001));
            }

            const FStripLight Direct{FVector(34.,152.,280.),FLinearColor(5.5f,5.5f,5.5f)};
            const FLinearColor Bounce(.25f,.25f,.25f);
            const bool bLit = View == EView::Straight || View == EView::OffAxis;
            Leaf.SetVisibility(View != EView::BackingOnly);
            Pane->SetVisibility(View != EView::BackingOnly);
            Wall.SetVisibility(true);
            if (bLit) UpdateCorridorLight(PaneParts,Bounce,MakeArrayView(&Direct,1));
            else UpdateCorridorLight(PaneParts,FLinearColor::Transparent,{});

            const FVector Aim = Pane->GetComponentTransform().TransformPosition(PaneCentre);
            const FVector Eye = Aim + (View == EView::OffAxis ? FVector(62.,120.,11.) : FVector(1.,120.,0.));
            Capture.SetWorldLocationAndRotation(Eye,(Aim-Eye).Rotation());
            return true;
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& Leaf;
        UStaticMeshComponent& Wall;
        UStaticMeshComponent* Pane = nullptr;
        TArray<TWeakObjectPtr<USceneComponent>> PaneParts;
        TArray<float> Captures[4];
        uint64 ReadyAt = 0;
        int32 Plate = 0;
        int32 Warmup = 0;
        EView View = EView::Straight;
        bool bNewView = true;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunSideLiteAttenuationTest,"FrontRooms.Run.SideLite.Attenuation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunSideLiteAttenuationTest::RunTest(const FString&)
{
    const FLinearColor Bounce(.25f,.25f,.25f);
    const FStripLight Beam{FVector(0.,100.,100.),FLinearColor(5.5f,5.5f,5.5f)};
    const float Lit = CorridorIrradiance(FVector::ZeroVector,FVector::RightVector,Bounce,MakeArrayView(&Beam,1));
    const float Expected = .25f + 5.5f * FMath::InvSqrt(2.f) * FMath::Square(1.f-FMath::Square(.02f)) / 2.f;
    TestTrue(TEXT("5.5 source units, range edge shaping, and projection onto the true pane normal"),
        FMath::IsNearlyEqual(Lit,Expected,.00002f));
    const float Opposite = CorridorIrradiance(FVector::ZeroVector,-FVector::RightVector,Bounce,MakeArrayView(&Beam,1));
    TestTrue(TEXT("The corridor strip contributes nothing behind the pane"),FMath::IsNearlyEqual(Opposite,.25f,.00002f));
    const FStripLight Far{FVector(0.,1000.,1000.),FLinearColor(5.5f,5.5f,5.5f)};
    const float Outside = CorridorIrradiance(FVector::ZeroVector,FVector::RightVector,Bounce,MakeArrayView(&Far,1));
    return TestTrue(TEXT("The source light does not illuminate beyond ten metres"),FMath::IsNearlyEqual(Outside,.25f,.00002f));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunSideLiteRenderTest,"FrontRooms.Run.SideLite.AtlasRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunSideLiteRenderTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The RN-K aperture test requires an active RHI."));
        return true;
    }
    auto* LeafMesh = LoadObject<UStaticMesh>(nullptr,TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeaf_SteelRun_DA/Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0.Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0"));
    auto* Cube = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestTrue(TEXT("Native F5 leaf, wall geometry and three authored room materials exist"),
        LeafMesh && Cube && Load(EPlate::Electrical) && Load(EPlate::Staff) && Load(EPlate::NotExit))) return false;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!World || !GEngine) return false;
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
    if (!Owner) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const auto Mesh = [&](UStaticMesh* Asset)
    {
        auto* Component = NewObject<UStaticMeshComponent>(Owner);
        Component->SetupAttachment(Root);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetStaticMesh(Asset);
        Component->SetCastShadow(false);
        Component->RegisterComponent();
        return Component;
    };
    auto* Leaf = Mesh(LeafMesh);
    auto* Wall = Mesh(Cube);
    Wall->SetRelativeLocation(FVector(50.,-6.,105.));
    Wall->SetRelativeScale3D(FVector(2.5,.16,3.));

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Root);
    Capture->FOVAngle = 30.f;
    Capture->CaptureSource = SCS_SceneColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(SideLiteReadSize,SideLiteReadSize,PF_FloatRGBA,true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadSideLite>(*this,*World,*Capture,*Leaf,*Wall));
    bHandedOff = true;
    return true;
}

#endif
