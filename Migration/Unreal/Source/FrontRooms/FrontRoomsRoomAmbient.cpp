#include "FrontRoomsRoomAmbient.h"

#include "FrontRoomsTracedLight.h"
#include "../../../UnrealCore/FrontRoomsRunDreamRunOptics.hpp"

#include "Algo/BinarySearch.h"
#include "Algo/Transform.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GlobalRenderResources.h"
#include "HAL/IConsoleManager.h"
#include "SceneManagement.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "TextureResource.h"

namespace
{
    namespace Authored = frontrooms::migration::dream_run;
    using FrontRoomsGrade::EZone;
    using FrontRoomsRoomAmbient::ESet;
    using FrontRoomsRoomAmbient::FColours;
    using FrontRoomsRoomAmbient::FMix;
    using FrontRoomsRoomAmbient::FShare;

    // FrontRoomsLook, the zones' FrontRoomsZoneLook assets and FrontRoomsStructuresLook, in the source's own gamma numbers.
    const FVector3f Code[][3] = {
        /* Level0           */ {{.20f, .19f, .15f}, {.26f, .24f, .17f}, {.40f, .36f, .24f}},
        /* PoolClub         */ {{.19f, .20f, .20f}, {.23f, .245f, .245f}, {.32f, .335f, .33f}},
        /* PoolHall         */ {{.30f, .33f, .34f}, {.24f, .27f, .28f}, {.30f, .33f, .33f}},
        /* PoolLevel        */ {{.27f, .30f, .31f}, {.28f, .31f, .32f}, {.38f, .41f, .41f}},
        /* PoolDark         */ {{.075f, .083f, .045f}, {.08f, .088f, .048f}, {.095f, .105f, .058f}},
        /* DisplayPool      */ {{.44f, .49f, .51f}, {.50f, .555f, .575f}, {.66f, .72f, .72f}},
        /* DisplayPoolNight */ {{.22f, .245f, .255f}, {.25f, .28f, .29f}, {.33f, .36f, .36f}},
        /* DisplayPoolDark  */ {{.02f, .045f, .055f}, {.025f, .055f, .065f}, {.03f, .07f, .075f}},
    };

    FLinearColor Linear(FVector3f Gamma)
    {
        const auto Channel = [](float V) { return V <= .04045f ? V / 12.92f : FMath::Pow((V + .055f) / 1.055f, 2.4f); };
        return FLinearColor(Channel(Gamma.X), Channel(Gamma.Y), Channel(Gamma.Z), 0.f);
    }

    FLinearColor Linear(const Authored::RGB& Value) { return FLinearColor(Value[0], Value[1], Value[2], 0.f); }

    Authored::RGB Plain(const FLinearColor& Value) { return {Value.R, Value.G, Value.B}; }

    ESet SetOf(EZone Zone)
    {
        switch (Zone)
        {
        case EZone::PoolClub: return ESet::PoolClub;
        case EZone::PoolHall: return ESet::PoolHall;
        case EZone::PoolLevel: return ESet::PoolLevel;
        case EZone::PoolDark: return ESet::PoolDark;
        default: return ESet::None;
        }
    }

    UTextureCube* CubeOf(const FColours& Colours)
    {
        const auto Probe = Authored::DeriveProbe({Plain(Colours.Sky), Plain(Colours.Side), Plain(Colours.Ground)});
        const auto Light = [&Probe](float Up)
        {
            const auto Channel = [&](int32 I) { return FMath::Max(0.f, Probe.constant[I] + Up * (Probe.vertical[I] + Up * Probe.square[I])); };
            return FFloat16Color(FLinearColor(Channel(0), Channel(1), Channel(2), 0.f));
        };
        // The engine reads the light around a surface from one certain mip, eight texels wide. What a polished surface mirrors comes
        // from the larger mips, and the light in glass from the smallest. Those are black, for the source's ambient has neither.
        constexpr int32 Size = 16;
        const int32 LightMip = FMath::FloorLog2(Size) + 1 - int32(GDiffuseConvolveMipLevel);
        auto* Cube = UTextureCube::CreateTransient(Size, Size, PF_FloatRGBA);
        Cube->SRGB = false;
        Cube->CompressionSettings = TC_HDR;
        Cube->Filter = TF_Trilinear;
        auto& Mips = Cube->GetPlatformData()->Mips;
        for (int32 Mip = 0, Wide = Size; Wide > 0; ++Mip, Wide /= 2)
        {
            if (Mip > 0) Mips.Add(new FTexture2DMipMap(Wide, Wide, 1));
            const int64 Bytes = 6 * Wide * Wide * sizeof(FFloat16Color);
            auto& Data = Mips[Mip].BulkData;
            Data.Lock(LOCK_READ_WRITE);
            auto* Texels = reinterpret_cast<FFloat16Color*>(Data.Realloc(Bytes));
            FMemory::Memzero(Texels, Bytes);
            for (int32 I = 0; Mip == LightMip && I < 6 * Wide * Wide; ++I)
            {
                const float U = (I % Wide * 2 + 1.f) / Wide - 1.f, V = (I / Wide % Wide * 2 + 1.f) / Wide - 1.f;
                const float Rise[] = {-U, U, V, -V, 1.f, -1.f};
                Texels[I] = Light(Rise[I / (Wide * Wide)] * FMath::InvSqrt(1.f + U * U + V * V));
            }
            Data.Unlock();
        }
        Cube->UpdateResource();
        return Cube;
    }

    /** The engine adds its ambient light to a picture that has its exposure already, but does not expose the light. */
    class FExposure final : public FWorldSceneViewExtension
    {
    public:
        FExposure(const FAutoRegister& Register, UWorld* World, TConstArrayView<TObjectPtr<UTextureCube>> Cubes)
            : FWorldSceneViewExtension(Register, World)
        {
            Algo::Transform(Cubes, Ours, [](const TObjectPtr<UTextureCube>& Cube) { return Cube.Get(); });
        }

        /** Lumen would read this light and the lamps' off the screen and throw both back, though the picture has its bounce painted. */
        void SetupView(FSceneViewFamily&, FSceneView& View) override
        {
            auto& Settings = View.FinalPostProcessSettings;
            if (FrontRoomsTracedLight::IsLive()) return;
            for (const auto& Entry : Settings.ContributingCubemaps)
                if (Ours.Contains(Entry.AmbientCubemap)) Settings.LumenFinalGatherScreenTraces = false;
        }

        void PostRenderBasePassDeferred_RenderThread(FRDGBuilder&, FSceneView& View, const FRenderTargetBindingSlots&,
            TRDGUniformBufferRef<FSceneTextureUniformParameters>) override
        {
            if (!View.State) return;
            for (auto& Entry : View.FinalPostProcessSettings.ContributingCubemaps)
                if (Ours.Contains(Entry.AmbientCubemap)) Entry.AmbientCubemapTintMulScaleValue *= View.State->GetPreExposure();
        }

    private:
        TArray<const UTexture*> Ours;
    };

    UFrontRoomsRoomAmbient* AmbientOf(const UWorld* World)
    {
        return World ? World->GetSubsystem<UFrontRoomsRoomAmbient>() : nullptr;
    }
}

const FColours& FrontRoomsRoomAmbient::ColoursOf(ESet Set)
{
    static const TArray<FColours> Sets = []
    {
        TArray<FColours> Built{FColours{FLinearColor::Transparent, FLinearColor::Transparent, FLinearColor::Transparent}};
        for (const auto& Row : Code) Built.Add({Linear(Row[0]), Linear(Row[1]), Linear(Row[2])});
        for (const auto Run : {Authored::Ambient::Armed, Authored::Ambient::Tripped, Authored::Ambient::Red})
        {
            const auto Row = Authored::Colours(Run);
            Built.Add({Linear(Row.sky), Linear(Row.equator), Linear(Row.ground)});
        }
        check(Built.Num() == int32(ESet::Count));
        return Built;
    }();
    return Sets[int32(Set)];
}

void FrontRoomsRoomAmbient::Want(const UWorld* World, ESet Set)
{
    if (auto* Ambient = AmbientOf(World)) Ambient->Want(Set);
}

void FrontRoomsRoomAmbient::AddRoom(UFrontRoomsGradeVolume& Room, EZone Zone, bool bDisplay)
{
    if (auto* Ambient = AmbientOf(Room.GetWorld())) Ambient->AddRoom(Room, Zone, bDisplay);
}

void UFrontRoomsRoomAmbient::Want(ESet Set)
{
    Scene = Set;
    if (Set == ESet::None || !Cubes.IsEmpty()) return;
    for (int32 Each = 0; Each < int32(ESet::Count); ++Each) Cubes.Add(CubeOf(FrontRoomsRoomAmbient::ColoursOf(ESet(Each))));
    Exposure = FSceneViewExtensions::NewExtension<FExposure>(GetWorld(), Cubes);
    Settings.AddBlendable(this, 1.f);
    GetWorld()->AddPostProcessVolume(this);
}

void UFrontRoomsRoomAmbient::AddRoom(UFrontRoomsGradeVolume& Room, EZone Zone, bool bDisplay)
{
    Rooms.RemoveAll([](const FRoom& Old) { return !Old.Box.IsValid(); });
    const ESet Set = SetOf(Zone);
    if (Set == ESet::None) return;
    const float Priority = Room.GetProperties().Priority;
    Rooms.Insert({&Room, Set, Priority, bDisplay}, Algo::UpperBoundBy(Rooms, Priority, &FRoom::Priority));
}

FMix UFrontRoomsRoomAmbient::At(const FVector& Point) const
{
    FMix Mix{{Scene, 1.f}};
    for (const FRoom& Room : Rooms)
    {
        auto* Box = Room.Box.Get();
        if (!Box) continue;
        const auto Properties = Box->GetProperties();
        // Switched off, a display room falls back to its scene's colours. On the pool route only the grade goes, as in the source.
        if (Room.bDisplay && !Properties.bIsEnabled) continue;
        float Away = 0.f;
        Box->EncompassesPoint(Point, 0.f, &Away);
        const float Weight = 1.f - Away / Properties.BlendRadius;
        if (Weight <= 0.f) continue;
        for (FShare& Under : Mix) Under.Amount *= 1.f - Weight;
        const float Amount = Weight * (!Room.bDisplay ? 1.f : Scene == ESet::DisplayPoolNight ? .7f : 3.f);
        if (auto* Same = Mix.FindByPredicate([&Room](const FShare& Share) { return Share.Set == Room.Set; })) Same->Amount += Amount;
        else Mix.Add({Room.Set, Amount});
    }
    Mix.RemoveAll([](const FShare& Share) { return Share.Set == ESet::None || Share.Amount <= 0.f; });
    return Mix;
}

void UFrontRoomsRoomAmbient::Deinitialize()
{
    if (auto* World = GetWorld(); World && !Cubes.IsEmpty()) World->RemovePostProcessVolume(this);
    Exposure.Reset();
    Super::Deinitialize();
}

FPostProcessVolumeProperties UFrontRoomsRoomAmbient::GetProperties() const
{
    FPostProcessVolumeProperties Properties{};
    Properties.bIsEnabled = Scene != ESet::None;
    Properties.bIsUnbound = true;
    Properties.BlendWeight = 1.f;
    Properties.Settings = &Settings;
    return Properties;
}

void UFrontRoomsRoomAmbient::OverrideBlendableSettings(FSceneView& View, float Weight) const
{
    if (FrontRoomsTracedLight::IsLive())
    {
        static const IConsoleVariable* Rest = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Ambient.LitShare"));
        Weight *= Rest ? FMath::Clamp(Rest->GetFloat(), 0.f, 1.f) : 0.f;
    }
    if (Weight <= 0.f) return;
    // The picture in the water is taken from below it, but belongs to the eye above.
    const auto* Player = View.bIsSceneCapture ? GetWorld()->GetFirstPlayerController() : nullptr;
    const auto* Camera = Player ? Player->PlayerCameraManager.Get() : nullptr;
    for (const FShare& Share : At(Camera ? Camera->GetCameraLocation() : View.ViewLocation))
    {
        auto& Light = View.FinalPostProcessSettings.ContributingCubemaps.AddDefaulted_GetRef();
        Light.AmbientCubemap = Cubes[int32(Share.Set)];
        Light.AmbientCubemapTintMulScaleValue = FLinearColor::White * (Share.Amount * Weight);
    }
}
