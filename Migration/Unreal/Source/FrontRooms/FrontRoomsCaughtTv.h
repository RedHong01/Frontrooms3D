#pragma once

#include "FrontRoomsCaughtTvWords.h"

#include "Containers/Ticker.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/StrongObjectPtr.h"

#include "FrontRoomsCaughtTv.generated.h"

class APlayerController;
class FFrontRoomsCaughtFrost;
class FFrontRoomsCaughtTvStage;
class FWidgetRenderer;
class UGameViewportClient;
struct FStreamableHandle;

// The caught screen on desktop: the frame the player was seeing turns out to be the picture of an old television, the camera backs away
// from it into a dark room, and the words come card after card. TRY AGAIN then changes the set's channels until the next run's first room is
// on, and the camera goes back onto the glass. Timing, words and places are the approved films' (FrontRoomsCaughtTv.hpp).
// The run is untouched by it: it only looks at the game's picture, and it outlives the level change. Whatever is missing or fails before
// TRY AGAIN, the paper card comes instead; handsets keep theirs, and FrontRooms.Caught.Tv 0 brings the card back on desktop.
UCLASS()
class UFrontRoomsCaughtTv final : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    struct FCatch
    {
        FFrontRoomsCaughtTvFacts Facts;
        TFunction<FString()> Key;                   // the retry's key or button, as the player's device has it now
        FSimpleDelegate Restart;                    // the next run, now
        FSimpleDelegate Card;                       // the paper card, for what is left of this one
    };

    static UFrontRoomsCaughtTv* Get(const UWorld* World);

    // At a run's start: what the sets are made of, loaded behind the game. Without it the catch waits for it.
    static void Prepare(const UWorld* World);
    // Just before the catch: which set its place gets.
    static void PlaceIs(const UWorld* World, frontrooms::migration::caughtTv::Set Set);
    // Just before the catch, by a warning that had begun to turn the picture into a tube: how far it was one, and its seven snow vectors.
    static void HandOver(const UWorld* World, float Tube, TConstArrayView<FVector4f> Snow);

    // The frame of the catch. False: the card is the caller's to show.
    bool Take(APlayerController& Player, FCatch&& Catch);
    bool IsOn() const { return Step != EStep::Off; }
    // The game's own retry press, or a click on the line.
    void TryAgain();
    // The game's own picture again, at once.
    void Drop() { Release(); }

    void Deinitialize() override;

#if WITH_DEV_AUTOMATION_TESTS
    struct FProof
    {
        bool bStands = false, bGoesBack = false, bWordsWhole = false, bInputHeld = false;
        float Since = 0.f, Back = 0.f, Room = -1.f;
        float TubeBefore = 0.f;                     // what HandOver said
        TOptional<FBox2D> Retry;                    // of the screen, 0 to 1
        UTexture* Copy = nullptr;
        UTexture* Wide = nullptr;
        UTexture* Film = nullptr;
    };
    FProof ReadForTest() const;
#endif

private:
    using FChannel = frontrooms::migration::caughtTv::back::Channel;
    using FLook = frontrooms::migration::caughtTv::back::Look;
    using FTube = frontrooms::migration::caughtTv::Tube;

    // Live: the game's own picture, while a raised phone sinks. Copy: that picture is being taken. Set: the television; under the copy, in its
    // first moments, the game's camera draws a wider frame, for what lies beyond the edges. Back: the channels, the next run and the way onto
    // the glass. Left: TRY AGAIN before there was anything to go back through; what stands stays until the level goes.
    enum class EStep : uint8 { Off, Live, Copy, Set, Back, Left };

    class FWideView;
    class FHush;
    class SScreen;
    class SSheet;

    bool Tick(float Seconds);
    void Advance(float Seconds);
    void RunSet(float Seconds);
    void RunBack(float Seconds);
    void BeginBack();
    void Restart();

    bool Build(FIntPoint Size);
    bool Reshape();
    bool FeedWide(UWorld& Run);
    void HoldWide();
    void DrawWorld(bool bOn);
    UWorld* NextRun() const;

    void SetVector(FName Name, float X, float Y, float Z, float W);
    void Dress(const FTube& Look, float Clock);
    void DressBack(const FTube& Look, const FLook& Shown, float Held);
    void Show(float Mix, float Colour, float Clock, float Seen = 1.f);
    void PaintSheet(int32 Number);
    void PlaceButton(float Swell);
    void PointArrow();
    UTexture* ChannelPicture(FChannel Channel) const;

    void Fail(const TCHAR* Why);
    void End();
    void Release();

    FCatch Now;
    frontrooms::migration::caughtTv::Plan Plan;
    TOptional<frontrooms::migration::caughtTv::Set> Place;
    frontrooms::migration::caughtTv::Approach Before;
    TArray<FVector4f, TInlineAllocator<7>> BeforeSnow;

    TSharedPtr<FStreamableHandle> Loading;
    FTSTicker::FDelegateHandle Ticker;
    TWeakObjectPtr<UGameViewportClient> Client;
    TWeakObjectPtr<UWorld> World;                   // the run the picture is of
    TWeakObjectPtr<APlayerController> Player;

    EStep Step = EStep::Off;
    bool bStill = false, bSteady = false, bAsked = false, bHurried = false;
    float Waited = 0.f, Since = 0.f, HeldAspect = 0.f, HeldFirst = 0.f;
    float Back = 0.f, Room = -1.f, Glow = 1.f, Spent = 0.f, Arrived = 0.f, FadeFrom = -1.f;
    int32 ArrivedFrames = 0;
    double CaughtAt = 0., AskedAt = 0.;
    FIntPoint Frame = FIntPoint::ZeroValue;
    FVector2D MouseAt = FVector2D::ZeroVector;
    FChannel Heard = {};

    TSharedPtr<FFrontRoomsCaughtTvStage> Film;
    TSharedPtr<FFrontRoomsCaughtTvWords> Words;
    TSharedPtr<FFrontRoomsCaughtFrost> Kept, Wide;
    TSharedPtr<FWideView, ESPMode::ThreadSafe> Widener;
    TSharedPtr<FHush> Hush;
    TSharedPtr<SScreen> Screen;
    TSharedPtr<SSheet> Sheet;
    FWidgetRenderer* Painter = nullptr;
    TStrongObjectPtr<UMaterialInstanceDynamic> Material;
    TStrongObjectPtr<UTextureRenderTarget2D> Ink;
    TStrongObjectPtr<UTexture> Channels[3];         // the empty office, the sale, the ident
};
