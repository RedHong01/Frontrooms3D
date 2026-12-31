#pragma once

#include "CoreMinimal.h"

class AActor;
class ULightComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class USpotLightComponent;
class UStaticMesh;
class UWorld;

/**
 * The square ceiling lamps (kit L11). A cell hangs two of them, and they are one lamp for the game: one state, one light, one entry in
 * every budget and table.
 *
 * Traced, each lens sends its half of the light. Painted, one shadowed spot sends it all, and its light function shapes what arrives
 * into the source's fitted light of two lenses (FrontRoomsPairLight.hlsl). What a spot's cone cannot reach, the strip of wall below the
 * ceiling, comes with the painted ambient (FrontRoomsPairStrip).
 */
namespace FrontRoomsSquareLamps
{
    /** The two lenses hang this far either side of the lamp, along the map's north. */
    inline constexpr double HalfOffsetCm = 60.0;

    /** Rooms that place the long lamp's lens hang the pair's centre, and its light, this much further north, on the ceiling's tiles. */
    inline constexpr double FromTrofferCm = -30.0;

    /** Half the box around both lenses, east and north. The tile between them gives no light, so the haze takes the lenses' own area. */
    inline const FVector2D PairHalfCm(25.5, HalfOffsetCm + 26.2);
    inline constexpr float LensAreaM2 = 2.f * .510f * .524f;

    /** Each lens carries its own dust, over this half size. */
    inline const FVector2D DustHalfMetres(.27, .27);

    /** The cone of every ceiling spot. A painted pair's is even to its edge, and the light function fades the light there. */
    inline constexpr float InnerDegrees = 48.f;
    inline constexpr float OuterDegrees = 81.f;
    inline constexpr float PairInnerDegrees = 80.9f;

    /** A light function can only darken. The spot under a painted pair burns this much brighter, for the places two lenses light better. */
    inline constexpr float Headroom = 1.5f;

    /** What the soft cone and a lens send out, as shares of a half sphere lit evenly at the same candela. The lens falls as cos^1.5. */
    inline constexpr float ConeFlux = .50177f;
    inline constexpr float LensFlux = .4f;

    /** On-axis candela of both lenses together against the one spot, for the same light in the room. */
    inline constexpr float TracedGain = ConeFlux / LensFlux;

    /** Fog reads no light function and would see the raw spot. This share leaves it the plain spot's light. */
    float FogShare();

    /** Panes and covers read no light function either. A pair's spot leaves them out, or they would glow in its raw light near the ceiling. */
    void SetCone(USpotLightComponent& Light, bool bPair);

    /** What a shader needs to draw the pair: half offset, headroom, lift from the light to the lenses, height of the strip below them. */
    inline const FLinearColor FunctionPair(.6f, Headroom, .06f, 1.f);
    inline const FName FunctionParameter(TEXT("LampPair"));

    /** Has a light function draw the pair, or one lamp. A function that was baked without the parameter goes on drawing one. */
    void SetFunction(UMaterialInstanceDynamic& Function, bool bPair);

    /**
     * True while the light's own function draws the pair. Only then may its spot be evened and brightened. The lowest shadow quality draws
     * no light functions, so a pair is one plain spot there.
     */
    bool DrawsPair(const ULightComponent& Light);

    /** What a painted lamp's spot burns against the lamp's own light. */
    float CandelaShare(const ULightComponent& Light);

    /** For a spot whose function is bound: hangs the pair on it. MatchCone, before each new intensity, follows the shadow quality. */
    void BindPair(USpotLightComponent& Light);
    void MatchCone(USpotLightComponent& Light);

    /**
     * The light function's value for a pair. ToLight runs from the lit point to the lamp's light and Normal is the surface's, both in the
     * source's axes (east, up, north) and metres.
     */
    float Share(const FVector3f& ToLight, const FVector3f& Normal);

    /** What the pair adds in the strip below the ceiling, for one candela, before the walls between. The light function leaves it out. */
    float Strip(const FVector3f& ToLight, const FVector3f& Normal, float RangeMetres);

    /** Light on something without a surface, as the engine's light volume holds it: the sum over the lamps, and how far it pulls to one side. */
    struct FReach
    {
        FLinearColor Sum = FLinearColor::Transparent;
        FVector Pull = FVector::ZeroVector;
    };

    /**
     * What the painted pairs send to a point in the air. Dust is lit from the engine's light volume, and the pairs stay out of that together
     * with the panes. Walls stop them; Through, the door that sheds the dust, does not.
     */
    FReach PaintedLight(const UWorld& World, const FVector& At, const AActor* Through);

    struct FKit
    {
        UStaticMesh* Lens = nullptr;
        UStaticMesh* HousingNear = nullptr;
        UStaticMesh* HousingFar = nullptr;
        UStaticMesh* Soil = nullptr;
        UMaterialInterface* LensMaterial = nullptr;
        UMaterialInterface* SoilMaterial = nullptr;

        bool IsComplete() const { return Lens && HousingNear && HousingFar && Soil && LensMaterial && SoilMaterial; }
    };
    FKit LoadKit();

    /** FrontRooms.Lamps.Square, while the whole kit is there. Off, every cell hangs the long lamp again. */
    bool Enabled();

    /** How much of a traced pair's light bounces. With all of it the ceilings come out brighter than the source's. */
    float TracedBounce();

    /**
     * Pairs double the lights over a room and halve each. Lumen's surface cache would drop the weakest of them, and MegaLights cap more
     * of their samples.
     */
    void ApplyRenderLimits(bool bPairs);

#if WITH_EDITOR
    /** FSquarePair, the same functions for the materials. */
    extern const TCHAR* const ShaderText;
#endif

#if WITH_DEV_AUTOMATION_TESTS
    /** Holds a test to one of the two lamps for as long as it lives. */
    struct FForTest : FNoncopyable
    {
        explicit FForTest(bool bSquare);
        ~FForTest();

    private:
        int32 Before;
    };
#endif
}
