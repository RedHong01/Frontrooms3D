#include "FrontRoomsPoolReflectionCommandlet.h"
#include "FrontRoomsAuthoredReflection.h"

#if WITH_EDITOR
#include "FrontRoomsSP3LocalProbeBake.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureCube.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "UObject/MetaData.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "../../../UnrealCore/FrontRoomsPoolReflection.hpp"

namespace
{
    using namespace frontrooms::migration::poolReflection;

    constexpr TCHAR SourceFolder[] = TEXT("/Game/FrontRooms/UnityImported/Textures/Rendering/Reflections/");
    constexpr TCHAR CubeFolder[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/Reflections/");
    constexpr TCHAR StructuresCubeFolder[] = TEXT("/Game/FrontRooms/Structures/SP3/Reflections/");
    constexpr TCHAR SourceIdKey[] = TEXT("FrontRoomsPoolProbeSource");
    constexpr int32 FaceSize = 256;
    constexpr TCHAR FarShoreFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/RunFarShore/");

    struct FProbe
    {
        const TCHAR* Source;
        const TCHAR* Destination;
    };

    constexpr FProbe Probes[] = {
        {TEXT("Refl_PoolLevel"), TEXT("T_RouteProbe_Level")},
        {TEXT("Refl_Pool"), TEXT("T_RouteProbe_Club")},
        {TEXT("Refl_PoolDead"), TEXT("T_RouteProbe_Dark")}
    };

    constexpr FProbe StructuresProbes[] = {
        {TEXT("Refl_Level0"), TEXT("T_SP3Probe_Level0")},
        {TEXT("Refl_Tall"), TEXT("T_SP3Probe_Tall")}
    };

    constexpr FProbe FarShoreProbes[] = {
        {TEXT("Refl_Level0"), TEXT("T_FarShore_Level0")},
        {TEXT("Refl_DeadLamp"), TEXT("T_FarShore_DeadLamp")}
    };

    bool BakeCube(const FProbe& Probe, const TCHAR* DestinationFolder)
    {
        const FString SourcePath = FString(SourceFolder) + Probe.Source + TEXT(".") + Probe.Source;
        auto* Strip = LoadObject<UTexture2D>(nullptr, *SourcePath);
        if (!Strip)
        {
            UE_LOG(LogTemp, Error, TEXT("Pool probe source is missing: %s"), *SourcePath);
            return false;
        }

        const ETextureSourceFormat Format = Strip->Source.GetFormat();
        if (Strip->Source.GetSizeX() != FaceSize * CubeFaces || Strip->Source.GetSizeY() != FaceSize ||
            Strip->Source.GetNumSlices() != 1 || Strip->SRGB ||
            (Format != TSF_RGBA16F && Format != TSF_RGBA32F))
        {
            UE_LOG(LogTemp, Error, TEXT("Pool probe %s is not the original linear 1536x256 HDR source"), Probe.Source);
            return false;
        }
        const FString Fingerprint = TEXT("UnityStripToUnreal/1/") + Strip->Source.GetId().ToString(EGuidFormats::Digits);
        const FString PackageName = FString(DestinationFolder) + Probe.Destination;
        const FString AssetPath = PackageName + TEXT(".") + Probe.Destination;
        auto* Cube = LoadObject<UTextureCube>(nullptr, *AssetPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
        if (Cube && Fingerprint == Cube->GetPackage()->GetMetaData().GetValue(Cube, SourceIdKey) &&
            Cube->Source.GetSizeX() == FaceSize && Cube->Source.GetSizeY() == FaceSize &&
            Cube->Source.GetNumSlices() == CubeFaces && Cube->Source.GetFormat() == Format && !Cube->SRGB)
        {
            UE_LOG(LogTemp, Display, TEXT("Pool probe %s retains its oriented HDR source"), *AssetPath);
            return true;
        }

        TArray64<uint8> StripPixels;
        const int64 TexelBytes = FTextureSource::GetBytesPerPixel(Format);
        const int64 ExpectedBytes = TexelBytes * FaceSize * FaceSize * CubeFaces;
        if (!Strip->Source.GetMipData(StripPixels, 0) || StripPixels.Num() != ExpectedBytes)
        {
            UE_LOG(LogTemp, Error, TEXT("Pool probe %s has no intact mip-zero source pixels"), Probe.Source);
            return false;
        }
        TArray64<uint8> CubePixels;
        CubePixels.SetNumUninitialized(ExpectedBytes);
        for (int32 Face = 0; Face < CubeFaces; ++Face)
        for (int32 Row = 0; Row < FaceSize; ++Row)
        for (int32 Column = 0; Column < FaceSize; ++Column)
        {
            const auto From = UnityStripTexel(Face, Column, Row, FaceSize);
            const int64 SourceIndex = (From.row * CubeFaces + From.face) * FaceSize + From.column;
            const int64 CubeIndex = (Face * FaceSize + Row) * FaceSize + Column;
            FMemory::Memcpy(CubePixels.GetData() + CubeIndex * TexelBytes,
                StripPixels.GetData() + SourceIndex * TexelBytes, TexelBytes);
        }

        const bool bNew = Cube == nullptr;
        UPackage* Package = CreatePackage(*PackageName);
        if (bNew) Cube = NewObject<UTextureCube>(Package, FName(Probe.Destination), RF_Public | RF_Standalone);
        if (!Cube) return false;
        Cube->PreEditChange(nullptr);
        Cube->Source.Init(FaceSize, FaceSize, CubeFaces, 1, Format, CubePixels.GetData());
        Cube->SRGB = false;
        Cube->CompressionSettings = Format == TSF_RGBA16F ? TC_HDR : TC_HDR_F32;
        Cube->LODGroup = TEXTUREGROUP_World;
        // Preserve authored mip zero. The receiving reflection pass may filter the environment independently.
        Cube->MipGenSettings = TMGS_SimpleAverage;
        Cube->PostEditChange();
        if (bNew) FAssetRegistryModule::AssetCreated(Cube);
        Package->GetMetaData().SetValue(Cube, SourceIdKey, *Fingerprint);
        Package->MarkPackageDirty();
        const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        if (!UPackage::SavePackage(Package, Cube, *Filename, Args)) return false;

        UE_LOG(LogTemp, Display, TEXT("Pool probe baked %s from %s, six original linear faces at %dx%d"),
            *AssetPath, Probe.Source, FaceSize, FaceSize);
        return true;
    }
}
#endif

UFrontRoomsPoolReflectionCommandlet::UFrontRoomsPoolReflectionCommandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UFrontRoomsPoolReflectionCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    if (FParse::Param(*Params,TEXT("RunFarShoreProbesOnly")))
    {
        for (const auto& Probe : FarShoreProbes)
            if (!BakeCube(Probe,FarShoreFolder)) return 1;
        const FString Object=FString(FarShoreFolder)+TEXT("T_FarShore_Level0.T_FarShore_Level0");
        auto* Default=LoadObject<UTextureCube>(nullptr,*Object);
        return Default && FrontRoomsAuthoredReflection::Generate(*Default)?0:1;
    }
    const bool bLocalProbeArrays=FParse::Param(*Params,TEXT("StructuresLocalProbeArraysOnly"));
    FString LocalManifest;
    if (FParse::Value(*Params, TEXT("StructuresLocalProbesManifest="), LocalManifest))
    {
        FString Error;
        if (!FrontRoomsSP3LocalProbeBake::Bake(LocalManifest, Error, bLocalProbeArrays))
        {
            UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
            return 1;
        }
        return 0;
    }
    if (bLocalProbeArrays)
    {
        UE_LOG(LogTemp, Error, TEXT("-StructuresLocalProbeArraysOnly requires -StructuresLocalProbesManifest=<file>."));
        return 1;
    }
    const bool bStructures = FParse::Param(*Params, TEXT("StructuresProbesOnly"));
    const TConstArrayView<FProbe> Set = bStructures ? MakeArrayView(StructuresProbes) : MakeArrayView(Probes);
    const TCHAR* DestinationFolder = bStructures ? StructuresCubeFolder : CubeFolder;
    for (const auto& Probe : Set)
        if (!BakeCube(Probe, DestinationFolder)) return 1;
    return 0;
#else
    return 1;
#endif
}

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolReflectionImportTest, "FrontRooms.Pool.ReflectionProbeImport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
bool VerifyProbeSources(FAutomationTestBase& Test, TConstArrayView<FProbe> Set, const TCHAR* DestinationFolder)
{
    for (const auto& Probe : Set)
    {
        const FString Input = FString(SourceFolder) + Probe.Source + TEXT(".") + Probe.Source;
        const FString Result = FString(DestinationFolder) + Probe.Destination + TEXT(".") + Probe.Destination;
        auto* Strip = LoadObject<UTexture2D>(nullptr, *Input);
        auto* Cube = LoadObject<UTextureCube>(nullptr, *Result);
        if (!Test.TestNotNull(TEXT("Original imported HDR source"), Strip) ||
            !Test.TestNotNull(TEXT("Cookable native cubemap"), Cube)) return false;
        if (!Test.TestTrue(TEXT("Linear six-face texture with the original HDR channel format"), !Cube->SRGB &&
            Cube->Source.GetSizeX() == FaceSize && Cube->Source.GetSizeY() == FaceSize &&
            Cube->Source.GetNumSlices() == CubeFaces && Cube->Source.GetFormat() == Strip->Source.GetFormat()))
            return false;

        TArray64<uint8> Reference, Actual;
        const int64 TexelBytes = FTextureSource::GetBytesPerPixel(Strip->Source.GetFormat());
        const int64 ExpectedBytes = TexelBytes * FaceSize * FaceSize * CubeFaces;
        if (!Test.TestTrue(TEXT("Complete raw HDR buffers"), Strip->Source.GetMipData(Reference, 0) &&
            Cube->Source.GetMipData(Actual, 0) && Reference.Num() == ExpectedBytes && Actual.Num() == ExpectedBytes))
            return false;

        int32 Changed = 0;
        for (int32 Face = 0; Face < CubeFaces; ++Face)
        for (int32 Row = 0; Row < FaceSize; ++Row)
        for (int32 Column = 0; Column < FaceSize; ++Column)
        {
            const auto Source = UnityStripTexel(Face, Column, Row, FaceSize);
            const int64 Src = (Source.row * CubeFaces + Source.face) * FaceSize + Source.column;
            const int64 Dst = (Face * FaceSize + Row) * FaceSize + Column;
            if (FMemory::Memcmp(Reference.GetData() + TexelBytes * Src, Actual.GetData() + TexelBytes * Dst, TexelBytes))
                ++Changed;
        }
        Test.AddInfo(FString::Printf(TEXT("%s source bytes %lld, mismatched texels %d"),
            *Cube->GetName(), static_cast<long long>(Actual.Num()), Changed));
        Test.TestEqual(TEXT("Orientation is a permutation with zero HDR value changes"), Changed, 0);
    }
    return !Test.HasAnyErrors();
}
}

bool FFrontRoomsPoolReflectionImportTest::RunTest(const FString& Parameters)
{
    return VerifyProbeSources(*this, Probes, CubeFolder);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStructuresReflectionImportTest, "FrontRooms.Structures.SP3.ReflectionProbeImport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStructuresReflectionImportTest::RunTest(const FString& Parameters)
{
    return VerifyProbeSources(*this, StructuresProbes, StructuresCubeFolder);
}

#endif

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsFarShoreReflectionImport,"FrontRooms.RunStudy.FarShore.ReflectionImport",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsFarShoreReflectionImport::RunTest(const FString&)
{
    return VerifyProbeSources(*this,MakeArrayView(FarShoreProbes),FarShoreFolder);
}
#endif
