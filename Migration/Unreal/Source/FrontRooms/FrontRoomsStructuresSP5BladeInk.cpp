#include "FrontRoomsStructuresSP5BladeInk.h"

#include "FrontRoomsStructuresHubSigns.h"
#include "FrontRoomsStructuresSP5SignHardware.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "Widgets/SCanvas.h"
#include "Widgets/Text/STextBlock.h"

namespace FrontRoomsStructuresSP5BladeInk
{
    namespace
    {
        constexpr float WidthCm = 120.f;
        constexpr float HeightCm = 18.44f;
        constexpr float EmCm = 6.3f;
        constexpr int32 SourceRaster = 35;
        constexpr float PixelsPerCm = SourceRaster / EmCm;

        struct FLine
        {
            const TCHAR* Text;
            int32 Face;
            double X, Y;
            TConstArrayView<int32> Advances;
        };
        struct FRule { double X, Y, Z, Width, Height; };

        // Source coordinates and font advances measured in Unity 6000.6.3f1 at 2472238a.
        constexpr double BackShiftCm = 21.7400014;
        constexpr double TextDepthCm = -0.7;
        constexpr int32 CodeAdvances[] = {21, 21, 21};
        constexpr int32 TitleAdvances[] = {24, 22, 22, 13, 35, 35, 35, 35, 35, 35, 35, 35, 35};
        const FLine Lines[] = {
            {TEXT("SP5"), 2, -52.98, -4.9611997, CodeAdvances},
            {TEXT("Run!：一路下坡到卸货间"), 1, -39.020002, -4.3059997, TitleAdvances},
        };
        constexpr FRule Rules[] = {
            {-47.31, -6.0599994, -0.6, 13.38, 0.12},
            {-47.31, -12.3799995, -0.6, 13.38, 0.12},
            {-40.68, -9.2199996, -0.6, 0.12, 6.44},
            {-53.94, -9.2199996, -0.6, 0.12, 6.44},
        };

        const FName TextTag(TEXT("SP5Sign.BladeInk"));
        const FName RuleTag(TEXT("SP5Sign.BladeChipRule"));

        void MountKeyline(AActor& Owner, USceneComponent& Face, UStaticMesh& Plane, UMaterialInterface& Ink,
            double ShiftCm)
        {
            const auto Bounds = Plane.GetBoundingBox();
            const FQuat Rotation = FRotationMatrix::MakeFromXZ(FVector::RightVector, -FVector::ForwardVector).ToQuat();
            for (const auto& Rule : Rules)
            {
                const FVector Centre(Rule.Z, Rule.X + ShiftCm, Rule.Y);
                const FVector Scale(Rule.Width / Bounds.GetSize().X, Rule.Height / Bounds.GetSize().Y, 1.);
                auto* Part = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
                Owner.AddInstanceComponent(Part);
                Part->SetupAttachment(&Face);
                Part->SetMobility(EComponentMobility::Static);
                Part->SetStaticMesh(&Plane);
                Part->SetMaterial(0, &Ink);
                Part->SetRelativeTransform(FTransform(Rotation,
                    Centre - Rotation.RotateVector(Scale * Bounds.GetCenter()), Scale));
                Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Part->SetCastShadow(false);
                Part->SetCanEverAffectNavigation(false);
                Part->ComponentTags.Add(RuleTag);
                Part->RegisterComponent();
            }
        }

        void MountText(AActor& Owner, USceneComponent& Face, double ShiftCm)
        {
            const auto Canvas = SNew(SCanvas).Visibility(EVisibility::HitTestInvisible);
            const FLinearColor Ink(.957f, .945f, .91f);
            for (const auto& Line : Lines)
            {
                const auto Font = FrontRoomsStructuresHubSigns::Font(Line.Face, SourceRaster * .75f);
                const double StartX = (Line.X + ShiftCm + WidthCm * .5) * PixelsPerCm;
                const double Top = -Line.Y * PixelsPerCm;
                int32 PixelAdvance = 0;
                for (int32 I = 0; I < Line.Advances.Num(); ++I)
                {
                    Canvas->AddSlot().Position(FVector2D(StartX + PixelAdvance, Top))
                        .Size(FVector2D(SourceRaster, SourceRaster * 1.7f))
                        [SNew(STextBlock)
                            .SimpleTextMode(true)
                            .Font(Font)
                            .ColorAndOpacity(Ink)
                            .Text(FText::FromString(FString::Chr(Line.Text[I])))];
                    PixelAdvance += Line.Advances[I];
                }
            }

            auto* Draw = NewObject<UWidgetComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Draw);
            Draw->SetupAttachment(&Face);
            Draw->SetMobility(EComponentMobility::Movable);
            const FQuat Facing = FRotationMatrix::MakeFromXZ(-FVector::ForwardVector, FVector::UpVector).ToQuat();
            Draw->SetRelativeTransform(FTransform(Facing, FVector(TextDepthCm, -WidthCm * .5, 0.), FVector(1. / PixelsPerCm)));
            Draw->SetWidgetSpace(EWidgetSpace::World);
            Draw->SetBlendMode(EWidgetBlendMode::Transparent);
            Draw->SetPivot(FVector2D::ZeroVector);
            Draw->SetDrawSize(FVector2D(FMath::CeilToInt(WidthCm * PixelsPerCm), FMath::CeilToInt(HeightCm * PixelsPerCm)));
            Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Draw->SetCastShadow(false);
            Draw->SetCanEverAffectNavigation(false);
            Draw->SetWindowFocusable(false);
            Draw->SetTwoSided(false);
            Draw->SetManuallyRedraw(true);
            Draw->SetSlateWidget(Canvas);
            Draw->ComponentTags.Add(TextTag);
            Draw->RegisterComponent();
            Draw->RequestRedraw();
        }
    }

    bool Mount(AActor& Owner)
    {
        if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) return true;
        const auto Anchors = FrontRoomsStructuresSP5SignHardware::FindAnchors(Owner);
        if (!Anchors.BladeFront || !Anchors.BladeBack) return false;

        const FString FontRoot = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts");
        for (const auto& Line : Lines)
            if (!FPaths::FileExists(FontRoot / FrontRoomsStructuresHubSigns::FontPath(Line.Face))) return false;
        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Ink = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Structures/KitRow/M_KitRowKeylineInk.M_KitRowKeylineInk")));
        if (!Plane || !Ink) return false;

        MountKeyline(Owner, *Anchors.BladeFront, *Plane, *Ink, 0.);
        MountText(Owner, *Anchors.BladeFront, 0.);
        MountKeyline(Owner, *Anchors.BladeBack, *Plane, *Ink, BackShiftCm);
        MountText(Owner, *Anchors.BladeBack, BackShiftCm);
        return true;
    }
}
