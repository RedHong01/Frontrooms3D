#include "FrontRoomsPoolWallBoxScene.h"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsTracedLight.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"
#include "Components/LocalLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsPoolWallBoxScene
{
    namespace
    {
        constexpr TCHAR MeshFolder[] = TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/WallBox/Models/ZL_WALLBOX/");
        constexpr TCHAR DrivenLensPath[] = TEXT("/Game/FrontRooms/UnityImported/TitleLenses/M_TitleLens_ZL_WALLBOX_Lens.M_TitleLens_ZL_WALLBOX_Lens");
        const FName LensSlotName(TEXT("ZL_WALLBOX_Lens"));
        const FName LensEmission(TEXT("TitleLensEmission"));
        constexpr auto GlowPart = FrontRoomsLampSpecialMaterials::EPart::WallBoxGlow;

        FVector RoomAxes(const Source::Position& Position)
        {
            return FVector(Position[2], Position[0], Position[1]);
        }

        FLinearColor ColorOf(const Source::Color& Color)
        {
            return FLinearColor(Color[0], Color[1], Color[2]);
        }

        // Measured on the same neutral receiver in Unity URP and UE DX12. One fit preserves both 7:3 source lobes.
        using FrontRoomsPhotometry::CandelaPerUnityIntensity;

        UStaticMesh* LoadMesh(const TCHAR* Name)
        {
            const FString Path = FString::Printf(TEXT("%s%s.%s"), MeshFolder, Name, Name);
            return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        int32 LensSlot(const UStaticMesh& Mesh)
        {
            const auto& Materials = Mesh.GetStaticMaterials();
            const int32 SlotIndex = Materials.IndexOfByPredicate([](const FStaticMaterial& Material)
            {
#if WITH_EDITORONLY_DATA
                if (Material.ImportedMaterialSlotName == LensSlotName) return true;
#endif
                return Material.MaterialSlotName == LensSlotName;
            });
            return SlotIndex == INDEX_NONE && Materials.Num() == 1 ? 0 : SlotIndex;
        }

        template <typename T>
        T* MakePart(AActor& Owner, USceneComponent& Root, const FTransform& Transform)
        {
            auto* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Root);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetRelativeTransform(Transform);
            return Part;
        }

        UStaticMeshComponent* CreateMesh(AActor& Owner, USceneComponent& Root, UStaticMesh& Mesh, const FTransform& Transform)
        {
            auto* Part = MakePart<UStaticMeshComponent>(Owner, Root, Transform);
            Part->SetStaticMesh(&Mesh);
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            return Part;
        }

        USpotLightComponent* CreateSpot(AActor& Owner, USceneComponent& Root, const Source::Spotlight& Spot)
        {
            const auto Rotation = FRotationMatrix::MakeFromX(RoomAxes(Spot.aim)).ToQuat();
            auto* Light = MakePart<USpotLightComponent>(Owner, Root, FTransform(Rotation, RoomAxes(Spot.center) * 100.));
            Light->SetUseInverseSquaredFalloff(true);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            Light->SetOuterConeAngle(Spot.fullOuterConeDegrees * .5f);
            Light->SetInnerConeAngle(Spot.fullInnerConeDegrees * .5f);
            Light->SetAttenuationRadius(Spot.range * 100.f);
            Light->SetCastShadows(false); // Both source spots have nonzero salts.
            Light->SetIndirectLightingIntensity(0.f); // The second spot paints the ceiling bounce where the light is not traced.
            Light->SetVolumetricScatteringIntensity(0.f);
            Light->RegisterComponent();
            return Light;
        }

        void DestroyPart(USceneComponent* Part)
        {
            if (!Part) return;
            if (auto* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }

        float Gain(float Value)
        {
            return FMath::IsFinite(Value) ? FMath::Clamp(Value, 0.f, 1.f) : 0.f;
        }

        float ListenerFade(const USpotLightComponent& Light, TOptional<FVector> Listener, bool bTraced)
        {
            constexpr float LightRadiusCm = 1600.f;
            constexpr float FadeLengthCm = 300.f;
            const float Distance = Listener ? static_cast<float>(FVector::Dist2D(Light.GetComponentLocation(), Listener.GetValue())) : 0.f;
            return FMath::Clamp((LightRadiusCm - FrontRoomsPanelLight::FadeDistance(Distance, bTraced)) / FadeLengthCm, 0.f, 1.f);
        }

        FLinearColor UpdateSpot(FSpot& Fixture, const Source::Spotlight& Spot, const FDrive& Drive, float Seconds,
            TOptional<FVector> Listener, bool bTraced, bool bPainted)
        {
            Fixture.Output = Source::Advance(Fixture.Hid, Drive.ModeOverride.Get(Fixture.Mode), Gain(Drive.Mains), Seconds);
            const float Held = Gain(Drive.Held);

            const FLinearColor Tint = ColorOf(Fixture.Output.tint);
            if (auto* Light = Fixture.Light.Get())
            {
                const float Fade = bPainted && bTraced ? 0.f : Held * Gain(Drive.LightFade) * ListenerFade(*Light, Listener, bTraced);
                FrontRoomsPanelLight::Trace(Light, bTraced);
                const bool bOn = Fade > 0.f && Fixture.Output.level > .01f;
                Light->SetIntensity(bOn ? CandelaPerUnityIntensity * Spot.intensity * Fixture.Output.level * Fade : 0.f);
                // Preserve the authored sRGB value; UE decodes it when submitting the direct light.
                Light->SetLightColor(ColorOf(Source::LightColor) * Tint, false);
                Light->SetVisibility(bOn);
            }
            const FLinearColor DriveColor = ColorOf(Source::EmissionColor) * Tint * FMath::Max(.04f, Fixture.Output.level * Held);
            return FrontRoomsLampLens::LinearPropertyBlockEmission(DriveColor);
        }
    }

    FState::~FState()
    {
        Reset();
    }

    bool FState::Build(USceneComponent& RoomRoot, const Source::Room& Room, std::span<const Source::StandIn> StandIns,
        int32 Seed, int32 Tier, TFunctionRef<ModuleLamp(GridCoord)> ReadCellLamp, bool bPhone)
    {
        Reset();
        auto* Owner = RoomRoot.GetOwner();
        if (!Owner || !RoomRoot.IsRegistered() || Room.width <= 0 || Room.depth <= 0 ||
            !FMath::IsFinite(Room.baseY) || !FMath::IsFinite(Room.ceilingY)) return false;

        const auto Planned = Source::Plan(Room, StandIns, Seed);
        if (Planned.empty()) return true;
        auto* Housing = bPhone ? nullptr : LoadMesh(TEXT("ZL_WALLBOX_Housing_L0"));
        auto* Lens = LoadMesh(bPhone ? TEXT("ZL_WALLBOX_Phone") : TEXT("ZL_WALLBOX_Lens"));
        auto* Glow = FrontRoomsLampSpecialMaterials::LoadMesh(GlowPart);
        auto* LensMaterial = LoadObject<UMaterialInterface>(nullptr, DrivenLensPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
        auto* GlowMaterial = FrontRoomsLampSpecialMaterials::LoadMaterial(GlowPart);
        const int32 LensIndex = Lens ? LensSlot(*Lens) : INDEX_NONE;
        const int32 GlowIndex = Glow ? FrontRoomsLampSpecialMaterials::FindSlot(*Glow, GlowPart) : INDEX_NONE;
        if ((!bPhone && !Housing) || !LensMaterial || !GlowMaterial || LensIndex == INDEX_NONE || GlowIndex == INDEX_NONE)
        {
            UE_LOG(LogTemp, Error, TEXT("Scene 4 WallBox is missing the imported housing, lens or glow material slots."));
            return false;
        }

        Fixtures.Reserve(static_cast<int32>(Planned.size()));
        for (const auto& Placement : Planned)
        {
            auto& Fixture = Fixtures.AddDefaulted_GetRef();
            Fixture.Placement = Placement;
            const FQuat Rotation = FRotationMatrix::MakeFromXZ(RoomAxes(Placement.inward), FVector::UpVector).ToQuat();
            const FTransform Mount(Rotation, RoomAxes(Placement.mount) * 100.);
            if (Housing)
            {
                Fixture.Housing = CreateMesh(*Owner, RoomRoot, *Housing, Mount);
                Fixture.Housing->SetForcedLodModel(1); // Unity's map wall boxes keep the authored LOD0 at every distance.
                Fixture.Housing->RegisterComponent();
            }
            Fixture.Lens = CreateMesh(*Owner, RoomRoot, *Lens, Mount);
            Fixture.LensDrive = Fixture.Lens->CreateDynamicMaterialInstance(LensIndex, LensMaterial);
            Fixture.Lens->RegisterComponent();

            const FTransform Patch(Rotation, RoomAxes(Placement.glowCenter) * 100.,
                FVector(Placement.glowScaleXZ, Placement.glowScaleXZ, 1.));
            Fixture.Glow = CreateMesh(*Owner, RoomRoot, *Glow, Patch);
            Fixture.Glow->SetTranslucentSortPriority(-10);
            Fixture.GlowDrive = Fixture.Glow->CreateDynamicMaterialInstance(GlowIndex, GlowMaterial);
            Fixture.Glow->RegisterComponent();

            if (!Fixture.LensDrive.IsValid() || !Fixture.GlowDrive.IsValid())
            {
                Reset();
                return false;
            }

            // In Unity these fixtures are emitted by the chunk containing the room origin.
            using frontrooms::migration::MapGenerator;
            const ModuleLamp Authored = MapGenerator::ChunkOf(Placement.cell) == MapGenerator::ChunkOf(Room.origin)
                ? ReadCellLamp(Placement.cell) : ModuleLamp::Auto;
            Fixture.Up = {CreateSpot(*Owner, RoomRoot, Placement.up), Source::Lit(Placement.drift), {},
                Source::DefaultMode(Seed, Placement.cell, Placement.up.salt, Tier, Authored)};
            Fixture.Bounce = {CreateSpot(*Owner, RoomRoot, Placement.bounce), Source::Lit(Placement.drift), {},
                Source::DefaultMode(Seed, Placement.cell, Placement.bounce.salt, Tier, Authored)};
        }
        Tick(0.f, [](GridCoord) { return FDrive{}; });
        return true;
    }

    void FState::Tick(float Seconds, TFunctionRef<FDrive(GridCoord)> ReadDrive, TOptional<FVector> Listener)
    {
        if (!FMath::IsFinite(Seconds) || Seconds < 0.f) return;
        const bool bTraced = FrontRoomsTracedLight::IsLive();
        for (auto& Fixture : Fixtures)
        {
            const FDrive Drive = ReadDrive(Fixture.Placement.cell);
            const auto UpEmission = UpdateSpot(Fixture.Up, Fixture.Placement.up, Drive, Seconds, Listener, bTraced, false);
            const auto BounceEmission = UpdateSpot(Fixture.Bounce, Fixture.Placement.bounce, Drive, Seconds, Listener, bTraced, true);
            if (auto* Glow = Fixture.Glow.Get()) Glow->SetVisibility(!bTraced);
            // The two source fixtures share the lens. The up fixture owns the separate ceiling glow.
            if (auto* Material = Fixture.GlowDrive.Get())
                FrontRoomsLampSpecialMaterials::SetGlowDrive(*Material, GlowPart, UpEmission);
            if (auto* Material = Fixture.LensDrive.Get())
                Material->SetVectorParameterValue(LensEmission, BounceEmission);
        }
    }

    void FState::Reset()
    {
        for (const auto& Fixture : Fixtures)
        {
            DestroyPart(Fixture.Up.Light.Get());
            DestroyPart(Fixture.Bounce.Light.Get());
            DestroyPart(Fixture.Glow.Get());
            DestroyPart(Fixture.Lens.Get());
            DestroyPart(Fixture.Housing.Get());
        }
        Fixtures.Reset();
    }
}

