#pragma once

#include "CoreMinimal.h"
#include "FrontRoomsWarnLookView.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/StrongObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsRelayAcoustics.hpp"
#include "FrontRoomsProceduralWarnLook.generated.h"

class AFrontRoomsProceduralWorld;
class AFrontRoomsRelayActor;
class UPrimitiveComponent;

/** What the rules say of one 3 m square. Its sides, openings, ceiling, paper, lamps and arrow are not here: they are read from the map. */
struct FFrontRoomsWarnNumber
{
    FIntPoint Cell = FIntPoint::ZeroValue;   // (east, north)
    float Number = 40.f;                     // metres from the pursuer as far as the square has turned; 40 the real place
    float Loss = 0.f;                        // how much of its colour it has lost, 0 .. 1
    float Dark = 0.f;                        // how far its lamps are out, 0 .. 1
    bool bGrey = false;                      // one of the grey squares, also while it still turns
};

/** The map as the look sees it. Sides are numbered 0 east (+x), 1 west, 2 north (+z), 3 south. */
class FFrontRoomsWarnMap
{
public:
    enum class ESide : uint8 { Closed, Open, Arch, Door };

    /** What only the building decides of a square. */
    struct FSquare
    {
        FIntPoint Cell = FIntPoint(MIN_int32, MIN_int32);
        ESide Kinds[4] = {};
        uint32 Middle = 0x80808080u;         // as in FWarnSquare
        uint32 HalfWidth = 0x80808080u;
        float Ceiling = 0.f;                 // m
        bool bPaper = false;                 // its walls carry the Level 0 print
    };

    explicit FFrontRoomsWarnMap(const AFrontRoomsProceduralWorld& InWorld) : World(InWorld) {}

    static FIntPoint Beside(FIntPoint Cell, int32 Side);
    FIntPoint CellAt(FVector Place) const;
    FVector CentreOf(FIntPoint Cell) const;
    bool IsBuilt(FIntPoint Cell) const;
    ESide KindOf(FIntPoint Cell, FIntPoint Next) const;
    /** What lies between two squares beside each other, and what it costs the pursuer's way. */
    frontrooms::migration::relay::AcousticPassage PassageOf(FIntPoint Cell, FIntPoint Next) const;
    /** A doorway in a side of a square, in metres: where its middle lies along the side from the square's own, and how wide it is; a door is a metre wide. */
    FVector2f OpeningOn(FIntPoint Cell, int32 Side) const;
    /** Its walls carry the Level 0 print: all but the offices, the station and the rooms of the run. */
    bool IsPapered(FIntPoint Cell) const;
    FSquare Read(FIntPoint Cell) const;
    float CeilingOf(FIntPoint Cell) const;   // m
    float LampOf(FIntPoint Cell) const;
    /** What the pursuer's nearness leaves of that lamp's light, 1 where it does nothing. */
    float LampShareOf(FIntPoint Cell) const;
    TConstArrayView<FColor> Arrows() const;
    /** Another number whenever chunks came or went. */
    uint32 Revision() const;
    /** Metres of way from the pursuer's place to every square within Cap, and to those it is heading for. */
    TMap<FIntPoint, float> Ways(FVector Feet, FVector Heading, bool bWalks, float Cap) const;

private:
    const AFrontRoomsProceduralWorld& World;
};

#if !UE_BUILD_SHIPPING
/** A picture's table as the original's tools write it (warn-look-table 1): the same squares, clock, lamps and screen under this pass. */
struct FFrontRoomsWarnTable
{
    FrontRoomsAirRenderer::FWarnLook Look;
    FString Picture;
    FVector Eye = FVector::ZeroVector;       // cm
    FRotator Facing = FRotator::ZeroRotator;
    FVector BodyFeet = FVector::ZeroVector;  // cm
    float BodyYaw = 0.f;
    bool bBody = false;                      // the pursuer's own pixels go by the look
    bool bPhoneUp = false;

    static bool Read(const FString& Text, FFrontRoomsWarnTable& Out, FString& Error);
};
#endif

/**
 * The host of the black and white look: makes the picture's record and hands it over once a frame. It stands beside the world's tick and
 * takes its part after it. The rules feed it with Fill and Show; without a record in a frame the look ends. Outside shipping builds the
 * console can stage one (FrontRooms.WarnLook.Stage, .Table, .Clock, .Age, .Debug).
 */
UCLASS()
class FRONTROOMS_API UFrontRoomsWarnLookSubsystem : public UTickableWorldSubsystem
{
    GENERATED_BODY()

public:
    using FRecord = FrontRoomsAirRenderer::FWarnLook;

    /** The squares of a record: the numbers as they are given, everything else of them as the map stands now. The table lies round the player. */
    void Fill(FRecord& Record, const AFrontRoomsProceduralWorld& Map, TConstArrayView<FFrontRoomsWarnNumber> Numbers, FVector PlayerFeet);
    /** The lamps near the eye for the ageing screen, the strongest first. */
    void FillScreenLamps(FRecord& Record, const AFrontRoomsProceduralWorld& Map, FVector Eye) const;
    /** Hands a record to the picture for this frame, with the glass, the print and the marks of phone and pursuer. False where nothing is drawn. */
    bool Show(FRecord&& Record);
    /** Ends the look at once. */
    void Hide();

    /** Which way the pixels on floors lie, by where the player looks: it changes 60 degrees off it and is laid anew within half a second. */
    void TurnBed(FRecord& Record, FVector Forward, float DeltaSeconds);
    /** A place in the picture's metres: east, up, north. */
    static FVector3f PictureMetres(FVector Centimetres);
    /** The light the pursuer carries, as the glass takes it. */
    static FVector4f PursuerLight(const AFrontRoomsRelayActor& Pursuer);

    static bool IsEnabled();
    bool IsShown() const { return bShown; }
    const FRecord& LastRecord() const { return Last; }
    FrontRoomsAirRenderer::FWarnLookView* GetView() const { return View.Get(); }

    void Tick(float DeltaSeconds) override;
    void Deinitialize() override;
    TStatId GetStatId() const override;

#if !UE_BUILD_SHIPPING
    struct FStage
    {
        TOptional<FVector> Feet;             // a pursuer without a body, cm
        float Yaw = 0.f;
        bool bWalks = false;
        TOptional<float> Clock;
        TOptional<float> Age;
        float Tube = 0.f;
        float Bend = 0.f;
        int32 Debug = 0;
        TSharedPtr<FFrontRoomsWarnTable> Table;
        TStrongObjectPtr<UTexture2D> Picture;

        bool IsSet() const { return Feet || Age || Table; }
    };
    FStage Stage;

    /** Takes a picture's table for the stage, says how far this map reads as the original's did, stands a still pursuer where one was and raises the phone if it was up. */
    void LayTable(TSharedPtr<FFrontRoomsWarnTable> Table);
#endif

protected:
    bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
    static constexpr int32 HandStencil = 210;
    static constexpr int32 PursuerStencil = 211;

    AFrontRoomsProceduralWorld* FindMap();
    bool LoadArt();
    bool Publish(FRecord& Record);
    bool Warm(const AFrontRoomsProceduralWorld* Map);
    void Mark();
    void ClearMarks();
#if !UE_BUILD_SHIPPING
    void ShowStage(const AFrontRoomsProceduralWorld* Map, float DeltaSeconds);
    /** Plain walls where a table's floor has one and this maze stands open, without this maze's furniture there: so both games draw on the same surfaces. */
    void StandWalls(AFrontRoomsProceduralWorld* World);
#endif

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> BedN;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2D> BedM;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2DArray> Print;

    UPROPERTY(Transient)
    TObjectPtr<UTexture2DArray> Cue;

    TSharedPtr<FrontRoomsAirRenderer::FWarnLookView, ESPMode::ThreadSafe> View;
    TWeakObjectPtr<AFrontRoomsProceduralWorld> CurrentMap;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> Marked;
    TWeakObjectPtr<AFrontRoomsRelayActor> PreparedPursuer;
    TWeakObjectPtr<AFrontRoomsRelayActor> StageBody;
    TWeakObjectPtr<AActor> StageWalls;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> StageAway;   // this maze's furniture where the table's floor has none
    bool bStagePhone = false;
    TArray<FFrontRoomsWarnMap::FSquare> Building;   // the table's squares as the map was built at BuildingFor
    uint32 BuildingFor = 0;
    FRecord Last;
    float Clock = 0.f;
    float MarkAgain = 0.f;
    float BedTurn = 1.f;
    bool bBedAlongEast = false;
    bool bShown = false;
    bool bFed = false;      // somebody has shown a record since the last tick
    bool bTriedArt = false;
    int32 FramesToWarm = 2;
};
