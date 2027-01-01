#include "FrontRoomsCartons.h"

#include "FrontRoomsCartonShader.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "Misc/PackageName.h"

namespace
{
    struct FForms { const TCHAR* Kit; int32 Count; };
    constexpr FForms Known[] = {{TEXT("Kit_RecordsCarton"), 4}, {TEXT("Kit_RecordsCarton_LidOff"), 2}, {TEXT("Kit_RecordsCarton_Stack3"), 3},
        {TEXT("Kit_RecordsCarton_Stack5"), 3}, {TEXT("Kit_RecordsCarton_Sagging"), 3}, {TEXT("Kit_RecordsCarton_Plain"), 2}};

    FString Form(const TCHAR* Kit, int32 Index)
    {
        return Index == 0 ? FString(Kit) : FString::Printf(TEXT("%s__%c"), Kit, TEXT('A') + Index);
    }

    /** One number for each model and each ten centimetres of the world. */
    uint32 Roll(const TCHAR* Kit, const FVector& Place)
    {
        const int32 Spot[] = {FMath::FloorToInt32(Place.X * .1), FMath::FloorToInt32(Place.Y * .1), FMath::FloorToInt32(Place.Z * .1)};
        uint32 Value = FCrc::MemCrc32(Spot, sizeof(Spot), FCrc::StrCrc32(Kit));
        Value ^= Value >> 16;
        Value *= 0x7feb352du;
        return Value ^ Value >> 15;
    }
}

TArray<FName> FrontRoomsCartons::FormsOf(FName Kit)
{
    TArray<FName> Result;
    for (const FForms& Entry : Known)
        if (Kit == FName(Entry.Kit))
            for (int32 Index = 0; Index < Entry.Count; ++Index) Result.Add(FName(Form(Entry.Kit, Index)));
    return Result;
}

UStaticMesh* FrontRoomsCartons::At(UStaticMesh* Mesh, const FVector& Place)
{
    if (!Mesh) return nullptr;
    const FString Package = Mesh->GetOutermost()->GetName(), Folder = FPackageName::GetLongPackagePath(Package);
    const FString Kit = FPackageName::GetShortName(Folder);
    for (const FForms& Entry : Known)
    {
        if (Kit != Entry.Kit) continue;
        const FString Wanted = Form(Entry.Kit, Roll(Entry.Kit, Place) % Entry.Count), Stem = Kit + TEXT("_") + Kit;
        FString Level = Mesh->GetName();
        if (Wanted == Kit || !Level.RemoveFromStart(Stem)) return Mesh;
        const FString Name = Wanted + TEXT("_") + Wanted + Level, Path = FPackageName::GetLongPackagePath(Folder) / Wanted / Name;
        auto* Other = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
        return Other ? Other : Mesh;
    }
    return Mesh;
}

bool FrontRoomsCartons::WearsOwn(const UMaterialInterface* Material)
{
    static const FName Finish(*(FString(TEXT("M_")) + FrontRoomsCartonShader::Finish));
    return Material && Material->GetFName() == Finish;
}

#if !UE_BUILD_SHIPPING
namespace
{
    FAutoConsoleCommandWithWorld ListCommand(TEXT("FrontRooms.Cartons.List"), TEXT("Names every box in the loaded part of the maze and where it stands."),
        FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
        {
            for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
            {
                TInlineComponentArray<UStaticMeshComponent*> Parts(*Actor);
                for (const auto* Part : Parts)
                {
                    const UStaticMesh* Mesh = Part->GetStaticMesh();
                    if (!Mesh || !Part->IsVisible() || !Mesh->GetName().StartsWith(Known[0].Kit)) continue;
                    const FVector At = Part->GetComponentLocation();
                    UE_LOG(LogTemp, Display, TEXT("Carton! %s %.1f %.1f %.1f yaw %.1f"), *Mesh->GetName(), At.X, At.Y, At.Z, Part->GetComponentRotation().Yaw);
                }
            }
        }));
}
#endif
