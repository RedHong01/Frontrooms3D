#include "FrontRoomsRunD9.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Components/DirectionalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "FrontRoomsAmbientToneMaterial.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/Float16Color.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

namespace
{
    namespace D9 = frontrooms::migration::run_d9;
    constexpr int32 ImageSize = 160;
    constexpr double Width = 900.;
    const FVector Positions[] = {
        {0.,-300.,0.}, {0.,-150.,0.}, {0.,0.,0.}, {0.,150.,0.}, {0.,300.,0.}
    };
    constexpr int32 SamplesPerPass = UE_ARRAY_COUNT(Positions);
    enum EPass : uint8 { Inspection, DirectOnly, Stock, D9NoIrradiance, D9Tripped, D9Armed, SourceTripped, SourceArmed, Count };
    const TCHAR* PassNames[] = {
        TEXT("stencil/depth probe"),TEXT("direct light only"),TEXT("stock map tone"),TEXT("D9 zero"),TEXT("D9 tripped"),
        TEXT("D9 armed"),TEXT("same-pixel Unity tripped irradiance"),TEXT("same-pixel Unity armed irradiance")
    };

    template <class T>
    T* Expression(UMaterial& Material)
    {
        auto* Node = NewObject<T>(&Material);
        Node->Material = &Material;
        Material.GetExpressionCollection().AddExpression(Node);
        return Node;
    }

    UMaterial* FixtureMaterial(UObject& Outer)
    {
        auto* Material = NewObject<UMaterial>(&Outer);
        Material->SetShadingModel(MSM_DefaultLit);
        auto* Gray = Expression<UMaterialExpressionConstant3Vector>(*Material);
        Gray->Constant = FLinearColor(.5f,.5f,.5f);
        auto* Zero = Expression<UMaterialExpressionConstant>(*Material);
        Zero->R = 0.f;
        auto& Inputs = *Material->GetEditorOnlyData();
        Inputs.BaseColor.Connect(0,Gray);
        Inputs.Specular.Connect(0,Zero);
        Material->PostEditChange();
        return Material;
    }

    UMaterial* MaskInspectionMaterial(UObject& Outer)
    {
        auto* Material = NewObject<UMaterial>(&Outer);
        Material->MaterialDomain = MD_PostProcess;
        Material->BlendableLocation = BL_SceneColorBeforeDOF;
        Material->SetShadingModel(MSM_Unlit);
        auto* Node = Expression<UMaterialExpressionCustom>(*Material);
        Node->OutputType = CMOT_Float3;
        Node->Code = TEXT("return float3(Stencil.r / 255.0, saturate(abs(Custom.r - Depth.r) / 24.0), Diffuse.r);");
        const auto Bind = [&](FName Name, ESceneTextureId Id)
        {
            auto* Scene = Expression<UMaterialExpressionSceneTexture>(*Material);
            Scene->SceneTextureId = Id;
            auto& Input = Node->Inputs.AddDefaulted_GetRef();
            Input.InputName = Name;
            Input.Input.Connect(0,Scene);
        };
        Bind(TEXT("Stencil"),PPI_CustomStencil);
        Bind(TEXT("Custom"),PPI_CustomDepth);
        Bind(TEXT("Depth"),PPI_SceneDepth);
        Bind(TEXT("Diffuse"),PPI_DiffuseColor);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0,Node);
        Material->PostEditChange();
        return Material;
    }

    UMaterial* SourceControlMaterial(UObject& Outer, bool bArmed)
    {
        auto* Material = NewObject<UMaterial>(&Outer);
        Material->MaterialDomain = MD_PostProcess;
        Material->BlendableLocation = BL_SceneColorBeforeDOF;
        Material->SetShadingModel(MSM_Unlit);
        auto* Node = Expression<UMaterialExpressionCustom>(*Material);
        Node->OutputType = CMOT_Float3;
        Node->Code = TEXT(R"FR(
float y = LWCToFloat(WorldCm).y;
int fixture = (int)floor((y + 375.0) / 150.0);
if (fixture < 0 || fixture > 2) return Scene.rgb;
float3 Irradiances[3] = {SourceLow,SourceHigh,SourceUnit};
return Scene.rgb + Diffuse.rgb * saturate(Occlusion.r) * Irradiances[fixture];
)FR");
        const auto Connect = [&](FName Name, UMaterialExpression& Source)
        {
            auto& Input = Node->Inputs.AddDefaulted_GetRef();
            Input.InputName = Name;
            Input.Input.Connect(0,&Source);
        };
        const auto Sample = [&](FName Name, ESceneTextureId Id)
        {
            auto* Scene = Expression<UMaterialExpressionSceneTexture>(*Material);
            Scene->SceneTextureId = Id;
            Connect(Name,*Scene);
        };
        Sample(TEXT("Scene"),PPI_PostProcessInput0);
        Sample(TEXT("Diffuse"),PPI_DiffuseColor);
        Sample(TEXT("Occlusion"),PPI_MaterialAO);
        Connect(TEXT("WorldCm"),*Expression<UMaterialExpressionWorldPosition>(*Material));
        // Independent up-facing samples measured from the original Unity SphericalHarmonicsL2.
        const FLinearColor Armed(.0558f,.0582f,.060f);
        const FLinearColor Tripped[] = {
            {.050f,.015f,.012f}, {.025f,.0075f,.006f}, {.070f,.063f,.0546f}
        };
        const FName Bands[] = {TEXT("SourceLow"),TEXT("SourceHigh"),TEXT("SourceUnit")};
        for (int32 I = 0; I < UE_ARRAY_COUNT(Bands); ++I)
        {
            auto* Color = Expression<UMaterialExpressionConstant3Vector>(*Material);
            Color->Constant = bArmed ? Armed : Tripped[I];
            Connect(Bands[I],*Color);
        }
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0,Node);
        Material->PostEditChange();
        return Material;
    }

    float Magnitude(FLinearColor Color)
    {
        return FMath::Max3(FMath::Abs(Color.R),FMath::Abs(Color.G),FMath::Abs(Color.B));
    }

    class FReadD9 final : public IAutomationLatentCommand
    {
    public:
        FReadD9(FAutomationTestBase& InTest,UWorld& InWorld,USceneCaptureComponent2D& InCapture,
            UTexture2D& InGrid,UPostProcessComponent* const (&InVolumes)[Count])
            : Test(InTest),World(InWorld),Capture(InCapture),Grid(&InGrid)
        {
            for (int32 I = 0; I < Count; ++I)
            {
                Volumes[I] = InVolumes[I];
                auto* Output = NewObject<UTextureRenderTarget2D>(&Capture);
                Output->InitCustomFormat(ImageSize,ImageSize,PF_FloatRGBA,true);
                Output->UpdateResourceImmediate(true);
                Outputs[I].Reset(Output);
            }
            Capture.TextureTarget = Outputs[Inspection].Get();
        }

        ~FReadD9() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Target)
            {
                Test.AddError(TEXT("Missing Run D9 render target."));
                return true;
            }
            if (Frame < 8)
            {
                World.Tick(LEVELTICK_All,1.f/60.f);
                Capture.CaptureScene();
                TArray<FColor> Fence;
                Target->ReadPixels(Fence,FReadSurfaceDataFlags(),FIntRect(0,0,1,1));
                NextFrame = GFrameCounter + 1;
                ++Frame;
                return false;
            }

            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Target->ReadLinearColorPixels(Pixels,Flags) || Pixels.Num() != ImageSize*ImageSize)
            {
                Test.AddError(TEXT("Could not read the actual D9 ambient pixels."));
                return true;
            }
            for (int32 I = 0; I < SamplesPerPass; ++I)
            {
                const auto Point = Positions[I] - Capture.GetComponentLocation();
                const int32 X = FMath::FloorToInt32((.5 + FVector::DotProduct(Point,Capture.GetRightVector())/Width)*ImageSize);
                const int32 Y = FMath::FloorToInt32((.5 - FVector::DotProduct(Point,Capture.GetUpVector())/Width)*ImageSize);
                for (int32 K = -1; K <= 1; ++K)
                    for (int32 J = -1; J <= 1; ++J)
                        Read[Pass][I] += Pixels[(Y+K)*ImageSize+(X+J)]*(1.f/9.f);
                Test.AddInfo(FString::Printf(TEXT("Run D9 %s receiver %d at (%d,%d) linear RGB (%.7f,%.7f,%.7f)"),
                    PassNames[Pass],I,X,Y,Read[Pass][I].R,Read[Pass][I].G,Read[Pass][I].B));
            }

            if (Volumes[Pass]) Volumes[Pass]->bEnabled = false;
            if (++Pass == Count)
            {
                Verify();
                return true;
            }
            if (Volumes[Pass]) Volumes[Pass]->bEnabled = true;
            Capture.TextureTarget = Outputs[Pass].Get();
            Frame = 0;
            NextFrame = GFrameCounter + 2;
            return false;
        }

    private:
        void Verify()
        {
            constexpr float Noise = .0008f;
            const TCHAR* Names[] = {TEXT("low wall and floor"),TEXT("high services"),TEXT("emergency kit")};
            for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
            {
                const FLinearColor Standard = Read[Stock][I]-Read[D9NoIrradiance][I];
                Test.TestTrue(TEXT("The selected pass removes the existing map ambient at this receiver"),Standard.R > .003f);
                Test.TestTrue(TEXT("Zero D9 preserves the same underlying direct light"),
                    Magnitude(Read[D9NoIrradiance][I]-Read[DirectOnly][I]) <= Noise);
                const auto Evaluate = [&](EPass ActualPass, EPass ReferencePass)
                {
                    const auto Actual = Read[ActualPass][I]-Read[D9NoIrradiance][I];
                    const auto Reference = Read[ReferencePass][I]-Read[DirectOnly][I];
                    const float Error = Magnitude(Actual-Reference);
                    Test.AddInfo(FString::Printf(TEXT("%s %s same-pixel max irradiance error %.7f"),
                        Names[I],PassNames[ActualPass],Error));
                    Test.TestTrue(FString::Printf(TEXT("%s %s follows the source linear irradiance and tint"),
                        Names[I],PassNames[ActualPass]),Actual.R > .004f && Reference.R > .004f && Error <= Noise);
                };
                Evaluate(D9Tripped,SourceTripped);
                Evaluate(D9Armed,SourceArmed);
            }
            for (int32 P = D9NoIrradiance; P <= D9Armed; ++P)
            {
                Test.TestTrue(TEXT("An unmarked pixel keeps its actual stock contribution"),
                    Magnitude(Read[P][3]-Read[Stock][3]) <= Noise);
                Test.TestTrue(TEXT("An unmarked nearer floor hides the marked receiver behind it"),
                    Magnitude(Read[P][4]-Read[Stock][4]) <= Noise);
            }
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        TStrongObjectPtr<UTexture2D> Grid;
        UPostProcessComponent* Volumes[Count]{};
        TStrongObjectPtr<UTextureRenderTarget2D> Outputs[Count];
        FLinearColor Read[Count][SamplesPerPass]{};
        uint64 NextFrame = GFrameCounter + 2;
        int32 Pass = Inspection;
        int32 Frame = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunD9SourceTone, "FrontRooms.Run.D9.SourceTone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunD9SourceTone::RunTest(const FString&)
{
    using namespace D9;
    const PlainAlarmLayout Layout{9};
    const auto At = Levels(Layout,AlarmRigState::Tripping,.70f,false,Look::Pulse);
    TestTrue(TEXT("Unity at t=.70 has white 14/32 and emergency 12/32 independent of the strip's pulse"),
        At.red && At.white == .4375f && At.heads == .375f);
    TestTrue(TEXT("The authored 2.4m receiver boundary is strict"),
        Classify(2.4f) == Receiver::Low && Classify(2.401f) == Receiver::High);
    const auto Full = Levels(Layout,AlarmRigState::Tripping,2.5f,false,Look::Pulse);
    const auto Low = Irradiance(Receiver::Low,Full,1.f);
    const auto High = Irradiance(Receiver::High,Full,1.f);
    const auto Unit = Irradiance(Receiver::Unit,Full,1.f);
    return TestTrue(TEXT("Unity's sampled floor-normal radiance is red .05 low, .025 high and warm .07 beneath a unit"),
        FMath::IsNearlyEqual(Low[0],.05f,1e-6f) && FMath::IsNearlyEqual(Low[1],.015f,1e-6f) &&
        FMath::IsNearlyEqual(High[0],.025f,1e-6f) && FMath::IsNearlyEqual(Unit[1],.063f,1e-6f));
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunD9MaskRender, "FrontRooms.Run.D9.MaskRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunD9MaskRender::RunTest(const FString&)
{
    if (!FApp::CanEverRender() || !FParse::Param(FCommandLine::Get(),TEXT("FrontRoomsRunD9")))
    {
        AddInfo(TEXT("Run D9 masked render requires the explicit prototype launch and custom depth stencil."));
        return true;
    }
    if (!TestTrue(TEXT("The opt-in render test enabled depth stencil support with r.CustomDepth=3"),
        FrontRoomsRunD9::PrototypeEnabled())) return false;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("D9 real test world"),World)) return false;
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
    auto* Plane = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("D9 test actor"),Actor) || !TestNotNull(TEXT("D9 comparison plane"),Plane)) return false;
    auto* Root = NewObject<USceneComponent>(Actor);
    Actor->SetRootComponent(Root);
    Root->RegisterComponent();
    auto* Neutral = FixtureMaterial(*Actor);
    if (!FrontRoomsSurfaceReadbackTest::Prepare(*this,*Neutral)) return false;
    const auto Mount = [&](FVector Position,D9::Receiver Receiver)
    {
        auto* Surface = NewObject<UStaticMeshComponent>(Actor);
        Surface->SetupAttachment(Root);
        Surface->SetStaticMesh(Plane);
        Surface->SetMaterial(0,Neutral);
        Surface->SetRelativeLocation(Position);
        FrontRoomsRunD9::Mark(*Surface,Receiver);
        Surface->RegisterComponent();
    };
    const D9::Receiver Groups[] = {D9::Receiver::Low,D9::Receiver::High,D9::Receiver::Unit,D9::Receiver::None,D9::Receiver::Low};
    for (int32 I = 0; I < SamplesPerPass; ++I) Mount(Positions[I],Groups[I]);
    Mount(Positions[4]+FVector(0.,0.,15.),D9::Receiver::None);

    auto* Light = NewObject<UDirectionalLightComponent>(Actor);
    Light->SetWorldRotation(FRotator(-90.,0.,0.));
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetIntensity(3.f);
    Light->SetCastShadows(false);
    Light->SetIndirectLightingIntensity(0.f);
    Light->RegisterComponent();

    UPostProcessComponent* Volumes[Count]{};
    const auto MakeVolume = [&](bool bEnabled)
    {
        auto* Volume = NewObject<UPostProcessComponent>(Actor);
        Volume->SetupAttachment(Root);
        Volume->bUnbound = true;
        Volume->bEnabled = bEnabled;
        Volume->RegisterComponent();
        return Volume;
    };
    const auto BindControl = [&](EPass Pass, UMaterial& Control)
    {
        if (!FrontRoomsSurfaceReadbackTest::Prepare(*this,Control)) return false;
        auto* Volume = MakeVolume(Pass == Inspection);
        Volumes[Pass] = Volume;
        auto* Material = UMaterialInstanceDynamic::Create(&Control,Volume);
        auto* Blendable = NewObject<UFrontRoomsAmbientToneBlendable>(Volume);
        Blendable->Bind(*Material);
        Volume->Settings.AddBlendable(Blendable,1.f);
        return true;
    };
    if (!BindControl(Inspection,*MaskInspectionMaterial(*Actor)) ||
        !BindControl(SourceTripped,*SourceControlMaterial(*Actor,false)) ||
        !BindControl(SourceArmed,*SourceControlMaterial(*Actor,true))) return false;

    TArray<FFloat16Color> Texels;
    Texels.Init(FFloat16Color(FLinearColor::White),16);
    const TConstArrayView<uint8> Bytes(reinterpret_cast<const uint8*>(Texels.GetData()),Texels.Num()*sizeof(FFloat16Color));
    auto* Grid = UTexture2D::CreateTransient(4,4,PF_FloatRGBA,NAME_None,Bytes);
    if (!TestNotNull(TEXT("Built map room tone control"),Grid)) return false;
    Grid->SRGB = false;
    Grid->NeverStream = true;
    Grid->UpdateResource();
    const FLinearColor Weights[] = {FLinearColor::Transparent,FLinearColor(0.f,0.f,0.f,1.f),
        FLinearColor(0.f,1.f,1.f,1.f),FLinearColor(1.f,0.f,0.f,1.f)};
    for (int32 P = Stock; P <= D9Armed; ++P)
    {
        auto* Volume = MakeVolume(false);
        Volumes[P] = Volume;
        auto* Tone = FrontRoomsAmbientToneMaterial::Bind(*Volume,FrontRoomsAmbientToneMaterial::ERegion::MapRun);
        if (!TestNotNull(TEXT("Generated opt-in Run D9 material"),Tone)) return false;
        if (!FrontRoomsSurfaceReadbackTest::Prepare(*this,*Tone)) return false;
        FrontRoomsAmbientToneMaterial::UpdateRun(*Tone,Weights[P-Stock]);
        FrontRoomsAmbientToneMaterial::UpdateMap(*Tone,Grid,FVector2D(-500.,-500.),FVector2D(1./300.,0.),FVector2D(0.,1./300.));
    }

    auto* Capture = NewObject<USceneCaptureComponent2D>(Actor);
    Capture->SetupAttachment(Root);
    Capture->SetWorldLocationAndRotation(FVector(0.,0.,1600.),FRotator(-90.,0.,0.));
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = Width;
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadD9>(*this,*World,*Capture,*Grid,Volumes));
    bHandedOff = true;
    return true;
}
#endif
