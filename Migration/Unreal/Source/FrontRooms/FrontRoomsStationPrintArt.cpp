#include "FrontRoomsAlarmZoneCardArt.h"
#include "FrontRoomsSafetyPlacardArt.h"
#include "FrontRoomsStationAnnunciatorArt.h"
#include "FrontRoomsStationBusinessHoursArt.h"
#include "FrontRoomsStationKeyPlateArt.h"
#include "FrontRoomsStationPaperArt.h"
#include "FrontRoomsWaitingPrintArt.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInterface.h"

namespace
{
    struct FStationPrint
    {
        FName Slot;
        const TCHAR* EnglishMaterial;
        const TCHAR* MaterialFolder;
        const TCHAR* MaterialPrefix;
        const TCHAR* TextureName;
    };

    const FStationPrint KeyPlate{
        FrontRoomsStationKeyPlateArt::SlotName,
        FrontRoomsStationKeyPlateArt::EnglishMaterialPath,
        TEXT("/Game/FrontRooms/RuntimeMaterials/Print/StationKeyPlate/"),
        TEXT("M_StationKeyPlate_"),
        TEXT("Prop_StationKeyPlate_A")
    };
    const FStationPrint Annunciator{
        FrontRoomsStationAnnunciatorArt::SlotName,
        FrontRoomsStationAnnunciatorArt::EnglishMaterialPath,
        TEXT("/Game/FrontRooms/RuntimeMaterials/Print/AnnunciatorLabel/"),
        TEXT("M_AnnunciatorLabel_"),
        TEXT("Prop_AnnunciatorLabel_A")
    };

    const FStationPrint BusinessHours{
        NAME_None,
        FrontRoomsStationBusinessHoursArt::EnglishMaterialPath,
        FrontRoomsStationBusinessHoursArt::MaterialFolder,
        TEXT("M_Prop_PlateBusinessHours_"),
        TEXT("Prop_PlateBusinessHours")
    };

    const FStationPrint NoSmokingSign{
        FrontRoomsWaitingPrintArt::NoSmoking::SlotName,
        FrontRoomsWaitingPrintArt::NoSmoking::EnglishMaterialPath,
        FrontRoomsWaitingPrintArt::NoSmoking::MaterialFolder,
        TEXT("M_Prop_SignNoSmoking_"),
        TEXT("Prop_SignNoSmoking")
    };

    const FStationPrint MagazineCover{
        FrontRoomsWaitingPrintArt::Magazine::SlotName,
        FrontRoomsWaitingPrintArt::Magazine::EnglishMaterialPath,
        FrontRoomsWaitingPrintArt::Magazine::MaterialFolder,
        TEXT("M_Prop_MagazineCover_"),
        TEXT("Prop_MagazineCover_A")
    };

    const FStationPrint AlarmZoneCard{
        FrontRoomsAlarmZoneCardArt::SlotName,
        FrontRoomsAlarmZoneCardArt::EnglishMaterialPath,
        FrontRoomsAlarmZoneCardArt::MaterialFolder,
        TEXT("M_Alarm_CardFace_"),
        nullptr
    };

    const FStationPrint StationPaper{
        FrontRoomsStationPaperArt::SlotName,
        FrontRoomsStationPaperArt::EnglishMaterialPath,
        FrontRoomsStationPaperArt::MaterialFolder,
        TEXT("M_Prop_StationPaper_"),
        TEXT("Prop_StationPaper_A")
    };

    const FStationPrint RescueSign{
        NAME_None,
        FrontRoomsSafetyPlacardArt::StairRescue::EnglishMaterialPath,
        FrontRoomsSafetyPlacardArt::StairRescue::MaterialFolder,
        TEXT("M_Stair_RescueFace_"),
        nullptr
    };

    const FStationPrint AlarmPlacard{
        FrontRoomsSafetyPlacardArt::AlarmDoor::SlotName,
        FrontRoomsSafetyPlacardArt::AlarmDoor::EnglishMaterialPath,
        FrontRoomsSafetyPlacardArt::AlarmDoor::MaterialFolder,
        TEXT("M_Alarm_DoorPlacard_"),
        nullptr
    };

    FStringView StationPaperLanguage(FStringView Language)
    {
        constexpr FStringView Authored[] = {TEXTVIEW("de"), TEXTVIEW("es"), TEXTVIEW("fr"), TEXTVIEW("ja"), TEXTVIEW("ko"),
            TEXTVIEW("pt-BR"), TEXTVIEW("ru"), TEXTVIEW("zh-Hans"), TEXTVIEW("zh-Hant")};
        for (FStringView Locale : Authored)
            if (Language.Equals(Locale, ESearchCase::CaseSensitive)) return Locale;
        return TEXTVIEW("en");
    }

    FString LocaleFolder(FStringView Language)
    {
        constexpr FStringView Locales[] = {
            TEXTVIEW("de"), TEXTVIEW("es"), TEXTVIEW("fr"), TEXTVIEW("ja"), TEXTVIEW("ko"),
            TEXTVIEW("pt-BR"), TEXTVIEW("ru"), TEXTVIEW("zh-Hans"), TEXTVIEW("zh-Hant")
        };
        for (FStringView Locale : Locales)
            if (Language.Equals(Locale, ESearchCase::CaseSensitive))
                return FString(Locale).Replace(TEXT("-"), TEXT("_"));
        return {};
    }

    FSoftObjectPath ResolveMaterial(const FStationPrint& Print, FStringView Language)
    {
        const FString Locale = LocaleFolder(Language);
        if (Locale.IsEmpty()) return FSoftObjectPath(Print.EnglishMaterial);
        const FString Name = Print.MaterialPrefix + Locale;
        return FSoftObjectPath(FString::Printf(TEXT("%s%s.%s"), Print.MaterialFolder, *Name, *Name));
    }

    FSoftObjectPath ResolveTexture(const TCHAR* Name, FStringView Language)
    {
        const FString Locale = LocaleFolder(Language);
        FString Folder(TEXT("/Game/FrontRooms/UnityImported/Textures/"));
        if (!Locale.IsEmpty()) Folder += TEXT("WorldText/") + Locale + TEXT("/Surfaces/Textures/");
        return FSoftObjectPath(FString::Printf(TEXT("%s%s.%s"), *Folder, Name, Name));
    }

    FSoftObjectPath ResolvePrintTexture(const TCHAR* Folder, const TCHAR* Name, FStringView Language)
    {
        const FString Locale = LocaleFolder(Language);
        const FString Localized = Locale.IsEmpty() ? FString{} : TEXT("WorldText/") + Locale + TEXT("/");
        return FSoftObjectPath(FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/%sPrint/%s/%s.%s"),
            *Localized, Folder, Name, Name));
    }

    FSoftObjectPath ResolveThreeChannelTexture(const FStationPrint& Print, FStringView Language, int32 Channel)
    {
        static constexpr TCHAR Suffixes[] = {TCHAR('A'), TCHAR('N'), TCHAR('S')};
        if (Channel < 0 || Channel >= UE_ARRAY_COUNT(Suffixes)) return {};
        const FString Name = FString::Printf(TEXT("%s_%c"), Print.TextureName, Suffixes[Channel]);
        return ResolveTexture(*Name, Language);
    }

    void ApplyPrintAt(const FStationPrint& Print, UStaticMeshComponent& MeshComponent, int32 Index,
        UMaterialInterface* Stock, FStringView Language)
    {
        if (!Stock || Stock->GetPathName() != Print.EnglishMaterial) return;

        UMaterialInterface* Current = MeshComponent.GetMaterial(Index);
        if (Current && Current != Stock &&
            !Current->GetOutermost()->GetName().StartsWith(Print.MaterialFolder, ESearchCase::CaseSensitive))
            return;

        UMaterialInterface* Selected = Stock;
        const FSoftObjectPath Path = ResolveMaterial(Print, Language);
        if (Path != FSoftObjectPath(Print.EnglishMaterial))
        {
            if (auto* Localized = Cast<UMaterialInterface>(Path.TryLoad())) Selected = Localized;
        }
        if (Current != Selected) MeshComponent.SetMaterial(Index, FrontRoomsSurfaceBinding::PrepareForDraw(Selected));
    }

    void ApplyPrint(const FStationPrint& Print, UStaticMeshComponent& MeshComponent, FStringView Language)
    {
        const UStaticMesh* Mesh = MeshComponent.GetStaticMesh();
        if (!Mesh) return;
        const int32 Index = MeshComponent.GetMaterialIndex(Print.Slot);
        const auto& Slots = Mesh->GetStaticMaterials();
        if (Slots.IsValidIndex(Index))
            ApplyPrintAt(Print, MeshComponent, Index, Slots[Index].MaterialInterface.Get(), Language);
    }
}

namespace FrontRoomsAlarmZoneCardArt
{
    FSoftObjectPath MaterialPath(FStringView Language) { return ResolveMaterial(AlarmZoneCard, Language); }

    FSoftObjectPath TexturePath(FStringView Language, int32 Channel)
    {
        static constexpr const TCHAR* Names[] = {TEXT("alarm_zone_card_albedo"), TEXT("alarm_zone_card_glow")};
        if (Channel < 0 || Channel >= UE_ARRAY_COUNT(Names)) return {};
        return ResolvePrintTexture(TEXT("AlarmTell"), Names[Channel], Language);
    }

    void Apply(UStaticMeshComponent& Card, FStringView Language) { ApplyPrint(AlarmZoneCard, Card, Language); }
}

namespace FrontRoomsSafetyPlacardArt
{
    FSoftObjectPath StairRescue::MaterialPath(FStringView Language) { return ResolveMaterial(RescueSign, Language); }

    FSoftObjectPath StairRescue::TexturePath(FStringView Language, int32 Channel)
    {
        static constexpr const TCHAR* Names[] = {TEXT("rescue_face_albedo"), TEXT("rescue_face_glow")};
        return Channel >= 0 && Channel < UE_ARRAY_COUNT(Names)
            ? ResolvePrintTexture(TEXT("Stair"), Names[Channel], Language) : FSoftObjectPath{};
    }

    UMaterialInterface* StairRescue::Load(FStringView Language)
    {
        if (auto* Localized = Cast<UMaterialInterface>(MaterialPath(Language).TryLoad()))
            return FrontRoomsSurfaceBinding::PrepareForDraw(Localized);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, EnglishMaterialPath));
    }

    FSoftObjectPath AlarmDoor::MaterialPath(FStringView Language) { return ResolveMaterial(AlarmPlacard, Language); }

    FSoftObjectPath AlarmDoor::TexturePath(FStringView Language, int32 Channel)
    {
        return Channel == 0 ? ResolvePrintTexture(TEXT("AlarmDoor"), TEXT("alarm_door_placard_albedo"), Language) : FSoftObjectPath{};
    }

    void AlarmDoor::Apply(UStaticMeshComponent& Placard, FStringView Language)
    {
        ApplyPrint(AlarmPlacard, Placard, Language);
    }
}

namespace FrontRoomsStationPaperArt
{
    FSoftObjectPath MaterialPath(FStringView Language)
    {
        return ResolveMaterial(StationPaper, StationPaperLanguage(Language));
    }

    FSoftObjectPath TexturePath(FStringView Language, int32 Channel)
    {
        if (Channel != 0) return {};
        Language = StationPaperLanguage(Language);
        if (Language.Equals(TEXTVIEW("zh-Hans"), ESearchCase::CaseSensitive))
            return FSoftObjectPath(TEXT("/Game/FrontRooms/RuntimeMaterials/Print/StationPaper/zh_Hans/Prop_StationPaper_A.Prop_StationPaper_A"));
        return ResolveTexture(StationPaper.TextureName, Language);
    }

    void Apply(UStaticMeshComponent& Paper, FStringView Language)
    {
        ApplyPrint(StationPaper, Paper, StationPaperLanguage(Language));
    }
}

namespace FrontRoomsStationKeyPlateArt
{
    FSoftObjectPath MaterialPath(FStringView Language) { return ResolveMaterial(KeyPlate, Language); }
    FSoftObjectPath TexturePath(FStringView Language) { return ResolveTexture(KeyPlate.TextureName, Language); }
    void Apply(UStaticMeshComponent& Plate, FStringView Language) { ApplyPrint(KeyPlate, Plate, Language); }
}

namespace FrontRoomsStationAnnunciatorArt
{
    FSoftObjectPath MaterialPath(FStringView Language) { return ResolveMaterial(Annunciator, Language); }
    FSoftObjectPath TexturePath(FStringView Language) { return ResolveTexture(Annunciator.TextureName, Language); }
    void Apply(UStaticMeshComponent& Panel, FStringView Language) { ApplyPrint(Annunciator, Panel, Language); }
}

namespace FrontRoomsStationBusinessHoursArt
{
    FSoftObjectPath MaterialPath(FStringView Language) { return ResolveMaterial(BusinessHours, Language); }

    FSoftObjectPath TexturePath(FStringView Language, int32 Channel)
    {
        return ResolveThreeChannelTexture(BusinessHours, Language, Channel);
    }

    void Apply(UStaticMeshComponent& Plate, FStringView Language)
    {
        // Entrance art owns the imported slot-0 override on the generated mesh.
        if (Plate.GetNumMaterials() != 1 || !Plate.GetMaterial(0)) return;
        auto* Stock = LoadObject<UMaterialInterface>(nullptr, EnglishMaterialPath, nullptr, LOAD_NoWarn);
        ApplyPrintAt(BusinessHours, Plate, 0, Stock, Language);
    }
}

namespace FrontRoomsWaitingPrintArt
{
    FSoftObjectPath NoSmoking::MaterialPath(FStringView Language) { return ResolveMaterial(NoSmokingSign, Language); }

    FSoftObjectPath NoSmoking::TexturePath(FStringView Language, int32 Channel)
    {
        return ResolveThreeChannelTexture(NoSmokingSign, Language, Channel);
    }

    FSoftObjectPath Magazine::MaterialPath(FStringView Language) { return ResolveMaterial(MagazineCover, Language); }

    FSoftObjectPath Magazine::TexturePath(FStringView Language, int32 Channel)
    {
        return Channel == 0 ? ResolveTexture(MagazineCover.TextureName, Language) : FSoftObjectPath{};
    }

    bool HasPrintedSlot(const UStaticMeshComponent& Part)
    {
        return Part.GetMaterialIndex(NoSmoking::SlotName) != INDEX_NONE ||
            Part.GetMaterialIndex(Magazine::SlotName) != INDEX_NONE;
    }

    void Apply(UStaticMeshComponent& Part, FStringView Language)
    {
        ApplyPrint(NoSmokingSign, Part, Language);
        ApplyPrint(MagazineCover, Part, Language);
    }
}
