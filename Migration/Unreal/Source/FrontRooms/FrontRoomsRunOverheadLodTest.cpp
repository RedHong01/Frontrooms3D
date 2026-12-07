#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "FrontRoomsRunOverheadLod.h"
#include "FrontRoomsRunOverheadLodMaterial.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    using namespace FrontRoomsRunOverheadLod;
    constexpr TCHAR Sprinkle[] = TEXT("Kit_SprinklerMain_3m");

    USceneComponent* Setup(AActor& Owner)
    {
        auto* Root = NewObject<USceneComponent>(&Owner);
        Owner.SetRootComponent(Root);
        Root->RegisterComponent();
        return Root;
    }

    UInstancedStaticMeshComponent* Batch(AActor& Owner,USceneComponent& Root,UStaticMesh& Mesh,
        UMaterialInterface* Material = nullptr,int32 Extra = 0)
    {
        auto* Result = NewObject<UInstancedStaticMeshComponent>(&Owner);
        Owner.AddInstanceComponent(Result);
        Result->SetupAttachment(&Root);
        Result->SetMobility(EComponentMobility::Movable);
        Result->SetCastShadow(false);
        Result->SetStaticMesh(&Mesh);
        if (Material) Result->SetMaterial(0,Material);
        if (Extra) Result->SetNumCustomDataFloats(Extra);
        Result->RegisterComponent();
        return Result;
    }

    UInstancedStaticMeshComponent* Find(const TArray<TWeakObjectPtr<USceneComponent>>& Parts,const TCHAR* Tag)
    {
        for (const auto& Item : Parts)
            if (auto* Component = Cast<UInstancedStaticMeshComponent>(Item.Get()); Component && Component->ComponentHasTag(Tag))
                return Component;
        return nullptr;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunOverheadBatchedLod,"FrontRooms.Run.Overhead.BatchedLod",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunOverheadBatchedLod::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("An isolated native overhead fixture world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("A native overhead fixture owner"),Owner)) return false;
    auto* Root = Setup(*Owner);
    auto* Mesh = LoadTier(Sprinkle,0);
    if (!TestNotNull(TEXT("The original sprinkler main LOD0 package"),Mesh)) return false;
    auto* Near = Batch(*Owner,*Root,*Mesh);

    const FVector CloseLocation(0.,0.,0.);
    const FVector FarLocation(2575.,0.,0.);
    const FTransform Poses[]{FTransform(CloseLocation),FTransform(FarLocation)};
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    FState State;
    if (!TestTrue(TEXT("The three actual mesh tiers and masks mount in six stable batches"),
        State.Track(*Near,Sprinkle,PartKind::SprinklerMain,Poses,nullptr,Parts))) return false;
    auto* Far = Find(Parts,TEXT("Kit_SprinklerMain_3m.LOD2.Opaque"));
    auto* FadeClose = Find(Parts,TEXT("Kit_SprinklerMain_3m.LOD0.Fade"));
    auto* FadeMid = Find(Parts,TEXT("Kit_SprinklerMain_3m.LOD1.Fade"));
    if (!TestNotNull(TEXT("Far opaque native tier"),Far) || !TestNotNull(TEXT("Near fading native tier"),FadeClose) ||
        !TestNotNull(TEXT("Middle fading native tier"),FadeMid)) return false;

    const FVector Anchor(0.,-148.9,0.);
    constexpr float Tan = frontrooms::migration::office_lod::ReferenceTanHalfFov;
    const FVector CloseView = Anchor+FVector(0.,0.,140.);
    const FVector MiddleView = Anchor+FVector(0.,0.,410.);
    const auto TestFarInstance = [&]()
    {
        FTransform Transform = FTransform::Identity;
        const UStaticMesh* FarAsset = Far->GetStaticMesh();
        return FarAsset && FarAsset == LoadTier(Sprinkle,2) && Far->GetInstanceCount()==1 &&
            Far->GetInstanceTransform(0,Transform) && Transform.GetLocation().Equals(FarLocation,.0001);
    };
    State.UpdateForView(CloseView,Tan,1.f,0.f);
    TestTrue(TEXT("A near pipe and far pipe from the same kit retain different original meshes"),
        Near->GetInstanceCount()==1 && Near->GetStaticMesh()==Mesh && TestFarInstance());
    TestTrue(TEXT("Steady pipes use the original opaque material and no fade draws"),
        Near->GetMaterial(0) && Near->GetMaterial(0)->GetBlendMode()==BLEND_Opaque &&
        FadeClose->GetInstanceCount()==0 && FadeMid->GetInstanceCount()==0);

    State.UpdateForView(MiddleView,Tan,1.f,.125f);
    const auto ExpectedMask = [](const UInstancedStaticMeshComponent& Component,float Cut,float Side)
    {
        const auto& Data = Component.PerInstanceSMCustomData;
        return Component.GetInstanceCount()==1 && Data.Num()==2 && Data[0]==Cut && Data[1]==Side &&
            Component.GetMaterial(0) && Component.GetMaterial(0)->GetBlendMode()==BLEND_Masked;
    };
    TestTrue(TEXT("A quarter fade produces two complementary draws without moving the distant pipe"),
        Near->GetInstanceCount()==0 && ExpectedMask(*FadeClose,.25f,0.f) && ExpectedMask(*FadeMid,.25f,1.f) && TestFarInstance());
    State.UpdateForView(CloseView,Tan,1.f,0.f);
    TestTrue(TEXT("Reversing at the threshold keeps both registered masks and the same pixel coverage"),
        ExpectedMask(*FadeClose,.25f,0.f) && ExpectedMask(*FadeMid,.25f,1.f));

    State.UpdateForView(CloseView,Tan,1.f,.125f);
    TestTrue(TEXT("The reversal restores one opaque draw and removes both masked instances"),
        Near->GetInstanceCount()==1 && FadeClose->GetInstanceCount()==0 && FadeMid->GetInstanceCount()==0 && TestFarInstance());
    State.UpdateForView(MiddleView,Tan,1.f,.125f);
    State.Reset();
    TestTrue(TEXT("Cancelling a room removes both fade leases and all tracked steady instances"),
        Near->GetInstanceCount()==0 && Far->GetInstanceCount()==0 &&
        FadeClose->GetInstanceCount()==0 && FadeMid->GetInstanceCount()==0);
    return true;
}

namespace
{
    constexpr int32 ViewSize = 192;
    constexpr int32 WarmFrames = 5;

    class FOverlapCapture final : public IAutomationLatentCommand
    {
    public:
        FOverlapCapture(FAutomationTestBase& InTest,UWorld& InWorld,USceneCaptureComponent2D& InCamera)
            : Test(InTest), World(InWorld), Camera(InCamera) {}
        ~FOverlapCapture() override { World.DestroyWorld(false); GEngine->DestroyWorldContext(&World); }

        bool Update() override
        {
            World.Tick(LEVELTICK_All,1.f/60.f);
            Camera.CaptureScene();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            auto* Target = Camera.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Target || !Target->ReadLinearColorPixels(Pixels,Flags) || Pixels.Num()!=ViewSize*ViewSize)
            {
                Test.AddError(TEXT("Could not read native masked BaseColor pixels."));
                return true;
            }
            if (++Frames < WarmFrames) return false;
            const auto Samples = [&](int32 Centre)
            {
                int32 Lit = 0;
                float Total = 0.f;
                for (int32 Y=ViewSize/2-18; Y<ViewSize/2+18; ++Y)
                    for (int32 X=Centre-18; X<Centre+18; ++X)
                    {
                        const float Red = Pixels[Y*ViewSize+X].R;
                        Lit += Red>.15f;
                        Total += Red;
                    }
                return FVector2f(Lit/1296.f,Total/1296.f);
            };
            const auto Opaque = Samples(41), Single = Samples(96), Overlap = Samples(151);
            Test.AddInfo(FString::Printf(TEXT("Run overhead BaseColor covered fractions %.6f %.6f %.6f, red means %.6f %.6f %.6f"),
                Opaque.X,Single.X,Overlap.X,Opaque.Y,Single.Y,Overlap.Y));
            Test.TestTrue(TEXT("Both the original sprinkler-red material and its genuine partial mask draw"),
                Opaque.X>.999f && Opaque.Y>.18f && Single.X>.23f && Single.X<.47f);
            Test.TestTrue(TEXT("Complementary fades of two overlapping instances cover every opaque control pixel"),
                Overlap.X>.999f && FMath::Abs(Overlap.Y-Opaque.Y)<.002f);
            return true;
        }
    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Camera;
        int32 Frames = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunOverheadOverlapRender,"FrontRooms.Run.Overhead.FadeOverlapRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunOverheadOverlapRender::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The Run overhead signed fade readback requires an active graphics renderer."));
        return true;
    }
    auto* Pipe = LoadTier(Sprinkle,0);
    auto* Stock = Pipe ? Pipe->GetMaterial(0) : nullptr;
    auto* Fade = Stock ? LoadFade(*Stock) : nullptr;
    auto* Plane = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("Exact native sprinkler-red finish"),Stock) ||
        !TestNotNull(TEXT("Baked per-instance fade finish"),Fade) ||
        !TestNotNull(TEXT("RHI comparison panel mesh"),Plane)) return false;
    if (!FrontRoomsSurfaceReadbackTest::Prepare(*this,*Stock) || !FrontRoomsSurfaceReadbackTest::Prepare(*this,*Fade))
        return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("An isolated mask-render world"),World)) return false;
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
    if (!TestNotNull(TEXT("An isolated native panel owner"),Owner)) return false;
    auto* Root = Setup(*Owner);

    auto* Opaque = Batch(*Owner,*Root,*Plane,Stock);
    Opaque->AddInstance(FTransform(FVector(0.,-110.,0.)));
    auto* FadeBatch = Batch(*Owner,*Root,*Plane,Fade,2);
    const auto Place = [&](double Y,double Z,float Side)
    {
        const auto ID = FadeBatch->AddInstanceById(FTransform(FVector(0.,Y,Z)));
        const float Data[]{.35f,Side};
        FadeBatch->SetCustomDataById(ID,Data);
    };
    Place(0.,0.,1.f);
    Place(110.,0.,1.f);
    Place(110.,.04,0.f);

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Root);
    Capture->SetRelativeLocationAndRotation(FVector(0.,0.,200.),FRotator(-90.,0.,0.));
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 384.f;
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ViewSize,ViewSize,PF_FloatRGBA,true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FOverlapCapture>(*this,*World,*Capture));
    bHandedOff = true;
    return true;
}
#endif
