#include "FrontRoomsRunLookBackHardware.h"

#include "../../../UnrealCore/FrontRoomsRunEndLookBack.hpp"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunLookBackHardware
{
    namespace Source = frontrooms::migration::run_recede::look_back;

    namespace
    {
        constexpr TCHAR RubberPackage[] = TEXT("/Game/FrontRooms/RuntimeMaterials/RunStudy/M_RunStudy_LookBackSweep");
        constexpr TCHAR RubberName[] = TEXT("M_RunStudy_LookBackSweep");
        constexpr TCHAR SteelPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin");
        const FVector BarHome(50., 6., 100.);

        FVector HeadSpace(frontrooms::migration::run_recede::Point Point)
        {
            return FVector(Point.z, Point.x, Point.y);
        }

        UStaticMesh* Cube()
        {
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(
                LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        }

        UStaticMeshComponent* Mount(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh, UMaterialInterface& Material,
                                    const FVector& CenterCm, const FVector& SizeMetres, FName Tag)
        {
            auto* Piece = NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Piece);
            Piece->SetupAttachment(&Parent);
            Piece->SetMobility(EComponentMobility::Movable);
            Piece->SetStaticMesh(&Mesh);
            Piece->SetMaterial(0,&Material);
            Piece->SetRelativeLocation(CenterCm);
            // UE's BasicShapes cube is 100 cm on each axis.
            Piece->SetRelativeScale3D(SizeMetres);
            Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Piece->SetGenerateOverlapEvents(false);
            Piece->SetCanEverAffectNavigation(false);
            Piece->SetCastShadow(true);
            Piece->ComponentTags.Add(Tag);
            Piece->RegisterComponent();
            return Piece;
        }
    }

    bool FSweeps::Build(AActor& Owner, USceneComponent& Head)
    {
        if (Top.IsValid()) return Sides[0].IsValid() && Sides[1].IsValid();
        UStaticMesh* Mesh = Cube();
        const FString Path = FString::Printf(TEXT("%s.%s"),RubberPackage,RubberName);
        auto* Rubber = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
        if (!Mesh || !Rubber) return false;

        const FVector Seated = HeadSpace(Source::Tail::Knock(.08f,true,false).sweep);
        for (int32 Index=0; Index<2; ++Index)
        {
            const float Sign = Index==0 ? -1.f : 1.f;
            Sides[Index] = Mount(Owner,Head,*Mesh,*Rubber,
                HeadSpace({Sign*(Source::HeadHalf+.01f),Source::HeadTop*.5f,0.f})*100.,
                Seated,TEXT("RunLookBackSideSweep"));
        }
        Top = Mount(Owner,Head,*Mesh,*Rubber,FVector(0.,0.,(Source::HeadTop+.01f)*100.),
            HeadSpace({2.f*Source::HeadHalf,.02f,.06f}),TEXT("RunLookBackTopSweep"));
        return true;
    }

    void FSweeps::Apply(const Source::Motion& Motion) const
    {
        // Source PlaceHead relaxes during every step, including its Hanging wait.
        float SecondsAfterKnock = 0.f;
        if (Motion.TailState()==Source::TailPhase::Idle)
            SecondsAfterKnock = .08f;
        else if (Motion.TailState()==Source::TailPhase::Settling)
            SecondsAfterKnock = FMath::Max(0.f, Motion.TailClock()-Motion.Geometry().LastLand());

        const FVector Size = HeadSpace(Source::Tail::Knock(SecondsAfterKnock,true,false).sweep);
        for (const auto& Side : Sides)
            if (auto* Piece = Side.Get()) Piece->SetRelativeScale3D(Size);
    }

    UStaticMeshComponent* MountPanicBar(AActor& Owner, USceneComponent& GoalHinge)
    {
        UStaticMesh* Mesh = Cube();
        auto* Steel = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,SteelPath));
        if (!Mesh || !Steel) return nullptr;
        // Goal hinge local +Y faces the corridor. Unity hinge local -Z addresses that same side.
        return Mount(Owner,GoalHinge,*Mesh,*Steel,BarHome,FVector(.8,.05,.05),TEXT("RunLookBackPanicBar"));
    }

    void SetPanicBarLift(UStaticMeshComponent& Bar, float LiftMetres)
    {
        Bar.SetRelativeLocation(BarHome+FVector(0.,0.,LiftMetres*100.));
    }

#if WITH_EDITOR
    bool GenerateMaterials()
    {
        const FString Path = FString::Printf(TEXT("%s.%s"),RubberPackage,RubberName);
        auto* Rubber = LoadObject<UMaterial>(nullptr,*Path,nullptr,LOAD_Quiet|LOAD_NoWarn);
        UPackage* Package = Rubber ? Rubber->GetOutermost() : CreatePackage(RubberPackage);
        const FName Recipe(TEXT("FrontRooms.SP7.LookBackSweep"));
        constexpr TCHAR Revision[] = TEXT("1");
        if (Rubber && Package->GetMetaData().GetValue(Rubber,Recipe)==Revision) return true;

        const bool bNew = !Rubber;
        if (bNew) Rubber = NewObject<UMaterial>(Package,FName(RubberName),RF_Public|RF_Standalone|RF_Transactional);
        if (!Rubber) return false;
        Rubber->PreEditChange(nullptr);
        Rubber->GetExpressionCollection().Empty();
        Rubber->MaterialDomain = MD_Surface;
        Rubber->BlendMode = BLEND_Opaque;
        Rubber->SetShadingModel(MSM_DefaultLit);
        auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Rubber);
        Color->Material = Rubber;
        Color->Constant = FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.07f,.07f,.07f));
        auto* Roughness = NewObject<UMaterialExpressionConstant>(Rubber);
        Roughness->Material = Rubber;
        Roughness->R = 1.f-.25f;
        Rubber->GetExpressionCollection().AddExpression(Color);
        Rubber->GetExpressionCollection().AddExpression(Roughness);
        Rubber->GetEditorOnlyData()->BaseColor.Connect(0,Color);
        Rubber->GetEditorOnlyData()->Roughness.Connect(0,Roughness);
        Rubber->PostEditChange();
        if (bNew) FAssetRegistryModule::AssetCreated(Rubber);
        Package->GetMetaData().SetValue(Rubber,Recipe,Revision);
        Package->MarkPackageDirty();
        const FString Filename = FPackageName::LongPackageNameToFilename(RubberPackage,FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public|RF_Standalone;
        return UPackage::SavePackage(Package,Rubber,*Filename,Args);
    }
#endif
}
