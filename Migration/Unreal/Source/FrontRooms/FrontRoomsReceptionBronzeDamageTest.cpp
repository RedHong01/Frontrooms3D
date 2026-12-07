#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsDoorBreakLodScene.h"
#include "FrontRoomsDoorDamageMaterial.h"
#include "FrontRoomsStreamedDoor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Lod=FrontRoomsDoorBreakLod;
    namespace Reception=frontrooms::migration::reception_door;

    UStaticMeshComponent* PartOf(AActor& Owner,FName Name)
    {
        // Broken frame parts are named by MakeUniqueObjectName. Match their exact
        // base name independently of the UObject's numeric suffix.
        for (auto* Part:TInlineComponentArray<UStaticMeshComponent*>(&Owner))
            if (Part->GetFName().GetComparisonIndex()==Name.GetComparisonIndex()) return Part;
        return nullptr;
    }

    const UMaterialInterface* SourceSlot(const UStaticMeshComponent& Part,FName Name)
    {
        if (const auto* Mesh=Part.GetStaticMesh().Get())
        {
            const auto& Slots=Mesh->GetStaticMaterials();
            const int32 Index=Slots.IndexOfByPredicate([Name](const FStaticMaterial& Slot)
            {
                return Slot.ImportedMaterialSlotName==Name || Slot.MaterialSlotName==Name;
            });
            if (Index!=INDEX_NONE) return Part.GetMaterial(Index);
        }
        return nullptr;
    }

    const UMaterialExpression* Pin(const UMaterialExpressionCustom& Node,FName Name)
    {
        const auto* Input=Node.Inputs.FindByPredicate([Name](const FCustomInput& X){return X.InputName==Name;});
        return Input?Input->Input.Expression:nullptr;
    }

    bool CheckDamageInputs(const UMaterialInterface& Surface,float Stage)
    {
        float MaterialStage=0.f;
        if (!Surface.GetScalarParameterValue(FMaterialParameterInfo(FrontRoomsDoorDamage::StageParameter),MaterialStage) ||
            !FMath::IsNearlyEqual(MaterialStage,Stage)) return false;

        for (const UMaterialExpression* Expression:Surface.GetMaterial()->GetExpressions())
        {
            const auto* Response=Cast<UMaterialExpressionCustom>(Expression);
            if (!Response || Response->Description!=TEXT("Authored leaf damage onset, fibre, fines and relief")) continue;
            const auto* Fines=Cast<UMaterialExpressionConstant3Vector>(Pin(*Response,TEXT("FinesColor")));
            const auto* Onset=Cast<UMaterialExpressionTextureSample>(Pin(*Response,TEXT("Onset")));
            const auto* Relief=Cast<UMaterialExpressionTextureSample>(Pin(*Response,TEXT("Relief")));
            const auto* Coordinates=Cast<UMaterialExpressionCustom>(Pin(*Response,TEXT("Inside")));
            const auto* Rect=Coordinates?Cast<UMaterialExpressionConstant4Vector>(Pin(*Coordinates,TEXT("DamageRect"))):nullptr;
            return Fines && FMath::IsNearlyEqual(Fines->Constant.R,.15001288f,1.e-6f) &&
                FMath::IsNearlyEqual(Fines->Constant.G,.15001288f,1.e-6f) &&
                FMath::IsNearlyEqual(Fines->Constant.B,.14502205f,1.e-6f) &&
                Onset && Onset->Texture && Onset->Texture->GetFName()==TEXT("Door_Damage_Enamel_O") &&
                Relief && Relief->Texture && Relief->Texture->GetFName()==TEXT("Door_Damage_Enamel_N") &&
                Rect && Rect->Constant.Equals(FLinearColor(.595f,.50f,2.5f,1.f/.72f),1.e-6f);
        }
        return false;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsReceptionBronzeDamage,"FrontRooms.Doors.Leaf.ReceptionBronzeDamage",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsReceptionBronzeDamage::RunTest(const FString&)
{
    auto* World=UWorld::CreateWorld(EWorldType::EditorPreview,false);
    if (!TestNotNull(TEXT("An isolated native reception door world"),World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    constexpr const TCHAR* Stages[]={TEXT("M"),TEXT("D1"),TEXT("D2"),TEXT("TORN")};
    const FName Enamel(TEXT("Door_Enamel"));
    const FName Bronze(TEXT("Prop_SteelBrown"));
    bool bOk=true;
    for (const int32 Sign:{-1,1})
    {
        for (int32 Step=1;Step<=UE_ARRAY_COUNT(Stages);++Step)
        {
            const TCHAR* Stage=Stages[Step-1];
            const FString Profile=FString::Printf(TEXT("M_Prop_SteelBrown_Damage_%s"),Stage);
            auto* Door=World->SpawnActor<AFrontRoomsStreamedDoor>(FVector(30.,Sign*400.+Step*150.,0.),
                FRotator(0.,41.*Sign,0.));
            if (!Door) return false;
            FFrontRoomsStreamedDoorRest Record;
            Record.RelayDamage=Step;
            Record.DamageSourceSide=float(Sign);
            Door->InitializeDoor({FIntPoint(2,1),false},nullptr,Record,EFrontRoomsDoorFinish::Reception,
                Reception::TallTopCm,Reception::Face::S);
            auto* Body=PartOf(*Door,TEXT("DamagedBody"));
            auto* Cassette=PartOf(*Door,TEXT("DamageCassette"));
            auto* Intact=PartOf(*Door,TEXT("LeafMesh"));
            if (!TestTrue(TEXT("A native confirmed A8 door restores the authored steel cassette on either side"),
                Cassette && Cassette->GetStaticMesh() && Body && Body->GetStaticMesh() && Intact &&
                Door->HasAuthoredAppearance() && Door->GetRelayDamageStage()==Step && !Door->RelayMayBreak())) return false;
            const auto* OriginalBodySurface=Body->GetMaterialByName(Enamel);
            const auto* StageSurface=Cassette->GetMaterialByName(Enamel);
            if (!TestTrue(FString::Printf(TEXT("Only the A8 cassette uses %s; the leaf body stays intact bronze"),*Profile),
                StageSurface && StageSurface->GetName()==Profile && OriginalBodySurface &&
                OriginalBodySurface->GetFName()==TEXT("M_Prop_SteelBrown"))) return false;
            bOk &= TestTrue(TEXT("The native stage graph uses the authored atlas, local rectangle and linear grey primer"),
                CheckDamageInputs(*StageSurface,.25f*Step));

            const auto* Frame=PartOf(*Door,TEXT("BreakFrameInsert"));
            const auto* IntactFrame=PartOf(*Door,TEXT("FrameMesh"));
            const FString FrameCase=FString::Printf(TEXT("A8 %s side %+d"),Stage,Sign);
            if (Step<3)
            {
                bOk &= TestTrue(FrameCase+TEXT(" keeps the visible intact frame without a split insert"),
                    !Frame && IntactFrame && IntactFrame->IsVisible());
            }
            else
            {
                const FString ExpectedMesh=FString::Printf(TEXT("Kit_DoorFrameBreak_SteelTall_DA_ins_%s_L0"),Stage);
                bOk &= TestTrue(FrameCase+TEXT(" switches to the visible authored insert (actual ")+
                    GetNameSafe(Frame ? Frame->GetStaticMesh().Get() : nullptr)+TEXT(")"),
                    Frame && Frame->IsVisible() && IntactFrame && !IntactFrame->IsVisible() &&
                    GetNameSafe(Frame->GetStaticMesh().Get())==ExpectedMesh);
                const auto* InstalledBronze=Frame ? SourceSlot(*Frame,Bronze) : nullptr;
                const auto* InstalledPlastic=Frame ? SourceSlot(*Frame,TEXT("Prop_PlasticBlack")) : nullptr;
                bOk &= TestEqual(FrameCase+TEXT(" keeps the frame's original bronze finish"),
                    GetPathNameSafe(InstalledBronze),
                    FString(TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_SteelBrown.M_Prop_SteelBrown")));
                bOk &= TestEqual(FrameCase+TEXT(" keeps the frame's original black plastic"),
                    GetPathNameSafe(InstalledPlastic),
                    FString(TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PlasticBlack.M_Prop_PlasticBlack")));
            }

            const auto* Current=Cassette->GetStaticMesh().Get();
            const FString Family=FPaths::GetCleanFilename(FPaths::GetPath(Current->GetOutermost()->GetName()));
            const FString Stem=FString::Printf(TEXT("cas_%s"),Stage);
            for (int32 Tier=0;Tier<3;++Tier)
            {
                const auto* Sibling=Lod::FindPart(Family,Stem,Tier);
                if (!Sibling) return false;
                const int32 Slot=Sibling->GetMaterialIndex(Enamel);
                if (!TestTrue(TEXT("Every real steel cassette tier keeps the authored Door_Enamel slot"),Slot!=INDEX_NONE))
                    return false;
                const auto Pair=Lod::ResolvePreparedMaterial(*Cassette,*Sibling,Slot);
                bOk &= TestTrue(TEXT("Every native LOD resolves the exact stage surface and its matching faded native graph"),
                    Pair.Stock.Get()==StageSurface && Pair.Fade && Pair.Fade->GetBlendMode()==BLEND_Masked &&
                    Pair.Fade->GetName()==Profile+TEXT("_OfficeLodFade") && CheckDamageInputs(*Pair.Fade,.25f*Step));
            }
        }
    }
    return bOk;
}

#endif
