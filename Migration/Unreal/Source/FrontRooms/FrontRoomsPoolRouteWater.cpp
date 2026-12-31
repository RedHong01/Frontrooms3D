#include "FrontRoomsPoolRouteWater.h"

#include "Engine/Texture2D.h"
#include "Math/Float16Color.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TextureResource.h"
#include "UObject/UObjectGlobals.h"

#if WITH_EDITOR
#include "FrontRoomsPoolAmbientRipples.h"
#include "FrontRoomsPoolPlanarMaterialFrame.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSingleLayerWaterMaterialOutput.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsPoolRouteWater
{
    namespace
    {
        constexpr int32 RingSlots = 16;
        constexpr int32 RingRows = 6;
        constexpr int32 RingSheets = 12;
        const FName RingFrameParameter(TEXT("PoolRouteRingFrame"));
        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/");
        const TCHAR* SurfaceNames[] = {
            TEXT("M_RouteWaterLevel"), TEXT("M_RouteWaterClub"), TEXT("M_RouteWaterDark")
        };
        const TCHAR* PlanarNames[] = {
            TEXT("M_RouteWaterPlanarLevel"), TEXT("M_RouteWaterPlanarClub"), TEXT("M_RouteWaterPlanarDark")
        };
        const TCHAR* GrayboxNames[] = {
            TEXT("M_RouteWaterGrayboxLevel"), TEXT("M_RouteWaterGrayboxClub"), TEXT("M_RouteWaterGrayboxDark")
        };
        constexpr TCHAR CommonCausticName[] = TEXT("M_RouteWaterCaustics");
        constexpr TCHAR DarkCausticName[] = TEXT("M_RouteWaterCausticsDark");
        constexpr TCHAR GutterName[] = TEXT("M_RoutePoolGutter");

        // FrontRoomsStructuresWater: Scene 4 starts in Turquoise, overriding both ankle and basin bodies.
        constexpr float Scene4TurquoiseAbsorptionScale = 4.f;

        // WaterOf and the PoolLevel/PoolClub/PoolDark zone profiles.
        const FLook ZoneLooks[] = {
            {FLinearColor(.16f, .60f, .62f, .36f), .50f, 4.f},
            {FLinearColor(.30f, .68f, .70f, .22f), .35f, 1.f},
            {FLinearColor(.10f, .45f, .50f, .36f), .50f, 3.f}
        };

        uint8 ZoneIndex(EKind Kind)
        {
            const uint8 Index = static_cast<uint8>(Kind);
            return Index < UE_ARRAY_COUNT(ZoneLooks) ? Index : 0;
        }

        template<class T>
        T* LoadAsset(const TCHAR* AssetName)
        {
            const FString Path = FString::Printf(TEXT("%s%s.%s"), Folder, AssetName, AssetName);
            return LoadObject<T>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }
    }

    UMaterialInstanceDynamic* FRingFrame::Bind(UMaterialInterface& Base, UObject& Owner)
    {
        UMaterialInstanceDynamic* Surface = UMaterialInstanceDynamic::Create(&Base, &Owner);
        if (!Texture.IsValid()) Update({}, {}, 0.f);
        if (Surface && Texture.IsValid()) Surface->SetTextureParameterValue(RingFrameParameter, Texture.Get());
        return Surface;
    }

    bool FRingFrame::Update(TConstArrayView<FRingSlot> Rings, TConstArrayView<FRingSheet> Sheets, float ClockSeconds)
    {
        static_assert(sizeof(FVector4f) == sizeof(float) * 4);
        constexpr int32 Pitch = RingSlots * sizeof(FVector4f);
        TArray<FVector4f, TFixedAllocator<RingSlots * RingRows>> Data;
        Data.Init(FVector4f(0.f, 0.f, 0.f, 0.f), RingSlots * RingRows);
        const int32 RingCount = FMath::Min(Rings.Num(), RingSlots);
        for (int32 I = 0; I < RingCount; ++I)
        {
            Data[I] = Rings[I].CentreAgeVolume;
            Data[RingSlots + I] = Rings[I].RadiusSplashAgitation;
            Data[2 * RingSlots + I] = Rings[I].HeadingSeedBody;
        }
        const int32 SheetCount = FMath::Min(Sheets.Num(), RingSheets);
        for (int32 I = 0; I < SheetCount; ++I)
        {
            Data[3 * RingSlots + I] = Sheets[I].Bounds;
            Data[4 * RingSlots + I] = FVector4f(Sheets[I].SurfaceYMetres, static_cast<float>(Sheets[I].Body), 0.f, 0.f);
        }
        Data[5 * RingSlots] = FVector4f(static_cast<float>(RingCount), static_cast<float>(SheetCount),
            ClockSeconds, 1.f);
        if (!Texture.IsValid())
        {
            auto* Atlas = UTexture2D::CreateTransient(RingSlots, RingRows, PF_A32B32G32R32F);
            if (!Atlas) return false;
            Atlas->SRGB = false;
            Atlas->Filter = TF_Nearest;
            Atlas->AddressX = TA_Clamp;
            Atlas->AddressY = TA_Clamp;
            Atlas->NeverStream = true;
            Texture.Reset(Atlas);
        }

        // Keep the mip current so a render-resource rebuild preserves the frame and the existing MID bindings.
        constexpr int32 ByteCount = Pitch * RingRows;
        auto* Platform = Texture->GetPlatformData();
        if (!Platform || Platform->Mips.Num() != 1) return false;
        auto& Bulk = Platform->Mips[0].BulkData;
        if (Bulk.GetBulkDataSize() != ByteCount) return false;
        void* Mip = Bulk.Lock(LOCK_READ_WRITE);
        if (Mip) FMemory::Memcpy(Mip, Data.GetData(), ByteCount);
        Bulk.Unlock();
        if (!Mip) return false;

        const auto* Resource = Texture->GetResource();
        if (!Resource || !Resource->GetTexture2DResource())
        {
            Texture->UpdateResource();
            Resource = Texture->GetResource();
            return Resource && Resource->GetTexture2DResource();
        }
        if (Texture->IsCurrentlyVirtualTextured() || Texture->IsStreamable()) return false;
        auto* Upload = new uint8[ByteCount];
        FMemory::Memcpy(Upload, Data.GetData(), ByteCount);
        auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, RingSlots, RingRows);
        Texture->UpdateTextureRegions(0, 1, Region, Pitch, sizeof(FVector4f), Upload,
            [](uint8* Pixels, const FUpdateTextureRegion2D* Area)
            {
                delete[] Pixels;
                delete Area;
            });
        return true;
    }

    const FLook& Look(EKind Kind)
    {
        return ZoneLooks[ZoneIndex(Kind)];
    }

    UMaterialInterface* LoadSurface(EKind Kind, bool bGraybox)
    {
        return LoadAsset<UMaterialInterface>((bGraybox ? GrayboxNames : SurfaceNames)[ZoneIndex(Kind)]);
    }

    UMaterialInterface* LoadPlanarSurface(EKind Kind)
    {
        return LoadAsset<UMaterialInterface>(PlanarNames[ZoneIndex(Kind)]);
    }

    UMaterialInterface* LoadCeilingCaustics(EKind Kind)
    {
        return LoadAsset<UMaterialInterface>(Kind == EKind::Dark ? DarkCausticName : CommonCausticName);
    }

    UMaterialInterface* LoadGutter()
    {
        return LoadAsset<UMaterialInterface>(GutterName);
    }

#if WITH_EDITOR
    namespace
    {
        constexpr int32 TextureSize = 256;

        bool Save(UPackage& Package, UObject& Asset, const FString& PackageName, bool bNew)
        {
            if (bNew) FAssetRegistryModule::AssetCreated(&Asset);
            Package.MarkPackageDirty();
            FSavePackageArgs Arguments;
            Arguments.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(&Package, &Asset, *Filename, Arguments);
        }

        template<class T>
        T* Node(UMaterial& Material)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        UMaterialExpression* Constant(UMaterial& Material, float Value)
        {
            auto* ValueNode = Node<UMaterialExpressionConstant>(Material);
            ValueNode->R = Value;
            return ValueNode;
        }

        UMaterialExpression* Constant(UMaterial& Material, FLinearColor Value)
        {
            auto* ValueNode = Node<UMaterialExpressionConstant3Vector>(Material);
            ValueNode->Constant = Value;
            return ValueNode;
        }

        UMaterialExpression* Motion(UMaterial& Material, FName Parameter)
        {
            auto* Control = Node<UMaterialExpressionScalarParameter>(Material);
            Control->ParameterName = Parameter;
            Control->DefaultValue = 1.f;
            return Control;
        }

        UMaterialExpression* TextureNode(UMaterial& Material, UTexture2D& Texture)
        {
            auto* Sampler = Node<UMaterialExpressionTextureObject>(Material);
            Sampler->Texture = &Texture;
            Sampler->AutoSetSampleType();
            return Sampler;
        }

        UMaterialExpressionCustom* Shader(UMaterial& Material, const TCHAR* Description, const TCHAR* Code)
        {
            auto* Expression = Node<UMaterialExpressionCustom>(Material);
            Expression->Description = Description;
            Expression->OutputType = CMOT_Float3;
            Expression->Code = Code;
            return Expression;
        }

        void Input(UMaterialExpressionCustom& Shader, const TCHAR* Name, UMaterialExpression* Expression)
        {
            auto& Row = Shader.Inputs.AddDefaulted_GetRef();
            Row.InputName = FName(Name);
            Row.Input.Connect(0, Expression);
        }

        TArray<FColor> MakeGrayboxRipples()
        {
            struct FWave { FVector2f Frequency; float Amplitude; float Phase; };
            const FWave Waves[] = {
                {{3.f, 1.f}, .020f, .3f}, {{-2.f, 4.f}, .016f, 1.7f},
                {{5.f, -3.f}, .010f, 4.1f}, {{1.f, 7.f}, .006f, 2.2f}
            };
            const auto Pack = [](float Channel) { return static_cast<uint8>(Channel * 127.5f + 127.5f); };
            constexpr float Tau = static_cast<float>(UE_TWO_PI);
            TArray<FColor> Pixels;
            Pixels.SetNumUninitialized(TextureSize * TextureSize);
            for (int32 Y = 0; Y < TextureSize; ++Y)
            for (int32 X = 0; X < TextureSize; ++X)
            {
                const FVector2f UV(static_cast<float>(X) / TextureSize, static_cast<float>(Y) / TextureSize);
                FVector2f Gradient = FVector2f::ZeroVector;
                for (const FWave& Wave : Waves)
                {
                    const float Slope = FMath::Cos(Tau * FVector2f::DotProduct(Wave.Frequency, UV) + Wave.Phase)
                        * Wave.Amplitude * Tau;
                    Gradient += Wave.Frequency * Slope;
                }
                const FVector3f Normal = FVector3f(-Gradient.X, -Gradient.Y, 1.f).GetSafeNormal();
                Pixels[Y * TextureSize + X] = FColor(Pack(Normal.X), Pack(Normal.Y), Pack(Normal.Z));
            }
            return Pixels;
        }

        uint32 CellHash(int32 X, int32 Y)
        {
            uint32 Hash = (static_cast<uint32>(X) * 73856093u) ^ (static_cast<uint32>(Y) * 19349663u) ^ 0x9e3779b9u;
            Hash ^= Hash >> 16;
            Hash *= 0x7feb352du;
            Hash ^= Hash >> 15;
            Hash *= 0x846ca68bu;
            return Hash ^ (Hash >> 16);
        }

        TArray<FColor> MakeCaustics()
        {
            constexpr int32 Cells = 6;
            TArray<FVector2f, TInlineAllocator<Cells * Cells * 9>> Points;
            for (int32 Y = 0; Y < Cells; ++Y)
            for (int32 X = 0; X < Cells; ++X)
            {
                const uint32 Hash = CellHash(X + 11, Y + 7);
                const FVector2f Seed((X + .15f + .7f * ((Hash & 255u) / 255.f)) / Cells,
                    (Y + .15f + .7f * (((Hash >> 8) & 255u) / 255.f)) / Cells);
                for (int32 OffsetY = -1; OffsetY <= 1; ++OffsetY)
                    for (int32 OffsetX = -1; OffsetX <= 1; ++OffsetX)
                        Points.Emplace(Seed.X + OffsetX, Seed.Y + OffsetY);
            }

            TArray<FColor> Pixels;
            Pixels.SetNumUninitialized(TextureSize * TextureSize);
            for (int32 Y = 0; Y < TextureSize; ++Y)
            for (int32 X = 0; X < TextureSize; ++X)
            {
                const FVector2f UV((X + .5f) / TextureSize, (Y + .5f) / TextureSize);
                float First = 81.f, Second = 81.f;
                for (const FVector2f& Point : Points)
                {
                    const float DistanceSquared = (Point - UV).SizeSquared();
                    if (DistanceSquared < First) { Second = First; First = DistanceSquared; }
                    else if (DistanceSquared < Second) Second = DistanceSquared;
                }
                const float Edge = FMath::Clamp(1.f - (FMath::Sqrt(Second) - FMath::Sqrt(First)) * Cells * 3.2f, 0.f, 1.f);
                const uint8 Value = static_cast<uint8>(FMath::Pow(Edge, 3.f) * 255.f);
                Pixels[Y * TextureSize + X] = FColor(Value, Value, Value);
            }
            return Pixels;
        }

        UTexture2D* GenerateTexture(const TCHAR* AssetName, bool bSRGB, const TArray<FColor>& Pixels)
        {
            const FString PackageName = FString(Folder) + AssetName;
            auto* Package = CreatePackage(*PackageName);
            auto* Texture = LoadAsset<UTexture2D>(AssetName);
            const bool bNew = !Texture;
            if (bNew) Texture = NewObject<UTexture2D>(Package, FName(AssetName), RF_Public | RF_Standalone);
            Texture->PreEditChange(nullptr);
            Texture->Source.Init(TextureSize, TextureSize, 1, 1, TSF_BGRA8, reinterpret_cast<const uint8*>(Pixels.GetData()));
            Texture->SRGB = bSRGB;
            Texture->CompressionNone = true;
            Texture->MipGenSettings = TMGS_SimpleAverage;
            Texture->Filter = TF_Trilinear;
            Texture->AddressX = TA_Wrap;
            Texture->AddressY = TA_Wrap;
            Texture->PostEditChange();
            return Save(*Package, *Texture, PackageName, bNew) ? Texture : nullptr;
        }

        constexpr int32 RingLutSize = 256;
        constexpr float Gravity = 9.81f;
        constexpr float SigmaOverRho = .0728f / 998.f;

        // Dispersion table from FrontRoomsWaterRings.EnsureLut.
        struct FRingDispersion
        {
            static double Om(double K)
            {
                return FMath::Sqrt(Gravity * K + SigmaOverRho * K * K * K);
            }

            static double Om1(double K)
            {
                return (Gravity + 3. * SigmaOverRho * K * K) / (2. * Om(K));
            }

            static double Om2(double K)
            {
                const double O = Om(K), O1 = Om1(K);
                return 3. * SigmaOverRho * K / O - O1 * O1 / O;
            }

            static double Om3(double K)
            {
                const double O = Om(K), O1 = Om1(K), O2 = Om2(K);
                return 3. * SigmaOverRho / O - 3. * SigmaOverRho * K * O1 / (O * O) - 2. * O1 * O2 / O
                    + O1 * O1 * O1 / (O * O);
            }

            static double Branch(double Speed, double Midpoint, bool bGravity)
            {
                double Lo = bGravity ? .001 : Midpoint;
                double Hi = bGravity ? Midpoint : 1.e6;
                for (int32 Step = 0; Step < 100; ++Step)
                {
                    const double Mid = .5 * (Lo + Hi);
                    if ((Om1(Mid) > Speed) == bGravity) Lo = Mid;
                    else Hi = Mid;
                }
                return .5 * (Lo + Hi);
            }

            FRingDispersion()
            {
                double Lo = 10., Hi = 2000.;
                for (int32 Step = 0; Step < 100; ++Step)
                {
                    const double Mid = .5 * (Lo + Hi);
                    if (Om2(Mid) < 0.) Lo = Mid;
                    else Hi = Mid;
                }
                MinimumK = .5 * (Lo + Hi);
                Constants = FLinearColor(static_cast<float>(Om1(MinimumK)), static_cast<float>(MinimumK),
                    static_cast<float>(Om(MinimumK)), static_cast<float>(Om3(MinimumK)));
            }

            double MinimumK;
            FLinearColor Constants;
        };

        UTexture2D* GenerateRingTexture(const TCHAR* AssetName, int32 Width, int32 Height,
            const TArray<FFloat16Color>& Pixels, TextureFilter Filter)
        {
            const FString PackageName = FString(Folder) + AssetName;
            auto* Package = CreatePackage(*PackageName);
            auto* Texture = LoadAsset<UTexture2D>(AssetName);
            const bool bNew = !Texture;
            if (Texture && Texture->Source.IsValid() && Texture->Source.GetSizeX() == Width &&
                Texture->Source.GetSizeY() == Height && Texture->Source.GetNumBlocks() == 1 &&
                Texture->Source.GetNumSlices() == 1 && Texture->Source.GetNumLayers() == 1 &&
                Texture->Source.GetNumMips() == 1 && Texture->Source.GetFormat() == TSF_RGBA16F &&
                !Texture->SRGB && Texture->CompressionSettings == TC_HDR && !Texture->CompressionNone &&
                !Texture->CompressionNoAlpha && Texture->MipGenSettings == TMGS_NoMipmaps &&
                Texture->Filter == Filter && Texture->AddressX == TA_Clamp && Texture->AddressY == TA_Clamp &&
                Texture->NeverStream && !Texture->VirtualTextureStreaming && Texture->LODBias == 0 &&
                Texture->LODGroup == TEXTUREGROUP_World)
            {
                TArray64<uint8> Stored;
                if (Texture->Source.GetMipData(Stored, 0) && Stored.Num() == Pixels.Num() * sizeof(FFloat16Color) &&
                    FMemory::Memcmp(Stored.GetData(), Pixels.GetData(), Stored.Num()) == 0) return Texture;
            }
            if (bNew) Texture = NewObject<UTexture2D>(Package, FName(AssetName), RF_Public | RF_Standalone);
            Texture->BlockOnAnyAsyncBuild();
            Texture->PreEditChange(nullptr);
            Texture->Source.Init(Width, Height, 1, 1, TSF_RGBA16F, reinterpret_cast<const uint8*>(Pixels.GetData()));
            Texture->SRGB = false;
            Texture->CompressionSettings = TC_HDR;
            Texture->CompressionNone = false;
            Texture->CompressionNoAlpha = false;
            Texture->MipGenSettings = TMGS_NoMipmaps;
            Texture->Filter = Filter;
            Texture->AddressX = TA_Clamp;
            Texture->AddressY = TA_Clamp;
            Texture->NeverStream = true;
            Texture->VirtualTextureStreaming = false;
            Texture->LODBias = 0;
            Texture->LODGroup = TEXTUREGROUP_World;
            Texture->PostEditChange();
            return Save(*Package, *Texture, PackageName, bNew) ? Texture : nullptr;
        }

        UTexture2D* GenerateRingLut(const FRingDispersion& Dispersion)
        {
            TArray<FFloat16Color> Pixels;
            Pixels.Reserve(RingLutSize);
            Pixels.Emplace(FLinearColor(Dispersion.Constants.G, Dispersion.Constants.G, 0.f, 1.f));
            for (int32 I = 1; I < RingLutSize; ++I)
            {
                const double U = I / static_cast<double>(RingLutSize - 1);
                const double Speed = Dispersion.Constants.R + U * U * (1.f - Dispersion.Constants.R);
                const float Kg = static_cast<float>(FRingDispersion::Branch(Speed, Dispersion.MinimumK, true));
                const float Kc = static_cast<float>(FRingDispersion::Branch(Speed, Dispersion.MinimumK, false));
                Pixels.Emplace(FLinearColor(Kg, Kc, 0.f, 1.f));
            }
            return GenerateRingTexture(TEXT("T_RouteWaterRingLut"), RingLutSize, 1, Pixels, TF_Bilinear);
        }


        UMaterialExpressionCustom* BuildRing(UMaterial& Material, UMaterialExpression& Position,
            UMaterialExpression& Frame, UTexture2D& Lut, const FRingDispersion& Dispersion, bool bPlanarCovariance)
        {
            auto* Ring = Shader(Material, TEXT("Scene 4 player ring slopes and covariance"), TEXT(R"FRRING(
struct PoolRing
{
    float Airy(float x)
    {
        if (x >= 0.0) return 0.35503 * exp(-0.38797 * x - 0.54714 * x * sqrt(x));
        float p = -1.4868102e-03;
        p = p * x - 2.6653112e-02;
        p = p * x - 8.4315737e-02;
        p = p * x - 8.7972256e-03;
        p = p * x - 3.4445266e-02;
        p = p * x - 2.6576509e-01;
        return p * x + 3.5470350e-01;
    }
    float GroupSpeed(float k, float g, float sigma)
    {
        return (g + 3.0 * sigma * k * k) / (2.0 * sqrt(g * k + sigma * k * k * k));
    }
};
PoolRing Ring;
RingAgitation = 0.0;
float4 Counts = RingFrame.Load(int3(0, 5, 0));
int n = clamp((int)Counts.x, 0, 16);
if (n == 0) return 0.0;
float3 Metres = LWCToFloat(PositionCm).yzx * 0.01;
float2 xz = Metres.xz;

// FRRippleFootprint. Evaluate derivatives before the per-sheet branch.
float2 dx = ddx(xz), dy = ddy(xz);
float c00 = dx.x * dx.x + dy.x * dy.x;
float c11 = dx.y * dx.y + dy.y * dy.y;
float c01 = dx.x * dx.y + dy.x * dy.y;
float h = 0.5 * (c00 + c11);
float disc = sqrt(max(h * h - (c00 * c11 - c01 * c01), 0.0));
float l1 = h + disc, l2 = max(h - disc, 0.0);
float2 e = abs(c01) > 1e-14 ? float2(c01, l1 - c00) : (c00 >= c11 ? float2(1,0) : float2(0,1));
float2 axis = e * rsqrt(max(dot(e,e), 1e-30));
bool registered = false;
[loop] for (int i = 0; i < clamp((int)Counts.y, 0, 12); ++i)
{
    float4 rect = RingFrame.Load(int3(i, 3, 0));
    float y = RingFrame.Load(int3(i, 4, 0)).x;
    if (abs(Metres.y - y) <= 0.005 && all(xz >= rect.xy) && all(xz <= rect.zw))
    {
        registered = true;
        break;
    }
}
if (!registered) return 0.0;

// FrontRoomsWaterRipples.FRRingsAdd (Scene 4 U1, round source and no current).
float cg = Dispersion.x, km = Dispersion.y, omm = Dispersion.z, om3 = Dispersion.w;
float gr = Fluid.x, sr = Fluid.y, nu = Fluid.z, ifade = Fluid.w;
float2 slope = 0.0;
float varianceTrace = 0.0;
float height = 0.0;
[loop] for (int i = 0; i < n; ++i)
{
    float4 r0 = RingFrame.Load(int3(i, 0, 0));
    float4 r1 = RingFrame.Load(int3(i, 1, 0));
    float2 d = xz - r0.xy;
    float r = max(length(d), 1e-3);
    float t = max(r0.z, 1e-3);
    float2 dir = d / r;
    float pr = r1.x + 0.05 * t + 0.03;
    if (r1.w > 0.0 && r < 4.0 * pr)
        RingAgitation += r1.w * exp(-0.5 * r * r / (pr * pr)) * exp(-t / 1.5);
    float kc = 2.5 / max(r1.y, 1e-3), kg = 0.5 / max(r1.x, 1e-3);
    float vf = max(Ring.GroupSpeed(kc, gr, sr), Ring.GroupSpeed(kg, gr, sr));
    if (r0.w <= 0.0 || r > min(vf, 1.0) * t + 3.0 * r1.x + 0.05) continue;
    float sc = pow(2.0 / (t * om3), 1.0 / 3.0);
    float X = -(r - cg * t) * sc;
    if (X > 6.0) continue;
    float ca = dot(axis, dir), cp = axis.x * dir.y - axis.y * dir.x;
    float lr2 = l1 * ca * ca + l2 * cp * cp;
    float vol = r0.w / (2.0 * 3.14159265);
    float eta = 0.0, dr = 0.0, vr = 0.0;
    float bw = saturate((X + 2.5) / 0.7);
    if (bw > 0.0)
    {
        float F = vol * ((1.0 - r1.z) * exp(-0.5 * km * km * r1.x * r1.x) + r1.z * exp(-0.5 * km * km * r1.y * r1.y));
        float A = F * sqrt(2.0 * 3.14159265 * km / r) * sc * Ring.Airy(X) * exp(-(2.0 * nu * km * km + ifade) * t) * bw;
        float ph = km * r - omm * t - 0.25 * 3.14159265;
        float H = exp(-km * km * lr2 / 24.0);
        float sn, cs;
        sincos(ph, sn, cs);
        eta += A * cs;
        dr += -A * km * sn * H;
        vr += 0.5 * A * A * km * km * (1.0 - H * H);
    }
    if (bw < 1.0 && r > cg * t)
    {
        float u = sqrt(saturate((r / t - cg) / (1.0 - cg)));
        float2 kk = RingLut.SampleLevel(RingLutSampler, float2((u * 255.0 + 0.5) / 256.0, 0.5), 0).rg;
        [unroll] for (int b = 0; b < 2; b++)
        {
            float k = b == 0 ? kk.x : kk.y;
            float om = sqrt(gr * k + sr * k * k * k);
            float om1 = (gr + 3.0 * sr * k * k) / (2.0 * om);
            float om2 = abs(3.0 * sr * k / om - om1 * om1 / om);
            float F = vol * ((1.0 - r1.z) * exp(-0.5 * k * k * r1.x * r1.x) + r1.z * exp(-0.5 * k * k * r1.y * r1.y));
            float A = F * sqrt(k / (r * t * max(om2, 1e-7))) * exp(-(2.0 * nu * k * k + ifade) * t) * (1.0 - bw);
            float ph = k * r - om * t - (b == 0 ? 0.0 : 0.5 * 3.14159265);
            float H = exp(-k * k * lr2 / 24.0);
            float sn, cs;
            sincos(ph, sn, cs);
            eta += A * cs;
            dr += -A * k * sn * H;
            vr += 0.5 * A * A * k * k * (1.0 - H * H);
        }
    }
    slope += dr * dir;
    varianceTrace += vr * dot(dir, dir);
    height += eta;
}
return float4(slope, varianceTrace, height);
)FRRING"));
            Ring->OutputType = CMOT_Float4;
            auto& Agitation = Ring->AdditionalOutputs.AddDefaulted_GetRef();
            Agitation.OutputName = TEXT("RingAgitation");
            Agitation.OutputType = CMOT_Float1;
            if (bPlanarCovariance)
            {
                auto& Covariance = Ring->AdditionalOutputs.AddDefaulted_GetRef();
                Covariance.OutputName = TEXT("RingSlopeCovariance");
                Covariance.OutputType = CMOT_Float3;
                if (Ring->Code.ReplaceInline(TEXT("RingAgitation = 0.0;"),
                    TEXT("RingAgitation = 0.0;\nRingSlopeCovariance = 0.0;")) != 1 ||
                    Ring->Code.ReplaceInline(TEXT("varianceTrace += vr * dot(dir, dir);"), TEXT(R"FR(
    varianceTrace += vr * dot(dir, dir);
    RingSlopeCovariance += vr * float3(dir.x * dir.x, dir.y * dir.y, dir.x * dir.y);
)FR")) != 1) return nullptr;
            }
            Ring->RebuildOutputs();
            const auto Supply = [&](const TCHAR* Name, FLinearColor Color)
            {
                auto* Value = Node<UMaterialExpressionConstant4Vector>(Material);
                Value->Constant = Color;
                Input(*Ring, Name, Value);
            };
            Input(*Ring, TEXT("PositionCm"), &Position);
            Input(*Ring, TEXT("RingFrame"), &Frame);
            Input(*Ring, TEXT("RingLut"), TextureNode(Material, Lut));
            Supply(TEXT("Dispersion"), Dispersion.Constants);
            Supply(TEXT("Fluid"), FLinearColor(Gravity, SigmaOverRho, 3.e-6f, 1.f / 3.f));
            return Ring;
        }

        bool Surface(UMaterial& Material, float AbsorptionScale, UTexture2D& BlankFrame, UTexture2D& Lut,
            const FRingDispersion& Dispersion, bool bPlanar = false)
        {
            Material.BlendMode = BLEND_Opaque;
            Material.bTangentSpaceNormal = false;
            Material.SetShadingModel(MSM_SingleLayerWater);

            auto* Position = Node<UMaterialExpressionWorldPosition>(Material);
            auto* Frame = Node<UMaterialExpressionTextureObjectParameter>(Material);
            Frame->ParameterName = RingFrameParameter;
            Frame->Texture = &BlankFrame;
            Frame->AutoSetSampleType();

            auto* Clock = Shader(Material, TEXT("Scene 4 water clock"), TEXT(R"FR(
float4 state = RingFrame.Load(int3(0, 5, 0));
return (state.w > 0.5 ? state.z : Time) * Motion;
)FR"));
            Clock->OutputType = CMOT_Float1;
            Input(*Clock, TEXT("RingFrame"), Frame);
            Input(*Clock, TEXT("Time"), Node<UMaterialExpressionTime>(Material));
            Input(*Clock, TEXT("Motion"), Motion(Material, RippleMotionParameter));
            auto* Ring = BuildRing(Material, *Position, *Frame, Lut, Dispersion, bPlanar);
            if (!Ring) return false;
            auto* Ambient = FrontRoomsPoolAmbientRipples::Build(Material, *Position, *Clock, Ring, bPlanar);
            if (!Ambient) return false;

            auto& Graph = *Material.GetEditorOnlyData();
            Graph.BaseColor.Connect(0, Constant(Material, FLinearColor::Black));
            Graph.Normal.Connect(0, Ambient);
            Graph.Roughness.Connect(1, Ambient);
            Graph.Specular.Connect(0, Constant(Material, .255f));
            Graph.Opacity.Connect(0, Constant(Material, .012f));
            BendBelow(Material, *Ambient);
            auto* Optical = Node<UMaterialExpressionSingleLayerWaterMaterialOutput>(Material);
            // Unity's absorption is per metre. UE integrates through actual scene depth in centimetres.
            const FLinearColor PerCentimetre(.0029f, .00048f, .00006f);
            Optical->AbsorptionCoefficients.Connect(0, Constant(Material, PerCentimetre * AbsorptionScale));
            Optical->ScatteringCoefficients.Connect(0, Constant(Material, FLinearColor::Black));
            Optical->PhaseG.Connect(0, Constant(Material, 0.f));
            Optical->ColorScaleBehindWater.Connect(0, Constant(Material, FLinearColor::White));
            if (bPlanar) FrontRoomsPoolPlanarMaterial::AddWaterGraph(Material, *Position, *Ambient, BlankFrame);
            return true;
        }

        void GrayboxSurface(UMaterial& Material, const FLook& Zone, UTexture2D& Ripples)
        {
            Material.BlendMode = BLEND_AlphaComposite;
            Material.TranslucencyPass = MTP_BeforeDOF;
            Material.TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
            Material.bTangentSpaceNormal = true;
            Material.SetShadingModel(MSM_DefaultLit);
            auto* Normal = Shader(Material, TEXT("Structures 2 m graybox ripple"), TEXT(R"FR(
float2 uv = MetresUV * 0.5;
#if RAYHITGROUPSHADER
float2 ripples = Texture2DSampleLevel(Ripple, RippleSampler, uv, 0.0).rg;
#else
float2 ripples = Texture2DSample(Ripple, RippleSampler, uv).rg;
#endif
float2 slope = (ripples * 2.0 - 1.0) * Bump;
return normalize(float3(slope, sqrt(1.0 - saturate(dot(slope, slope)))));
)FR"));
            Input(*Normal, TEXT("Ripple"), TextureNode(Material, Ripples));
            Input(*Normal, TEXT("MetresUV"), Node<UMaterialExpressionTextureCoordinate>(Material));
            Input(*Normal, TEXT("Bump"), Constant(Material, Zone.GrayboxBump));

            auto& Graph = *Material.GetEditorOnlyData();
            Graph.BaseColor.Connect(0, Constant(Material, Zone.GrayboxTint * Zone.GrayboxTint.A));
            Graph.Opacity.Connect(0, Constant(Material, Zone.GrayboxTint.A));
            Graph.Roughness.Connect(0, Constant(Material, .05f));
            Graph.Normal.Connect(0, Normal);
        }

        void CeilingCaustics(UMaterial& Material, bool bDark, UTexture2D& Network)
        {
            Material.BlendMode = BLEND_Additive;
            Material.TranslucencyPass = MTP_BeforeDOF;
            Material.SetShadingModel(MSM_Unlit);
            auto* Web = Shader(Material, TEXT("Structures graybox ceiling caustic net"), TEXT(R"FR(
float2 uv = MetresUV / 2.4 + Drift.xy * (Clock * Motion);
#if RAYHITGROUPSHADER
return Texture2DSampleLevel(Network, NetworkSampler, uv, 0.0).r * Tint;
#else
return Texture2DSample(Network, NetworkSampler, uv).r * Tint;
#endif
)FR"));
            Input(*Web, TEXT("Network"), TextureNode(Material, Network));
            Input(*Web, TEXT("MetresUV"), Node<UMaterialExpressionTextureCoordinate>(Material));
            Input(*Web, TEXT("Clock"), Node<UMaterialExpressionTime>(Material));
            Input(*Web, TEXT("Motion"), Motion(Material, CausticMotionParameter));
            Input(*Web, TEXT("Drift"), Constant(Material, bDark ? FLinearColor(-.017f, .011f, 0.f)
                                                               : FLinearColor(.021f, .013f, 0.f)));
            Input(*Web, TEXT("Tint"), Constant(Material, FLinearColor(.32f, .50f, .50f) * (bDark ? 1.f : .6f)));
            auto& Graph = *Material.GetEditorOnlyData();
            Graph.EmissiveColor.Connect(0, Web);
            Graph.Opacity.Connect(0, Constant(Material, 1.f));
        }

        void Gutter(UMaterial& Material)
        {
            Material.BlendMode = BLEND_Opaque;
            Material.SetShadingModel(MSM_DefaultLit);
            auto& Graph = *Material.GetEditorOnlyData();
            Graph.BaseColor.Connect(0, Constant(Material, FLinearColor(.10f, .12f, .13f)));
            Graph.Roughness.Connect(0, Constant(Material, .8f));
        }

        bool GenerateMaterial(const TCHAR* AssetName, TFunctionRef<bool(UMaterial&)> Build)
        {
            const FString PackageName = FString(Folder) + AssetName;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = LoadAsset<UMaterial>(AssetName);
            const bool bNew = !Material;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(AssetName), RF_Public | RF_Standalone | RF_Transactional);
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->MaterialDomain = MD_Surface;
            Material->TwoSided = false;
            if (!Build(*Material)) return false;
            Material->PostEditChange();
            if (FApp::CanEverRender())
                if (auto* Resource = Material->GetMaterialResource(SP_PCD3D_SM6))
                {
                    Resource->FinishCompilation();
                    if (!Resource->GetCompileErrors().IsEmpty())
                    {
                        UE_LOG(LogTemp, Error, TEXT("Pool water material %s: %s"),
                            AssetName, *FString::Join(Resource->GetCompileErrors(), TEXT(" | ")));
                        return false;
                    }
                }
            const bool bSaved = Save(*Package, *Material, PackageName, bNew);
            UE_LOG(LogTemp, Display, TEXT("Pool water material %s: %s"), AssetName, bSaved ? TEXT("saved") : TEXT("failed"));
            return bSaved;
        }

        bool BakeAuxiliaryMaterials(UTexture2D& GrayboxRipples, UTexture2D& CausticNet)
        {
            bool bOK = true;
            for (uint8 Index = 0; Index < UE_ARRAY_COUNT(ZoneLooks); ++Index)
            {
                bOK &= GenerateMaterial(GrayboxNames[Index], [&](UMaterial& Water)
                {
                    GrayboxSurface(Water, ZoneLooks[Index], GrayboxRipples);
                    return true;
                });
            }
            bOK &= GenerateMaterial(CommonCausticName, [&](UMaterial& Caustic)
            {
                CeilingCaustics(Caustic, false, CausticNet);
                return true;
            });
            bOK &= GenerateMaterial(DarkCausticName, [&](UMaterial& Caustic)
            {
                CeilingCaustics(Caustic, true, CausticNet);
                return true;
            });
            return bOK;
        }
    }

    bool GenerateAuxiliaryMaterials()
    {
        auto* GrayboxRipples = LoadAsset<UTexture2D>(TEXT("T_RouteWaterGrayboxNormal"));
        auto* CausticNet = LoadAsset<UTexture2D>(TEXT("T_RouteWaterCausticNet"));
        if (!GrayboxRipples || !CausticNet)
        {
            UE_LOG(LogTemp, Error, TEXT("Bake the pool water source textures before generating the auxiliary materials."));
            return false;
        }
        return BakeAuxiliaryMaterials(*GrayboxRipples, *CausticNet);
    }

    void BendBelow(UMaterial& Material, UMaterialExpressionCustom& Ripples)
    {
        auto* Bend = Shader(Material, TEXT("Refraction through the ripples"), TEXT("return FRWaterBend(Parameters, Rippled);"));
        Bend->OutputType = CMOT_Float2;
        auto& Rippled = Bend->Inputs.AddDefaulted_GetRef();
        Rippled.InputName = TEXT("Rippled");
        Rippled.Input.Connect(1 + Ripples.AdditionalOutputs.IndexOfByPredicate([](const FCustomOutput& Entry)
            { return Entry.OutputName == FrontRoomsPoolAmbientRipples::SlowNormalPin; }), &Ripples);
        Bend->IncludeFilePaths.Add(TEXT("/Project/FrontRoomsWaterBend.ush"));
        Material.RefractionMethod = RM_2DOffset;
        Material.GetEditorOnlyData()->Refraction.Connect(0, Bend);
    }

    bool GeneratePlanar()
    {
        auto* Blank = LoadAsset<UTexture2D>(TEXT("T_RouteWaterRingFrame"));
        auto* Lut = LoadAsset<UTexture2D>(TEXT("T_RouteWaterRingLut"));
        if (!Blank || !Lut || !FrontRoomsPoolAmbientRipples::Prepare()) return false;
        const FRingDispersion Dispersion;
        bool bSuccess = true;
        for (const TCHAR* AssetName : PlanarNames)
            bSuccess &= GenerateMaterial(AssetName, [&](UMaterial& Water)
            {
                return Surface(Water, Scene4TurquoiseAbsorptionScale, *Blank, *Lut, Dispersion, true);
            });
        return bSuccess;
    }

    bool GenerateSurfaces()
    {
        auto* Blank = LoadAsset<UTexture2D>(TEXT("T_RouteWaterRingFrame"));
        auto* Lut = LoadAsset<UTexture2D>(TEXT("T_RouteWaterRingLut"));
        if (!Blank || !Lut || !FrontRoomsPoolAmbientRipples::Prepare()) return false;
        const FRingDispersion Dispersion;
        bool bSuccess = true;
        for (const TCHAR* AssetName : SurfaceNames)
            bSuccess &= GenerateMaterial(AssetName, [&](UMaterial& Water)
            {
                return Surface(Water, Scene4TurquoiseAbsorptionScale, *Blank, *Lut, Dispersion);
            });
        return GeneratePlanar() && bSuccess;
    }

    bool Generate()
    {
        const FRingDispersion Dispersion;
        TArray<FFloat16Color> EmptyFrame;
        EmptyFrame.Init(FFloat16Color(FLinearColor::Transparent), RingSlots * RingRows);
        auto* BlankFrame = GenerateRingTexture(TEXT("T_RouteWaterRingFrame"), RingSlots, RingRows, EmptyFrame, TF_Nearest);
        auto* Lut = GenerateRingLut(Dispersion);
        if (!BlankFrame || !Lut || !FrontRoomsPoolAmbientRipples::Prepare())
        {
            UE_LOG(LogTemp, Error, TEXT("Pool water could not prepare its ring and ambient textures."));
            return false;
        }

        auto* GrayboxRipples = GenerateTexture(TEXT("T_RouteWaterGrayboxNormal"), false, MakeGrayboxRipples());
        auto* CausticNet = GenerateTexture(TEXT("T_RouteWaterCausticNet"), true, MakeCaustics());
        if (!GrayboxRipples || !CausticNet) return false;

        bool bOK = true;
        for (uint8 Index = 0; Index < UE_ARRAY_COUNT(ZoneLooks); ++Index)
        {
            bOK &= GenerateMaterial(SurfaceNames[Index], [&](UMaterial& Water)
            {
                return Surface(Water, Scene4TurquoiseAbsorptionScale, *BlankFrame, *Lut, Dispersion);
            });
        }
        bOK &= BakeAuxiliaryMaterials(*GrayboxRipples, *CausticNet);
        bOK &= GenerateMaterial(GutterName, [](UMaterial& Material) { Gutter(Material); return true; });
        return bOK;
    }
#endif
}
