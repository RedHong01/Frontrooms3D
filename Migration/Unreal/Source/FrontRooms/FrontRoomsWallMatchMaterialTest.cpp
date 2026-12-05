#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWallMatchMaterialTest, "FrontRooms.Materials.WallMatchOverrides",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWallMatchMaterialTest::RunTest(const FString&)
{
    const FName SnapName(TEXT("FrontRoomsPlanarSnap"));
    const FName BumpName(TEXT("FrontRoomsBumpScale"));
    const FMaterialParameterInfo Snap(SnapName);
    const FMaterialParameterInfo Bump(BumpName);
    const struct FCase { const TCHAR* Profile; float BumpDefault; bool bPrinted; } Cases[] = {
        { TEXT("L0_Wallpaper"), 1.f, true },
        { TEXT("L0_Wallpaper_Shift"), .8f, true },
        { TEXT("Office_Wall"), .8f, false },
        { TEXT("Office_Wall_Fresh"), .8f, false },
        { TEXT("Office_Wall_CutIn"), .8f, false }
    };
    for (const auto& Case : Cases)
    {
        const FString Name = FString::Printf(TEXT("M_%s"), Case.Profile);
        auto* Parent = LoadObject<UMaterial>(nullptr,
            *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), *Name, *Name));
        if (!TestNotNull(Name, Parent)) return false;
        auto* Plate = UMaterialInstanceDynamic::Create(Parent, GetTransientPackage());
        auto* Wall = UMaterialInstanceDynamic::Create(Parent, GetTransientPackage());
        if (!Plate || !Wall) return false;

        int32 SnapInputs = 0, BumpInputs = 0;
        for (const UMaterialExpression* Expression : Parent->GetExpressions())
        {
            if (const auto* Code = Cast<UMaterialExpressionCustom>(Expression))
                for (const auto& Input : Code->Inputs)
                {
                    const auto* Parameter = Cast<UMaterialExpressionScalarParameter>(Input.Input.Expression);
                    if (!Parameter) continue;
                    SnapInputs += Parameter->ParameterName == SnapName;
                    BumpInputs += Parameter->ParameterName == BumpName;
                }
        }
        TestTrue(FString::Printf(TEXT("%s binds the wall projection and bump parameters into its native graph"), *Name),
            SnapInputs == (Case.bPrinted ? 2 : 1) && BumpInputs == 1);

        float SnapDefault = -1.f, BumpDefault = -1.f;
        TestTrue(FString::Printf(TEXT("%s preserves the exact authored snap and bump values"), *Name),
            Wall->GetScalarParameterValue(Snap, SnapDefault) && SnapDefault == 0.f &&
            Wall->GetScalarParameterValue(Bump, BumpDefault) && BumpDefault == Case.BumpDefault);
        Plate->SetScalarParameterValue(SnapName, 1.f);
        if (!Case.bPrinted) Plate->SetScalarParameterValue(BumpName, 0.f);
        float PlateSnap = -1.f, PlateBump = -1.f, WallSnap = -1.f, WallBump = -1.f;
        TestTrue(FString::Printf(TEXT("%s applies WallMatch only to the individual plate"), *Name),
            Plate->GetScalarParameterValue(Snap, PlateSnap) && PlateSnap == 1.f &&
            Plate->GetScalarParameterValue(Bump, PlateBump) && PlateBump == (Case.bPrinted ? Case.BumpDefault : 0.f) &&
            Wall->GetScalarParameterValue(Snap, WallSnap) && WallSnap == 0.f &&
            Wall->GetScalarParameterValue(Bump, WallBump) && WallBump == Case.BumpDefault);
    }
    return true;
}

#endif
