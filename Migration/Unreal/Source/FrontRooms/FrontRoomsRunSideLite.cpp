#include "FrontRoomsRunSideLite.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsRuntimeMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunSideLite
{
    namespace
    {
        const FName IrradianceParameter(TEXT("RunSideLiteCorridorIrradiance"));
        constexpr TCHAR MaterialFolder[] = TEXT("/Game/FrontRooms/UnityImported/Materials/");
        constexpr const TCHAR* RoomNames[] = {TEXT("Electrical"), TEXT("Store"), TEXT("Janitor")};

        FString MaterialPath(EPlate Plate)
        {
            const uint8 Index = static_cast<uint8>(Plate);
            if (Index >= UE_ARRAY_COUNT(RoomNames)) return FString();
            return FString(MaterialFolder) + TEXT("M_Glass_LiteInterior_") + RoomNames[Index];
        }

        bool IsWiredGlass(FName Slot)
        {
            return Slot == TEXT("Glass_Wired") || Slot == TEXT("Glass_WiredDark");
        }

        void ApplyToLeaf(UStaticMeshComponent& Leaf, UMaterialInterface& Material)
        {
            if (!Leaf.GetStaticMesh()) return;
            const auto& Materials = Leaf.GetStaticMesh()->GetStaticMaterials();
            for (int32 I = 0; I < Materials.Num(); ++I)
            {
                const FStaticMaterial& Slot = Materials[I];
                if (IsWiredGlass(Slot.MaterialSlotName) || IsWiredGlass(Slot.ImportedMaterialSlotName))
                    Leaf.SetMaterial(I, &Material);
            }
        }

        UStaticMesh* PaneMesh(AActor& Owner, UMaterialInterface& Material)
        {
            FMeshDescription Description;
            FStaticMeshAttributes Attributes(Description);
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
            const FName Slot(TEXT("LiteInterior"));
            const FPolygonGroupID Group = Description.CreatePolygonGroup();
            Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;

            // F5 liteRect plus the source's 10 mm underlap. Leave the mesh origin at the leaf's hinge;
            // both it and the buried FBX slot then see the same object-space optical box.
            constexpr float HalfExtent = 20.05f;
            const FVector3f Centre(PaneCentre);
            const FVector3f Corners[] = {
                Centre + FVector3f(-HalfExtent, 0.f, -HalfExtent),
                Centre + FVector3f(-HalfExtent, 0.f, HalfExtent),
                Centre + FVector3f(HalfExtent, 0.f, HalfExtent),
                Centre + FVector3f(HalfExtent, 0.f, -HalfExtent)
            };
            const FVector2f UVs[] = {{0.f,1.f},{0.f,0.f},{1.f,0.f},{1.f,1.f}};
            FVertexInstanceID Instances[4];
            for (int32 I = 0; I < 4; ++I)
            {
                const FVertexID Vertex = Description.CreateVertex();
                const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
                Instances[I] = Instance;
                Attributes.GetVertexPositions()[Vertex] = Corners[I];
                Attributes.GetVertexInstanceNormals()[Instance] = FVector3f(0.f,1.f,0.f);
                Attributes.GetVertexInstanceTangents()[Instance] = FVector3f(1.f,0.f,0.f);
                Attributes.GetVertexInstanceBinormalSigns()[Instance] = 1.f;
                Attributes.GetVertexInstanceUVs().Set(Instance,0,UVs[I]);
            }
            const FVertexInstanceID First[] = {Instances[0],Instances[2],Instances[1]};
            const FVertexInstanceID Second[] = {Instances[0],Instances[3],Instances[2]};
            Description.CreateTriangle(Group, First);
            Description.CreateTriangle(Group, Second);

            auto* Mesh = NewObject<UStaticMesh>(&Owner, NAME_None, RF_Transient);
            Mesh->GetStaticMaterials().Emplace(&Material, Slot);
            FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, {&Description});
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bFastBuild = true;
            Params.bCommitMeshDescription = false;
            Params.bMarkPackageDirty = false;
            if (!Mesh->BuildFromMeshDescriptions({&Description}, Params)) return nullptr;
            Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData = true;
            return Mesh;
        }
    }

    UMaterialInterface* Load(EPlate Plate)
    {
        const FString Package = MaterialPath(Plate);
        if (Package.IsEmpty()) return nullptr;
        const FString Path = Package + TEXT(".") + FPackageName::GetShortName(Package);
        return FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
    }

    UStaticMeshComponent* Attach(AActor& Owner, UStaticMeshComponent& Leaf, EPlate Plate,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        auto* Base = Load(Plate);
        auto* Mesh = Base ? PaneMesh(Owner,*Base) : nullptr;
        auto* Material = Mesh ? UMaterialInstanceDynamic::Create(Base, &Leaf) : nullptr;
        if (!Material)
        {
            const TCHAR* DarkPath = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Glass_WiredDark.M_Glass_WiredDark");
            if (auto* Dark = FrontRoomsSurfaceBinding::PrepareForDraw(
                LoadObject<UMaterialInterface>(nullptr, DarkPath, nullptr, LOAD_NoWarn | LOAD_Quiet)))
                ApplyToLeaf(Leaf,*Dark);
            return nullptr;
        }

        auto* Pane = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Pane);
        Pane->SetupAttachment(&Leaf);
        Pane->SetMobility(EComponentMobility::Movable);
        Pane->SetStaticMesh(Mesh);
        Pane->SetMaterial(0,Material);
        Pane->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Pane->SetCanEverAffectNavigation(false);
        Pane->SetCastShadow(false);
        Pane->ComponentTags.Add(PaneTag);
        Pane->RegisterComponent();
        Parts.Add(Pane);
        ApplyToLeaf(Leaf,*Material);
        return Pane;
    }

    float CorridorIrradiance(FVector PositionCm, FVector Outward, FLinearColor Ambient,
        TConstArrayView<FStripLight> Strips)
    {
        const double Inner = FMath::Cos(FMath::DegreesToRadians(62.));
        const double Outer = FMath::Cos(FMath::DegreesToRadians(86.));
        for (const FStripLight& Strip : Strips)
        {
            const FVector Offset = (Strip.PositionCm - PositionCm) * .01;
            const double DistanceSquared = FMath::Max(Offset.SizeSquared(), 1.e-6);
            if (DistanceSquared >= 100.) continue;
            const FVector ToLight = Offset / FMath::Sqrt(DistanceSquared);
            const double Incidence = FMath::Max(FVector::DotProduct(Outward,ToLight), 0.);
            const double Cone = FMath::Clamp((ToLight.Z - Outer) / (Inner - Outer), 0., 1.);
            const double Range = 1. - FMath::Square(DistanceSquared / 100.);
            const float Scale = static_cast<float>(Incidence * FMath::Square(Cone * Range) / DistanceSquared);
            Ambient += Strip.LinearSourceIntensity * Scale;
        }
        return .2126f * Ambient.R + .7152f * Ambient.G + .0722f * Ambient.B;
    }

    void UpdateCorridorLight(TConstArrayView<TWeakObjectPtr<USceneComponent>> Parts, FLinearColor Ambient,
        TConstArrayView<FStripLight> Strips)
    {
        for (const auto& Part : Parts)
        {
            auto* Component = Part.Get();
            if (!Component || !Component->ComponentHasTag(PaneTag)) continue;
            auto* Pane = Cast<UStaticMeshComponent>(Component);
            auto* Material = Pane ? Cast<UMaterialInstanceDynamic>(Pane->GetMaterial(0)) : nullptr;
            if (!Material) continue;
            const FTransform& Transform = Pane->GetComponentTransform();
            Material->SetScalarParameterValue(IrradianceParameter, CorridorIrradiance(Transform.TransformPosition(PaneCentre),
                Transform.TransformVectorNoScale(FVector::RightVector), Ambient, Strips));
        }
    }

#if WITH_EDITOR
    namespace
    {
        struct FRoomProfile
        {
            FVector3f Minimum, Maximum, Capture;
            float Exposure, Reference;
        };
        const FRoomProfile Rooms[] = {
            {{-2.3f,0.f,-.9f}, {0.f,2.75f,1.9f}, {-1.15f,1.375f,.5f}, .2252483f, 1.0067337f},
            {{-2.6f,0.f,-1.1f}, {0.f,2.75f,2.1f}, {-1.30f,1.375f,.49999994f}, .48536146f, 1.0241357f},
            {{-1.8f,0.f,-.7f}, {0.f,2.75f,1.7f}, {-.90f,1.375f,.5f}, .587197f, 1.0067337f}
        };
        static_assert(UE_ARRAY_COUNT(Rooms) == UE_ARRAY_COUNT(RoomNames));

        constexpr TCHAR Optics[] = TEXT(R"FR(
const float3 pane = PositionCm.yzx * 0.01;
const float3 eye = EyeCm.yzx * 0.01;
const float3 direction = normalize(pane - eye);
const float3 floorDirection = float3(
    abs(direction.x) < 1e-5 ? 1e-5 : direction.x,
    abs(direction.y) < 1e-5 ? 1e-5 : direction.y,
    abs(direction.z) < 1e-5 ? 1e-5 : direction.z);
const float3 farSide = max((RoomMin - pane) / floorDirection, (RoomMax - pane) / floorDirection);
const float3 hit = pane + direction * max(0.0, min(farSide.x, min(farSide.y, farSide.z)));
const float3 ray = hit - RoomCentre;
const float3 absoluteRay = abs(ray);
float3 face;
float3 up;
float2 cell;
if (absoluteRay.x >= max(absoluteRay.y, absoluteRay.z))
{
    face = float3(sign(ray.x),0,0);
    up = float3(0,1,0);
    cell = ray.x > 0 ? float2(0,1) : float2(1,1);
}
else if (absoluteRay.y >= absoluteRay.z)
{
    face = float3(0,sign(ray.y),0);
    up = ray.y > 0 ? float3(0,0,-1) : float3(0,0,1);
    cell = ray.y > 0 ? float2(2,1) : float2(0,0);
}
else
{
    face = float3(0,0,sign(ray.z));
    up = float3(0,1,0);
    cell = ray.z > 0 ? float2(1,0) : float2(2,0);
}
const float2 faceUv = 0.5 + 0.5 * float2(dot(ray,cross(up,face)),dot(ray,up)) / max(dot(ray,face),1e-5);
const float gutter = 0.015625;
const float2 sampleUv = (cell + gutter + saturate(faceUv) * (1.0 - 2.0 * gutter)) / float2(3.0,2.0);
const float2 atlasUv = float2(sampleUv.x,1.0 - sampleUv.y);
const float texel = 2.0 * max(length(ray),0.05) / 496.0;
const float mip = clamp(log2(max(length(fwidth(hit)) / texel,1.0)),0.0,3.0);
const float3 room = Texture2DSampleLevel(Atlas, AtlasSampler, atlasUv, mip).rgb;

const float2 paneUv = pane.zy;
const float2 stripes = float2(paneUv.x + paneUv.y, paneUv.y - paneUv.x) * 0.70710678118;
const float period = 0.0125;
const float wireWidth = 0.00046;
const float2 pixel = max(fwidth(stripes), 1e-7);
const float2 a = stripes - 0.5 * pixel;
const float2 b = stripes + 0.5 * pixel;
const float2 ia = floor(a / period);
const float2 ib = floor(b / period);
const float2 coverage = saturate(((ib - ia) * wireWidth + min(b - ib * period, wireWidth) - min(a - ia * period, wireWidth)) / pixel);
const float wire = 1.0 - (1.0 - coverage.x) * (1.0 - coverage.y);

const float2 dustDistances = float2(38.0,9.0);
float2 dustNoise;
[unroll] for (int band = 0; band < 2; ++band)
{
    const float2 q = paneUv * dustDistances[band];
    const float2 tile = floor(q);
    const float2 f = frac(q);
    const float2 u = f * f * (3.0 - 2.0 * f);
    float4 hash;
    [unroll] for (int i = 0; i < 4; ++i)
    {
        float2 p = frac((tile + float2(i & 1, i >> 1)) * float2(123.34,456.21));
        p += dot(p,p + 45.32);
        hash[i] = frac(p.x * p.y);
    }
    dustNoise[band] = lerp(lerp(hash.x,hash.y,u.x),lerp(hash.z,hash.w,u.x),u.y);
}
const float dust = 0.12 * saturate(dot(dustNoise,float2(0.6,0.4)) * 1.4 - 0.2);
const float fresnel = 0.06 + 0.94 * pow(1.0 - saturate(-direction.x),5.0);
const float lightNow = clamp(Irradiance / LightRef, 0.02, 1.6);
// The transmission lives behind the wire. Native DefaultLit handles the pane's surface
// reflections and highlights; wire and dust receive the renderer's own direct lighting.
BaseOut = lerp(DustColor * dust * 0.06, WireColor, wire);
return room * Tint * (Exposure * (1.0 - wire) * (1.0 - fresnel) * (1.0 - 0.5 * dust) * lightNow * step(direction.x,0.0));
)FR");

        template <typename T>
        T& Node(UMaterial& Material)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Expression);
            return *Expression;
        }

        UMaterialExpression& Vector(UMaterial& Material, FVector3f Value)
        {
            auto& Expression = Node<UMaterialExpressionConstant3Vector>(Material);
            Expression.Constant = FLinearColor(Value.X, Value.Y, Value.Z);
            return Expression;
        }

        UMaterialExpression& LinearSwatch(UMaterial& Material, FVector3f Colour)
        {
            const auto Linear = [](float X) { return FMath::Pow((X + .055f) / 1.055f, 2.4f); };
            return Vector(Material, FVector3f(Linear(Colour.X),Linear(Colour.Y),Linear(Colour.Z)));
        }

        UMaterialExpression& Scalar(UMaterial& Material, float Value)
        {
            auto& Expression = Node<UMaterialExpressionConstant>(Material);
            Expression.R = Value;
            return Expression;
        }

        UMaterialExpression& ToLocal(UMaterial& Material, UMaterialExpression& Position)
        {
            auto& Transform = Node<UMaterialExpressionTransformPosition>(Material);
            Transform.TransformSourceType = TRANSFORMPOSSOURCE_World;
            Transform.TransformType = TRANSFORMPOSSOURCE_Local;
            Transform.Input.Connect(0,&Position);
            return Transform;
        }

        void Input(UMaterialExpressionCustom& Node, FName Parameter, UMaterialExpression& Source)
        {
            auto& Entry = Node.Inputs.AddDefaulted_GetRef();
            Entry.InputName = Parameter;
            Entry.Input.Connect(0,&Source);
        }

        void Build(UMaterial& Material, UTexture2D& Atlas, const FRoomProfile& Room)
        {
            Material.GetExpressionCollection().Empty();
            Material.MaterialDomain = MD_Surface;
            Material.BlendMode = BLEND_Opaque;
            Material.SetShadingModel(MSM_DefaultLit);
            Material.TwoSided = false;
            auto& Optic = Node<UMaterialExpressionCustom>(Material);
            Optic.Description = TEXT("RN-K interior projection");
            Optic.OutputType = CMOT_Float3;
            Optic.Code = Optics;
            auto& Albedo = Optic.AdditionalOutputs.AddDefaulted_GetRef();
            Albedo.OutputName = TEXT("BaseOut");
            Albedo.OutputType = CMOT_Float3;
            auto& Texture = Node<UMaterialExpressionTextureObject>(Material);
            Texture.Texture = &Atlas;
            Texture.AutoSetSampleType();
            Input(Optic,TEXT("Atlas"),Texture);
            Input(Optic,TEXT("RoomMin"),Vector(Material,Room.Minimum));
            Input(Optic,TEXT("RoomMax"),Vector(Material,Room.Maximum));
            Input(Optic,TEXT("RoomCentre"),Vector(Material,Room.Capture));
            Input(Optic,TEXT("Exposure"),Scalar(Material,Room.Exposure));
            Input(Optic,TEXT("LightRef"),Scalar(Material,Room.Reference));
            Input(Optic,TEXT("Tint"),LinearSwatch(Material,FVector3f(.86f,.90f,.87f)));
            Input(Optic,TEXT("WireColor"),LinearSwatch(Material,FVector3f(.247f,.247f,.242f)));
            Input(Optic,TEXT("DustColor"),LinearSwatch(Material,FVector3f(.62f,.60f,.56f)));
            Input(Optic,TEXT("PositionCm"),ToLocal(Material,Node<UMaterialExpressionWorldPosition>(Material)));
            Input(Optic,TEXT("EyeCm"),ToLocal(Material,Node<UMaterialExpressionCameraPositionWS>(Material)));
            auto& Irradiance = Node<UMaterialExpressionScalarParameter>(Material);
            Irradiance.ParameterName = IrradianceParameter;
            Irradiance.DefaultValue = Room.Reference;
            Input(Optic,TEXT("Irradiance"),Irradiance);
            Optic.RebuildOutputs();

            auto& Data = *Material.GetEditorOnlyData();
            Data.EmissiveColor.Connect(0,&Optic);
            Data.BaseColor.Connect(1,&Optic);
            Data.Roughness.Connect(0,&Scalar(Material,.07f));
            Data.Specular.Connect(0,&Scalar(Material,.75f)); // Unreal's .08 * Specular = authored .06 dielectric F0.
        }
    }

    bool Generate()
    {
        static const FName BakeKey(TEXT("FrontRoomsRunSideLiteRevision"));
        constexpr TCHAR Revision[] = TEXT("58356626-rnk-v1");
        for (int32 I = 0; I < UE_ARRAY_COUNT(Rooms); ++I)
        {
            const TCHAR* RoomName = RoomNames[I];
            const FString AtlasPath = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/Rendering/LiteInterior/%s.%s"),
                RoomName, RoomName);
            auto* Atlas = LoadObject<UTexture2D>(nullptr,*AtlasPath);
            if (!Atlas || !Atlas->SRGB || Atlas->Source.GetSizeX() != 1536 || Atlas->Source.GetSizeY() != 1024)
            {
                UE_LOG(LogTemp, Error, TEXT("RN-K needs the original 1536 x 1024 sRGB atlas: %s"), *AtlasPath);
                return false;
            }

            const FString PackageName = MaterialPath(static_cast<EPlate>(I));
            const FString Name = FPackageName::GetShortName(PackageName);
            auto* Material = LoadObject<UMaterial>(nullptr,*(PackageName + TEXT(".") + Name),nullptr,LOAD_NoWarn | LOAD_Quiet);
            auto* Package = Material ? Material->GetOutermost() : CreatePackage(*PackageName);
            if (!Package) return false;
            if (Material && FString(Revision) == Package->GetMetaData().GetValue(Material,BakeKey)) continue;
            const bool bNew = !Material;
            if (!Material) Material = NewObject<UMaterial>(Package,FName(Name),RF_Public | RF_Standalone);
            if (!Material) return false;
            Material->PreEditChange(nullptr);
            Build(*Material,*Atlas,Rooms[I]);
            Material->PostEditChange();
            Package->GetMetaData().SetValue(Material,BakeKey,Revision);
            Material->MarkPackageDirty();
            if (bNew) FAssetRegistryModule::AssetCreated(Material);
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            if (!UPackage::SavePackage(Package,Material,
                *FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension()),Args)) return false;
        }
        return true;
    }
#endif
}
