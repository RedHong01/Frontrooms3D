#include "FrontRoomsPhoneHeldLcd.h"

#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsPhoneLcdOptics.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "RHITypes.h"

namespace FrontRoomsPhoneHeldLcd
{
    namespace
    {
        using namespace FrontRoomsPhoneLcdOptics;
        const FName DotParameter(TEXT("PhoneDots"));
        const FName StripParameter(TEXT("PhoneStrip"));
        const FName BacklightParameter(TEXT("PhoneBacklight"));
        const FName LookParameter(TEXT("PhoneLook"));
        const FName DeadParameter(TEXT("PhoneDead"));
        const FName ReduceParameter(TEXT("PhoneReduceScreenEffects"));
        const FName RaisedParameter(TEXT("PhoneRaisedOptics"));

        int32 LcdSlot(const UStaticMeshComponent& Handset)
        {
            const UStaticMesh* Mesh = Handset.GetStaticMesh();
            if (!Mesh) return INDEX_NONE;
            return Mesh->GetStaticMaterials().IndexOfByPredicate([](const FStaticMaterial& Slot)
            {
                return Slot.MaterialSlotName == TEXT("Prop_PhoneLCD") ||
                    Slot.ImportedMaterialSlotName == TEXT("Prop_PhoneLCD") ||
                    (Slot.MaterialInterface && Slot.MaterialInterface->GetFName() == TEXT("M_Prop_PhoneLCD"));
            });
        }

        bool UpdateDots(UTexture2D& Texture, TArray<FMaskMip>& Mips)
        {
            if (!Texture.GetResource() || Mips.IsEmpty() || Mips.Num() != Texture.GetNumMips() ||
                Mips[0].Size != FIntPoint(Texture.GetSizeX(), Texture.GetSizeY())) return false;
            for (int32 Level = 0; Level < Mips.Num(); ++Level)
            {
                struct FUpload
                {
                    FUpdateTextureRegion2D Region;
                    TArray<uint8> Data;
                };
                auto& Mip = Mips[Level];
                auto* Upload = new FUpload{FUpdateTextureRegion2D(0, 0, 0, 0, Mip.Size.X, Mip.Size.Y), MoveTemp(Mip.Coverage)};
                Texture.UpdateTextureRegions(Level, 1, &Upload->Region, static_cast<uint32>(Mip.Size.X), 1,
                    Upload->Data.GetData(), [Upload](uint8*, const FUpdateTextureRegion2D*) { delete Upload; });
            }
            return true;
        }
    }

    void FState::ApplyRegisteredLayer(UMaterialInstanceDynamic* Layer, float Weight)
    {
        auto* Surface = Panel.Get();
        if (!Surface) return;
        const float LayerWeight = Layer ? FMath::Clamp(Weight, 0.f, 1.f) : 0.f;
        Surface->SetScalarParameterValue(TEXT("PhoneRaisedWeight"), 1.f - LayerWeight);
        if (!Layer) return;
        Layer->SetScalarParameterValue(TEXT("PhoneLayerOpacity"), LayerWeight);
        for (FName Parameter : {DotParameter, StripParameter})
        {
            UTexture* Texture = nullptr;
            if (Surface->GetTextureParameterValue(FMaterialParameterInfo(Parameter), Texture))
                Layer->SetTextureParameterValue(Parameter, Texture);
        }
        for (FName Parameter : {BacklightParameter, LookParameter, DeadParameter})
        {
            float Value = 0.f;
            if (Surface->GetScalarParameterValue(FMaterialParameterInfo(Parameter), Value))
                Layer->SetScalarParameterValue(Parameter, Value);
        }
    }

    bool FState::Present(UStaticMeshComponent& Handset, const FFrontRoomsPhoneLcdFrame& Frame, bool bReduceEffects,
                         TFunctionRef<TArray<uint8>()> RenderMask)
    {
        if (bUnavailable || !FApp::CanEverRender()) return false;
        auto* Surface = Panel.Get();
        const int32 Slot = LcdSlot(Handset);
        if (Slot == INDEX_NONE) { bUnavailable = true; return false; }
        auto* Parent = Surface ? nullptr : FrontRoomsPhoneDockedPanel::Load();
        if (!Surface && !Parent) { bUnavailable = true; return false; }

        FFrontRoomsPhoneLcdFrame Image = Frame;
        Image.Backlight = 255;
        Image.DarkMix = 0;
        Image.Date = Image.Segments = 0;
        Image.WrongDate.Reset();
        const FStripKey StripKey{Frame.Date, Frame.Segments, Frame.WrongDate,
            FrontRoomsPhoneDockedPanel::StripMarket(Frame.Language), !Frame.bDead && !Frame.bRecharge, Frame.bBlank};

        UTexture2D* NewStrip = nullptr;
        if (!Surface || !LastStrip || *LastStrip != StripKey)
        {
            auto Coverage = FrontRoomsPhoneDockedPanel::DockedStrip(Frame);
            if (Frame.bBlank) FMemory::Memzero(Coverage.GetData(), Coverage.Num());
            NewStrip = MakeMaskTexture(MaskMips({Width * StripScale, StripRows * StripScale}, 2, MoveTemp(Coverage)), 2);
            if (!NewStrip) { bUnavailable = true; return false; }
        }

        UTexture2D* NewDots = nullptr;
        auto* ExistingDots = DotTexture.Get();
        if (!Surface || !ExistingDots || !LastMask || *LastMask != Image)
        {
            auto Dots = RenderMask();
            for (uint8& Dot : Dots) Dot = Dot ? 255 : 0;
            auto Mips = MaskMips({Width * Frame.DotDensity, Height * Frame.DotDensity}, 1, MoveTemp(Dots));
            if (Mips.IsEmpty()) return false;
            if (!Surface || !ExistingDots || !UpdateDots(*ExistingDots, Mips))
            {
                NewDots = MakeMaskTexture(Mips, 1);
                if (!NewDots) return false;
            }
            LastMask = MoveTemp(Image);
        }

        if (!Surface)
        {
            Surface = UMaterialInstanceDynamic::Create(Parent, &Handset);
            if (!Surface) return false;
            // The native held display draws its dots directly on the glass.
            Surface->SetScalarParameterValue(RaisedParameter, 1.f);
            Panel = Surface;
            Handset.SetMaterial(Slot, Surface);
        }
        if (NewDots)
        {
            DotTexture = NewDots;
            Surface->SetTextureParameterValue(DotParameter, NewDots);
        }
        if (NewStrip)
        {
            LastStrip = StripKey;
            Surface->SetTextureParameterValue(StripParameter, NewStrip);
        }

        Surface->SetScalarParameterValue(BacklightParameter, Frame.Backlight / 255.f);
        Surface->SetScalarParameterValue(LookParameter, Frame.DarkMix / 255.f);
        Surface->SetScalarParameterValue(DeadParameter, Frame.bDead ? 1.f : 0.f);
        Surface->SetScalarParameterValue(ReduceParameter, bReduceEffects ? 1.f : 0.f);
        return true;
    }
}
