#include "FrontRoomsReceptionSmoke.h"

#if WITH_EDITOR
#include "Components/PrimitiveComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"

namespace
{
    struct FAim
    {
        FVector Eye = FVector::ZeroVector;
        FVector Forward = FVector::ZeroVector;
        FHitResult Hit;
    };

    FAim Trace(UWorld& World, FVector Eye, FVector Point)
    {
        FAim Aim;
        Aim.Eye = Eye;
        Aim.Forward = (Point - Eye).GetSafeNormal();
        World.LineTraceSingleByChannel(Aim.Hit, Eye, Eye + Aim.Forward * AFrontRoomsStreamedDoor::Reach, ECC_Visibility);
        return Aim;
    }

    FAim AimOnDoor(UWorld& World, AFrontRoomsStreamedDoor& Door)
    {
        const FTransform Pose = Door.GetActorTransform();
        const FVector Leaf = Pose.TransformPosition(FVector(50, 0, 110));
        FAim Aim = Trace(World, Pose.TransformPosition(FVector(50, -105, 162)), Leaf);
        if (Aim.Hit.GetActor() != &Door)
            Aim = Trace(World, Pose.TransformPosition(FVector(50, 105, 162)), Leaf);
        return Aim;
    }

    bool TestEntrance(AFrontRoomsProceduralWorld& Runtime, UWorld& World)
    {
        const FVector Centre = Runtime.GetEntranceWorldLocation();
        const FVector North = Runtime.GetActorForwardVector();
        const FVector East = Runtime.GetActorRightVector();
        const FVector MidLeaf = Centre + East * 30 + FVector::UpVector * 100;
        const auto Blocks = [&]
        {
            FHitResult Hit;
            return World.LineTraceSingleByChannel(Hit, MidLeaf - North * 25, MidLeaf + North * 25, ECC_Visibility);
        };

        const bool bClosed = Blocks() && !Runtime.IsEntrancePassable();
        Runtime.UpdateOpeningEntrance(Centre - North * 130, 0.1f);
        Runtime.UpdateOpeningEntrance(Centre - North * 90, 0.1f);
        for (int32 Step = 0; Step < 10; ++Step) Runtime.UpdateOpeningEntrance(Centre - North * 45, 0.1f);
        const bool bOpened = Runtime.IsEntrancePassable() && !Blocks();
        Runtime.UpdateOpeningEntrance(Centre + North * 399, 0.1f);
        const bool bKeptOpenInside = !Runtime.IsEntranceSealed() && Runtime.IsEntrancePassable();
        for (int32 Step = 0; Step < 12; ++Step) Runtime.UpdateOpeningEntrance(Centre + North * 410, 0.1f);
        return bClosed && bOpened && bKeptOpenInside && Runtime.IsEntranceSealed() && Blocks();
    }

    bool SaveReceptionPreview(UWorld& World, const FString& PreviewLevel)
    {
        if (PreviewLevel.IsEmpty()) return true;
        if (!PreviewLevel.StartsWith(TEXT("/Game/FrontRooms/UnityMapped/")) ||
            !FPackageName::IsValidLongPackageName(PreviewLevel) || FPackageName::DoesPackageExist(PreviewLevel)) return false;
        World.GetWorldSettings()->DefaultGameMode = AFrontRoomsReceptionPreviewMode::StaticClass();
        return UEditorLoadingAndSavingUtils::SaveMap(&World, PreviewLevel);
    }
}

bool TestFrontRoomsReception(const FString& PreviewLevel, FJsonObject& Report)
{
    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return false;
    FActorSpawnParameters Spawn;
    Spawn.ObjectFlags |= RF_Transient;
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>(Spawn);
    if (!Runtime) return false;
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;

    const bool bPrepared = Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation());
    Report.SetBoolField(TEXT("prepared"), bPrepared);
    if (!bPrepared) return false;

    const auto* Station = Runtime->GetOpeningStation();
    auto* Gate = Runtime->GetReception();
    auto* E1 = Runtime->FindLoadedDoor(Runtime->GetReceptionEdge(0));
    auto* E2 = Runtime->FindLoadedDoor(Runtime->GetReceptionEdge(1));
    Report.SetStringField(TEXT("startGroupHash"), FString::Printf(TEXT("%016llx"), Runtime->GetOpeningPlanHash()));
    Report.SetNumberField(TEXT("stationProps"), Station ? Station->AuthoredPropsBuilt : 0);
    Report.SetNumberField(TEXT("missingStationProps"), Station ? Station->PropsMissing : -1);
    const bool bBuilt = Station && Station->PlacardTarget.IsValid() && Station->KeyTarget.IsValid() &&
        Station->AuthoredPropsBuilt == 29 && Station->PropsMissing == 0 && Gate && Gate->IsActive() &&
        E1 && E2 && E1->IsOpeningLocked() && E2->IsOpeningLocked() &&
        Runtime->GetOpeningPlanHash() == 0xf958b4b47ceb8fb4ull;
    Report.SetBoolField(TEXT("unityOpeningBuilt"), bBuilt);
    if (!bBuilt) return false;

    const bool bEntrance = TestEntrance(*Runtime, *World);
    Report.SetBoolField(TEXT("entranceOpensAndSealsAtFourMetres"), bEntrance);

    const FVector KeyPoint = Station->KeyTarget->Bounds.Origin;
    const FVector PlanPoint = Station->PlacardTarget->Bounds.Origin;
    const FVector PlanNormal = Station->PlacardPose.GetRotation().GetForwardVector();
    const FAim Key = Trace(*World, KeyPoint - FVector(75, 0, 0) + FVector(0, 0, 55), KeyPoint);
    const FAim Plan = Trace(*World, PlanPoint + PlanNormal * 140, PlanPoint);
    const FAim DoorOne = AimOnDoor(*World, *E1);
    const FAim DoorTwo = AimOnDoor(*World, *E2);
    const bool bAimable = Key.Hit.GetComponent() == Station->KeyTarget.Get() && Plan.Hit.GetComponent() == Station->PlacardTarget.Get() &&
        DoorOne.Hit.GetActor() == E1 && DoorTwo.Hit.GetActor() == E2;
    Report.SetBoolField(TEXT("receptionTargetsReachableByVisibilityTrace"), bAimable);
    Report.SetStringField(TEXT("placardTraceComponent"), GetNameSafe(Plan.Hit.GetComponent()));
    Report.SetStringField(TEXT("keyTraceComponent"), GetNameSafe(Key.Hit.GetComponent()));
    if (!bAimable) return false;

    const auto Use = [&](const FAim& Aim) { return Gate->HandleUse(nullptr, Aim.Eye, Aim.Forward, Aim.Hit); };
    const auto Tick = [&](const FAim& Aim, float Game, float Real)
    {
        Gate->TickPlayer(nullptr, Aim.Eye, Aim.Forward, Aim.Hit, Game, Real);
    };

    const bool bEarlyKeyRefused = Use(Key) && !Gate->HasKey() && !Gate->IsKeyTaken();
    Tick(DoorOne, 0.f, 0.f);
    const bool bNeedsSecurityKey = Gate->GetReceptionLockHint().ToString() == TEXT("KEY AT SECURITY DESK");
    const bool bDoorsRefuseWithoutKey = Use(DoorOne) && Use(DoorTwo) &&
        !E1->TryLegacyUse(DoorOne.Eye, false) && !E2->TryLegacyUse(DoorTwo.Eye, false) && !Gate->IsUnlockInProgress();

    const bool bOpenedPlan = Use(Plan) && Gate->IsCloseUpOpen();
    Tick(Plan, 0, 2.0f);
    const bool bClosedPlan = Use(Plan) && !Gate->IsCloseUpOpen() && !Gate->HasRead();
    const bool bReopenedPlan = Use(Plan) && Gate->IsCloseUpOpen();
    Tick(Plan, 0, 2.9f);
    const bool bRequiresFiveSeconds = !Gate->HasRead();
    Tick(Plan, 0, 0.1f);
    const bool bRead = bOpenedPlan && bClosedPlan && bReopenedPlan && bRequiresFiveSeconds && Gate->HasRead() &&
        FMath::IsNearlyEqual(Gate->GetCloseUpSeconds(), 5.0f, 0.001f);
    Use(Plan); // Close the image with the same E binding used to open it.
    const bool bTookKey = Use(Key) && Gate->HasKey() && Gate->IsKeyTaken() &&
        Station->KeyTarget->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
    Tick(DoorOne, 0.f, 0.f);
    const bool bIdentifiesDoorKey = Gate->GetReceptionLockHint().ToString() == TEXT("DOOR KEY");
    Gate->UpdateKeyHud(false, 1, .075f);
    const bool bDoorKeyHome = !Gate->IsStairKeyShown() && FMath::IsNearlyEqual(Gate->GetDoorKeyOpacity(), .5f);
    Gate->UpdateKeyHud(true, 1, .075f);
    const bool bDoorKeySecond = Gate->IsStairKeyShown() && FMath::IsNearlyEqual(Gate->GetDoorKeyOpacity(), 1.f);

    const bool bTurnOne = Use(DoorOne) && Gate->IsUnlockInProgress();
    Tick(DoorOne, 0.21f, 0.21f);
    const bool bCancelKeepsKey = bTurnOne && Gate->HandleBack() && !Gate->IsUnlockInProgress() &&
        Gate->HasKey() && E1->IsOpeningLocked() && E2->IsOpeningLocked();
    Gate->ReleaseBack();

    const bool bTurnTwo = Use(DoorTwo) && Gate->IsUnlockInProgress();
    Tick(DoorTwo, 0.85f, 0.85f);
    const bool bBeforeCommit = !Gate->IsUnlocked() && E1->IsOpeningLocked() && E2->IsOpeningLocked() && Gate->HasKey();
    Tick(DoorTwo, 0.01f, 0.01f);
    const bool bBothUnlocked = Gate->IsUnlocked() && !E1->IsOpeningLocked() && !E2->IsOpeningLocked() && !Gate->HasKey();
    Gate->UpdateKeyHud(true, 1, .075f);
    const bool bDoorKeyHalfFaded = Gate->IsStairKeyShown() && FMath::IsNearlyEqual(Gate->GetDoorKeyOpacity(), .5f);
    Gate->UpdateKeyHud(true, 1, .075f);
    const bool bOnlyStairKeyRemains = Gate->IsStairKeyShown() && FMath::IsNearlyZero(Gate->GetDoorKeyOpacity());
    Tick(DoorTwo, 0.15f, 0.15f);
    const bool bCracked = FMath::IsNearlyEqual(E2->GetDoorOpenAngle(), AFrontRoomsStreamedDoor::UnlockDegrees, 0.01f) &&
        !E2->IsPassable() && FMath::IsNearlyZero(E1->GetDoorOpenAngle());
    Tick(DoorTwo, 0.55f, 0.55f);
    const bool bOnboarding = !Gate->IsUnlockInProgress() && Gate->GetOnboardingSeconds() > 0 && !Use(Key) && !Gate->HasKey();

    const auto E2Edge = Runtime->GetReceptionEdge(1);
    const FVector Start = Runtime->GetPreviewSpawnWorldLocation();
    const FVector Far = Start + Runtime->GetActorRightVector() * 9600.0;
    const bool bRetired = Runtime->RefreshAtWorldLocation(Far) && !Runtime->FindLoadedDoor(E2Edge);
    const bool bReturned = Runtime->RefreshAtWorldLocation(Start);
    const auto* Reloaded = Runtime->FindLoadedDoor(E2Edge);
    const bool bPersisted = bRetired && bReturned && Reloaded && !Reloaded->IsOpeningLocked() &&
        Gate->IsUnlocked() && Gate->IsKeyTaken() && !Gate->HasKey();
    Report.SetBoolField(TEXT("earlyKeyRefused"), bEarlyKeyRefused);
    Report.SetBoolField(TEXT("doorsRefuseWithoutKey"), bDoorsRefuseWithoutKey);
    Report.SetBoolField(TEXT("fiveSecondsAcrossCloseUps"), bRead);
    Report.SetBoolField(TEXT("pressECollectsRealKey"), bTookKey);
    Report.SetBoolField(TEXT("lockedReceptionNamesCorrectKey"), bNeedsSecurityKey && bIdentifiesDoorKey);
    Report.SetBoolField(TEXT("doorKeyOccupiesHomeAndSecondSlot"), bDoorKeyHome && bDoorKeySecond);
    Report.SetBoolField(TEXT("unlockFadesOnlyDoorKey"), bDoorKeyHalfFaded && bOnlyStairKeyRemains);
    Report.SetBoolField(TEXT("cancelKeepsKeyAndBothLocks"), bCancelKeepsKey);
    Report.SetBoolField(TEXT("bothDoorsUnlockAtCommit"), bTurnTwo && bBeforeCommit && bBothUnlocked);
    Report.SetBoolField(TEXT("turnedDoorCracksTenDegrees"), bCracked);
    Report.SetBoolField(TEXT("onboardingAfterUnlock"), bOnboarding);
    Report.SetBoolField(TEXT("unlockAndConsumedKeySurviveStreaming"), bPersisted);

    const bool bPassed = bEntrance && bEarlyKeyRefused && bDoorsRefuseWithoutKey && bRead && bTookKey &&
        bCancelKeepsKey && bTurnTwo && bBeforeCommit && bBothUnlocked && bCracked && bOnboarding && bPersisted &&
        bNeedsSecurityKey && bIdentifiesDoorKey && bDoorKeyHome && bDoorKeySecond && bDoorKeyHalfFaded && bOnlyStairKeyRemains;
    Runtime->Destroy();
    const bool bSaved = bPassed && SaveReceptionPreview(*World, PreviewLevel);
    if (bSaved && !PreviewLevel.IsEmpty()) Report.SetStringField(TEXT("previewLevel"), PreviewLevel);
    return bPassed && bSaved;
}
#endif
