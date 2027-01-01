#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsWalkableStairScene.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsStreamedWindow.h"
#include "FrontRoomsStationAnnunciatorArt.h"
#include "FrontRoomsStationBusinessHoursArt.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationKeyPlateArt.h"
#include "FrontRoomsStationPaperArt.h"
#include "FrontRoomsStationPaperDateGeometry.h"
#include "FrontRoomsStationPaperDateOverlay.h"
#include "FrontRoomsStationPaperDates.h"
#include "FrontRoomsViewportAudit.h"
#include "../../../UnrealCore/FrontRoomsRoomFurnishing.hpp"

#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/SecureHash.h"

namespace
{
    using namespace frontrooms::migration;

    bool Aim(AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player,
        FVector FloorPoint, FVector LookAt, const AActor* RequiredTarget, const UPrimitiveComponent* RequiredComponent = nullptr,
        FAutomationTestBase* Diagnostic = nullptr, double RayReach = 0., double MinGroundNormal = .9)
    {
        auto& World = *Pawn.GetWorld();
        const auto* Capsule = Pawn.GetCapsuleComponent();
        const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsAuditPose), false, &Pawn);
        FHitResult Floor;
        if (!World.LineTraceSingleByChannel(Floor, FloorPoint + FVector::UpVector * 70.,
            FloorPoint - FVector::UpVector * 50., ECC_Pawn, Query) || Floor.ImpactNormal.Z < MinGroundNormal)
        {
            if (Diagnostic) Diagnostic->AddInfo(FString::Printf(TEXT("EXIT floor probe %s hit %s, Up=%.3f."),
                *FloorPoint.ToCompactString(), *GetNameSafe(Floor.GetComponent()), Floor.ImpactNormal.Z));
            return false;
        }
        const FVector Start(FloorPoint.X, FloorPoint.Y, Floor.ImpactPoint.Z + HalfHeight + 2.2);
        const FCollisionShape Body = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
        if (World.OverlapBlockingTestByChannel(Start, FQuat::Identity, ECC_Pawn, Body, Query))
        {
            if (Diagnostic) Diagnostic->AddInfo(FString::Printf(TEXT("EXIT capsule is blocked at %s."), *Start.ToCompactString()));
            return false;
        }
        const FVector Eye(Start.X, Start.Y, Floor.ImpactPoint.Z + 162.);
        if (RequiredTarget || RequiredComponent)
        {
            FHitResult Hit;
            const FVector Direction = (LookAt - Eye).GetSafeNormal();
            const FVector End = RayReach > 0. ? Eye + Direction * RayReach : LookAt + Direction * 6.;
            if (!World.LineTraceSingleByChannel(Hit, Eye, End,
                ECC_Visibility, Query) || (RequiredTarget && Hit.GetActor() != RequiredTarget) ||
                (RequiredComponent && Hit.GetComponent() != RequiredComponent))
            {
                if (Diagnostic) Diagnostic->AddInfo(FString::Printf(TEXT("EXIT view from %s hit %s instead of %s."),
                    *Eye.ToCompactString(), *GetNameSafe(Hit.GetActor()), *GetNameSafe(RequiredTarget)));
                return false;
            }
        }
        Pawn.GetCharacterMovement()->StopMovementImmediately();
        const FRotator View = (LookAt - Eye).Rotation();
        if (!Pawn.SetActorLocationAndRotation(Start, FRotator(0., View.Yaw, 0.), false, nullptr,
            ETeleportType::TeleportPhysics)) return false;
        Player.SetControlRotation(View);
        return true;
    }

    bool Office(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
        APlayerController& Player)
    {
        FFrontRoomsModuleCatalog Catalog;
        FString Error;
        if (!FFrontRoomsModuleCatalog::Load(FFrontRoomsModuleCatalog::DefaultPath(), Catalog, Error)) return false;
        MapGenerator Generator(Catalog.Settings(Map.Seed), Catalog.Modules);
        for (int32 Y = -5; Y <= 5; ++Y)
        {
            for (int32 X = -5; X <= 5; ++X)
            {
                const auto Chunk = Generator.Generate({X, Y}, 0, 1);
                for (size_t Room = 0; Room < Chunk.rooms.size(); ++Room)
                {
                    const auto Plan = PlanRoomFurnishing(Generator, Chunk, Room);
                    if (Plan.kind != RoomFillKind::Office || Plan.floor.maxX - Plan.floor.minX < 8.8f ||
                        Plan.floor.maxZ - Plan.floor.minZ < 8.8f) continue;
                    const auto Local = [&](double East, double North, double Z) {
                        return Map.GetActorTransform().TransformPosition(
                            FVector(Y * 2400. + North * 100., X * 2400. + East * 100., Z));
                    };
                    const FVector Centre = Local((Plan.floor.minX + Plan.floor.maxX) * .5,
                        (Plan.floor.minZ + Plan.floor.maxZ) * .5, 140.);
                    if (!Map.RefreshAtWorldLocation(Centre)) continue;
                    TInlineComponentArray<UStaticMeshComponent*> Props(&Map);
                    if (!Props.ContainsByPredicate([&](const UStaticMeshComponent* Part) {
                        return Part && Part->ComponentHasTag(TEXT("FrontRooms.OfficeFurniture")) &&
                            FVector::DistSquared2D(Part->GetComponentLocation(), Centre) < FMath::Square(800.);
                    })) continue;
                    for (const auto East : {Plan.floor.minX + 1.1, Plan.floor.maxX - 1.1})
                    for (const auto North : {Plan.floor.minZ + 1.1, Plan.floor.maxZ - 1.1})
                        if (Aim(Pawn, Player, Local(East, North, 0.), Centre, nullptr)) return true;
                }
            }
        }
        return false;
    }

    bool Window(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
        APlayerController& Player)
    {
        TArray<AFrontRoomsStreamedWindow*> Candidates;
        for (TActorIterator<AFrontRoomsStreamedWindow> It(Pawn.GetWorld()); It; ++It)
            if (!It->IsOpen() && It->HasAuthoredFrame() && Map.FindLoadedWindow(It->GetEdgeKey()) == *It)
                Candidates.Add(*It);
        Candidates.Sort([](const AFrontRoomsStreamedWindow& A, const AFrontRoomsStreamedWindow& B) {
            const auto X = A.GetEdgeKey(), Y = B.GetEdgeKey();
            if (X.Cell.X != Y.Cell.X) return X.Cell.X < Y.Cell.X;
            if (X.Cell.Y != Y.Cell.Y) return X.Cell.Y < Y.Cell.Y;
            return !X.bNorth && Y.bNorth;
        });
        for (const auto* Window : Candidates)
        {
            const auto Forward = Window->GetActorForwardVector();
            const auto Across = Window->GetActorRightVector();
            for (const double Side : {-1., 1.})
            for (const double Shift : {0., -42., 42.})
            {
                const FVector Feet = Window->GetActorLocation() + Forward * (Side * 136.) + Across * Shift;
                if (Aim(Pawn, Player, Feet, Window->OpeningCenterWorld(), Window)) return true;
            }
        }
        return false;
    }

    bool ReceptionKey(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
        APlayerController& Player)
    {
        const auto* Station = Map.GetOpeningStation();
        const auto* Target = Station ? Station->KeyTarget.Get() : nullptr;
        if (!Target) return false;
        const FVector Key = Target->Bounds.Origin;
        for (const double Side : {-1., 1.})
        for (const double Across : {.0, -36., 36.})
        {
            const FVector Stand(Key.X + Side * 185., Key.Y + Across, Map.GetActorLocation().Z);
            if (Aim(Pawn, Player, Stand, Key, nullptr, Target)) return true;
        }
        return false;
    }

    bool CheckStationPaperDateOverlays(AFrontRoomsProceduralWorld& Map, const FFrontRoomsStationEnvironment& Station,
        FAutomationTestBase& Test)
    {
        using namespace FrontRoomsStationPaperDateGeometry;
        using namespace FrontRoomsStationPaperDateOverlay;

        FDateTime Clock(2026, 12, 6, 7);
        FString Override;
        if (FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditPaperDateClock="), Override) &&
            !Test.TestTrue(TEXT("The optional date proof clock is ISO-8601"), FDateTime::ParseIso8601(*Override, Clock)))
            return false;
        Map.RefreshStationPaperDateStamp(Clock);

        if (!Test.TestTrue(TEXT("The actual live campaign mounts the three dated fields after handoff"),
            Station.PaperDateStamp == FrontRoomsStationPaperDates::DateStamp(Clock) && Station.PaperDateOverlays.Num() == 3))
        {
            Test.AddError(TEXT("Station paper overlay assets are missing, invalid or did not project onto all three imported LOD0 sheets."));
            return false;
        }

        bool bPass = true;
        for (const auto& Mount : Mounts)
        {
            const FName Slot(Mount.DateSlot);
            const auto* Found = Station.PaperDateOverlays.FindByPredicate([Slot](const auto& Entry) {
                return Entry.IsValid() && Entry->ComponentHasTag(Slot);
            });
            const auto* Overlay = Found ? Cast<UDynamicMeshComponent>(Found->Get()) : nullptr;
            const auto* Parent = Overlay ? Cast<UStaticMeshComponent>(Overlay->GetAttachParent()) : nullptr;
            const auto* Lod0 = Parent ? Parent->GetStaticMesh().Get() : nullptr;
            if (!Test.TestTrue(FString::Printf(TEXT("%s uses its own visible LOD0 paper with no collision or shadow"), Mount.DateSlot),
                Overlay && Parent && Lod0 && Lod0->GetPathName() == SourceMeshPath(Mount.Kit) &&
                Overlay->GetOwner() == &Map && Overlay->IsRegistered() && Overlay->ShouldRender() == Parent->ShouldRender() &&
                Overlay->ComponentHasTag(ComponentTag) && Overlay->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                !Overlay->CastShadow && Station.PaperPrints.ContainsByPredicate([Parent](const auto& Paper) { return Paper.Get() == Parent; })))
            {
                bPass = false;
                continue;
            }
            const auto* Grid = Overlay->GetMesh();
            const auto* Material = Overlay->GetMaterial(0);
            UTexture* DateTexture = nullptr;
            const bool bBound = Material && GetPathNameSafe(Material->GetMaterial()) == MaterialPath &&
                Material->GetTextureParameterValue(FMaterialParameterInfo(TextureParameter), DateTexture);
            const auto* Pixels = Cast<UTexture2D>(DateTexture);
            bPass &= Test.TestTrue(FString::Printf(TEXT("%s has the projected 9×3 grid and exact opaque date texture dimensions"), Mount.DateSlot),
                Grid && Grid->VertexCount() == 27 && Grid->TriangleCount() == 32 &&
                bBound && Pixels && Pixels->SRGB && Pixels->NeverStream && Pixels->Filter == TF_Trilinear &&
                Pixels->GetSizeX() == Mount.DateRect.Width() && Pixels->GetSizeY() == Mount.DateRect.Height());
            Test.AddInfo(FString::Printf(TEXT("Actual campaign %s: stamp %s, projection %s at %s."),
                Mount.DateSlot, *Station.PaperDateStamp, *Lod0->GetPathName(), *Overlay->Bounds.Origin.ToCompactString()));
        }
        return bPass;
    }

    bool StationPaper(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
        APlayerController& Player, FAutomationTestBase& Test)
    {
        using namespace FrontRoomsStationPaperArt;
        const auto* Station = Map.GetOpeningStation();
        if (!Test.TestTrue(TEXT("The actual Level 0 opening owns its mounted station paper"), Station && Map.GetOpeningFloor() == 1))
            return false;

        static const TCHAR* const AllPaper[] = {
            TEXT("Kit_KeyCabinet_Putty"), TEXT("Kit_Clipboard_Wall"), TEXT("Kit_RegisterBook"), TEXT("Kit_TentCard"),
            TEXT("Kit_BinderPostOrders"), TEXT("Kit_Clipboard"), TEXT("Kit_DeskBlotter"), TEXT("Kit_NoticeBoard")
        };
        static const TCHAR* const OneCard[] = {TEXT("Kit_TentCard")};
        // With the terminal behind the counter the card is the only paper left in the room, and nothing on it has a date.
        const bool bCard = Map.Rules.bDeskTerminal;
        const auto Kits = bCard ? TConstArrayView<const TCHAR*>(OneCard) : TConstArrayView<const TCHAR*>(AllPaper);
        const FString Language = FrontRoomsPhoneText::Language();
        const FSoftObjectPath ExpectedMaterial = MaterialPath(Language);
        const FSoftObjectPath ExpectedTexture = TexturePath(Language, 0);
        const FSoftObjectPath SharedWear(TEXT("/Game/FrontRooms/UnityImported/Textures/MacroWear_M.MacroWear_M"));
        const UStaticMeshComponent* Subject = nullptr;
        UTexture2D* VerifiedPaper = nullptr;
        for (const TCHAR* Kit : Kits)
        {
            const FString Name = FString::Printf(TEXT("%s_%s_LOD0"), Kit, Kit);
            const UStaticMeshComponent* Mounted = nullptr;
            int32 Count = 0;
            for (const auto& Entry : Station->Components)
            {
                const auto* Component = Cast<UStaticMeshComponent>(Entry.Get());
                const UStaticMesh* Mesh = Component ? Component->GetStaticMesh().Get() : nullptr;
                if (Mesh && Mesh->GetName() == Name)
                {
                    Mounted = Component;
                    ++Count;
                }
            }
            if (!Test.TestTrue(FString::Printf(TEXT("The live station mounts one original %s"), Kit),
                Count == 1 && Mounted->GetOwner() == &Map && Mounted->IsRegistered() && Mounted->ShouldRender())) continue;

            const auto& Slots = Mounted->GetStaticMesh()->GetStaticMaterials();
            const int32 Slot = Mounted->GetMaterialIndex(SlotName);
            const auto* Material = Slots.IsValidIndex(Slot) ? Mounted->GetMaterial(Slot) : nullptr;
            if (!Test.TestTrue(FString::Printf(TEXT("%s uses the selected flat print in the stock paper slot"), Kit),
                Material && GetPathNameSafe(Slots[Slot].MaterialInterface.Get()) == EnglishMaterialPath &&
                FSoftObjectPath(Material) == ExpectedMaterial)) continue;
            TArray<UTexture*> Textures;
            Material->GetUsedTextures(Textures);
            const auto* Source = Textures.FindByPredicate([&](const UTexture* Texture) {
                return Texture && Texture->NeverStream && FSoftObjectPath(Texture) == ExpectedTexture;
            });
            auto* Print = Source ? Cast<UTexture2D>(*Source) : nullptr;
            Test.TestTrue(FString::Printf(TEXT("%s uses the localized albedo and original MacroWear_M"), Kit),
                Print && Textures.ContainsByPredicate([&](const UTexture* Texture) {
                    return Texture && FSoftObjectPath(Texture) == SharedWear;
                }));
            if (Print) VerifiedPaper = Print;
            if (FStringView(Kit).Equals(bCard ? TEXTVIEW("Kit_TentCard") : TEXTVIEW("Kit_Clipboard_Wall"), ESearchCase::CaseSensitive))
                Subject = Mounted;
            Test.AddInfo(FString::Printf(TEXT("Station paper %s uses %s in slot %d at %s."), Kit,
                *ExpectedMaterial.ToString(), Slot, *Mounted->GetComponentLocation().ToCompactString()));
        }

#if WITH_EDITOR
        if (Language == TEXT("zh-Hans") && Test.TestNotNull(TEXT("The native Simplified Chinese sheet is loaded"), VerifiedPaper))
        {
            // The card's new words came with a new sheet, whose smaller sizes are made from it, each pixel the mean of four.
            const auto& Source = VerifiedPaper->Source;
            Test.TestTrue(TEXT("The native Simplified Chinese sheet is whole, in sRGB, with a complete Box chain"),
                VerifiedPaper->SRGB && VerifiedPaper->MipGenSettings == TMGS_SimpleAverage &&
                Source.GetSizeX() == 4096 && Source.GetSizeY() == 4096 && VerifiedPaper->GetNumMips() == 13);
        }
#endif

        if (bCard) Test.TestTrue(TEXT("No paper with a date is left in the room"), Station->PaperDateOverlays.IsEmpty());
        else if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestStationPaperDates")) &&
            !CheckStationPaperDateOverlays(Map, *Station, Test)) return false;
        if (!Subject || !VerifiedPaper) return false;
        const FVector Centre = Subject->Bounds.Origin;
        const FVector Front = Subject->GetForwardVector();
        const FVector Side = Subject->GetRightVector();
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsAuditStationPaper), false, &Pawn);
        for (const double Range : {85., 115., 145.})
        for (const double Across : {0., -18., 18., -36., 36.})
        {
            FVector Feet = Centre + Front * Range + Side * Across;
            Feet.Z = Map.GetActorLocation().Z;
            if (!Pawn.GetWorld()->LineTraceTestByChannel(
                Feet + FVector::UpVector * 162., Centre + Front, ECC_Visibility, Query) &&
                Aim(Pawn, Player, Feet, Centre, nullptr)) return true;
        }
        return false;
    }

    FVector ExitThreshold(const AFrontRoomsProceduralWorld& Map, FVector& Into)
    {
        const auto Edge = Map.GetExitDoorEdge();
        const auto MapPose = Map.GetActorTransform();
        Into = MapPose.TransformVectorNoScale(Edge.bNorth ? FVector::ForwardVector : FVector::RightVector);
        constexpr double Cell = MapConstants::CellSizeMeters * 100.;
        return MapPose.TransformPosition(FVector((Edge.Cell.Y + (Edge.bNorth ? 1. : .5)) * Cell,
            (Edge.Cell.X + (Edge.bNorth ? .5 : 1.)) * Cell, 0.));
    }

    bool Exit(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
        APlayerController& Player, FAutomationTestBase& Test)
    {
        const auto Edge = Map.GetExitDoorEdge();
        const auto* Gate = Map.GetExitInteraction();
        if (!Test.TestTrue(TEXT("The pinned Floor 1 EXIT has its original locked door and key rule"),
            Gate && Gate->IsExitDoor(Edge) && Gate->HasFloorKeyRule() && Gate->IsDoorLocked(Edge))) return false;

        // The authored EXIT is reached from the low cell of the canonical edge.
        // Both a stairwell and the existing vestibule use this map-side door.
        FVector Into;
        const FVector Threshold = ExitThreshold(Map, Into);
        if (!Test.TestTrue(TEXT("Stream the actual EXIT approach"), Map.RefreshAtWorldLocation(Threshold - Into * 105.)))
            return false;
        const auto* Door = Map.FindLoadedDoor(Edge);
        if (!Test.TestTrue(TEXT("The production EXIT leaf is closed and locked"),
            Door && Door->IsOpeningLocked() && !Door->IsPassable())) return false;

        // FrontRoomsExitSmoke::DescendFloor's validated lock ray is 105 cm
        // from the leaf's source latch at local (55, 0, 110).
        const FVector Leaf = Door->GetActorTransform().TransformPosition(FVector(55., 0., 110.));
        const FVector Across = FVector::CrossProduct(FVector::UpVector, Into);
        const FVector Anchor(Leaf.X, Leaf.Y, Threshold.Z);
        for (const double Distance : {105., 145., 185.})
        for (const double Offset : {0., -36., 36.})
            if (Aim(Pawn, Player, Anchor - Into * Distance + Across * Offset, Leaf, Door, nullptr, &Test,
                AFrontRoomsStreamedDoor::Reach))
                return true;
        return false;
    }


    bool ExitSignFrame(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
        APlayerController& Player, FAutomationTestBase& Test)
    {
        if (!Exit(Map, Pawn, Player, Test)) return false;

        const auto* Environment = Map.GetExitEnvironment();
        const auto* Sign = Environment ? Environment->ExitSign.Get() : nullptr;
        if (!Test.TestTrue(TEXT("The campaign exit has its live authored sign"),
            Sign && Sign->IsRegistered() && Sign->IsVisible() && Sign->GetStaticMesh())) return false;

        const FString Locale = FrontRoomsPhoneText::Language().Replace(TEXT("-"), TEXT("_"));
        const FString Folder = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/ExitSign/") + Locale + TEXT("/");
        bool bHasLocaleFace = false;
        for (int32 Slot = 0; Slot < Sign->GetNumMaterials(); ++Slot)
        {
            auto* Material = Sign->GetMaterial(Slot);
            if (Material && Material->GetOutermost()->GetName() == Folder + TEXT("M_ExitSign_Face"))
                bHasLocaleFace = true;
        }
        if (!Test.TestTrue(TEXT("The actual exit uses the selected language's printed sign face"), bHasLocaleFace))
            return false;

        Player.SetControlRotation((Sign->Bounds.Origin - Pawn.GetPawnViewLocation()).Rotation());
        return true;
    }

    bool AimAtStairKey(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
        APlayerController& Player, FAutomationTestBase& Test)
    {
        const auto* ExitEnvironment = Map.GetExitEnvironment();
        const auto* Station = Map.GetOpeningStation();
        if (!ExitEnvironment || !Station || !ExitEnvironment->StairKeyTarget.IsValid()) return false;
        const auto* Target = ExitEnvironment->StairKeyTarget.Get();
        const FVector Key = Target->Bounds.Origin;
        const FVector Forward = Station->FloorKeyPose.GetRotation().GetForwardVector();
        const FVector Right = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
        for (const auto Direction : {Forward, -Forward, Right, -Right})
        {
            FVector Feet = Key + Direction * 75.;
            Feet.Z = Map.GetActorLocation().Z;
            if (Aim(Pawn, Player, Feet, Key, nullptr, Target, &Test, AFrontRoomsStreamedDoor::Reach)) return true;
        }
        return false;
    }

    bool ContactExitDoor(AFrontRoomsStreamedDoor& Door)
    {
        const auto Hinge = Door.GetActorTransform();
        for (const double Side : {1., -1.})
            if (Door.TryBodyOpen(Hinge.TransformPosition(FVector(50., Side * 40., 0.)),
                Hinge.TransformVectorNoScale(FVector(0., -Side * 25., 0.)), .10f, false, 1.f))
                return true;
        return false;
    }

    struct FMountedStationKeyPlate
    {
        const UStaticMeshComponent* Component = nullptr;
        int32 Slot = INDEX_NONE;
        FVector2D CentrePixel = FVector2D::ZeroVector;
        double KeyDistanceSquared = 0.;
    };

    TOptional<FMountedStationKeyPlate> FindMountedStationKeyPlate(const AFrontRoomsProceduralWorld& Map,
        APlayerController& Player)
    {
        const auto* Station = Map.GetOpeningStation();
        const auto* Exit = Map.GetExitEnvironment();
        const auto* Target = Exit ? Exit->StairKeyTarget.Get() : nullptr;
        int32 ViewWidth = 0, ViewHeight = 0;
        Player.GetViewportSize(ViewWidth, ViewHeight);
        if (!Station || !Target || ViewWidth <= 0 || ViewHeight <= 0) return {};

        TOptional<FMountedStationKeyPlate> Nearest;
        for (const auto& Entry : Station->KeyPlates)
        {
            const auto* Part = Entry.Get();
            const UStaticMesh* Mesh = Part ? Part->GetStaticMesh().Get() : nullptr;
            if (!Mesh || !Part->IsRegistered() || !Part->IsVisible() || Part->GetWorld() != Map.GetWorld() ||
                !Mesh->GetName().Contains(TEXT("Kit_KeySwitchPlate"))) continue;

            const int32 Slot = Part->GetMaterialIndex(FrontRoomsStationKeyPlateArt::SlotName);
            if (!Mesh->GetStaticMaterials().IsValidIndex(Slot)) continue;

            const FVector Centre = Part->Bounds.Origin;
            FVector2D Pixel;
            if (!Player.ProjectWorldLocationToScreen(Centre, Pixel) || Pixel.X < 0. || Pixel.X >= ViewWidth ||
                Pixel.Y < 0. || Pixel.Y >= ViewHeight) continue;

            const double Distance = FVector::DistSquared(Centre, Target->Bounds.Origin);
            if (!Nearest || Distance < Nearest->KeyDistanceSquared)
                Nearest = FMountedStationKeyPlate{Part, Slot, Pixel, Distance};
        }
        return Nearest;
    }

    class FScopedStationPrintLocale
    {
    public:
        ~FScopedStationPrintLocale() { Restore(); }

        bool Override(FAutomationTestBase& Test, const FString& Locale)
        {
            const TCHAR* Arguments = FCommandLine::Get();
            FString Token;
            while (FParse::Token(Arguments, Token, false))
            {
                if (Token.Equals(TEXT("-frLanguage"), ESearchCase::CaseSensitive) ||
                    Token.StartsWith(TEXT("-frLanguage="), ESearchCase::CaseSensitive))
                {
                    Test.AddError(TEXT("An immutable -frLanguage argument cannot be used for the optional station print language switch."));
                    return false;
                }
            }

            FString UserDir;
            auto* SettingsBranch = GConfig ? GConfig->FindBranch(FName(TEXT("GameUserSettings")), GGameUserSettingsIni) : nullptr;
            const FString SettingsFile = SettingsBranch ? SettingsBranch->IniPath : FString{};
            FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir);
            Test.AddInfo(FString::Printf(TEXT("Station key plate switch profile %s, config destination %s, starting locale %s."),
                *UserDir, *SettingsFile, *FrontRoomsPhoneText::Language()));
            if (!Test.TestTrue(TEXT("The optional station print language switch uses a disposable UserDir and the English starting preference"),
                !UserDir.IsEmpty() &&
                !SettingsFile.IsEmpty() && FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(SettingsFile), FPaths::ConvertRelativePathToFull(UserDir)) &&
                FrontRoomsPhoneText::Language() == TEXT("en"))) return false;
            auto* File = SettingsBranch ? &SettingsBranch->InMemoryFile : nullptr;
            if (!Test.TestNotNull(TEXT("The isolated GameUserSettings is already loaded in the config cache"), File)) return false;
            FileName = GGameUserSettingsIni;
            bHadLanguage = GConfig->GetString(TEXT("FrontRooms"), TEXT("Language"), Previous, FileName);
            bWasDirty = File->Dirty;
            bPreviousNoSave = File->NoSave;
            File->NoSave = true;
            GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), *Locale, FileName);
            return Test.TestEqual(TEXT("The native language resolver reads the in-memory change"), FrontRoomsPhoneText::Language(), Locale);
        }

        void Restore()
        {
            if (FileName.IsEmpty() || !GConfig) return;
            if (bHadLanguage) GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), *Previous, FileName);
            else GConfig->RemoveKey(TEXT("FrontRooms"), TEXT("Language"), FileName);
            if (auto* File = GConfig->FindConfigFile(FileName))
            {
                File->Dirty = bWasDirty;
                File->NoSave = bPreviousNoSave;
            }
            FileName.Reset();
        }

    private:
        FString FileName, Previous;
        bool bHadLanguage = false;
        bool bWasDirty = false;
        bool bPreviousNoSave = false;
    };

    class FStairFarPlateShot
    {
    public:
        explicit FStairFarPlateShot(FAutomationTestBase& InTest) : Test(InTest)
        {
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditSwitchKeyPlateLocale="), SwitchLocale);
        }

        bool Update(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player, const UGameViewportClient& Viewport, bool bCaptureHeldKey)
        {
            const auto Key = [&](EInputEvent Event) {
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, FInputDeviceId::CreateFromInternalId(0),
                    EKeys::E, Event, FPlatformTime::Cycles64()));
            };
            if (bReleaseUse)
            {
                Key(IE_Released);
                bReleaseUse = false;
            }
            const auto Use = [&] {
                Key(IE_Pressed);
                bReleaseUse = true;
            };

            auto* Gate = Map.GetExitInteraction();
            const auto* Stair = Map.GetWalkableStair();
            switch (Phase)
            {
            case EPhase::FindKey:
                if (!Test.TestTrue(TEXT("Actual initial floor exposes its authored EXIT rule"),
                    Map.Seed == 20656951 && Map.GetOpeningFloor() == 1 && Gate && Gate->IsActive() &&
                    Gate->IsExitDoor(Map.GetExitDoorEdge()))) return true;
                Test.AddInfo(FString::Printf(TEXT("Pinned live opening: %s path, floor key rule=%d, unlocked=%d."),
                    Stair ? TEXT("walkable") : TEXT("C22"), Gate->HasFloorKeyRule(), Gate->IsUnlocked()));
                if (Gate->IsUnlocked())
                {
                    if (bCaptureHeldKey)
                    {
                        Test.AddError(TEXT("The held-key audit needs the authored locked exit and its original key pickup."));
                        return true;
                    }
                    FVector Into;
                    const FVector Threshold = ExitThreshold(Map, Into);
                    if (!Test.TestTrue(TEXT("The map streams its real unlocked EXIT approach"),
                        Map.RefreshAtWorldLocation(Threshold - Into * 105.))) return true;
                    Phase = EPhase::ReleaseExit;
                    return false;
                }
                if (!Test.TestTrue(TEXT("The locked authored EXIT has its source key and a clear reachable first-person pose"),
                    Gate->HasFloorKeyRule() && AimAtStairKey(Map, Pawn, Player, Test))) return true;
                Phase = EPhase::TakeKey;
                return false;
            case EPhase::TakeKey:
                Use();
                Phase = EPhase::FindExit;
                return false;
            case EPhase::FindExit:
                if (!Gate || !Gate->HasStairKey()) return false;
                if (bCaptureHeldKey)
                {
                    const auto* Reception = Map.GetReception();
                    if (!Reception || !Reception->IsStairKeyShown()) return false;
                    return CaptureHeldKey(Map, Player, Viewport);
                }
                if (!Test.TestTrue(TEXT("Pinned outbound EXIT has a reachable lock pose"),
                    Exit(Map, Pawn, Player, Test))) return true;
                Phase = EPhase::UnlockExit;
                return false;
            case EPhase::UnlockExit:
                Use();
                Phase = EPhase::ReleaseExit;
                return false;
            case EPhase::ReleaseExit:
                if (!Gate || !Gate->IsUnlocked() || Gate->IsUnlockInProgress()) return false;
                if (auto* Door = Map.FindLoadedDoor(Map.GetExitDoorEdge()))
                {
                    // The same source door-body contact as the ExitSmoke gate. Motion and transition use live ticks.
                    if (!Door->IsPassable() && !ContactExitDoor(*Door)) return false;
                    Phase = EPhase::EnterStair;
                }
                return false;
            case EPhase::EnterStair:
                if (const auto* Door = Map.FindLoadedDoor(Map.GetExitDoorEdge()); !Door || !Door->IsPassable()) return false;
                if (!Stair)
                {
                    if (!PlaceInOutgoingVestibule(Map, Pawn, Player)) return true;
                    CaptureFloor = 1;
                    CaptureAfter = FPlatformTime::Seconds() + 2.;
                    Phase = EPhase::Capture;
                    return false;
                }
                if (!Test.TestTrue(TEXT("The campaign pawn reaches the actual outgoing staircase seal depth"),
                    Stair->GetFarDoor() && Aim(Pawn, Player, Stair->ToWorld({.70f, 0.f, 1.42f}),
                        Stair->ToWorld({.70f, 1.4f, 3.f}), nullptr))) return true;
                OutgoingFar = Stair->GetFarDoor();
                Phase = EPhase::FindPlate;
                return false;
            case EPhase::FindPlate:
                if (Map.GetOpeningFloor() < 2) return false;
                if (!Test.TestTrue(TEXT("The real walked-to shell and far door transfer from Floor 1 to Floor 2"),
                    Map.GetOpeningFloor() == 2 && Stair && OutgoingFar.IsValid() && Stair->GetFarDoor() == OutgoingFar.Get())) return true;
                if (!PlaceOnLowerFlight(*Stair, Pawn, Player)) return true;
                CaptureFloor = Map.GetOpeningFloor();
                CaptureAfter = FPlatformTime::Seconds() + 2.;
                Phase = EPhase::Capture;
                return false;
            case EPhase::Capture:
                return FPlatformTime::Seconds() >= CaptureAfter && Capture(Map, Player, Viewport);
            }
            return true;
        }

        int32 GetPhase() const { return static_cast<int32>(Phase); }

    private:
        enum class EPhase : uint8 { FindKey, TakeKey, FindExit, UnlockExit, ReleaseExit, EnterStair, FindPlate, Capture };

        bool VerifyMountedKeyPlate(const FMountedStationKeyPlate& Plate, const FString& Locale)
        {
            const auto* Material = Plate.Component->GetMaterial(Plate.Slot);
            const FString Actual = Material ? Material->GetPathName() : FString(TEXT("<none>"));
            if (!Test.TestEqual(TEXT("The real key pickup renders the selected locale's native material on Prop_StationKeyPlate"),
                Actual, FrontRoomsStationKeyPlateArt::MaterialPath(Locale).ToString())) return false;

            TArray<UTexture*> UsedTextures;
            Material->GetUsedTextures(UsedTextures);
            const FSoftObjectPath ExpectedTexture = FrontRoomsStationKeyPlateArt::TexturePath(Locale);
            if (!Test.TestTrue(TEXT("The mounted native material references that locale's authored non-streamed key plate texture"),
                UsedTextures.ContainsByPredicate([&](const UTexture* Texture)
                {
                    return Texture && Texture->NeverStream && FSoftObjectPath(Texture) == ExpectedTexture;
                })))
            {
                Test.AddInfo(FString::Printf(TEXT("The mounted material %s reports %d used textures, expecting %s."),
                    *Actual, UsedTextures.Num(), *ExpectedTexture.ToString()));
                return false;
            }

            Test.AddInfo(FString::Printf(TEXT("Stair key pickup plate: %s slot %d, locale %s, native material %s, original texture %s, "
                "viewport centre %s, %.1f cm from the real key target."),
                *GetNameSafe(Plate.Component->GetStaticMesh()), Plate.Slot, *Locale, *Actual, *ExpectedTexture.ToString(),
                *Plate.CentrePixel.ToString(), FMath::Sqrt(Plate.KeyDistanceSquared)));
            return true;
        }

        bool CaptureHeldKey(const AFrontRoomsProceduralWorld& Map, APlayerController& Player, const UGameViewportClient& Viewport)
        {
            if (!bHeldKeyCaptureReady)
            {
                if (!bHeldKeyPlateChecked)
                {
                    const auto Plate = FindMountedStationKeyPlate(Map, Player);
                    if (Test.TestTrue(TEXT("The stationary pickup viewport contains the authored mounted Kit_KeySwitchPlate"),
                        Plate.IsSet()))
                    {
                        InitialPlate = Plate->Component;
                        InitialPlateTransform = Plate->Component->GetComponentTransform();
                        InitialSlot = Plate->Slot;
                        bHeldKeyPlateValid = VerifyMountedKeyPlate(*Plate, FrontRoomsPhoneText::Language());
                    }
                    bHeldKeyPlateChecked = true;
                }
                if (!Audit.Ready(Test, Viewport, TEXT("campaign-stair-key-held"), Map.Seed, 12)) return false;
                bHeldKeyCaptureReady = true;
                if (!bHeldKeyPlateValid || SwitchLocale.IsEmpty()) return true;
                if (!Test.TestTrue(TEXT("The requested switch locale has a distinct native printed material"),
                    FrontRoomsStationKeyPlateArt::MaterialPath(SwitchLocale) != FrontRoomsStationKeyPlateArt::MaterialPath(TEXTVIEW("en"))) ||
                    !LocaleOverride.Override(Test, SwitchLocale)) return true;
                SwitchDeadline = FPlatformTime::Seconds() + 6.;
                return false;
            }

            if (!bSwitchedKeyPlateChecked)
            {
                const auto Plate = FindMountedStationKeyPlate(Map, Player);
                const auto* Material = Plate ? Plate->Component->GetMaterial(Plate->Slot) : nullptr;
                if (!Material || FSoftObjectPath(Material) != FrontRoomsStationKeyPlateArt::MaterialPath(SwitchLocale))
                {
                    if (FPlatformTime::Seconds() < SwitchDeadline) return false;
                    Test.AddError(FString::Printf(TEXT("The live key plate did not adopt %s on the stationary pickup view; last material %s."),
                        *SwitchLocale, *GetPathNameSafe(Material)));
                    return true;
                }
                if (!Test.TestTrue(TEXT("A live language change relabels the same mounted mesh and slot without moving it"),
                    Plate->Component == InitialPlate.Get() && Plate->Slot == InitialSlot &&
                    Plate->Component->GetComponentTransform().Equals(InitialPlateTransform)) ||
                    !VerifyMountedKeyPlate(*Plate, SwitchLocale)) return true;
                bSwitchedKeyPlateChecked = true;
            }
            if (!Audit.Ready(Test, Viewport, TEXT("campaign-stair-key-held-switched"), Map.Seed, 12)) return false;
            LocaleOverride.Restore();
            return true;
        }

        const UStaticMeshComponent* CheckClosedPlate(const AFrontRoomsStreamedDoor* Door)
        {
            const auto* Mesh = Door ? Door->FindComponentByTag<UStaticMeshComponent>(TEXT("FarDoor")) : nullptr;
            if (!Test.TestTrue(TEXT("The live authored stair has a closed leaf carrying its mounted interior plate"),
                Door && Mesh && Mesh->IsRegistered() && Mesh->IsVisible() && !Door->IsHidden() &&
                !Door->IsPassable() && FMath::IsNearlyZero(Door->GetDoorOpenAngle(), .1f) &&
                Mesh->ComponentHasTag(TEXT("FrontRoomsAuthoredStairDoorPlate")))) return nullptr;
            const FString Desired = FString(TEXT("MI_StairDoorPlate_FarDoor_")) + FrontRoomsPhoneText::Language().Replace(TEXT("-"), TEXT("_"));
            if (!Test.TestTrue(TEXT("The close-up draws the selected original locale on the live plate"),
                Mesh->GetMaterial(0) && Mesh->GetMaterial(0)->GetName() == Desired)) return nullptr;
            return Mesh;
        }

        bool PlaceInOutgoingVestibule(const AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player)
        {
            TArray<const AFrontRoomsStreamedDoor*, TInlineAllocator<1>> North;
            for (TActorIterator<AFrontRoomsStreamedDoor> It(Map.GetWorld()); It; ++It)
            {
                if (It->GetOwner() != &Map) continue;
                const auto* Mesh = It->FindComponentByTag<UStaticMeshComponent>(TEXT("FarDoor"));
                if (Mesh && Mesh->ComponentHasTag(TEXT("FrontRoomsAuthoredStairDoorPlate"))) North.Add(*It);
            }
            if (!Test.TestEqual(TEXT("Floor 1 outgoing C22 owns exactly one real dressed north door"), North.Num(), 1)) return false;
            const auto* Door = North[0];
            const auto* Mesh = CheckClosedPlate(Door);
            if (!Mesh) return false;

            FVector Into;
            const FVector Threshold = ExitThreshold(Map, Into);
            const FVector Centre = Mesh->GetComponentLocation();
            const FVector Side = Mesh->GetRightVector();
            for (const double Distance : {205., 220.})
                for (const double Across : {0., -20., 20.})
                {
                    FVector Feet = Centre + Mesh->GetForwardVector() * Distance + Side * Across;
                    Feet.Z = Threshold.Z;
                    const double Depth = FVector::DotProduct(Feet - Threshold, Into);
                    // C22 seals only at 140 cm. Keep the real outgoing door and lighting stable on Floor 1.
                    if (Depth <= 35. || Depth >= 120. || !Aim(Pawn, Player, Feet, Centre, Door)) continue;
                    Test.AddInfo(FString::Printf(TEXT("Outgoing C22 reader is %.1f cm inside the real south threshold."), Depth));
                    Part = Mesh;
                    Arrival = Door;
                    return true;
                }
            return Test.TestTrue(TEXT("Original C22 allows a grounded readable view before the real seal threshold"), false);
        }

        bool PlaceOnLowerFlight(const FFrontRoomsWalkableStairScene& Stair, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player)
        {
            const auto* Door = Stair.GetFarDoor();
            const auto* Mesh = CheckClosedPlate(Door);
            if (!Mesh) return false;
            const FVector ArtCentre = Mesh->GetComponentLocation();
            using Geometry = WalkableStairGeometry;
            const auto Lower = Geometry::Flights[1];
            for (const float Z : {2.15f, 2.30f, 2.60f})
            {
                const float FloorY = Lower.top.y - (Lower.top.z - Z) * Geometry::Drop / Geometry::Run;
                const StairPoint P{Lower.top.x, FloorY, Z};
                if (Geometry::OnFarLanding(P) || Geometry::PathProgress(P) >= WalkableStairTransition::FarArrivalProgress) continue;
                // The lower flight is 1:1.6. Its source ramp normal has Up = .848.
                if (Aim(Pawn, Player, Stair.ToWorld(P), ArtCentre, Door, nullptr, &Test, 0., .80))
                {
                    Part = Mesh;
                    Arrival = Door;
                    return true;
                }
            }
            return Test.TestTrue(TEXT("Original lower flight permits a grounded unobstructed interior plate view before door opens"), false);
        }

        bool Capture(const AFrontRoomsProceduralWorld& Map, APlayerController& Player, const UGameViewportClient& Viewport)
        {
            if (!bLogged)
            {
                const auto* Mesh = Part.Get();
                const auto* Door = Arrival.Get();
                FVector Eye;
                FRotator AimRotation;
                Player.GetPlayerViewPoint(Eye, AimRotation);
                FVector2D TopLeft, BottomRight;
                const auto Pose = Mesh ? Mesh->GetComponentTransform() : FTransform::Identity;
                const FVector ToEye = Eye - Pose.GetLocation();
                if (!Test.TestTrue(TEXT("Actual 1080p player view remains on the readable closed stair side"),
                    Map.GetOpeningFloor() == CaptureFloor && Mesh && Door && !Door->IsPassable() &&
                    FVector::DotProduct(ToEye, Mesh->GetForwardVector()) > 100. &&
                    Player.ProjectWorldLocationToScreen(Pose.TransformPosition(FVector(.16, 13.97, 6.35)), TopLeft) &&
                    Player.ProjectWorldLocationToScreen(Pose.TransformPosition(FVector(.16, -13.97, -6.35)), BottomRight) &&
                    TopLeft.X >= 0. && TopLeft.Y >= 0. && BottomRight.X < 1920. && BottomRight.Y < 1080. &&
                    BottomRight.X - TopLeft.X >= 45. && BottomRight.Y - TopLeft.Y >= 19.)) return true;
                Test.AddInfo(FString::Printf(TEXT("Live %s, Floor %d, seed %d, original interior plate %s at range %.1f cm, ROI %s to %s."),
                    CaptureFloor == 1 ? TEXT("outgoing C22 north door") : TEXT("incoming walkable far door"),
                    CaptureFloor, Map.GetOpeningFloorSeed(), *Mesh->GetMaterial(0)->GetName(), ToEye.Length(),
                    *TopLeft.ToString(), *BottomRight.ToString()));
                bLogged = true;
            }
            return Audit.Ready(Test, Viewport, CaptureFloor == 1 ? TEXT("campaign-c22-north-plate")
                : TEXT("campaign-stair-far-plate"), Map.Seed, 12);
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        EPhase Phase = EPhase::FindKey;
        TWeakObjectPtr<const UStaticMeshComponent> Part;
        TWeakObjectPtr<const AFrontRoomsStreamedDoor> Arrival;
        TWeakObjectPtr<const AFrontRoomsStreamedDoor> OutgoingFar;
        TWeakObjectPtr<const UStaticMeshComponent> InitialPlate;
        FTransform InitialPlateTransform = FTransform::Identity;
        FScopedStationPrintLocale LocaleOverride;
        FString SwitchLocale;
        double SwitchDeadline = 0.;
        int32 InitialSlot = INDEX_NONE;
        bool bHeldKeyCaptureReady = false;
        bool bHeldKeyPlateChecked = false;
        bool bHeldKeyPlateValid = false;
        bool bSwitchedKeyPlateChecked = false;
        double CaptureAfter = 0.;
        int32 CaptureFloor = 0;
        bool bReleaseUse = false;
        bool bLogged = false;
    };
    const UStaticMeshComponent* AimAtStationAnnunciator(const AFrontRoomsProceduralWorld& Map,
        AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player)
    {
        const auto* Station = Map.GetOpeningStation();
        if (!Station) return nullptr;
        for (const auto& Entry : Station->Components)
        {
            const auto* Part = Cast<UStaticMeshComponent>(Entry.Get());
            const UStaticMesh* Mesh = Part ? Part->GetStaticMesh().Get() : nullptr;
            if (!Mesh || !Part->IsRegistered() || !Part->IsVisible() ||
                !Mesh->GetName().Contains(TEXT("Kit_FireAnnunciator")) ||
                !Mesh->GetStaticMaterials().IsValidIndex(Part->GetMaterialIndex(FrontRoomsStationAnnunciatorArt::SlotName))) continue;

            const FTransform Mount = Part->GetComponentTransform();
            const FVector Label = Mount.TransformPosition(FVector(10., 0., 147.));
            const FVector Front = Mount.GetRotation().GetForwardVector();
            const FVector Across = Mount.GetRotation().GetRightVector();
            // First try the authored close camera. Keep the standing capsule grounded and let its real eye set the final pitch.
            for (const double Range : {65., 78., 92., 108.})
            for (const double Offset : {0., -8., 8., -16., 16.})
            {
                FVector Feet = Label + Front * Range + Across * Offset;
                Feet.Z = Map.GetActorLocation().Z;
                if (Aim(Pawn, Player, Feet, Label, nullptr)) return Part;
            }
        }
        return nullptr;
    }

    class FBusinessHoursShot
    {
    public:
        explicit FBusinessHoursShot(FAutomationTestBase& InTest) : Test(InTest) {}
        ~FBusinessHoursShot() { SetWalking(false); }

        bool Update(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player, UGameViewportClient& Viewport, FrontRoomsViewportAudit::FFrame& Audit)
        {
            const FVector Door = Map.GetEntranceWorldLocation();
            const FVector Forward = Map.GetActorForwardVector();
            const FVector WalkIn = Door + Forward * 110.;
            const double Along = FVector::DotProduct(Pawn.GetActorLocation() - Door, Forward);
            const double Now = FPlatformTime::Seconds();
            if (Phase != EPhase::Start && (!Liner.IsValid() || !Data.IsValid()))
            {
                Test.AddError(TEXT("The live entrance discarded one of its two mounted Business Hours plates."));
                return true;
            }
            switch (Phase)
            {
            case EPhase::Start:
                if (!Pawn.GetCharacterMovement()->IsMovingOnGround()) return false;
                if (!Test.TestTrue(TEXT("Fresh Floor 1 campaign at seed 20656951 on the title side"),
                    Map.Seed == 20656951 && Map.GetOpeningFloor() == 1 && Along < 0. && !Map.IsEntranceSealed()))
                    return true;
                if (!FindPlates(Map)) return true;
                Controller = &Player;
                Client = &Viewport;
                Player.SetControlRotation(FRotator(0., (Door - Pawn.GetActorLocation()).Rotation().Yaw, 0.));
                SetWalking(true);
                Phase = EPhase::Enter;
                return false;

            case EPhase::Enter:
                if (Along < 100. || !Map.IsEntrancePassable()) return false;
                SetWalking(false);
                if (!Prepare(Liner.Get(), Data.Get(), Map, Pawn, Player)) return true;
                CaptureAfter = Now + .5;
                Phase = EPhase::Liner;
                return false;

            case EPhase::Liner:
                if (Now < CaptureAfter) return false;
                if (!Capture(*Liner.Get(), Map, Pawn, Player, Viewport, Audit,
                    TEXT("campaign-business-hours-liner"))) return false;
                if (!Test.TestTrue(TEXT("The audited room-side entrance stance remains walkable"),
                    Aim(Pawn, Player, WalkIn, WalkIn + Forward * 300. + FVector::UpVector * 162., nullptr))) return true;
                SetWalking(true);
                Phase = EPhase::Retire;
                return false;

            case EPhase::Retire:
                if (Along > 430.) SetWalking(false);
                if (!Map.IsEntranceSealed()) return false;
                SetWalking(false);
                if (!VisitFarSide(Map, Pawn, Player, Door, Forward)) return true;
                Phase = EPhase::WaitForData;
                return false;

            case EPhase::WaitForData:
                if (!Data->IsVisible()) return false;
                if (!Test.TestFalse(TEXT("The Data print appears after the normal title strip return"),
                    Map.IsTitleStartAreaBuilt()) ||
                    !Test.TestTrue(TEXT("The already returned entrance streams its original room-side floor"),
                        Map.RefreshAtWorldLocation(WalkIn)) ||
                    !Prepare(Data.Get(), Liner.Get(), Map, Pawn, Player)) return true;
                CaptureAfter = FPlatformTime::Seconds() + 1.;
                Phase = EPhase::Data;
                return false;

            case EPhase::Data:
                return Now >= CaptureAfter && Capture(*Data.Get(), Map, Pawn, Player, Viewport, Audit,
                    TEXT("campaign-business-hours-data"));
            }
            return true;
        }

        int32 GetPhase() const { return static_cast<int32>(Phase); }

    private:
        enum class EPhase { Start, Enter, Liner, Retire, WaitForData, Data };

        bool VisitFarSide(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player, const FVector& Door, const FVector& Forward)
        {
            // Window radius two keeps the strip's one-cell ring loaded after the 4 m seal.
            // Move the test pawn beyond that window and let the title camera perform the return.
            constexpr double Cell = 100. * MapConstants::CellSizeMeters;
            const FVector Remote = Door + Forward * (4. * MapConstants::ChunkCells * Cell);
            if (!Test.TestTrue(TEXT("The far-side stream focus loads after the original entrance seals"),
                Map.RefreshAtWorldLocation(Remote))) return false;
            if (!Test.TestFalse(TEXT("The far-side stream focus evicts the title strip's chunk ring"),
                Map.IsTitleStartAreaBuilt())) return false;

            const FVector Right = Map.GetActorRightVector();
            for (const double Advance : {0.5, 1.5, -0.5, 2.5, -1.5})
            for (const int32 Side : {0, -1, 1, -2, 2})
            {
                const FVector Feet = Remote + Cell * (Advance * Forward + Side * Right);
                if (Aim(Pawn, Player, Feet, Feet + Forward * 300. + FVector::UpVector * 162., nullptr))
                {
                    Test.AddInfo(FString::Printf(TEXT("The original business-hours entrance sealed after the Liner frame; "
                        "waiting for the native Data wall return from far-side position %s."), *Feet.ToCompactString()));
                    return true;
                }
            }
            Test.AddError(TEXT("The far-side stream focus has no clear standing pose for the title strip return."));
            return false;
        }

        void SetWalking(bool bWalk)
        {
            if (bWalking == bWalk) return;
            bWalking = bWalk;
            if (auto* Player = Controller.Get(); Player && Client.IsValid() && Client->Viewport)
                Player->InputKey(FInputKeyEventArgs(Client->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    EKeys::W, bWalk ? IE_Pressed : IE_Released, FPlatformTime::Cycles64()));
        }

        bool FindPlates(const AFrontRoomsProceduralWorld& Map)
        {
            const auto* Station = Map.GetOpeningStation();
            int32 LinerCount = 0, DataCount = 0;
            if (Station)
            {
                for (const auto& Entry : Station->Components)
                {
                    const auto* Part = Cast<UStaticMeshComponent>(Entry.Get());
                    if (!Part) continue;
                    if (Part->ComponentHasTag(TEXT("FrontRooms.Station.BusinessHoursLiner")))
                    {
                        Liner = Part;
                        ++LinerCount;
                    }
                    if (Part->ComponentHasTag(TEXT("FrontRooms.Station.BusinessHoursData")))
                    {
                        Data = Part;
                        ++DataCount;
                    }
                }
            }
            return Test.TestTrue(TEXT("The live station mounts one Liner and one Data hours plate on the same authored mesh"),
                LinerCount == 1 && DataCount == 1 && Liner->GetStaticMesh() &&
                Liner->GetStaticMesh() == Data->GetStaticMesh());
        }

        bool Prepare(const UStaticMeshComponent* Plate, const UStaticMeshComponent* Other,
            const AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player)
        {
            if (!Test.TestTrue(TEXT("Only the live entrance phase's print is visible"),
                Plate && Other && Plate->IsRegistered() && Other->IsRegistered() &&
                Plate->IsVisible() && !Other->IsVisible())) return false;

            bCentred = false;
            const FVector Centre = Plate->Bounds.Origin;
            const FVector Facing = Plate->GetForwardVector();
            const FVector Across = Plate->GetRightVector();
            const FVector InFrontOfPrint = Centre + Facing;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsBusinessHoursView), false, &Pawn);
            for (const double Range : {110., 140., 90.})
            for (const double Offset : {0., 18., -18., 36., -36.})
            {
                FVector Feet = Centre + Facing * Range + Across * Offset;
                Feet.Z = Map.GetEntranceWorldLocation().Z;
                if (!Pawn.GetWorld()->LineTraceTestByChannel(
                    Feet + FVector::UpVector * 162., InFrontOfPrint, ECC_Visibility, Query) &&
                    Aim(Pawn, Player, Feet, Centre, nullptr)) return true;
            }
            return Test.TestTrue(TEXT("A grounded room-side stance has a clear ray to the hours print"), false);
        }

        bool Capture(const UStaticMeshComponent& Plate, const AFrontRoomsProceduralWorld& Map,
            AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player, UGameViewportClient& Viewport,
            FrontRoomsViewportAudit::FFrame& Audit, const TCHAR* Frame)
        {
            if (!bCentred)
            {
                FVector Eye;
                FRotator Rotation;
                Player.GetPlayerViewPoint(Eye, Rotation);
                const FVector Centre = Plate.Bounds.Origin;
                Player.SetControlRotation((Centre - Eye).Rotation());
                bCentred = true;
                return false;
            }
            const FString Language = FrontRoomsPhoneText::Language();
            const auto* Material = Plate.GetMaterial(0);
            using namespace FrontRoomsStationBusinessHoursArt;
            if (!bVerifiedFrame)
            {
                bVerifiedFrame = true;
                Test.TestTrue(TEXT("The visible hours plate uses the native source locale in its single material slot"),
                    Plate.IsVisible() && Plate.GetNumMaterials() == 1 &&
                    GetPathNameSafe(Material) == MaterialPath(Language).ToString());
                TArray<UTexture*> Used;
                if (Material) Material->GetUsedTextures(Used);
                for (int32 Channel = 0; Channel < 3; ++Channel)
                {
                    const FSoftObjectPath Source = TexturePath(Language, Channel);
                    Test.TestTrue(FString::Printf(TEXT("The live hours plate samples non-streamed source %s"), *Source.ToString()),
                        Used.ContainsByPredicate([&](const UTexture* Texture) {
                            return Texture && Texture->NeverStream && FSoftObjectPath(Texture) == Source;
                        }));
                }

                FVector Eye;
                FRotator Rotation;
                Player.GetPlayerViewPoint(Eye, Rotation);
                const FVector Centre = Plate.Bounds.Origin;
                const FVector Front = Plate.GetForwardVector();
                const FVector HalfWidth = Plate.GetRightVector() * 22.86;
                FVector2D Left, Right;
                const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsBusinessHoursView), false, &Pawn);
                Test.TestTrue(TEXT("The foreground print is in clear view and at least 180 pixels wide"),
                    FVector::DotProduct(Eye - Centre, Front) > 0. &&
                    !Pawn.GetWorld()->LineTraceTestByChannel(Eye, Centre + Front, ECC_Visibility, Query) &&
                    Player.ProjectWorldLocationToScreen(Centre - HalfWidth, Left) &&
                    Player.ProjectWorldLocationToScreen(Centre + HalfWidth, Right) &&
                    Left.X > 0. && Left.X < 1920. && Left.Y > 0. && Left.Y < 1080. &&
                    Right.X > 0. && Right.X < 1920. && Right.Y > 0. && Right.Y < 1080. &&
                    FMath::Abs(Right.X - Left.X) >= 180.);
                Test.AddInfo(FString::Printf(TEXT("%s: locale %s, material %s, door-relative mount %s, eye %s."),
                    Frame, *Language, *GetPathNameSafe(Material),
                    *(Centre - Map.GetEntranceWorldLocation()).ToCompactString(), *Eye.ToCompactString()));
            }
            if (!Audit.Ready(Test, Viewport, Frame, Map.Seed, 12)) return false;
            bVerifiedFrame = false;
            return true;
        }

        FAutomationTestBase& Test;
        TWeakObjectPtr<APlayerController> Controller;
        TWeakObjectPtr<UGameViewportClient> Client;
        TWeakObjectPtr<const UStaticMeshComponent> Liner, Data;
        EPhase Phase = EPhase::Start;
        double CaptureAfter = 0.;
        bool bWalking = false, bCentred = false, bVerifiedFrame = false;
    };

    class FCampaignRoomAudit final : public IAutomationLatentCommand
    {
    public:
        explicit FCampaignRoomAudit(FAutomationTestBase& InTest) : Test(InTest),
            StairShot(InTest), BusinessHoursShot(InTest), Deadline(FPlatformTime::Seconds() + 55.)
        {
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditTarget="), Target);
            if (Target == TEXT("StairFarPlate") || Target == TEXT("StairKeyHud")) Deadline += 35.;
            if (Target == TEXT("BusinessHours")) Deadline += 125.;
            if (Target == TEXT("StationAnnunciator"))
            {
                FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditSwitchAnnunciatorLocale="), AnnunciatorSwitchLocale);
                if (!AnnunciatorSwitchLocale.IsEmpty()) Deadline += 20.;
            }
        }

        bool Update() override
        {
            if (!Audit.IsEnabled()) return true;
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            if (FPlatformTime::Seconds() >= Deadline)
            {
                if (Target == TEXT("BusinessHours"))
                    Test.AddError(FString::Printf(TEXT("The actual campaign did not become ready for BusinessHours (phase %d)."),
                        BusinessHoursShot.GetPhase()));
                else Test.AddError(FString::Printf(TEXT("The actual campaign did not become ready for %s (stair stage %d)."),
                    *Target, StairShot.GetPhase()));
                return true;
            }
            if (!Player || !Mode || !Viewport->Viewport) return false;
            const auto Key = [&](EInputEvent Event) {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    EKeys::SpaceBar, Event, FPlatformTime::Cycles64()));
            };
            if (bRelease) { Key(IE_Released); bRelease = false; }
            auto* Map = Mode->GetRuntimeWorld();
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Map || !Pawn || Player->GetViewTarget() != Pawn)
            {
                if (Mode->IsAtTitle() && FPlatformTime::Seconds() >= NextStart)
                {
                    Key(IE_Pressed);
                    bRelease = true;
                    NextStart = FPlatformTime::Seconds() + .75;
                }
                return false;
            }
            if (Target == TEXT("BusinessHours"))
                return BusinessHoursShot.Update(*Map, *Pawn, *Player, *Viewport, Audit);
            // The others look for a place to stand far from the player, and rooms from behind the title get their collision during the next frames.
            if (WarmFrames == 0 && !Map->IsStreamSettled()) return false;
            if (Target == TEXT("StairFarPlate") || Target == TEXT("StairKeyHud"))
            {
                if (++WarmFrames <= 4) return false;
                return StairShot.Update(*Map, *Pawn, *Player, *Viewport, Target == TEXT("StairKeyHud"));
            }
            if (Target == TEXT("StationAnnunciator"))
            {
                if (++WarmFrames <= 4) return false;
                return CaptureStationAnnunciator(*Map, *Pawn, *Player, *Viewport);
            }
            if (!bPlaced)
            {
                if (++WarmFrames <= 4) return false;
                const int32 Expected = Target == TEXT("Office") ? 2554 : 20656951;
                if (!Test.TestEqual(TEXT("Fixed campaign capture seed"), Map->Seed, Expected)) return true;
                const bool bFound = Target == TEXT("Office") ? Office(*Map, *Pawn, *Player)
                    : Target == TEXT("Window") ? Window(*Map, *Pawn, *Player)
                    : Target == TEXT("Key") ? ReceptionKey(*Map, *Pawn, *Player)
                    : Target == TEXT("StationPaper") ? StationPaper(*Map, *Pawn, *Player, Test)
                    : Target == TEXT("ExitSign") ? ExitSignFrame(*Map, *Pawn, *Player, Test)
                    : Target == TEXT("Exit") && Exit(*Map, *Pawn, *Player, Test);
                if (!Test.TestTrue(TEXT("A real authored fixture has a clear grounded first-person pose"), bFound)) return true;
                bPlaced = true;
                // The audit moves the pawn to the distant exit in one frame.
                // Let the live exposure recover before recording the stable view.
                if (Target == TEXT("Exit") || Target == TEXT("ExitSign"))
                    CaptureAfter = FPlatformTime::Seconds() + 2.;
                if (Target == TEXT("StationPaper")) CaptureAfter = FPlatformTime::Seconds() + .75;
            }
            if (FPlatformTime::Seconds() < CaptureAfter) return false;
            return Audit.Ready(Test, *Viewport, *(FString(TEXT("campaign-")) + Target.ToLower()), Map->Seed, 6);
        }

    private:
        bool CaptureStationAnnunciator(const AFrontRoomsProceduralWorld& Map,
            AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player, const UGameViewportClient& Viewport)
        {
            if (!bPlaced)
            {
                if (!Test.TestTrue(TEXT("The annunciator room audit uses Floor 1 of the pinned seed 20656951"),
                    Map.Seed == 20656951 && Map.GetOpeningFloor() == 1)) return true;
                Annunciator = AimAtStationAnnunciator(Map, Pawn, Player);
                if (!Test.TestTrue(TEXT("The real opening station mounts Kit_FireAnnunciator at an accessible first-person label pose"),
                    Annunciator.IsValid())) return true;
                CaptureAfter = FPlatformTime::Seconds() + .35;
                bPlaced = true;
                return false;
            }
            if (FPlatformTime::Seconds() < CaptureAfter) return false;
            const auto* Part = Annunciator.Get();
            if (!Test.TestTrue(TEXT("The mounted annunciator stays visible in the live opening station"),
                Part && Part->IsRegistered() && Part->IsVisible())) return true;

            const auto Mount = Part->GetComponentTransform();
            const FVector Label = Mount.TransformPosition(FVector(10., 0., 147.));
            FVector Eye;
            FRotator CurrentRotation;
            Player.GetPlayerViewPoint(Eye, CurrentRotation);
            if (!bAnnunciatorCentred)
            {
                Player.SetControlRotation((Label - Eye).Rotation());
                bAnnunciatorCentred = true;
                return false;
            }

            if (bAnnunciatorCaptured) return CaptureSwitchedAnnunciator(Map, *Part, Viewport);

            if (!bAnnunciatorVerified)
            {
                const FVector ToEye = Eye - Label;
                const double FrontDistance = FVector::DotProduct(ToEye, Mount.GetRotation().GetForwardVector());
                const auto Size = Viewport.Viewport->GetSizeXY();
                FVector2D Pixel = FVector2D::ZeroVector;
                const bool bFramed = Test.TestTrue(TEXT("The live camera faces the front label and places it near the actual viewport centre"),
                    FrontDistance >= 40. && FrontDistance <= 135. &&
                    Player.ProjectWorldLocationToScreen(Label, Pixel) &&
                    Pixel.X >= Size.X * .30 && Pixel.X <= Size.X * .70 &&
                    Pixel.Y >= Size.Y * .30 && Pixel.Y <= Size.Y * .70);

                using namespace FrontRoomsStationAnnunciatorArt;
                const int32 Slot = Part->GetMaterialIndex(SlotName);
                const auto* Material = Slot != INDEX_NONE ? Part->GetMaterial(Slot) : nullptr;
                const FString Language = FrontRoomsPhoneText::Language();
                const FString Actual = GetPathNameSafe(Material);
                const FSoftObjectPath ExpectedTexture = TexturePath(Language);
                bAnnunciatorValid = VerifyAnnunciatorPrint(Material, Language) && bFramed;
                OriginalAnnunciatorSlot = Slot;
                OriginalAnnunciatorMount = Mount;
                Test.AddInfo(FString::Printf(TEXT("Station annunciator mounted %s, slot %d, locale %s, material %s, texture %s, "
                    "label pixel %s, front range %.1f cm, eye height offset %+.1f cm."),
                    *GetNameSafe(Part->GetStaticMesh()), Slot, *Language, *Actual, *ExpectedTexture.ToString(),
                    *Pixel.ToString(), FrontDistance, ToEye.Z));
                bAnnunciatorVerified = true;
            }
            if (!Audit.Ready(Test, Viewport, TEXT("campaign-station-annunciator"), Map.Seed, 12)) return false;
            if (!bAnnunciatorValid || AnnunciatorSwitchLocale.IsEmpty()) return true;
            if (!Test.TestTrue(TEXT("The requested annunciator switch locale has a distinct native printed material"),
                FrontRoomsStationAnnunciatorArt::MaterialPath(AnnunciatorSwitchLocale) !=
                    FrontRoomsStationAnnunciatorArt::MaterialPath(TEXTVIEW("en"))) ||
                !AnnunciatorLocaleOverride.Override(Test, AnnunciatorSwitchLocale)) return true;
            AnnunciatorSwitchDeadline = FPlatformTime::Seconds() + 6.;
            bAnnunciatorCaptured = true;
            return false;
        }

        bool CaptureSwitchedAnnunciator(const AFrontRoomsProceduralWorld& Map, const UStaticMeshComponent& Part,
            const UGameViewportClient& Viewport)
        {
            if (!bSwitchedAnnunciatorVerified)
            {
                using namespace FrontRoomsStationAnnunciatorArt;
                const int32 Slot = Part.GetMaterialIndex(SlotName);
                const auto* Material = Slot != INDEX_NONE ? Part.GetMaterial(Slot) : nullptr;
                if (!Material || FSoftObjectPath(Material) != MaterialPath(AnnunciatorSwitchLocale))
                {
                    if (FPlatformTime::Seconds() < AnnunciatorSwitchDeadline) return false;
                    Test.AddError(FString::Printf(TEXT("The live annunciator did not adopt %s; last material %s."),
                        *AnnunciatorSwitchLocale, *GetPathNameSafe(Material)));
                    return true;
                }
                const auto* Station = Map.GetOpeningStation();
                Test.TestTrue(TEXT("The language change updates the same already mounted annunciator, slot and transform"),
                    Station && Station->Components.ContainsByPredicate([&Part](const auto& Entry) { return Entry.Get() == &Part; }) &&
                    Slot == OriginalAnnunciatorSlot && Part.GetComponentTransform().Equals(OriginalAnnunciatorMount));
                VerifyAnnunciatorPrint(Material, AnnunciatorSwitchLocale);
                Test.AddInfo(FString::Printf(TEXT("The stationary mounted annunciator switched to %s, material %s, source texture %s."),
                    *AnnunciatorSwitchLocale, *GetPathNameSafe(Material), *TexturePath(AnnunciatorSwitchLocale).ToString()));
                bSwitchedAnnunciatorVerified = true;
            }
            if (!Audit.Ready(Test, Viewport, TEXT("campaign-station-annunciator-switched"), Map.Seed, 12)) return false;
            AnnunciatorLocaleOverride.Restore();
            return true;
        }

        bool VerifyAnnunciatorPrint(const UMaterialInterface* Material, const FString& Language)
        {
            using namespace FrontRoomsStationAnnunciatorArt;
            const bool bNative = Test.TestEqual(TEXT("The live mounted annunciator label uses the selected locale's native material"),
                GetPathNameSafe(Material), MaterialPath(Language).ToString());
            TArray<UTexture*> Used;
            if (Material) Material->GetUsedTextures(Used);
            const FSoftObjectPath Expected = TexturePath(Language);
            const bool bSource = Test.TestTrue(TEXT("The live label material references the selected locale's expected non-streamed source texture"),
                Used.ContainsByPredicate([&](const UTexture* Texture)
                {
                    return Texture && Texture->NeverStream && FSoftObjectPath(Texture) == Expected;
                }));
            return bNative && bSource;
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        FStairFarPlateShot StairShot;
        FBusinessHoursShot BusinessHoursShot;
        TWeakObjectPtr<const UStaticMeshComponent> Annunciator;
        FScopedStationPrintLocale AnnunciatorLocaleOverride;
        FTransform OriginalAnnunciatorMount = FTransform::Identity;
        FString AnnunciatorSwitchLocale;
        double AnnunciatorSwitchDeadline = 0.;
        int32 OriginalAnnunciatorSlot = INDEX_NONE;
        bool bAnnunciatorCentred = false;
        bool bAnnunciatorVerified = false;
        bool bAnnunciatorCaptured = false;
        bool bAnnunciatorValid = false;
        bool bSwitchedAnnunciatorVerified = false;
        FString Target;
        double Deadline, NextStart = 0., CaptureAfter = 0.;
        int32 WarmFrames = 0;
        bool bRelease = false, bPlaced = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCampaignRoomAuditTest, "FrontRooms.Visual.Play.CampaignRoom",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsCampaignRoomAuditTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCampaignRoomAudit(*this));
    return true;
}

#endif
