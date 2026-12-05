#include "FrontRoomsPrintMaterialState.h"

#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"

namespace
{
    const FName WayCueCells(TEXT("WayCueCells"));
    const FName WayCueOrigin(TEXT("WayCueOrigin"));
    const FName PrintClock(TEXT("PrintClock"));
}

UMaterialInterface* FFrontRoomsPrintMaterialState::ForSurface(UMaterialInterface* Surface, bool bWallPlate)
{
    if (!Surface || !FApp::CanEverRender()) return Surface;
    const TPair<UMaterialInterface*, bool> Key(Surface, bWallPlate);
    if (const auto* Entry = Materials.Find(Key)) return Entry->Get();

    UTexture* DefaultCells = nullptr;
    if (!Surface->GetTextureParameterValue(FMaterialParameterInfo(WayCueCells), DefaultCells)) return Surface;

    auto* DynamicSource = Cast<UMaterialInstanceDynamic>(Surface);
    UMaterialInterface* Parent = DynamicSource ? DynamicSource->Parent.Get() : Surface;
    if (!Parent) return Surface;
    // Streamed fixture caches can retain this instance during world teardown.
    auto* Instance = UMaterialInstanceDynamic::Create(Parent, GetTransientPackage());
    if (!Instance) return Surface;
    if (DynamicSource) Instance->CopyParameterOverrides(DynamicSource);
    if (bWallPlate) Instance->SetScalarParameterValue(TEXT("FrontRoomsPlanarSnap"), 1.f);
    Materials.Add(Key, TStrongObjectPtr<UMaterialInstanceDynamic>(Instance));
    Instance->SetVectorParameterValue(WayCueOrigin, Origin);
    Instance->SetVectorParameterValue(PrintClock, Clock);
    if (Cells.IsValid()) Instance->SetTextureParameterValue(WayCueCells, Cells.Get());
    return Instance;
}

void FFrontRoomsPrintMaterialState::Update(FVector WorldOrigin, TConstArrayView<FColor> InCells, FLinearColor InClock)
{
    if (Materials.IsEmpty()) return;
    const bool bShow = InCells.Num() == Side * Side;
    if (bShow && !Cells.IsValid())
    {
        auto* Texture = UTexture2D::CreateTransient(Side, Side, PF_B8G8R8A8);
        if (Texture)
        {
            Texture->SRGB = false;
            Texture->NeverStream = true;
            Texture->Filter = TF_Nearest;
            Texture->UpdateResource();
            Cells.Reset(Texture);
            for (auto& Entry : Materials)
                Entry.Value->SetTextureParameterValue(WayCueCells, Texture);
        }
    }

    if (bShow && Cells.IsValid() &&
        (LastCells.Num() != InCells.Num() || FMemory::Memcmp(LastCells.GetData(), InCells.GetData(), InCells.Num() * sizeof(FColor)) != 0))
    {
        LastCells.Reset(InCells.Num());
        LastCells.Append(InCells.GetData(), InCells.Num());
        auto* Next = new TArray<FColor>(LastCells);
        const auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Side, Side);
        Cells->UpdateTextureRegions(0, 1, Region, Side * sizeof(FColor), sizeof(FColor),
            reinterpret_cast<uint8*>(Next->GetData()), [Next](uint8*, const FUpdateTextureRegion2D* Updated)
            {
                delete Next;
                delete Updated;
            });
    }

    const FLinearColor NextOrigin(WorldOrigin.X, WorldOrigin.Y, 300.f, bShow && Cells.IsValid() ? 1.f : 0.f);
    if (NextOrigin == Origin && InClock == Clock) return;
    Origin = NextOrigin;
    Clock = InClock;
    for (auto& Entry : Materials)
    {
        Entry.Value->SetVectorParameterValue(WayCueOrigin, Origin);
        Entry.Value->SetVectorParameterValue(PrintClock, Clock);
    }
}
