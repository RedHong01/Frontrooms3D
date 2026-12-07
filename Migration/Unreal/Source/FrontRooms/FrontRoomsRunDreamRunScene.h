#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "FrontRoomsRunDreamRunDeck.h"
#include "../../../UnrealCore/FrontRoomsRunEndFarShoreAlarm.hpp"

class ACharacter;
class USceneComponent;
class UStaticMesh;

namespace FrontRoomsRunDreamRun
{
    namespace Lighting = frontrooms::migration::run_recede::far_shore;

    class FScene
    {
    public:
        bool Build(USceneComponent& Corridor,UStaticMesh& Cube,Source::Variant Range,Lighting::Look Look);
        void Tick(ACharacter& Walker,float Delta,bool bReduce);
        void Rebase(const ACharacter& Walker);
        void PressAlarm(bool bReduce);
        void ToggleBelt() { Belt.Toggle(Alarm); }
        void RestoreBeltChoice(bool bGentle) { if (Belt.Gentle()!=bGentle) Belt.Toggle(Source::Alarm::Armed); }
        void ResetRoom(ACharacter& Walker);
        void Shutdown();

        bool IsReady() const { return Root.IsValid() && Deck.GetCollision()!=nullptr; }
        Source::Alarm GetPhase() const { return Alarm; }
        float GetClock() const { return Clock; }
        Lighting::Look GetLook() const { return Look; }
        FVector ReadFeet(const ACharacter& Walker) const;
        const Source::Cycle& GetBelt() const { return Belt; }
        const FDeck& GetDeck() const { return Deck; }
        const Lighting::IslandAlarm& GetLights() const { return Lamps; }
        const USceneComponent* GetFireFrame(int32 Index) const;
        const USceneComponent* GetComb(int32 Index) const;

    private:
        void ForceReadyPose();

        Source::Cycle Belt;
        Source::Rig Rig;
        FDeck Deck;
        Lighting::IslandAlarm Lamps{{0.f,0.f}};
        Lighting::Look Look=Lighting::Look::Pulse;
        Source::Variant Range=Source::Variant::R15;
        Source::Alarm Alarm=Source::Alarm::Armed;
        TWeakObjectPtr<USceneComponent> Root;
        TArray<TWeakObjectPtr<USceneComponent>> Owned;
        TWeakObjectPtr<USceneComponent> Frames[2],Combs[2];
        FVector PreviousFeet=FVector::ZeroVector;
        float PreviousPush=0.f,Clock=0.f;
        bool bHasFeet=false,bLastReduced=false;
    };
}
