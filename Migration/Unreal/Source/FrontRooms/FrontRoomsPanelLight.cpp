#include "FrontRoomsPanelLight.h"

#include "FrontRoomsTracedLight.h"

#include "Components/RectLightComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureLightProfile.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "TextureResource.h"
#include "UObject/UObjectIterator.h"

namespace
{
    TAutoConsoleVariable<float> BounceShare(TEXT("FrontRooms.Lamps.RoomBounce"), 1.f,
        TEXT("Share of a traced lamp's light that bounces in the pools, the display rooms and the Run! corridors. 1 is all of it."));

    float CosineOfInner(float InnerDegrees, float OuterDegrees)
    {
        return FMath::Cos(FMath::DegreesToRadians(FMath::Min(InnerDegrees, OuterDegrees - .1f)));
    }

    /**
     * The spot's cone for a rect light, whose own cosine falloff is divided out. That is highest at the inner edge, and Lumen
     * keeps a profile in seven bits that wrap round above 1: the profile stays below, and the light's power makes up for it.
     */
    UTextureLightProfile* Beam(float InnerDegrees, float OuterDegrees)
    {
        static TMap<FIntPoint, TWeakObjectPtr<UTextureLightProfile>> Shared;
        auto& Known = Shared.FindOrAdd({FMath::RoundToInt32(InnerDegrees * 10.f), FMath::RoundToInt32(OuterDegrees * 10.f)});
        if (UTextureLightProfile* Ready = Known.Get()) return Ready;

        constexpr int32 Samples = 256;
        TArray<FFloat16> Profile;
        const float Inner = CosineOfInner(InnerDegrees, OuterDegrees);
        const float Outer = FMath::Cos(FMath::DegreesToRadians(OuterDegrees));
        for (int32 Index = 0; Index < Samples; ++Index)
        {
            const float Cosine = FMath::Cos((Index + .5f) / Samples * UE_PI);
            const float Cone = FMath::Square(FMath::Clamp((Cosine - Outer) / (Inner - Outer), 0.f, 1.f));
            Profile.Add(Cone > 0.f && Cosine > 0.f ? Cone * Inner / Cosine : 0.f);
        }

        auto* Data = new FTexturePlatformData;
        Data->SizeX = Samples;
        Data->SizeY = 1;
        Data->SetNumSlices(1);
        Data->PixelFormat = PF_R16F;
        auto* Mip = new FTexture2DMipMap(Samples, 1, 1);
        Data->Mips.Add(Mip);
        Mip->BulkData.Lock(LOCK_READ_WRITE);
        FMemory::Memcpy(Mip->BulkData.Realloc(Profile.NumBytes()), Profile.GetData(), Profile.NumBytes());
        Mip->BulkData.Unlock();

        auto* Texture = NewObject<UTextureLightProfile>(GetTransientPackage(), NAME_None, RF_Transient);
        Texture->SetPlatformData(Data);
        Texture->SRGB = false;
        Texture->NeverStream = true;
        Texture->TextureMultiplier = 1.f;
        Texture->UpdateResource();
        Known = Texture;
        return Texture;
    }

    void SetAffectsWorld(ULightComponent& Light, bool bAffects)
    {
        if (Light.bAffectsWorld == bAffects) return;
        Light.bAffectsWorld = bAffects;
        Light.MarkRenderStateDirty();
    }

    /** Parts that change with the lighting without their scenes knowing. */
    class FFollowers
    {
    public:
        enum class ERole : uint8 { Shadow, Share, StandIn };

    private:
        struct FPart
        {
            TWeakObjectPtr<USceneComponent> Component;
            ERole Role;
        };
        TArray<FPart> Parts;
        bool bTraced = FrontRoomsTracedLight::IsLive();
        float Bounce = FrontRoomsPanelLight::Bounce(bTraced);

        void Apply(const FPart& Part) const
        {
            auto* Component = Part.Component.Get();
            if (!Component) return;
            auto* Light = Cast<ULightComponent>(Component);
            if (!Light) Component->SetHiddenInGame(bTraced);
            else if (Part.Role == ERole::StandIn) SetAffectsWorld(*Light, !bTraced);
            else if (Part.Role == ERole::Share) Light->SetIndirectLightingIntensity(Bounce);
            else Light->SetCastShadows(bTraced);
        }

        void Refresh()
        {
            const bool bLive = FrontRoomsTracedLight::IsLive();
            const float Next = FrontRoomsPanelLight::Bounce(bLive);
            if (bTraced == bLive && Bounce == Next) return;
            bTraced = bLive;
            Bounce = Next;
            Parts.RemoveAllSwap([](const FPart& Part) { return !Part.Component.IsValid(); });
            for (const auto& Part : Parts) Apply(Part);
        }

    public:
        FFollowers()
        {
            IConsoleManager::Get().RegisterConsoleVariableSink_Handle(FConsoleCommandDelegate::CreateRaw(this, &FFollowers::Refresh));
        }

        static FFollowers& Get()
        {
            static auto* Shared = new FFollowers;
            return *Shared;
        }

        void Add(USceneComponent& Component, ERole Role)
        {
            Refresh();
            if (Parts.Num() == Parts.Max()) Parts.RemoveAllSwap([](const FPart& Part) { return !Part.Component.IsValid(); });
            Apply(Parts.Add_GetRef({&Component, Role}));
        }
    };

    /** Power and colour of any light go through one event, and both lightings can be switched while the game runs. */
    void Listen(TFunction<void(ULightComponent&)> Changed, TFunction<void()> Switched)
    {
        static bool bListening = false;
        if (bListening) return;
        bListening = true;
        ULightComponent::UpdateColorAndBrightnessEvent.AddLambda(MoveTemp(Changed));
        IConsoleManager::Get().RegisterConsoleVariableSink_Handle(FConsoleCommandDelegate::CreateLambda(MoveTemp(Switched)));
    }
}

float FrontRoomsPanelLight::Bounce(bool bTraced)
{
    return bTraced ? FMath::Clamp(BounceShare.GetValueOnGameThread(), 0.f, 1.f) : 0.f;
}

void FrontRoomsPanelLight::Trace(ULightComponent* Light, bool bTraced)
{
    if (!Light) return;
    Light->SetIndirectLightingIntensity(Bounce(bTraced));
    Light->SetCastShadows(bTraced);
}

void FrontRoomsPanelLight::Share(ULightComponent& Light)
{
    FFollowers::Get().Add(Light, FFollowers::ERole::Share);
}

void FrontRoomsPanelLight::Follow(ULightComponent& Light)
{
    FFollowers::Get().Add(Light, FFollowers::ERole::Shadow);
}

void FrontRoomsPanelLight::StandIn(USceneComponent& Part)
{
    if (auto* Light = Cast<ULightComponent>(&Part)) Light->SetIndirectLightingIntensity(0.f);
    FFollowers::Get().Add(Part, FFollowers::ERole::StandIn);
}

void UFrontRoomsPanelLightComponent::SetLens(const FBox& Box)
{
    Lens = Box;
    bLensInOwnSpace = false;
    if (IsRegistered()) Refresh();
}

void UFrontRoomsPanelLightComponent::SetLens(double Width, double Height)
{
    Lens = FBox(FVector(-1., Width * -.5, Height * -.5), FVector(0., Width * .5, Height * .5));
    bLensInOwnSpace = true;
    if (IsRegistered()) Refresh();
}

void UFrontRoomsPanelLightComponent::OnRegister()
{
    Super::OnRegister();
    Listen([](ULightComponent& Light)
    {
        if (auto* Panel = Cast<UFrontRoomsPanelLightComponent>(&Light)) Panel->Mirror();
    }, []
    {
        const bool bLive = FrontRoomsTracedLight::IsLive();
        for (TObjectIterator<UFrontRoomsPanelLightComponent> It; It; ++It)
        {
            if (!It->IsRegistered()) continue;
            if (It->Lens.IsValid && (It->Area != nullptr) != bLive) It->Refresh();
            It->SetIndirectLightingIntensity(FrontRoomsPanelLight::Bounce(bLive));
            It->Mirror();
        }
    });
    Refresh();
}

void UFrontRoomsPanelLightComponent::OnUnregister()
{
    if (Area) Area->DestroyComponent();
    Area = nullptr;
    Super::OnUnregister();
}

void UFrontRoomsPanelLightComponent::OnVisibilityChanged()
{
    Super::OnVisibilityChanged();
    Mirror();
}

void UFrontRoomsPanelLightComponent::Refresh()
{
    if (Area) Area->DestroyComponent();
    Area = nullptr;
    const bool bLive = FrontRoomsTracedLight::IsLive();
    const bool bTraced = Lens.IsValid && GetOwner() && bLive;
    SetAffectsWorld(*this, !bTraced);
    SetIndirectLightingIntensity(FrontRoomsPanelLight::Bounce(bLive));
    if (!bTraced) return;

    const FBox Seen = bLensInOwnSpace ? Lens : Lens.TransformBy(GetRelativeTransform().Inverse());
    const FVector Size = Seen.GetSize();
    Area = NewObject<URectLightComponent>(GetOwner(), NAME_None, RF_Transient);
    Area->SetupAttachment(this);
    Area->SetMobility(EComponentMobility::Movable);
    Area->SetRelativeLocation(FVector(Seen.Max.X + 1., Seen.GetCenter().Y, Seen.GetCenter().Z));
    Area->SetIntensityUnits(ELightUnits::Candelas);
    Area->SetSourceWidth(float(Size.Y));
    Area->SetSourceHeight(float(Size.Z));
    Area->SetBarnDoorAngle(88.f);
    Area->SetBarnDoorLength(0.f);
    Area->SetIESTexture(Beam(InnerConeAngle, OuterConeAngle));
    Area->SetAttenuationRadius(AttenuationRadius);
    Area->SetCastShadows(true);
    Area->SetVolumetricScatteringIntensity(VolumetricScatteringIntensity);
    Mirror();
    Area->RegisterComponent();
}

void UFrontRoomsPanelLightComponent::Mirror()
{
    if (!Area) return;
    checkSlow(IntensityUnits == ELightUnits::Candelas);
    // The engine lets a rect light emit twice the candela it is given.
    Area->SetIntensity(.5f * Intensity / CosineOfInner(InnerConeAngle, OuterConeAngle));
    Area->SetLightFColor(LightColor);
    Area->SetIndirectLightingIntensity(FrontRoomsPanelLight::Bounce(true));
    Area->SetVisibility(IsVisible());
}
