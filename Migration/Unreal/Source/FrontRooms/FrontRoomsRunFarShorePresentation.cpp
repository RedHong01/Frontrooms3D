#include "FrontRoomsRunFarShorePresentation.h"

#include "Components/LocalLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunFarShore
{
    namespace
    {
        constexpr TCHAR CookieName[]=TEXT("T_FarShoreCageCookie");
        constexpr TCHAR FunctionName[]=TEXT("M_FarShoreCageCookie");
        constexpr TCHAR AmbientName[]=TEXT("M_FarShoreGapAmbient");
        using Point=Source::Point;

        FVector Cm(Point P) { return FVector(P.z,P.x,P.y)*100.; }

        template<class T>
        T& Attach(AActor& Owner,USceneComponent& Parent,const TCHAR* Name,FVector At,
            TArray<TWeakObjectPtr<USceneComponent>>& Owned)
        {
            auto* Part=NewObject<T>(&Owner,MakeUniqueObjectName(&Owner,T::StaticClass(),FName(Name)),RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetupAttachment(&Parent);
            Part->SetRelativeLocation(At);
            Owned.Add(Part);
            return *Part;
        }

        UMaterialInterface* Stock(const TCHAR* Name)
        {
            const FString Object=FString::Printf(TEXT("M_%s"),Name);
            const FString Path=FString(TEXT("/Game/FrontRooms/UnityImported/Materials/"))+Object+TEXT(".")+Object;
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
        }

        UStaticMesh* Primitive(const TCHAR* Name)
        {
            const FString Path=FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"),Name,Name);
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,*Path));
        }

        void Draw(AActor& Owner,USceneComponent& Parent,UStaticMesh& Mesh,UMaterialInterface& Material,
            const TCHAR* Name,FVector Centre,FVector SizeCm,const FQuat& Rotation,
            TArray<TWeakObjectPtr<USceneComponent>>& Owned)
        {
            auto& Part=Attach<UStaticMeshComponent>(Owner,Parent,Name,Centre,Owned);
            Part.SetStaticMesh(&Mesh);
            Part.SetMaterial(0,&Material);
            Part.SetRelativeRotation(Rotation);
            const auto Bounds=Mesh.GetBounds();
            const FVector Scale=SizeCm/(2.*Bounds.BoxExtent);
            Part.SetRelativeScale3D(Scale);
            Part.SetRelativeLocation(Centre-Rotation.RotateVector(Bounds.Origin*Scale));
            Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part.SetGenerateOverlapEvents(false);
            Part.SetCanEverAffectNavigation(false);
            Part.SetCastShadow(false);
            Part.SetAffectDistanceFieldLighting(false);
            Part.RegisterComponent();
        }

        float CandelaPerSourceUnit()
        {
            return 350.f * ULocalLightComponent::GetUnitsConversionFactor(ELightUnits::Lumens,ELightUnits::Candelas,
                FMath::Cos(FMath::DegreesToRadians(81.f)));
        }

        USpotLightComponent& MakeSpot(AActor& Owner,USceneComponent& Parent,const TCHAR* Name,
            const Source::Spot& Values,FVector At,UMaterialInterface* Cookie,
            TArray<TWeakObjectPtr<USceneComponent>>& Owned)
        {
            auto& Spot=Attach<USpotLightComponent>(Owner,Parent,Name,At,Owned);
            const FVector Direction=Cm(Values.direction).GetSafeNormal();
            Spot.SetRelativeRotation(FRotationMatrix::MakeFromXZ(Direction,FVector::ForwardVector).ToQuat());
            Spot.SetAttenuationRadius(Values.range*100.f);
            Spot.SetOuterConeAngle(Values.fullOuterDegrees*.5f);
            Spot.SetInnerConeAngle(Values.fullInnerDegrees*.5f);
            Spot.SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(
                FLinearColor(Values.rgb.x,Values.rgb.y,Values.rgb.z)));
            Spot.SetIntensityUnits(ELightUnits::Candelas);
            Spot.SetUseInverseSquaredFalloff(true);
            Spot.SetIndirectLightingIntensity(0.f);
            Spot.SetCastShadows(false);
            Spot.SetIntensity(0.f);
            Spot.SetVisibility(false);
            if (Cookie)
            {
                Spot.SetLightFunctionMaterial(Cookie);
                Spot.SetLightFunctionDisabledBrightness(1.f);
            }
            Spot.RegisterComponent();
            return Spot;
        }
    }

    FString MaterialPath(const TCHAR* Name)
    {
        return FString(MaterialRoot)/Name+TEXT(".")+Name;
    }

    UMaterialInterface* LoadFinish(const FString& SourceName,const TCHAR* Mode)
    {
        const FString Object=FString::Printf(TEXT("M_%s_FarShore%s"),*SourceName,Mode);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*MaterialPath(*Object),
            nullptr,LOAD_Quiet|LOAD_NoWarn));
    }

    bool FPresentation::Build(AActor& Owner,USceneComponent& Corridor)
    {
        if (!Owned.IsEmpty()) return true;
        auto* Cookie=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*MaterialPath(FunctionName),
            nullptr,LOAD_Quiet|LOAD_NoWarn));
        auto* Gap=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*MaterialPath(AmbientName),
            nullptr,LOAD_Quiet|LOAD_NoWarn));
        auto* Cube=Primitive(TEXT("Cube"));
        auto* Cylinder=Primitive(TEXT("Cylinder"));
        auto* Sphere=Primitive(TEXT("Sphere"));
        auto* Cord=Stock(TEXT("RunB_BucketYellow"));
        auto* Rubber=Stock(TEXT("Prop_Rubber"));
        auto* Bulb=Stock(TEXT("Prop_BulbLit"));
        auto* Shade=Stock(TEXT("Prop_StainlessSatin"));
        auto* Neck=Stock(TEXT("Prop_Aluminium"));
        auto* Wire=Stock(TEXT("Prop_SteelBlack"));
        auto* Galv=Stock(TEXT("RunB_GalvSteel"));
        if (!Cookie || !Gap || !Cube || !Cylinder || !Sphere || !Cord || !Rubber || !Bulb || !Shade || !Neck || !Wire || !Galv)
            return false;

        const auto Piece=[&](USceneComponent& Parent,UStaticMesh& Shape,UMaterialInterface& Material,
            const TCHAR* Name,Point Centre,Point Size,const FQuat& Turn=FQuat::Identity)
        {
            Draw(Owner,Parent,Shape,Material,Name,Cm(Centre),Cm(Size),Turn,Owned);
        };
        const auto Cable=[&](Point A,Point B,float Sag)
        {
            const FVector Start=Cm(A),End=Cm(B);
            FVector Previous=Start;
            for (int32 I=1;I<=6;++I)
            {
                const float U=I/6.f;
                const FVector Point=FMath::Lerp(Start,End,static_cast<double>(U))
                    - FVector(0.,0.,4.f*Sag*U*(1.f-U)*100.f);
                const FVector Step=Point-Previous;
                if (const double Length=Step.Length(); Length>.2)
                    Draw(Owner,Corridor,*Cube,*Cord,TEXT("FarShoreFestoonCable"),(Previous+Point)*.5,
                        FVector(Length+.4,.8,.8),FRotationMatrix::MakeFromXZ(Step.GetSafeNormal(),FVector::UpVector).ToQuat(),Owned);
                Previous=Point;
            }
        };
        Piece(Corridor,*Cube,*Galv,TEXT("FarShoreSupplyBox"),{.86f,3.2f,Source::Joint+.035f},{.16f,.14f,.07f});
        Point Prev{.86f,3.2f,Source::Joint+.075f};
        for (int32 K=0;K<Source::LampCount;++K)
        {
            const Point Hook=Source::WorkHook(K);
            Cable(Prev,Hook,K==0?.05f:.11f);
            Prev=Hook;
            Piece(Corridor,*Cube,*Shade,TEXT("FarShoreFestoonHook"),
                {Hook.x,Source::RawSoffit-.015f,Hook.z},{.008f,.03f,.008f});
            auto& Root=Attach<USceneComponent>(Owner,Corridor,TEXT("FarShoreCagedLamp"),Cm(Hook),Owned);
            Root.RegisterComponent();
            auto& Pivot=Attach<USceneComponent>(Owner,Root,TEXT("FarShoreLampSwing"),FVector::ZeroVector,Owned);
            Pivot.RegisterComponent();
            const float H=Hook.y;
            Piece(Pivot,*Cube,*Cord,TEXT("FarShoreDropCord"),{0.f,(3.215f-H)*.5f,0.f},{.008f,H-3.215f,.008f});
            Piece(Pivot,*Cylinder,*Rubber,TEXT("FarShoreLampSocket"),{0.f,3.18f-H,0.f},{.044f,.070f,.044f});
            Piece(Pivot,*Cylinder,*Shade,TEXT("FarShoreLampReflector"),{0.f,3.155f-H,0.f},{.15f,.010f,.15f});
            Piece(Pivot,*Cylinder,*Neck,TEXT("FarShoreBulbNeck"),{0.f,3.14f-H,0.f},{.026f,.024f,.026f});
            Piece(Pivot,*Sphere,*Bulb,TEXT("FarShoreBulb"),{0.f,3.10f-H,0.f},{.06f,.085f,.06f});
            constexpr float CageRadius=.062f;
            for (int32 W=0;W<6;++W)
            {
                const float Angle=FMath::DegreesToRadians(30.f+60.f*W);
                const float B=FMath::DegreesToRadians(60.f*W);
                const float Apothem=CageRadius*FMath::Cos(FMath::DegreesToRadians(30.f));
                Piece(Pivot,*Cube,*Wire,TEXT("FarShoreCageWire"),
                    {FMath::Cos(Angle)*CageRadius,3.095f-H,FMath::Sin(Angle)*CageRadius},{.0025f,.12f,.0025f});
                Piece(Pivot,*Cube,*Wire,TEXT("FarShoreCageRing"),
                    {FMath::Cos(B)*Apothem,3.035f-H,FMath::Sin(B)*Apothem},{.0025f,.0025f,CageRadius},FQuat(FVector::UpVector,-B));
            }
            for (int32 W=0;W<3;++W)
                Piece(Pivot,*Cube,*Wire,TEXT("FarShoreCageSpoke"),{0.f,3.033f-H,0.f},{.0022f,.0022f,CageRadius*2.f},
                    FQuat(FVector::UpVector,FMath::DegreesToRadians(60.f*W)));
            Piece(Pivot,*Cylinder,*Wire,TEXT("FarShoreCageHub"),{0.f,3.032f-H,0.f},{.014f,.006f,.014f});
            const auto SourceLight=Source::WorkLamp(K);
            auto& Spot=MakeSpot(Owner,Pivot,TEXT("FarShoreWorkSpot"),SourceLight,Cm({0.f,SourceLight.origin.y-H,0.f}),Cookie,Owned);
            Work[K]={&Root,&Pivot,&Spot};
        }
        Cable(Prev,{Prev.x+.06f,Prev.y-.1f,Prev.z+.35f},.04f);
        for (int32 K=0;K<Source::BounceCount;++K)
        {
            const auto SourceLight=Source::BounceLamp(K);
            Bounce[K]=&MakeSpot(Owner,Corridor,TEXT("FarShoreWorkBounce"),SourceLight,Cm(SourceLight.origin),nullptr,Owned);
        }
        auto& Post=Attach<UPostProcessComponent>(Owner,Corridor,TEXT("FarShoreGapProbe"),FVector::ZeroVector,Owned);
        Post.bUnbound=true;
        Post.BlendWeight=0.f;
        Post.Settings.AddBlendable(Gap,1.f);
        Post.RegisterComponent();
        Ambient=&Post;
        return true;
    }

    void FPresentation::Drive(const Source::Cycle& Cycle)
    {
        const float Candela=CandelaPerSourceUnit();
        for (int32 K=0;K<Source::LampCount;++K)
        {
            const bool bWithin=K<Cycle.WorkLampCount();
            const auto& State=Dynamics.Lamps[K];
            const auto& Lamp=Work[K];
            if (auto* Root=Lamp.Root.Get(); Root && Root->GetVisibleFlag()!=bWithin)
                Root->SetVisibility(bWithin,true);
            if (auto* Pivot=Lamp.Pivot.Get())
            {
                const FQuat Z(FVector::ForwardVector,FMath::DegreesToRadians(State.swingX));
                const FQuat X(FVector::RightVector,FMath::DegreesToRadians(-State.swingZ));
                Pivot->SetRelativeRotation(X*Z);
            }
            if (auto* Spot=Lamp.Spot.Get())
            {
                const float Level=bWithin?State.Intensity():0.f;
                Spot->SetIntensity(Candela*Level);
                Spot->SetVisibility(Level>.001f);
            }
        }
        for (int32 K=0;K<Source::BounceCount;++K)
            if (auto* Light=Bounce[K].Get())
            {
                Light->SetIntensity(Candela*Dynamics.Bounce[K]);
                Light->SetVisibility(Dynamics.Bounce[K]>.001f);
            }
        if (auto* Post=Ambient.Get()) Post->BlendWeight=Cycle.GapAmbient()?1.f:0.f;
    }

    void FPresentation::Tick(float Delta,const Source::Cycle& Cycle,const Source::Events& Events,bool bReduce)
    {
        if (Owned.IsEmpty()) return;
        Time+=Delta;
        Dynamics.Tick(Delta,Time,Cycle.Mouth(),Cycle.Speed(),Cycle.WorkLampCount(),Cycle.BounceCount(),bReduce,Events.seatBegan);
        Drive(Cycle);
    }

    void FPresentation::Reset(const Source::Cycle& Cycle)
    {
        if (Owned.IsEmpty()) return;
        Dynamics.Reset(); // Source time survives Y within this treatment.
        Drive(Cycle);
    }

    void FPresentation::Shutdown()
    {
        for (int32 Index=Owned.Num()-1;Index>=0;--Index)
            if (auto* Part=Owned[Index].Get()) Part->DestroyComponent();
        Owned.Reset();
        Time=0.f;
        Dynamics.Reset();
        Ambient.Reset();
    }

#if WITH_EDITOR
    namespace
    {
        const FName BakeKey(TEXT("FrontRooms.SP7FarShoreOptics"));
        constexpr TCHAR BakeVersion[]=TEXT("far-shore-optics-58356626-v1");

        bool Save(UPackage& Package,UObject& Asset,bool bNew)
        {
            if (bNew) FAssetRegistryModule::AssetCreated(&Asset);
            Package.GetMetaData().SetValue(&Asset,BakeKey,BakeVersion);
            Package.MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags=RF_Public|RF_Standalone;
            return UPackage::SavePackage(&Package,&Asset,
                *FPackageName::LongPackageNameToFilename(Package.GetName(),FPackageName::GetAssetPackageExtension()),Args);
        }

        UTexture2D* BakeCookie()
        {
            const FString PackageName=FString(MaterialRoot)/CookieName;
            auto* Texture=LoadObject<UTexture2D>(nullptr,*MaterialPath(CookieName),nullptr,LOAD_NoWarn|LOAD_Quiet);
            auto* Package=Texture?Texture->GetOutermost():CreatePackage(*PackageName);
            const bool bNew=Texture==nullptr;
            if (bNew) Texture=NewObject<UTexture2D>(Package,FName(CookieName),RF_Public|RF_Standalone);
            else if (Package->GetMetaData().GetValue(Texture,BakeKey).IsEmpty()) return nullptr;

            const auto Data=Source::CageCookie();
            constexpr int32 Size=Source::CookieSize;
            auto Pixels=MakeUnique<TArray64<FColor>>();
            Pixels->SetNumUninitialized(Size*Size);
            for (int32 Y=0;Y<Size;++Y)
                for (int32 X=0;X<Size;++X)
                {
                    const uint8 C=Data[(Size-1-Y)*Size+X];
                    (*Pixels)[Y*Size+X]=FColor(C,C,C,C);
                }
            FImage Actual;
            const bool bSame=!bNew && !Texture->SRGB && Texture->Filter==TF_Bilinear && Texture->NeverStream &&
                Texture->MipGenSettings==TMGS_NoMipmaps && Texture->CompressionSettings==TC_VectorDisplacementmap &&
                !Texture->CompressionNoAlpha && Texture->AddressX==TA_Clamp && Texture->AddressY==TA_Clamp &&
                Texture->Source.GetNumMips()==1 && Texture->Source.GetMipImage(Actual,0) &&
                Actual.Format==ERawImageFormat::BGRA8 && Actual.SizeX==Size && Actual.SizeY==Size &&
                Actual.NumSlices==1 && Actual.RawData.Num()==Pixels->Num()*sizeof(FColor) &&
                FMemory::Memcmp(Actual.RawData.GetData(),Pixels->GetData(),Actual.RawData.Num())==0;
            if (bSame && Package->GetMetaData().GetValue(Texture,BakeKey)==BakeVersion) return Texture;
            Texture->PreEditChange(nullptr);
            Texture->SRGB=false;
            Texture->NeverStream=true;
            Texture->Filter=TF_Bilinear;
            Texture->MipGenSettings=TMGS_NoMipmaps;
            Texture->CompressionSettings=TC_VectorDisplacementmap;
            Texture->CompressionNoAlpha=false;
            Texture->AddressX=Texture->AddressY=TA_Clamp;
            Texture->Source.Init(Size,Size,1,1,TSF_BGRA8,reinterpret_cast<const uint8*>(Pixels->GetData()));
            Texture->PostEditChange();
            return Save(*Package,*Texture,bNew)?Texture:nullptr;
        }

        template<class T> T& Node(UMaterial& Material,int32 Y)
        {
            auto* P=NewObject<T>(&Material,NAME_None,RF_Transactional);
            P->Material=&Material;
            P->MaterialExpressionEditorX=-400;
            P->MaterialExpressionEditorY=Y;
            Material.GetExpressionCollection().AddExpression(P);
            return *P;
        }

        void ReadBuffer(UMaterial& Material,UMaterialExpressionCustom& Custom,const TCHAR* Input,ESceneTextureId Id,int32 Y)
        {
            auto& Sample=Node<UMaterialExpressionSceneTexture>(Material,Y);
            Sample.SceneTextureId=Id;
            auto& Channel=Custom.Inputs.AddDefaulted_GetRef();
            Channel.InputName=Input;
            Channel.Input.Connect(0,&Sample);
        }

        FString Rgb(Source::Colour C)
        {
            return FString::Printf(TEXT("float3(%.9g,%.9g,%.9g)"),C.r,C.g,C.b);
        }

        bool BakeMaterial(const TCHAR* Name,UTexture2D* Cookie)
        {
            const FString PackageName=FString(MaterialRoot)/Name;
            auto* Material=LoadObject<UMaterial>(nullptr,*MaterialPath(Name),nullptr,LOAD_NoWarn|LOAD_Quiet);
            auto* Package=Material?Material->GetOutermost():CreatePackage(*PackageName);
            const bool bNew=Material==nullptr;
            if (!bNew)
            {
                const FString Existing=Package->GetMetaData().GetValue(Material,BakeKey);
                if (Existing.IsEmpty()) return false;
                if (Existing==BakeVersion) return true;
            }
            if (bNew) Material=NewObject<UMaterial>(Package,FName(Name),RF_Public|RF_Standalone|RF_Transactional);
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->SetShadingModel(MSM_Unlit);
            auto& Output=Material->GetEditorOnlyData()->EmissiveColor;
            if (Cookie)
            {
                Material->MaterialDomain=MD_LightFunction;
                auto& Sample=Node<UMaterialExpressionTextureSample>(*Material,0);
                Sample.Texture=Cookie;
                Sample.AutoSetSampleType();
                Output.Connect(1,&Sample);
            }
            else
            {
                Material->MaterialDomain=MD_PostProcess;
                Material->BlendableLocation=BL_SceneColorBeforeDOF;
                Material->BlendablePriority=1;
                auto& Custom=Node<UMaterialExpressionCustom>(*Material,0);
                Custom.OutputType=CMOT_Float3;
                Custom.Description=TEXT("SP7 Far Shore measured Unity warm trilight diffuse irradiance");
                const auto SH=Source::GapProbe();
                Custom.Code=TEXT(R"FR(
float3 n = Normal.xyz;
float n2 = dot(n,n);
if (Model.r < 0.5 || FirstPerson.r > 0.5 || n2 < 1e-6) return Scene.rgb;
n *= rsqrt(n2);
)FR");
                Custom.Code+=FString::Printf(TEXT("float3 sh = %s + n.z * %s + n.y*n.y * %s + n.z*n.z * %s;\n"),
                    *Rgb(SH.constant),*Rgb(SH.vertical),*Rgb(SH.quadraticAcross),*Rgb(SH.quadraticUp));
                Custom.Code+=TEXT("return Scene.rgb + Diffuse.rgb * saturate(AO.r) * max(0.0,sh);");
                ReadBuffer(*Material,Custom,TEXT("Scene"),PPI_PostProcessInput0,-400);
                ReadBuffer(*Material,Custom,TEXT("Diffuse"),PPI_DiffuseColor,-260);
                ReadBuffer(*Material,Custom,TEXT("AO"),PPI_MaterialAO,-120);
                ReadBuffer(*Material,Custom,TEXT("Normal"),PPI_WorldNormal,20);
                ReadBuffer(*Material,Custom,TEXT("Model"),PPI_ShadingModelID,160);
                ReadBuffer(*Material,Custom,TEXT("FirstPerson"),PPI_IsFirstPerson,300);
                Output.Connect(0,&Custom);
            }
            Material->PostEditChange();
            return Save(*Package,*Material,bNew);
        }
    }

    bool BakeOptics()
    {
        auto* Cookie=BakeCookie();
        return Cookie && BakeMaterial(FunctionName,Cookie) && BakeMaterial(AmbientName,nullptr);
    }
#endif
}
