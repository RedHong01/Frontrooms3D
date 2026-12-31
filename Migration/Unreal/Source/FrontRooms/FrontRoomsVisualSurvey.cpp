// Fixed-camera visual survey for the desktop build.
//
// Takes the same first-person poses again and again, once per named set of console
// commands, so two renderer setups can be compared pixel for pixel and millisecond for
// millisecond in one session:
//
//   -FrontRoomsSurvey=<plan.json> -FrontRoomsSurveyOut=<fresh folder>
//   -ExecCmds="FrontRooms.VisualSurvey" [-csvGpuStats]
//
// With -FrontRoomsSurveyInbox=<folder> the game stays open afterwards and runs every new
// <name>.json that appears there into <out>/../<name>, until it finds quit.json or has been
// idle for ten minutes. Starting the game costs far more than taking the pictures.
//
// Plan fields (all optional):
//   start     leave the title, walk through the entrance and let its rooms retire (default true)
//   warm      seconds to wait before the first pose (default 4)
//   move      frames to wait after a teleport (default 240)
//   settle    frames to wait after a variant's commands (default 90)
//   timing    frames of CSV profile per pose and variant (default 0, off)
//   scene     write <pose>__scene.json, an inventory of live lights and meshes (default false)
//   pursuer   keep the pursuer in the world (default false)
//   interface the pictures show what is drawn over the world too (default false)
//   auto      { count, radius, spacing, levels:[cm...] }: find open standing views near the start
//   poses     [{ name, eye:[x,y,z], rot:[pitch,yaw,roll] }]
//   variants  [{ name, do:[commands], undo:[commands], settle }]
//
// poses.json in the output folder repeats the poses actually used, ready to be pasted into
// the next plan.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayActor.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Dom/JsonObject.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/UObjectIterator.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsSurvey, Log, All);

namespace
{
    constexpr double EyeAboveFloor = 162.;

    struct FSurveyPose
    {
        FString Name;
        FVector Eye = FVector::ZeroVector;
        FRotator Rotation = FRotator::ZeroRotator;
    };

    struct FSurveyVariant
    {
        FString Name;
        TArray<FString> Do, Undo;
        int32 Settle = INDEX_NONE;
        double Turn = 0.;
    };

    TArray<TSharedPtr<FJsonValue>> Numbers(const FVector& Value)
    {
        return {MakeShared<FJsonValueNumber>(Value.X), MakeShared<FJsonValueNumber>(Value.Y),
            MakeShared<FJsonValueNumber>(Value.Z)};
    }

    TArray<TSharedPtr<FJsonValue>> Numbers(const FRotator& Value)
    {
        return {MakeShared<FJsonValueNumber>(Value.Pitch), MakeShared<FJsonValueNumber>(Value.Yaw),
            MakeShared<FJsonValueNumber>(Value.Roll)};
    }

    FVector ReadVector(const FJsonObject& Object, const TCHAR* Key)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (!Object.TryGetArrayField(Key, Values) || Values->Num() < 3) return FVector::ZeroVector;
        return FVector((*Values)[0]->AsNumber(), (*Values)[1]->AsNumber(), (*Values)[2]->AsNumber());
    }

    TArray<FString> ReadStrings(const FJsonObject& Object, const TCHAR* Key)
    {
        TArray<FString> Out;
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (Object.TryGetArrayField(Key, Values))
            for (const auto& Value : *Values) Out.Add(Value->AsString());
        return Out;
    }

    bool WriteJson(const FString& Path, const TSharedRef<FJsonObject>& Root)
    {
        FString Text;
        const auto Writer = TJsonWriterFactory<>::Create(&Text);
        return FJsonSerializer::Serialize(Root, Writer) &&
            FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }

    class FVisualSurvey
    {
    public:
        bool Load()
        {
            FString PlanPath, Folder;
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsSurvey="), PlanPath);
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsSurveyOut="), Folder);
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsSurveyInbox="), Inbox);
            return Load(PlanPath, Folder);
        }

        bool Load(const FString& PlanPath, const FString& Folder)
        {
            Out = Folder;
            Poses.Reset();
            Variants.Reset();
            AutoLevels.Reset();
            AutoCount = TimingFrames = PoseIndex = Variant = 0;
            bScene = bPrepared = bInterface = false;
            Idle = false;
            ReadyAt = 0.;
            FString Text;
            TSharedPtr<FJsonObject> Plan;
            if (Out.IsEmpty() || !FFileHelper::LoadFileToString(Text, *PlanPath) ||
                !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Plan) || !Plan)
            {
                UE_LOG(LogFrontRoomsSurvey, Error, TEXT("Survey needs a readable plan and an output folder (%s, %s)."),
                    *PlanPath, *Out);
                return false;
            }
            Out = FPaths::ConvertRelativePathToFull(Out);
            IFileManager::Get().MakeDirectory(*Out, true);
            Plan->TryGetBoolField(TEXT("start"), bStart);
            Plan->TryGetBoolField(TEXT("scene"), bScene);
            Plan->TryGetBoolField(TEXT("pursuer"), bPursuer);
            Plan->TryGetBoolField(TEXT("interface"), bInterface);
            Plan->TryGetNumberField(TEXT("warm"), Warm);
            Plan->TryGetNumberField(TEXT("move"), MoveFrames);
            Plan->TryGetNumberField(TEXT("settle"), SettleFrames);
            Plan->TryGetNumberField(TEXT("timing"), TimingFrames);

            const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
            if (Plan->TryGetArrayField(TEXT("poses"), List))
            {
                for (const auto& Value : *List)
                {
                    const auto& Item = *Value->AsObject();
                    const FVector Turn = ReadVector(Item, TEXT("rot"));
                    Poses.Add({Item.GetStringField(TEXT("name")), ReadVector(Item, TEXT("eye")),
                        FRotator(Turn.X, Turn.Y, Turn.Z)});
                }
            }
            if (Plan->TryGetArrayField(TEXT("variants"), List))
            {
                for (const auto& Value : *List)
                {
                    const auto& Item = *Value->AsObject();
                    auto& Listed = Variants.AddDefaulted_GetRef();
                    Listed.Name = Item.GetStringField(TEXT("name"));
                    Listed.Do = ReadStrings(Item, TEXT("do"));
                    Listed.Undo = ReadStrings(Item, TEXT("undo"));
                    Item.TryGetNumberField(TEXT("settle"), Listed.Settle);
                    Item.TryGetNumberField(TEXT("turn"), Listed.Turn);
                }
            }
            if (Variants.IsEmpty()) Variants.AddDefaulted_GetRef().Name = TEXT("base");
            const TSharedPtr<FJsonObject>* Auto = nullptr;
            if (Plan->TryGetObjectField(TEXT("auto"), Auto))
            {
                (*Auto)->TryGetNumberField(TEXT("count"), AutoCount);
                (*Auto)->TryGetNumberField(TEXT("radius"), AutoRadius);
                (*Auto)->TryGetNumberField(TEXT("spacing"), AutoSpacing);
                const TArray<TSharedPtr<FJsonValue>>* Offsets = nullptr;
                if ((*Auto)->TryGetArrayField(TEXT("levels"), Offsets))
                    for (const auto& Value : *Offsets) AutoLevels.Add(Value->AsNumber());
            }
            if (AutoLevels.IsEmpty()) AutoLevels.Add(0.);
            Deadline = FPlatformTime::Seconds() + 900.;
            return true;
        }

        bool Tick(float)
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (Idle) return Wait();
            if (FPlatformTime::Seconds() > Deadline) return Finish(TEXT("ran out of time"));
            if (!Player || !Viewport->Viewport) return true;
            const double Now = FPlatformTime::Seconds();

            APawn* Pawn = Player->GetPawn();
            auto* Campaign = World->GetAuthGameMode<AFrontRoomsCampaignMode>();
            if (bStart && Campaign && Campaign->IsAtTitle())
            {
                if (Now >= NextStart)
                {
                    Campaign->StartFromTitle(*Player);
                    NextStart = Now + .75;
                }
                return true;
            }
            if (!Pawn || Player->GetViewTarget() != Pawn || !Player->PlayerCameraManager) return true;
            if (ReadyAt == 0.) ReadyAt = Now + Warm;
            if (!bPursuer)
                for (TActorIterator<AFrontRoomsRelayActor> It(World); It; ++It) It->Destroy();
            if (bStart && Campaign && !Enter(*Campaign, *Pawn, Now)) return true;
            if (Now < ReadyAt) return true;

            if (!bPrepared)
            {
                bPrepared = true;
                Player->PlayerCameraManager->GetCameraViewPoint(StartEye, StartTurn);
                if (AutoCount > 0) FindViews(*World, *Pawn);
                if (Poses.IsEmpty()) Poses.Add({TEXT("start"), StartEye, StartTurn});
                SavePoses();
                UE_LOG(LogFrontRoomsSurvey, Display, TEXT("Survey: %d poses, %d variants, start eye %s."),
                    Poses.Num(), Variants.Num(), *StartEye.ToCompactString());
                BeginPose();
            }
            Hold(*Pawn, *Player);
            return Step(*World, *Player, *Viewport);
        }

    private:
        enum class EPhase : uint8 { Move, Settle, Timing, Shoot, Written };
        enum class EEntry : uint8 { Approach, Walk, Seal, Retire, Return, Done };

        // The title's last rooms and their lamps stay in the world until the player has walked
        // through the entrance, the doors have shut and the strip has streamed out. A teleport
        // skips all of that and leaves both sets of lamps on, so walk the way a player would.
        bool Enter(AFrontRoomsCampaignMode& Campaign, APawn& Pawn, double Now)
        {
            auto* Map = Campaign.GetRuntimeWorld();
            if (Entry == EEntry::Done || !Map) return true;
            const FVector Door = Map->GetEntranceWorldLocation();
            const FVector Forward = Map->GetActorForwardVector();
            const auto Place = [&](double Along)
            {
                FVector At = Door + Forward * Along;
                At.Z = Pawn.GetActorLocation().Z;
                Pawn.SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
            };
            const auto Next = [&](EEntry To, double Limit) { Entry = To; EntryLimit = Now + Limit; };
            if (EntryLimit > 0. && Now > EntryLimit)
            {
                UE_LOG(LogFrontRoomsSurvey, Warning, TEXT("Survey entrance step %d timed out; title rooms may still be lit."),
                    static_cast<int32>(Entry));
                Next(EEntry::Done, 0.);
                ReadyAt = Now + Warm;
                return true;
            }
            switch (Entry)
            {
            case EEntry::Approach:
                EntryAlong = -200.;
                Place(EntryAlong);
                Next(EEntry::Walk, 20.);
                return false;
            case EEntry::Walk:
                EntryAlong += FMath::Min(FApp::GetDeltaTime(), .05) * 220.;
                Place(EntryAlong);
                if (EntryAlong >= 450.) Next(EEntry::Seal, 12.);
                return false;
            case EEntry::Seal:
                if (Map->IsEntranceSealed()) Next(EEntry::Retire, 40.);
                return false;
            case EEntry::Retire:
                Place(4.5 * 100. * frontrooms::migration::MapConstants::ChunkCells * frontrooms::migration::MapConstants::CellSizeMeters);
                for (TActorIterator<AFrontRoomsTitleCamera> It(Pawn.GetWorld()); It; ++It) return false;
                Next(EEntry::Return, 10.);
                return false;
            case EEntry::Return:
                Place(450.);
                Next(EEntry::Done, 0.);
                ReadyAt = Now + Warm;
                UE_LOG(LogFrontRoomsSurvey, Display, TEXT("Survey entered the campaign and the title rooms retired."));
                return false;
            default:
                return true;
            }
        }

        void BeginPose()
        {
            Phase = EPhase::Move;
            Frames = MoveFrames;
            Corrections = 0;
            Variant = 0;
        }

        void Hold(APawn& Pawn, APlayerController& Player)
        {
            const auto& Pose = Poses[PoseIndex];
            if (auto* Character = Cast<ACharacter>(&Pawn))
            {
                Character->GetCharacterMovement()->StopMovementImmediately();
                Character->GetCharacterMovement()->DisableMovement();
            }
            // A turn, in degrees a second, ends on the pose in the frame that is photographed.
            FRotator Facing = Pose.Rotation;
            if (Phase == EPhase::Settle) Facing.Yaw -= Variants[Variant].Turn * Frames * FApp::GetDeltaTime();
            Player.SetControlRotation(Facing);
            if (Phase == EPhase::Move)
            {
                if (Frames == MoveFrames) Offset = FVector(0., 0., EyeAboveFloor - 90.);
                // The walking camera adds its own height and sway. Measure it once the pawn stands
                // still and put the eye, not the capsule, on the requested point.
                if (Corrections < 4 && Frames < MoveFrames - 8 && Frames % 8 == 0)
                {
                    FVector Eye;
                    FRotator Turn;
                    Player.PlayerCameraManager->GetCameraViewPoint(Eye, Turn);
                    Offset += Eye - Pose.Eye;
                    ++Corrections;
                }
                Pawn.SetActorLocationAndRotation(Pose.Eye - Offset, FRotator(0., Pose.Rotation.Yaw, 0.), false, nullptr,
                    ETeleportType::TeleportPhysics);
            }
        }

        bool Step(UWorld& World, APlayerController& Player, UGameViewportClient& Client)
        {
            const auto& Pose = Poses[PoseIndex];
            const auto& Setup = Variants[Variant];
            const FString Shot = Out / FString::Printf(TEXT("%s__%s.png"), *Pose.Name, *Setup.Name);
            switch (Phase)
            {
            case EPhase::Move:
                if (--Frames > 0) return true;
                Run(World, Player, Setup.Do);
                Frames = Setup.Settle >= 0 ? Setup.Settle : SettleFrames;
                Phase = EPhase::Settle;
                return true;
            case EPhase::Settle:
                if (--Frames > 0) return true;
#if CSV_PROFILER
                if (TimingFrames > 0)
                {
                    FCsvProfiler::Get()->BeginCapture(-1, Out, FString::Printf(TEXT("%s__%s.csv"), *Pose.Name, *Setup.Name));
                    Frames = TimingFrames;
                    Phase = EPhase::Timing;
                    return true;
                }
#endif
                Phase = EPhase::Shoot;
                return true;
            case EPhase::Timing:
                if (--Frames > 0) return true;
#if CSV_PROFILER
                FCsvProfiler::Get()->EndCapture();
#endif
                Phase = EPhase::Shoot;
                return true;
            case EPhase::Shoot:
                if (FScreenshotRequest::IsScreenshotRequested()) return true;
                if (bScene && Variant == 0) WriteScene(World, Pose.Name);
                FScreenshotRequest::RequestScreenshot(Shot, bInterface, false);
                Frames = 600;
                Phase = EPhase::Written;
                return true;
            case EPhase::Written:
            {
                if (--Frames > 0 && (FScreenshotRequest::IsScreenshotRequested() || IFileManager::Get().FileSize(*Shot) < 1024))
                    return true;
                FVector Eye;
                FRotator Turn;
                Player.PlayerCameraManager->GetCameraViewPoint(Eye, Turn);
                UE_LOG(LogFrontRoomsSurvey, Display, TEXT("Survey shot %s eye %s off %.2f cm rot %s fov %.2f."), *FPaths::GetBaseFilename(Shot),
                    *Eye.ToCompactString(), FVector::Dist(Eye, Pose.Eye), *Turn.ToCompactString(), Player.PlayerCameraManager->GetFOVAngle());
                Run(World, Player, Setup.Undo);
                if (++Variant < Variants.Num())
                {
                    Run(World, Player, Variants[Variant].Do);
                    Frames = Variants[Variant].Settle >= 0 ? Variants[Variant].Settle : SettleFrames;
                    Phase = EPhase::Settle;
                    return true;
                }
                if (++PoseIndex >= Poses.Num()) return Finish(nullptr);
                BeginPose();
                return true;
            }
            }
            return true;
        }

        static void Run(UWorld& World, APlayerController& Player, const TArray<FString>& Commands)
        {
            for (const auto& Command : Commands)
            {
                UE_LOG(LogFrontRoomsSurvey, Display, TEXT("Survey command: %s"), *Command);
                Player.ConsoleCommand(Command, true);
            }
        }

        bool Finish(const TCHAR* Problem)
        {
            if (Problem)
            {
                UE_LOG(LogFrontRoomsSurvey, Error, TEXT("Survey %s at pose %d."), Problem, PoseIndex);
            }
            else
            {
                UE_LOG(LogFrontRoomsSurvey, Display, TEXT("Survey finished."));
            }
            FFileHelper::SaveStringToFile(Problem ? Problem : TEXT("ok"), *(Out / TEXT("done.txt")));
            if (!Inbox.IsEmpty())
            {
                Idle = true;
                IdleUntil = FPlatformTime::Seconds() + 600.;
                return true;
            }
            FPlatformMisc::RequestExit(false);
            return false;
        }

        bool Wait()
        {
            // An idle session leaves the GPU to whoever is measuring.
            FPlatformProcess::Sleep(.12f);
            const double Now = FPlatformTime::Seconds();
            if (Now < NextLook) return true;
            NextLook = Now + .25;
            TArray<FString> Files;
            IFileManager::Get().FindFiles(Files, *(Inbox / TEXT("*.json")), true, false);
            Files.Sort();
            if (Files.Contains(TEXT("quit.json")) || Now > IdleUntil)
            {
                IFileManager::Get().Delete(*(Inbox / TEXT("quit.json")));
                UE_LOG(LogFrontRoomsSurvey, Display, TEXT("Survey closing."));
                FPlatformMisc::RequestExit(false);
                return false;
            }
            if (Files.IsEmpty()) return true;
            const FString Name = FPaths::GetBaseFilename(Files[0]);
            const FString Folder = FPaths::GetPath(Out) / Name;
            const FString Taken = Folder / TEXT("plan.json");
            IFileManager::Get().MakeDirectory(*Folder, true);
            if (!IFileManager::Get().Move(*Taken, *(Inbox / Files[0]))) return true;
            UE_LOG(LogFrontRoomsSurvey, Display, TEXT("Survey takes %s."), *Name);
            if (!Load(Taken, Folder)) Finish(TEXT("could not read its plan"));
            return true;
        }

        void FindViews(UWorld& World, APawn& Pawn)
        {
            struct FCandidate { FVector Eye; double Yaw; double Open; };
            TArray<FCandidate> Found;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsVisualSurvey), false, &Pawn);
            constexpr double Step = 220.;
            constexpr int32 Turns = 36;
            const int32 Reach = FMath::CeilToInt(AutoRadius / Step);
            for (const double Level : AutoLevels)
            for (int32 X = -Reach; X <= Reach; ++X)
            for (int32 Y = -Reach; Y <= Reach; ++Y)
            {
                const FVector Probe = StartEye + FVector(X * Step, Y * Step, Level);
                if (FVector::DistSquared2D(Probe, StartEye) > FMath::Square(AutoRadius)) continue;
                FHitResult Floor, Ceiling;
                if (!World.LineTraceSingleByChannel(Floor, Probe, Probe - FVector(0., 0., 330.), ECC_Visibility, Query) ||
                    Floor.ImpactNormal.Z < .95 || Floor.Distance < 60.) continue;
                const FVector Eye = Floor.ImpactPoint + FVector(0., 0., EyeAboveFloor);
                if (!World.LineTraceSingleByChannel(Ceiling, Eye, Eye + FVector(0., 0., 4000.), ECC_Visibility, Query)) continue;
                if (World.OverlapBlockingTestByChannel(Floor.ImpactPoint + FVector(0., 0., 96.), FQuat::Identity, ECC_Pawn,
                    FCollisionShape::MakeCapsule(38., 88.), Query)) continue;
                double Clear[Turns];
                for (int32 Turn = 0; Turn < Turns; ++Turn)
                {
                    FHitResult Hit;
                    const FVector Way = FRotator(0., Turn * 360. / Turns, 0.).Vector();
                    Clear[Turn] = World.LineTraceSingleByChannel(Hit, Eye, Eye + Way * 4000., ECC_Visibility, Query)
                        ? Hit.Distance : 0.; // An open ray left the level.
                }
                int32 Best = 0;
                double BestOpen = 0.;
                for (int32 Turn = 0; Turn < Turns; ++Turn)
                {
                    double Open = 0., Near = BIG_NUMBER;
                    for (int32 Side = -4; Side <= 4; ++Side)
                    {
                        const double Range = Clear[(Turn + Side + Turns) % Turns];
                        Open += FMath::Min(Range, 2200.);
                        Near = FMath::Min(Near, Range);
                    }
                    if (Near > 140. && Open > BestOpen) { BestOpen = Open; Best = Turn; }
                }
                if (BestOpen > 0.) Found.Add({Eye, Best * 360. / Turns, BestOpen});
            }
            Found.Sort([](const FCandidate& A, const FCandidate& B) { return A.Open > B.Open; });
            int32 Added = 0;
            TArray<FVector> Taken;
            for (const auto& Candidate : Found)
            {
                if (Added >= AutoCount) break;
                if (Taken.ContainsByPredicate([&](const FVector& Other) {
                    return FVector::DistSquared(Other, Candidate.Eye) < FMath::Square(AutoSpacing); })) continue;
                Taken.Add(Candidate.Eye);
                Poses.Add({FString::Printf(TEXT("auto%02d"), ++Added), Candidate.Eye,
                    FRotator(-4., FRotator::NormalizeAxis(Candidate.Yaw), 0.)});
            }
            UE_LOG(LogFrontRoomsSurvey, Display, TEXT("Survey found %d standing views, kept %d."), Found.Num(), Added);
        }

        void SavePoses() const
        {
            const auto Root = MakeShared<FJsonObject>();
            TArray<TSharedPtr<FJsonValue>> List;
            for (const auto& Pose : Poses)
            {
                const auto Item = MakeShared<FJsonObject>();
                Item->SetStringField(TEXT("name"), Pose.Name);
                Item->SetArrayField(TEXT("eye"), Numbers(Pose.Eye));
                Item->SetArrayField(TEXT("rot"), Numbers(Pose.Rotation));
                List.Add(MakeShared<FJsonValueObject>(Item));
            }
            Root->SetArrayField(TEXT("poses"), List);
            WriteJson(Out / TEXT("poses.json"), Root);
        }

        void WriteScene(const UWorld& World, const FString& Pose) const
        {
            const auto Root = MakeShared<FJsonObject>();
            TArray<TSharedPtr<FJsonValue>> Lights;
            for (TObjectIterator<ULightComponent> It; It; ++It)
            {
                const auto* Light = *It;
                if (Light->GetWorld() != &World || !Light->IsRegistered()) continue;
                const auto Item = MakeShared<FJsonObject>();
                Item->SetStringField(TEXT("class"), Light->GetClass()->GetName());
                Item->SetStringField(TEXT("owner"), GetNameSafe(Light->GetOwner()));
                Item->SetStringField(TEXT("name"), Light->GetName());
                Item->SetArrayField(TEXT("at"), Numbers(Light->GetComponentLocation()));
                Item->SetArrayField(TEXT("rot"), Numbers(Light->GetComponentRotation()));
                Item->SetBoolField(TEXT("visible"), Light->IsVisible() && Light->bAffectsWorld);
                Item->SetNumberField(TEXT("intensity"), Light->Intensity);
                Item->SetNumberField(TEXT("brightness"), Light->ComputeLightBrightness());
                Item->SetNumberField(TEXT("indirect"), Light->IndirectLightingIntensity);
                Item->SetNumberField(TEXT("volumetric"), Light->VolumetricScatteringIntensity);
                Item->SetBoolField(TEXT("shadow"), Light->CastShadows && Light->CastDynamicShadows);
                Item->SetBoolField(TEXT("gi"), Light->bAffectGlobalIllumination);
                Item->SetBoolField(TEXT("reflect"), Light->bAffectReflection);
                Item->SetStringField(TEXT("color"), Light->GetLightColor().ToString());
                Item->SetStringField(TEXT("function"), GetNameSafe(Light->LightFunctionMaterial));
                if (const auto* Local = Cast<ULocalLightComponent>(Light))
                {
                    Item->SetStringField(TEXT("units"), StaticEnum<ELightUnits>()->GetNameStringByValue(static_cast<int64>(Local->IntensityUnits)));
                    Item->SetNumberField(TEXT("range"), Local->AttenuationRadius);
                }
                if (const auto* Point = Cast<UPointLightComponent>(Light))
                {
                    Item->SetNumberField(TEXT("sourceRadius"), Point->SourceRadius);
                    Item->SetNumberField(TEXT("sourceLength"), Point->SourceLength);
                    Item->SetBoolField(TEXT("inverseSquare"), Point->bUseInverseSquaredFalloff);
                }
                if (const auto* Spot = Cast<USpotLightComponent>(Light))
                {
                    Item->SetNumberField(TEXT("inner"), Spot->InnerConeAngle);
                    Item->SetNumberField(TEXT("outer"), Spot->OuterConeAngle);
                }
                if (const auto* Rect = Cast<URectLightComponent>(Light))
                {
                    Item->SetNumberField(TEXT("width"), Rect->SourceWidth);
                    Item->SetNumberField(TEXT("height"), Rect->SourceHeight);
                }
                Lights.Add(MakeShared<FJsonValueObject>(Item));
            }
            Root->SetArrayField(TEXT("lights"), Lights);

            struct FGroup
            {
                FString Class, Mesh, Materials;
                int32 Components = 0, Visible = 0, Instances = 0, Triangles = 0, Lods = 0;
                bool bNanite = false, bShadow = false, bGI = false, bRayTraced = false, bDistanceField = false, bCards = false;
                double Largest = 0.;
            };
            TMap<FString, FGroup> Groups;
            for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
            {
                const auto* Part = *It;
                if (Part->GetWorld() != &World || !Part->IsRegistered()) continue;
                const auto* Static = Cast<UStaticMeshComponent>(Part);
                const auto* Dynamic = Cast<UDynamicMeshComponent>(Part);
                const auto* Skinned = Cast<USkinnedMeshComponent>(Part);
                if (!Static && !Dynamic && !Skinned) continue;
                const UObject* Asset = Static ? static_cast<const UObject*>(Static->GetStaticMesh())
                    : Skinned ? static_cast<const UObject*>(Skinned->GetSkinnedAsset()) : nullptr;
                const UMaterialInterface* Material = Part->GetMaterial(0);
                const FString Key = Part->GetClass()->GetName() + TEXT("|") + GetPathNameSafe(Asset) + TEXT("|") + GetNameSafe(Material);
                auto& Group = Groups.FindOrAdd(Key);
                Group.Class = Part->GetClass()->GetName();
                Group.Mesh = GetPathNameSafe(Asset);
                Group.Materials = GetNameSafe(Material);
                ++Group.Components;
                Group.Visible += Part->IsVisible();
                Group.bShadow |= Part->CastShadow != 0;
                Group.bGI |= Part->bAffectDynamicIndirectLighting != 0;
                Group.bRayTraced |= Part->bVisibleInRayTracing != 0;
                Group.bDistanceField |= Part->bAffectDistanceFieldLighting != 0;
                Group.Largest = FMath::Max(Group.Largest, Part->Bounds.SphereRadius);
                if (const auto* Many = Cast<UInstancedStaticMeshComponent>(Part)) Group.Instances += Many->GetInstanceCount();
                else ++Group.Instances;
                if (Static && Static->GetStaticMesh())
                {
                    Group.bNanite = Static->GetStaticMesh()->HasValidNaniteData();
                    Group.Triangles = Static->GetStaticMesh()->GetNumTriangles(0);
                    Group.Lods = Static->GetStaticMesh()->GetNumLODs();
                    const auto* Data = Static->GetStaticMesh()->GetRenderData();
                    Group.bCards = Data && Data->LODResources.Num() > 0 && Data->LODResources[0].CardRepresentationData != nullptr;
                }
                if (Dynamic)
                    Dynamic->ProcessMesh([&Group](const UE::Geometry::FDynamicMesh3& Mesh) { Group.Triangles += Mesh.TriangleCount(); });
            }
            TArray<TSharedPtr<FJsonValue>> Meshes;
            for (const auto& Pair : Groups)
            {
                const auto& Group = Pair.Value;
                const auto Item = MakeShared<FJsonObject>();
                Item->SetStringField(TEXT("class"), Group.Class);
                Item->SetStringField(TEXT("mesh"), Group.Mesh);
                Item->SetStringField(TEXT("material"), Group.Materials);
                Item->SetNumberField(TEXT("components"), Group.Components);
                Item->SetNumberField(TEXT("visible"), Group.Visible);
                Item->SetNumberField(TEXT("instances"), Group.Instances);
                Item->SetNumberField(TEXT("triangles"), Group.Triangles);
                Item->SetNumberField(TEXT("lods"), Group.Lods);
                Item->SetBoolField(TEXT("nanite"), Group.bNanite);
                Item->SetBoolField(TEXT("cards"), Group.bCards);
                Item->SetBoolField(TEXT("shadow"), Group.bShadow);
                Item->SetBoolField(TEXT("gi"), Group.bGI);
                Item->SetBoolField(TEXT("rayTraced"), Group.bRayTraced);
                Item->SetBoolField(TEXT("distanceField"), Group.bDistanceField);
                Item->SetNumberField(TEXT("largestRadius"), Group.Largest);
                Meshes.Add(MakeShared<FJsonValueObject>(Item));
            }
            Root->SetArrayField(TEXT("meshes"), Meshes);
            WriteJson(Out / (Pose + TEXT("__scene.json")), Root);
        }

        FString Out, Inbox;
        bool Idle = false;
        double IdleUntil = 0., NextLook = 0.;
        TArray<FSurveyPose> Poses;
        TArray<FSurveyVariant> Variants;
        TArray<double> AutoLevels;
        bool bStart = true, bScene = false, bPursuer = false, bInterface = false, bPrepared = false;
        double Warm = 4., AutoRadius = 3000., AutoSpacing = 700.;
        double Deadline = 0., NextStart = 0., ReadyAt = 0., EntryLimit = 0., EntryAlong = 0.;
        EEntry Entry = EEntry::Approach;
        int32 MoveFrames = 240, SettleFrames = 90, TimingFrames = 0, AutoCount = 0;
        int32 PoseIndex = 0, Variant = 0, Frames = 0, Corrections = 0;
        EPhase Phase = EPhase::Move;
        FVector StartEye = FVector::ZeroVector, Offset = FVector::ZeroVector;
        FRotator StartTurn = FRotator::ZeroRotator;
    };

    FAutoConsoleCommand SurveyCommand(TEXT("FrontRooms.VisualSurvey"),
        TEXT("Photograph and time fixed first-person poses from the plan given by -FrontRoomsSurvey=, then quit."),
        FConsoleCommandDelegate::CreateLambda([]
        {
            const auto Survey = MakeShared<FVisualSurvey>();
            if (!Survey->Load())
            {
                FPlatformMisc::RequestExit(false);
                return;
            }
            FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
                [Survey](float Seconds) { return Survey->Tick(Seconds); }));
        }));
}

#endif
