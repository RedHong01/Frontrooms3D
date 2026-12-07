#include "FrontRoomsDoorBreakLodScene.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "FrontRoomsOfficeKitLod.h"
#include "Materials/Material.h"
#include "Misc/Paths.h"
#include "SceneView.h"

namespace FrontRoomsDoorBreakLod
{
    namespace
    {
        constexpr uint8 AllMeshes = (1u << Rules::Tiers) - 1;
        constexpr uint8 MidMesh = 1u << 1;
        constexpr uint8 NearMeshes = 3;
        constexpr uint8 FarMesh = 4;

        Rules::View Project(const USceneComponent& Anchor, const FImportedGroup& Group, const FCameraView& Camera)
        {
            const auto& Transform = Anchor.GetComponentTransform();
            const FVector Center = Transform.TransformPosition(Group.LocalReferenceCm);
            return {static_cast<float>(FVector::Distance(Center, Camera.EyeCm) / 100.0),
                Camera.VerticalTan, Camera.LodBias, static_cast<float>(Transform.GetScale3D().GetAbsMax())};
        }
    }

    TOptional<FImportedGroup> FindIntactLeafGroup(const UStaticMesh& Mesh)
    {
        struct FSource
        {
            const TCHAR* Kit;
            const TCHAR* Guid;
            double X;
            double Y;
            float Size;
            std::array<float, Rules::Tiers> Thresholds;
        };
        constexpr double StandardHeight = 1.0549999475479126;
        constexpr double OffsetX = .00040480028837919235;
        constexpr float StandardSize = 2.0803000926971436f;
        constexpr std::array Standard = {.332832843065262f, .110944278538227f, 0.f};
        // Direct Unity 6000.6.3f1 intact-kit measurements at pin 58356626.
        constexpr FSource Sources[] = {
            {TEXT("Kit_DoorLeaf_Veneer_DA"), TEXT("26a58570710e940baba1b01528f5e8c3"), 0., StandardHeight, StandardSize, Standard},
            {TEXT("Kit_DoorLeaf_Veneer_Oak_DA"), TEXT("2888babafbb7840c9b796c4650fc34a0"), 0., StandardHeight, StandardSize, Standard},
            {TEXT("Kit_DoorLeaf_SteelLouvre_DA"), TEXT("b0022d434d32c46719613dd63e74faa9"), OffsetX, StandardHeight, StandardSize, Standard},
            {TEXT("Kit_DoorLeaf_SteelLouvreLocked_DA"), TEXT("dd974c51b4db54ad88082fe601befd97"), OffsetX, StandardHeight, StandardSize, Standard},
            {TEXT("Kit_DoorLeaf_Ward_DA"), TEXT("06de59d1d58bb4c72b4f0a06035cb0f2"), OffsetX, StandardHeight, StandardSize, Standard},
            {TEXT("Kit_DoorLeaf_ReceptionTall_DA"), TEXT("6531dfe0346a741a78360453526cc4ca"), OffsetX, 1.2249999046325684,
                2.420300006866455f, {.387230336666107f, .129076778888702f, 0.f}},
            {TEXT("Kit_DoorLeaf_ReceptionTallP_DA"), TEXT("187c727a5a5f74d4a86d344990304dd0"), -OffsetX, 1.2249999046325684,
                2.420300006866455f, {.3872303366661072f, .1290767788887024f, 0.f}},
        };
        const FString Kit = FPaths::GetCleanFilename(FPaths::GetPath(Mesh.GetOutermost()->GetName()));
        for (const auto& Source : Sources)
        {
            if (Kit != Source.Kit) continue;
            FImportedGroup Group;
            FGuid::ParseExact(Source.Guid, EGuidFormats::Digits, Group.SourceGuid);
            Group.LocalReferenceCm = FVector(.5001000165939331, Source.X, Source.Y) * 100.;
            Group.Selection = Rules::BuildGroup(Source.Size, Source.Thresholds);
            return Group;
        }
        return {};
    }

    bool ReadPlayerView(UWorld& World, float LodBias, FCameraView& Out)
    {
        const auto* Controller = World.GetFirstPlayerController();
        const auto* Player = Controller ? Controller->GetLocalPlayer() : nullptr;
        auto* Viewport = Player && Player->ViewportClient ? Player->ViewportClient->Viewport : nullptr;
        FSceneViewProjectionData Projection;
        if (!Viewport || !Player->GetProjectionData(Viewport, Projection) || !Projection.IsPerspectiveProjection())
            return false;
        const auto VerticalInvTan = Projection.ProjectionMatrix.M[1][1];
        if (!FMath::IsFinite(VerticalInvTan) || VerticalInvTan <= 0 || !FMath::IsFinite(LodBias) || LodBias <= 0)
            return false;
        Out = {Projection.ViewOrigin, static_cast<float>(1.0 / VerticalInvTan), LodBias};
        return true;
    }

    FMaterialPair ResolvePreparedMaterial(UStaticMeshComponent& Source, const UStaticMesh& Tier, int32 Slot)
    {
        const auto& Material = Tier.GetStaticMaterials()[Slot];
        auto* Stock = Material.MaterialInterface.Get();
        const UStaticMesh* Original = Source.GetStaticMesh();
        const FName OriginalMaterial = Stock ? Stock->GetFName() : NAME_None;
        if (Original)
        {
            int32 SourceSlot = Source.GetMaterialIndex(Material.MaterialSlotName);
            if (SourceSlot == INDEX_NONE && !OriginalMaterial.IsNone())
                SourceSlot = Original->GetStaticMaterials().IndexOfByPredicate([&](const FStaticMaterial& Other)
                {
                    return Other.MaterialInterface && Other.MaterialInterface->GetFName() == OriginalMaterial;
                });
            if (Source.OverrideMaterials.IsValidIndex(SourceSlot) && Source.OverrideMaterials[SourceSlot])
                Stock = Source.OverrideMaterials[SourceSlot].Get();
        }
        auto* Parent = Stock ? Stock->GetMaterial() : nullptr;
        auto* Fade = Parent ? Cast<UMaterialInterface>(FrontRoomsOfficeKitLod::FadeMaterialPath(*Parent).TryLoad()) : nullptr;
        if (Fade)
        {
            const auto Blend = Stock->GetBlendMode();
            const auto Expected = IsTranslucentBlendMode(Blend) ? Blend : BLEND_Masked;
            float Default = 0.f;
            if (Fade->GetBlendMode() != Expected ||
                !Fade->GetScalarParameterValue(FMaterialParameterInfo(FrontRoomsOfficeKitLod::FadeProgress), Default) ||
                !Fade->GetScalarParameterValue(FMaterialParameterInfo(FrontRoomsOfficeKitLod::FadeIncoming), Default)) Fade = nullptr;
        }
        return {TStrongObjectPtr<UMaterialInterface>(Stock), TStrongObjectPtr<UMaterialInterface>(Fade)};
    }

    FScene::~FScene()
    {
        ResetLeaf();
    }

    bool FScene::BindPart(FPart& Part, UStaticMeshComponent& Source, const FString& Family,
        const FString& Stem, uint8 Tiers, bool bUnversioned, FResolveMaterial Resolve)
    {
        TArray<FTier> Resolved;
        Resolved.SetNum(Rules::Tiers);
        for (int32 Tier = 0; Tier < Rules::Tiers; ++Tier)
        {
            if (!(Tiers & (1u << Tier))) continue;
            auto* Mesh = bUnversioned ? Source.GetStaticMesh().Get() : FindPart(Family, Stem, Tier);
            if (!Mesh) return false;
            auto& Representation = Resolved[Tier];
            Representation.Mesh.Reset(Mesh);
            const int32 SlotCount = Mesh->GetStaticMaterials().Num();
            for (int32 Slot = 0; Slot < SlotCount; ++Slot)
            {
                auto Material = Resolve(Source, *Mesh, Slot);
                if (!Material.Stock.IsValid() || !Material.Fade.IsValid())
                {
                    UE_LOG(LogTemp, Verbose, TEXT("Door leaf keeps the original draw; no validated fade for %s slot %d (%s)."),
                        *Mesh->GetName(), Slot, *GetNameSafe(Material.Stock.Get()));
                    return false;
                }
                Representation.Materials.Add(MoveTemp(Material));
            }
        }
        if (!Part.Draw.Attach(Source, MoveTemp(Resolved))) return false;
        Part.Source = &Source;
        return true;
    }

    bool FScene::BindLeaf(USceneComponent& IntactAnchor, const FImportedGroup& Group,
        const FLeafParts& Parts, FResolveMaterial Resolve)
    {
        ResetLeaf();
        if (!Parts.Body || !Parts.Cassette || Group.Selection.sizeMetres <= 0.f) return false;

        const uint8 BodyTiers = Parts.bHandheld ? MidMesh | FarMesh : AllMeshes;
        const uint8 WardTiers = Parts.bHandheld ? MidMesh : NearMeshes;
        const auto Bind = [&](Rules::LeafPart Kind, UStaticMeshComponent* Source, const FString& Family,
            const FString& Stem, uint8 Mask, bool bUnversioned = false)
        {
            return !Source || BindPart(LeafParts[static_cast<int32>(Kind)], *Source, Family, Stem, Mask,
                bUnversioned, Resolve);
        };
        if (!Bind(Rules::LeafPart::Body, Parts.Body, Parts.BodyFamily, TEXT("body"), BodyTiers) ||
            !Bind(Rules::LeafPart::Cassette, Parts.Cassette, Parts.CassetteFamily, TEXT("cas_") + Parts.Stage, BodyTiers) ||
            (Parts.bWard && !Bind(Rules::LeafPart::StageArmor, Parts.StageArmor, Parts.CassetteFamily,
                TEXT("armor_") + Parts.Stage, WardTiers)) ||
            (Parts.bWard && !Bind(Rules::LeafPart::WindowArmor, Parts.WindowArmor, Parts.BodyFamily,
                TEXT("armor_win"), FarMesh)) ||
            !Bind(Rules::LeafPart::Leak, Parts.Leak, Parts.CassetteFamily, {}, 1u, true))
        {
            ResetLeaf();
            return false;
        }
        LeafAnchor = &IntactAnchor;
        LeafGroup = Group;
        bLeafHandheld = Parts.bHandheld;
        bWard = Parts.bWard;
        return true;
    }

    void FScene::Present(FPart& Part, const Rules::LodDraws& Draws, FDriveMaterial Drive)
    {
        if (Part.Source.IsValid()) Part.Draw.Present(Draws, Drive);
    }

    void FScene::Tick(const FCameraView& Camera, float GameSeconds, FDriveMaterial Drive)
    {
        if (const auto* Anchor = LeafAnchor.Get())
        {
            const auto View = Project(*Anchor, LeafGroup, Camera);
            const auto Selection = LeafClock.Update(LeafGroup.Selection, View, GameSeconds, true);
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(LeafParts); ++Index)
            {
                auto& Part = LeafParts[Index];
                Present(Part, Rules::PartDraws(Selection, static_cast<Rules::LeafPart>(Index), bLeafHandheld,
                    bWard, Part.Draw.TierMask()), Drive);
            }
        }
    }

    void FScene::ResetLeaf()
    {
        for (auto& Part : LeafParts)
        {
            Part.Draw.Reset();
            Part.Source.Reset();
        }
        LeafAnchor.Reset();
        LeafClock.Reset();
    }

    bool FScene::WasBodyRecentlyRendered() const
    {
        return LeafParts[static_cast<int32>(Rules::LeafPart::Body)].Draw.WasRecentlyRendered();
    }
}
