#include "FrontRoomsStructuresSP5SignHardware.h"

#include "FrontRoomsSurfaceBinding.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsStructuresSP5SignHardware
{
    namespace
    {
        struct FSourcePoint { float X, Y, Z; };
        struct FMount { FSourcePoint Position, Forward; };
        struct FSourceBox
        {
            FSourcePoint Centre, Size;
            bool bCollision, bShadow;
        };

        // Source layout replay at 2472238a. All positions and box sizes are in Unity metres.
        constexpr FMount PlacardMount = {{1.36f, 1.979f, 3.568f}, {1.f, 0.f, 0.f}};
        constexpr FSourceBox NewPlacardBoxes[] = {
            {{0.f, -0.62649995f, 0.02f}, {1.2f, 1.2529999f, 0.03f}, true, false},
            {{-0.52f, -1.6515f, 0.03f}, {0.04f, 0.79700005f, 0.04f}, false, true},
            {{0.52f, -1.6515f, 0.03f}, {0.04f, 0.79700005f, 0.04f}, false, true},
        };
        constexpr FSourceBox TodayPlacardBoxes[] = {
            {{0.f, -0.69249994f, 0.02f}, {1.2f, 1.3849999f, 0.03f}, true, false},
            {{-0.52f, -1.7175f, 0.03f}, {0.04f, 0.6650001f, 0.04f}, false, true},
            {{0.52f, -1.7175f, 0.03f}, {0.04f, 0.6650001f, 0.04f}, false, true},
        };
        constexpr FMount BladeMount = {{0.7699999f, 2.1784625f, 3.8475f}, {0.f, 0.f, 1.f}};
        constexpr FSourceBox BladeBoxes[] = {
            {{0.f, -0.092199996f, 0.f}, {1.2f, 0.18439999f, 0.03f}, false, false},
            {{0.625f, -0.046099998f, 0.f}, {0.054f, 0.03f, 0.018f}, false, false},
            {{0.625f, -0.1383f, 0.f}, {0.054f, 0.03f, 0.018f}, false, false},
        };
        constexpr FSourcePoint BladeFrontAt = {0.f, 0.f, -0.015f};
        constexpr FSourcePoint BladeBackAt = {0.f, 0.f, 0.015f};
        constexpr FMount MarkMounts[] = {
            {{1.3f, 1.025f, 6.f}, {1.f, 0.f, 0.f}},
            {{1.3f, 1.15f, 9.45f}, {1.f, 0.f, 0.f}},
            {{0.f, 1.8125001f, 13.5f}, {0.f, 0.f, 1.f}},
            {{1.5f, -1.6f, 32.8f}, {0.f, 0.f, 1.f}},
        };
        constexpr FSourceBox MarkLine = {{0.f, -0.25f, 0.f}, {0.01f, 0.5f, 0.01f}, false, false};

        const FName PlacardTag(TEXT("SP5Sign.Placard"));
        const FName BladeFrontTag(TEXT("SP5Sign.BladeFront"));
        const FName BladeBackTag(TEXT("SP5Sign.BladeBack"));
        const FName MarkTags[] =
        {
            TEXT("SP5Sign.MarkRamp"), TEXT("SP5Sign.MarkSteps"),
            TEXT("SP5Sign.MarkShaft"), TEXT("SP5Sign.MarkDock")
        };
        static_assert(UE_ARRAY_COUNT(MarkMounts) == UE_ARRAY_COUNT(MarkTags));

        FVector Axis(FSourcePoint P) { return FVector(P.Z, P.X, P.Y); }
        FVector Cm(FSourcePoint P) { return Axis(P) * 100.; }

        USceneComponent& Anchor(AActor& Owner, USceneComponent& Parent, const FTransform& Local, FName Tag)
        {
            auto* Out = NewObject<USceneComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Out);
            Out->SetupAttachment(&Parent);
            Out->SetMobility(EComponentMobility::Static);
            Out->SetRelativeTransform(Local);
            if (!Tag.IsNone()) Out->ComponentTags.Add(Tag);
            Out->RegisterComponent();
            return *Out;
        }

        FTransform Transform(const FMount& Mount)
        {
            return FTransform(FRotationMatrix::MakeFromXZ(Axis(Mount.Forward), FVector::UpVector).ToQuat(),
                Cm(Mount.Position));
        }

        void MountBox(AActor& Owner, USceneComponent& Parent, UStaticMesh& Cube, UMaterialInterface& Material,
            const FSourceBox& Source, FName Tag)
        {
            const auto Bounds = Cube.GetBoundingBox();
            const FVector Scale = Cm(Source.Size) / Bounds.GetSize();
            auto* Box = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Box);
            Box->SetupAttachment(&Parent);
            Box->SetMobility(EComponentMobility::Static);
            Box->SetStaticMesh(&Cube);
            Box->SetMaterial(0, &Material);
            Box->SetRelativeTransform(FTransform(FQuat::Identity, Cm(Source.Centre) - Scale * Bounds.GetCenter(), Scale));
            Box->SetCollisionProfileName(Source.bCollision ? UCollisionProfile::BlockAll_ProfileName
                : UCollisionProfile::NoCollision_ProfileName);
            Box->SetGenerateOverlapEvents(false);
            Box->SetCastShadow(Source.bShadow);
            Box->SetCanEverAffectNavigation(false);
            Box->ComponentTags.Add(Tag);
            Box->RegisterComponent();
        }

        UMaterialInterface* LoadFinish(const TCHAR* Path)
        {
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, Path));
        }
    }

    bool Build(AActor& Owner, USceneComponent& Root, EVariant Variant)
    {
        if (Root.GetOwner() != &Owner) return false;
        auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        auto* Panel = LoadFinish(TEXT("/Game/FrontRooms/Structures/Hub/Materials/M_HubPanel.M_HubPanel"));
        auto* Post = LoadFinish(TEXT("/Game/FrontRooms/Structures/Hub/Materials/M_HubPost.M_HubPost"));
        auto* Ink = LoadFinish(TEXT("/Game/FrontRooms/UnityImported/Structures/KitRow/M_KitRowGaugeAccent.M_KitRowGaugeAccent"));
        if (!Cube || !Panel || !Post || !Ink) return false;

        auto& Placard = Anchor(Owner, Root, Transform(PlacardMount), PlacardTag);
        const auto& PlacardBoxes = Variant == EVariant::New ? NewPlacardBoxes : TodayPlacardBoxes;
        MountBox(Owner, Placard, *Cube, *Panel, PlacardBoxes[0], TEXT("SP5Sign.PlacardBoard"));
        for (int32 Index = 1; Index < UE_ARRAY_COUNT(PlacardBoxes); ++Index)
            MountBox(Owner, Placard, *Cube, *Post, PlacardBoxes[Index], TEXT("SP5Sign.PlacardPost"));

        auto& Blade = Anchor(Owner, Root, Transform(BladeMount), NAME_None);
        MountBox(Owner, Blade, *Cube, *Panel, BladeBoxes[0], TEXT("SP5Sign.BladeBoard"));
        for (int32 Index = 1; Index < UE_ARRAY_COUNT(BladeBoxes); ++Index)
            MountBox(Owner, Blade, *Cube, *Post, BladeBoxes[Index], TEXT("SP5Sign.BladeStandoff"));
        Anchor(Owner, Blade, FTransform(Cm(BladeFrontAt)), BladeFrontTag);
        Anchor(Owner, Blade, FTransform(FQuat(FVector::UpVector, UE_DOUBLE_PI), Cm(BladeBackAt)), BladeBackTag);

        for (int32 Index = 0; Index < UE_ARRAY_COUNT(MarkMounts); ++Index)
        {
            auto& Mark = Anchor(Owner, Root, Transform(MarkMounts[Index]), MarkTags[Index]);
            MountBox(Owner, Mark, *Cube, *Ink, MarkLine, TEXT("SP5Sign.MarkLine"));
            Mark.SetVisibility(false, true);
        }
        return true;
    }

    FAnchors FindAnchors(const AActor& Owner)
    {
        FAnchors Result;
        Result.Placard = Owner.FindComponentByTag<USceneComponent>(PlacardTag);
        Result.BladeFront = Owner.FindComponentByTag<USceneComponent>(BladeFrontTag);
        Result.BladeBack = Owner.FindComponentByTag<USceneComponent>(BladeBackTag);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(MarkTags); ++Index)
            Result.Marks[Index] = Owner.FindComponentByTag<USceneComponent>(MarkTags[Index]);
        return Result;
    }

    void SetMetricsVisible(const AActor& Owner, bool bVisible)
    {
        for (auto* Anchor : FindAnchors(Owner).Marks)
            if (Anchor) Anchor->SetVisibility(bVisible, true);
    }
}
