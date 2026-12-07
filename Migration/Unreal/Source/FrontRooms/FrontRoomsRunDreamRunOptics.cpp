#include "FrontRoomsRunDreamRunOptics.h"

#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "FrontRoomsAmbientToneMaterial.h"
#include "FrontRoomsAuthoredReflection.h"
#include "FrontRoomsRunEmergencyOptics.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInstanceDynamic.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunDreamRun
{
    namespace
    {
        using namespace OpticsSource;

        constexpr TCHAR AmbientAsset[]=TEXT("M_DreamRun_Trilight");
        constexpr TCHAR OpticsFolder[]=TEXT("/Game/FrontRooms/RuntimeMaterials/RunFarShore/");
        const FName HaloRadiance(TEXT("RunSoffitHaloRadiance"));
        const FName ProbeConstant(TEXT("ProbeConstant"));
        const FName ProbeVertical(TEXT("ProbeVertical"));
        const FName ProbeQuadratic(TEXT("ProbeQuadratic"));

        FString PackagePath() { return FString(OpticsFolder)+AmbientAsset; }
        FString AmbientPath() { return PackagePath()+TEXT(".")+AmbientAsset; }

        UTextureCube* LoadProbe(const TCHAR* Name)
        {
            const FString Path=FString(OpticsFolder)+Name+TEXT(".")+Name;
            auto* Result=LoadObject<UTextureCube>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
#if WITH_EDITOR
            if (Result) Result->BlockOnAnyAsyncBuild();
#endif
            return Result;
        }

        FLinearColor Linear(const RGB& Value)
        {
            return FLinearColor(Value[0],Value[1],Value[2],0.f);
        }
    }

    void FOptics::Initialise(USceneComponent& Root)
    {
        Corridor.Reserve(StripShadows::Count);
        Hall.Reserve(9);
        auto& Owner=*Root.GetOwner();
        using namespace FrontRoomsRunEmergencyOptics;
        if (auto* Material=Load(EOptic::Soffit))
        {
            HaloMaterial=Material;
            HaloMesh=CreateMesh(Owner,*Material,EOptic::Soffit);
        }
        if (!HaloMesh.IsValid())
            UE_LOG(LogTemp,Warning,TEXT("SP7 Dream Run soffit halos require the RunOrdinaryEmergencyOnly material bake."));

        auto* Base=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,*AmbientPath(),nullptr,LOAD_NoWarn|LOAD_Quiet));
        ArmedCube.Reset(LoadProbe(TEXT("T_FarShore_Level0")));
        TrippedCube.Reset(LoadProbe(TEXT("T_FarShore_DeadLamp")));
        if (Base && ArmedCube.IsValid() && TrippedCube.IsValid())
        {
            auto* Component=NewObject<UPostProcessComponent>(&Owner,TEXT("DreamRunAuthoredEnvironment"),RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Root);
            if (auto* Specular=FrontRoomsAuthoredReflection::Bind(*Component,*ArmedCube.Get(),ReflectionLinear))
            {
                auto* Diffuse=UMaterialInstanceDynamic::Create(Base,Component);
                auto* Blendable=NewObject<UFrontRoomsAmbientToneBlendable>(Component,NAME_None,RF_Transient);
                Blendable->Bind(*Diffuse);
                Component->Settings.AddBlendable(Blendable,1.f);
                Component->bUnbound=true;
                Component->Priority=6.f;
                // The additive passes supply both indirect terms for this opt-in scene.
                Component->Settings.bOverride_DynamicGlobalIlluminationMethod=true;
                Component->Settings.DynamicGlobalIlluminationMethod=EDynamicGlobalIlluminationMethod::None;
                Component->Settings.bOverride_ReflectionMethod=true;
                Component->Settings.ReflectionMethod=EReflectionMethod::None;
                AmbientMaterial=Diffuse;
                ReflectionMaterial=Specular;
                Volume=Component;
                Select(Ambient::Armed);
                Component->RegisterComponent();
                return;
            }
            Component->DestroyComponent();
        }
        UE_LOG(LogTemp,Warning,TEXT("SP7 Dream Run uses stock indirect lighting until RunFarShoreOpticsOnly and RunDreamRunOpticsOnly are baked."));
    }

    void FOptics::FHalo::Set(float Lens,float Red,bool bShown) const
    {
        const auto Drive=DecideHalo(Lens,Red);
        if (auto* MID=Material.Get()) MID->SetVectorParameterValue(HaloRadiance,Linear(Drive.radiance));
        if (auto* Part=Mesh.Get()) Part->SetVisibility(bShown && Drive.level>.0005f);
    }

    void FOptics::Attach(USceneComponent& Parent,USpotLightComponent& Spot,FVector Socket,EFixture Fixture)
    {
        const FName Tag=Fixture==EFixture::Corridor?TEXT("DreamRunCorridorStrip"):
            Fixture==EFixture::Hall?TEXT("DreamRunHallStrip"):TEXT("DreamRunShortRoomStrip");
        Spot.ComponentTags.Add(Tag);
        Spot.SetRelativeLocation(Socket-FVector(0.,0.,StripDropCm));
        Spot.SetCastShadows(false);
        FHalo Halo;
        if (auto* SharedMesh=HaloMesh.Get())
            if (auto* Base=HaloMaterial.Get())
            {
                auto& Owner=*Parent.GetOwner();
                auto* Part=NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
                Owner.AddInstanceComponent(Part);
                Part->SetupAttachment(&Parent);
                Part->SetMobility(EComponentMobility::Movable);
                Part->SetRelativeLocation(Socket-FVector(0.,0.,HaloDropCm));
                Part->ComponentTags.Add(Tag);
                Part->SetStaticMesh(SharedMesh);
                Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Part->SetCanEverAffectNavigation(false);
                Part->SetCastShadow(false);
                Part->SetAffectDistanceFieldLighting(false);
                Part->SetTranslucentSortPriority(-10);
                auto* MID=UMaterialInstanceDynamic::Create(Base,Part);
                Part->SetMaterial(0,MID);
                Halo={Part,MID};
                Halo.Set(Fixture==EFixture::ShortRoom?0.f:1.f,0.f,
                    Fixture!=EFixture::Corridor || Corridor.Num()<9);
                Part->RegisterComponent();
            }
        switch (Fixture)
        {
        case EFixture::Corridor: Corridor.Add({&Spot,Halo}); break;
        case EFixture::Hall: Hall.Add(Halo); break;
        case EFixture::ShortRoom: ShortRoom=Halo; break;
        }
    }

    void FOptics::SetCorridor(int32 Index,float Lens,float Red,bool bShown) const
    {
        if (Corridor.IsValidIndex(Index)) Corridor[Index].Halo.Set(Lens,Red,bShown);
    }

    void FOptics::SetShortRoom(float Level) const
    {
        ShortRoom.Set(Level,0.f);
    }

    void FOptics::UpdateShadows(float Delta,const FVector& CameraEye)
    {
        std::array<StripShadow,StripShadows::Count> Samples{};
        check(Corridor.Num()==static_cast<int32>(Samples.size()));
        const FVector3f Eye=FVector3f(CameraEye*.01);
        for (int32 Index=0; Index<Corridor.Num(); ++Index)
            if (auto* Light=Corridor[Index].Light.Get())
            {
                const FVector3f Offset=FVector3f(Light->GetComponentLocation()*.01)-Eye;
                const float Distance=Offset.Y*Offset.Y+Offset.Z*Offset.Z+Offset.X*Offset.X;
                Samples[Index]={Distance,Light->IsVisible() && Light->Intensity>0.f};
            }
        if (!Shadows.Advance(Delta,Samples)) return;
        const auto& Selected=Shadows.Selected();
        for (int32 Index=0; Index<Corridor.Num(); ++Index)
            if (auto* Light=Corridor[Index].Light.Get(); Light && Light->CastShadows!=Selected[Index])
                Light->SetCastShadows(Selected[Index]);
    }

    void FOptics::Select(Ambient Want)
    {
        auto* Diffuse=AmbientMaterial.Get();
        auto* Specular=ReflectionMaterial.Get();
        auto* Cube=Want==Ambient::Armed?ArmedCube.Get():TrippedCube.Get();
        if (Preset==Want || !Diffuse || !Specular || !Cube) return;
        const auto Probe=DeriveProbe(Colours(Want));
        FrontRoomsAmbientToneMaterial::UpdateProbe(*Diffuse,Linear(Probe.constant),Linear(Probe.vertical),Linear(Probe.square));
        FrontRoomsAuthoredReflection::Update(*Specular,*Cube,ReflectionLinear);
        Preset=Want;
    }

    void FOptics::UpdateFeet(FVector LocalFeet,Alarm Phase,float Clock,fixed_alarm::Look Look,bool bShortRoomVisible)
    {
        Select(PresetAt(Phase,Clock,Look,static_cast<float>(LocalFeet.Y),static_cast<float>(LocalFeet.Z),
            static_cast<float>(LocalFeet.X),bShortRoomVisible));
    }

    void FOptics::Shutdown()
    {
        if (auto* Component=Volume.Get()) Component->DestroyComponent();
        for (const auto& Strip:Corridor)
            if (auto* Part=Strip.Halo.Mesh.Get()) Part->DestroyComponent();
        for (const auto& Halo:Hall)
            if (auto* Part=Halo.Mesh.Get()) Part->DestroyComponent();
        if (auto* Part=ShortRoom.Mesh.Get()) Part->DestroyComponent();
        *this=FOptics();
    }

#if WITH_EDITOR
    namespace
    {
        const FName GeneratorTag(TEXT("FrontRoomsDreamRunTrilightVersion"));
        constexpr TCHAR Version[]=TEXT("1-fixed-58356626-trilight");

        template<class T> T& Node(UMaterial& Material,int32 Y)
        {
            auto& Expression=*NewObject<T>(&Material,NAME_None,RF_Transactional);
            Expression.Material=&Material;
            Expression.MaterialExpressionEditorX=-420;
            Expression.MaterialExpressionEditorY=Y;
            Material.GetExpressionCollection().AddExpression(&Expression);
            return Expression;
        }

        void Input(UMaterialExpressionCustom& Graph,FName Name,UMaterialExpression& Expression)
        {
            auto& Item=Graph.Inputs.AddDefaulted_GetRef();
            Item.InputName=Name;
            Item.Input.Connect(0,&Expression);
        }
    }

    bool GenerateOptics()
    {
        auto* Material=LoadObject<UMaterial>(nullptr,*AmbientPath(),nullptr,LOAD_NoWarn|LOAD_Quiet);
        auto* Package=Material?Material->GetOutermost():CreatePackage(*PackagePath());
        const bool bNew=!Material;
        if (Material)
        {
            const FString Current=Package->GetMetaData().GetValue(Material,GeneratorTag);
            if (Current.IsEmpty()) return false;
            if (Current==Version) return true;
        }
        else Material=NewObject<UMaterial>(Package,FName(AmbientAsset),RF_Public|RF_Standalone|RF_Transactional);

        Material->PreEditChange(nullptr);
        Material->MaterialDomain=MD_PostProcess;
        Material->SetShadingModel(MSM_Unlit);
        Material->BlendableLocation=BL_SceneColorBeforeDOF;
        Material->BlendablePriority=1;
        Material->GetExpressionCollection().Empty();

        auto& Graph=Node<UMaterialExpressionCustom>(*Material,0);
        Graph.Description=TEXT("Dream Run authored Trilight indirect diffuse");
        Graph.OutputType=CMOT_Float3;
        Graph.Code=TEXT(R"FR(
float normalSq = dot(Normal.xyz,Normal.xyz);
if (Model.r < 0.5 || FirstPerson.r > 0.5 || normalSq < 1e-6) return Scene.rgb;
float z = Normal.z * rsqrt(normalSq);
float3 radiance = max(0.0, ProbeConstant.rgb + ProbeVertical.rgb*z + ProbeQuadratic.rgb*z*z);
return Scene.rgb + Diffuse.rgb * saturate(AO.r) * radiance;
)FR");
        const auto Buffer=[&](const TCHAR* Name,ESceneTextureId Type,int32 Y)
        {
            auto& Sample=Node<UMaterialExpressionSceneTexture>(*Material,Y);
            Sample.SceneTextureId=Type;
            Input(Graph,FName(Name),Sample);
        };
        Buffer(TEXT("Scene"),PPI_PostProcessInput0,-540);
        Buffer(TEXT("Normal"),PPI_WorldNormal,-450);
        Buffer(TEXT("Diffuse"),PPI_DiffuseColor,-360);
        Buffer(TEXT("AO"),PPI_MaterialAO,-270);
        Buffer(TEXT("Model"),PPI_ShadingModelID,-180);
        Buffer(TEXT("FirstPerson"),PPI_IsFirstPerson,-90);
        const auto Parameter=[&](FName Name,const RGB& RGBValue,int32 Y)
        {
            auto& Value=Node<UMaterialExpressionVectorParameter>(*Material,Y);
            Value.ParameterName=Name;
            Value.DefaultValue=Linear(RGBValue);
            Input(Graph,Name,Value);
        };
        constexpr auto Armed=DeriveProbe(Colours(Ambient::Armed));
        Parameter(ProbeConstant,Armed.constant,140);
        Parameter(ProbeVertical,Armed.vertical,270);
        Parameter(ProbeQuadratic,Armed.square,400);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0,&Graph);
        Material->PostEditChange();
        Package->GetMetaData().SetValue(Material,GeneratorTag,Version);
        if (bNew) FAssetRegistryModule::AssetCreated(Material);
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags=RF_Public|RF_Standalone;
        return UPackage::SavePackage(Package,Material,
            *FPackageName::LongPackageNameToFilename(PackagePath(),FPackageName::GetAssetPackageExtension()),Args);
    }
#endif
}
