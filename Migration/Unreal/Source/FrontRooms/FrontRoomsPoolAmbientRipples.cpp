#include "FrontRoomsPoolAmbientRipples.h"

#if WITH_EDITOR
#include "FrontRoomsPoolFlipbook.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Math/Float16Color.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"

namespace FrontRoomsPoolAmbientRipples
{
    namespace
    {
        constexpr int32 LutSize = 19;
        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/");
        const FName FingerprintKey(TEXT("FrontRooms.Ripple.Source"));
        struct FCascade
        {
            TSharedPtr<FJsonObject> Data;
            int32 Size, Slices, Columns;
            float Loop, Patch, Encoding, Variance, SubVariance, Loss;
        };

        FString StatsPath()
        {
            return FPaths::Combine(FPaths::ProjectDir(), TEXT("../../Assets/Resources/Rendering/Water/FR_Ripple_Stats.json"));
        }

        bool ReadStats(FCascade& Fine, FCascade& Long)
        {
            FString Text;
            TSharedPtr<FJsonObject> Root;
            if (!FFileHelper::LoadFileToString(Text, *StatsPath()) ||
                !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root) return false;
            const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
            if (!Root->TryGetArrayField(TEXT("cascades"), Rows)) return false;
            for (const auto& Entry : *Rows)
            {
                const TSharedPtr<FJsonObject>* Data = nullptr;
                if (!Entry->TryGetObject(Data)) return false;
                FString Name;
                if (!(*Data)->TryGetStringField(TEXT("name"), Name)) return false;
                if (Name != TEXT("Fine") && Name != TEXT("Long")) continue;
                auto& Row = Name == TEXT("Fine") ? Fine : Long;
                if (!(*Data)->TryGetNumberField(TEXT("size"), Row.Size) ||
                    !(*Data)->TryGetNumberField(TEXT("slices"), Row.Slices) ||
                    !(*Data)->TryGetNumberField(TEXT("cols"), Row.Columns) ||
                    !(*Data)->TryGetNumberField(TEXT("loop_s"), Row.Loop) ||
                    !(*Data)->TryGetNumberField(TEXT("patch_m"), Row.Patch) ||
                    !(*Data)->TryGetNumberField(TEXT("slope_enc_rad"), Row.Encoding) ||
                    !(*Data)->TryGetNumberField(TEXT("var_axis_rad2"), Row.Variance) ||
                    !(*Data)->TryGetNumberField(TEXT("var_sub_axis_rad2"), Row.SubVariance) ||
                    !(*Data)->TryGetNumberField(TEXT("interp_loss"), Row.Loss)) return false;
                if (Row.Size < 2 || !FMath::IsPowerOfTwo(Row.Size) || Row.Columns < 1 || Row.Slices < Row.Columns ||
                    Row.Slices % Row.Columns || Row.Patch <= 0.f || Row.Loop <= 0.f) return false;
                Row.Data = *Data;
            }
            return Fine.Data.IsValid() && Long.Data.IsValid();
        }

        template<class T>
        T* Load(const FString& Package)
        {
            return LoadObject<T>(nullptr, *(Package + TEXT(".") + FPackageName::GetShortName(Package)), nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        bool Save(UTexture& Asset, bool bNew, const FString& Fingerprint)
        {
            auto* Package = Asset.GetOutermost();
            Package->GetMetaData().SetValue(&Asset, FingerprintKey, *Fingerprint);
            if (bNew) FAssetRegistryModule::AssetCreated(&Asset);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(Package, &Asset, *Filename, Args);
        }

        bool MakeArray(const TCHAR* Band, const FCascade& Data)
        {
            const FString PackageName = FString(Folder) + TEXT("T_RouteRipple") + Band;
            const FString AtlasName = FString(TEXT("/Game/FrontRooms/UnityImported/Textures/Rendering/Water/FR_Ripple_")) + Band;
            auto* Atlas = Load<UTexture2D>(AtlasName);
            if (!Atlas || !Atlas->Source.IsValid()) return false;
            auto* Package = CreatePackage(*PackageName);
            auto* Array = Load<UTexture2DArray>(PackageName);
            const bool bNew = !Array;
            const FString Fingerprint = TEXT("BoxBC5/1/") + Atlas->Source.GetId().ToString(EGuidFormats::Digits);
            const int32 Mips = FMath::FloorLog2(Data.Size) + 1;
            if (Array && Fingerprint == Package->GetMetaData().GetValue(Array, FingerprintKey) &&
                Array->Source.GetNumSlices() == Data.Slices && Array->Source.GetSizeX() == Data.Size &&
                Array->Source.GetNumMips() == Mips && Array->CompressionSettings == TC_Normalmap && !Array->SRGB)
                return true;
            if (bNew) Array = NewObject<UTexture2DArray>(Package, *FPackageName::GetShortName(PackageName), RF_Public | RF_Standalone);
            Array->BlockOnAnyAsyncBuild();
            Array->PreEditChange(nullptr);
            Array->SourceTextures.Reset();
            Array->bSourceGeneratedFromSourceTexturesArray = false;
            // BC5 is used as two unsigned slope channels. The shader decodes both explicitly.
            Array->SRGB = false;
            Array->CompressionSettings = TC_Normalmap;
            Array->bFlipGreenChannel = false;
            Array->bNormalizeNormals = false;
            Array->MipGenSettings = TMGS_LeaveExistingMips;
            Array->LODGroup = TEXTUREGROUP_WorldNormalMap;
            Array->Filter = TF_Default;
            Array->AddressX = TA_Wrap;
            Array->AddressY = TA_Wrap;
            Array->AddressZ = TA_Clamp;
            Array->NeverStream = true;
            if (!FrontRoomsPoolFlipbook::CopyLevels(Array->Source, Atlas->Source, Data.Size, Data.Columns, Data.Slices))
            {
                UE_LOG(LogTemp, Error, TEXT("Ripple %s atlas has dimensions %lld x %lld format %d; expected %d x %d BGRA8."),
                    Band, Atlas->Source.GetSizeX(), Atlas->Source.GetSizeY(), int32(Atlas->Source.GetFormat()),
                    Data.Size * Data.Columns, Data.Size * Data.Slices / Data.Columns);
                return false;
            }
            Array->PostEditChange();
            Array->BlockOnAnyAsyncBuild();
            UE_LOG(LogTemp, Display, TEXT("Pool %s ripple: %d frames of %d x %d, %d independent box mips."), Band, Data.Slices, Data.Size, Data.Size, Mips);
            return Save(*Array, bNew, Fingerprint);
        }

        bool MakeLut(const FCascade& Fine, const FCascade& Long)
        {
            auto ReadMap = [](const FCascade& Row, const TCHAR* Name, TArray<float>& Values)
            {
                const TArray<TSharedPtr<FJsonValue>>* Items = nullptr;
                if (!Row.Data->TryGetArrayField(Name, Items) || Items->Num() != LutSize * LutSize) return false;
                Values.Reserve(Items->Num());
                for (const auto& Item : *Items)
                {
                    double Share = 0;
                    if (!Item->TryGetNumber(Share) || !(Share >= 0 && Share <= 1)) return false;
                    Values.Add(static_cast<float>(Share));
                }
                return true;
            };
            TArray<float> Maps[4];
            if (!ReadMap(Fine, TEXT("lut_major_flat"), Maps[0]) || !ReadMap(Fine, TEXT("lut_minor_flat"), Maps[1]) ||
                !ReadMap(Long, TEXT("lut_major_flat"), Maps[2]) || !ReadMap(Long, TEXT("lut_minor_flat"), Maps[3])) return false;

            TArray<FFloat16Color> Pixels;
            Pixels.SetNumUninitialized(LutSize * LutSize);
            for (int32 Minor = 0; Minor < LutSize; ++Minor)
            for (int32 Major = 0; Major < LutSize; ++Major)
            {
                const int32 Index = Major * LutSize + Minor;
                Pixels[Minor * LutSize + Major] = FFloat16Color(FLinearColor(
                    Maps[0][Index], Maps[1][Index], Maps[2][Index], Maps[3][Index]));
            }
            const auto* Bytes = reinterpret_cast<const uint8*>(Pixels.GetData());
            const FString Fingerprint = FMD5::HashBytes(Bytes, Pixels.Num() * sizeof(FFloat16Color));
            const FString Path = FString(Folder) + TEXT("T_RouteRippleFootprint");
            auto* Package = CreatePackage(*Path);
            auto* Lut = Load<UTexture2D>(Path);
            const bool bNew = !Lut;
            if (Lut && Fingerprint == Package->GetMetaData().GetValue(Lut, FingerprintKey) && Lut->Source.GetFormat() == TSF_RGBA16F)
                return true;
            if (bNew) Lut = NewObject<UTexture2D>(Package, *FPackageName::GetShortName(Path), RF_Public | RF_Standalone);
            Lut->PreEditChange(nullptr);
            Lut->Source.Init(LutSize, LutSize, 1, 1, TSF_RGBA16F, Bytes);
            Lut->SRGB = false;
            Lut->CompressionSettings = TC_HDR;
            Lut->CompressionNoAlpha = false;
            Lut->MipGenSettings = TMGS_NoMipmaps;
            Lut->Filter = TF_Bilinear;
            Lut->AddressX = TA_Clamp;
            Lut->AddressY = TA_Clamp;
            Lut->NeverStream = true;
            Lut->PostEditChange();
            Lut->BlockOnAnyAsyncBuild();
            return Save(*Lut, bNew, Fingerprint);
        }

        template<class T>
        T* Node(UMaterial& Material)
        {
            auto* Result = NewObject<T>(&Material);
            Result->Material = &Material;
            Material.GetExpressionCollection().AddExpression(Result);
            return Result;
        }

        UMaterialExpression* Texture(UMaterial& Material, UTexture& Source)
        {
            auto* Result = Node<UMaterialExpressionTextureObject>(Material);
            Result->Texture = &Source;
            Result->AutoSetSampleType();
            return Result;
        }

        UMaterialExpression* Values(UMaterial& Material, float X, float Y, float Z, float W)
        {
            auto* Result = Node<UMaterialExpressionConstant4Vector>(Material);
            Result->Constant = FLinearColor(X, Y, Z, W);
            return Result;
        }

        void Input(UMaterialExpressionCustom& Shader, FName Name, UMaterialExpression* Source, int32 Pin = 0)
        {
            auto& Entry = Shader.Inputs.AddDefaulted_GetRef();
            Entry.InputName = Name;
            Entry.Input.Connect(Pin, Source);
        }
    }

    bool Prepare()
    {
        FCascade Fine{}, Long{};
        if (ReadStats(Fine, Long) && MakeLut(Fine, Long) && MakeArray(TEXT("Fine"), Fine) && MakeArray(TEXT("Long"), Long))
            return true;
        UE_LOG(LogTemp, Error, TEXT("Cannot bake the desktop water ripple arrays or footprint statistics from the Unity export."));
        return false;
    }

    FString SourceFingerprint()
    {
        const auto Hash = FMD5Hash::HashFile(*StatsPath());
        return Hash.IsValid() ? LexToString(Hash) : FString();
    }

    UMaterialExpressionCustom* Build(UMaterial& Material, UMaterialExpression& PositionCm,
        UMaterialExpression& RippleClock, UMaterialExpression* Rings, bool bPlanarCovariance)
    {
        FCascade Fine{}, Long{};
        auto* FineArray = Load<UTexture2DArray>(FString(Folder) + TEXT("T_RouteRippleFine"));
        auto* LongArray = Load<UTexture2DArray>(FString(Folder) + TEXT("T_RouteRippleLong"));
        auto* Lut = Load<UTexture2D>(FString(Folder) + TEXT("T_RouteRippleFootprint"));
        if (!FineArray || !LongArray || !Lut || !ReadStats(Fine, Long)) return nullptr;

        auto* Shader = Node<UMaterialExpressionCustom>(Material);
        Shader->Description = TEXT("Pool desktop ripple slope and unresolved variance");
        Shader->OutputType = CMOT_Float3;
        Shader->Inputs.Reset();
        auto& Roughness = Shader->AdditionalOutputs.AddDefaulted_GetRef();
        Roughness.OutputName = TEXT("WaterRoughness");
        Roughness.OutputType = CMOT_Float1;
        if (bPlanarCovariance)
        {
            if (!Rings) return nullptr;
            auto& Covariance = Shader->AdditionalOutputs.AddDefaulted_GetRef();
            Covariance.OutputName = TEXT("WaterSlopeCovariance");
            Covariance.OutputType = CMOT_Float3;
            Input(*Shader, TEXT("RingCovariance"), Rings, 2);
        }
        auto& Slow = Shader->AdditionalOutputs.AddDefaulted_GetRef();
        Slow.OutputName = SlowNormalPin;
        Slow.OutputType = CMOT_Float3;
        Shader->RebuildOutputs();
        Input(*Shader, TEXT("PositionCm"), &PositionCm);
        Input(*Shader, TEXT("Clock"), &RippleClock);
        if (Rings)
        {
            Input(*Shader, TEXT("Rings"), Rings);
            Input(*Shader, TEXT("Agitation"), Rings, 1);
        }
        else
        {
            Input(*Shader, TEXT("Rings"), Values(Material, 0.f, 0.f, 0.f, 0.f));
            auto* ZeroAgitation = Node<UMaterialExpressionConstant>(Material);
            ZeroAgitation->R = 0.f;
            Input(*Shader, TEXT("Agitation"), ZeroAgitation);
        }
        Input(*Shader, TEXT("Fine"), Texture(Material, *FineArray));
        Input(*Shader, TEXT("Long"), Texture(Material, *LongArray));
        Input(*Shader, TEXT("Lut"), Texture(Material, *Lut));
        Input(*Shader, TEXT("FineGeometry"), Values(Material, Fine.Size, Fine.Patch, Fine.Slices, Fine.Loop));
        Input(*Shader, TEXT("LongGeometry"), Values(Material, Long.Size, Long.Patch, Long.Slices, Long.Loop));
        Input(*Shader, TEXT("FineStats"), Values(Material, Fine.Encoding, Fine.Variance, Fine.SubVariance, Fine.Loss));
        Input(*Shader, TEXT("LongStats"), Values(Material, Long.Encoding, Long.Variance, Long.SubVariance, Long.Loss));
        Shader->Code = TEXT(R"FR(
struct WaterRipple
{
    float2 Frames(Texture2DArray tex, SamplerState smp, float2 uv, float phase, float slices, out float blend)
    {
        float f = frac(phase) * slices;
        float s0 = min(floor(f), slices - 1);
        float s1 = s0 + 1 < slices ? s0 + 1 : 0;
        blend = frac(f);
        float2 dx = ddx(uv), dy = ddy(uv);
        float2 a = tex.SampleGrad(smp, float3(uv, s0), dx, dy).rg;
        float2 b = tex.SampleGrad(smp, float3(uv, s1), dx, dy).rg;
        return lerp(a, b, blend) * 2 - 1;
    }
    float2 Frame(Texture2DArray tex, SamplerState smp, float2 uv, float phase, float slices, float mip)
    {
        return tex.SampleLevel(smp, float3(uv, min(floor(frac(phase) * slices), slices - 1)), mip).rg * 2 - 1;
    }
    float2 Footprint(float2 p)
    {
        float2 dx = ddx(p), dy = ddy(p);
        float2 diag = dx * dx + dy * dy;
        float crossTerm = dx.x * dx.y + dy.x * dy.y;
        float halfTrace = .5 * (diag.x + diag.y);
        float disc = sqrt(max(halfTrace * halfTrace - (diag.x * diag.y - crossTerm * crossTerm), 0));
        return sqrt(max(float2(halfTrace + disc, halfTrace - disc), 0));
    }
    float4 Share(Texture2D table, SamplerState smp, float2 texels)
    {
        float2 grid = clamp(log2(max(texels, 1e-4)) * 2, 0, 18);
        return table.SampleLevel(smp, (grid + .5) / 19., 0) * saturate(texels).xyxy;
    }
    float Hash(float3 p)
    {
        p = frac(p * float3(.1031, .1030, .0973));
        p += dot(p, p.yzx + 33.33);
        return frac((p.x + p.y) * p.z);
    }
    float Patch(float2 p, float t)
    {
        float3 pos = float3(p / 3.2, t / 24.);
        float3 cell = floor(pos), f = frac(pos);
        f = f * f * (3 - 2 * f);
        float3 wrap = float3(60, 60, 256);
        float3 a = cell - wrap * floor(cell / wrap);
        float3 b = a + 1 - wrap * floor((a + 1) / wrap);
        float low = lerp(lerp(Hash(a), Hash(float3(b.x,a.y,a.z)), f.x),
                         lerp(Hash(float3(a.x,b.y,a.z)), Hash(float3(b.xy,a.z)), f.x), f.y);
        float high = lerp(lerp(Hash(float3(a.xy,b.z)), Hash(float3(b.x,a.y,b.z)), f.x),
                          lerp(Hash(float3(a.x,b.y,b.z)), Hash(b), f.x), f.y);
        return 2 * lerp(low, high, f.z) - 1;
    }
};
WaterRipple wave;
float2 p = LWCToFloat(PositionCm).yx * .01;
float t = Clock;
float2 uvA = p / FineGeometry.y;
float2 uvB = float2(.6*p.x - .8*p.y, .8*p.x + .6*p.y) * (.875 / FineGeometry.y) + float2(.37,.61);
float2 uvL = float2(.8*p.x - .6*p.y, .6*p.x + .8*p.y) / LongGeometry.y + float2(.19,.83);
float fA, fB, fL;
float2 a = wave.Frames(Fine, FineSampler, uvA, t / FineGeometry.w, FineGeometry.z, fA);
float2 b = wave.Frames(Fine, FineSampler, uvB, t * .8613 / FineGeometry.w + .5, FineGeometry.z, fB);
float2 l = wave.Frames(Long, LongSampler, uvL, t / LongGeometry.w, LongGeometry.z, fL);
float2 bWorld = float2(.6*b.x + .8*b.y, -.8*b.x + .6*b.y);
float2 lWorld = float2(.8*l.x + .6*l.y, -.6*l.x + .8*l.y);
float m = (1 + .25 * wave.Patch(p, fmod(t, 6144.))) * (1 + .8 * Agitation);
float2 slope = Rings.xy + m * ((a + bWorld) * (.70710678 * FineStats.x) + lWorld * LongStats.x);
float2 footprint = wave.Footprint(p);
float2 finePixels = footprint * (FineGeometry.x / FineGeometry.y);
float2 fa = wave.Share(Lut, LutSampler, finePixels).rg;
float2 fb = wave.Share(Lut, LutSampler, .875 * finePixels).rg;
float2 fl = wave.Share(Lut, LutSampler, footprint * (LongGeometry.x / LongGeometry.y)).ba;
float lossF = FineStats.w * FineStats.y * 2 * (fA * (1-fA) * (1-.5*(fa.x+fa.y))
    + fB * (1-fB) * (1-.5*(fb.x+fb.y)));
float lossL = LongStats.w * LongStats.y * 4 * fL * (1-fL) * (1-.5*(fl.x+fl.y));
float iso = FineStats.z + LongStats.z + lossF + lossL;
float2 variance = m * m * (.5 * FineStats.y * (fa + fb) + LongStats.y * fl + iso);
// Single Layer Water has one perceptual roughness. Preserve the trace of the source slope covariance.
float alphaSquared = .012 * .012 + max(0, variance.x + variance.y + Rings.z);
WaterRoughness = sqrt(sqrt(saturate(alphaSquared)));
// The same water without its quickest ripples, which swing more than ten times a second and are shorter than 3 cm. The eye sees what
// they bend only as a softness; followed exactly, they tear the edges of whatever lies below into shreds.
float slowMip = max(3, log2(max(finePixels.x, 1)));
float2 slowA = wave.Frame(Fine, FineSampler, uvA, t / FineGeometry.w, FineGeometry.z, slowMip);
float2 slowB = wave.Frame(Fine, FineSampler, uvB, t * .8613 / FineGeometry.w + .5, FineGeometry.z, slowMip);
slowB = float2(.6*slowB.x + .8*slowB.y, -.8*slowB.x + .6*slowB.y);
float2 slowSlope = Rings.xy + m * ((slowA + slowB) * (.70710678 * FineStats.x) + lWorld * LongStats.x);
SlowNormal = normalize(float3(-slowSlope.y, -slowSlope.x, 1));
return normalize(float3(-slope.y, -slope.x, 1));
)FR");
        if (bPlanarCovariance)
        {
            // Rotate the two unresolved variances through the footprint eigenbasis used by Unity.
            if (Shader->Code.ReplaceInline(TEXT("float2 Footprint(float2 p)"),
                TEXT("float2 Footprint(float2 p, out float2 Axis)")) != 1 ||
                Shader->Code.ReplaceInline(TEXT("return sqrt(max(float2(halfTrace + disc, halfTrace - disc), 0));"), TEXT(R"FR(
        float major = halfTrace + disc;
        float2 e = abs(crossTerm) > 1e-14 ? float2(crossTerm, major - diag.x) : (diag.x >= diag.y ? float2(1,0) : float2(0,1));
        Axis = e * rsqrt(max(dot(e,e), 1e-30));
        return sqrt(max(float2(major, halfTrace - disc), 0));
)FR")) != 1 ||
                Shader->Code.ReplaceInline(TEXT("float2 footprint = wave.Footprint(p);"),
                    TEXT("float2 MajorAxis;\nfloat2 footprint = wave.Footprint(p, MajorAxis);")) != 1 ||
                Shader->Code.ReplaceInline(TEXT("return normalize(float3(-slope.y, -slope.x, 1));"), TEXT(R"FR(
float2 square = MajorAxis * MajorAxis;
float mixed = MajorAxis.x * MajorAxis.y;
WaterSlopeCovariance = RingCovariance + variance.x * float3(square.x, square.y, mixed) +
    variance.y * float3(square.y, square.x, -mixed);
return normalize(float3(-slope.y, -slope.x, 1));
)FR")) != 1) return nullptr;
        }
        return Shader;
    }
}
#endif
