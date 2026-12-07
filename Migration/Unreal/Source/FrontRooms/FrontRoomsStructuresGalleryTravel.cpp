#include "FrontRoomsStructuresGalleryTravel.h"

#include "FrontRoomsStructuresDryHidSession.h"
#include "Engine/GameInstance.h"
#include "FrontRoomsPoolRouteWorld.h"
#include "FrontRoomsStructuresHubMode.h"
#include "FrontRoomsStructuresKitRowMode.h"
#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsStructuresSP2Mode.h"
#include "FrontRoomsStructuresSP3Mode.h"
#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsRunStudy.h"
#include "FrontRoomsStructuresSP5SignHardware.h"
#include "FrontRoomsStructuresSP6Approach.h"
#include "FrontRoomsStructuresKitRow.h"
#include "FrontRoomsStructuresSP4Mode.h"

#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"

namespace FrontRoomsStructuresGallery
{
    namespace
    {
        const FName RelayTrackedTag(TEXT("StructuresGalleryRelayTracked"));
        constexpr TCHAR RelayOption[]=TEXT("StructuresGalleryRelay=1");
        constexpr TCHAR ContinueHidOption[]=TEXT("StructuresGalleryHid=1");
        constexpr TCHAR ContinueHidKey[]=TEXT("StructuresGalleryHid=");
        constexpr TCHAR MetricsKey[]=TEXT("StructuresGalleryMetrics=");
        constexpr TCHAR AssetsKey[]=TEXT("StructuresAssets=");
        constexpr TCHAR AssetsTodayOption[]=TEXT("StructuresAssets=Today");
        constexpr TCHAR AssetsNewOption[]=TEXT("StructuresAssets=New");
        constexpr TCHAR LampModesKey[]=TEXT("StructuresLampModes=");
        constexpr TCHAR LampModesGame[]=TEXT("StructuresLampModes=Game");
        constexpr TCHAR LampModesSteady[]=TEXT("StructuresLampModes=Steady");
        constexpr TCHAR SP7StudyKey[]=TEXT("StructuresSP7Study=");
        constexpr TCHAR SP7ReduceKey[]=TEXT("StructuresSP7ReduceFlashing=");
        constexpr TCHAR SP7ReduceOn[]=TEXT("StructuresSP7ReduceFlashing=1");
        constexpr TCHAR NumberedEntry[]=TEXT("StructuresNumberedArrival=1");
        constexpr TCHAR NumberedEntryKey[]=TEXT("StructuresNumberedArrival=");
        constexpr TCHAR SP7ReduceOff[]=TEXT("StructuresSP7ReduceFlashing=0");
        constexpr TCHAR MetricsOn[]=TEXT("StructuresGalleryMetrics=1");
        constexpr TCHAR MetricsOff[]=TEXT("StructuresGalleryMetrics=0");
        constexpr float RelayHalfHeight=102.5f;

        UFrontRoomsStructuresDryHidSession* AttachDryHid(UWorld& World, std::optional<FrontRoomsGalleryDryHid::District> District)
        {
            auto* Instance=World.GetGameInstance();
            auto* Session=Instance ? Instance->GetSubsystem<UFrontRoomsStructuresDryHidSession>() : nullptr;
            using FrontRoomsGalleryDryHid::Entry;
            const bool bContinue=FCString::Strcmp(World.URL.GetOption(ContinueHidKey,TEXT("0")),TEXT("1"))==0;
            return Session && Session->AttachWorld(World,bContinue ? Entry::ContinueGallery : Entry::Fresh,District) ? Session : nullptr;
        }

        std::optional<FrontRoomsGalleryDryHid::District> DryHidDistrict(const UWorld& World)
        {
            using FrontRoomsGalleryDryHid::District;
            const FString Package=UWorld::RemovePIEPrefix(World.GetOutermost()->GetName());
            if (Package==DistrictPath(1)) return District::Slide;
            if (Package==DistrictPath(2)) return District::Well;
            if (Package==DistrictPath(6)) return District::PoolTerrain;
            return std::nullopt;
        }

        const auto& NumberedKeys()
        {
            static const TPair<FKey,FKey> Keys[]={
                {EKeys::Zero,EKeys::NumPadZero},{EKeys::One,EKeys::NumPadOne},
                {EKeys::Two,EKeys::NumPadTwo},{EKeys::Three,EKeys::NumPadThree},
                {EKeys::Four,EKeys::NumPadFour},{EKeys::Five,EKeys::NumPadFive},
                {EKeys::Six,EKeys::NumPadSix},{EKeys::Seven,EKeys::NumPadSeven},
                {EKeys::Eight,EKeys::NumPadEight},{EKeys::Nine,EKeys::NumPadNine}
            };
            return Keys;
        }

        int32 FirstNumberedKey(const APlayerController& Player)
        {
            const auto& Keys=NumberedKeys();
            for (int32 Digit=0;Digit<UE_ARRAY_COUNT(Keys);++Digit)
                if (Player.WasInputKeyJustPressed(Keys[Digit].Key) || Player.WasInputKeyJustPressed(Keys[Digit].Value))
                    return Digit;
            return INDEX_NONE;
        }

        void ReturnToDistrictEntry(UWorld& World,APawn& Pawn,APlayerController& Player)
        {
            if (auto* Hub=Cast<AFrontRoomsStructuresHubWalker>(&Pawn))
            {
                if (auto* Mode=World.GetAuthGameMode<AFrontRoomsStructuresHubMode>()) Mode->RestartAtGallerySpawn(*Hub);
            }
            else if (auto* Slide=Cast<AFrontRoomsStructuresSP1Walker>(&Pawn)) Slide->GoToStop(0);
            else if (auto* Well=Cast<AFrontRoomsSP2Walker>(&Pawn))
            {
                if (auto* Mode=World.GetAuthGameMode<AFrontRoomsStructuresSP2Mode>()) Mode->Step(*Well,-Mode->GetStop());
            }
            else if (auto* Level0=Cast<AFrontRoomsSP3Walker>(&Pawn))
            {
                if (auto* Mode=World.GetAuthGameMode<AFrontRoomsStructuresSP3Mode>()) Mode->Step(*Level0,-Mode->GetStop());
            }
            else if (auto* Office=Cast<AFrontRoomsSP4Walker>(&Pawn))
            {
                if (auto* Mode=World.GetAuthGameMode<AFrontRoomsStructuresSP4Mode>()) Mode->Step(*Office,-Mode->GetStop());
            }
            else if (auto* Run=Cast<AFrontRoomsStructuresSP5Walker>(&Pawn)) Run->ReturnToGalleryEntry();
            else if (auto* Terrain=Cast<AFrontRoomsStructuresSP6DomeWalker>(&Pawn)) Terrain->ReturnToGalleryEntry();
            else if (auto* Pool=World.GetAuthGameMode<AFrontRoomsPoolRouteGameMode>())
            {
                if (auto* Route=Pool->GetRoute()) Route->StandAt(Player,0);
            }
            else if (auto* Kits=Cast<AFrontRoomsStructuresKitRowWalker>(&Pawn)) Kits->GoToStop(0);
        }

        void DispatchNumberedKey(APawn& Pawn,APlayerController& Player,int32 Digit)
        {
            UWorld& World=*Pawn.GetWorld();
            if (auto* Study=World.GetAuthGameMode<AFrontRoomsRunStudyMode>())
            {
                // The district consumes gallery digits before its own inputs in the same frame.
                Study->QueueGalleryDigit(Digit);
                return;
            }
            if (UWorld::RemovePIEPrefix(World.GetOutermost()->GetName())==DistrictPath(Digit))
            {
                ReturnToDistrictEntry(World,Pawn,Player);
                return;
            }
            if (auto* Hub=World.GetAuthGameMode<AFrontRoomsStructuresHubMode>()) Hub->Select(Digit,true);
            else Open(World,Digit,true);
        }

        bool IncomingRelay(const UWorld& World)
        {
            return FCString::Strcmp(World.URL.GetOption(TEXT("StructuresGalleryRelay="),TEXT("0")),TEXT("1"))==0;
        }

        bool SupportsMetrics(const UWorld& World)
        {
            if (!World.IsGameWorld()) return false;
            const FString Package=UWorld::RemovePIEPrefix(World.GetOutermost()->GetName());
            if (Package==HubPath) return true;
            if (!World.URL.HasOption(TEXT("StructuresGallery"))) return false;
            for (int32 Key=1;Key<=9;++Key)
                if (Package==DistrictPath(Key)) return true;
            return false;
        }

        void ToggleMetrics(UWorld& World)
        {
            if (!SupportsMetrics(World)) return;
            const bool bVisible=!MetricsVisible(World);
            // AddOption replaces this world-local value. Removing it through FURL would touch config.
            World.URL.AddOption(bVisible?MetricsOn:MetricsOff);
            if (const auto* Mode=World.GetAuthGameMode<AFrontRoomsStructuresSP5Mode>())
                if (const auto* District=Mode->GetScene().GetSceneActor())
                    FrontRoomsStructuresSP5SignHardware::SetMetricsVisible(*District,bVisible);
        }
    }

    bool IsRelayBody(const ACharacter& Walker)
    {
        return FMath::IsNearlyEqual(Walker.GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight(),RelayHalfHeight);
    }

    bool CanFitRelayBody(const ACharacter& Walker)
    {
        const auto& Capsule=*Walker.GetCapsuleComponent();
        const float Half=RelayHalfHeight*Capsule.GetShapeScale();
        const FVector Center=Walker.GetActorLocation()+FVector::UpVector*(Half-Capsule.GetScaledCapsuleHalfHeight());
        return !Walker.GetWorld()->OverlapBlockingTestByProfile(Center,FQuat::Identity,Capsule.GetCollisionProfileName(),
            FCollisionShape::MakeCapsule(Capsule.GetScaledCapsuleRadius(),Half),
            FCollisionQueryParams(SCENE_QUERY_STAT(StructuresGalleryRelayArrival),false,&Walker));
    }

    void RestoreRelayArrival(ACharacter& Walker,TFunctionRef<bool()> ApplyBody,bool bHub)
    {
        const auto& World=*Walker.GetWorld();
        if (!bHub && !World.URL.HasOption(TEXT("StructuresGallery"))) return;
        Walker.Tags.AddUnique(RelayTrackedTag);
        if (IncomingRelay(World) && (!CanFitRelayBody(Walker) || !ApplyBody()))
            UE_LOG(LogTemp,Warning,TEXT("Structures gallery Relay body cannot fit at the current arrival in %s. The arrival kept the standing body."),
                *World.GetName());
    }
    const TCHAR* DistrictPath(int32 Key)
    {
        switch(Key)
        {
            case 0: return HubPath;
            case 1: return FrontRoomsStructuresSP1::MapPackage;
            case 2: return FrontRoomsStructuresSP2::DryMapPath;
            case 3: return TEXT("/Game/FrontRooms/UnityMapped/Structures_SP3");
            case 4: return FrontRoomsStructuresSP4::DryMapPath;
            case 5: return FrontRoomsStructuresSP5::MapPackage;
            case 6: return FrontRoomsStructuresSP6Approach::MapPackage;
            case 7: return TEXT("/Game/FrontRooms/PoolRoute/Scene4_Live");
            case 8: return FrontRoomsStructuresKitRow::MapPackage;
            case 9: return TEXT("/Game/FrontRooms/UnityMapped/Structures_SP7_RunStudy");
            default: return nullptr;
        }
    }

    bool HasDistrict(int32 Key)
    {
        const TCHAR* Path=DistrictPath(Key);
        return Path && FPackageName::DoesPackageExist(Path);
    }

    bool Open(UWorld& World,int32 Key,bool bNumberedEntry)
    {
        if(!HasDistrict(Key))return false;
        FString Options=Key==0?TEXT(""):Key==5?TEXT("StructuresGallery=1?SP5AuthoredLights=1"):TEXT("StructuresGallery=1");
        const auto* Controller=World.GetFirstPlayerController();
        const auto* Walker=Controller?Controller->GetPawn<ACharacter>():nullptr;
        // Maps without native C keep carrying the incoming gallery selection.
        const bool bRelay=Walker && Walker->ActorHasTag(RelayTrackedTag)?IsRelayBody(*Walker):IncomingRelay(World);
        const auto AppendOption=[&](const TCHAR* Option)
        {
            if (!Options.IsEmpty()) Options.AppendChar(TEXT('?'));
            Options+=Option;
        };
        AppendOption(ContinueHidOption);
        if (bNumberedEntry) AppendOption(NumberedEntry);
        if (bRelay) AppendOption(RelayOption);
        if (MetricsVisible(World)) AppendOption(MetricsOn);
        if (SP7ReduceFlashing(World)) AppendOption(SP7ReduceOn);
        AppendOption(AssetsToday(World) ? AssetsTodayOption : AssetsNewOption);
        if (!GameLampModes(World)) AppendOption(LampModesSteady);
        if (SupportsMetrics(World))
        {
            const auto* Study=World.GetAuthGameMode<AFrontRoomsRunStudyMode>();
            const uint32 Memory=Study ? Study->ReadStudyPreferences().Pack() : SP7StudyMemory(World);
            if (frontrooms::migration::run_study::Preferences::Unpack(Memory))
                AppendOption(*FString::Printf(TEXT("%s%u"),SP7StudyKey,Memory));
        }
        UGameplayStatics::OpenLevel(&World,FName(DistrictPath(Key)),true,Options);
        return true;
    }

    UFrontRoomsStructuresDryHidSession* DryHidSession(UWorld& World, FrontRoomsGalleryDryHid::District District)
    {
        return AttachDryHid(World,District);
    }

    bool NumberedTravelRequested(const APlayerController& Player)
    {
        const auto* World=Player.GetWorld();
        return World && (World->URL.HasOption(TEXT("StructuresGallery")) ||
            UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())==HubPath) && FirstNumberedKey(Player)!=INDEX_NONE;
    }

    bool NumberedArrival(const UWorld& World)
    {
        return FCString::Strcmp(World.URL.GetOption(NumberedEntryKey,TEXT("0")),TEXT("1"))==0;
    }

    bool AssetsToday(const UWorld& World)
    {
        if (const TCHAR* Value = World.URL.GetOption(AssetsKey, nullptr))
            return FCString::Stricmp(Value, TEXT("Today")) == 0;
        return FPlatformMisc::GetEnvironmentVariable(TEXT("FR_STRUCTURES_NEW")) == TEXT("0");
    }

    bool GameLampModes(const UWorld& World)
    {
        return FCString::Stricmp(World.URL.GetOption(LampModesKey,TEXT("Game")),TEXT("Steady"))!=0;
    }

    bool LampModeRequested(const APlayerController& Player)
    {
        const auto* World=Player.GetWorld();
        if (!World || !SupportsMetrics(*World) || AssetsToday(*World) ||
            !Player.WasInputKeyJustPressed(EKeys::Period) ||
            Player.IsInputKeyDown(EKeys::LeftShift) || Player.IsInputKeyDown(EKeys::RightShift)) return false;

        // Keep the Unity keyboard order independent of which delegate Unreal dispatches first.
        return FirstNumberedKey(Player)==INDEX_NONE && !Player.WasInputKeyJustPressed(EKeys::R) &&
            !Player.WasInputKeyJustPressed(EKeys::LeftBracket) && !Player.WasInputKeyJustPressed(EKeys::RightBracket) &&
            !Player.WasInputKeyJustPressed(EKeys::Semicolon) && !Player.WasInputKeyJustPressed(EKeys::Apostrophe) &&
            !Player.WasInputKeyJustPressed(EKeys::Slash) && !Player.WasInputKeyJustPressed(EKeys::Comma) &&
            !Player.WasInputKeyJustPressed(EKeys::Tilde);
    }

    bool MetricsVisible(const UWorld& World)
    {
        return SupportsMetrics(World) && FCString::Strcmp(World.URL.GetOption(MetricsKey,TEXT("0")),TEXT("1"))==0;
    }

    uint32 SP7StudyMemory(const UWorld& World)
    {
        const TCHAR* Value=World.URL.GetOption(SP7StudyKey,TEXT(""));
        TCHAR* End=nullptr;
        const int32 Packed=FCString::Strtoi(Value,&End,10);
        return End!=Value && *End==TEXT('\0') && Packed>0 ? static_cast<uint32>(Packed) : 0;
    }

    bool SP7ReduceFlashing(const UWorld& World)
    {
        return FCString::Strcmp(World.URL.GetOption(SP7ReduceKey,TEXT("0")),TEXT("1"))==0;
    }

    void SetSP7ReduceFlashing(UWorld& World,bool bEnabled)
    {
        // This option lives in the Structures gallery visit, like the Unity district instance.
        // AddOption replaces it in this world without writing the user's game settings.
        World.URL.AddOption(bEnabled?SP7ReduceOn:SP7ReduceOff);
    }

    void BindTravelInput(UInputComponent& Input,APawn& Pawn)
    {
        auto* World=Pawn.GetWorld();
        if (!World) return;
        if (SupportsMetrics(*World))
        {
            // The common world clock also passes through the hub and districts without metal-halide fixtures.
            AttachDryHid(*World,DryHidDistrict(*World));
            FInputKeyBinding Metrics(FInputChord(EKeys::M),IE_Pressed);
            Metrics.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(&Pawn,[&Pawn]
            {
                if (auto* Current=Pawn.GetWorld()) ToggleMetrics(*Current);
            });
            Input.KeyBindings.Add(MoveTemp(Metrics));
            FInputKeyBinding LampMode(FInputChord(EKeys::Period),IE_Pressed);
            LampMode.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(&Pawn,[&Pawn]
            {
                auto* Player=Cast<APlayerController>(Pawn.GetController());
                auto* Current=Pawn.GetWorld();
                if (Player && Current && LampModeRequested(*Player))
                    Current->URL.AddOption(GameLampModes(*Current)?LampModesSteady:LampModesGame);
            });
            Input.KeyBindings.Add(MoveTemp(LampMode));
        }
        if (SupportsMetrics(*World) || World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>() ||
            World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>())
        {
            FInputKeyBinding Assets(FInputChord(EKeys::Semicolon), IE_Pressed);
            Assets.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(&Pawn, [&Pawn]
            {
                auto* Current = Pawn.GetWorld();
                if (!Current) return;
                const bool bNext = !AssetsToday(*Current);
                if (auto* SP2Walker = Cast<AFrontRoomsSP2Walker>(&Pawn))
                {
                    if (!SP2Walker->ToggleSpiralAssets(bNext)) return;
                }
                else if (auto* Mode = Current->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>())
                {
                    auto* Walker = Cast<AFrontRoomsStructuresSP5Walker>(&Pawn);
                    if (!Walker || !Mode->RebuildDryAssets(*Walker, bNext)) return;
                }
                Current->URL.AddOption(bNext ? AssetsTodayOption : AssetsNewOption);
            });
            Input.KeyBindings.Add(MoveTemp(Assets));
        }
        if (!World->URL.HasOption(TEXT("StructuresGallery")) &&
            UWorld::RemovePIEPrefix(World->GetOutermost()->GetName())!=HubPath) return;

        const auto LastDispatch=MakeShared<uint64>(MAX_uint64);
        const auto& Keys=NumberedKeys();
        for (int32 Digit=0;Digit<UE_ARRAY_COUNT(Keys);++Digit)
        {
            for (const FKey& Key : {Keys[Digit].Key,Keys[Digit].Value})
            {
                FInputKeyBinding Binding(FInputChord(Key),IE_Pressed);
                Binding.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(&Pawn,[&Pawn,Digit,LastDispatch]
                {
                    auto* Player=Cast<APlayerController>(Pawn.GetController());
                    if (!Player || !Pawn.GetWorld() || *LastDispatch==GFrameCounter || FirstNumberedKey(*Player)!=Digit)
                        return;
                    *LastDispatch=GFrameCounter;
                    DispatchNumberedKey(Pawn,*Player,Digit);
                });
                Input.KeyBindings.Add(MoveTemp(Binding));
            }
        }
    }
}
