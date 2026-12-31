#include "FrontRoomsPoolNicheScene.h"

#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsTracedLight.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontRoomsPoolNicheScene
{
    namespace
    {
        using FrontRoomsPoolRoute::FCell;
        using FrontRoomsPoolRoute::ToWorld;
        using frontrooms::migration::ModuleLamp;
        using frontrooms::migration::ZoneTheme;
        namespace Lamps = frontrooms::migration::lamps;
        namespace Pool = frontrooms::migration::pool;

        constexpr float Metre = 100.f;
        constexpr float HalfWall = .08f; // ModuleUnits.WallThickness / 2.
        constexpr float LightRadius = 16.f * Metre;
        constexpr float LightFade = 3.f * Metre;
        const FName LensEmission(TEXT("TitleLensEmission"));

        float GammaToLinear(float Channel)
        {
            return Channel <= .04045f ? Channel / 12.92f : FMath::Pow((Channel + .055f) / 1.055f, 2.4f);
        }

        FLinearColor ThrownLight(ZoneTheme Theme, Pool::LampKit Kit, FLinearColor Color, float Depth, float Power)
        {
            // FrontRoomsWaterSubmerged.Publish uses water crossed on the way to the tile and back up.
            const float AbsorptionScale = Theme == ZoneTheme::PoolDark ? 3.f : Theme == ZoneTheme::PoolLevel ? 4.f : 1.f;
            const float ThrownShare = Theme == ZoneTheme::PoolDark ? 2.5f :
                Theme == ZoneTheme::PoolClub && Kit != Pool::LampKit::Rig ? 0.f : 1.f;
            const float Path = (2.f * FMath::Max(Depth, .3f) + 1.f) * AbsorptionScale;
            const float Gain = Power * .25f * ThrownShare;
            return FLinearColor(GammaToLinear(Color.R) * FMath::Exp(-.29f * Path) * Gain,
                GammaToLinear(Color.G) * FMath::Exp(-.048f * Path) * Gain,
                GammaToLinear(Color.B) * FMath::Exp(-.006f * Path) * Gain);
        }

        struct FParts
        {
            UStaticMesh* Housing = nullptr;
            UStaticMesh* Lens = nullptr;
            UMaterialInterface* Material = nullptr;
            int32 LensSlot = INDEX_NONE;

            bool Load(bool bStep)
            {
                const TCHAR* Folder = bStep ? TEXT("NicheSmall") : TEXT("Niche");
                const FString Family = bStep ? TEXT("ZL_NICHE_S") : TEXT("ZL_NICHE");
                const FString LensName = Family + TEXT("_Lens");
                const FString HousingName = Family + TEXT("_Housing_L0");
                const FString MeshPath = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/%s/Models/%s/"),
                    Folder, *Family);
                const FString MaterialName = TEXT("M_TitleLens_") + LensName;
                const FString MaterialPath = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/TitleLenses/%s.%s"),
                    *MaterialName, *MaterialName);
                Lens = LoadObject<UStaticMesh>(nullptr, *(MeshPath + LensName + TEXT(".") + LensName));
                Housing = LoadObject<UStaticMesh>(nullptr, *(MeshPath + HousingName + TEXT(".") + HousingName));
                Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath);
                if (!Lens || !Housing || !Material) return false;
                const auto& Slots = Lens->GetStaticMaterials();
                const FName Slot(*LensName);
                LensSlot = Slots.IndexOfByPredicate([Slot](const FStaticMaterial& Entry)
                {
#if WITH_EDITORONLY_DATA
                    if (Entry.ImportedMaterialSlotName == Slot) return true;
#endif
                    return Entry.MaterialSlotName == Slot;
                });
                if (LensSlot == INDEX_NONE && Slots.Num() == 1) LensSlot = 0;
                return LensSlot != INDEX_NONE;
            }
        };

        template <typename T>
        T* MakePart(USceneComponent& Root, const FTransform& Transform)
        {
            auto* Owner = Root.GetOwner();
            auto* Part = NewObject<T>(Owner, NAME_None, RF_Transient);
            Owner->AddInstanceComponent(Part);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetupAttachment(&Root);
            Part->SetRelativeTransform(Transform);
            return Part;
        }

        UStaticMeshComponent* BuildMesh(USceneComponent& Root, UStaticMesh& Mesh, const FTransform& Transform)
        {
            auto* Part = MakePart<UStaticMeshComponent>(Root, Transform);
            Part->SetStaticMesh(&Mesh);
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->RegisterComponent();
            return Part;
        }

        void Destroy(USceneComponent* Part)
        {
            if (!Part) return;
            if (auto* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    }

    TArray<FPlacement> Plan(const FrontRoomsPoolRoute::FPlan& Source)
    {
        TMap<FIntPoint, const FCell*> Cells;
        Cells.Reserve(Source.Cells.Num());
        for (const auto& Cell : Source.Cells) Cells.Add(Cell.Coord, &Cell);

        TArray<FPlacement> Out;
        for (const auto& Room : Source.Rooms)
        {
            if (Room.LampKit != Pool::LampKit::Rig && Room.LampKit != Pool::LampKit::Niche) continue;
            const auto Tint = Room.LampKit == Pool::LampKit::Niche ?
                FLinearColor(1.f, .82f, .62f) : FLinearColor(.55f, .92f, 1.f);
            const bool bAlongX = Room.Width >= Room.Depth;
            int32 Salt = 16;
            for (int32 J = 0; J < Room.Depth; ++J)
            for (int32 I = 0; I < Room.Width; ++I)
            {
                const FIntPoint Coord = Room.Origin + FIntPoint(I, J);
                const auto* Cell = Cells.FindRef(Coord);
                if (!Cell || Cell->Room != Room.Index || Cell->Terrain.water != Pool::Water::Wade) continue;

                const auto& Ground = Cell->Terrain;
                const bool bStep = Ground.stairRisers > 0;
                const float Depth = bStep ? .35f : .7f;
                const float Ring = Ground.waterY - Depth;
                const float Floor = Ground.floorY - Ground.stairRisers * Ground.stairRise;
                if (Floor > Ring - .25f) continue;

                for (const int32 Side : {-1, 1})
                {
                    const int32 NextX = I + (bAlongX ? 0 : Side);
                    const int32 NextZ = J + (bAlongX ? Side : 0);
                    const bool bInside = NextX >= 0 && NextX < Room.Width && NextZ >= 0 && NextZ < Room.Depth;
                    const auto* Next = bInside ? Cells.FindRef(Room.Origin + FIntPoint(NextX, NextZ)) : nullptr;
                    if (Next && Next->Room == Room.Index && Next->Terrain.water == Pool::Water::Wade) continue;

                    const FVector Inward = bAlongX ? FVector(-Side, 0., 0.) : FVector(0., -Side, 0.);
                    const FVector Center = ToWorld(FVector((Coord.X + .5) * Pool::CellMeters, Ring,
                        (Coord.Y + .5) * Pool::CellMeters));
                    FPlacement& Placement = Out.AddDefaulted_GetRef();
                    Placement.Cell = Coord;
                    Placement.Room = Room.Index;
                    Placement.Salt = Salt++;
                    Placement.bStep = bStep;
                    Placement.Ring = Center - Inward * (Pool::CellMeters * .5f - (bInside ? 0.f : HalfWall)) * Metre;
                    Placement.Inward = Inward;
                    Placement.Source = Placement.Ring + Inward * (bStep ? 8.f : 12.f);
                    Placement.Aim = (Inward + FVector::DownVector * .22f).GetSafeNormal();
                    Placement.WaterHeight = Ground.waterY * Metre;
                    Placement.Power = 2.4f * (bStep ? .4f : 1.f);
                    Placement.Range = 10.f * (bStep ? .6f : 1.f);
                    Placement.Tint = Tint;
                    Placement.Thrown = ThrownLight(Room.Theme, Room.LampKit, Tint, Depth, Placement.Power);
                }
            }
        }
        return Out;
    }

    FState::~FState()
    {
        Reset();
    }

    bool FState::Build(USceneComponent& PoolPlanRoot, const FrontRoomsPoolRoute::FPlan& Source, int32 Tier)
    {
        Reset();
        if (!PoolPlanRoot.IsRegistered() || !PoolPlanRoot.GetOwner()) return false;

        const auto Placements = Plan(Source);
        FParts Full;
        FParts Step;
        if ((Placements.ContainsByPredicate([](const FPlacement& P) { return !P.bStep; }) && !Full.Load(false)) ||
            (Placements.ContainsByPredicate([](const FPlacement& P) { return P.bStep; }) && !Step.Load(true)))
        {
            UE_LOG(LogTemp, Error, TEXT("Scene 4's underwater lights require both imported P2-A niche kits and their native lens materials."));
            return false;
        }

        Fixtures.Reserve(Placements.Num());
        for (const FPlacement& Placement : Placements)
        {
            const FParts& Parts = Placement.bStep ? Step : Full;
            auto& Fixture = Fixtures.AddDefaulted_GetRef();
            Fixture.Placement = Placement;
            const FTransform Mount(FRotationMatrix::MakeFromXZ(Placement.Inward, FVector::UpVector).ToQuat(), Placement.Ring);
            Fixture.Housing = BuildMesh(PoolPlanRoot, *Parts.Housing, Mount);
            auto* Lens = BuildMesh(PoolPlanRoot, *Parts.Lens, Mount);
            Fixture.Lens = Lens;
            Fixture.LensDrive = Lens->CreateDynamicMaterialInstance(Parts.LensSlot, Parts.Material);
            if (!Fixture.LensDrive.IsValid())
            {
                Reset();
                return false;
            }
            auto* Light = MakePart<USpotLightComponent>(PoolPlanRoot, FTransform(Placement.Aim.Rotation(), Placement.Source));
            Fixture.Light = Light;
            Light->SetUseInverseSquaredFalloff(true);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            Light->SetInnerConeAngle(20.f);
            Light->SetOuterConeAngle(55.f);
            Light->SetAttenuationRadius(Placement.Range * Metre);
            Light->SetLightColor(Placement.Tint, false);
            Light->SetCastShadows(false); // Painted, they stay outside the source's shadow budget: its niches have nonzero salts.
            Light->SetIndirectLightingIntensity(0.f);
            Light->SetVolumetricScatteringIntensity(0.f);
            Light->SetIntensity(0.f);
            Light->RegisterComponent();

            const uint32 SeedX = static_cast<uint32>(Placement.Cell.X) * 8u + static_cast<uint32>(Placement.Salt);
            Fixture.Lamp = Lamps::Roll(Source.Seed, {std::bit_cast<int32>(SeedX), Placement.Cell.Y}, Tier, ModuleLamp::Steady);
        }
        Tick(0.f);
        return true;
    }

    void FState::Tick(float DeltaSeconds, TOptional<FVector> Listener)
    {
        const float Dt = FMath::IsFinite(DeltaSeconds) ? FMath::Max(0.f, DeltaSeconds) : 0.f;
        const bool bFlashingReduced = FrontRoomsProceduralLighting::GetReduceFlashing();
        const bool bTraced = FrontRoomsTracedLight::IsLive();
        for (auto& Fixture : Fixtures)
        {
            const float Level = Lamps::Advance(Fixture.Lamp, Dt, bFlashingReduced);
            const FPlacement& Placement = Fixture.Placement;
            if (auto* Lens = Fixture.LensDrive.Get())
                Lens->SetVectorParameterValue(LensEmission, Placement.Tint * (2.2f * FMath::Max(.04f, Level)));

            auto* Light = Fixture.Light.Get();
            const float Distance = Light && Listener ? static_cast<float>(FVector::Dist2D(Light->GetComponentLocation(), *Listener)) : 0.f;
            const float Fade = FMath::Clamp((LightRadius - FrontRoomsPanelLight::FadeDistance(Distance, bTraced)) / LightFade, 0.f, 1.f);
            const bool bLit = Light && Fade > 0.f && Level > .01f;
            const float Live = bLit ? Fade * Level : 0.f;
            if (Light)
            {
                Light->SetVisibility(bLit);
                FrontRoomsPanelLight::Trace(Light, bTraced);
                Light->SetIntensity(FrontRoomsPhotometry::CandelaPerUnityIntensity * Placement.Power * Live);
            }
            Fixture.ThrownRadiance = Placement.Thrown * Live;
        }
    }

    void FState::Reset()
    {
        for (const auto& Fixture : Fixtures)
        {
            Destroy(Fixture.Light.Get());
            Destroy(Fixture.Lens.Get());
            Destroy(Fixture.Housing.Get());
        }
        Fixtures.Reset();
    }
}
