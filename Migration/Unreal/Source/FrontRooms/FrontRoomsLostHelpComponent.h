#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FrontRoomsPhoneRecords.h"
#include "../../../UnrealCore/FrontRoomsLostSheet.hpp"
#include "../../../UnrealCore/FrontRoomsReplan.hpp"
#include "FrontRoomsLostHelpComponent.generated.h"

class APlayerController;
class UCanvas;
class USceneComponent;
class UTexture;
class UFrontRoomsPlayerPhoneComponent;
class UMaterialInterface;
class UStaticMesh;
struct FHitResult;
struct FFrontRoomsLostHelpState;
struct FFrontRoomsLostSheetPrint;
namespace frontrooms::migration::lost_sheet_print { struct Side; }

struct FFrontRoomsLostHelpChunk
{
    USceneComponent* Parent = nullptr;
    int32 Revision = 0;
    bool bRoomDressed = true;
};

enum class EFrontRoomsSheetBlocker : uint8 { Ignore, Glass, Architecture, Furnishing };

struct FFrontRoomsLostHelpFrame
{
    int32 Floor = 1;
    bool bLostReplan = false;
    bool bLostSheet = false;
    FTransform MapTransform = FTransform::Identity;
    FVector Feet = FVector::ZeroVector;
    FVector Eye = FVector::ZeroVector;
    FVector Forward = FVector::ForwardVector;
    FVector Velocity = FVector::ZeroVector;
    APlayerController* Controller = nullptr;
    UFrontRoomsPlayerPhoneComponent* Phone = nullptr;
    frontrooms::migration::GridCoord PlayerCell;
    frontrooms::migration::ReplanEligibility Eligibility;
    frontrooms::migration::ReplanFrame Play;
    float RouteMetres = std::numeric_limits<float>::infinity();
    float ReadDeltaSeconds = 0.f;
    FIntPoint ExitCell = FIntPoint::ZeroValue;
    bool bExitStair = false;
    bool bExitLocked = false;
    bool bStationFloor = false;
    TOptional<FIntPoint> StationRoom;
    bool bPrintHandheld = false;
    bool bPrintReduceFlashing = false;
    bool bPrintCaught = false;
};

struct FFrontRoomsLostHelpCallbacks
{
    // The grid and callbacks live for this call; the component copies only
    // committed draft data and the printed sheet snapshots.
    const frontrooms::migration::LostSheetMap* Grid = nullptr;
    TFunction<TOptional<FFrontRoomsLostHelpChunk>(frontrooms::migration::GridCoord)> FindChunk;
    TFunction<TOptional<FFrontRoomsPhoneMapCell>(frontrooms::migration::GridCoord)> QueryPlanCell;
    TFunction<TArray<FIntPoint>(frontrooms::migration::GridCoord)> RouteFrom;
    TFunction<EFrontRoomsSheetBlocker(const UPrimitiveComponent&)> ClassifyBlocker;
    TFunction<bool(const frontrooms::migration::SheetSpot&)> WallFixturesClear;
    using FSheetSide = frontrooms::migration::lost_sheet_print::Side;
    TFunction<bool(frontrooms::migration::GridCoord, frontrooms::migration::GridCoord, FSheetSide&)> QueryPrintSide;
    TFunction<bool(FIntPoint, frontrooms::migration::ModuleLamp&, float&)> QueryPrintLamp;

    // Frame A may pre-shift expired unbuilt records. Frame B verifies fresh
    // records, prepares hidden scene replacements and commits all-or-none.
    TFunction<frontrooms::migration::ReplanProposal(frontrooms::migration::GridCoord, int32, float)> PrepareReplan;
    TFunction<bool(frontrooms::migration::ReplanProposal&, frontrooms::migration::GridCoord)> FinishReplan;
};

struct FFrontRoomsReadableSheet
{
    uint64 Id = 0;
    FVector Face = FVector::ZeroVector;
    UTexture* Print = nullptr;
    bool bBottomUp = false;
};

UCLASS()
class FRONTROOMS_API UFrontRoomsLostHelpComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UFrontRoomsLostHelpComponent();
    ~UFrontRoomsLostHelpComponent() override;

    void ResetRun();
    void ResetFloor(int32 Floor);
    void TickLostHelp(const FFrontRoomsLostHelpFrame& Frame, const FFrontRoomsLostHelpCallbacks& Bindings);

    TOptional<FFrontRoomsReadableSheet> FindReadableSheet(FVector Eye, FVector Forward, float ReachCm,
        const FFrontRoomsLostHelpCallbacks& Bindings) const;
    bool OpenSheet(uint64 Id);
    void CloseSheet();
    bool IsReadingSheet() const;
    bool PhoneOffered() const;
    bool RaisePhoneFromSheet(UFrontRoomsPlayerPhoneComponent& Phone, float InspectionAge, float CancelAfter);
    int32 LostStage() const;
    int32 ReplansCommitted() const;

protected:
    void EndPlay(const EEndPlayReason::Type Reason) override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> FrameMesh;
    UPROPERTY(Transient)
    TObjectPtr<UStaticMesh> LensMesh;
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInterface> PrintMaterial;

    struct FDeleteState
    {
        void operator()(FFrontRoomsLostHelpState* Value) const;
    };
    TUniquePtr<FFrontRoomsLostHelpState, FDeleteState> State;
    const FFrontRoomsLostSheetPrint* Drawing = nullptr;

    UFUNCTION()
    void DrawSheet(UCanvas* Canvas, int32 Width, int32 Height);
};
