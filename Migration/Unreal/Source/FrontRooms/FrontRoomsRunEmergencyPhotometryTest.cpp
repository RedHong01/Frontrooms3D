#include "FrontRoomsRunEmergency.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Math/RotationMatrix.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    namespace Source = frontrooms::migration::run_rooms;

    constexpr int32 ReceiverResolution = 128;
    constexpr int32 ReceiverAperture = 24; // 24 pixels of 75 cm = 14.0625 cm, matching original.
    const FLinearColor ReferenceRamp(.25f,.50f,1.f);
    enum class EHeadStage : uint8 { Ramp, Before, Cookie, Unmasked, After };

    struct FHeadReference
    {
        const TCHAR* Name;
        float AngleDegrees;
        bool bGoal;
        FLinearColor Raw;
        float CookieShare;
    };

    // Actual URP Forward+ readback from the source 58356626 ordinary Corridor1x9 TripImmediate,
    // without the cookie and with each original source cookie. This is the same neutral renderer
    // relationship used by the WallBox candela calibration, independent of the game view's grade.
    const FHeadReference ReferenceHeads[] = {
        {TEXT("flood axis"),0.f,false,{.40579394f,.27339172f,.14900462f},.96966958f},
        {TEXT("flood wing"),35.f,false,{.40579394f,.27339172f,.14900462f},.08627164f},
        {TEXT("goal axis"),0.f,true,{2.64919710f,1.78534615f,.97299534f},.97039348f},
        {TEXT("goal wing"),18.f,true,{.51756859f,.34876621f,.19007142f},.59204388f}
    };

    UMaterial* MakeNeutralReceiver(bool bRamp)
    {
        auto* Material = NewObject<UMaterial>(GetTransientPackage());
        Material->SetShadingModel(bRamp ? MSM_Unlit : MSM_DefaultLit);
        auto& Surface = *Material->GetEditorOnlyData();
        if (bRamp)
        {
            auto* Ramp = NewObject<UMaterialExpressionConstant3Vector>(Material);
            Ramp->Constant = ReferenceRamp;
            Material->GetExpressionCollection().AddExpression(Ramp);
            Surface.EmissiveColor.Connect(0,Ramp);
        }
        else
        {
            const auto Scalar = [Material](float Value)
            {
                auto* Input = NewObject<UMaterialExpressionConstant>(Material);
                Input->R = Value;
                Material->GetExpressionCollection().AddExpression(Input);
                return Input;
            };
            Surface.BaseColor.Connect(0,Scalar(.50f));
            Surface.Specular.Connect(0,Scalar(0.f));
            Surface.Metallic.Connect(0,Scalar(0.f));
            Surface.Roughness.Connect(0,Scalar(1.f));
        }
        Material->PostEditChange();
        FrontRoomsSurfaceBinding::PrepareForDraw(Material);
        return Material;
    }

    float Peak(FLinearColor Color)
    {
        return FMath::Max3(FMath::Abs(Color.R),FMath::Abs(Color.G),FMath::Abs(Color.B));
    }

    class FHeadReadback final : public IAutomationLatentCommand
    {
    public:
        FHeadReadback(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InReceiver, UMaterial& InNeutral, UMaterial& InRamp,
            USpotLightComponent& InFlood, USpotLightComponent& InGoal)
            : Test(InTest), World(InWorld), Capture(InCapture), Receiver(InReceiver), Neutral(&InNeutral), Ramp(&InRamp),
              Flood(InFlood), Goal(InGoal), FloodCookie(InFlood.LightFunctionMaterial), GoalCookie(InGoal.LightFunctionMaterial) {}

        ~FHeadReadback() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            if (Warmup == 0) SetView();
            World.Tick(LEVELTICK_All,1.f/60.f);
            Capture.CaptureScene();
            auto* Output = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Frame;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read raw linear DX12 pixels from the neutral Run receiver"),
                Output && Output->ReadLinearColorPixels(Frame,Flags) && Frame.Num() == ReceiverResolution*ReceiverResolution))
                return true;
            ReadyAt = GFrameCounter + 1;
            if (++Warmup <= 5) return false;
            Warmup = 0;

            FLinearColor Average = FLinearColor::Transparent;
            constexpr int32 MinIndex = (ReceiverResolution-ReceiverAperture)/2;
            for (int32 Y = MinIndex; Y < MinIndex+ReceiverAperture; ++Y)
                for (int32 X = MinIndex; X < MinIndex+ReceiverAperture; ++X)
                    Average += Frame[Y*ReceiverResolution+X];
            Average /= float(ReceiverAperture*ReceiverAperture);
            if (Stage == EHeadStage::Ramp)
            {
                Test.AddInfo(FString::Printf(TEXT("Ordinary Run neutral HDR ramp %.7f %.7f %.7f"),Average.R,Average.G,Average.B));
                if (!Test.TestTrue(TEXT("Read raw linear .25, .50, 1.0 reference before direct lighting"),
                    Peak(Average-ReferenceRamp) < .002f)) return true;
                Stage = EHeadStage::Before;
                return false;
            }
            Signals[static_cast<uint8>(Stage)-1] = Average;
            if (Stage != EHeadStage::After)
            {
                Stage = static_cast<EHeadStage>(static_cast<uint8>(Stage)+1);
                return false;
            }
            Verify();
            Stage = EHeadStage::Before;
            return ++Index == UE_ARRAY_COUNT(ReferenceHeads);
        }

    private:
        void SetView()
        {
            Flood.SetVisibility(false);
            Goal.SetVisibility(false);
            const auto& Ref = ReferenceHeads[Index];
            USpotLightComponent& Light = Ref.bGoal ? Goal : Flood;
            const FVector Ray = FQuat(Light.GetUpVector(),FMath::DegreesToRadians(double(Ref.AngleDegrees)))
                .RotateVector(Light.GetForwardVector());
            const FVector Center = Light.GetComponentLocation()+Ray*300.;
            Receiver.SetWorldLocationAndRotation(Center,FRotationMatrix::MakeFromZ(-Ray).ToQuat());
            Capture.SetWorldLocationAndRotation(Center-Ray*110.,FRotationMatrix::MakeFromXZ(Ray,FVector::ForwardVector).ToQuat());
            Receiver.SetMaterial(0,Stage == EHeadStage::Ramp ? Ramp.Get() : Neutral.Get());
            if (Stage == EHeadStage::Cookie || Stage == EHeadStage::Unmasked)
            {
                Light.SetLightFunctionMaterial(Stage == EHeadStage::Cookie ?
                    (Ref.bGoal ? GoalCookie.Get() : FloodCookie.Get()) : nullptr);
                Light.SetVisibility(true);
            }
        }

        void Verify()
        {
            const FLinearColor Before = Signals[0], After = Signals[3];
            const FLinearColor Baseline = (Before+After)*.5f;
            const FLinearColor Masked = Signals[1]-Baseline;
            const FLinearColor Raw = Signals[2]-Baseline;
            const auto& SourceProbe = ReferenceHeads[Index];
            const float Share = Raw.R > .001f ? Masked.R/Raw.R : 0.f;
            Test.AddInfo(FString::Printf(TEXT("Ordinary Run %s: local emitter raw (%.7f, %.7f, %.7f); cookie (%.7f, %.7f, %.7f); share %.7f (Unity %.7f); off residual %.7f"),
                SourceProbe.Name,Raw.R,Raw.G,Raw.B,Masked.R,Masked.G,Masked.B,Share,SourceProbe.CookieShare,Peak(Baseline)));
            Test.TestTrue(TEXT("Before/after neutral controls are both zero and agree"),Peak(Before) < .001f && Peak(After) < .001f);
            Test.TestTrue(FString::Printf(TEXT("%s: raw original candela/attenuation fit"),SourceProbe.Name),
                Peak(Raw-SourceProbe.Raw) < FMath::Max(.002f,.035f*Peak(SourceProbe.Raw)));
            Test.TestTrue(FString::Printf(TEXT("%s: authored cookie projects over the actual cone"),SourceProbe.Name),
                FMath::Abs(Share-SourceProbe.CookieShare) < .015f &&
                Peak(Masked-Raw*Share) < FMath::Max(.002f,.02f * Peak(Masked)));
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& Receiver;
        TStrongObjectPtr<UMaterial> Neutral, Ramp;
        USpotLightComponent& Flood;
        USpotLightComponent& Goal;
        TStrongObjectPtr<UMaterialInterface> FloodCookie, GoalCookie;
        uint64 ReadyAt = 0;
        int32 Warmup = 0;
        int32 Index = 0;
        EHeadStage Stage = EHeadStage::Ramp;
        FLinearColor Signals[4];
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunEmergencyPhotometryTest,"FrontRooms.Run.Emergency.NeutralPhotometry",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)
bool FFrontRoomsRunEmergencyPhotometryTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The paired linear head photometry gate requires DX12 graphics."));
        return true;
    }
    auto* Plane = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("Physically planar neutral receiver"),Plane)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game,false);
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

    Source::PlainCorridor Corridor;
    Corridor.axis = {0,1};
    for (int32 I = 0; I < 9; ++I) Corridor.cells.push_back({0,I});
    const Source::PlainRoomFrame MapRoom(Corridor);
    const Source::PlainAlarmLayout Layout{MapRoom.cells};
    TArray<TWeakObjectPtr<USceneComponent>> Parts;
    FrontRoomsRunEmergency::FState Emergency;
    if (!TestTrue(TEXT("Real ordinary emergency lamps, lenses and projected cookie assets are built"),
        Emergency.Build(*Owner,*Root,MapRoom,Parts))) return false;

    Source::PlainAlarmRig Alarm;
    Alarm.SetBuilt(true,true);
    Emergency.Update(Layout,Alarm,std::nullopt);
    USpotLightComponent* Flood = nullptr;
    USpotLightComponent* Goal = nullptr;
    for (const auto& Unit : Emergency.GetUnits())
        for (const auto& Head : Unit.Heads)
        {
            auto* Light = Head.Light.Get();
            if (!Light) return false;
            if (!Flood && Head.Source.sourceIntensity == 7.7f) Flood = Light;
            if (Head.Source.goal) Goal = Light;
            Light->SetVisibility(false);
            Light->SetCastShadows(false);
        }
    if (!TestTrue(TEXT("Select the actual 7.7 and 50 source-unit heads with their live distinct cookies"),
        Flood && Goal && Flood->LightFunctionMaterial && Goal->LightFunctionMaterial &&
        Flood->LightFunctionMaterial != Goal->LightFunctionMaterial)) return false;
    for (auto Part : Parts)
        if (auto* Mesh = Cast<UStaticMeshComponent>(Part.Get())) Mesh->SetVisibility(false);

    auto* Receiver = NewObject<UStaticMeshComponent>(Owner);
    Receiver->SetupAttachment(Root);
    Receiver->SetMobility(EComponentMobility::Movable);
    Receiver->SetStaticMesh(Plane);
    Receiver->SetRelativeScale3D(FVector(3.,3.,1.));
    Receiver->SetCastShadow(false);
    Receiver->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Root);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 75.f;
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ReceiverResolution,ReceiverResolution,PF_FloatRGBA,true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    auto* Neutral = MakeNeutralReceiver(false);
    auto* Ramp = MakeNeutralReceiver(true);
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FHeadReadback>(*this,*World,*Capture,*Receiver,*Neutral,*Ramp,*Flood,*Goal));
    bHandedOff = true;
    return true;
}

#endif
