#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsRunDreamRunMaterials.h"

#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDreamRunMaterialTest,"FrontRooms.RunStudy.DreamRunMaterials",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDreamRunMaterialTest::RunTest(const FString&)
{
    using namespace FrontRoomsRunDreamRun;
    struct FProfile { const TCHAR* Name; float Tone,Dirt; bool bTravels; };
    const FProfile Cases[]={{TEXT("RunB_Floor"),.15f,.30f,true},{TEXT("RunB_FloorLane"),.10f,.22f,true},
        {TEXT("RunB_FloorAccent"),.15f,.30f,true},{TEXT("RunB_FloorWax"),.18f,.36f,false}};
    const auto Load=[](const TCHAR* Root,const FString& Name)
    {
        const FString Path=FString::Printf(TEXT("%s/M_%s.M_%s"),Root,*Name,*Name);
        return LoadObject<UMaterial>(nullptr,*Path);
    };
    const auto Textures=[](UMaterial& Asset)
    {
        TSet<const UTexture*> Output;
        for (const UMaterialExpression* Expression : Asset.GetExpressions())
            if (const auto* Sample=Cast<UMaterialExpressionTextureSample>(Expression))
                if (Sample->Texture) Output.Add(Sample->Texture.Get());
        return Output;
    };

    for (const auto& Profile : Cases)
    {
        auto* Original=Load(TEXT("/Game/FrontRooms/UnityImported/Materials"),Profile.Name);
        if (!TestNotNull(TEXT("The original corridor finish is imported"),Original)) continue;
        const auto Originals=Textures(*Original);
        for (const bool bMoving : {false,true})
        {
            if (bMoving && !Profile.bTravels) continue;
            const FString Label=FString(Profile.Name)+(bMoving?TEXT("_DreamRunMoving"):TEXT("_DreamRunFixed"));
            auto* Variant=Load(MaterialRoot,Label);
            if (!TestNotNull(Label,Variant)) continue;

            const UMaterialExpressionConstant* MeshUV=nullptr;
            const UMaterialExpressionConstant4Vector* Amounts=nullptr;
            bool bDatum=false;
            for (const UMaterialExpression* Expression : Variant->GetExpressions())
            {
                if (const auto* Vector=Cast<UMaterialExpressionVectorParameter>(Expression))
                    bDatum|=Vector->ParameterName==FName(ProjectionDatum);
                if (const auto* Custom=Cast<UMaterialExpressionCustom>(Expression))
                {
                    for (const auto& Input : Custom->Inputs)
                    {
                        if (Input.InputName==TEXT("UseMeshUV")) MeshUV=Cast<UMaterialExpressionConstant>(Input.Input.Expression);
                        if (Input.InputName==TEXT("MacroAmounts"))
                            Amounts=Cast<UMaterialExpressionConstant4Vector>(Input.Input.Expression);
                    }
                }
            }

            auto Samples=Textures(*Variant);
            bool bSame=Samples.Num()==Originals.Num() && Originals.Num()>0;
            for (auto* Tex : Originals) bSame&=Samples.Contains(Tex);
            TestTrue(Label+TEXT(" uses the correct mesh-vs-world UV, site datum and exactly the original texture set"),
                MeshUV && MeshUV->R==(bMoving?1.f:0.f) && bDatum && bSame);
            TestTrue(Label+TEXT(" keeps source macro tone and only removes dirt for the moving copies"),
                Amounts && FMath::IsNearlyEqual(Amounts->Constant.R,Profile.Tone) &&
                FMath::IsNearlyEqual(Amounts->Constant.G,bMoving?0.f:Profile.Dirt));
        }
    }
    return !HasAnyErrors();
}
#endif
