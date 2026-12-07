#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP5Scene.h"
#include "FrontRoomsStructuresSP5SignHardware.h"

#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Widgets/Text/STextBlock.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5BladeInkTest, "FrontRooms.Structures.SP5.BladeInk",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP5BladeInkTest::RunTest(const FString&)
{
    auto* World = GEngine ? UWorld::CreateWorld(EWorldType::Game, false) : nullptr;
    if (!TestNotNull(TEXT("The native client creates a test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    FrontRoomsStructuresSP5::FScene Scene;
    if (!TestTrue(TEXT("The real SP5 build mounts the blade with its hardware"), Scene.Build(*World)))
        return false;
    ON_SCOPE_EXIT { Scene.Reset(); };

    const auto* Owner = Scene.GetSceneActor();
    const auto Anchors = FrontRoomsStructuresSP5SignHardware::FindAnchors(*Owner);
    const auto* Board = Owner->FindComponentByTag<UStaticMeshComponent>(TEXT("SP5Sign.BladeBoard"));
    if (!TestTrue(TEXT("The original blade board and two independent face anchors are still mounted"),
        Board && Anchors.BladeFront && Anchors.BladeBack &&
        Board->CalcBounds(Board->GetComponentTransform()).GetBox().GetSize().Equals(FVector(3., 120., 18.44), .02) &&
        Board->GetCollisionEnabled() == ECollisionEnabled::NoCollision))
        return false;

    const USceneComponent* Faces[] = {Anchors.BladeFront, Anchors.BladeBack};
    const double LeftRule[] = {-53.94, -53.94 + 21.7400014};
    bool bOk = true;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Faces); ++Index)
    {
        const auto* Face = Faces[Index];
        const UWidgetComponent* Text = nullptr;
        int32 Quads = 0;
        double Leftmost = TNumericLimits<double>::Max();
        for (const USceneComponent* Part : Face->GetAttachChildren())
        {
            if (Part->ComponentHasTag(TEXT("SP5Sign.BladeInk"))) Text = Cast<UWidgetComponent>(Part);
            if (!Part->ComponentHasTag(TEXT("SP5Sign.BladeChipRule"))) continue;
            const auto* Rule = Cast<UStaticMeshComponent>(Part);
            if (!TestTrue(TEXT("The original unlit chip rule lies 6 mm in front of its face"),
                Rule && Rule->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Rule->CastShadow &&
                Rule->GetMaterial(0) && Rule->GetMaterial(0)->GetFName() == TEXT("M_KitRowKeylineInk") &&
                FMath::IsNearlyEqual(Rule->GetRelativeLocation().X, -.6, .001) &&
                Rule->GetRelativeTransform().GetRotation().GetUpVector().Equals(-FVector::ForwardVector, .0001)))
                return false;
            Leftmost = FMath::Min(Leftmost, Rule->GetRelativeLocation().Y);
            ++Quads;
        }
        bOk &= TestTrue(TEXT("Each face mounts four rules at the correct native left edge including the measured back shift"),
            Quads == 4 && FMath::IsNearlyEqual(Leftmost, LeftRule[Index], .002));
        if (!TestTrue(TEXT("Source glyph layout sits 7 mm in front of each face in independent one-sided world space"), Text &&
            Text->GetWidgetSpace() == EWidgetSpace::World && !Text->GetTwoSided() &&
            Text->GetRelativeLocation().Equals(FVector(-.7, -60., 0.), .002) &&
            Text->GetForwardVector().Equals(-Face->GetForwardVector(), .0001) &&
            Text->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Text->CastShadow))
            return false;
        const auto Widget = Text->GetSlateWidget();
        if (!TestTrue(TEXT("Each face has its three chip glyphs and thirteen title glyphs"), Widget.IsValid() &&
            Widget->GetChildren() && Widget->GetChildren()->Num() == 16))
            return false;
        FString TextRun;
        for (int32 Glyph = 0; Glyph < Widget->GetChildren()->Num(); ++Glyph)
        {
            const auto Child = Widget->GetChildren()->GetChildAt(Glyph);
            if (!TestEqual(TEXT("Every blade slot uses the existing native Slate glyph widget"),
                Child->GetTypeAsString(), FString(TEXT("STextBlock")))) return false;
            TextRun += StaticCastSharedRef<const STextBlock>(Child)->GetText().ToString();
        }
        bOk &= TestEqual(TEXT("The reader sees the source sequence in the same order on both faces"),
            TextRun, FString(TEXT("SP5Run!：一路下坡到卸货间")));
    }
    return bOk;
}

#endif
