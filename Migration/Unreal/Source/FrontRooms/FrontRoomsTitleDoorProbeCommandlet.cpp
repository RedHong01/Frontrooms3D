#include "FrontRoomsTitleDoorProbeCommandlet.h"

#include "FrontRoomsTitleDoor.h"
#include "FrontRoomsTitleDoorMaterials.h"

#if WITH_EDITOR
#include "AssetCompilingManager.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "StaticMeshAttributes.h"
#include "HAL/FileManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#endif

#if WITH_EDITOR
namespace
{
    void LogBakedPaneFaces(const FJsonObject& Catalog)
    {
        const TArray<TSharedPtr<FJsonValue>>* Meshes = nullptr;
        if (!Catalog.TryGetArrayField(TEXT("meshes"), Meshes)) return;
        for (const auto& Value : *Meshes)
        {
            const auto Record = Value->AsObject();
            const TSharedPtr<FJsonObject>* Identity = nullptr;
            FString Name, Path;
            if (!Record || !Record->TryGetObjectField(TEXT("asset"), Identity)
                || !(*Identity)->TryGetStringField(TEXT("name"), Name) || !Name.StartsWith(TEXT("Stream door lite glass"))
                || !Record->TryGetStringField(TEXT("package"), Path))
                continue;
            const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path);
            const auto* Data = Mesh ? Mesh->GetMeshDescription(0) : nullptr;
            if (!Data) continue;
            const FStaticMeshConstAttributes Attributes(*Data);
            const auto Positions = Attributes.GetVertexPositions();
            int32 Front = 0, Rear = 0, Misoriented = 0;
            for (const FTriangleID Triangle : Data->Triangles().GetElementIDs())
            {
                const auto Corners = Data->GetTriangleVertexInstances(Triangle);
                const FVector3f A = Positions[Data->GetVertexInstanceVertex(Corners[0])];
                const FVector3f B = Positions[Data->GetVertexInstanceVertex(Corners[1])];
                const FVector3f C = Positions[Data->GetVertexInstanceVertex(Corners[2])];
                const float Facing = FVector3f::CrossProduct(C - A, B - A).X;
                if (!FMath::IsNearlyEqual(A.X, B.X) || !FMath::IsNearlyEqual(A.X, C.X) || FMath::IsNearlyZero(A.X)) continue;
                if (A.X > 0) ++Front;
                else ++Rear;
                if (Facing * A.X <= 0) ++Misoriented;
            }
            UE_LOG(LogTemp, Display, TEXT("Baked title pane %s has %d +X and %d -X broad triangles, %d opposite winding."),
                Mesh ? *Mesh->GetName() : *Name, Front, Rear, Misoriented);
        }
    }
}
#endif

UFrontRoomsTitleDoorProbeCommandlet::UFrontRoomsTitleDoorProbeCommandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UFrontRoomsTitleDoorProbeCommandlet::Main(const FString&)
{
#if !WITH_EDITOR
    return 1;
#else
    const FString Baseline = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/title-doors.json");
    FString Input;
    TSharedPtr<FJsonObject> Catalog;
    if (!FFileHelper::LoadFileToString(Input, *Baseline)
        || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Input), Catalog)
        || !Catalog.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("The verified title door catalog is required at %s."), *Baseline);
        return 1;
    }
    const TArray<TSharedPtr<FJsonValue>>* Records = nullptr;
    if (!Catalog->TryGetArrayField(TEXT("materials"), Records)) return 1;

    LogBakedPaneFaces(*Catalog);
    TMap<FString, FString> Variants;
    for (const auto& Item : *Records)
    {
        const auto Record = Item->AsObject();
        const TSharedPtr<FJsonObject>* Identity = nullptr;
        FString Name, OldPath;
        if (!Record || !Record->TryGetObjectField(TEXT("asset"), Identity)
            || !(*Identity)->TryGetStringField(TEXT("name"), Name) || !Record->TryGetStringField(TEXT("package"), OldPath))
            continue;
        if (Name != TEXT("Glass_Wired") && Name != TEXT("Glass_Tempered")) continue;
        if (auto* Material = FrontRoomsTitleDoorMaterials::Bake(Record, true))
            Variants.Add(OldPath, Material->GetPathName());
    }
    if (Variants.Num() != 2)
    {
        UE_LOG(LogTemp, Error, TEXT("Both authored glass families must generate isolated two-sided control materials."));
        return 1;
    }
    int32 Replaced = 0;
    for (const auto& Item : *Records)
    {
        const auto Record = Item->AsObject();
        FString OldPath;
        if (!Record || !Record->TryGetStringField(TEXT("package"), OldPath)) continue;
        if (const auto* Variant = Variants.Find(OldPath))
        {
            Record->SetStringField(TEXT("package"), *Variant);
            ++Replaced;
        }
    }
    if (Replaced < 2) return 1;

    const FString Output = FrontRoomsTitleDoor::FCatalog::TwoSidedProbePath();
    IFileManager::Get().MakeDirectory(*FPaths::GetPath(Output), true);
    FString Json;
    const auto Writer = TJsonWriterFactory<>::Create(&Json);
    if (!FJsonSerializer::Serialize(Catalog.ToSharedRef(), Writer)
        || !FFileHelper::SaveStringToFile(Json, *Output, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
    {
        UE_LOG(LogTemp, Error, TEXT("Could not write the isolated title two-sided control catalog at %s."), *Output);
        return 1;
    }
    FAssetCompilingManager::Get().FinishAllCompilation();
    UE_LOG(LogTemp, Display, TEXT("Title two-sided control catalog %s (%d redirected glass slots)."), *Output, Replaced);
    return 0;
#endif
}
