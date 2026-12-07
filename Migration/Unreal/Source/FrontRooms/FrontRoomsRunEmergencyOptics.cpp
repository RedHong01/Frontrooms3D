#include "FrontRoomsRunEmergencyOptics.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsRuntimeMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "ImageCore.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionDepthFade.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Misc/App.h"
#include "TextureCompiler.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunEmergencyOptics
{
    namespace
    {
        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Run/");
        constexpr const TCHAR* Names[] = {TEXT("M_Run_GoalSealedBeamCookie"),TEXT("M_Run_HeadBeam"),TEXT("M_Run_SoffitHalo"),
            TEXT("M_Run_FloodSealedBeamCookie")};

        bool IsCookie(EOptic Optic) { return Optic == EOptic::GoalCookie || Optic == EOptic::FloodCookie; }
        const FName BeamDrive(TEXT("RunHeadBeamLevel"));
        const FName HaloDrive(TEXT("RunSoffitHaloRadiance"));

        FString PackagePath(EOptic Optic)
        {
            const uint8 Index = static_cast<uint8>(Optic);
            return Index < UE_ARRAY_COUNT(Names) ? FString(Folder) + Names[Index] : FString();
        }

        void AddFaces(FMeshDescription& Description, FPolygonGroupID Group,
            FVertexInstanceID A, FVertexInstanceID B, FVertexInstanceID C, FVertexInstanceID D)
        {
            const FVertexInstanceID First[] = {A,C,B};
            const FVertexInstanceID Second[] = {A,D,C};
            Description.CreateTriangle(Group,First);
            Description.CreateTriangle(Group,Second);
        }
    }

    UMaterialInterface* Load(EOptic Optic)
    {
        const FString Package = PackagePath(Optic);
        if (Package.IsEmpty()) return nullptr;
        const FString Path = Package + TEXT(".") + FPackageName::GetShortName(Package);
        return FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,*Path,nullptr,LOAD_NoWarn | LOAD_Quiet));
    }

    UStaticMesh* CreateMesh(AActor& Owner, UMaterialInterface& Material, EOptic Optic)
    {
        if (IsCookie(Optic)) return nullptr;
        FMeshDescription Description;
        FStaticMeshAttributes Attributes(Description);
        Attributes.Register();
        Attributes.GetVertexInstanceUVs().SetNumChannels(1);
        const FName SlotName(TEXT("RunLightOptic"));
        const FPolygonGroupID Group = Description.CreatePolygonGroup();
        Attributes.GetPolygonGroupMaterialSlotNames()[Group] = SlotName;
        const auto Corner = [&](FVector3f Position, FVector3f Normal, FVector3f Tangent, FVector2f UV)
        {
            const FVertexID Vertex = Description.CreateVertex();
            const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
            Attributes.GetVertexPositions()[Vertex] = Position;
            Attributes.GetVertexInstanceNormals()[Instance] = Normal;
            Attributes.GetVertexInstanceTangents()[Instance] = Tangent;
            Attributes.GetVertexInstanceBinormalSigns()[Instance] = 1.f;
            Attributes.GetVertexInstanceUVs().Set(Instance,0,UV);
            return Instance;
        };

        if (Optic == EOptic::Soffit)
        {
            const FVector3f Normal(0.f,0.f,-1.f), Tangent(1.f,0.f,0.f);
            const auto A = Corner({-130.f,-60.f,0.f},Normal,Tangent,{0.f,0.f});
            const auto B = Corner({-130.f, 60.f,0.f},Normal,Tangent,{0.f,1.f});
            const auto C = Corner({ 130.f, 60.f,0.f},Normal,Tangent,{1.f,1.f});
            const auto D = Corner({ 130.f,-60.f,0.f},Normal,Tangent,{1.f,0.f});
            AddFaces(Description,Group,A,B,C,D);
        }
        else
        {
            constexpr int32 Rings = 6, Segments = 32;
            const float Slope = FMath::Tan(FMath::DegreesToRadians(14.f));
            FVertexInstanceID Corners[Rings+1][Segments+1];
            for (int32 I = 0; I <= Rings; ++I)
            {
                const float Along = float(I)/Rings;
                const float Centimetres = Along*250.f;
                const float RadiusCm = 4.5f+Slope*Centimetres;
                for (int32 J = 0; J <= Segments; ++J)
                {
                    const float Around = float(J)/Segments;
                    float Sine, Cosine;
                    FMath::SinCos(&Sine,&Cosine,Around*2.f*UE_PI);
                    const FVector3f Normal(-Slope,Cosine,Sine);
                    Corners[I][J] = Corner({Centimetres,RadiusCm*Cosine,RadiusCm*Sine},Normal.GetSafeNormal(),
                        {0.f,-Sine,Cosine},{Around,Along});
                }
            }
            for (int32 I = 0; I < Rings; ++I)
                for (int32 J = 0; J < Segments; ++J)
                    AddFaces(Description,Group,Corners[I][J],Corners[I+1][J],Corners[I+1][J+1],Corners[I][J+1]);
        }

        auto* Mesh = NewObject<UStaticMesh>(&Owner,NAME_None,RF_Transient);
        Mesh->GetStaticMaterials().Emplace(&Material,SlotName);
        FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh,{&Description});
        UStaticMesh::FBuildMeshDescriptionsParams Params;
        Params.bFastBuild = true;
        Params.bCommitMeshDescription = false;
        Params.bMarkPackageDirty = false;
        if (!Mesh->BuildFromMeshDescriptions({&Description},Params)) return nullptr;
        Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData = true;
        return Mesh;
    }

    void SetBeam(UMaterialInstanceDynamic& Material, float Head)
    {
        Material.SetScalarParameterValue(BeamDrive,Head);
    }

    void FHalo::Update(float White, float Red) const
    {
        constexpr FLinearColor RedPeak(.40f,0.f,.0016f);
        const auto WhitePeak = FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.45f,.47f,.50f));
        if (auto* Halo = Component.Get()) Halo->SetVisibility(White > .0005f || Red > .0005f);
        if (auto* Drive = Material.Get()) Drive->SetVectorParameterValue(HaloDrive,WhitePeak*White+RedPeak*Red);
    }

    FHalo AttachHalo(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh, UMaterialInterface& Material,
        FVector SoffitPosition, FRotator Rotation, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        auto* Halo = NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Halo);
        Halo->SetupAttachment(&Parent);
        Halo->SetMobility(EComponentMobility::Movable);
        // Source: 10 mm below fixture datum, clear of the map's 10 mm ceiling skin.
        Halo->SetRelativeLocationAndRotation(SoffitPosition-FVector(0.,0.,1.),Rotation);
        Halo->SetStaticMesh(&Mesh);
        Halo->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Halo->SetCanEverAffectNavigation(false);
        Halo->SetCastShadow(false);
        Halo->SetAffectDistanceFieldLighting(false);
        Halo->SetTranslucentSortPriority(-10);
        Halo->RegisterComponent();
        Parts.Add(Halo);
        FHalo Output{Halo,Halo->CreateDynamicMaterialInstance(0,&Material)};
        Output.Update(1.f,0.f);
        return Output;
    }

#if WITH_EDITOR
    namespace
    {
        constexpr TCHAR FloodTextureName[] = TEXT("T_Run_FloodSealedBeamCookie");
        constexpr TCHAR FloodImportedPath[] =
            TEXT("/Game/FrontRooms/UnityImported/Textures/Cookie_SealedBeam_S.Cookie_SealedBeam_S");
        constexpr int32 FloodSize = 256;

        FString FloodTexturePackage()
        {
            return FString(Folder) + FloodTextureName;
        }

        bool Save(UPackage& Package, UObject& Asset, const FString& PackageName, bool bNew)
        {
            if (bNew) FAssetRegistryModule::AssetCreated(&Asset);
            Package.MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(&Package,&Asset,
                *FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension()),Args);
        }

        bool MatchesFloodSource(UTexture2D& Texture, const FImage& LinearMip)
        {
            FImage Existing;
            return !Texture.SRGB && Texture.NeverStream &&
                Texture.CompressionSettings == TC_Grayscale && Texture.MipGenSettings == TMGS_NoMipmaps &&
                Texture.Filter == TF_Bilinear && Texture.AddressX == TA_Clamp && Texture.AddressY == TA_Clamp &&
                Texture.Source.GetNumMips() == 1 && Texture.Source.GetMipImage(Existing,0) &&
                Existing.Format == ERawImageFormat::G8 && Existing.SizeX == FloodSize && Existing.SizeY == FloodSize &&
                Existing.NumSlices == 1 && Existing.RawData.Num() == LinearMip.RawData.Num() &&
                FMemory::Memcmp(Existing.RawData.GetData(),LinearMip.RawData.GetData(),LinearMip.RawData.Num()) == 0;
        }

        bool BakeFloodTexture()
        {
            auto* Imported = LoadObject<UTexture2D>(nullptr,FloodImportedPath);
            FImage SourceMip;
            if (!Imported || Imported->SRGB || !Imported->Source.GetMipImage(SourceMip,0) ||
                SourceMip.Format != ERawImageFormat::BGRA8 || SourceMip.SizeX != FloodSize ||
                SourceMip.SizeY != FloodSize || SourceMip.NumSlices != 1)
            {
                UE_LOG(LogTemp, Error, TEXT("Run emergency flood requires the original linear %dx%d BGRA8 mip 0 from %s."),
                    FloodSize,FloodSize,FloodImportedPath);
                return false;
            }

            // The stock import remains shared with SP7. The ordinary flood needs its own
            // fully resident source red channel so the narrow beam core survives projection.
            FImage LinearMip(FloodSize,FloodSize,ERawImageFormat::G8,EGammaSpace::Linear);
            const auto SourcePixels = static_cast<const FImage&>(SourceMip).AsBGRA8();
            const auto FloodPixels = LinearMip.AsG8();
            for (int32 I = 0; I < FloodPixels.Num(); ++I) FloodPixels[I] = SourcePixels[I].R;

            const FString PackageName = FloodTexturePackage();
            const FString ObjectPath = PackageName + TEXT(".") + FloodTextureName;
            auto* Texture = LoadObject<UTexture2D>(nullptr,*ObjectPath,nullptr,LOAD_NoWarn | LOAD_Quiet);
            auto* Package = Texture ? Texture->GetOutermost() : CreatePackage(*PackageName);
            if (!Package) return false;
            const bool bNew = !Texture;
            if (bNew) Texture = NewObject<UTexture2D>(Package,FName(FloodTextureName),RF_Public | RF_Standalone);
            if (!Texture) return false;
            const bool bRebuild = bNew || !MatchesFloodSource(*Texture,LinearMip);
            if (bRebuild)
            {
                Texture->PreEditChange(nullptr);
                Texture->SRGB = false;
                Texture->Source.Init(LinearMip);
                Texture->NeverStream = true;
                Texture->CompressionSettings = TC_Grayscale;
                Texture->MipGenSettings = TMGS_NoMipmaps;
                Texture->Filter = TF_Bilinear;
                Texture->AddressX = TA_Clamp;
                Texture->AddressY = TA_Clamp;
                Texture->PostEditChange();
            }

            if (bRebuild && !MatchesFloodSource(*Texture,LinearMip))
            {
                UE_LOG(LogTemp, Error, TEXT("Run emergency flood source bytes or texture settings differ from the authored G8 mip."));
                return false;
            }
            // NullRHI skips running platform data. The saved source is built later by cook or a renderer.
            const bool bCanRender = FApp::CanEverRender();
            if (bCanRender)
            {
                FTextureCompilingManager::Get().FinishCompilation({Texture});
                const EPixelFormat Format = Texture->GetPixelFormat();
                const int32 Mips = Texture->GetNumMips();
                const int32 Width = Texture->GetSizeX();
                const int32 Height = Texture->GetSizeY();
                if (Format != PF_G8 || Mips != 1 || Width != FloodSize || Height != FloodSize)
                {
                    UE_LOG(LogTemp, Error, TEXT("Run emergency flood platform data is %dx%d format %s (%d) with %d mips, expected %dx%d G8 with 1 mip."),
                        Width,Height,GPixelFormats[Format].Name,int32(Format),Mips,FloodSize,FloodSize);
                    return false;
                }
            }
            const bool bSave = bRebuild || Package->IsDirty();
            if (bSave && !Save(*Package,*Texture,PackageName,bNew)) return false;
            UE_LOG(LogTemp, Display, TEXT("Run emergency flood %s: %dx%d linear non-streaming G8, %lld source red bytes (%s)."),
                bSave ? TEXT("saved") : TEXT("unchanged"),FloodSize,FloodSize,FloodPixels.Num(),
                bCanRender ? TEXT("platform data verified") : TEXT("source verified for the next rendering process"));
            return true;
        }

        template <typename T>
        T& Node(UMaterial& Material)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Expression);
            return *Expression;
        }

        void Input(UMaterialExpressionCustom& Code, FName Name, UMaterialExpression& Source)
        {
            auto& Item = Code.Inputs.AddDefaulted_GetRef();
            Item.InputName = Name;
            Item.Input.Connect(0,&Source);
        }

        bool Graph(UMaterial& Material, EOptic Optic)
        {
            Material.GetExpressionCollection().Empty();
            Material.SetShadingModel(MSM_Unlit);
            auto& Data = *Material.GetEditorOnlyData();
            if (IsCookie(Optic))
            {
                const FString Path = Optic == EOptic::GoalCookie
                    ? TEXT("/Game/FrontRooms/UnityImported/Textures/Cookie_SealedBeamCore_S.Cookie_SealedBeamCore_S")
                    : FloodTexturePackage() + TEXT(".") + FloodTextureName;
                auto* Texture = LoadObject<UTexture2D>(nullptr,*Path);
                if (!Texture || Texture->SRGB) return false;
                Material.MaterialDomain = MD_LightFunction;
                auto& Sample = Node<UMaterialExpressionTextureSample>(Material);
                Sample.Texture = Texture;
                Sample.AutoSetSampleType();
                Sample.MipValueMode = TMVM_MipLevel;
                Sample.ConstMipValue = 0;
                auto& Axes = Node<UMaterialExpressionCustom>(Material);
                Axes.OutputType = CMOT_Float2;
                // Unreal's light function UVs have U along lamp up and V along lamp right.
                // URP projects U along lamp right, with the image V flipped for Unreal's top origin.
                Axes.Code = TEXT("return saturate(float2(Projected.y, 1.0 - Projected.x));");
                Input(Axes,TEXT("Projected"),Node<UMaterialExpressionTextureCoordinate>(Material));
                Sample.Coordinates.Connect(0,&Axes);
                Data.EmissiveColor.Connect(1,&Sample);
                return true;
            }

            Material.MaterialDomain = MD_Surface;
            Material.BlendMode = BLEND_Additive;
            Material.TranslucencyPass = MTP_BeforeDOF;
            Material.TwoSided = Optic == EOptic::Beam;
            auto& Code = Node<UMaterialExpressionCustom>(Material);
            Code.OutputType = CMOT_Float3;
            Input(Code,TEXT("UV"),Node<UMaterialExpressionTextureCoordinate>(Material));
            if (Optic == EOptic::Beam)
            {
                auto& Camera = Node<UMaterialExpressionCameraVectorWS>(Material);
                auto& Normal = Node<UMaterialExpressionVertexInterpolator>(Material);
                Normal.Input.Connect(0,&Node<UMaterialExpressionVertexNormalWS>(Material));
                auto& Depth = Node<UMaterialExpressionDepthFade>(Material);
                Depth.FadeDistanceDefault = 35.f;
                auto& Level = Node<UMaterialExpressionScalarParameter>(Material);
                Level.ParameterName = BeamDrive;
                Level.DefaultValue = 0.f;
                auto& Tint = Node<UMaterialExpressionVectorParameter>(Material);
                Tint.ParameterName = TEXT("RunHeadBeamWarmTint");
                Tint.DefaultValue = FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.f,.84f,.64f));
                Input(Code,TEXT("Camera"),Camera);
                Input(Code,TEXT("Normal"),Normal);
                Input(Code,TEXT("Depth"),Depth);
                Input(Code,TEXT("Drive"),Level);
                Input(Code,TEXT("Warm"),Tint);
                Code.Code = TEXT(R"FR(
const float facing = saturate(abs(dot(normalize(Normal),normalize(Camera))));
const float along = saturate(UV.y);
const float axial = smoothstep(0.0,0.06,along) * pow(1.0-along,1.6);
return Warm.rgb * saturate(.05 * 16.0 * Drive * facing*facing * axial * Depth);
)FR");
            }
            else
            {
                auto& Level = Node<UMaterialExpressionVectorParameter>(Material);
                Level.ParameterName = HaloDrive;
                Level.DefaultValue = FLinearColor::Black;
                Input(Code,TEXT("Radiance"),Level);
                Code.Code = TEXT(R"FR(
const float2 p = (UV - 0.5) * 2.0;
const float2 q = max(abs(p)-float2(0.55,0.12),0.0) * float2(1.0,0.55*2.2);
const float d2 = dot(q,q);
const float weight = saturate(1.0/(1.0+d2*90.0)+exp(-d2*5.0)*0.35);
return Radiance.rgb * weight * (1.0-smoothstep(0.80,1.0,max(abs(p.x),abs(p.y))));
)FR");
            }
            Data.EmissiveColor.Connect(0,&Code);
            return true;
        }

        bool Bake(EOptic Optic)
        {
            static const FName RevisionKey(TEXT("FrontRoomsRunEmergencyOptics"));
            const TCHAR* Revision = TEXT("58356626-v1");
            if (Optic == EOptic::GoalCookie) Revision = TEXT("58356626-v2");
            if (Optic == EOptic::FloodCookie) Revision = TEXT("58356626-v3");
            const FString Package = PackagePath(Optic);
            const FString Name = FPackageName::GetShortName(Package);
            auto* Material = LoadObject<UMaterial>(nullptr,*(Package+TEXT(".")+Name),nullptr,LOAD_NoWarn | LOAD_Quiet);
            auto* Destination = Material ? Material->GetOutermost() : CreatePackage(*Package);
            if (!Destination) return false;
            if (Material && FString(Revision) == Destination->GetMetaData().GetValue(Material,RevisionKey)) return true;
            const bool bNew = !Material;
            if (!Material) Material = NewObject<UMaterial>(Destination,FName(Name),RF_Public | RF_Standalone);
            if (!Material) return false;
            Material->PreEditChange(nullptr);
            if (!Graph(*Material,Optic)) return false;
            Material->PostEditChange();
            Destination->GetMetaData().SetValue(Material,RevisionKey,Revision);
            return Save(*Destination,*Material,Package,bNew);
        }
    }

    bool Generate()
    {
        return BakeFloodTexture() && Bake(EOptic::GoalCookie) && Bake(EOptic::FloodCookie) &&
            Bake(EOptic::Beam) && Bake(EOptic::Soffit);
    }
#endif
}
