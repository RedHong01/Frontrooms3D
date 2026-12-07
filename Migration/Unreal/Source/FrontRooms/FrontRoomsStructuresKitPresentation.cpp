#include "FrontRoomsStructuresKitPresentation.h"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsStructuresHubSigns.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Fonts/CompositeFont.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/Actor.h"
#include "Math/RotationMatrix.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "Widgets/SCanvas.h"
#include "Widgets/Text/STextBlock.h"
#include "../../../UnrealCore/FrontRoomsStructuresKitPresentation.hpp"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsStructuresKitPresentation
{
    namespace
    {
        namespace Source=frontrooms::migration::kit_presentation;
        namespace Signs=FrontRoomsStructuresHubSigns;
        using Source::Point;

        struct FShape { Point At,Size; bool bCollision,bShadow; };
        struct FTextLine { Point At,Tint; int32 Face; float Em; const TCHAR* Value; };
        struct FLabel { Point At; FShape Post; FTextLine Text; };

#include "FrontRoomsStructuresKitPlacard.inl"

        constexpr TCHAR UnitFolder[]=TEXT("/Game/FrontRooms/UnityImported/Structures/KitRow/");
        constexpr TCHAR HubFolder[]=TEXT("/Game/FrontRooms/Structures/Hub/Materials/");
        constexpr TCHAR KitGlyphFont[]=TEXT("FrontRoomsKitRowGlyphs-Regular.ttf");
        struct FFinish { const TCHAR* Name; Point Tint; float Smooth; bool bUnlit; bool bInstanced; };
        constexpr FFinish Finishes[]={
            {TEXT("M_KitRowGridInk"),{.12f,.12f,.12f},.2f,false,true},
            {TEXT("M_KitRowGaugeLight"),{.86f,.85f,.82f},.3f,false,true},
            {TEXT("M_KitRowGaugeAccent"),{.957f,.875f,.231f},0.f,true,true},
            {TEXT("M_KitRowKeylineInk"),{.957f,.945f,.91f},0.f,true,false}
        };

        FVector Cm(Point P) { return FVector(P.z,P.x,P.y)*100.; }
        FLinearColor Color(Point P) { return FLinearColor(P.x,P.y,P.z); }

        UMaterialInterface* LoadFinish(const TCHAR* Folder,const TCHAR* Name)
        {
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
                *FString::Printf(TEXT("%s%s.%s"),Folder,Name,Name)));
        }

        template<class T>
        T& Part(AActor& Actor,USceneComponent& Root,FName Tag)
        {
            auto* Component=NewObject<T>(&Actor,NAME_None,RF_Transient);
            Actor.AddInstanceComponent(Component);
            Component->SetupAttachment(&Root);
            Component->SetMobility(EComponentMobility::Movable);
            Component->ComponentTags.Add(Tag);
            Component->SetCanEverAffectNavigation(false);
            return *Component;
        }

        FTransform BoxTransform(const UStaticMesh& Mesh,FVector Center,FVector Extent,FQuat Rotation)
        {
            const auto Bounds=Mesh.GetBoundingBox();
            const FVector Scale=Extent/Bounds.GetSize();
            return FTransform(Rotation,Center-Rotation.RotateVector(Scale*Bounds.GetCenter()),Scale);
        }

        UStaticMeshComponent& DrawShape(AActor& Actor,USceneComponent& Root,UStaticMesh& Mesh,UMaterialInterface& Material,
            const FTransform& Local,FName Tag,bool bCollision,bool bShadow)
        {
            auto& Shape=Part<UStaticMeshComponent>(Actor,Root,Tag);
            Shape.SetStaticMesh(&Mesh);
            Shape.SetMaterial(0,&Material);
            Shape.SetRelativeTransform(Local);
            Shape.SetCollisionProfileName(bCollision?UCollisionProfile::BlockAll_ProfileName:UCollisionProfile::NoCollision_ProfileName);
            Shape.SetCastShadow(bShadow);
            Shape.RegisterComponent();
            return Shape;
        }

        FTransform FacingWidget(const FTransform& Group,Point Anchor,float Density)
        {
            const auto Rotation=FRotationMatrix::MakeFromXZ(-Group.GetRotation().GetForwardVector(),
                Group.GetRotation().GetUpVector()).ToQuat();
            return FTransform(Rotation,Group.TransformPosition(Cm(Anchor)),FVector(1.f/Density));
        }

        void Widget(AActor& Actor,USceneComponent& Root,const FTransform& Transform,FVector2D Dimensions,FName Tag,TSharedRef<SWidget> Content)
        {
            auto& Draw=Part<UWidgetComponent>(Actor,Root,Tag);
            Draw.SetRelativeTransform(Transform);
            Draw.SetWidgetSpace(EWidgetSpace::World);
            Draw.SetBlendMode(EWidgetBlendMode::Transparent);
            Draw.SetPivot(FVector2D::ZeroVector);
            Draw.SetDrawSize(Dimensions);
            Draw.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Draw.SetCastShadow(false);
            Draw.SetWindowFocusable(false);
            Draw.SetTwoSided(false);
            Draw.SetManuallyRedraw(true);
            Draw.SetSlateWidget(Content);
            Draw.RegisterComponent();
            Draw.RequestRedraw();
        }

        FSlateFontInfo PlacardFont(int32 Face,float PointSize)
        {
            if (Face != 0) return Signs::Font(Face,PointSize);
            static const TSharedPtr<const FCompositeFont> BodyFont=[]
            {
                constexpr auto Hinting=EFontHinting::Default;
                constexpr auto Loading=EFontLoadingPolicy::LazyLoad;
                const FString Folder=FPaths::ConvertRelativePathToFull(
                    FPaths::ProjectContentDir()/TEXT("FrontRooms/RuntimeData/Fonts"));
                auto Font=MakeShared<FCompositeFont>(NAME_None,Folder/Signs::FontPath(0),Hinting,Loading);
                auto& Supplement=Font->SubTypefaces.AddDefaulted_GetRef();
                Supplement.Typeface.AppendFont(NAME_None,Folder/KitGlyphFont,Hinting,Loading);
                // These authored characters are outside the shipped language subset.
                for (int32 Codepoint:{0x6728,0x6A61,0x94DD})
                    Supplement.CharacterRanges.Emplace(Codepoint);
                return Font;
            }();
            return FSlateFontInfo(BodyFont,PointSize);
        }

        TSharedRef<STextBlock> Text(const FTextLine& Line,float Density,float Spacing=1.f)
        {
            return SNew(STextBlock)
                .Font(PlacardFont(Line.Face,Line.Em*100.f*Density*.75f))
                .ColorAndOpacity(Color(Line.Tint))
                .LineHeightPercentage(Spacing)
                .Text(FText::FromString(Line.Value));
        }

#if WITH_EDITOR
        bool SaveFinish(UMaterial& Material,bool bNew)
        {
            UPackage* Package=Material.GetOutermost();
            const FString Filename=FPackageName::LongPackageNameToFilename(Package->GetName(),
                FPackageName::GetAssetPackageExtension());
            if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename),true)) return false;
            Material.PostEditChange();
            if (bNew) FAssetRegistryModule::AssetCreated(&Material);
            Package->MarkPackageDirty();
            FSavePackageArgs Save;
            Save.TopLevelFlags=RF_Public|RF_Standalone;
            return UPackage::SavePackage(Package,&Material,*Filename,Save);
        }

        bool Bake(const FFinish& Finish)
        {
            const FString PackageName=FString(UnitFolder)+Finish.Name;
            const FString ObjectName=PackageName+TEXT(".")+Finish.Name;
            const auto Tint=FrontRoomsLampLens::LinearPropertyBlockEmission(Color(Finish.Tint));
            if (auto* Existing=LoadObject<UMaterial>(nullptr,*ObjectName,nullptr,LOAD_Quiet|LOAD_NoWarn))
            {
                const auto* Data=Existing->GetEditorOnlyData();
                const auto* Node=Cast<UMaterialExpressionConstant3Vector>(
                    Finish.bUnlit?Data->EmissiveColor.Expression:Data->BaseColor.Expression);
                const auto* Roughness=Cast<UMaterialExpressionConstant>(Data->Roughness.Expression);
                const bool bSourceMatches=Node && Node->Constant.Equals(Tint,.00001f) && (Finish.bUnlit ||
                    (Roughness && FMath::IsNearlyEqual(Roughness->R,1.f-Finish.Smooth)));
                if (!bSourceMatches) return false;
                if (!Finish.bInstanced || Existing->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes)) return true;

                Existing->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes,true);
                return SaveFinish(*Existing,false);
            }
            UPackage* Package=CreatePackage(*PackageName);
            auto* Result=NewObject<UMaterial>(Package,FName(Finish.Name),RF_Public|RF_Standalone|RF_Transactional);
            auto* Data=Result->GetEditorOnlyData();
            auto* RGB=NewObject<UMaterialExpressionConstant3Vector>(Result);
            RGB->Material=Result;
            RGB->Constant=Tint;
            Result->GetExpressionCollection().AddExpression(RGB);
            Result->SetShadingModel(Finish.bUnlit?MSM_Unlit:MSM_DefaultLit);
            if (Finish.bUnlit) Data->EmissiveColor.Connect(0,RGB);
            else
            {
                auto* Roughness=NewObject<UMaterialExpressionConstant>(Result);
                Roughness->Material=Result;
                Roughness->R=1.f-Finish.Smooth;
                Result->GetExpressionCollection().AddExpression(Roughness);
                Data->BaseColor.Connect(0,RGB);
                Data->Roughness.Connect(0,Roughness);
            }
            if (Finish.bInstanced) Result->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes,true);
            return SaveFinish(*Result,true);
        }
#endif
    }

    bool FState::Build(UWorld& World)
    {
        Reset();
        auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        auto* Plane=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
        auto* Panel=LoadFinish(HubFolder,TEXT("M_HubPanel"));
        auto* Post=LoadFinish(HubFolder,TEXT("M_HubPost"));
        const auto FontFolder=FPaths::ProjectContentDir()/TEXT("FrontRooms/RuntimeData/Fonts");
        if (!Cube || !Plane || !Panel || !Post || !FPaths::FileExists(FontFolder/KitGlyphFont)) return false;
        for (int32 Face=0;Face<3;++Face)
            if (!FPaths::FileExists(FontFolder/Signs::FontPath(Face))) return false;

        UMaterialInterface* Materials[UE_ARRAY_COUNT(Finishes)];
        for (int32 Index=0;Index<UE_ARRAY_COUNT(Finishes);++Index)
        {
            Materials[Index]=LoadFinish(UnitFolder,Finishes[Index].Name);
            if (!Materials[Index]) return false;
        }
        FActorSpawnParameters Params;
        Params.ObjectFlags|=RF_Transient;
        auto* Actor=World.SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
        if (!Actor) return false;
        Owner=Actor;
        auto* Root=NewObject<USceneComponent>(Actor,TEXT("KitRowSourcePresentation"),RF_Transient);
        Actor->SetRootComponent(Root);
        Actor->AddInstanceComponent(Root);
        Root->RegisterComponent();

        UInstancedStaticMeshComponent* Marks[3];
        for (int32 Index=0;Index<UE_ARRAY_COUNT(Marks);++Index)
        {
            auto& Draw=Part<UInstancedStaticMeshComponent>(*Actor,*Root,TEXT("KitRowUnitMarks"));
            Draw.SetStaticMesh(Cube);
            Draw.SetMaterial(0,Materials[Index]);
            Draw.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Draw.RegisterComponent();
            Marks[Index]=&Draw;
        }
        for (const auto Hall:{Source::Hall::Level0,Source::Hall::Tile})
            Source::Units(Hall,[&](const Source::Mark& Mark)
            {
                Marks[static_cast<int32>(Mark.finish)]->AddInstance(BoxTransform(*Cube,
                    Cm((Mark.min+Mark.max)*.5f),Cm(Mark.max-Mark.min),FQuat::Identity));
            });

        const auto Body=[&](UMaterialInterface& Material,const FTransform& Group,const FShape& Shape,FName Tag)
        {
            DrawShape(*Actor,*Root,*Cube,Material,BoxTransform(*Cube,Group.TransformPosition(Cm(Shape.At)),
                Cm(Shape.Size),Group.GetRotation()),Tag,Shape.bCollision,Shape.bShadow);
        };
        const FQuat LabelTilt(FVector::RightVector,FMath::DegreesToRadians(20.));
        constexpr FShape SmallPanel{{0,0,.01f},{.6f,.34f,.015f},false,true};
        constexpr float LabelDensity=12.f;
        for (const auto& Label:Labels)
        {
            const FTransform Group(LabelTilt,Cm(Label.At));
            Body(*Post,FTransform::Identity,Label.Post,TEXT("KitRowLabelPost"));
            Body(*Panel,Group,SmallPanel,TEXT("KitRowLabelPanel"));
            Widget(*Actor,*Root,FacingWidget(Group,Label.Text.At,LabelDensity),FVector2D(57.,30.)*LabelDensity,
                TEXT("KitRowLabelText"),Text(Label.Text,LabelDensity,1.25f));
        }

        const FTransform Main(Cm(MainForward).Rotation().Quaternion(),Cm(MainAt));
        Body(*Panel,Main,MainPanel,TEXT("KitRowMainPanel"));
        for (const auto& Support:MainPosts) Body(*Post,Main,Support,TEXT("KitRowMainPost"));
        const auto Rule=[&](const FShape& Bar,UMaterialInterface& Material)
        {
            const auto Rot=FRotationMatrix::MakeFromXZ(Main.GetRotation().GetRightVector(),
                -Main.GetRotation().GetForwardVector()).ToQuat();
            const auto Bounds=Plane->GetBoundingBox();
            const FVector Scale(Bar.Size.x*100./Bounds.GetSize().X,Bar.Size.y*100./Bounds.GetSize().Y,1.);
            const FVector Center=Main.TransformPosition(Cm(Bar.At));
            DrawShape(*Actor,*Root,*Plane,Material,FTransform(Rot,Center-Rot.RotateVector(Scale*Bounds.GetCenter()),Scale),
                TEXT("KitRowMainRule"),false,false);
        };
        for (const auto& Bar:MainKeylines) Rule(Bar,*Materials[3]);
        Rule(MainAccent,*Materials[2]);

        const auto Canvas=SNew(SCanvas).Visibility(EVisibility::HitTestInvisible);
        const float HalfWidth=MainPanel.Size.x*.5f;
        const float Density=Signs::PixelsPerCm;
        for (const auto& Line:MainText)
        {
            const auto Pixel=FVector2D((Line.At.x+HalfWidth)*100.,-Line.At.y*100.)*Density;
            const auto Area=FVector2D((HalfWidth-Line.At.x)*100.,Line.Em*150.)*Density;
            Canvas->AddSlot().Position(Pixel).Size(Area)[Text(Line,Density)];
        }
        Widget(*Actor,*Root,FacingWidget(Main,{-HalfWidth,0,MainText[0].At.z},Density),
            FVector2D(MainPanel.Size.x*100.,MainPanel.Size.y*100.)*Density,TEXT("KitRowMainText"),Canvas);
        UE_LOG(LogTemp,Display,TEXT("KIT mounted original unit marks, 14 labels and the source E placard."));
        return true;
    }

    void FState::Reset()
    {
        if (auto* Actor=Owner.Get()) Actor->Destroy();
        Owner.Reset();
    }

#if WITH_EDITOR
    bool BakeUnitFinishes()
    {
        for (const auto& Finish:Finishes) if (!Bake(Finish)) return false;
        return true;
    }
#endif
}
