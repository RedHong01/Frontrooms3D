#include "FrontRoomsStructuresSP5PlacardInk.h"

#include "FrontRoomsStructuresHubSigns.h"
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

namespace FrontRoomsStructuresSP5PlacardInk
{
    namespace
    {
        using FrontRoomsStructuresSP5SignHardware::EVariant;

        enum class ETint : uint8 { Paper, Grey, LightGrey, Accent };

        struct FLine
        {
            const TCHAR* Text;
            int32 Face;
            double X, Y, Em;
            ETint Tint;
        };

        struct FRule
        {
            double X, Y, Width, Height;
            bool bAccent;
        };

#include "FrontRoomsStructuresSP5PlacardLayout.inl"

        constexpr double WidthCm = 120.;
        constexpr double TextDepthCm = -.2;
        constexpr double RuleDepthCm = -.1;
        constexpr double HeaderHeightCm = 15.;
        constexpr double HeaderDensity = 33. / 6.;
        constexpr double BodyDensity = 30. / 3.3;

        FLinearColor Color(ETint Tint)
        {
            switch (Tint)
            {
                case ETint::Grey: return {.588f, .576f, .545f};
                case ETint::LightGrey: return {.74f, .73f, .70f};
                case ETint::Accent: return {.957f, .875f, .231f};
                default: return {.957f, .945f, .91f};
            }
        }

        template<class Component>
        Component& Part(AActor& Owner, USceneComponent& Face, FName Tag)
        {
            auto* Part = NewObject<Component>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Face);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->ComponentTags.Add(Tag);
            return *Part;
        }

        void AddLines(SCanvas& Canvas, TConstArrayView<FLine> Lines, double Density, double TopCm)
        {
            for (const auto& Line : Lines)
            {
                const double Left = Line.X + WidthCm * .5;
                Canvas.AddSlot()
                    .Position(FVector2D(Left * Density, (-Line.Y - TopCm) * Density))
                    .Size(FVector2D((WidthCm - Left) * Density, Line.Em * Density * 1.7))
                    [SNew(STextBlock)
                        .SimpleTextMode(true)
                        .Font(FrontRoomsStructuresHubSigns::Font(Line.Face, Line.Em * Density * .75))
                        .ColorAndOpacity(Color(Line.Tint))
                        .Text(FText::FromString(Line.Text))];
            }
        }

        void MountCanvas(AActor& Owner, USceneComponent& Face, TSharedRef<SCanvas> Canvas,
            double TopCm, double HeightCm, double Density, FName Tag)
        {
            auto& Draw = Part<UWidgetComponent>(Owner, Face, Tag);
            const FQuat Facing = FRotationMatrix::MakeFromXZ(-FVector::ForwardVector, FVector::UpVector).ToQuat();
            Draw.SetRelativeTransform(FTransform(Facing, FVector(TextDepthCm, -WidthCm * .5, -TopCm), FVector(1. / Density)));
            Draw.SetWidgetSpace(EWidgetSpace::World);
            Draw.SetBlendMode(EWidgetBlendMode::Transparent);
            Draw.SetPivot(FVector2D::ZeroVector);
            Draw.SetDrawSize(FVector2D(FMath::CeilToInt(WidthCm * Density), FMath::CeilToInt(HeightCm * Density)));
            Draw.SetWindowFocusable(false);
            Draw.SetTwoSided(false);
            Draw.SetManuallyRedraw(true);
            Draw.SetSlateWidget(Canvas);
            Draw.RegisterComponent();
            Draw.RequestRedraw();
        }

        void MountRules(AActor& Owner, USceneComponent& Face, UStaticMesh& Plane,
            UMaterialInterface& Paper, UMaterialInterface& Accent)
        {
            const auto Bounds = Plane.GetBoundingBox();
            const FQuat Facing = FRotationMatrix::MakeFromXZ(FVector::RightVector, -FVector::ForwardVector).ToQuat();
            for (const auto& Rule : Rules)
            {
                auto& Draw = Part<UStaticMeshComponent>(Owner, Face,
                    Rule.bAccent ? TEXT("SP5Sign.PlacardAccent") : TEXT("SP5Sign.PlacardKeyline"));
                const FVector Centre(RuleDepthCm, Rule.X, Rule.Y);
                const FVector Scale(Rule.Width / Bounds.GetSize().X, Rule.Height / Bounds.GetSize().Y, 1.);
                Draw.SetStaticMesh(&Plane);
                Draw.SetMaterial(0, Rule.bAccent ? &Accent : &Paper);
                Draw.SetRelativeTransform(FTransform(Facing, Centre - Facing.RotateVector(Scale * Bounds.GetCenter()), Scale));
                Draw.RegisterComponent();
            }
        }
    }

    bool Mount(AActor& Owner, EVariant Variant)
    {
        if (!FApp::CanEverRender() || !FSlateApplication::IsInitialized()) return true;
        auto* Face = FrontRoomsStructuresSP5SignHardware::FindAnchors(Owner).Placard;
        if (!Face) return false;

        const auto FontRoot = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Fonts");
        for (int32 FontFace = 0; FontFace < 3; ++FontFace)
            if (!FPaths::FileExists(FontRoot / FrontRoomsStructuresHubSigns::FontPath(FontFace))) return false;

        auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Paper = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Structures/KitRow/M_KitRowKeylineInk.M_KitRowKeylineInk")));
        auto* Accent = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Structures/KitRow/M_KitRowGaugeAccent.M_KitRowGaugeAccent")));
        if (!Plane || !Paper || !Accent) return false;

        const bool bNew = Variant == EVariant::New;
        const auto Header = SNew(SCanvas).Visibility(EVisibility::HitTestInvisible);
        AddLines(*Header, Heading, HeaderDensity, 0.);
        MountCanvas(Owner, *Face, Header, 0., HeaderHeightCm, HeaderDensity, TEXT("SP5Sign.PlacardHeading"));
        const auto Body = SNew(SCanvas).Visibility(EVisibility::HitTestInvisible);
        AddLines(*Body, Description, BodyDensity, HeaderHeightCm);
        AddLines(*Body, bNew ? MakeArrayView(NewGreybox) : MakeArrayView(TodayGreybox), BodyDensity, HeaderHeightCm);
        AddLines(*Body, Decisions, BodyDensity, HeaderHeightCm);
        MountCanvas(Owner, *Face, Body, HeaderHeightCm, (bNew ? NewHeightCm : TodayHeightCm) - HeaderHeightCm,
            BodyDensity, TEXT("SP5Sign.PlacardBody"));
        MountRules(Owner, *Face, *Plane, *Paper, *Accent);
        return true;
    }
}
