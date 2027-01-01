#include "FrontRoomsPropForms.h"

#include "FrontRoomsCartonShader.h"
#include "FrontRoomsPropUse.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Crc.h"
#include "Misc/PackageName.h"
#include "UObject/ObjectKey.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    constexpr TCHAR Root[] = TEXT("/Game/FrontRooms/UnityImported/Props/");

    FString Form(const FString& Kit, int32 Index)
    {
        return Index == 0 ? Kit : FString::Printf(TEXT("%s__%c"), *Kit, TEXT('A') + Index);
    }

    /** A model in another colour keeps the first one's name inside: Kit_Y_Navy holds Kit_Y_Navy_Kit_Y_LOD0. */
    FString NodeOf(const FString& Kit)
    {
        FString Node = Kit;
        for (int32 At = 0; !FPackageName::DoesPackageExist(Root + Kit / Kit + TEXT("_") + Node + TEXT("_LOD0")); Node.LeftInline(At))
            if (!Node.FindLastChar(TEXT('_'), At) || At <= 4) return Kit;
        return Node;
    }

    /** A model with levels keeps each in a package of its own, one without is a package of its own name. */
    FString Asset(const FString& Kit, const FString& Node, int32 Index, const FString& Level)
    {
        const FString Name = Form(Kit, Index);
        return Root + Name / (Level.IsEmpty() ? Name : Name + TEXT("_") + Form(Node, Index) + Level);
    }

    /** One number for each model and each ten centimetres of the map. Things stand on round numbers, so the cells do not end there. */
    uint32 Roll(uint32 Kit, const FVector& Place)
    {
        const int32 Spot[] = {FMath::FloorToInt32(Place.X * .1 + .37), FMath::FloorToInt32(Place.Y * .1 + .37), FMath::FloorToInt32(Place.Z * .1 + .37)};
        uint32 Value = FCrc::MemCrc32(Spot, sizeof(Spot), Kit);
        Value ^= Value >> 16;
        Value *= 0x7feb352du;
        return Value ^ Value >> 15;
    }

    /** A mesh and the same level of its model's other forms. They stay loaded: a part changes its level many times in one walk. */
    struct FFamily
    {
        TArray<TStrongObjectPtr<UStaticMesh>> Forms;
        uint32 Kit = 0;
    };

    const FFamily& FamilyOf(UStaticMesh& Mesh)
    {
        static TMap<FObjectKey, TUniquePtr<FFamily>> Known;
        if (const auto* Family = Known.Find(&Mesh)) return **Family;
        auto Family = MakeUnique<FFamily>();
        const FString Folder = FPackageName::GetLongPackagePath(Mesh.GetOutermost()->GetName()), Kit = FPackageName::GetShortName(Folder);
        const int32 Count = Folder.StartsWith(Root) ? FrontRoomsPropForms::CountOf(Kit) : 1;
        FString Level = Mesh.GetName();
        const FString Node = Count > 1 ? NodeOf(Kit) : Kit;
        if (Level == Kit) Level.Reset();                 // one level
        if (Count > 1 && (Level.IsEmpty() || Level.RemoveFromStart(Kit + TEXT("_") + Node)))
        {
            Family->Kit = FCrc::StrCrc32(*Kit);
            Family->Forms.Emplace(&Mesh);
            for (int32 Index = 1; Index < Count; ++Index)
            {
                const FString Path = Asset(Kit, Node, Index, Level);
                auto* Other = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPackageName::GetShortName(Path)), nullptr, LOAD_NoWarn | LOAD_Quiet);
                Family->Forms.Emplace(Other ? Other : &Mesh);
            }
        }
        return *Known.Add(&Mesh, MoveTemp(Family));
    }
}

int32 FrontRoomsPropForms::CountOf(const FString& Kit)
{
    check(IsInGameThread());
    static TMap<FString, int32> Known;
    if (const int32* Count = Known.Find(Kit)) return *Count;
    int32 Count = 1;
    if (Kit.StartsWith(TEXT("Kit_")) && !Kit.Contains(TEXT("__")))
    {
        const FString Node = NodeOf(Kit);
        while (Count < 8 && (FPackageName::DoesPackageExist(Asset(Kit, Node, Count, TEXT("_LOD0"))) || FPackageName::DoesPackageExist(Asset(Kit, Node, Count, FString())))) ++Count;
    }
    return Known.Add(Kit, Count);
}

TArray<FName> FrontRoomsPropForms::FormsOf(FName Kit)
{
    TArray<FName> Result;
    const int32 Count = CountOf(Kit.ToString());
    for (int32 Index = 0; Count > 1 && Index < Count; ++Index) Result.Add(FName(Form(Kit.ToString(), Index)));
    return Result;
}

UStaticMesh* FrontRoomsPropForms::At(UStaticMesh* Mesh, const FVector& Place)
{
    if (!Mesh) return nullptr;
    const FFamily& Family = FamilyOf(*Mesh);
    return Family.Forms.IsEmpty() ? Mesh : Family.Forms[Roll(Family.Kit, Place) % Family.Forms.Num()].Get();
}

FVector FrontRoomsPropForms::InMap(const USceneComponent& Part, FVector Place)
{
    const AActor* Owner = Part.GetOwner();
    for (const USceneComponent* At = &Part; At && !(Owner && At == Owner->GetRootComponent()); At = At->GetAttachParent())
        Place = At->GetRelativeTransform().TransformPosition(Place);
    return Place;
}

void FrontRoomsPropForms::Warm(UStaticMesh* Mesh) { if (Mesh) FamilyOf(*Mesh); }

bool FrontRoomsPropForms::WearsOwn(const UMaterialInterface* Material)
{
    if (!Material) return false;
    const FString Name = Material->GetName();
    return Name.EndsWith(FrontRoomsPropUse::Suffix) || Name.RightChop(2) == FrontRoomsCartonShader::Finish;
}

#if !UE_BUILD_SHIPPING
namespace
{
    FAutoConsoleCommandWithWorldAndArgs ListCommand(TEXT("FrontRooms.Props.List"), TEXT("Names every model in the loaded part of the world that begins with one of the given names (Kit_ without any), and where it stands."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Names, UWorld* World)
        {
            for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
            {
                TInlineComponentArray<UStaticMeshComponent*> Parts(*Actor);
                for (const auto* Part : Parts)
                {
                    const UStaticMesh* Mesh = Part->GetStaticMesh();
                    if (!Mesh || !Part->IsVisible()) continue;
                    const FString Name = Mesh->GetName();
                    if (Names.IsEmpty() ? !Name.StartsWith(TEXT("Kit_")) : !Names.ContainsByPredicate([&](const FString& Start) { return Name.StartsWith(Start); })) continue;
                    const FVector At = Part->GetComponentLocation();
                    UE_LOG(LogTemp, Display, TEXT("Prop! %s %.1f %.1f %.1f yaw %.1f"), *Name, At.X, At.Y, At.Z, Part->GetComponentRotation().Yaw);
                }
            }
        }));

    FAutoConsoleCommandWithWorldAndArgs ShowCommand(TEXT("FrontRooms.Props.Show"), TEXT("Stands a model somewhere to look at it: name, x, y, z, yaw and, if wanted, the level. Without a name all of them go away again. Nobody bumps into it."),
        FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Words, UWorld* World)
        {
            static const FName Shown(TEXT("FrontRooms.Props.Shown"));
            if (Words.IsEmpty())
            {
                for (TActorIterator<AStaticMeshActor> Actor(World); Actor; ++Actor)
                    if (Actor->ActorHasTag(Shown)) Actor->Destroy();
                return;
            }
            const auto Number = [&](int32 Index) { return Words.IsValidIndex(Index) ? FCString::Atod(*Words[Index]) : 0.; };
            const FString& Name = Words[0];
            const FString Level = FString::Printf(TEXT("%s_%s_LOD%d"), *Name, *Name, int32(Number(5)));
            auto* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s%s/%s.%s"), Root, *Name, *Level, *Level), nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (!Mesh) Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("%s%s/%s.%s"), Root, *Name, *Name, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (!Mesh) { UE_LOG(LogTemp, Warning, TEXT("There is no model %s."), *Name); return; }
            auto* Actor = World->SpawnActorDeferred<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform(FRotator(0., Number(4), 0.), FVector(Number(1), Number(2), Number(3))));
            Actor->Tags.Add(Shown);
            Actor->SetMobility(EComponentMobility::Movable);
            Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
            Actor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Actor->FinishSpawning(FTransform(FRotator(0., Number(4), 0.), FVector(Number(1), Number(2), Number(3))));
        }));
}
#endif
