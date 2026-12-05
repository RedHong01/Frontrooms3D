#include "FrontRoomsPhoneRegisteredLayer.h"

#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneGradeView.h"
#include "ColorManagement/ColorSpace.h"
#include "Engine/VolumeTexture.h"
#include "HAL/IConsoleManager.h"
#include "Camera/CameraComponent.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SceneView.h"
#include "UnrealClient.h"

namespace
{
    enum class EPhoneHDR : uint8 { None, PQ, ScRGB };

    EPhoneHDR HDRTransfer(EDisplayOutputFormat Device)
    {
        switch (Device)
        {
        case EDisplayOutputFormat::HDR_ACES_1000nit_ST2084:
        case EDisplayOutputFormat::HDR_ACES_2000nit_ST2084:
            return EPhoneHDR::PQ;
        case EDisplayOutputFormat::HDR_ACES_1000nit_ScRGB:
        case EDisplayOutputFormat::HDR_ACES_2000nit_ScRGB:
            return EPhoneHDR::ScRGB;
        default:
            return EPhoneHDR::None;
        }
    }

    struct FOutputPrimaries
    {
        FLinearColor Red, Green, Blue;

        explicit FOutputPrimaries(UE::Color::EColorSpace Gamut)
        {
            using namespace UE::Color;
            const FColorSpaceTransform Convert(FColorSpace::GetSRGB(), FColorSpace(Gamut), EChromaticAdaptationMethod::CAT02);
            Red = Convert.Apply(FLinearColor::Red);
            Green = Convert.Apply(FLinearColor::Green);
            Blue = Convert.Apply(FLinearColor::Blue);
        }
    };

    const FOutputPrimaries& ResolveOutputPrimaries(EDisplayColorGamut Gamut)
    {
        using namespace UE::Color;
        static const FOutputPrimaries SRGB(EColorSpace::sRGB), P3(EColorSpace::P3D65), Rec2020(EColorSpace::Rec2020);
        static const FOutputPrimaries AP0(EColorSpace::ACESAP0), AP1(EColorSpace::ACESAP1);
        switch (Gamut)
        {
        case EDisplayColorGamut::DCIP3_D65: return P3;
        case EDisplayColorGamut::Rec2020_D65: return Rec2020;
        case EDisplayColorGamut::ACES_D60: return AP0;
        case EDisplayColorGamut::ACEScg_D60: return AP1;
        default: return SRGB;
        }
    }

    void SetOutputDomain(UMaterialInstanceDynamic& Material, FLinearColor Domain, const FOutputPrimaries* Primaries)
    {
        Material.SetVectorParameterValue(TEXT("PhoneOutputDomain"), Domain);
        if (!Primaries) return;
        Material.SetVectorParameterValue(TEXT("PhoneOutputRed"), Primaries->Red);
        Material.SetVectorParameterValue(TEXT("PhoneOutputGreen"), Primaries->Green);
        Material.SetVectorParameterValue(TEXT("PhoneOutputBlue"), Primaries->Blue);
    }
}

void UFrontRoomsPhoneRegisteredLayer::SetPanel(UMaterialInstanceDynamic* Panel)
{
    if (Panel == PhysicalPanel.Get()) return;
    if (PhysicalPanel)
        PhysicalPanel->SetVectorParameterValue(TEXT("PhoneToneTintScale"), FLinearColor(1,1,1,0));
    PhysicalPanel = Panel;
    if (!PhysicalPanel)
    {
        if (Grade) Grade->SetView(0);
        return;
    }
    if (!ToneLut)
    {
        ToneLut = UVolumeTexture::CreateTransient(2, 2, 2, PF_FloatRGBA);
        if (!ToneLut) return;
        ToneLut->SRGB = false;
        ToneLut->Filter = TF_Bilinear;
        ToneLut->AddressMode = TA_Clamp;
        ToneLut->UpdateResource();
        const auto* Camera = CastChecked<UCameraComponent>(GetOuter());
        Grade = FSceneViewExtensions::NewExtension<FrontRoomsPhoneGrade::FView>(Camera->GetWorld(), ToneLut.Get());
    }
    PhysicalPanel->SetTextureParameterValue(TEXT("PhoneToneLut"), ToneLut);
}

bool UFrontRoomsPhoneRegisteredLayer::HasLiveGrade() const
{
    return Grade && Grade->HasTexture();
}

void UFrontRoomsPhoneRegisteredLayer::OverrideBlendableSettings(FSceneView& View, float Weight) const
{
    if (!Surface || Weight <= 0.f || !View.Family || !View.Family->RenderTarget) return;
    const auto& Target = *View.Family->RenderTarget;
    const auto Output = Target.GetDisplayOutputFormat();
    const bool bLinear = View.Family->SceneCaptureSource == SCS_FinalToneCurveHDR ||
        View.Family->SceneCaptureSource == SCS_FinalColorHDR || Output == EDisplayOutputFormat::HDR_LinearWithToneCurve ||
        Output == EDisplayOutputFormat::HDR_LinearNoToneCurve;
    if (bLinear != bLinearInput)
    {
        bLinearInput = bLinear;
        Surface->SetScalarParameterValue(TEXT("PhoneLayerInputLinear"), bLinear ? 1.f : 0.f);
    }
    const EPhoneHDR Transfer = bLinear ? EPhoneHDR::None : HDRTransfer(Output);
    const bool bHDR = Transfer != EPhoneHDR::None;
    static const auto* Shaper = IConsoleManager::Get().FindConsoleVariable(TEXT("r.LUT.Shaper"));
    const bool bPQShaper = Shaper && Shaper->GetInt() != 0;
    const FLinearColor Domain(static_cast<float>(Transfer), bHDR ? FMath::Max(1.f, Target.GetHDRPaperWhiteInNits()) : 100.f,
        bHDR && bPQShaper ? 1.f : 0.f, 0.f);
    const auto* Primaries = bHDR ? &ResolveOutputPrimaries(Target.GetDisplayColorGamut()) : nullptr;
    SetOutputDomain(*Surface, Domain, Primaries);
    if (PhysicalPanel && Grade)
    {
        SetOutputDomain(*PhysicalPanel, Domain, Primaries);
        const auto& Post = View.FinalPostProcessSettings;
        static const auto* Method = IConsoleManager::Get().FindConsoleVariable(TEXT("r.LUT.TonemappingMethod"));
        const int32 Override = Method ? Method->GetInt() : -1;
        const auto Film = Override < 0 ? Post.TonemappingMethod : static_cast<ETonemappingMethod>(Override);
        const bool bSDRSolve = Output == EDisplayOutputFormat::SDR_sRGB && !bPQShaper;
        const bool bSolve = bToneEnabled && !View.bIsSceneCapture && (bHDR || bSDRSolve) &&
            View.Family->EngineShowFlags.Tonemapper && Post.VignetteType == EVignetteType::CosineFourthLaw;
        Grade->SetView(bSolve ? View.GetViewKey() : 0);
        // UE applies the 1.05 LUT normalization only to selected Filmic SDR outputs.
        const float Scale = bSolve ? (bSDRSolve && Film == ETonemappingMethod::Filmic ? 1.05f : 1.f) : 0.f;
        const auto Tint = Post.SceneColorTint;
        PhysicalPanel->SetVectorParameterValue(TEXT("PhoneToneTintScale"), FLinearColor(Tint.R, Tint.G, Tint.B, Scale));
        const FIntRect Rect = View.UnscaledViewRect;
        const float Aspect = Rect.Width() > 0 ? float(Rect.Height()) / float(Rect.Width()) : 1.f;
        PhysicalPanel->SetVectorParameterValue(TEXT("PhoneToneVignette"),
            FLinearColor(Aspect, Post.VignetteIntensity, Post.VignetteCenter.X, Post.VignetteCenter.Y));
        PhysicalPanel->SetVectorParameterValue(TEXT("PhoneToneVignetteColor"), Post.VignetteColor);
    }
    // Preserve the per-phone textures on the original MID.
    View.FinalPostProcessSettings.BlendableManager.PushBlendableData(Weight,
        FPostProcessMaterialNode(Surface, BL_SceneColorAfterTonemapping, 100, false));
}

UMaterialInstanceDynamic* FrontRoomsPhoneRegisteredLayer::FState::Bind(UCameraComponent& InCamera)
{
    if (bUnavailable || InCamera.PostProcessBlendWeight <= 0.f) return nullptr;
    if (Camera.Get() != &InCamera) Reset();
    auto* Blendable = Layer.Get();
    if (!Blendable)
    {
        auto* Parent = FrontRoomsPhoneDockedPanel::LoadRegisteredLayer();
        if (!Parent)
        {
            bUnavailable = true;
            return nullptr;
        }
        Blendable = NewObject<UFrontRoomsPhoneRegisteredLayer>(&InCamera, NAME_None, RF_Transient);
        Blendable->Surface = UMaterialInstanceDynamic::Create(Parent, Blendable);
        Camera = &InCamera;
        Layer = Blendable;
    }
    InCamera.PostProcessSettings.AddBlendable(Blendable, 1.f);
    return Blendable->Surface.Get();
}

void FrontRoomsPhoneRegisteredLayer::FState::SetPanel(UMaterialInstanceDynamic* Panel)
{
    if (auto* Blendable = Layer.Get()) Blendable->SetPanel(Panel);
}

void FrontRoomsPhoneRegisteredLayer::FState::Hide()
{
    if (auto* Blendable = Layer.Get())
    {
        Blendable->SetPanel(nullptr);
        if (auto* Owner = Camera.Get())
            Owner->PostProcessSettings.RemoveBlendable(Blendable);
    }
}

void FrontRoomsPhoneRegisteredLayer::FState::Reset()
{
    Hide();
    Camera.Reset();
    Layer.Reset();
    bUnavailable = false;
}
