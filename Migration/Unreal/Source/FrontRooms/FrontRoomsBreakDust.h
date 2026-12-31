#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsBreakDust.generated.h"

class UDecalComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;
class UTexture2D;

// Draws what a broken door or window sheds. The rules that move things are engine-free (FrontRoomsDoorBreakDust.hpp and
// FrontRoomsGlassBits.hpp); this only shows them. Grains, crumbs and glass are ordinary opaque surfaces, so every lamp, shadow
// and bounce of both light tiers reaches them. Each layer is one baked mesh of many small bodies, and a small texture that is
// written only while something moves says where they are.
UCLASS(NotBlueprintable)
class UFrontRoomsBreakDust : public USceneComponent
{
    GENERATED_BODY()

public:
    enum class ELayer : uint8 { Grains, Crumbs, Slivers, Glass, Haze, Count };

    // One body, in centimetres of this component's frame. FrontRoomsBreakDust.ush reads the same four rows.
    //   grains            centre, diameter       velocity, own number     colour, -             -
    //   crumbs to glass   centre, length X       rotation xyz, length Y   colour, length Z      velocity, roughness
    //   haze              centre, size           velocity, roll           colour, dust depth    erosion, shown, picture, aspect
    struct FBody
    {
        FVector4f A, B, C, D;
    };

    static constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/BreakDust/");
    static constexpr int32 RowBodies = 64, BodyTexels = 4;

    static bool IsWanted();
    // Phones and the low effects level draw the first part of the same lists.
    static bool IsSmallDevice();
    static int32 Capacity(ELayer Layer);
    static const TCHAR* MeshName(ELayer Layer);
    static void ListAssets(TArray<FSoftObjectPath>& Paths);

    void Show(ELayer Layer, TConstArrayView<FBody> Bodies);
    // Shows or hides everything after FrontRooms.BreakDust has changed.
    void Reveal();
    // Nothing is in the air any more: grains and haze give their memory back, what lies on the floor stays.
    void Rest();
    // Density is in rows along X; Area is where it lies on the floor.
    void ShowFloor(TConstArrayView<float> Density, FIntPoint Size, const FBox2D& Area, FLinearColor Colour, bool bHardFloor);
#if WITH_DEV_AUTOMATION_TESTS
    TConstArrayView<FBody> ShownForTest(ELayer Layer) const { return Kept[static_cast<int32>(Layer)]; }
#endif

protected:
    void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
    UPROPERTY(Transient)
    TArray<TObjectPtr<UStaticMeshComponent>> Meshes;
    UPROPERTY(Transient)
    TArray<TObjectPtr<UTexture2D>> Bodies;
    UPROPERTY(Transient)
    TObjectPtr<UDecalComponent> Floor;
    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> FloorDensity;
    int32 Shown[static_cast<int32>(ELayer::Count)]{};
    FrontRoomsSquareLamps::FReach PaintedLamps;
#if WITH_DEV_AUTOMATION_TESTS
    TArray<FBody> Kept[static_cast<int32>(ELayer::Count)];
#endif

    void LightHaze(UMaterialInstanceDynamic& Surface, TConstArrayView<FBody> Wisps, bool bFirst);
    UStaticMeshComponent* Layer(ELayer Which);
    void Drop(ELayer Which);
};

#if WITH_EDITOR
namespace FrontRoomsBreakDustAssets
{
    bool Generate();
}
#endif
