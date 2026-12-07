#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "FrontRoomsRunFarShorePresentation.h"
#include "Engine/TextureCube.h"
#include "UObject/StrongObjectPtr.h"
#include "../../../UnrealCore/FrontRoomsRunEndFarShoreAlarm.hpp"

class AActor;
class APlayerController;
class UBoxComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

namespace run_recede_art { class FAssembly; }

namespace FrontRoomsRunFarShore
{
    namespace Source = frontrooms::migration::run_recede::far_shore;

    // Bounds are local to the corridor. The original component remains the only
    // collider; the split skins are deliberately render-only.
    struct FLining
    {
        UStaticMeshComponent* Stock = nullptr;
        FBox Bounds = FBox(ForceInit);
    };

    USceneComponent& BuildFireFrame(AActor& Owner,USceneComponent& Root,UStaticMesh& Cube,FName Name,float Z,
        UMaterialInterface& Upper,UMaterialInterface& Lower,UMaterialInterface& Bronze,UMaterialInterface& Enamel,
        UMaterialInterface& Stainless,TArray<TWeakObjectPtr<USceneComponent>>& Owned,
        TArray<TWeakObjectPtr<UPrimitiveComponent>>* CarriedSolids=nullptr);

    class FState
    {
    public:
        bool Build(AActor& Owner, USceneComponent& Root, run_recede_art::FAssembly& Assembly,
            UStaticMesh& Cube, UBoxComponent& Goal, Source::Range Length,
            TConstArrayView<FLining> Lining, TConstArrayView<USceneComponent*> CellObjects);
        void Tick(float Delta, APlayerController& Player, bool bReduce,int32 EffectiveLook=INDEX_NONE);
        void ConfigureAlarm(Source::Look InLook, float NearHead, float FarHead);
        const Source::IslandAlarm& GetAlarmLighting() const { return AlarmLighting; }
        Source::Reflection GetReflection() const { return Reflection; }
        void PressAlarm();
        void ToggleGate();
        void RestoreGateChoice(bool bEnabled) { if (Cycle.GateOn()!=bEnabled) Cycle.ToggleGate(); }
        void ResetRoom(APlayerController& Player);
        void SeedArrival(const APlayerController& Player);
        bool UseGoal(APlayerController& Player);
        void Shutdown();

        const Source::Cycle* GetCycle() const { return bBuilt ? &Cycle : nullptr; }
        USceneComponent* GetIsland() const { return Island.Get(); }
        USceneComponent* GetFrame(int32 Index) const { return FireFrames.IsValidIndex(Index) ? FireFrames[Index].Get() : nullptr; }
        bool IsBlindPhysical() const;
        int32 CountCarried() const { return Carried.Num(); }
        int32 CountStockLining() const { return StockLining.Num(); }

    private:
        struct FSnapshot
        {
            TWeakObjectPtr<USceneComponent> Component, Parent;
            FTransform Relative;
            FName Socket;
            bool bVisible = true;

            explicit FSnapshot(USceneComponent& Source);
            void Restore() const;
        };

        void Apply();
        void RestoreCarried();
        void AttachCarried();
        void ReturnToEntrance(APlayerController& Player);
        Source::Point Feet(const APlayerController& Player) const;
        bool PawnInsideRestored(const APlayerController& Player, bool bFrameMoved, bool bBlindOpened) const;

        Source::Range Length = Source::Range::Fifteen;
        Source::Cycle Cycle;
        FPresentation Presentation;
        Source::Look Look=Source::Look::Pulse;
        Source::IslandAlarm AlarmLighting{{22.5f-.112f,22.5f+.112f}};
        TStrongObjectPtr<UTextureCube> ReflectionLevel0, ReflectionDead;
        TWeakObjectPtr<UMaterialInstanceDynamic> ReflectionMaterial;
        Source::Reflection Reflection=Source::Reflection::Level0;
        void UpdateReflection(float CameraZ);
        TArray<TWeakObjectPtr<UMaterialInstanceDynamic>> MovingSurfaces;
        bool bBuilt = false;
        TWeakObjectPtr<USceneComponent> Corridor, Island, Head;
        TWeakObjectPtr<UBoxComponent> Goal;
        TArray<TWeakObjectPtr<USceneComponent>> FireFrames;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> SideSweeps;
        TArray<TWeakObjectPtr<UPrimitiveComponent>> FrameSolids, Blind;
        TArray<TWeakObjectPtr<USceneComponent>> Owned;
        TArray<FSnapshot> StockLining, StockHardware, Carried;
    };
}
