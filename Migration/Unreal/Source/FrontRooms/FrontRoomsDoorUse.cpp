#include "FrontRoomsDoorUse.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"

namespace FrontRoomsDoorUse
{
    namespace
    {
        void MarkAll(AActor& Door, float Use)
        {
            TInlineComponentArray<UStaticMeshComponent*> Parts(&Door);
            for (UStaticMeshComponent* Part : Parts)
                Part->SetCustomPrimitiveDataFloat(DataSlot, Part->GetComponentTransform().GetDeterminant() < 0. ? -Use : Use);
        }
    }

    void Dress(AActor& Door, float Use)
    {
        Use = FMath::Clamp(Use, .001f, 1.f);
        MarkAll(Door, Use);
        // A tired spring lets the lever hang; one spindle carries both.
        const float Droop = 2.6f * FMath::Square(FMath::Frac(Use * 53.f));
        const FQuat Hang(FVector::RightVector, FMath::DegreesToRadians(-Droop));
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Door);
        for (UStaticMeshComponent* Part : Parts)
            if (Part->GetFName() == TEXT("LeverS") || Part->GetFName() == TEXT("LeverP"))
                Part->SetRelativeRotation(Hang * Part->GetRelativeRotation().Quaternion());
    }

    void DressWindow(AActor& Window, float Use)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Window);
        for (UStaticMeshComponent* Part : Parts)
            if (GetNameSafe(Part->GetStaticMesh()).StartsWith(TEXT("Kit_WindowFrame")))
                Part->SetCustomPrimitiveDataFloat(DataSlot, 2.f + FMath::Clamp(Use, .001f, 1.f));
    }

    void Spread(const UPrimitiveComponent& Source)
    {
        const TArray<float>& Data = Source.GetCustomPrimitiveData().Data;
        if (Source.GetOwner() && Data.IsValidIndex(DataSlot) && Data[DataSlot] != 0.f) MarkAll(*Source.GetOwner(), FMath::Abs(Data[DataSlot]));
    }
}
