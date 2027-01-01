#include "FrontRoomsPropUse.h"
#include "FrontRoomsDrySurfaceDetailShader.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MaterialShaderPrecompileMode.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "StaticMeshSceneProxyDesc.h"

namespace
{
    constexpr int32 PropProbeSize = 128;
    const FVector OtherPivot(415., 240., 0.);

    struct FPropFinish
    {
        const TCHAR* Name;
        const TCHAR* Mesh;
        const TCHAR* Material;
        bool bLaminate;
    };

    const FPropFinish Finishes[] = {
        {TEXT("Laminate desk"),
         TEXT("/Game/FrontRooms/UnityImported/Props/Kit_OfficeDesk/Kit_OfficeDesk_Kit_OfficeDesk_LOD0.Kit_OfficeDesk_Kit_OfficeDesk_LOD0"),
         TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_LaminateBeige.M_Prop_LaminateBeige"), true},
        {TEXT("Painted filing cabinet"),
         TEXT("/Game/FrontRooms/UnityImported/Props/Kit_FilingCabinet/Kit_FilingCabinet_Kit_FilingCabinet_LOD0.Kit_FilingCabinet_Kit_FilingCabinet_LOD0"),
         TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_SteelPutty.M_Prop_SteelPutty"), false}
    };

    enum class EMesh { Control, Instances, Single };
    enum class EChannel { Color, Normal, Roughness };

    struct FCapturePass
    {
        EMesh Mesh;
        EChannel Channel;
        bool bSecond;
    };

    constexpr FCapturePass Passes[] = {
        {EMesh::Control, EChannel::Color, false}, {EMesh::Instances, EChannel::Color, false},
        {EMesh::Control, EChannel::Color, true}, {EMesh::Instances, EChannel::Color, true},
        {EMesh::Single, EChannel::Color, true},
        {EMesh::Control, EChannel::Normal, false}, {EMesh::Instances, EChannel::Normal, false},
        {EMesh::Control, EChannel::Roughness, false}, {EMesh::Instances, EChannel::Roughness, false}
    };

    UMaterial* RoughnessReadback(UObject& Outer)
    {
        auto* Material = NewObject<UMaterial>(&Outer, NAME_None, RF_Transient);
        Material->MaterialDomain = MD_PostProcess;
        Material->SetShadingModel(MSM_Unlit);
        Material->BlendableLocation = BL_SceneColorBeforeDOF;
        auto* Source = NewObject<UMaterialExpressionSceneTexture>(Material);
        Source->Material = Material;
        Source->SceneTextureId = PPI_Roughness;
        Material->GetExpressionCollection().AddExpression(Source);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Source);
        Material->PostEditChange();
        Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
        return Material;
    }

    class FReadPropFinish final : public IAutomationLatentCommand
    {
    public:
        FReadPropFinish(FAutomationTestBase& InTest, UWorld& InWorld, AActor& InOwner,
            USceneCaptureComponent2D& InCapture, UMaterial& InRoughness)
            : Test(InTest), World(InWorld), Owner(InOwner), Capture(InCapture), Roughness(&InRoughness) {}

        ~FReadPropFinish() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (Pass == INDEX_NONE)
            {
                if (!Prepare()) return true;
                SetPass(0);
            }
            if (GFrameCounter < ReadyAt) return false;

            World.Tick(LEVELTICK_All, 1.f / 60.f);
            auto* Patch = Meshes[static_cast<int32>(Passes[Pass].Mesh)];
            if (!Patch->GetSceneProxy() || FStaticMeshSceneProxyDesc(Patch).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() < PsoDeadline) return false;
                Test.AddError(FString::Printf(TEXT("%s never acquired its scoped raster mesh proxy."), Finishes[Finish].Name));
                return true;
            }
            Capture.CaptureScene();
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the imported prop's actual material buffer"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == PropProbeSize * PropProbeSize)) return true;
            if (++Warmup < 5) return false;

            Analyze(Pixels);
            if (Pass + 1 < UE_ARRAY_COUNT(Passes))
            {
                SetPass(Pass + 1);
                return false;
            }
            if (++Finish == UE_ARRAY_COUNT(Finishes)) return true;
            Pass = INDEX_NONE;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        AActor& Owner;
        USceneCaptureComponent2D& Capture;
        TStrongObjectPtr<UMaterial> Roughness;
        UStaticMeshComponent* Meshes[3] = {};
        TArray<FLinearColor> Baseline;
        TArray<FLinearColor> SecondActive;
        TArray<FLinearColor> FirstEffect;
        FVector Aim;
        int32 Finish = 0;
        int32 Pass = INDEX_NONE;
        int32 Warmup = 0;
        uint64 ReadyAt = 0;
        double PsoDeadline = 0.;

        template<class T>
        T* BuildMesh(UStaticMesh& Mesh, int32 Slot, UMaterialInterface& Surface)
        {
            auto* Component = NewObject<T>(&Owner);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(Owner.GetRootComponent());
            Component->SetStaticMesh(&Mesh);
            Component->SetMaterial(Slot, &Surface);
            Component->SetForcedLodModel(1);
            Component->bDisallowNanite = true;
            return Component;
        }

        bool Prepare()
        {
            const FPropFinish& Probe = Finishes[Finish];
            auto* Mesh = LoadObject<UStaticMesh>(nullptr, Probe.Mesh);
            auto* Material = LoadObject<UMaterialInterface>(nullptr, Probe.Material);
            if (!Test.TestTrue(Probe.Name, Mesh && Material) ||
                !FrontRoomsSurfaceReadbackTest::Prepare(Test, *Material)) return false;
            const int32 Slot = Mesh->GetStaticMaterials().IndexOfByPredicate([Material](const FStaticMaterial& Record)
            {
                const auto* Worn = Record.MaterialInterface.Get();
                return Worn && (Worn->GetMaterial() == Material->GetMaterial() || Worn->GetName() == Material->GetName() + FrontRoomsPropUse::Suffix);
            });
            if (!Test.TestTrue(TEXT("The real imported mesh uses the authored prop finish"), Slot != INDEX_NONE)) return false;

            TArray<UTexture*> Textures;
            Material->GetUsedTextures(Textures, {}, GMaxRHIShaderPlatform);
            const auto* Marks = LoadObject<UTexture2D>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Textures/Office_DeskWear_W.Office_DeskWear_W"));
            const auto* Suede = LoadObject<UTexture2D>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Textures/Office_Suede_D.Office_Suede_D"));
            if (!Test.TestTrue(TEXT("Actual packed wear and source-active relief are bound"),
                Marks && Suede && !Marks->SRGB && !Marks->CompressionNoAlpha && !Suede->SRGB &&
                Textures.Contains(Marks) && Textures.Contains(Suede) == Probe.bLaminate)) return false;

            auto* Active = UMaterialInstanceDynamic::Create(Material, &Owner);
            auto* Control = UMaterialInstanceDynamic::Create(Material, &Owner);
            float Enabled = 0.f;
            const FName Parameter = FrontRoomsDrySurfaceDetail::EnabledParameter;
            if (!Test.TestTrue(TEXT("The authored prop finish is active by default"), Active &&
                Active->GetScalarParameterValue(FMaterialParameterInfo(Parameter), Enabled) && Enabled == 1.f)) return false;
            Control->SetScalarParameterValue(Parameter, 0.f);

            for (int32 Index = 0; Index < 2; ++Index)
            {
                auto* Batch = BuildMesh<UInstancedStaticMeshComponent>(*Mesh, Slot, Index == 0 ? *Control : *Active);
                Batch->AddInstance(FTransform::Identity);
                Batch->AddInstance(FTransform(OtherPivot));
                Batch->RegisterComponent();
                Meshes[Index] = Batch;
            }
            auto* Single = BuildMesh<UStaticMeshComponent>(*Mesh, Slot, *Active);
            Single->SetRelativeLocation(OtherPivot);
            Single->RegisterComponent();
            Meshes[2] = Single;

            const FBox Bounds = Mesh->GetBoundingBox();
            // The cabinet's bottom front panel includes the authored kick band. The desk view sits inside the worktop.
            Aim = Probe.bLaminate ? FVector(0., 0., Bounds.Max.Z) : FVector(Bounds.Max.X, 10., Bounds.Min.Z + 15.);
            return true;
        }

        void SetPass(int32 Next)
        {
            Pass = Next;
            const auto& Draw = Passes[Pass];
            const auto& Probe = Finishes[Finish];
            Capture.ClearShowOnlyComponents();
            Capture.ShowOnlyComponent(Meshes[static_cast<int32>(Draw.Mesh)]);
            const FVector Position = Aim + (Draw.bSecond ? OtherPivot : FVector::ZeroVector);
            const FRotator Rotation = Probe.bLaminate ? FRotator(-90., 0., 0.) : FRotator(0., 180., 0.);
            Capture.SetWorldLocationAndRotation(Position - Rotation.Vector() * 140., Rotation);
            // The 8 cm suede relief must be resolved well below one millimetre per pixel.
            Capture.OrthoWidth = Draw.Channel == EChannel::Normal ? 5.f : 19.f;
            Capture.CaptureSource = Draw.Channel == EChannel::Roughness ? SCS_FinalColorHDR :
                Draw.Channel == EChannel::Normal ? SCS_Normal : SCS_BaseColor;
            Capture.PostProcessBlendWeight = Draw.Channel == EChannel::Roughness ? 1.f : 0.f;
            Capture.PostProcessSettings.AddBlendable(Roughness.Get(), Capture.PostProcessBlendWeight);
            Warmup = 0;
            ReadyAt = GFrameCounter + 2;
            PsoDeadline = World.GetRealTimeSeconds() + 6.;
        }

        static double MeanDifference(const TArray<FLinearColor>& A, const TArray<FLinearColor>& B)
        {
            constexpr int32 Border = 16;
            constexpr int32 Side = PropProbeSize - 2 * Border;
            double Total = 0.;
            for (int32 Y = Border; Y < PropProbeSize - Border; ++Y)
            for (int32 X = Border; X < PropProbeSize - Border; ++X)
            {
                const int32 Index = Y * PropProbeSize + X;
                const auto Change = A[Index] - B[Index];
                Total += FMath::Max3(FMath::Abs(Change.R), FMath::Abs(Change.G), FMath::Abs(Change.B));
            }
            return Total / (Side * Side);
        }

        void Analyze(const TArray<FLinearColor>& Pixels)
        {
            const auto& Probe = Finishes[Finish];
            const auto& Draw = Passes[Pass];
            if (Draw.Mesh == EMesh::Control)
            {
                Baseline = Pixels;
                const auto Center = Pixels[PropProbeSize * (PropProbeSize / 2) + PropProbeSize / 2];
                Test.TestTrue(TEXT("The control captures a visible prop surface"), Center.R + Center.G + Center.B > .01f);
                return;
            }
            if (Draw.Mesh == EMesh::Single)
            {
                const double Delta = MeanDifference(Pixels, SecondActive);
                Test.AddInfo(FString::Printf(TEXT("%s instance vs independent transform mean delta %.7f"), Probe.Name, Delta));
                Test.TestTrue(TEXT("The batched mesh matches an independent mesh at the same instance pivot"), Delta < .0015);
                return;
            }
            const double Delta = MeanDifference(Pixels, Baseline);
            const TCHAR* Channel = Draw.Channel == EChannel::Color ? TEXT("base color") :
                Draw.Channel == EChannel::Normal ? TEXT("world normal") : TEXT("roughness");
            Test.AddInfo(FString::Printf(TEXT("%s %s mean delta %.7f"), Probe.Name, Channel, Delta));
            const bool bChanges = Draw.Channel != EChannel::Normal || Probe.bLaminate;
            Test.TestTrue(FString::Printf(TEXT("%s source behavior changes %s"), Probe.Name, Channel),
                bChanges ? Delta > .0005 : Delta <= .0005);

            if (Draw.Channel == EChannel::Color)
            {
                TArray<FLinearColor> Effect;
                Effect.SetNumUninitialized(Pixels.Num());
                for (int32 Index = 0; Index < Pixels.Num(); ++Index) Effect[Index] = Pixels[Index] - Baseline[Index];
                if (Draw.bSecond)
                {
                    const double Variation = MeanDifference(Effect, FirstEffect);
                    Test.AddInfo(FString::Printf(TEXT("%s pivot-to-pivot lot/wear delta %.7f"), Probe.Name, Variation));
                    Test.TestTrue(TEXT("Two copies in one batch have different authored lots and marks"), Variation > .001);
                    SecondActive = Pixels;
                }
                else FirstEffect = MoveTemp(Effect);
            }
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPropSurfaceDetail, "FrontRooms.Materials.PropSurfaceDetail",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPropSurfaceDetail::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Prop finish differential uses the native graphics buffers."));
        return true;
    }

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Prop finish fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Prop finish fixture actor"), Owner))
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
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->bUpdateOrthoPlanes = true;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(PropProbeSize, PropProbeSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    auto* Roughness = RoughnessReadback(*Capture);
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadPropFinish>(*this, *World, *Owner, *Capture, *Roughness));
    return true;
}

#endif
