#include "FrontRoomsExitEnvironment.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshSceneProxyDesc.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtrTemplates.h"

namespace
{
    constexpr int32 Pixels = 768;
    const FName TransmissionParameter(TEXT("ExitSignTransmissionStrength"));
    enum EPass : int32 { Prime, LampA, LampB, Battery, Off, Locked, Ungated, Field, CaseColor, NumPasses };

    template <class T>
    T* AddExpression(UMaterial& Material)
    {
        auto* Node = NewObject<T>(&Material);
        Node->Material = &Material;
        Material.GetExpressionCollection().AddExpression(Node);
        return Node;
    }

    void Connect(UMaterialExpressionCustom& Node, FName Name, UMaterialExpression& Expression, int32 Output = 0)
    {
        auto& Input = Node.Inputs.AddDefaulted_GetRef();
        Input.InputName = Name;
        Input.Input.Connect(Output, &Expression);
    }

    UMaterial* MakeFieldReference(UTexture2D& Source)
    {
        auto* Material = NewObject<UMaterial>(GetTransientPackage(), NAME_None, RF_Transient);
        Material->SetShadingModel(MSM_Unlit);
        auto* UV = AddExpression<UMaterialExpressionCustom>(*Material);
        UV->OutputType = CMOT_Float2;
        // The original diffuser has metric UVs over .320 x .186 metres. FBX flips the Unreal V coordinate.
        UV->Code = TEXT("return float2(MeshUV.x / .320, 1.0 - (1.0 - MeshUV.y) / .186);");
        Connect(*UV, TEXT("MeshUV"), *AddExpression<UMaterialExpressionTextureCoordinate>(*Material));
        auto* Sample = AddExpression<UMaterialExpressionTextureSample>(*Material);
        Sample->Texture = &Source;
        Sample->AutoSetSampleType();
        Sample->Coordinates.Connect(0, UV);
        auto* Field = AddExpression<UMaterialExpressionCustom>(*Material);
        Field->OutputType = CMOT_Float3;
        Field->Code = TEXT("return float3(LampFields.rg, Transmission);");
        Connect(*Field, TEXT("LampFields"), *Sample);
        Connect(*Field, TEXT("Transmission"), *Sample, 4);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Field);
        Material->PostEditChange();
        FrontRoomsSurfaceBinding::PrepareForDraw(Material);
        return Material;
    }

    struct FSignProbe
    {
        const TCHAR* Kit;
        UStaticMeshComponent* Geometry;
        TStrongObjectPtr<UMaterialInstanceDynamic> Diffuser;
        int32 Slot;
        FVector Outward;
    };

    struct FLightMeasure
    {
        double Energy = 0.;
        double WeightedX = 0.;
        void Add(float Emission, int32 X)
        {
            Energy += Emission;
            WeightedX += Emission * X;
        }
        double Centre() const { return WeightedX / FMath::Max(Energy, 1.e-6); }
    };

    class FExitSignPixels final : public IAutomationLatentCommand
    {
    public:
        FExitSignPixels(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UMaterial& InReference, TArray<FSignProbe>&& InSigns)
            : Test(InTest), World(InWorld), Capture(InCapture), Reference(&InReference), Signs(MoveTemp(InSigns)) {}

        ~FExitSignPixels() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            const auto& Sign = Signs[SignIndex];
            if (!bConfigured)
            {
                Capture.CaptureSource = Pass == CaseColor ? ESceneCaptureSource::SCS_BaseColor :
                    ESceneCaptureSource::SCS_SceneColorHDR;
                if (Pass == Prime)
                {
                    Capture.ClearShowOnlyComponents();
                    Capture.ShowOnlyComponent(Sign.Geometry);
                    const FTransform& Transform = Sign.Geometry->GetComponentTransform();
                    const FVector Centre = Transform.TransformPosition(Sign.Geometry->GetStaticMesh()->GetBoundingBox().GetCenter());
                    const FVector Out = Transform.TransformVectorNoScale(Sign.Outward).GetSafeNormal();
                    Capture.SetWorldLocationAndRotation(Centre + Out * 160., (-Out).Rotation());
                }
                const FLinearColor Weights[] = {
                    FLinearColor(2, 2, 0, 0), FLinearColor(1, 0, 0, 0), FLinearColor(0, 1, 0, 0),
                    FLinearColor(0, 0, .25f, 0), FLinearColor(0, 0, 0, 0), FLinearColor(2, 2, 0, 0),
                    FLinearColor(2, 2, 0, 0)
                };
                if (Pass < Field)
                {
                    Sign.Diffuser->SetVectorParameterValue(FrontRoomsExitSign::LampWeights, Weights[Pass]);
                    Sign.Diffuser->SetScalarParameterValue(TransmissionParameter, Pass == Ungated ? 0.f : 1.f);
                }
                if (Pass == Field) Sign.Geometry->SetMaterial(Sign.Slot, Reference.Get());
                if (Pass == CaseColor)
                {
                    Sign.Diffuser->SetScalarParameterValue(TransmissionParameter, 1.f);
                    Sign.Geometry->SetMaterial(Sign.Slot, Sign.Diffuser.Get());
                }
                bConfigured = true;
                Deadline = FPlatformTime::Seconds() + 8.;
            }
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Sign.Geometry->GetSceneProxy() || FStaticMeshSceneProxyDesc(Sign.Geometry).UsePSOPrecacheFallbackMaterial())
            {
                if (FPlatformTime::Seconds() < Deadline) return false;
                Test.AddError(FString::Printf(TEXT("%s did not provide its actual material proxy for pass %d"), Sign.Kit, Pass));
                return true;
            }
            Capture.CaptureScene();
            if (++WarmFrames < (Pass == Prime ? 24 : 5)) return false;
            WarmFrames = 0;
            bConfigured = false;
            if (Pass == Prime)
            {
                Pass = LampA;
                return false;
            }

            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(FString::Printf(TEXT("%s reads real DX12 capture pass %d"), Sign.Kit, Pass),
                Target && Target->ReadLinearColorPixels(Frames[Pass], Flags) && Frames[Pass].Num() == Pixels * Pixels))
                return true;
            if (++Pass < NumPasses) return false;
            CheckPixels(Sign);
            Pass = Prime;
            return ++SignIndex == Signs.Num();
        }

    private:
        void CheckPixels(const FSignProbe& Sign)
        {
            const auto Red = [&](int32 Index, EPass Light)
            {
                return FMath::Max(0.f, Frames[Light][Index].R - Frames[Off][Index].R);
            };
            FLightMeasure A, B, DC, Lit;
            int32 LetterCount = 0, CaseCount = 0;
            double CasePeak = 0., OffPeak = 0., AdditiveError = 0.;
            for (int32 Index = 0; Index < Frames[Field].Num(); ++Index)
            {
                const auto& Raw = Frames[Field][Index];
                const auto& Base = Frames[CaseColor][Index];
                const float Visible = Red(Index, Locked);
                if (Raw.R + Raw.G < .025f && Raw.B < .025f)
                {
                    const int32 X = Index % Pixels;
                    const int32 Y = Index / Pixels;
                    bool bCaseInterior = X >= 2 && X < Pixels - 2 && Y >= 2 && Y < Pixels - 2;
                    if (bCaseInterior && FMath::Max3(Base.R, Base.G, Base.B) > .025f)
                    {
                        // Pixels next to the letter holes can straddle two material samples.
                        for (int32 DY = -2; DY <= 2; ++DY)
                            for (int32 DX = -2; DX <= 2; ++DX)
                            {
                                const auto& Nearby = Frames[Field][Index + DY * Pixels + DX];
                                bCaseInterior &= Nearby.R + Nearby.G < .025f && Nearby.B < .025f;
                            }
                    }
                    if (bCaseInterior && FMath::Max3(Base.R, Base.G, Base.B) > .025f)
                    {
                        ++CaseCount;
                        const FLinearColor Shift = Frames[Locked][Index] - Frames[Off][Index];
                        CasePeak = FMath::Max(CasePeak, static_cast<double>(FMath::Max3(FMath::Abs(Shift.R),
                            FMath::Abs(Shift.G), FMath::Abs(Shift.B))));
                    }
                    continue;
                }

                ++LetterCount;
                const int32 X = Index % Pixels;
                A.Add(Red(Index, LampA), X);
                B.Add(Red(Index, LampB), X);
                DC.Add(Red(Index, Battery), X);
                Lit.Add(Visible, X);
                const auto& Dark = Frames[Off][Index];
                OffPeak = FMath::Max(OffPeak, static_cast<double>(FMath::Max3(Dark.R, Dark.G, Dark.B)));
                AdditiveError += FMath::Abs(Visible - 2.f * (Red(Index, LampA) + Red(Index, LampB)));

            }

            double DeltaDCA = 0., DeltaDCB = 0.;
            for (int32 Index = 0; Index < Frames[Field].Num(); ++Index)
            {
                const auto& Raw = Frames[Field][Index];
                if (Raw.R + Raw.G < .025f && Raw.B < .025f) continue;
                const double DCPattern = Red(Index, Battery) / FMath::Max(DC.Energy, 1.e-6);
                DeltaDCA += FMath::Abs(DCPattern - Red(Index, LampA) / FMath::Max(A.Energy, 1.e-6));
                DeltaDCB += FMath::Abs(DCPattern - Red(Index, LampB) / FMath::Max(B.Energy, 1.e-6));
            }
            // Recover transmission from the same mounted diffuser and pixel in two otherwise identical passes.
            const auto TransmissionAt = [&](int32 Index)
            {
                const float Power = Red(Index, Ungated);
                return Power > .40f ? Red(Index, Locked) / Power : -1.f;
            };
            const auto IsLow = [](float Value) { return Value > .07f && Value < .72f; };
            const auto SourceAt = [&](int32 Index)
            {
                const auto& Raw = Frames[Field][Index];
                return Raw.R + Raw.G > .07f ? Raw.B : -1.f;
            };
            const auto MatchesNeighbour = [](int32 Index, float Expected, const auto& Sample)
            {
                constexpr int32 Radius = 2;
                const int32 X = Index % Pixels;
                const int32 Y = Index / Pixels;
                if (X < Radius || X >= Pixels - Radius || Y < Radius || Y >= Pixels - Radius) return false;
                for (int32 DY = -Radius; DY <= Radius; ++DY)
                    for (int32 DX = -Radius; DX <= Radius; ++DX)
                    {
                        const float Value = Sample(Index + DY * Pixels + DX);
                        if (Value > .07f && Value < .77f && FMath::Abs(Value - Expected) < .12f) return true;
                    }
                return false;
            };
            int32 LowSource = 0, LowMount = 0, MatchedSource = 0, MatchedMount = 0;
            double ClearLit = 0., ClearPower = 0.;
            for (int32 Index = 0; Index < Frames[Field].Num(); ++Index)
            {
                const float Expected = SourceAt(Index);
                const float Measured = TransmissionAt(Index);
                if (Measured > 0.f && Expected > .97f)
                {
                    ClearLit += Red(Index, Locked);
                    ClearPower += Red(Index, Ungated);
                }
                // The independent unlit pass may choose a neighboring mip/texel at stroke edges.
                // Require both source dark features and mounted dark features to match locally.
                if (IsLow(Expected))
                {
                    ++LowSource;
                    MatchedSource += MatchesNeighbour(Index, Expected, TransmissionAt);
                }
                if (IsLow(Measured))
                {
                    ++LowMount;
                    MatchedMount += MatchesNeighbour(Index, Measured, SourceAt);
                }
            }
            const double ClearTransmission = ClearLit / FMath::Max(ClearPower, 1.e-6);
            const double Additivity = AdditiveError / FMath::Max(Lit.Energy, 1.e-6);
            Test.AddInfo(FString::Printf(
                TEXT("%s HDR exit letters %d housing %d, RGB drive R energy A %.3f B %.3f DC %.3f mounted %.3f, X centres %.2f %.2f %.2f, DC shape %.3f %.3f, dark peak %.5f case response %.5f, additivity %.5f; source attenuation matched %d/%d raw and %d/%d mounted pixels; clear transmission %.4f."),
                Sign.Kit, LetterCount, CaseCount, A.Energy, B.Energy, DC.Energy, Lit.Energy, A.Centre(), B.Centre(), DC.Centre(),
                DeltaDCA, DeltaDCB, OffPeak, CasePeak, Additivity, MatchedSource, LowSource, MatchedMount, LowMount, ClearTransmission));
            const auto Verify = [&](const TCHAR* Label, bool bPass)
            {
                Test.TestTrue(FString::Printf(TEXT("%s %s"), Sign.Kit, Label), bPass);
            };
            Verify(TEXT("has visible stencil and unaffected housing where the original field is occluded"),
                LetterCount > 700 && CaseCount > 700 && CasePeak < .02 && OffPeak < .02);
            Verify(TEXT("places mains A and B in distinct parts of the actual stencil"),
                A.Energy > 8. && B.Energy > 8. && FMath::Abs(A.Centre() - B.Centre()) > Pixels * .035);
            Verify(TEXT("the quarter-power DC pair shows its own spatial field"), DC.Energy > 2. &&
                DeltaDCA > .10 && DeltaDCB > .10);
            Verify(TEXT("the mounted 2,2,0 sign adds twice both independent mains fields"), Additivity < .015);
            Verify(TEXT("uses source transmission to attenuate the diffuser dust and insect silhouettes"),
                LowSource >= 4 && LowMount >= 4 && MatchedSource >= .75 * LowSource && MatchedMount >= .75 * LowMount &&
                ClearPower > 8. && ClearTransmission > .95 && ClearTransmission < 1.01);
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        TStrongObjectPtr<UMaterial> Reference;
        TArray<FSignProbe> Signs;
        TArray<FLinearColor> Frames[NumPasses];
        int32 SignIndex = 0, Pass = Prime, WarmFrames = 0;
        bool bConfigured = false;
        double Deadline = 0.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsExitSignLampWeightsTest, "FrontRooms.Exit.SignLampWeights",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsExitSignLampWeightsTest::RunTest(const FString&)
{
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
    {
        AddInfo(TEXT("EXIT sign pixel comparisons require Direct3D 12."));
        return true;
    }
    auto* Source = LoadObject<UTexture2D>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Textures/ExitSign_Diffuser_F.ExitSign_Diffuser_F"));
    if (!TestTrue(TEXT("The real source lamp field preserves linear RGBA including transmission"),
        Source && !Source->SRGB && !Source->CompressionNoAlpha)) return false;
    // Both physical signs must read the same source mips even before the first camera has been seen.
    Source->BlockOnAnyAsyncBuild();
    Source->SetForceMipLevelsToBeResident(30.f);
    Source->WaitForStreaming();
    AddInfo(FString::Printf(TEXT("EXIT field: %d/%d source mips resident before the first mount."),
        Source->GetNumResidentMips(), Source->GetNumMips()));

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("The isolated EXIT sign capture world exists"), World)) return false;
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
    if (!TestNotNull(TEXT("The isolated sign mount owner exists"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    TArray<FSignProbe> Signs;
    for (bool bEnd : {false, true})
    {
        const TCHAR* Kit = bEnd ? TEXT("Kit_ExitSign_End") : TEXT("Kit_ExitSign");
        FFrontRoomsExitEnvironment State;
        const FTransform Threshold(FVector(0., bEnd ? 600. : 0., 0.));
        if (!TestTrue(FString::Printf(TEXT("%s mounts through the true floor EXIT path"), Kit),
            BuildFrontRoomsExitEnvironment(*Owner, *Root, {}, Threshold, bEnd, State))) return false;
        auto* Mesh = State.ExitSign.Get();
        if (!TestTrue(TEXT("The production mount uses the exact imported sign mesh"),
            Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName() == FString::Printf(TEXT("%s_%s_LOD0"), Kit, Kit)))
            return false;
        for (int32 Slot = 0; Slot < Mesh->GetNumMaterials(); ++Slot)
        {
            auto* MID = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot));
            FLinearColor Weights;
            if (!MID || !MID->GetVectorParameterValue(FMaterialParameterInfo(FrontRoomsExitSign::LampWeights), Weights))
                continue;
            if (!TestTrue(TEXT("Actual floor EXIT binds two mains lamps at gain two and no DC"),
                Weights.Equals(FLinearColor(2, 2, 0, 0)))) return false;
            float Transmission = 0.f;
            if (!TestTrue(TEXT("The baked mounted diffuser starts with the source transmission fully enabled"),
                MID->GetScalarParameterValue(FMaterialParameterInfo(TransmissionParameter), Transmission) && Transmission == 1.f))
                return false;
            Signs.Add({Kit, Mesh, TStrongObjectPtr<UMaterialInstanceDynamic>(MID), Slot,
                bEnd ? FVector::RightVector : FVector::ForwardVector});
        }
    }
    if (!TestEqual(TEXT("Both real mounted signs expose their own driven diffuser"), Signs.Num(), 2)) return false;
    auto* Reference = MakeFieldReference(*Source);
    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 46.f;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetScreenPercentage(false);
    Capture->ShowFlags.SetPostProcessing(false);
    Capture->ShowFlags.SetTonemapper(false);
    Capture->ShowFlags.SetLumenReflections(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetColorGrading(false);
    Capture->ShowFlags.SetFog(false);
    Capture->ShowFlags.SetVolumetricFog(false);
    auto& Exposure = Capture->PostProcessSettings;
    Exposure.bOverride_AutoExposureMethod = true;
    Exposure.AutoExposureMethod = AEM_Manual;
    Exposure.bOverride_AutoExposureBias = true;
    Exposure.AutoExposureBias = 0.f;
    Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Exposure.AutoExposureApplyPhysicalCameraExposure = false;
    Exposure.bOverride_ToneCurveAmount = true;
    Exposure.ToneCurveAmount = 0.f;
    Exposure.bOverride_DynamicGlobalIlluminationMethod = true;
    Exposure.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Exposure.bOverride_ReflectionMethod = true;
    Exposure.ReflectionMethod = EReflectionMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(Pixels, Pixels, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FExitSignPixels>(*this, *World, *Capture, *Reference, MoveTemp(Signs)));
    bHandedOff = true;
    return true;
}

#endif
