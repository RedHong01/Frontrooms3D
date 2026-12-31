// Console commands that let a FrontRooms.VisualSurvey plan find a surface and start an effect,
// so that glass, dust and debris can be photographed from the same pose in the same frame:
//
//   FrontRooms.Effects.List <text> [count]               meshes with a material of that name, nearest first
//   FrontRooms.Effects.Pieces <text> [count] [size]      the separate sheets of that material in merged meshes
//   FrontRooms.Effects.StrikeWindow <x> <y> <seconds>    hold a strike on the nearest streamed window
//   FrontRooms.Effects.StrikeDoor <x> <y> <blow> <blows> one pursuer blow on the nearest streamed door
//   FrontRooms.Effects.BreakDoor <x> <y>                 the last blow, from the side the camera is not on
//   FrontRooms.Effects.LitFog <density>                  a trial of real fog that the traced lamps light, 0 removes it
//
// Positions are world centimetres. The camera decides from which side a window is struck.

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsStreamedWindow.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Selections/MeshConnectedComponents.h"
#include "UObject/UObjectIterator.h"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsEffectsSurvey, Log, All);

namespace
{
    FVector CameraEye(const UWorld& World, FRotator* Turn = nullptr)
    {
        FVector Eye = FVector::ZeroVector;
        FRotator Facing = FRotator::ZeroRotator;
        const auto* Player = World.GetFirstPlayerController();
        if (Player && Player->PlayerCameraManager) Player->PlayerCameraManager->GetCameraViewPoint(Eye, Facing);
        if (Turn) *Turn = Facing;
        return Eye;
    }

    template <typename ActorType>
    ActorType* Nearest(UWorld& World, const TArray<FString>& Arguments)
    {
        const FVector2D Near(Arguments.Num() > 0 ? FCString::Atod(*Arguments[0]) : 0.,
            Arguments.Num() > 1 ? FCString::Atod(*Arguments[1]) : 0.);
        ActorType* Best = nullptr;
        double Closest = TNumericLimits<double>::Max();
        for (TActorIterator<ActorType> It(&World); It; ++It)
        {
            const double Distance = FVector2D::DistSquared(FVector2D(It->GetActorLocation()), Near);
            if (Distance < Closest)
            {
                Closest = Distance;
                Best = *It;
            }
        }
        if (!Best) UE_LOG(LogFrontRoomsEffectsSurvey, Warning, TEXT("Nothing of that kind is loaded."));
        return Best;
    }

    void ListMeshes(const TArray<FString>& Arguments, UWorld* World)
    {
        if (!World || Arguments.IsEmpty()) return;
        const int32 Limit = Arguments.Num() > 1 ? FCString::Atoi(*Arguments[1]) : 40;
        const FVector Eye = CameraEye(*World);
        struct FFound { double Distance; FString Line; };
        TArray<FFound> Found;
        for (TObjectIterator<UPrimitiveComponent> It; It; ++It)
        {
            const auto* Part = *It;
            if (Part->GetWorld() != World || !Part->IsRegistered() || !Part->IsVisible()) continue;
            for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
            {
                const auto* Material = Part->GetMaterial(Slot);
                if (!Material || !Material->GetName().Contains(Arguments[0])) continue;
                const FBoxSphereBounds Bounds = Part->Bounds;
                Found.Add({FVector::Dist(Bounds.Origin, Eye), FString::Printf(TEXT("%s [%d] %s of %s at %.0f %.0f %.0f half %.0f %.0f %.0f yaw %.0f %s"),
                    *Material->GetName(), Slot, *Part->GetName(), *GetNameSafe(Part->GetOwner()), Bounds.Origin.X, Bounds.Origin.Y,
                    Bounds.Origin.Z, Bounds.BoxExtent.X, Bounds.BoxExtent.Y, Bounds.BoxExtent.Z, Part->GetComponentRotation().Yaw,
                    *Part->GetClass()->GetName())});
            }
        }
        Found.Sort([](const FFound& A, const FFound& B) { return A.Distance < B.Distance; });
        UE_LOG(LogFrontRoomsEffectsSurvey, Display, TEXT("%d meshes use a material like %s."), Found.Num(), *Arguments[0]);
        for (int32 Index = 0; Index < FMath::Min(Limit, Found.Num()); ++Index)
            UE_LOG(LogFrontRoomsEffectsSurvey, Display, TEXT("%6.1f m  %s"), Found[Index].Distance * .01, *Found[Index].Line);
    }

    // A guard or a wall of glass is part of one big mesh; its sheets are the connected faces of that material.
    void ListPieces(const TArray<FString>& Arguments, UWorld* World)
    {
        if (!World || Arguments.IsEmpty()) return;
        const int32 Limit = Arguments.Num() > 1 ? FCString::Atoi(*Arguments[1]) : 40;
        const double Smallest = Arguments.Num() > 2 ? FCString::Atod(*Arguments[2]) : 40.;
        const FVector Eye = CameraEye(*World);
        TMap<FIntVector, FString> Found;
        TArray<TPair<double, FIntVector>> Order;
        for (TObjectIterator<UDynamicMeshComponent> It; It; ++It)
        {
            const auto* Part = *It;
            if (Part->GetWorld() != World || !Part->IsRegistered() || !Part->IsVisible()) continue;
            for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
            {
                const auto* Material = Part->GetMaterial(Slot);
                if (!Material || !Material->GetName().Contains(Arguments[0])) continue;
                Part->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
                {
                    const auto* Slots = Mesh.HasAttributes() ? Mesh.Attributes()->GetMaterialID() : nullptr;
                    if (!Slots) return;
                    UE::Geometry::FMeshConnectedComponents Pieces(&Mesh);
                    Pieces.FindConnectedTriangles([Slots, Slot](int32 Triangle) { return Slots->GetValue(Triangle) == Slot; });
                    for (const auto& Piece : Pieces)
                    {
                        FBox Box(ForceInit);
                        for (const int32 Triangle : Piece.Indices)
                        {
                            FVector Corners[3];
                            Mesh.GetTriVertices(Triangle, Corners[0], Corners[1], Corners[2]);
                            for (const FVector& Corner : Corners) Box += Part->GetComponentTransform().TransformPosition(Corner);
                        }
                        const FVector Middle = Box.GetCenter(), Half = Box.GetExtent();
                        if (Half.Size() * 2. < Smallest) continue;
                        // Both faces of a sheet have nearly the same middle.
                        const FIntVector Key(FMath::RoundToInt(Middle.X / 4.), FMath::RoundToInt(Middle.Y / 4.), FMath::RoundToInt(Middle.Z / 4.));
                        if (Found.Contains(Key)) continue;
                        Found.Add(Key, FString::Printf(TEXT("%s [%d] %s of %s at %.0f %.0f %.0f half %.0f %.0f %.0f"), *Material->GetName(), Slot,
                            *Part->GetName(), *GetNameSafe(Part->GetOwner()), Middle.X, Middle.Y, Middle.Z, Half.X, Half.Y, Half.Z));
                        Order.Emplace(FVector::Dist(Middle, Eye), Key);
                    }
                });
            }
        }
        Order.Sort([](const TPair<double, FIntVector>& A, const TPair<double, FIntVector>& B) { return A.Key < B.Key; });
        UE_LOG(LogFrontRoomsEffectsSurvey, Display, TEXT("%d sheets use a material like %s."), Order.Num(), *Arguments[0]);
        for (int32 Index = 0; Index < FMath::Min(Limit, Order.Num()); ++Index)
            UE_LOG(LogFrontRoomsEffectsSurvey, Display, TEXT("%6.1f m  %s"), Order[Index].Key * .01, *Found[Order[Index].Value]);
    }

    void StrikeWindow(const TArray<FString>& Arguments, UWorld* World)
    {
        auto* Window = World ? Nearest<AFrontRoomsStreamedWindow>(*World, Arguments) : nullptr;
        if (!Window) return;
        const float Seconds = Arguments.Num() > 2 ? FCString::Atof(*Arguments[2]) : 1.05f;
        const FVector Eye = CameraEye(*World);
        const FVector Side = Window->GetActorForwardVector() *
            (FVector::DotProduct(Eye - Window->GetActorLocation(), Window->GetActorForwardVector()) < 0. ? 1. : -1.);
        const FVector Hit = Window->OpeningCenterWorld() + Window->GetActorRightVector() * 18. + FVector(0., 0., 22.);
        const bool bStarted = Window->BeginInteraction(EFrontRoomsWindowTarget::Pane, Hit, Eye, Side);
        Window->AdvanceInteraction(EFrontRoomsWindowTarget::Pane, Seconds);
        Window->ReleaseInteraction();
        UE_LOG(LogFrontRoomsEffectsSurvey, Display, TEXT("Window at %s struck: %d, open: %d."),
            *Window->GetActorLocation().ToCompactString(), bStarted, Window->IsOpen());
    }

    void StrikeDoor(const TArray<FString>& Arguments, UWorld* World)
    {
        auto* Door = World ? Nearest<AFrontRoomsStreamedDoor>(*World, Arguments) : nullptr;
        if (!Door) return;
        const int32 Blow = Arguments.Num() > 2 ? FCString::Atoi(*Arguments[2]) : 0;
        const int32 Blows = Arguments.Num() > 3 ? FCString::Atoi(*Arguments[3]) : 4;
        Door->AlignRelaySwing(2. * Door->GetActorLocation() - CameraEye(*World));
        const bool bStruck = Door->StrikeForRelay(Blow, Blows, .7f);
        UE_LOG(LogFrontRoomsEffectsSurvey, Display, TEXT("Door at %s struck: %d, stage %d."),
            *Door->GetActorLocation().ToCompactString(), bStruck, Door->GetRelayDamageStage());
    }

    void BreakDoor(const TArray<FString>& Arguments, UWorld* World)
    {
        auto* Door = World ? Nearest<AFrontRoomsStreamedDoor>(*World, Arguments) : nullptr;
        if (!Door) return;
        const bool bBroken = Door->BreakForRelay(2. * Door->GetActorLocation() - CameraEye(*World));
        UE_LOG(LogFrontRoomsEffectsSurvey, Display, TEXT("Door at %s broken: %d."),
            *Door->GetActorLocation().ToCompactString(), bBroken);
    }

    // Stands in for the haze pass, which FrontRooms.Air.Haze 0 switches off. A density of .067 scatters as much as that pass.
    void LitFog(const TArray<FString>& Arguments, UWorld* World)
    {
        static TWeakObjectPtr<UExponentialHeightFogComponent> Trial;
        if (auto* Old = Trial.Get()) Old->DestroyComponent();
        const float Density = Arguments.Num() > 0 ? FCString::Atof(*Arguments[0]) : 0.f;
        if (!World || !World->GetWorldSettings() || Density <= 0.f) return;
        auto* Fog = NewObject<UExponentialHeightFogComponent>(World->GetWorldSettings(), NAME_None, RF_Transient);
        Fog->SetMobility(EComponentMobility::Movable);
        Fog->SetFogDensity(Density);
        Fog->SetFogHeightFalloff(0.f);
        Fog->SetFogInscatteringColor(FLinearColor::Black);
        Fog->SetVolumetricFog(true);
        Fog->SetVolumetricFogAlbedo(FColor(230, 230, 230));
        Fog->SetVolumetricFogScatteringDistribution(.49f);
        Fog->SetVolumetricFogDistance(4000.f);
        Fog->RegisterComponent();
        Trial = Fog;
        UE_LOG(LogFrontRoomsEffectsSurvey, Display, TEXT("Lit fog of density %.4f."), Density);
    }

    FAutoConsoleCommandWithWorldAndArgs FogCommand(TEXT("FrontRooms.Effects.LitFog"),
        TEXT("Try real fog of the given density that the traced lamps light; 0 removes it."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&LitFog));
    FAutoConsoleCommandWithWorldAndArgs ListCommand(TEXT("FrontRooms.Effects.List"),
        TEXT("List the meshes that carry a material whose name contains the given text, nearest first."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ListMeshes));
    FAutoConsoleCommandWithWorldAndArgs PiecesCommand(TEXT("FrontRooms.Effects.Pieces"),
        TEXT("List the separate sheets of a material in merged meshes, nearest first: name, count, smallest size in cm."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ListPieces));
    FAutoConsoleCommandWithWorldAndArgs WindowCommand(TEXT("FrontRooms.Effects.StrikeWindow"),
        TEXT("Hold a strike on the streamed window nearest to X Y for the given seconds."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StrikeWindow));
    FAutoConsoleCommandWithWorldAndArgs DoorCommand(TEXT("FrontRooms.Effects.StrikeDoor"),
        TEXT("Give the streamed door nearest to X Y one pursuer blow: blow index, number of blows."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&StrikeDoor));
    FAutoConsoleCommandWithWorldAndArgs BreakCommand(TEXT("FrontRooms.Effects.BreakDoor"),
        TEXT("Break the streamed door nearest to X Y, struck from the side the camera is not on."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&BreakDoor));
}

#endif
