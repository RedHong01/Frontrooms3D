#include "FrontRoomsDoorBreakKits.h"

#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/World.h"
#include "FrontRoomsBreakDust.h"
#include "FrontRoomsDoorDust.h"
#include "FrontRoomsOfficeKitLod.h"
#include "Materials/Material.h"
#include "Misc/PackageName.h"

namespace
{
    UFrontRoomsDoorBreakKits* Kits(const UWorld* World)
    {
        auto* Game = World && World->IsGameWorld() ? World->GetGameInstance() : nullptr;
        return Game ? Game->GetSubsystem<UFrontRoomsDoorBreakKits>() : nullptr;
    }
}

void UFrontRoomsDoorBreakKits::Prepare(const UWorld* World, const FDoor& Door)
{
    auto* Self = Kits(World);
    if (!Self) return;
    PrepareDust(World);
    FFrontRoomsDoorDust::Prepare(Door.Family);
    // Doors of one kind need the same files: only the first of them names them.
    bool bKnown = false;
    Self->Kinds.Add(FString::Printf(TEXT("%s %s %d %d %d %d %d"), *FString::Join(Door.Bodies, TEXT("+")), *Door.Face,
        static_cast<int32>(Door.Family), Door.Motif, Door.Throw, Door.bWoodFrame, Door.bWard), &bKnown);
    if (bKnown) return;
    const bool bSteel = Door.Family == EFrontRoomsDoorDebrisFamily::Steel;
    const FString Cassette = FString::Printf(TEXT("%s_M%d"),
        bSteel ? TEXT("Kit_DoorLeafBreak_Steel_DA") : TEXT("Kit_DoorLeafBreak_Veneer_DA"), Door.Motif);
    const FString Frame = Door.bWoodFrame ? TEXT("Kit_DoorFrameBreak_Wood_DA")
        : Door.Bodies.Num() > 1 ? TEXT("Kit_DoorFrameBreak_SteelTall_DA") : TEXT("Kit_DoorFrameBreak_Steel_DA");

    TArray<FSoftObjectPath> Paths;
    const auto Part = [&Paths](const FString& Kit, const FString& Name)
    {
        const FString Object = Kit + TEXT("_") + Name;
        Paths.Emplace(FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), *Kit, *Object, *Object));
    };
    const auto Tiers = [&Part](const FString& Kit, const TCHAR* Name, int32 Count)
    {
        for (int32 Tier = 0; Tier < Count; ++Tier) Part(Kit, FString::Printf(TEXT("%s_L%d"), Name, Tier));
    };
    const auto Surface = [&Paths](const FString& Name, bool bFade)
    {
        Paths.Emplace(FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), *Name, *Name));
        if (bFade) Paths.Emplace(FString::Printf(TEXT("/Game/FrontRooms/OfficeLod/%s_OfficeLodFade.%s_OfficeLodFade"), *Name, *Name));
    };

    for (const FString& Body : Door.Bodies) Tiers(Body, TEXT("body"), 3);
    for (const TCHAR* Stage : {TEXT("M"), TEXT("D1"), TEXT("D2"), TEXT("TORN")})
    {
        Tiers(Cassette, *FString::Printf(TEXT("cas_%s"), Stage), 3);
        if (Door.bWard) Tiers(Cassette, *FString::Printf(TEXT("armor_%s"), Stage), 2);
        Surface(FString::Printf(TEXT("M_%s_Damage_%s"), *Door.Face, Stage), true);
    }
    Surface(FString::Printf(TEXT("M_%s"), *Door.Face), true); // what the broken leaf keeps of its finish
    if (!bSteel) Part(Cassette, TEXT("leak_M"));
    Part(Cassette, TEXT("leak_D1"));
    Part(Cassette, TEXT("leak_D2"));
    Surface(TEXT("M_Door_LeakCard"), true);
    if (Door.bWard)
    {
        Part(Door.Bodies[0], TEXT("armor_win_L2"));
        Surface(TEXT("M_Prop_StainlessSatin"), true);
    }
    Tiers(Frame, TEXT("body"), 3);
    if (Door.bWoodFrame)
    {
        Tiers(Frame, TEXT("ins_SPLIT"), 3);
        Tiers(Frame, TEXT("ins_SPLIT_teeth"), 2);
    }
    else
    {
        Tiers(Frame, TEXT("ins_D2"), 3);
        Tiers(Frame, TEXT("ins_TORN"), 3);
    }
    FFrontRoomsDoorDebris::Prepare(Door.Motif, Door.Throw, Door.Family, Paths);
    Self->Load(MoveTemp(Paths));
}

void UFrontRoomsDoorBreakKits::PrepareDust(const UWorld* World)
{
    auto* Self = Kits(World);
    if (!Self || !UFrontRoomsBreakDust::IsWanted()) return;
    TArray<FSoftObjectPath> Paths;
    UFrontRoomsBreakDust::ListAssets(Paths);
    Self->Load(MoveTemp(Paths));
}

void UFrontRoomsDoorBreakKits::Load(TArray<FSoftObjectPath> Paths)
{
    Paths.RemoveAll([this](const FSoftObjectPath& Path)
    {
        bool bKnown = false;
        Asked.Add(Path, &bKnown);
        return bKnown;
    });
    if (Paths.IsEmpty()) return;
    const auto Done = FStreamableDelegate::CreateUObject(this, &UFrontRoomsDoorBreakKits::LoadFades, Paths);
    if (auto Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(MoveTemp(Paths), Done,
        FStreamableManager::DefaultAsyncLoadPriority, false, false, TEXT("Door and window break kits")))
        Held.Add(MoveTemp(Handle));
}

// The broken leaf's levels of detail fade into each other with their own copy of every surface.
void UFrontRoomsDoorBreakKits::LoadFades(TArray<FSoftObjectPath> Loaded)
{
    TArray<FSoftObjectPath> Fades;
    TSet<const UMaterialInterface*> Seen;
    for (const auto& Path : Loaded)
        if (const auto* Mesh = Cast<UStaticMesh>(Path.ResolveObject()))
            for (const auto& Slot : Mesh->GetStaticMaterials())
            {
                const UMaterialInterface* Surface = Slot.MaterialInterface;
                bool bSeen = false;
                Seen.Add(Surface, &bSeen);
                if (bSeen || !Surface || !Surface->GetMaterial()) continue;
                const auto Fade = FrontRoomsOfficeKitLod::FadeMaterialPath(*Surface->GetMaterial());
                if (!Asked.Contains(Fade) && FPackageName::DoesPackageExist(Fade.GetLongPackageName())) Fades.AddUnique(Fade);
            }
    Load(MoveTemp(Fades));
}

bool UFrontRoomsDoorBreakKits::IsLoading() const
{
    return Held.ContainsByPredicate([](const TSharedPtr<FStreamableHandle>& Handle) { return Handle && !Handle->HasLoadCompleted(); });
}

void UFrontRoomsDoorBreakKits::Deinitialize()
{
    for (const auto& Handle : Held) if (Handle) Handle->ReleaseHandle();
    Held.Reset();
    Asked.Reset();
    Kinds.Reset();
    Super::Deinitialize();
}
