#include "FrontRoomsExitSignComponent.h"

#include "Engine/StaticMesh.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    UStaticMesh* FindLocaleMesh(FName Kit, const FString& Locale)
    {
        const FString Name = Kit.ToString();
        const FString Leaf = FString::Printf(TEXT("%s_%s_LOD0"), *Name, *Name);
        const FString Path = FString::Printf(
            TEXT("/Game/FrontRooms/UnityImported/WorldText/%s/Props/Models/%s/%s.%s"),
            *Locale, *Name, *Leaf, *Leaf);
        return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    enum class EPrintPart : uint8 { Unknown, Diffuser, DiffuserDead, Face };

    EPrintPart PrintPart(FName Name)
    {
        if (Name == TEXT("ExitSign_Diffuser")) return EPrintPart::Diffuser;
        if (Name == TEXT("ExitSign_Diffuser_Dead")) return EPrintPart::DiffuserDead;
        if (Name == TEXT("ExitSign_Face")) return EPrintPart::Face;
        return EPrintPart::Unknown;
    }

    struct FSignPrintMaterial
    {
        int32 Slot;
        UMaterialInterface* Material;
    };

    bool FindLocalePrints(const UStaticMesh& Mesh, const FString& Locale,
        TArray<FSignPrintMaterial, TInlineAllocator<3>>& Result)
    {
        bool bFoundDiffuser = false, bFoundFace = false;
        const auto& Slots = Mesh.GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            const auto& Slot = Slots[Index];
            auto Part = PrintPart(Slot.MaterialSlotName);
#if WITH_EDITORONLY_DATA
            if (Part == EPrintPart::Unknown) Part = PrintPart(Slot.ImportedMaterialSlotName);
#endif
            const TCHAR* Name = nullptr;
            switch (Part)
            {
            case EPrintPart::Diffuser: Name = TEXT("M_ExitSign_Diffuser"); break;
            case EPrintPart::DiffuserDead: Name = TEXT("M_ExitSign_Diffuser_Dead"); break;
            case EPrintPart::Face: Name = TEXT("M_ExitSign_Face"); break;
            default: continue;
            }
            const FString Path = FString::Printf(
                TEXT("/Game/FrontRooms/RuntimeMaterials/Print/ExitSign/%s/%s.%s"), *Locale, Name, Name);
            auto* Material = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
            if (!Material) return false;
            Result.Add({Index, Material});
            bFoundDiffuser |= Part == EPrintPart::Diffuser || Part == EPrintPart::DiffuserDead;
            bFoundFace |= Part == EPrintPart::Face;
        }
        return bFoundDiffuser && bFoundFace;
    }
}

UFrontRoomsExitSignComponent::UFrontRoomsExitSignComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
}

void UFrontRoomsExitSignComponent::SetAuthoredKit(FName Kit, UStaticMesh& EnglishMesh)
{
    KitName = Kit;
    StockMesh = &EnglishMesh;
    RefreshPrints();
}

void UFrontRoomsExitSignComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
    Super::TickComponent(DeltaTime, TickType, TickFunction);
    RefreshPrints();
}

void UFrontRoomsExitSignComponent::RefreshPrints()
{
    if (!StockMesh) return;
    FString Language = FrontRoomsPhoneText::Language();
    if (RequestedLanguage == Language) return;
    RequestedLanguage = MoveTemp(Language);

    TArray<FSignPrintMaterial, TInlineAllocator<3>> Prints;
    UStaticMesh* Target = nullptr;
    if (RequestedLanguage != TEXT("en"))
    {
        const FString Locale = RequestedLanguage.Replace(TEXT("-"), TEXT("_"));
        auto* Localized = FindLocaleMesh(KitName, Locale);
        if (Localized && FindLocalePrints(*Localized, Locale, Prints)) Target = Localized;
    }
    if (!Target)
    {
        Target = StockMesh;
        Prints.Reset();
        if (!FindLocalePrints(*Target, TEXT("en"), Prints)) Prints.Reset();
    }

    SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Target));
    EmptyOverrideMaterials();
    for (const auto& Print : Prints)
        SetMaterial(Print.Slot, FrontRoomsSurfaceBinding::PrepareForDraw(Print.Material));

    // The floor EXIT has a locked mains circuit and twice the default diffuser gain.
    for (int32 Slot = 0; Slot < GetNumMaterials(); ++Slot)
    {
        auto* Material = GetMaterial(Slot);
        FLinearColor Weights;
        if (Material && Material->GetVectorParameterValue(FMaterialParameterInfo(FrontRoomsExitSign::LampWeights), Weights))
            if (auto* Instance = CreateDynamicMaterialInstance(Slot, Material))
                Instance->SetVectorParameterValue(FrontRoomsExitSign::LampWeights, FLinearColor(2.f, 2.f, 0.f, 0.f));
    }
}
