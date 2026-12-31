#pragma once

#include "CoreMinimal.h"
#include "RHIFwd.h"
#include "SceneViewExtension.h"
#include "Templates/Atomic.h"

class UTexture;
class UTexture2D;
class UTexture2DArray;
class UWorld;

namespace FrontRoomsAirRenderer
{
    // One 3 m square of the map as FrontRoomsWarnSurface.usf reads it. Places of the look are world metres with the axes east, up,
    // north = Unreal's (Y, Z, X) / 100; a cell is (east, north), counted from the map's corner.
    struct FWarnSquare
    {
        float Number = 40.f;                 // metres from the pursuer as far as the square has turned; 40 the real place
        float Turn = 0.f;                    // the wall arrow's turn
        uint32 Arrow = 0;                    // from, to, blend, message << 2 | direction, a byte each
        uint32 Sides = 0;                    // 0-7 two bits a side (+x, -x, +z, -z), 8-11 open, 12-15 a wall is drawn, 16 printed paper, 17 in use
        uint32 LossDark = 0;                 // 2 x 16 bits: loss of colour, its lamps out
        uint32 LampCeiling = 0;              // 2 x 16 bits: how bright its lamps are, ceiling / 8 m
        uint32 Middle = 0x80808080u;         // the openings' middles along the four sides, 0..1 = -1.5 .. 1.5 m
        uint32 HalfWidth = 0x80808080u;      // and half their widths, 0..1 = 0 .. 1.5 m
        FIntPoint Cell = FIntPoint(MIN_int32, MIN_int32);
    };
    static_assert(sizeof(FWarnSquare) == 40, "FrontRoomsWarnSurface.usf reads 40 bytes a square");

    // The numbers of the look that the picture needs, with the names and values of the original's tuning.
    struct FWarnTuning
    {
        float Reach = 15.6f, StripWidth = 1.04f, Wander = .32f, TurnWander = 1.05f, CoastSize = 1.15f, OwnShare = .34f, ColourShare = .33f,
            Redraw = 1.f, PixelSize = 40.f, PrintContrast = 2.f, BwContrast = .35f, Grille = 1.f, Relief = .2f, Shine = 1.f, Glow = .02f, Breath = 1.f;
        float BwBlack = 0.f, BwMid = 1.f, BwWhite = 1.f, ArrowWhite = .82f, PrintWhite = .22f, Snow = .05f, SnowSize = 1.f, SnowRate = 30.f,
            Lines = .01f, LinesGap = 12.f;
        float AgeClimb = .65f, AgeLife = .65f, AgeWander = .28f, AgePixel = 11.f, AgeStrength = 1.f, AgeColour = 1.f, AgeRelief = 1.f, AgeOne = 1.f,
            AgeBw = .6f, AgeGrille = .2f, AgeDead = .003f, AgeKeep = .85f, AgeRest = .045f, AgeLine = 4.f, TubeNoise = .07f;
        float PaneVig = .3f, PaneGlass = .11f, PaneMirror = 1.2f, PaneCorner = .22f, PaneBow = .05f, PaneMargin = .045f, PaneRim = .22f, PaneShadow = .2f;
    };

    // How the ageing screen goes; with Reduce Flashing its calm form.
    struct FWarnAge
    {
        float Pixel = 9.f, Climb = .6f, Life = 1.6f, Wander = .1f, Strength = .001f, Colour = 0.f, Relief = 0.f, Dead = 0.f, Rest = .015f, Keep = 0.f,
            Grille = .02f, Line = 3.f, One = 0.f, Bw = 0.f;

        float Total() const { return .15f + Climb + 1.15f * Life + 1.34f * Wander + .35f; }
        FRONTROOMSAIRRENDERER_API static FWarnAge Make(const FWarnTuning& Tuning, bool bReduceFlashing);
    };

    // Everything the picture of one frame needs.
    struct FWarnLook
    {
        static constexpr int32 Side = 64;
        static constexpr int32 Reach = 31;   // squares round the middle one that a table holds
        static int32 Index(FIntPoint Cell) { return (Cell.X & (Side - 1)) + Side * (Cell.Y & (Side - 1)); }

        TArray<FWarnSquare> Squares;                          // Side x Side, or none: then only the screen is drawn
        FVector3f MapCorner = FVector3f::ZeroVector;          // of the map, on its floor
        FIntPoint MiddleSquare = FIntPoint::ZeroValue;
        FWarnTuning Tuning;
        float Clock = 0.f;                                    // s, wraps at 600
        float BedAxis = 0.f;                                  // which way the pixels on floors lie: 0 along z, 1 along x
        float BedTurn = 1.f;
        FVector4f PursuerLight = FVector4f::Zero();           // place, strength
        float PursuerLoss = 0.f;                              // of the square it stands on; above 0 its own pixels go by it
        float Age = 0.f;                                      // s, 0 the screen is new
        float Tube = 0.f;                                     // how far the picture lies on the pane
        float Bend = 0.f;                                     // of the lines at the sides, in picture widths
        TStaticArray<FVector4f, 4> Lamps{InPlace, FVector4f::Zero()};   // the strongest near the eye: place, strength on the glass
        FVector4f PrintST = FVector4f(1.f / .75f, 1.f / 1.125f, 0.f, 0.f);
        bool bReduceFlashing = false;
        bool bLite = false;
        bool bWarm = false;                                   // draw both once without changing a pixel, to have their pipelines
        int32 Debug = 0;                                      // 1 the states of the squares, 2 the steps of the ageing screen
        UTexture2D* BedN = nullptr;
        UTexture2D* BedM = nullptr;
        UTexture2DArray* Print = nullptr;
        UTexture2DArray* Cue = nullptr;
#if !UE_BUILD_SHIPPING
        UTexture2D* Instead = nullptr;                        // an sRGB picture of the view's size to draw on, in place of the game's own
#endif

        bool HasScreen() const { return Age > 0.f || Tube > 0.f || Bend > 0.f; }
    };

    // The black and white look round the pursuer over the finished picture, after tone mapping. Pixels it does not change keep their bits.
    class FRONTROOMSAIRRENDERER_API FWarnLookView final : public FWorldSceneViewExtension
    {
    public:
        FWarnLookView(const FAutoRegister& Register, UWorld* World);

        // False where it cannot be drawn: no Shader Model 6, shaders or glass missing.
        bool Publish(FWarnLook New);
        void Clear();

        // Frames in which either draw has run, and those of them that only warmed the pipelines.
        int32 DrawnFrames() const { return Drawn.Load(); }
        int32 WarmFrames() const { return Warmed.Load(); }

#if WITH_DEV_AUTOMATION_TESTS
        // The picture before and after the look in the next frame that draws it: the texels as they are encoded, rows without gaps.
        struct FRONTROOMSAIRRENDERER_API FPixels
        {
            FIntPoint Size = FIntPoint::ZeroValue;
            EPixelFormat Format = PF_Unknown;
            TArray64<uint8> Before, After;
            TAtomic<bool> Ready{false};

            FLinearColor Value(const TArray64<uint8>& Picture, FIntPoint Pixel) const;
            bool IsSame(FIntPoint Pixel) const;
        };
        TSharedRef<FPixels, ESPMode::ThreadSafe> RequestPixels();
        void PollPixels();
#endif

        bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override;
        void SubscribeToPostProcessingPass(EPostProcessingPass Pass, const FSceneView& View,
            FPostProcessingPassDelegateArray& Callbacks, bool bIsPassEnabled) override;

    private:
        struct FFrame
        {
            FWarnLook Look;
            TArray<FBox> Boxes;                               // the squares that are not the real place, world cm
            FTextureReferenceRHIRef BedN, BedM, Print, Cue, Instead;
            bool bValid = false;
        };

        FScreenPassTexture Render(FRDGBuilder& GraphBuilder, const FSceneView& View, const FPostProcessMaterialInputs& Inputs);
        bool SquaresInView(const FSceneView& View) const;
        void Queue(TSharedPtr<FFrame, ESPMode::ThreadSafe> New);

        bool bEnabled = false;
        TSharedPtr<FFrame, ESPMode::ThreadSafe> RenderFrame;
        TAtomic<int32> Drawn{0};
        TAtomic<int32> Warmed{0};
#if WITH_DEV_AUTOMATION_TESTS
        struct FReadback;
        TSharedPtr<FPixels, ESPMode::ThreadSafe> Wanted;
        TSharedPtr<FReadback, ESPMode::ThreadSafe> Reading;
#endif
    };
}
