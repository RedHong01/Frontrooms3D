#include "FrontRoomsPoolPlanarRoute.h"

#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsTracedLight.h"

#include "Components/MeshComponent.h"
#include "DynamicRHI.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "MaterialShared.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHI.h"
#include "SceneInterface.h"
#include "UObject/Package.h"
#include "../../../UnrealCore/FrontRoomsPoolRingRuntime.hpp"

namespace FrontRoomsPoolPlanarRoute
{
    namespace
    {
        namespace Water = FrontRoomsPoolRouteWater;
        using FrontRoomsPoolPlanarCapture::Tier;
        using frontrooms::migration::pool_rings::WaterBody;
        constexpr double Metre = 100.;
        constexpr double RayReach = 40. * Metre;

        Tier ActiveTier()
        {
            // Traced reflections show the whole pool in the water, so it needs no second picture.
            if (FrontRoomsTracedLight::IsLive()) return Tier::Probe;
            const auto* Quality = UGameUserSettings::GetGameUserSettings();
            const int32 Overall = Quality ? Quality->GetOverallScalabilityLevel() : INDEX_NONE;
            const int32 Detail = Overall >= 0 ? Overall : Quality ? Quality->GetReflectionQuality() : 0;
            return Detail >= 3 ? Tier::Ultra : Detail == 2 ? Tier::High : Tier::Probe;
        }

        double Ray(const UWorld& World, const FCollisionQueryParams& Query, FVector Origin, FVector Direction)
        {
            FHitResult Hit;
            return World.LineTraceSingleByChannel(Hit, Origin, Origin + Direction * RayReach, ECC_Visibility, Query)
                ? Hit.Distance : -1.;
        }

        double Gap(const UWorld& World, const FCollisionQueryParams& Query, FVector Eye, FVector Axis, double Half)
        {
            double Sum = 0.;
            int32 Count = 0;
            for (const FVector Direction : {Axis, -Axis})
            {
                const double Distance = Ray(World, Query, Eye, Direction);
                if (Distance < 0.) continue;
                Sum += FMath::Max(0., Distance - Half);
                ++Count;
            }
            return Count > 0 ? FMath::Min(Sum / Count, 30. * Metre) : 0.;
        }

        double DistrictRendererTop(const AActor& Route, double WaterZ)
        {
            double Highest = WaterZ + 2.9 * Metre;
            TInlineComponentArray<UMeshComponent*> Draws;
            Route.GetComponents(Draws, true);
            for (const auto* Draw : Draws)
                if (Draw->IsRegistered()) Highest = FMath::Max(Highest, Draw->Bounds.GetBox().Max.Z);
            return Highest;
        }

        FrontRoomsPoolPlanarCapture::FWaterSheet BuildSheet(const AFrontRoomsPoolRouteWorld& Owner,
            const FCollisionQueryParams& Query, const WaterBody& Body, TOptional<double>& DistrictTop)
        {
            const double Height = Body.surfaceY * Metre;
            const FBox Bounds(FVector(Body.minZ * Metre, Body.minX * Metre, Height),
                FVector(Body.maxZ * Metre, Body.maxX * Metre, Height));
            const FVector C = Bounds.GetCenter(), Half = Bounds.GetExtent();
            const UWorld& World = *Owner.GetWorld();

            // FrontRoomsStructuresWater.Body: room top is the highest of five upward collider hits.
            double Ceiling = -1.;
            const FVector Start = C + FVector(0., 0., .05 * Metre);
            for (const FVector Offset : {FVector::ZeroVector, FVector(Half.X * .5, 0., 0.),
                 FVector(-Half.X * .5, 0., 0.), FVector(0., Half.Y * .5, 0.), FVector(0., -Half.Y * .5, 0.)})
            {
                const double Hit = Ray(World, Query, Start + Offset, FVector::UpVector);
                if (Hit >= 0.) Ceiling = FMath::Max(Ceiling, Hit + .05 * Metre);
            }
            if (Ceiling < 0.)
            {
                if (!DistrictTop.IsSet()) DistrictTop = DistrictRendererTop(Owner, Height);
                Ceiling = FMath::Clamp(DistrictTop.GetValue() - Height, 2.4 * Metre, 40. * Metre);
            }

            const FVector Eye = C + FVector(0., 0., 1.2 * Metre);
            const double North = Gap(World, Query, Eye, FVector::ForwardVector, Half.X);
            const double East = Gap(World, Query, Eye, FVector::RightVector, Half.Y);
            const FBox Room(Bounds.Min - FVector(North, East, 0.),
                Bounds.Max + FVector(North, East, FMath::Max(Ceiling, .1 * Metre)));
            return {Bounds, Room, Height, true};
        }
    }

    FState::~FState() = default;

    static bool IsRenderableScene4(const UWorld* World)
    {
        return World && World->IsGameWorld() && FApp::CanEverRender() && !GUsingNullRHI &&
            World->Scene && UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) ==
                TEXT("/Game/FrontRooms/PoolRoute/Scene4_Live");
    }

    bool SupportsScene4Reflections(const UWorld* World)
    {
        return PLATFORM_WINDOWS && IsRenderableScene4(World) && GDynamicRHI &&
            RHIGetInterfaceType() == ERHIInterfaceType::D3D12 && World->Scene->GetShaderPlatform() == SP_PCD3D_SM6;
    }

    bool FState::Requested(const UWorld* World)
    {
        static const bool bProbeOnly = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPoolProbeOnly"));
        static const bool bOptIn = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPoolPlanarReflection"));
        return !bProbeOnly && (SupportsScene4Reflections(World) ||
            (PLATFORM_DESKTOP && bOptIn && IsRenderableScene4(World) && World->GetFeatureLevel() >= ERHIFeatureLevel::SM5));
    }

    bool FState::Prepare(AFrontRoomsPoolRouteWorld& Owner, Water::FRingFrame& Ripples, FString& Error)
    {
        Error.Reset();
        Blank.Reset(LoadObject<UTexture2D>(nullptr, TEXT("/Game/FrontRooms/PoolRoute/Materials/T_RouteWaterRingFrame.T_RouteWaterRingFrame"),
            nullptr, LOAD_NoWarn | LOAD_Quiet));
        if (!Blank.IsValid())
        {
            Error = TEXT("missing water frame texture");
            return false;
        }

        const EShaderPlatform Platform = Owner.GetWorld()->Scene->GetShaderPlatform();
        for (const auto Kind : {Water::EKind::Level, Water::EKind::Club, Water::EKind::Dark})
        {
            auto* Base = FrontRoomsSurfaceBinding::PrepareForDraw(Water::LoadPlanarSurface(Kind));
            const auto* Resource = Base ? Base->GetMaterialResource(Platform) : nullptr;
            if (!Resource || !Resource->GetGameThreadShaderMap() || !Resource->IsGameThreadShaderMapComplete())
            {
                Error = FString::Printf(TEXT("missing or incomplete SM6 water shader for zone %d"), static_cast<int32>(Kind));
                return false;
            }
            auto* Surface = Ripples.Bind(*Base, Owner);
            if (!Surface || !Material.Bind(*Surface, *Blank.Get()))
            {
                Error = TEXT("could not bind water frame textures");
                return false;
            }
            Surfaces[static_cast<uint8>(Kind)].Reset(Surface);
        }
        return true;
    }

    UMaterialInterface* FState::Surface(Water::EKind Kind) const
    {
        return Surfaces[static_cast<uint8>(Kind)].Get();
    }

    void FState::Update(AFrontRoomsPoolRouteWorld& Owner, const APlayerController* Player,
        const frontrooms::migration::pool_rings::RouteState& Rings, UPrimitiveComponent& Receiver)
    {
        if (!Player || !Player->GetPawn())
        {
            Capture.Reset();
            Material.Update({}, {});
            return;
        }

        const Tier Quality = ActiveTier();
        if (Quality != Tier::Probe && SelectionVersion != Rings.WaterSelectionVersion())
        {
            SelectionVersion = Rings.WaterSelectionVersion();
            Sheets.Reset();
            TOptional<double> DistrictTop;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsPlanarRoom), true, Player->GetPawn());
            Query.bIgnoreTouches = true;
            Query.bFindInitialOverlaps = false;
            Query.AddIgnoredComponent(&Receiver);
            for (const auto& Body : Rings.SelectedBodies())
                Sheets.Add(BuildSheet(Owner, Query, Body, DistrictTop));
        }

        UPrimitiveComponent* Hidden[] = {&Receiver};
        Capture.Update(Owner, *Player, Quality, Sheets, Hidden);
        if (!Material.Update(Capture.Planes(), Sheets))
        {
            // Do not leave the previous mirror visible after an atlas failure.
            Capture.Reset();
            Material.Reset();
            for (const auto& Surface : Surfaces)
                if (Surface.IsValid()) Material.Bind(*Surface.Get(), *Blank.Get());
        }
    }
}
