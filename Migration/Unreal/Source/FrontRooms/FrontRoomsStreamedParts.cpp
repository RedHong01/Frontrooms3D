#include "FrontRoomsStreamedParts.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsGrade.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Crc.h"
#include "UDynamicMesh.h"
#include "UObject/UObjectIterator.h"

TArray<FString> ListFrontRoomsStreamedParts(const UWorld& World, const FTransform& Origin, TFunctionRef<bool(const AActor&)> Skip)
{
    const auto Point = [](const FVector& Value) { return FString::Printf(TEXT("%.2f,%.2f,%.2f"), Value.X, Value.Y, Value.Z); };
    const auto Pose = [&](const FTransform& Value)
    {
        const FRotator Turn = Value.Rotator();
        return FString::Printf(TEXT("%s r%.2f,%.2f,%.2f s%s"), *Point(Value.GetLocation()),
            Turn.Pitch, Turn.Yaw, Turn.Roll, *Point(Value.GetScale3D()));
    };
    const auto Shape = [&](const UStaticMesh* Mesh)
    {
        if (!Mesh || Mesh->IsAsset()) return GetPathNameSafe(Mesh);
        // Made while the game runs. Its name tells which world made it and says nothing about the part.
        const FBox Box = Mesh->GetBoundingBox();
        return FString::Printf(TEXT("made:%d:%d:%s:%s"), Mesh->GetNumVertices(0), Mesh->GetNumTriangles(0), *Point(Box.Min), *Point(Box.Max));
    };
    const auto Trim = [&](UDynamicMeshComponent& Part)
    {
        FString Result;
        Part.GetDynamicMesh()->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
        {
            uint32 Sum = 0;
            for (const int32 Vertex : Mesh.VertexIndicesItr())
            {
                const FVector3f At(Mesh.GetVertex(Vertex));
                Sum = FCrc::MemCrc32(&At, sizeof(At), Sum);
            }
            Result = FString::Printf(TEXT(" shape %d:%d:%08x"), Mesh.VertexCount(), Mesh.TriangleCount(), Sum);
        });
        return Result;
    };
    // The reach of a look, measured from far away along each axis.
    const auto Look = [](UFrontRoomsGradeVolume& Part)
    {
        const auto Properties = Part.GetProperties();
        FString Result = FString::Printf(TEXT(" look exposure %.4f white %.1f blend %.1f priority %.1f away"),
            Properties.Settings->AutoExposureBias, Properties.Settings->WhiteTemp, Properties.BlendRadius, Properties.Priority);
        for (const EAxis::Type Axis : {EAxis::X, EAxis::Y, EAxis::Z})
        {
            float Away = 0.f;
            Part.EncompassesPoint(Part.GetComponentLocation() + Part.GetComponentTransform().GetUnitAxis(Axis) * 1e5, 0.f, &Away);
            Result += FString::Printf(TEXT(" %.1f"), Away);
        }
        return Result;
    };
    TArray<FString> Lines;
    for (TObjectIterator<USceneComponent> It; It; ++It)
    {
        auto* Part = *It;
        const auto* Owner = Part->GetOwner();
        if (Part->GetWorld() != &World || !Part->IsRegistered() || !Owner || Owner->IsA<APawn>() ||
            Owner->IsA<AController>() || Owner->IsA<APlayerCameraManager>() || Skip(*Owner)) continue;
        const auto* Mesh = Cast<UStaticMeshComponent>(Part);
        const auto* Light = Cast<ULocalLightComponent>(Part);
        const auto* Shown = Cast<UPrimitiveComponent>(Part);
        const FTransform Relative = Part->GetComponentTransform().GetRelativeTransform(Origin);
        FString Line = FString::Printf(TEXT("%s %s %s"), *Owner->GetClass()->GetName(), *Part->GetClass()->GetName(), *Pose(Relative));
        if (Light)
        {
            Line += FString::Printf(TEXT(" light r%.1f %s vis%d"), Light->AttenuationRadius, *Light->GetLightColor().ToString(),
                Light->IsVisible());
            if (const auto* Spot = Cast<USpotLightComponent>(Light)) Line += FString::Printf(TEXT(" cone %.1f"), Spot->OuterConeAngle);
        }
        if (Mesh) Line += TEXT(" ") + Shape(Mesh->GetStaticMesh());
        if (auto* Made = Cast<UDynamicMeshComponent>(Part)) Line += Trim(*Made);
        if (const auto* Box = Cast<UBoxComponent>(Part)) Line += TEXT(" box ") + Point(Box->GetUnscaledBoxExtent());
        if (auto* Volume = Cast<UFrontRoomsGradeVolume>(Part)) Line += Look(*Volume);
        if (Shown)
        {
            for (int32 Slot = 0; Slot < Shown->GetNumMaterials(); ++Slot)
            {
                const auto* Material = Shown->GetMaterial(Slot);
                const auto* Dynamic = Cast<UMaterialInstanceDynamic>(Material);
                Line += TEXT(" ") + (Dynamic ? TEXT("dynamic:") + GetPathNameSafe(Dynamic->Parent) : GetPathNameSafe(Material));
            }
            Line += FString::Printf(TEXT(" vis%d hid%d sh%d col%d"), Shown->IsVisible(), Shown->bHiddenInGame,
                Shown->CastShadow, static_cast<int32>(Shown->GetCollisionEnabled()));
            if (Shown->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
            {
                const FCollisionResponseContainer& Answers = Shown->GetCollisionResponseToChannels();
                Line += FString::Printf(TEXT(" type%d %08x"), static_cast<int32>(Shown->GetCollisionObjectType()),
                    FCrc::MemCrc32(Answers.EnumArray, sizeof(Answers.EnumArray)));
            }
        }
        if (!Light)
            for (const FName& Tag : Part->ComponentTags) Line += TEXT(" #") + Tag.ToString();
        if (const auto* Many = Cast<UInstancedStaticMeshComponent>(Mesh))
        {
            TArray<FString> Copies;
            for (int32 Index = 0; Index < Many->GetInstanceCount(); ++Index)
            {
                FTransform Copy;
                Many->GetInstanceTransform(Index, Copy, false);
                FString Entry = Pose(Copy);
                for (int32 Data = 0; Data < Many->NumCustomDataFloats; ++Data)
                    Entry += FString::Printf(TEXT(" %.4f"), Many->PerInstanceSMCustomData[Index * Many->NumCustomDataFloats + Data]);
                Copies.Add(Entry);
            }
            Copies.Sort();
            Line += FString::Printf(TEXT(" x%d ["), Copies.Num()) + FString::Join(Copies, TEXT("; ")) + TEXT("]");
        }
        Lines.Add(Line);
    }
    Lines.Sort();
    return Lines;
}

#endif
