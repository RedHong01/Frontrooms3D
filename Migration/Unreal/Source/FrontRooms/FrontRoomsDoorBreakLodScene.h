#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsDoorBreakLodDraw.h"

class USceneComponent;
class UWorld;

namespace FrontRoomsDoorBreakLod
{
    struct FImportedGroup
    {
        FGuid SourceGuid;
        FVector LocalReferenceCm = FVector::ZeroVector;
        Rules::Group Selection;
    };

    TOptional<FImportedGroup> FindIntactLeafGroup(const UStaticMesh& Mesh);

    struct FCameraView
    {
        FVector EyeCm = FVector::ZeroVector;
        float VerticalTan = 0.f;
        float LodBias = 1.f;
    };

    bool ReadPlayerView(UWorld& World, float LodBias, FCameraView& Out);

    struct FLeafParts
    {
        FString BodyFamily;
        FString CassetteFamily;
        FString Stage;
        UStaticMeshComponent* Body = nullptr;
        UStaticMeshComponent* Cassette = nullptr;
        UStaticMeshComponent* StageArmor = nullptr;
        UStaticMeshComponent* WindowArmor = nullptr;
        UStaticMeshComponent* Leak = nullptr;
        bool bWard = false;
        bool bHandheld = false;
    };

    // Stock resolves the already applied stage's exact authored surface by
    // material slot. Fade resolves its matching complementary-clip package.
    using FResolveMaterial = TFunctionRef<FMaterialPair(UStaticMeshComponent&, const UStaticMesh&, int32)>;
    FMaterialPair ResolvePreparedMaterial(UStaticMeshComponent& Source, const UStaticMesh& Tier, int32 Slot);
    using FDriveMaterial = TFunctionRef<void(UMaterialInterface&, UMaterialInstanceDynamic&)>;

    class FScene
    {
    public:
        FScene() = default;
        ~FScene();
        FScene(const FScene&) = delete;
        FScene& operator=(const FScene&) = delete;

        bool BindLeaf(USceneComponent& IntactAnchor, const FImportedGroup& Group,
            const FLeafParts& Parts, FResolveMaterial Resolve);
        void Tick(const FCameraView& Camera, float GameSeconds, FDriveMaterial Drive);
        void ResetLeaf();
        bool WasBodyRecentlyRendered() const;

    private:
        struct FPart
        {
            TWeakObjectPtr<UStaticMeshComponent> Source;
            FLeafDrawPair Draw;
        };

        bool BindPart(FPart& Part, UStaticMeshComponent& Source, const FString& Family,
            const FString& Stem, uint8 Tiers, bool bUnversioned, FResolveMaterial Resolve);
        void Present(FPart& Part, const Rules::LodDraws& Draws, FDriveMaterial Drive);

        TWeakObjectPtr<USceneComponent> LeafAnchor;
        FImportedGroup LeafGroup;
        Rules::Leaf LeafClock;
        FPart LeafParts[static_cast<int32>(Rules::LeafPart::Count)];
        bool bLeafHandheld = false;
        bool bWard = false;
    };
}
