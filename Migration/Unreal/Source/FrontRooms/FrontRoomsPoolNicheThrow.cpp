#include "FrontRoomsPoolNicheThrow.h"
#include "FrontRoomsPoolFlipbook.h"

#include "FrontRoomsAmbientToneMaterial.h"
#include "FrontRoomsPoolNicheScene.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "Components/PostProcessComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionSceneTexture.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/App.h"
#include "MaterialShared.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsPoolNicheThrow
{
    namespace
    {
        constexpr TCHAR CausticPackage[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/T_RouteNicheLongCaustic");
        constexpr int32 MaxBodies = 12;
        constexpr int32 MaxLights = 16;
        constexpr int32 DataWidth = 3;
        constexpr int32 DataHeight = MaxBodies + MaxLights;
        constexpr TCHAR MaterialPackage[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/M_RouteNicheThrow");
        const FName RecordsParameter(TEXT("NicheRecords"));
        const FName OriginParameter(TEXT("NicheOrigin"));
        const FName AxesParameter(TEXT("NicheAxes"));
        const FName ControlParameter(TEXT("NicheControl"));

        FString ObjectPath(const FString& Package)
        {
            return Package + TEXT(".") + FPackageName::GetShortName(Package);
        }

        FLinearColor Bounds(const FBox2D& Box)
        {
            return FLinearColor(Box.Min.X, Box.Min.Y, Box.Max.X, Box.Max.Y);
        }
    }

    TArray<FBody> PlanBodies(const FrontRoomsPoolRoute::FPlan& Pool)
    {
        using FrontRoomsPoolRoute::FCell;
        using frontrooms::migration::pool::CellMeters;
        TMap<FIntPoint, const FCell*> Wet;
        for (const auto& Cell : Pool.Cells)
            if (Cell.Terrain.HasWater()) Wet.Add(Cell.Coord, &Cell);

        TSet<FIntPoint> Used;
        TArray<FBody> Out;
        for (const auto& First : Pool.Cells)
        {
            const auto* Room = Pool.FindRoom(First.Room);
            if (!Room || !First.Terrain.HasWater() || Used.Contains(First.Coord)) continue;
            const auto SameBody = [&](FIntPoint At)
            {
                const auto* Cell = Wet.FindRef(At);
                return Cell && Cell->Room == First.Room && !Used.Contains(At) &&
                    FMath::IsNearlyEqual(Cell->Terrain.waterY, First.Terrain.waterY, .0001f);
            };

            // Pack adjacent coplanar water tiles into disjoint rectangles; an L bend never invents water over its dry tile.
            int32 Width = 1;
            while (SameBody(First.Coord + FIntPoint(Width, 0))) ++Width;
            int32 Depth = 1;
            for (;; ++Depth)
            {
                int32 X = 0;
                while (X < Width && SameBody(First.Coord + FIntPoint(X, Depth))) ++X;
                if (X < Width) break;
            }
            for (int32 Y = 0; Y < Depth; ++Y)
            for (int32 X = 0; X < Width; ++X)
                Used.Add(First.Coord + FIntPoint(X, Y));

            const FVector2D WaterMin(First.Coord.X * CellMeters, First.Coord.Y * CellMeters);
            const FVector2D RoomMin(Room->Origin.X * CellMeters, Room->Origin.Y * CellMeters);
            auto& Body = Out.AddDefaulted_GetRef();
            Body.Room = Room->Index;
            Body.Water = FBox2D(WaterMin, WaterMin + FVector2D(Width * CellMeters, Depth * CellMeters));
            Body.RoomBounds = FBox2D(RoomMin, RoomMin + FVector2D(Room->Width * CellMeters, Room->Depth * CellMeters));
            Body.Height = First.Terrain.waterY;
            Body.Ceiling = Room->CeilingY;
        }
        return Out;
    }

    FState::FState() = default;

    FState::~FState()
    {
        Reset();
    }

    bool FState::Build(USceneComponent& Root, const FrontRoomsPoolRoute::FPlan& Pool)
    {
        Reset();
        auto* Owner = Root.GetOwner();
        if (!Owner || !Root.IsRegistered()) return false;
        Bodies = PlanBodies(Pool);
        if (Bodies.IsEmpty()) return true;

        auto* Parent = LoadObject<UMaterialInterface>(nullptr, *ObjectPath(MaterialPackage), nullptr, LOAD_NoWarn | LOAD_Quiet);
        auto* CausticArray = LoadObject<UTexture2DArray>(nullptr, *ObjectPath(CausticPackage), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Parent || !CausticArray) return false;
        auto* Post = NewObject<UPostProcessComponent>(Owner, NAME_None, RF_Transient);
        Owner->AddInstanceComponent(Post);
        Post->SetupAttachment(&Root);
        Post->bUnbound = true;
        Post->BlendWeight = 0.f;
        auto* Instance = UMaterialInstanceDynamic::Create(Parent, Post);
        if (!Instance)
        {
            Owner->RemoveInstanceComponent(Post);
            Post->DestroyComponent();
            return false;
        }
        auto* Blendable = NewObject<UFrontRoomsAmbientToneBlendable>(Post, NAME_None, RF_Transient);
        Blendable->Bind(*Instance);
        Post->Settings.AddBlendable(Blendable, 1.f);
        Post->RegisterComponent();
        Anchor = &Root;
        Volume = Post;
        Surface = Instance;
        Caustic = CausticArray;
        return true;
    }

    void FState::Tick(float DeltaSeconds, bool bReduceMotion, TOptional<FVector> Listener,
        TConstArrayView<FrontRoomsPoolNicheScene::FFixture> Fixtures)
    {
        const auto* Root = Anchor.Get();
        auto* Post = Volume.Get();
        auto* Material = Surface.Get();
        auto* Loop = Caustic.Get();
        if (!Root || !Post || !Material) return;
        if (!bReduceMotion && FMath::IsFinite(DeltaSeconds)) Clock += FMath::Max(0.f, DeltaSeconds);

        // In Editor, the in-flight texture array can point at a transient checkerboard resource.
        bool bWaitingForCaustic = !Loop || !Loop->GetResource();
#if WITH_EDITOR
        if (Loop && Loop->IsDefaultTexture()) bWaitingForCaustic = true;
#endif
        if (Fixtures.IsEmpty() || bWaitingForCaustic)
        {
            Post->BlendWeight = 0.f;
            return;
        }

        struct FSelection { int32 Index; double Score; };
        const auto ToPlan = [](FVector Local) { return FVector(Local.Y, Local.X, Local.Z) * .01; };
        const auto& Transform = Root->GetComponentTransform();
        const FVector Viewer = Listener ? ToPlan(Transform.InverseTransformPosition(*Listener)) : FVector::ZeroVector;
        TArray<FSelection, TInlineAllocator<24>> NearestBodies;
        for (int32 Index = 0; Index < Bodies.Num(); ++Index)
        {
            const auto& Body = Bodies[Index];
            const double DX = FMath::Max(0., FMath::Max(Body.RoomBounds.Min.X - Viewer.X, Viewer.X - Body.RoomBounds.Max.X));
            const double DY = FMath::Max(0., FMath::Max(Body.RoomBounds.Min.Y - Viewer.Y, Viewer.Y - Body.RoomBounds.Max.Y));
            NearestBodies.Add({Index, DX * DX + DY * DY + FMath::Square(Viewer.Z - Body.Height) * .01});
        }
        if (NearestBodies.Num() > MaxBodies)
        {
            NearestBodies.StableSort([](const FSelection& A, const FSelection& B) { return A.Score < B.Score; });
            NearestBodies.SetNum(MaxBodies, EAllowShrinking::No);
        }

        TArray<FSelection, TInlineAllocator<48>> NearestLights;
        for (int32 Index = 0; Index < Fixtures.Num(); ++Index)
            NearestLights.Add({Index, FVector::DistSquared(Viewer, ToPlan(Fixtures[Index].Placement.Source))});
        if (NearestLights.Num() > MaxLights)
            NearestLights.StableSort([](const FSelection& A, const FSelection& B) { return A.Score < B.Score; });

        FLinearColor Rows[DataWidth * DataHeight]{};
        for (int32 Index = 0; Index < NearestBodies.Num(); ++Index)
        {
            const auto& Body = Bodies[NearestBodies[Index].Index];
            Rows[Index * DataWidth] = Bounds(Body.Water);
            Rows[Index * DataWidth + 1] = Bounds(Body.RoomBounds);
            Rows[Index * DataWidth + 2] = FLinearColor(Body.Height, Body.Ceiling, 0.f, 0.f);
        }

        int32 LampCount = 0;
        for (const auto& Item : NearestLights)
        {
            const auto& Fixture = Fixtures[Item.Index];
            const FVector Location = ToPlan(Fixture.Placement.Source);
            int32 BodyIndex = INDEX_NONE;
            for (int32 Index = 0; Index < NearestBodies.Num(); ++Index)
            {
                const auto& Body = Bodies[NearestBodies[Index].Index];
                if (Body.Room != Fixture.Placement.Room || Location.Z >= Body.Height ||
                    !Body.Water.ExpandBy(.4).IsInsideOrOn(FVector2D(Location.X, Location.Y))) continue;
                if (BodyIndex == INDEX_NONE || Body.Height < Bodies[NearestBodies[BodyIndex].Index].Height)
                    BodyIndex = Index;
            }
            if (BodyIndex == INDEX_NONE) continue;

            const int32 Row = (MaxBodies + LampCount) * DataWidth;
            Rows[Row] = FLinearColor(Location.X, Location.Y, Location.Z, BodyIndex);
            Rows[Row + 1] = Fixture.ThrownRadiance;
            if (++LampCount == MaxLights) break;
        }

        if (LampCount == 0)
        {
            Post->BlendWeight = 0.f;
            return;
        }

        constexpr int32 BytesPerPixel = sizeof(FLinearColor);
        if (!Data.IsValid())
        {
            auto* Texture = UTexture2D::CreateTransient(DataWidth, DataHeight, PF_A32B32G32R32F, NAME_None,
                MakeArrayView(reinterpret_cast<const uint8*>(Rows), static_cast<int32>(sizeof(Rows))));
            if (!Texture) return;
            Texture->SRGB = false;
            Texture->NeverStream = true;
            Texture->Filter = TF_Nearest;
            Texture->UpdateResource();
            Data.Reset(Texture);
            Material->SetTextureParameterValue(RecordsParameter, Texture);
        }
        else if (Data->GetResource())
        {
            auto* Copy = new uint8[sizeof(Rows)];
            FMemory::Memcpy(Copy, Rows, sizeof(Rows));
            const auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, DataWidth, DataHeight);
            Data->UpdateTextureRegions(0, 1, Region, DataWidth * BytesPerPixel, BytesPerPixel, Copy,
                [](uint8* Buffer, const FUpdateTextureRegion2D* Updated) { delete[] Buffer; delete Updated; });
        }

        const auto Origin = Transform.GetLocation();
        const auto UnityX = Transform.GetUnitAxis(EAxis::Y);
        const auto UnityZ = Transform.GetUnitAxis(EAxis::X);
        Material->SetVectorParameterValue(OriginParameter, FLinearColor(Origin.X, Origin.Y, Origin.Z, 0.f));
        Material->SetVectorParameterValue(AxesParameter, FLinearColor(UnityX.X, UnityX.Y, UnityZ.X, UnityZ.Y));
        Material->SetVectorParameterValue(ControlParameter,
            FLinearColor(NearestBodies.Num(), LampCount, FMath::Fmod(Clock, 2.56), 0.f));
        Post->BlendWeight = 1.f;
    }

    void FState::Reset()
    {
        if (auto* Post = Volume.Get())
        {
            if (auto* Owner = Post->GetOwner()) Owner->RemoveInstanceComponent(Post);
            Post->DestroyComponent();
        }
        Anchor.Reset();
        Volume.Reset();
        Surface.Reset();
        Caustic.Reset();
        Data.Reset();
        Bodies.Reset();
        Clock = 0.;
    }

#if WITH_EDITOR
    namespace
    {
        constexpr TCHAR CausticAtlasPath[] = TEXT("/Game/FrontRooms/UnityImported/Textures/Rendering/Water/FR_Caustic_Long.FR_Caustic_Long");

        constexpr TCHAR Shader[] = TEXT(R"FR(
struct NicheOptics
{
    float Fresnel(float c)
    {
        const float n = 1.333;
        float g2 = 1.0 / (n*n) - 1.0 + c*c;
        if (g2 <= 0.0) return 1.0;
        float g = sqrt(g2);
        float a = (g - c) / (g + c);
        float b = (c * (g + c) - 1.0) / (c * (g - c) + 1.0);
        return saturate(0.5 * a*a * (1.0 + b*b));
    }

    bool Inside(float2 p, float4 box, float pad)
    {
        return all(p >= box.xy - pad) && all(p <= box.zw + pad);
    }

    float Caustic(Texture2DArray taps, SamplerState samplerState, float2 p, float distance, float angularRadius,
        float pixelWidth, float clock)
    {
        const float n = 1.333;
        float D = distance * (n - 1.0);
        float blur = max(distance * angularRadius, pixelWidth);
        float lod = log2(max(blur * (128.0 / 2.4), 1.0));
        float2 uv = float2(0.8 * p.x - 0.6 * p.y, 0.6 * p.x + 0.8 * p.y) / 2.4 + float2(0.19, 0.83);
        float phase = frac(clock / 2.56) * 128.0;
        float frame = floor(phase);
        float nextFrame = frame < 127.0 ? frame + 1.0 : 0.0;
        float4 encodedA = taps.SampleLevel(samplerState, float3(uv, frame), lod);
        float4 encodedB = taps.SampleLevel(samplerState, float3(uv, nextFrame), lod);
        float lens = log2(max(D, 1e-5));
        float4 channels = log2(float4(0.06, 0.2, 0.6, 1.8));
        float3 t = saturate((lens - channels.xyz) / (channels.yzw - channels.xyz));
        float4 w = float4(1.0 - t.x, t.x - t.y, t.y - t.z, t.z);
        return max(0.0, lerp(1.0, dot(lerp(encodedA, encodedB, frac(phase)), w) * 6.0, saturate(D / 0.06)));
    }
};

NicheOptics optics;
float3 NW = WorldNormal.xyz;
float nLenSq = dot(NW, NW);
if (NicheControl.y < 0.5 || ShadingModel.r < 0.5 || FirstPerson.r > 0.5 || nLenSq < 1e-6) return SceneColor.rgb;
NW *= rsqrt(nLenSq);
float3 local = (LWCToFloat(WorldCm) - NicheOrigin.xyz) * 0.01;
// The plan uses Unity horizontal X, Z followed by the vertical axis.
float3 P = float3(dot(local.xy, NicheAxes.xy), dot(local.xy, NicheAxes.zw), local.z);
float3 N = float3(dot(NW.xy, NicheAxes.xy), dot(NW.xy, NicheAxes.zw), NW.z);
float pixelWidth = max(length(ddx(P)), length(ddy(P)));

int under = -1, over = -1, room = -1;
float underY = 1e30, overY = -1e30, roomY = -1e30;
[loop] for (int i = 0; i < 12; ++i)
{
    if (i >= (int)NicheControl.x) break;
    float4 water = NicheRecords.Load(int3(0, i, 0));
    float4 extent = NicheRecords.Load(int3(1, i, 0));
    float2 height = NicheRecords.Load(int3(2, i, 0)).xy;
    if (P.z > height.y + 0.001 || !optics.Inside(P.xy, extent, 0.001)) continue;
    bool inWater = optics.Inside(P.xy, water, 0.02);
    if (inWater && P.z < height.x && height.x < underY) { under = i; underY = height.x; }
    if (inWater && P.z >= height.x && height.x > overY) { over = i; overY = height.x; }
    if (room < 0) { room = i; roomY = height.x; }
}

if (under >= 0 || room < 0) return SceneColor.rgb;
int body = over >= 0 ? over : room;
float y = over >= 0 ? overY : roomY;
float hQ = P.z - y;
if (hQ <= 0.005) return SceneColor.rgb;

const float n = 1.333;
float3 E = 0.0;
[loop] for (int i = 0; i < 16; ++i)
{
    if (i >= (int)NicheControl.y) break;
    float4 lamp = NicheRecords.Load(int3(0, 12 + i, 0));
    float3 rgb = NicheRecords.Load(int3(1, 12 + i, 0)).rgb;
    if ((int)(lamp.a + 0.5) != body || !any(rgb > 0.0)) continue;
    float hL = y - lamp.z;
    if (hL <= 0.01) continue;
    float2 d = P.xy - lamp.xy;
    float r = length(d);
    float2 dir = r > 1e-4 ? d / r : float2(1.0, 0.0);
    float t = r / (hQ + hL / n);
    [unroll] for (int k = 0; k < 4; ++k)
    {
        float qa = rsqrt(1.0 + t*t);
        float sw = t * qa / n;
        float cw = sqrt(max(1.0 - sw*sw, 1e-6));
        float f = hL * sw / cw + hQ * t - r;
        float df = hL * qa*qa*qa / (n * cw*cw*cw) + hQ;
        t = max(t - f / df, 0.0);
    }
    float ca = rsqrt(1.0 + t*t);
    float sa = t * ca;
    float u = sa / n;
    float cw = sqrt(max(1.0 - u*u, 1e-6));
    float T = 1.0 - optics.Fresnel(cw);
    float drdt = hL / (cw*cw) + hQ / (ca*ca) * (n * cw / ca);
    float q = r > 1e-3 ? u / r : 1.0 / (hL + n*hQ);
    float Eh = cw * T * q / max(drdt, 1e-4);
    float cosIn = saturate(dot(N, -float3(dir * sa, ca)));
    if (cosIn <= 0.0) continue;
    float2 exitPoint = lamp.xy + dir * (hL * u / cw);
    float pathAir = hQ / ca;
    float alpha = n * 0.15 * cw / hL;
    float C = optics.Caustic(LongCaustic, LongCausticSampler, exitPoint, pathAir, alpha, pixelWidth, NicheControl.z);
    E += rgb * (Eh * cosIn / ca * C);
}
// Unity adds this water radiance through occluded diffuse only; native specular/direct values stay untouched.
return SceneColor.rgb + DiffuseColor.rgb * (saturate(MaterialOcclusion.r) * E);
)FR");

        bool Save(UPackage& Package, UObject& Asset, bool bNew)
        {
            if (bNew) FAssetRegistryModule::AssetCreated(&Asset);
            Package.MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Filename = FPackageName::LongPackageNameToFilename(Package.GetName(),
                FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(&Package, &Asset, *Filename, Args);
        }

        UTexture2DArray* BakeCaustic()
        {
            auto* Atlas = LoadObject<UTexture2D>(nullptr, CausticAtlasPath);
            constexpr int32 Size = 128, Columns = 16, Rows = 8, Frames = Columns * Rows, Mips = 8;
            if (!Atlas || !Atlas->Source.IsValid() || Atlas->SRGB ||
                Atlas->Source.GetSizeX() != Size * Columns || Atlas->Source.GetSizeY() != Size * Rows ||
                Atlas->Source.GetFormat() != TSF_BGRA8)
            {
                UE_LOG(LogTemp, Error, TEXT("The source long caustic must be a 16 x 8 grid of 128px linear RGBA frames."));
                return nullptr;
            }
            auto* Package = CreatePackage(CausticPackage);
            auto* Array = LoadObject<UTexture2DArray>(nullptr, *ObjectPath(CausticPackage), nullptr, LOAD_NoWarn | LOAD_Quiet);
            const bool bNew = !Array;
            if (bNew)
                Array = NewObject<UTexture2DArray>(Package, FName(*FPackageName::GetShortName(CausticPackage)), RF_Public | RF_Standalone);
            if (!Array) return nullptr;
            FMetaData& Metadata = Package->GetMetaData();
            const FName AtlasFingerprintKey(TEXT("FrontRooms.NicheCaustic.Input"));
            const FString Fingerprint = TEXT("ArrayV1/") + Atlas->Source.GetId().ToString(EGuidFormats::Digits);
            const auto HasValidSource = [&]()
            {
                return Array->Source.IsValid() && Array->Source.GetSizeX() == Size && Array->Source.GetSizeY() == Size
                    && Array->Source.GetNumSlices() == Frames && Array->Source.GetNumMips() == Mips
                    && Array->Source.GetFormat() == TSF_BGRA8 && !Array->SRGB && !Array->CompressionNoAlpha
                    && Array->CompressionSettings == TC_BC7 && Array->MipGenSettings == TMGS_LeaveExistingMips
                    && Array->Filter == TF_Trilinear && Array->AddressX == TA_Wrap && Array->AddressY == TA_Wrap
                    && Array->AddressZ == TA_Clamp && !Array->bSourceGeneratedFromSourceTexturesArray;
            };
            const auto HasValidPlatformData = [&]()
            {
                const auto* Data = Array->GetPlatformData();
                return Data && Data->SizeX == Size && Data->SizeY == Size && Data->GetNumSlices() == Frames
                    && Data->Mips.Num() == Mips && !Array->IsDefaultTexture();
            };
            const auto PrepareDerivedData = [&](bool bSourceChanged)
            {
                if (!FApp::CanEverRender()) return true;
                Array->BlockOnAnyAsyncBuild();
                if (bSourceChanged || !HasValidPlatformData())
                {
                    // Waiting only drains a registered job. Force a synchronous build when no complete platform data exists.
                    auto Flags = UTexture::EUpdateResourceFlags::Synchronous;
                    EnumAddFlags(Flags, UTexture::EUpdateResourceFlags::ForceRebuild);
                    Array->UpdateResourceWithParams(Flags);
                    Array->BlockOnAnyAsyncBuild();
                }
                if (HasValidPlatformData()) return true;
                const auto* Platform = Array->GetPlatformData();
                UE_LOG(LogTemp, Error, TEXT("Pool caustic texture source has %d slices/%d mips, platform has %d slices/%d mips."),
                    Array->Source.GetNumSlices(), Array->Source.GetNumMips(),
                    Platform ? Platform->GetNumSlices() : 0, Platform ? Platform->Mips.Num() : 0);
                return false;
            };
            if (!bNew && Metadata.GetValue(Array, AtlasFingerprintKey) == Fingerprint && HasValidSource())
            {
                if (!PrepareDerivedData(false)) return nullptr;
                UE_LOG(LogTemp, Display, TEXT("Pool caustic texture: reused the unchanged 128-frame linear array."));
                return Array;
            }

            Array->BlockOnAnyAsyncBuild();
            Array->PreEditChange(nullptr);
            Array->SRGB = false;
            Array->CompressionNoAlpha = false;
            Array->CompressionSettings = TC_BC7;
            Array->MipGenSettings = TMGS_LeaveExistingMips;
            Array->Filter = TF_Trilinear;
            Array->AddressX = TA_Wrap;
            Array->AddressY = TA_Wrap;
            Array->AddressZ = TA_Clamp;
            Array->SourceTextures.Reset();
            Array->bSourceGeneratedFromSourceTexturesArray = false;
            if (!FrontRoomsPoolFlipbook::CopyLevels(Array->Source, Atlas->Source, Size, Columns, Frames)) return nullptr;
            Array->PostEditChange();
            if (!HasValidSource())
            {
                UE_LOG(LogTemp, Error, TEXT("Pool caustic source no longer has the 128 linear RGBA slices and eight-level chain."));
                return nullptr;
            }
            if (!PrepareDerivedData(true)) return nullptr;
            Metadata.SetValue(Array, AtlasFingerprintKey, *Fingerprint);
            if (!Save(*Package, *Array, bNew)) return nullptr;
            UE_LOG(LogTemp, Display, TEXT("Pool caustic texture: baked the 128-frame linear array."));
            return Array;
        }

        template<class T>
        T* Add(UMaterial& Material, int32 Y)
        {
            auto* Node = NewObject<T>(&Material, NAME_None, RF_Transactional);
            Node->Material = &Material;
            Node->MaterialExpressionEditorX = -500;
            Node->MaterialExpressionEditorY = Y;
            Material.GetExpressionCollection().AddExpression(Node);
            return Node;
        }

        void Input(UMaterialExpressionCustom& Custom, FName Name, UMaterialExpression& Source, int32 Pin = 0)
        {
            auto& Param = Custom.Inputs.AddDefaulted_GetRef();
            Param.InputName = Name;
            Param.Input.Connect(Pin, &Source);
        }

        bool BakeMaterial(UTexture2DArray& Caustic)
        {
            auto* Package = CreatePackage(MaterialPackage);
            auto* Material = LoadObject<UMaterial>(nullptr, *ObjectPath(MaterialPackage), nullptr, LOAD_NoWarn | LOAD_Quiet);
            const bool bNew = !Material;
            if (bNew)
                Material = NewObject<UMaterial>(Package, FName(*FPackageName::GetShortName(MaterialPackage)), RF_Public | RF_Standalone | RF_Transactional);
            if (!Material) return false;
            Material->PreEditChange(nullptr);
            Material->MaterialDomain = MD_PostProcess;
            Material->SetShadingModel(MSM_Unlit);
            Material->BlendableLocation = BL_SceneColorBeforeDOF;
            Material->BlendablePriority = 2;
            Material->GetExpressionCollection().Empty();

            auto* Light = Add<UMaterialExpressionCustom>(*Material, 0);
            Light->MaterialExpressionEditorX = 10;
            Light->Description = TEXT("Wet niche diffuse contribution across the water interface");
            Light->Code = Shader;
            Light->OutputType = CMOT_Float3;
            const auto SceneTexture = [&](FName Name, ESceneTextureId Id, int32 Y)
            {
                auto* Node = Add<UMaterialExpressionSceneTexture>(*Material, Y);
                Node->SceneTextureId = Id;
                Input(*Light, Name, *Node);
            };
            SceneTexture(TEXT("SceneColor"), PPI_PostProcessInput0, -390);
            SceneTexture(TEXT("DiffuseColor"), PPI_DiffuseColor, -260);
            SceneTexture(TEXT("MaterialOcclusion"), PPI_MaterialAO, -130);
            SceneTexture(TEXT("WorldNormal"), PPI_WorldNormal, 0);
            SceneTexture(TEXT("ShadingModel"), PPI_ShadingModelID, 130);
            SceneTexture(TEXT("FirstPerson"), PPI_IsFirstPerson, 260);
            Input(*Light, TEXT("WorldCm"), *Add<UMaterialExpressionWorldPosition>(*Material, 390));

            int32 Y = 520;
            for (const auto& Name : {OriginParameter, AxesParameter, ControlParameter})
            {
                auto* Param = Add<UMaterialExpressionVectorParameter>(*Material, Y);
                Param->ParameterName = Name;
                Param->DefaultValue = FLinearColor::Transparent;
                Input(*Light, Name, *Param, 5);
                Y += 130;
            }

            auto* DataTexture = Add<UMaterialExpressionTextureObjectParameter>(*Material, Y);
            DataTexture->ParameterName = RecordsParameter;
            DataTexture->Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));
            if (!DataTexture->Texture) return false;
            DataTexture->SamplerType = SAMPLERTYPE_Color;
            Input(*Light, RecordsParameter, *DataTexture);
            auto* Loop = Add<UMaterialExpressionTextureObject>(*Material, Y + 130);
            Loop->Texture = &Caustic;
            Loop->SamplerType = SAMPLERTYPE_LinearColor;
            Input(*Light, TEXT("LongCaustic"), *Loop);
            Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Light);
            Material->PostEditChange();
            if (FApp::CanEverRender())
                if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
                {
                    Resource->FinishCompilation();
                    if (!Resource->GetCompileErrors().IsEmpty())
                    {
                        UE_LOG(LogTemp, Error, TEXT("Pool niche throw compilation: %s"),
                            *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                        return false;
                    }
                }
            return Save(*Package, *Material, bNew);
        }
    }

    bool Generate()
    {
        auto* Array = BakeCaustic();
        return Array && BakeMaterial(*Array);
    }
#endif
}
