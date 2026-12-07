#include "FrontRoomsSP3LocalProbeBake.h"

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Engine/TextureCube.h"
#include "Engine/TextureCubeArray.h"
#include "FrontRoomsSP3LocalProbeCubeLayout.h"
#include "TextureCompiler.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"

namespace
{
    namespace Layout=frontrooms::migration::sp3_cube_array;

    constexpr TCHAR SourcePin[]=TEXT("5835662609ebb839afa85991ed8c54ed3c0c53c1");
    constexpr TCHAR LocalProbePackageRoot[]=TEXT("/Game/FrontRooms/Structures/SP3/Reflections/Local/");
    constexpr TCHAR SourceKey[]=TEXT("FrontRoomsSP3AuthoredLocalCapture");
    constexpr int32 Faces=6;
    constexpr int32 BytesPerPixel=4*sizeof(float);
    constexpr const TCHAR* ProbeNames[]={
        TEXT("v1-suite"),TEXT("v2-drop"),TEXT("v4-tall"),TEXT("computer-room"),TEXT("split-suite"),
        TEXT("west-spine"),TEXT("training-room"),TEXT("file-mezzanine"),TEXT("parallel-bowl"),TEXT("f7-islands"),
        TEXT("sunken-lounge"),TEXT("f8-flat-lid"),TEXT("east-corridor"),TEXT("v1-lower-patch")
    };
    constexpr const TCHAR* AssetNames[]={
        TEXT("T_SP3LocalProbe_V1Suite"),TEXT("T_SP3LocalProbe_V2Drop"),TEXT("T_SP3LocalProbe_V4Tall"),
        TEXT("T_SP3LocalProbe_ComputerRoom"),TEXT("T_SP3LocalProbe_SplitSuite"),TEXT("T_SP3LocalProbe_WestSpine"),
        TEXT("T_SP3LocalProbe_Training"),TEXT("T_SP3LocalProbe_FileMezzanine"),TEXT("T_SP3LocalProbe_ParallelBowl"),
        TEXT("T_SP3LocalProbe_F7Islands"),TEXT("T_SP3LocalProbe_SunkenLounge"),TEXT("T_SP3LocalProbe_F8FlatLid"),
        TEXT("T_SP3LocalProbe_EastCorridor"),TEXT("T_SP3LocalProbe_V1LowerPatch")
    };
    static_assert(UE_ARRAY_COUNT(ProbeNames)==UE_ARRAY_COUNT(AssetNames));

    struct FReadProbe
    {
        FString Asset;
        FString Fingerprint;
        int32 Resolution=0;
        int32 MipCount=0;
        TArray64<uint8> Data;
    };

    bool FieldEquals(const FJsonObject& Object,const TCHAR* Field,const TCHAR* Expected)
    {
        FString Value;
        return Object.TryGetStringField(Field,Value)&&Value==Expected;
    }

    bool IntegerEquals(const FJsonObject& Object,const TCHAR* Field,int64 Expected)
    {
        double Result=0;
        return Object.TryGetNumberField(Field,Result)&&Result==static_cast<double>(Expected);
    }

    bool LooksLikeHex(const FString& Hash,int32 Digits)
    {
        if (Hash.Len()!=Digits) return false;
        for (const TCHAR Character:Hash)
            if (!FChar::IsHexDigit(Character)) return false;
        return true;
    }

    bool ReadProbe(const FJsonObject& Source,const FString& Directory,int32 Index,FReadProbe& Probe)
    {
        const FString Name=ProbeNames[Index];
        const FString RequiredFile=Name+TEXT(".ue.rgba32f");
        FString SourceSha256,PayloadSha1;
        int32 RenderId=INDEX_NONE;
        bool bLinearHdr=false,bBox=false;
        if (!FieldEquals(Source,TEXT("name"),*Name)||!FieldEquals(Source,TEXT("orientedFile"),*RequiredFile)||
            !Source.TryGetStringField(TEXT("orientedSha256"),SourceSha256)||!LooksLikeHex(SourceSha256,64)||
            !Source.TryGetStringField(TEXT("orientedSha1"),PayloadSha1)||!LooksLikeHex(PayloadSha1,40)||
            !Source.TryGetNumberField(TEXT("renderId"),RenderId)||RenderId<0||
            !Source.TryGetBoolField(TEXT("hdr"),bLinearHdr)||!bLinearHdr||
            !Source.TryGetBoolField(TEXT("boxProjected"),bBox)||!bBox)
            return false;

        Probe.Asset=AssetNames[Index];
        Probe.Resolution=Index<8?256:128;
        Probe.MipCount=FMath::FloorLog2(static_cast<uint32>(Probe.Resolution))+1;
        if (!IntegerEquals(Source,TEXT("resolution"),Probe.Resolution)) return false;

        const TArray<TSharedPtr<FJsonValue>>* Mips=nullptr;
        if (!Source.TryGetArrayField(TEXT("mips"),Mips)||!Mips||Mips->Num()!=Probe.MipCount) return false;
        int64 Bytes=0;
        for (int32 IndexMip=0;IndexMip<Probe.MipCount;++IndexMip)
        {
            const int32 Side=Probe.Resolution>>IndexMip;
            const int64 MipBytes=static_cast<int64>(Side)*Side*Faces*BytesPerPixel;
            const TSharedPtr<FJsonObject>* Mip=nullptr;
            if (!(*Mips)[IndexMip].IsValid()||!(*Mips)[IndexMip]->TryGetObject(Mip)||!Mip||!Mip->IsValid()||
                !IntegerEquals(**Mip,TEXT("level"),IndexMip)||!IntegerEquals(**Mip,TEXT("size"),Side)||
                !IntegerEquals(**Mip,TEXT("offsetBytes"),Bytes)||!IntegerEquals(**Mip,TEXT("bytes"),MipBytes))
                return false;
            Bytes+=MipBytes;
        }
        const FString Filename=FPaths::Combine(Directory,RequiredFile);
        if (!IntegerEquals(Source,TEXT("bytes"),Bytes)||IFileManager::Get().FileSize(*Filename)!=Bytes||
            !FFileHelper::LoadFileToArray(Probe.Data,*Filename)||Probe.Data.Num()!=Bytes)
            return false;

        FSHA1 Hasher;
        Hasher.Update(Probe.Data.GetData(),static_cast<uint64>(Probe.Data.Num()));
        if (!Hasher.Finalize().ToString().Equals(PayloadSha1,ESearchCase::IgnoreCase)) return false;
        Probe.Fingerprint=FString(SourcePin)+TEXT("/RGBA32F/")+SourceSha256;
        return true;
    }

    bool Identical(UTextureCube& Cube,const FReadProbe& Probe)
    {
        if (Cube.SRGB || Cube.MipGenSettings!=TMGS_LeaveExistingMips ||
            Cube.Source.GetFormat()!=TSF_RGBA32F || Cube.Source.GetSizeX()!=Probe.Resolution ||
            Cube.Source.GetSizeY()!=Probe.Resolution || Cube.Source.GetNumSlices()!=Faces ||
            Cube.Source.GetNumMips()!=Probe.MipCount)
            return false;

        int64 Offset=0;
        for (int32 Index=0;Index<Probe.MipCount;++Index)
        {
            const int32 Side=Probe.Resolution>>Index;
            const int64 Bytes=static_cast<int64>(Side)*Side*Faces*BytesPerPixel;
            TArray64<uint8> Mip;
            if (!Cube.Source.GetMipData(Mip,Index) || Mip.Num()!=Bytes ||
                FMemory::Memcmp(Mip.GetData(),Probe.Data.GetData()+Offset,Bytes)!=0)
                return false;
            Offset+=Bytes;
        }
        return Offset==Probe.Data.Num();
    }

    bool SaveProbe(const FReadProbe& Probe)
    {
        const FString PackageName=FString(LocalProbePackageRoot)+Probe.Asset;
        const FString ObjectPath=PackageName+TEXT(".")+Probe.Asset;
        UPackage* Package=CreatePackage(*PackageName);
        auto* Cube=LoadObject<UTextureCube>(nullptr,*ObjectPath,nullptr,LOAD_Quiet|LOAD_NoWarn);
        if (Cube && Identical(*Cube,Probe) &&
            Package->GetMetaData().GetValue(Cube,SourceKey)==Probe.Fingerprint) return true;
        const bool bCreate=Cube==nullptr;
        if (bCreate) Cube=NewObject<UTextureCube>(Package,FName(*Probe.Asset),RF_Public|RF_Standalone);
        if (!Cube) return false;

        Cube->PreEditChange(nullptr);
        Cube->Source.Init(Probe.Resolution,Probe.Resolution,Faces,Probe.MipCount,TSF_RGBA32F,Probe.Data.GetData());
        Cube->SRGB=false;
        Cube->CompressionSettings=TC_HDR_F32;
        Cube->LODGroup=TEXTUREGROUP_World;
        Cube->MipGenSettings=TMGS_LeaveExistingMips;
        Cube->PostEditChange();
        if (!Identical(*Cube,Probe)) return false;
        if (bCreate) FAssetRegistryModule::AssetCreated(Cube);
        Package->GetMetaData().SetValue(Cube,SourceKey,*Probe.Fingerprint);
        Package->MarkPackageDirty();

        const FString Output=FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags=RF_Public|RF_Standalone;
        if (!UPackage::SavePackage(Package,Cube,*Output,Args)) return false;
        UE_LOG(LogTemp, Display, TEXT("Original local SP3 cube %s (%d pixels, %d mip levels) saved with byte-identical source."), 
            *Probe.Asset,Probe.Resolution,Probe.MipCount);
        return true;
    }

    struct FArrayBucket
    {
        const TCHAR* Asset;
        int32 Resolution, First, Count, Mips;
    };

    constexpr FArrayBucket Buckets[]={
        {TEXT("T_SP3LocalProbes_256"),256,0,8,9},
        {TEXT("T_SP3LocalProbes_128"),128,8,6,8}
    };
    static_assert(Buckets[1].First+Buckets[1].Count==UE_ARRAY_COUNT(ProbeNames));
    static_assert(Layout::Faces==Faces && Layout::BytesPerTexel==BytesPerPixel);

    bool ExactArrayCapture(const FJsonObject& Manifest)
    {
        const TArray<TSharedPtr<FJsonValue>>* FaceOrder=nullptr;
        if (!FieldEquals(Manifest,TEXT("sourceManifestSha256"),
            TEXT("73FC085AFFBA9A03131FC6AA1AD65DAD639B9028A919737992C9D4E44D580629")) ||
            !Manifest.TryGetArrayField(TEXT("outputFaceOrder"),FaceOrder) || !FaceOrder || FaceOrder->Num()!=Faces)
            return false;
        constexpr const TCHAR* Expected[]={TEXT("+X"),TEXT("-X"),TEXT("+Y"),TEXT("-Y"),TEXT("+Z"),TEXT("-Z")};
        for (int32 Face=0;Face<Faces;++Face)
        {
            FString Name;
            if (!(*FaceOrder)[Face].IsValid() || !(*FaceOrder)[Face]->TryGetString(Name) || Name!=Expected[Face])
                return false;
        }
        return true;
    }

    bool IdenticalArraySource(UTextureCubeArray& Array,TConstArrayView<FReadProbe> Probes,const FArrayBucket& Bucket)
    {
        auto& Source=Array.Source;
        if (Array.SRGB || !Array.NeverStream || Array.Filter!=TF_Trilinear || Array.LODBias!=0 ||
            Array.CompressionSettings!=TC_HDR_F32 || Array.MipGenSettings!=TMGS_LeaveExistingMips ||
            Array.SourceTextures.Num()!=0 || Source.GetFormat()!=TSF_RGBA32F || Source.IsLongLatCubemap() ||
            Source.GetSizeX()!=Bucket.Resolution || Source.GetSizeY()!=Bucket.Resolution ||
            Source.GetNumSlices()!=Faces*Bucket.Count || Source.GetNumMips()!=Bucket.Mips)
            return false;

        return Layout::VisitMips(Bucket.Resolution,Bucket.Count,[&](const Layout::Mip& Mip)
        {
            TArray64<uint8> Actual;
            if (!Source.GetMipData(Actual,Mip.index) ||
                Actual.Num()!=static_cast<int64>(Mip.bytesPerCube*Bucket.Count)) return false;
            for (int32 Index=0;Index<Bucket.Count;++Index)
            {
                if (FMemory::Memcmp(Actual.GetData()+Index*Mip.bytesPerCube,
                    Probes[Index].Data.GetData()+Mip.cubeOffset,Mip.bytesPerCube)!=0) return false;
            }
            return true;
        });
    }

    bool VerifyArrayPlatform(UTextureCubeArray& Array,const FArrayBucket& Bucket,FString& Error)
    {
        UTexture* Textures[]={&Array};
        FTextureCompilingManager::Get().FinishCompilation(Textures);
        const FTexturePlatformData* Data=Array.GetPlatformData();
        if (!Data || Array.IsDefaultTexture() || Data->GetNumSlices()!=Faces*Bucket.Count ||
            Data->SizeX!=Bucket.Resolution || Data->SizeY!=Bucket.Resolution ||
            Data->Mips.Num()!=Bucket.Mips || Data->PixelFormat!=PF_A32B32G32R32F)
        {
            Error=FString::Printf(TEXT("%s platform layout is %d x %d, %d face slices, %d mips, format %d; expected %d x %d, %d slices, %d mips, PF_A32B32G32R32F."),
                Bucket.Asset,Data?Data->SizeX:0,Data?Data->SizeY:0,Data?Data->GetNumSlices():0,
                Data?Data->Mips.Num():0,Data?static_cast<int32>(Data->PixelFormat):INDEX_NONE,
                Bucket.Resolution,Bucket.Resolution,Faces*Bucket.Count,Bucket.Mips);
            return false;
        }
        return Layout::VisitMips(Bucket.Resolution,Bucket.Count,[&](const Layout::Mip& Mip)
        {
            if (Data->Mips[Mip.index].SizeX==Mip.side && Data->Mips[Mip.index].SizeY==Mip.side) return true;
            Error=FString::Printf(TEXT("%s changed authored platform mip %d extent."),Bucket.Asset,Mip.index);
            return false;
        });
    }

    bool SaveArray(const FArrayBucket& Bucket,TConstArrayView<FReadProbe> Probes,FString& Error)
    {
        FString Fingerprint=TEXT("sp3-array-v1/6-faces-per-cube/mip-major/RGBA32F");
        for (const auto& Probe:Probes) Fingerprint+=TEXT("\n")+Probe.Fingerprint;
        const FString PackageName=FString(LocalProbePackageRoot)+Bucket.Asset;
        const FString ObjectPath=PackageName+TEXT(".")+Bucket.Asset;
        UPackage* Package=CreatePackage(*PackageName);
        auto* Array=LoadObject<UTextureCubeArray>(nullptr,*ObjectPath,nullptr,LOAD_Quiet|LOAD_NoWarn);
        if (Array && Package->GetMetaData().GetValue(Array,SourceKey)==Fingerprint && IdenticalArraySource(*Array,Probes,Bucket))
        {
            if (!VerifyArrayPlatform(*Array,Bucket,Error)) return false;
            UE_LOG(LogTemp, Display, TEXT("Original local SP3 array %s already matches every face and mip."),Bucket.Asset);
            return true;
        }
        const bool bCreate=Array==nullptr;
        if (bCreate) Array=NewObject<UTextureCubeArray>(Package,FName(Bucket.Asset),RF_Public|RF_Standalone);
        if (!Array)
        {
            Error=FString::Printf(TEXT("Could not create local SP3 array %s."),Bucket.Asset);
            return false;
        }

        TArray64<uint8> Packed;
        Packed.SetNumUninitialized(Probes[0].Data.Num()*Bucket.Count);
        Layout::VisitMips(Bucket.Resolution,Bucket.Count,[&](const Layout::Mip& Mip)
        {
            Layout::PackMip(Packed.GetData()+Mip.arrayOffset,Mip,Bucket.Count,
                [&](int32 Index){return Probes[Index].Data.GetData();});
            return true;
        });

        Array->PreEditChange(nullptr);
        Array->SourceTextures.Reset();
        Array->Source.Init(Bucket.Resolution,Bucket.Resolution,Faces*Bucket.Count,Bucket.Mips,TSF_RGBA32F,Packed.GetData());
        Packed.Empty();
        Array->SRGB=false;
        Array->NeverStream=true;
        Array->Filter=TF_Trilinear;
        Array->LODBias=0;
        Array->CompressionSettings=TC_HDR_F32;
        Array->LODGroup=TEXTUREGROUP_World;
        Array->MipGenSettings=TMGS_LeaveExistingMips;
        Array->PostEditChange();
        if (!IdenticalArraySource(*Array,Probes,Bucket))
        {
            Error=FString::Printf(TEXT("%s source faces or authored mips differ after import."),Bucket.Asset);
            return false;
        }
        if (!VerifyArrayPlatform(*Array,Bucket,Error)) return false;

        if (bCreate) FAssetRegistryModule::AssetCreated(Array);
        Package->GetMetaData().SetValue(Array,SourceKey,*Fingerprint);
        Package->MarkPackageDirty();
        const FString Output=FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags=RF_Public|RF_Standalone;
        if (!UPackage::SavePackage(Package,Array,*Output,Args))
        {
            Error=FString::Printf(TEXT("Could not save local SP3 array %s."),Bucket.Asset);
            return false;
        }
        UE_LOG(LogTemp, Display, TEXT("Original local SP3 array %s saved: %d cubes, %d pixels, %d authored mips, byte-identical source."),
            Bucket.Asset,Bucket.Count,Bucket.Resolution,Bucket.Mips);
        return true;
    }
}

bool FrontRoomsSP3LocalProbeBake::Bake(const FString& Manifest,FString& Error,bool bArraysOnly)
{
    FString Raw;
    TSharedPtr<FJsonObject> Json;
    if (!FFileHelper::LoadFileToString(Raw,*Manifest)||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),Json)||!Json||
        !FieldEquals(*Json,TEXT("schema"),TEXT("frontrooms.unreal.sp3-local-probe-source"))||
        !IntegerEquals(*Json,TEXT("schemaVersion"),1)||!FieldEquals(*Json,TEXT("sourceCommit"),SourcePin)||
        !FieldEquals(*Json,TEXT("nativeTextureSourceFormat"),TEXT("TSF_RGBA32F"))||
        !FieldEquals(*Json,TEXT("nativeMipPolicy"),TEXT("TMGS_LeaveExistingMips")))
    {
        Error=TEXT("The original SP3 local capture manifest is missing or its source pin differs.");
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* Records=nullptr;
    if (!Json->TryGetArrayField(TEXT("probes"),Records)||!Records||Records->Num()!=UE_ARRAY_COUNT(ProbeNames))
    {
        Error=TEXT("The native transfer needs all fourteen original local SP3 cubes.");
        return false;
    }
    const FString Folder=FPaths::GetPath(FPaths::ConvertRelativePathToFull(Manifest));
    TArray<FReadProbe> Probes;
    Probes.Reserve(Records->Num());
    for (int32 Index=0;Index<Records->Num();++Index)
    {
        const auto& Value=(*Records)[Index];
        const TSharedPtr<FJsonObject>* Probe=nullptr;
        if (!Value.IsValid()||!Value->TryGetObject(Probe)||!Probe||!Probe->IsValid()||
            !ReadProbe(**Probe,Folder,Index,Probes.AddDefaulted_GetRef()))
        {
            Error=FString::Printf(TEXT("Original SP3 local probe file, native face layout or byte fingerprint differs: %s."),
                ProbeNames[Index]);
            return false;
        }
    }
    if (bArraysOnly)
    {
        if (!ExactArrayCapture(*Json))
        {
            Error=TEXT("The SP3 array bake requires the exact admitted capture and DirectX cube face order.");
            return false;
        }
        for (const auto& Bucket:Buckets)
            if (!SaveArray(Bucket,MakeArrayView(Probes.GetData()+Bucket.First,Bucket.Count),Error)) return false;
        return true;
    }
    for (const auto& Probe:Probes)
        if (!SaveProbe(Probe))
        {
            Error=TEXT("Could not save original local SP3 cube ")+Probe.Asset;
            return false;
        }
    return true;
}
#endif
