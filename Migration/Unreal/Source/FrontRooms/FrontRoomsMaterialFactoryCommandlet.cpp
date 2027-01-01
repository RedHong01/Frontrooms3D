#include "FrontRoomsMaterialFactoryCommandlet.h"
#include "FrontRoomsGlassMaterial.h"
#include "FrontRoomsStationPaperDateGeometry.h"
#include "FrontRoomsStationKeyPlateMaterialFactory.h"
#include "FrontRoomsPhoneCardPrint.h"
#include "FrontRoomsFirstRoomPrints.h"
#include "FrontRoomsStationPaperDateOverlay.h"
#include "FrontRoomsAmbientToneMaterial.h"
#include "FrontRoomsPropForms.h"
#include "FrontRoomsOfficeKitLod.h"

#include "Algo/AnyOf.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsSquareLensMaterial.h"
#include "FrontRoomsAirAnalyticMaterial.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsWindowFoilMaterials.h"
#include "FrontRoomsStructuresSP3Materials.h"
#include "FrontRoomsDoorBreakLodMaterials.h"
#include "FrontRoomsBreakDust.h"
#include "FrontRoomsCreaseShade.h"
#include "FrontRoomsPlayerBody.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsRunFarShorePresentation.h"
#include "FrontRoomsRunDreamRunOptics.h"
#include "FrontRoomsPrintAssets.h"
#include "FrontRoomsLostSheetPaperMaterial.h"
#include "FrontRoomsCaughtTvMaterial.h"
#include "FrontRoomsPhoneDockedPanel.h"
#include "FrontRoomsTitleLightMaterial.h"
#include "FrontRoomsTitleLensDrive.h"
#include "FrontRoomsStructuresSP6DryFixtures.h"
#include "FrontRoomsStructuresWellF3Pavers.h"
#include "FrontRoomsRunStudyEmergency.h"
#include "FrontRoomsRunStudyLite.h"
#include "FrontRoomsRunLightLeavesVisuals.h"
#include "FrontRoomsRunLookBackHardware.h"
#include "FrontRoomsRunGoalMaterial.h"
#include "FrontRoomsRunSideLite.h"
#include "FrontRoomsRunOverhead.h"
#include "FrontRoomsRunServiceProps.h"
#include "FrontRoomsRunEmergencyOptics.h"
#include "FrontRoomsStationTvLightMaterial.h"
#include "FrontRoomsFixtureDust.h"
#include "FrontRoomsCarpetTuck.h"
#include "FrontRoomsCeilingCells.h"
#include "FrontRoomsWallBasePieces.h"
#include "FrontRoomsWallEdgeMesh.h"
#include "FrontRoomsWallRows.h"
#include "FrontRoomsWalkableStairLighting.h"
#include "FrontRoomsWarnLookAssets.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureDefines.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/SavePackage.h"

namespace FrontRoomsMaterialFactoryPrivate
{
    struct FTextureChange
    {
        FString Source;
        FString UEAsset;
        FString Channel;
        FString Compression;
        bool bSrgb = false;
        bool bNormalMap = false;
        bool bActualSrgb = false;
        bool bActualNormalMap = false;
        bool bCompressionNoAlpha = false;
        bool bFlipGreen = false;
        bool bActualCompressionNoAlpha = false;
        bool bActualFlipGreen = false;
        FString ActualCompression;
        FString TextureGroup = TEXT("TEXTUREGROUP_World");
        FString ActualTextureGroup;
        bool bMirrorLeafWearU = false;
        FString ActualAddressU;
        bool bClampPoolTileV = false;
        FString ActualAddressV;
        bool bApplied = false;
        FString Error;
    };

    struct FReport
    {
        FString Manifest;
        FString TargetEngine = FEngineVersion::Current().ToString(EVersionComponent::Patch);
        TSharedPtr<FJsonObject> SurfaceReport;
        int32 Requested = 0;
        int32 Applied = 0;
        int32 Skipped = 0;
        int32 Errors = 0;
        int32 Changed = 0;
        TMap<FString, int32> RequestedByChannel;
        TMap<FString, int32> AppliedByChannel;
        TArray<FTextureChange> Changes;
    };

    bool SaveTexture(UTexture2D* Texture)
    {
#if WITH_EDITOR
        if (Texture == nullptr || Texture->GetOutermost() == nullptr) return false;
        const FString PackageFilename = FPackageName::LongPackageNameToFilename(
            Texture->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs SaveArgs;
        SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
        SaveArgs.SaveFlags = SAVE_None;
        return UPackage::SavePackage(Texture->GetOutermost(), Texture, *PackageFilename, SaveArgs);
#else
        return false;
#endif
    }

#if WITH_EDITOR
    /** Gives models that were imported again the finished surfaces their slots are named after. The full run does it for all models. */
    bool BindSlots(const TArray<FString>& Kits)
    {
        IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
        int32 Bound = 0, Missing = 0;
        for (const FString& Kit : Kits)
        {
            const FString Folder = TEXT("/Game/FrontRooms/UnityImported/Props/") + Kit;
            Registry.ScanPathsSynchronous({Folder}, true);
            TArray<FAssetData> Assets;
            Registry.GetAssetsByPath(*Folder, Assets, true);
            for (const FAssetData& Asset : Assets)
            {
                auto* Mesh = Cast<UStaticMesh>(Asset.GetAsset());
                if (!Mesh) continue;
                Mesh->Modify();
                for (FStaticMaterial& Slot : Mesh->GetStaticMaterials())
                {
                    const FString Name = TEXT("M_") + (Slot.ImportedMaterialSlotName.IsNone() ? Slot.MaterialSlotName : Slot.ImportedMaterialSlotName).ToString();
                    auto* Surface = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), *Name, *Name));
                    // Some names stand for a finish that another one draws (SlotAliases of FrontRoomsSurfaceBinding.cpp).
                    if (!Surface)
                        for (const auto& [From, To] : {MakeTuple(TEXT("M_Prop_NylonIvory"), TEXT("M_Prop_PlasticPutty_Worn")), MakeTuple(TEXT("M_Prop_ThermosetIvory"), TEXT("M_Prop_PlasticBeige_Worn")),
                            MakeTuple(TEXT("M_LampOpt_Trim"), TEXT("M_Troffer_Trim")), MakeTuple(TEXT("M_LampOpt_L03_Lens"), TEXT("M_Troffer_L03_Lens")), MakeTuple(TEXT("M_LampOpt_L11_Lens"), TEXT("M_Troffer_L11_Lens"))})
                            if (Name == From) Surface = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), To, To));
                    if (Surface) Slot.MaterialInterface = Surface;
                    else UE_LOG(LogTemp, Warning, TEXT("%s has no finish %s."), *Mesh->GetName(), *Name);
                    ++(Surface ? Bound : Missing);
                }
                Mesh->PostEditChange();
                Mesh->MarkPackageDirty();
                FSavePackageArgs Args;
                Args.TopLevelFlags = RF_Public | RF_Standalone;
                const FString File = FPackageName::LongPackageNameToFilename(Mesh->GetOutermost()->GetName(), FPackageName::GetAssetPackageExtension());
                if (!UPackage::SavePackage(Mesh->GetOutermost(), Mesh, *File, Args)) ++Missing;
            }
        }
        UE_LOG(LogTemp, Display, TEXT("Bound %d slots of %d models, %d missing."), Bound, Kits.Num(), Missing);
        return Bound > 0 && Missing == 0;
    }

    /** New pixels for textures that are imported already, by file name. Their settings stay. */
    bool ReplacePixels(const FString& Folder)
    {
        TArray<FString> Files;
        IFileManager::Get().FindFiles(Files, *(Folder / TEXT("*.png")), true, false);
        int32 Done = 0;
        for (const FString& File : Files)
        {
            const FString Name = FPaths::GetBaseFilename(File);
            auto* Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/%s.%s"), *Name, *Name));
            FImage Image;
            if (!Texture || !FImageUtils::LoadImage(*(Folder / File), Image)) { UE_LOG(LogTemp, Error, TEXT("Texture %s was not replaced."), *Name); continue; }
            Texture->PreEditChange(nullptr);
            Texture->Source.Init(Image);
            Texture->PostEditChange();
            Texture->MarkPackageDirty();
            Done += SaveTexture(Texture);
        }
        UE_LOG(LogTemp, Display, TEXT("Replaced the pixels of %d of %d textures."), Done, Files.Num());
        return Done == Files.Num() && Done > 0;
    }
#endif

    bool ReadString(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, FString& Out)
    {
        return Object.IsValid() && Object->TryGetStringField(Field, Out);
    }

    bool ParseBool(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, bool& Out, bool DefaultValue)
    {
        Out = DefaultValue;
        if (!Object.IsValid()) return false;
        bool Value = false;
        if (Object->TryGetBoolField(Field, Value)) Out = Value;
        return true;
    }

    TextureCompressionSettings ParseCompression(const FString& Value, bool& bValid)
    {
        bValid = true;
        if (Value.Equals(TEXT("TC_Normalmap"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("Normalmap"), ESearchCase::IgnoreCase)) return TC_Normalmap;
        if (Value.Equals(TEXT("TC_Masks"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("Masks"), ESearchCase::IgnoreCase)) return TC_Masks;
        if (Value.Equals(TEXT("TC_Default"), ESearchCase::IgnoreCase) || Value.Equals(TEXT("Default"), ESearchCase::IgnoreCase)) return TC_Default;
        if (Value.Equals(TEXT("TC_BC7"), ESearchCase::IgnoreCase)) return TC_BC7;
        if (Value.Equals(TEXT("TC_HDR_Compressed"), ESearchCase::IgnoreCase)) return TC_HDR_Compressed;
        if (Value.Equals(TEXT("TC_VectorDisplacementmap"), ESearchCase::IgnoreCase)) return TC_VectorDisplacementmap;  // plain RGBA8
        bValid = false;
        return TC_Default;
    }

    bool IsStreamedLeafWearMask(FString Source)
    {
        // Unity switches these four map masks to Mirror-U when it dresses a door.
        // Their FBX uses signed U on opposite faces. The paired title masks still wrap.
        FPaths::NormalizeFilename(Source);
        return Source == TEXT("Assets/Resources/Surfaces/Textures/DoorWear_OfficeMap.png") ||
            Source == TEXT("Assets/Resources/Surfaces/Textures/DoorWear_BackOfHouseMap.png") ||
            Source == TEXT("Assets/Resources/Surfaces/Textures/DoorWear_RunMap.png") ||
            Source == TEXT("Assets/Resources/Surfaces/Textures/DoorWear_PoolMap.png");
    }

    void SetCount(TMap<FString, int32>& Counts, const FString& Channel)
    {
        if (!Channel.IsEmpty()) Counts.FindOrAdd(Channel)++;
    }

    void AddJsonIntMap(const TSharedRef<FJsonObject>& Object, const TCHAR* Field, const TMap<FString, int32>& Values)
    {
        TSharedRef<FJsonObject> Map = MakeShared<FJsonObject>();
        for (const TPair<FString, int32>& Pair : Values) Map->SetNumberField(Pair.Key, Pair.Value);
        Object->SetObjectField(Field, Map);
    }

    bool WriteReport(const FString& Filename, const FReport& Report)
    {
        TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
        Root->SetStringField(TEXT("schema"), TEXT("frontrooms.unreal.material-asset-factory"));
        Root->SetNumberField(TEXT("schemaVersion"), 1);
        Root->SetStringField(TEXT("targetEngine"), Report.TargetEngine);
        Root->SetArrayField(TEXT("targetPlatforms"), { MakeShared<FJsonValueString>(TEXT("Win64")) });
        Root->SetStringField(TEXT("manifest"), Report.Manifest);
        Root->SetNumberField(TEXT("requested"), Report.Requested);
        Root->SetNumberField(TEXT("applied"), Report.Applied);
        Root->SetNumberField(TEXT("skipped"), Report.Skipped);
        Root->SetNumberField(TEXT("errors"), Report.Errors);
        Root->SetNumberField(TEXT("changed"), Report.Changed);
        if (Report.SurfaceReport.IsValid()) Root->SetObjectField(TEXT("surfaceBinding"), Report.SurfaceReport);
        AddJsonIntMap(Root, TEXT("requestedByChannel"), Report.RequestedByChannel);
        AddJsonIntMap(Root, TEXT("appliedByChannel"), Report.AppliedByChannel);
        TArray<TSharedPtr<FJsonValue>> Entries;
        Entries.Reserve(Report.Changes.Num());
        for (const FTextureChange& Change : Report.Changes)
        {
            TSharedRef<FJsonObject> Entry = MakeShared<FJsonObject>();
            Entry->SetStringField(TEXT("source"), Change.Source);
            Entry->SetStringField(TEXT("ueAsset"), Change.UEAsset);
            Entry->SetStringField(TEXT("channel"), Change.Channel);
            Entry->SetStringField(TEXT("compressionSettings"), Change.Compression);
            Entry->SetBoolField(TEXT("sRGB"), Change.bSrgb);
            Entry->SetBoolField(TEXT("normalMap"), Change.bNormalMap);
            Entry->SetStringField(TEXT("actualCompressionSettings"), Change.ActualCompression);
            Entry->SetBoolField(TEXT("actualSRGB"), Change.bActualSrgb);
            Entry->SetBoolField(TEXT("actualNormalMap"), Change.bActualNormalMap);
            Entry->SetBoolField(TEXT("compressionNoAlpha"), Change.bCompressionNoAlpha);
            Entry->SetBoolField(TEXT("flipGreenChannel"), Change.bFlipGreen);
            Entry->SetBoolField(TEXT("actualCompressionNoAlpha"), Change.bActualCompressionNoAlpha);
            Entry->SetBoolField(TEXT("actualFlipGreenChannel"), Change.bActualFlipGreen);
            Entry->SetStringField(TEXT("textureGroup"), Change.TextureGroup);
            Entry->SetStringField(TEXT("actualTextureGroup"), Change.ActualTextureGroup);
            if (Change.bMirrorLeafWearU)
            {
                Entry->SetStringField(TEXT("addressU"), TEXT("TA_Mirror"));
                Entry->SetStringField(TEXT("actualAddressU"), Change.ActualAddressU);
            }
            if (Change.bClampPoolTileV)
            {
                Entry->SetStringField(TEXT("addressV"), TEXT("TA_Clamp"));
                Entry->SetStringField(TEXT("actualAddressV"), Change.ActualAddressV);
            }
            Entry->SetBoolField(TEXT("applied"), Change.bApplied);
            if (!Change.Error.IsEmpty()) Entry->SetStringField(TEXT("error"), Change.Error);
            Entries.Add(MakeShared<FJsonValueObject>(Entry));
        }
        Root->SetArrayField(TEXT("textures"), Entries);
        FString Text;
        const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
        if (!FJsonSerializer::Serialize(Root, Writer)) return false;
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true);
        return FFileHelper::SaveStringToFile(Text, *Filename);
    }

    bool ApplyEntry(const TSharedPtr<FJsonObject>& Entry, FTextureChange& Change)
    {
#if !WITH_EDITOR
        Change.Error = TEXT("material asset factory requires an editor build");
        return false;
#else
        if (!ReadString(Entry, TEXT("source"), Change.Source) ||
            !ReadString(Entry, TEXT("ueAsset"), Change.UEAsset) ||
            !ReadString(Entry, TEXT("channel"), Change.Channel))
        {
            Change.Error = TEXT("manifest texture entry is missing source, ueAsset, or channel");
            return false;
        }
        if (Change.Channel != TEXT("A") && Change.Channel != TEXT("N") && Change.Channel != TEXT("S") &&
            Change.Channel != TEXT("E") && Change.Channel != TEXT("M") && Change.Channel != TEXT("P"))
        {
            Change.Error = FString::Printf(TEXT("unsupported channel '%s'"), *Change.Channel);
            return false;
        }

        const TSharedPtr<FJsonObject>* SettingsObject = nullptr;
        FString CompressionName;
        bool bSrgb = false;
        bool bNormalMap = false;
        bool bTargetCompressionNoAlpha = Change.Channel == TEXT("S");
        bool bTargetFlipGreen = Change.Channel == TEXT("N");
        if (Entry->TryGetObjectField(TEXT("ueTextureSettings"), SettingsObject) && SettingsObject != nullptr && SettingsObject->IsValid())
        {
            ReadString(*SettingsObject, TEXT("compressionSettings"), CompressionName);
            ParseBool(*SettingsObject, TEXT("sRGB"), bSrgb, Change.Channel == TEXT("A") || Change.Channel == TEXT("P"));
            ParseBool(*SettingsObject, TEXT("normalMap"), bNormalMap, Change.Channel == TEXT("N"));
            ParseBool(*SettingsObject, TEXT("compressionNoAlpha"), bTargetCompressionNoAlpha, bTargetCompressionNoAlpha);
            ParseBool(*SettingsObject, TEXT("flipGreenChannel"), bTargetFlipGreen, bTargetFlipGreen);
        }
        if (CompressionName.IsEmpty())
        {
            CompressionName = Change.Channel == TEXT("N") ? TEXT("TC_Normalmap") :
                ((Change.Channel == TEXT("S") || Change.Channel == TEXT("M")) ? TEXT("TC_Masks") : TEXT("TC_Default"));
        }
        if (Change.Source.StartsWith(TEXT("Assets/Resources/Surfaces/Pool/Textures/PoolTile_"), ESearchCase::IgnoreCase))
        {
            FString Stem = FPaths::GetBaseFilename(Change.Source);
            Stem.RemoveFromEnd(TEXT("_Phone"));
            // Unity's pool S maps put chipped glaze in alpha, independently of their factory channel.
            if (Stem.EndsWith(TEXT("_S"))) bTargetCompressionNoAlpha = false;
            if (Stem.EndsWith(TEXT("_D")) || Stem.EndsWith(TEXT("_N")) || Stem.EndsWith(TEXT("_S")))
            {
                Stem.LeftChopInline(2);
                // These seven moulded strips repeat along U and clamp across their shaped cross-section.
                const TCHAR* const Clamped[] = { TEXT("PoolTile_Bullnose"), TEXT("PoolTile_Cap"), TEXT("PoolTile_Coping"),
                    TEXT("PoolTile_Cove"), TEXT("PoolTile_Gutter"), TEXT("PoolTile_Nosing"), TEXT("PoolTile_WeirLip") };
                Change.bClampPoolTileV = Algo::AnyOf(Clamped, [&](const TCHAR* Name) { return Stem == Name; });
            }
        }
        if (Change.Channel == TEXT("N")) bNormalMap = true;
        if (Change.Channel == TEXT("N") || Change.Channel == TEXT("S") || Change.Channel == TEXT("M")) bSrgb = false;
        Change.bCompressionNoAlpha = bTargetCompressionNoAlpha;
        Change.bFlipGreen = bTargetFlipGreen;
        Change.Compression = CompressionName;
        Change.bSrgb = bSrgb;
        Change.bNormalMap = bNormalMap;
        bool bCompressionValid = false;
        const TextureCompressionSettings Compression = ParseCompression(CompressionName, bCompressionValid);
        if (!bCompressionValid)
        {
            Change.Error = FString::Printf(TEXT("unsupported compressionSettings '%s'"), *CompressionName);
            return false;
        }

        UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Change.UEAsset);
        if (Texture == nullptr)
        {
            // A package/object path can be supplied by older manifests without
            // the duplicated object suffix. Try the common form once.
            const FString PackageName = Change.UEAsset.Contains(TEXT(".")) ? Change.UEAsset.Left(Change.UEAsset.Find(TEXT("."))) : Change.UEAsset;
            const FString ObjectName = FPackageName::GetShortName(PackageName);
            Texture = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("%s.%s"), *PackageName, *ObjectName));
        }
        if (Texture == nullptr)
        {
            Change.Error = TEXT("UTexture2D asset could not be loaded");
            return false;
        }

        Change.bMirrorLeafWearU = IsStreamedLeafWearMask(Change.Source);
        const bool bChanged = (Change.bMirrorLeafWearU && Texture->AddressX != TA_Mirror) ||
            (Change.bClampPoolTileV && Texture->AddressY != TA_Clamp) ||
            Texture->SRGB != static_cast<uint8>(bSrgb) ||
            Texture->CompressionSettings != Compression ||
            Texture->bNormalizeNormals != static_cast<uint8>(bNormalMap) ||
            Texture->CompressionNoAlpha != static_cast<uint8>(bTargetCompressionNoAlpha) ||
            Texture->bFlipGreenChannel != static_cast<uint8>(bTargetFlipGreen) ||
            Texture->LODGroup != TEXTUREGROUP_World;
        if (bChanged)
        {
            Texture->Modify();
            Texture->PreEditChange(nullptr);
            Texture->SRGB = bSrgb;
            Texture->CompressionSettings = Compression;
            Texture->bNormalizeNormals = bNormalMap;
            Texture->CompressionNoAlpha = bTargetCompressionNoAlpha;
            Texture->bFlipGreenChannel = bTargetFlipGreen;
            Texture->LODGroup = TEXTUREGROUP_World;
            if (Change.bMirrorLeafWearU) Texture->AddressX = TA_Mirror;
            if (Change.bClampPoolTileV) Texture->AddressY = TA_Clamp;
            Texture->PostEditChange();
            Texture->MarkPackageDirty();
        }
        Change.bActualSrgb = Texture->SRGB != 0;
        Change.bActualNormalMap = Texture->CompressionSettings == TC_Normalmap && Texture->bNormalizeNormals != 0;
        Change.bActualCompressionNoAlpha = Texture->CompressionNoAlpha != 0;
        Change.bActualFlipGreen = Texture->bFlipGreenChannel != 0;
        Change.ActualCompression = StaticEnum<TextureCompressionSettings>()->GetNameStringByValue(static_cast<int64>(Texture->CompressionSettings));
        Change.ActualTextureGroup = UTexture::GetTextureGroupString(Texture->LODGroup);
        if (Change.bMirrorLeafWearU)
            Change.ActualAddressU = StaticEnum<TextureAddress>()->GetNameStringByValue(Texture->AddressX.GetValue());
        if (Change.bClampPoolTileV)
            Change.ActualAddressV = StaticEnum<TextureAddress>()->GetNameStringByValue(Texture->AddressY.GetValue());
        if ((Change.bMirrorLeafWearU && Texture->AddressX != TA_Mirror) ||
            (Change.bClampPoolTileV && Texture->AddressY != TA_Clamp) ||
            Change.bActualSrgb != bSrgb || Texture->CompressionSettings != Compression ||
            Change.bActualNormalMap != bNormalMap ||
            Change.bActualCompressionNoAlpha != bTargetCompressionNoAlpha ||
            Change.bActualFlipGreen != bTargetFlipGreen ||
            Change.ActualTextureGroup != Change.TextureGroup)
        {
            Change.Error = TEXT("serialized texture properties did not match requested import settings");
            return false;
        }
        if (bChanged && !SaveTexture(Texture))
        {
            Change.Error = TEXT("failed to save texture package");
            return false;
        }
        Change.bApplied = true;
        return bChanged;
#endif
    }
}

UFrontRoomsMaterialFactoryCommandlet::UFrontRoomsMaterialFactoryCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UFrontRoomsMaterialFactoryCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    if (FParse::Param(*Params, TEXT("StructuresSP3EasternOnly")))
        return FrontRoomsStructuresSP3Materials::BakeEasternWitness() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("StairLightsOnly")))
    {
        const bool bSaved = FFrontRoomsWalkableStairLighting::GenerateMaterials();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms stair fixture materials saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("PlayerBodyOnly")))
        return FrontRoomsPlayerBodyMesh::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("BreakDustOnly")))
        return FrontRoomsBreakDustAssets::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("CreaseShadeOnly")))
        return UFrontRoomsCreaseShade::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("DoorLeafLodFadeOnly")))
        return FrontRoomsDoorBreakLodMaterials::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("WindowFoilLeadOnly")))
        return FrontRoomsWindowFoilMaterials::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("WindowFoilHardwareOnly")))
        return FrontRoomsWindowFoilMaterials::GenerateHardware() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("DoorLeakOnly")))
    {
        const bool bSaved = FrontRoomsDoorLeakMaterial::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms door leak card saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("StationPaperDateGeometryOnly")))
    {
        FString Output, Error;
        if (!FParse::Value(*Params, TEXT("StationPaperDateGeometryOutput="), Output) || Output.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("StationPaperDateGeometryOnly requires -StationPaperDateGeometryOutput=<absolute JSON path>."));
            return 3;
        }
        if (FrontRoomsStationPaperDateGeometry::Export(Output, Error))
        {
            UE_LOG(LogTemp, Display, TEXT("Verified station paper date projection on all eight original kits: %s."), *Output);
            return 0;
        }
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("KeyTagNoPrintsOnly")))
    {
        FString Payload, Error;
        if (!FParse::Value(*Params, TEXT("KeyTagNoMipPayload="), Payload) || Payload.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("KeyTagNoPrintsOnly requires -KeyTagNoMipPayload."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeKeyTagNo(Payload, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("ExitSignPrintsOnly")))
    {
        FString Payload, Error;
        if (!FParse::Value(*Params, TEXT("ExitSignMipPayload="), Payload) || Payload.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("ExitSignPrintsOnly requires -ExitSignMipPayload."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeExitSign(Payload, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("StationPaperZhHansOnly")))
    {
        FString UnityRoot, MipPayload, Error;
        if (!FParse::Value(*Params, TEXT("StationPaperUnityRoot="), UnityRoot) || UnityRoot.IsEmpty() ||
            !FParse::Value(*Params, TEXT("StationPaperMipPayload="), MipPayload) || MipPayload.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("StationPaperZhHansOnly requires -StationPaperUnityRoot and -StationPaperMipPayload."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeStationPaperZhHans(UnityRoot, MipPayload, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FString Folder; FParse::Value(*Params, TEXT("FirstRoomPrints="), Folder)) return FrontRoomsFirstRoomPrints::Bake(Folder) ? 0 : 3;
    if (FParse::Param(*Params, TEXT("StationPaperDateMaterialOnly")))
    {
        FString Error;
        if (FrontRoomsStationPaperDateOverlay::BakeMaterial(Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("StationPaperFullSwapsOnly")))
    {
        FString UnityRoot, Error;
        if (!FParse::Value(*Params, TEXT("StationPaperUnityRoot="), UnityRoot) || UnityRoot.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("StationPaperFullSwapsOnly requires -StationPaperUnityRoot=<pinned repository root>."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeStationPaperFullSwaps(UnityRoot, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("RescueAndAlarmPlacardsOnly")))
    {
        FString UnityRoot, Error;
        if (!FParse::Value(*Params, TEXT("SafetyPlacardUnityRoot="), UnityRoot) || UnityRoot.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("RescueAndAlarmPlacardsOnly requires -SafetyPlacardUnityRoot=<pinned repository root>."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeSecondarySafetyPlacards(UnityRoot, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("AlarmZoneCardPrintOnly")))
    {
        FString UnityRoot, Error;
        if (!FParse::Value(*Params, TEXT("AlarmZoneCardUnityRoot="), UnityRoot) || UnityRoot.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("AlarmZoneCardPrintOnly requires -AlarmZoneCardUnityRoot=<pinned repository root>."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeAlarmZoneCards(UnityRoot, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("WaitingPrintOnly")))
    {
        FString UnityRoot, Error;
        if (!FParse::Value(*Params, TEXT("WaitingPrintUnityRoot="), UnityRoot) || UnityRoot.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("WaitingPrintOnly requires -WaitingPrintUnityRoot=<pinned repository root>."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeWaitingPrints(UnityRoot, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("BusinessHoursPrintOnly")))
    {
        FString UnityRoot, Error;
        if (!FParse::Value(*Params, TEXT("BusinessHoursUnityRoot="), UnityRoot) || UnityRoot.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("BusinessHoursPrintOnly requires -BusinessHoursUnityRoot=<pinned repository root>."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeBusinessHours(UnityRoot, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("AnnunciatorLabelPrintOnly")))
    {
        FString UnityRoot, Error;
        if (!FParse::Value(*Params, TEXT("AnnunciatorLabelUnityRoot="), UnityRoot) || UnityRoot.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("AnnunciatorLabelPrintOnly requires -AnnunciatorLabelUnityRoot=<pinned repository root>."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::BakeAnnunciator(UnityRoot, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("StationKeyPlatePrintOnly")))
    {
        FString UnityRoot, Error;
        if (!FParse::Value(*Params, TEXT("StationKeyPlateUnityRoot="), UnityRoot) || UnityRoot.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("StationKeyPlatePrintOnly requires -StationKeyPlateUnityRoot=<pinned repository root>."));
            return 3;
        }
        if (FrontRoomsStationKeyPlateMaterialFactory::Bake(UnityRoot, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("PhoneCardPrintOnly")))
    {
        FString UnityRoot, Error;
        if (!FParse::Value(*Params, TEXT("PhoneCardUnityRoot="), UnityRoot) || UnityRoot.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("PhoneCardPrintOnly requires -PhoneCardUnityRoot=<pinned repository root>."));
            return 3;
        }
        if (FrontRoomsPhoneCardPrint::Bake(UnityRoot, Error)) return 0;
        UE_LOG(LogTemp, Error, TEXT("%s"), *Error);
        return 3;
    }
    if (FParse::Param(*Params, TEXT("PrintArraysOnly"))) return FrontRoomsPrintAssets::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("LostSheetPaperOnly")))
    {
        const bool bSaved = FrontRoomsLostSheetPaperMaterial::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms native lost-sheet paper material saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("PhoneDockedPanelOnly"))) return FrontRoomsPhoneDockedPanel::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("CaughtTvOnly"))) return FrontRoomsCaughtTvMaterial::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("PhoneSettingsPreviewOnly")))
    {
        const bool bSaved = FrontRoomsPhoneDockedPanel::GenerateSettingsPreview();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms native settings phone preview material saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("LampSpecialOnly")))
    {
        return FrontRoomsLampSpecialMaterials::Generate() ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("WallRowsOnly")))
    {
        const bool bSaved = FrontRoomsWallRows::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms wall-row visibility material saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("WarnLookGlassOnly")))
    {
        const bool bSaved = FrontRoomsWarnLookAssets::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms glass textures of the warn look saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("FixtureDustOnly")))
    {
        const bool bSaved = FrontRoomsFixtureDust::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms fixture dust saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("AirAnalyticOnly")))
    {
        const bool bSaved = FrontRoomsAirAnalyticMaterial::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms native analytic air material pair saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("StationTvLightOnly")))
    {
        const bool bSaved = FrontRoomsStationTvLightMaterial::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms station TV light function saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("RunSideLiteOnly"))) return FrontRoomsRunSideLite::Generate() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("RunLookBackHardwareOnly")))
        return FrontRoomsRunLookBackHardware::GenerateMaterials() ? 0 : 3;
    if (FParse::Param(*Params,TEXT("RunLightLeavesOnly")))
        return FrontRoomsRunLightLeavesVisuals::BakeMaterials() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("RunGoalLiteOnly")))
    {
        const bool bSaved = FrontRoomsRunStudyLite::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms SP7 C42 goal lite materials saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("RunD9Only"))) return FrontRoomsAmbientToneMaterial::GenerateRunD9() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("RunOverheadOnly"))) return FrontRoomsRunOverhead::GenerateNylon() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("RunOverheadLodOnly"))) return FrontRoomsRunOverhead::BakeLodMaterials() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("RunServiceLodOnly"))) return FrontRoomsRunServiceProps::BakeLodMaterials() ? 0 : 3;
    if (FParse::Param(*Params,TEXT("RunDreamRunOpticsOnly")))
    {
        const bool bSaved=FrontRoomsRunDreamRun::GenerateOptics();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms SP7 Dream Run trilight material saved: %s."), bSaved?TEXT("yes"):TEXT("no"));
        return bSaved?0:3;
    }
    if (FParse::Param(*Params, TEXT("RunOrdinaryEmergencyOnly")))
    {
        return FrontRoomsRunStudyEmergency::GenerateMaterials() && FrontRoomsRunEmergencyOptics::Generate() ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("RunEmergencyOnly")))
    {
        const bool bSaved = FrontRoomsRunStudyEmergency::GenerateMaterials();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms SP7 emergency head materials saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("SP2F3LegacyOnly")))
        return FrontRoomsStructuresWellF3Pavers::GenerateTodayMaterial() ? 0 : 3;
    if (FParse::Param(*Params, TEXT("SP6DryFixtureMaterialsOnly")))
    {
        return FrontRoomsStructuresSP6DryFixtures::GenerateGlobeGlass() ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("TitleLampLensesOnly")))
    {
        const bool bSaved = FrontRoomsTitleLensDrive::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms title-only lens materials saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("TitleWordmarkOnly")))
    {
        const bool bSaved = FrontRoomsTitleWordmark::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms title wordmark material saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 1;
    }
    if (FParse::Param(*Params, TEXT("TitleLightOnly")))
    {
        const bool bSaved = FrontRoomsTitleLightMaterial::Generate();
        UE_LOG(LogTemp, Display, TEXT("FrontRooms title light function saved: %s."), bSaved ? TEXT("yes") : TEXT("no"));
        return bSaved ? 0 : 3;
    }
#endif
#if WITH_EDITOR
    if (FString Names; FParse::Value(*Params, TEXT("BindSlots="), Names, false))
    {
        TArray<FString> Kits;
        Names.ParseIntoArray(Kits, TEXT(","));
        return FrontRoomsMaterialFactoryPrivate::BindSlots(Kits) ? 0 : 3;
    }
    if (FString Folder; FParse::Value(*Params, TEXT("ReplacePixels="), Folder))
    {
        if (!FrontRoomsMaterialFactoryPrivate::ReplacePixels(Folder)) return 3;
        if (!Params.Contains(TEXT("Profiles=")) && !FParse::Param(*Params, TEXT("WallEdgesOnly"))) return 0;
    }
    if (FParse::Param(*Params, TEXT("WallEdgesOnly")))
    {
        FString Parts(TEXT("paint,paper,skirting,ceiling,carpet"));     // or some of them
        FParse::Value(*Params, TEXT("ShellParts="), Parts, false);
        TArray<FrontRoomsWallEdgeMesh::EFinish> Finishes;
        if (Parts.Contains(TEXT("paint"))) Finishes.Add(FrontRoomsWallEdgeMesh::EFinish::Paint);
        if (Parts.Contains(TEXT("paper"))) Finishes.Add(FrontRoomsWallEdgeMesh::EFinish::Paper);
        if (!FrontRoomsWallEdgeMesh::Bake(Finishes) || (Parts.Contains(TEXT("skirting")) && !FrontRoomsWallBasePieces::Bake()) ||
            (Parts.Contains(TEXT("ceiling")) && !FrontRoomsCeilingCells::Bake()) || (Parts.Contains(TEXT("carpet")) && !FrontRoomsCarpetTuck::Bake())) return 3;
        if (!Params.Contains(TEXT("Profiles="))) return 0;      // their finishes may follow in the same run
    }
#endif
    FString ManifestPath;
    FString ReportPath;
    FParse::Value(*Params, TEXT("Manifest="), ManifestPath);
    FParse::Value(*Params, TEXT("Report="), ReportPath);
    if (ManifestPath.IsEmpty()) ManifestPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../exports/unreal_material_factory.json"));
    if (ReportPath.IsEmpty()) ReportPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("unreal_material_asset_factory.json"));

    FrontRoomsMaterialFactoryPrivate::FReport Report;
    Report.Manifest = ManifestPath;
    FString JsonText;
    if (!FFileHelper::LoadFileToString(JsonText, *ManifestPath))
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms material factory could not read manifest: %s"), *ManifestPath);
        return 2;
    }
    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms material factory manifest is invalid JSON: %s"), *ManifestPath);
        return 2;
    }
#if WITH_EDITOR
    if (FString Names; FParse::Value(*Params, TEXT("Profiles="), Names, false))
    {
        TArray<FString> Wanted;
        Names.ParseIntoArray(Wanted, TEXT(","));
        const TArray<TSharedPtr<FJsonValue>>* Profiles = nullptr;
        TArray<UMaterialInterface*> Materials;
        if (!Root->TryGetArrayField(TEXT("materials"), Profiles) || !Profiles ||
            !FrontRoomsSurfaceBinding::GenerateNamed(*Profiles, Wanted, Materials)) return 3;
        // The detail fades are copies of their source and follow it.
        Materials.RemoveAll([](const UMaterialInterface* Material)
        {
            return !FrontRoomsPropForms::WearsOwn(Material) &&
                !FPackageName::DoesPackageExist(FrontRoomsOfficeKitLod::FadeMaterialPath(*Material).GetLongPackageName());
        });
        return Materials.IsEmpty() || FrontRoomsOfficeKitLod::BakeMaterialInterfaces(Materials) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("GlassOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Panes = nullptr;
        return Root->TryGetArrayField(TEXT("materials"), Panes) && Panes && FrontRoomsGlassMaterial::Generate(*Panes) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("PlacardLensOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Profiles = nullptr;
        return Root->TryGetArrayField(TEXT("materials"), Profiles) && Profiles &&
            FrontRoomsSurfaceBinding::GeneratePlacardLens(*Profiles) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("SquareLampOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Profiles = nullptr;
        return Root->TryGetArrayField(TEXT("materials"), Profiles) && Profiles &&
            FrontRoomsLampSpecialMaterials::GenerateSquareSoil() && FrontRoomsSquareLensMaterial::PrepareMaps() &&
            FrontRoomsSurfaceBinding::GenerateAndBind(*Profiles, TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L11"),
                true, MakeShared<FJsonObject>()) == 0 ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("SP4LaylightOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Profiles=nullptr;
        return Root->TryGetArrayField(TEXT("materials"),Profiles) && Profiles &&
            FrontRoomsSurfaceBinding::GenerateSP4Laylight(*Profiles) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("ThinLaminatesOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Profiles = nullptr;
        return Root->TryGetArrayField(TEXT("materials"), Profiles) && Profiles &&
            FrontRoomsSurfaceBinding::GenerateThinLaminates(*Profiles) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("ReceptionDoorDamageOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Profiles=nullptr;
        TArray<UMaterialInterface*> Materials;
        return Root->TryGetArrayField(TEXT("materials"),Profiles) && Profiles &&
            FrontRoomsSurfaceBinding::GenerateReceptionDamage(*Profiles,Materials) &&
            FrontRoomsOfficeKitLod::BakeMaterialInterfaces(Materials) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("RunDreamRunMaterialsOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Styles=nullptr;
        return Root->TryGetArrayField(TEXT("materials"),Styles) && Styles &&
            FrontRoomsSurfaceBinding::GenerateDreamRun(*Styles) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("RunFarShoreOpticsOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Styles = nullptr;
        return Root->TryGetArrayField(TEXT("materials"), Styles) && Styles &&
            FrontRoomsSurfaceBinding::GenerateFarShore(*Styles) && FrontRoomsRunFarShore::BakeOptics() ? 0 : 3;
    }
    if (FParse::Param(*Params,TEXT("RunLightLeavesLivingHeadOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Profiles=nullptr;
        return Root->TryGetArrayField(TEXT("materials"),Profiles) && Profiles &&
            FrontRoomsSurfaceBinding::GenerateRunLightLeavesLivingHead(*Profiles) ? 0 : 3;
    }
    if (FParse::Param(*Params,TEXT("RunLightLeavesLivingSideOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Profiles=nullptr;
        return Root->TryGetArrayField(TEXT("materials"),Profiles) && Profiles &&
            FrontRoomsSurfaceBinding::GenerateRunLightLeavesLivingSide(*Profiles) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("RunCorridorEmissivesOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* RunProfiles = nullptr;
        return Root->TryGetArrayField(TEXT("materials"), RunProfiles) && RunProfiles &&
            FrontRoomsSurfaceBinding::GenerateRunEmissives(*RunProfiles) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("RunGoalGlassOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* GlassProfiles = nullptr;
        return Root->TryGetArrayField(TEXT("materials"), GlassProfiles) && GlassProfiles &&
            FrontRoomsRunGoalMaterial::Generate(*GlassProfiles) ? 0 : 3;
    }
    if (FParse::Param(*Params, TEXT("PrintedSurfacesOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* PrintedProfiles = nullptr;
        return Root->TryGetArrayField(TEXT("materials"), PrintedProfiles) && PrintedProfiles &&
            FrontRoomsPrintAssets::Generate() && FrontRoomsSurfaceBinding::GeneratePrinted(*PrintedProfiles) ? 0 : 3;
    }
#endif
    const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
    if (!Root->TryGetArrayField(TEXT("textures"), Entries) || Entries == nullptr)
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms material factory manifest has no textures array: %s"), *ManifestPath);
        return 2;
    }

    for (const TSharedPtr<FJsonValue>& Value : *Entries)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        if (!Value.IsValid() || !Value->TryGetObject(Entry) || Entry == nullptr || !Entry->IsValid())
        {
            ++Report.Skipped;
            ++Report.Errors;
            FrontRoomsMaterialFactoryPrivate::FTextureChange Change;
            Change.Error = TEXT("texture entry is not an object");
            Report.Changes.Add(MoveTemp(Change));
            continue;
        }
        FrontRoomsMaterialFactoryPrivate::FTextureChange Change;
        FString Channel;
        (*Entry)->TryGetStringField(TEXT("channel"), Channel);
        Change.Channel = Channel;
        ++Report.Requested;
        FrontRoomsMaterialFactoryPrivate::SetCount(Report.RequestedByChannel, Channel);
        const bool bChanged = FrontRoomsMaterialFactoryPrivate::ApplyEntry(*Entry, Change);
        if (!Change.bApplied)
        {
            ++Report.Skipped;
            ++Report.Errors;
            if (!Change.Error.IsEmpty()) UE_LOG(LogTemp, Warning, TEXT("FrontRooms material factory: %s: %s"), *Change.Source, *Change.Error);
        }
        else
        {
            ++Report.Applied;
            FrontRoomsMaterialFactoryPrivate::SetCount(Report.AppliedByChannel, Change.Channel);
            if (bChanged) ++Report.Changed;
        }
        Report.Changes.Add(MoveTemp(Change));
    }

#if WITH_EDITOR
    if (Report.Errors == 0 && !FParse::Param(*Params, TEXT("TexturesOnly")))
    {
        const TArray<TSharedPtr<FJsonValue>>* Materials = nullptr;
        if (!Root->TryGetArrayField(TEXT("materials"), Materials) || Materials == nullptr || Materials->IsEmpty())
        {
            ++Report.Errors;
            Report.SurfaceReport = MakeShared<FJsonObject>();
            Report.SurfaceReport->SetStringField(TEXT("bindingError"), TEXT("material profiles are missing from the factory manifest"));
        }
        else
        {
            FString MeshRoot = TEXT("/Game/FrontRooms/UnityImported");
            FParse::Value(*Params, TEXT("MeshRoot="), MeshRoot);
            const TSharedRef<FJsonObject> SurfaceReport = MakeShared<FJsonObject>();
            const bool bLampSpecials = FrontRoomsLampSpecialMaterials::Generate();
            SurfaceReport->SetBoolField(TEXT("lampSpecialMaterials"), bLampSpecials);
            Report.Errors += static_cast<int32>(!bLampSpecials);
            const bool bSquareLens = FrontRoomsSquareLensMaterial::PrepareMaps();
            SurfaceReport->SetBoolField(TEXT("squareLampLensMaps"), bSquareLens);
            Report.Errors += static_cast<int32>(!bSquareLens);
            Report.Errors += static_cast<int32>(!FrontRoomsPrintAssets::Generate());
            const bool bLostSheetPaper = FrontRoomsLostSheetPaperMaterial::Generate();
            SurfaceReport->SetBoolField(TEXT("lostSheetPaper"), bLostSheetPaper);
            Report.Errors += static_cast<int32>(!bLostSheetPaper);
            Report.Errors += static_cast<int32>(!FrontRoomsPhoneDockedPanel::Generate());
            const bool bPhoneSettingsPreview = FrontRoomsPhoneDockedPanel::GenerateSettingsPreview();
            SurfaceReport->SetBoolField(TEXT("phoneSettingsPreviewMaterial"), bPhoneSettingsPreview);
            Report.Errors += static_cast<int32>(!bPhoneSettingsPreview);
            const bool bWindowFoilLead = FrontRoomsWindowFoilMaterials::Generate();
            SurfaceReport->SetBoolField(TEXT("windowFoilLeadMaterials"), bWindowFoilLead);
            Report.Errors += static_cast<int32>(!bWindowFoilLead);
            const bool bWindowFoilHardware = FrontRoomsWindowFoilMaterials::GenerateHardware();
            SurfaceReport->SetBoolField(TEXT("windowFoilHardwareMaterials"), bWindowFoilHardware);
            Report.Errors += static_cast<int32>(!bWindowFoilHardware);
            const bool bDoorLeak = FrontRoomsDoorLeakMaterial::Generate();
            SurfaceReport->SetBoolField(TEXT("doorLeakCard"), bDoorLeak);
            Report.Errors += static_cast<int32>(!bDoorLeak);
            const int32 BindingErrors = FrontRoomsSurfaceBinding::GenerateAndBind(
                *Materials, MeshRoot, FParse::Param(*Params, TEXT("RequireBoundSlots")), SurfaceReport);
            Report.Errors += BindingErrors;
            if (BindingErrors == 0 && MeshRoot == TEXT("/Game/FrontRooms/UnityImported"))
            {
                if (const auto Lod = FrontRoomsOfficeKitLod::BakeAvailableMaterials())
                {
                    SurfaceReport->SetBoolField(TEXT("officeLodMaterials"), *Lod);
                    Report.Errors += static_cast<int32>(!*Lod);
                }
                if (const auto RunLod = FrontRoomsRunServiceProps::BakeAvailableLodMaterials())
                {
                    SurfaceReport->SetBoolField(TEXT("runServiceLodMaterials"), *RunLod);
                    Report.Errors += static_cast<int32>(!*RunLod);
                }
            }
            const bool bTitleLight = FrontRoomsTitleLightMaterial::Generate();
            const bool bDust = FrontRoomsFixtureDust::Generate();
            const bool bTvCookie = FrontRoomsStationTvLightMaterial::Generate();
            const bool bAnalyticAir = FrontRoomsAirAnalyticMaterial::Generate();
            SurfaceReport->SetBoolField(TEXT("stationTvCookie"), bTvCookie);
            SurfaceReport->SetBoolField(TEXT("analyticAir"), bAnalyticAir);
            SurfaceReport->SetBoolField(TEXT("titleLightGate"), bTitleLight);
            SurfaceReport->SetBoolField(TEXT("fixtureDust"), bDust);
            if (FFrontRoomsWalkableStairLighting::HasMaterialSources())
            {
                const bool bStairLights = FFrontRoomsWalkableStairLighting::GenerateMaterials();
                SurfaceReport->SetBoolField(TEXT("stairFixtureMaterials"), bStairLights);
                Report.Errors += static_cast<int32>(!bStairLights);
            }
            const bool bWallRows = FrontRoomsWallRows::Generate();
            SurfaceReport->SetBoolField(TEXT("mapWallRows"), bWallRows);
            const bool bWarnGlass = FrontRoomsWarnLookAssets::Generate();
            SurfaceReport->SetBoolField(TEXT("warnLookGlass"), bWarnGlass);
            Report.Errors += static_cast<int32>(!bWarnGlass);
            Report.Errors += static_cast<int32>(!bWallRows) + static_cast<int32>(!bAnalyticAir);
            Report.Errors += static_cast<int32>(!bTitleLight) + static_cast<int32>(!bDust) + static_cast<int32>(!bTvCookie);
            Report.SurfaceReport = SurfaceReport;
            UE_LOG(LogTemp, Display, TEXT("FrontRooms surface binding: %d materials, %d bound mesh slots, %d unmapped"),
                static_cast<int32>(SurfaceReport->GetNumberField(TEXT("passedMaterials"))),
                static_cast<int32>(SurfaceReport->GetNumberField(TEXT("boundSlots"))),
                static_cast<int32>(SurfaceReport->GetNumberField(TEXT("unmappedSlotCount"))));
        }
    }
#endif

    if (!FrontRoomsMaterialFactoryPrivate::WriteReport(ReportPath, Report))
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms material factory report could not be written: %s"), *ReportPath);
        return 2;
    }
    UE_LOG(LogTemp, Display, TEXT("FrontRooms material factory %s: %d/%d textures, changed=%d, errors=%d, report=%s"),
        Report.Errors == 0 ? TEXT("passed") : TEXT("failed"), Report.Applied, Report.Requested, Report.Changed, Report.Errors, *ReportPath);
    return Report.Errors == 0 ? 0 : 3;
}
