#include "FrontRoomsStationPlanArt.h"

#include "Engine/Texture2D.h"

namespace FrontRoomsStationPlanArt
{
    namespace
    {
        struct FLocale
        {
            const TCHAR* Code;
            const TCHAR* Folder;
        };

        constexpr FLocale Locales[] = {
            {TEXT("de"), TEXT("de")}, {TEXT("es"), TEXT("es")}, {TEXT("fr"), TEXT("fr")},
            {TEXT("ja"), TEXT("ja")}, {TEXT("ko"), TEXT("ko")}, {TEXT("pt-BR"), TEXT("pt_BR")},
            {TEXT("ru"), TEXT("ru")}, {TEXT("zh-Hans"), TEXT("zh_Hans")}, {TEXT("zh-Hant"), TEXT("zh_Hant")}
        };

        const TCHAR* AssetName(bool bExitLocked, ELayer Layer)
        {
            if (Layer == ELayer::Emission)
                return bExitLocked ? TEXT("Prop_EvacPlan_E_Room") : TEXT("Prop_EvacPlan_E_RoomPhase0");
            return bExitLocked ? TEXT("Prop_EvacPlan_A_Room") : TEXT("Prop_EvacPlan_A_RoomPhase0");
        }

        FSoftObjectPath MakePath(const FString& Directory, bool bExitLocked, ELayer Layer)
        {
            const TCHAR* Name = AssetName(bExitLocked, Layer);
            return FSoftObjectPath(FString::Printf(TEXT("%s/%s.%s"), *Directory, Name, Name));
        }

        UTexture2D* LoadTexture(const FSoftObjectPath& Path)
        {
            return Path.IsNull() ? nullptr : Cast<UTexture2D>(Path.TryLoad());
        }
    }

    FSoftObjectPath EnglishPath(bool bExitLocked, ELayer Layer)
    {
        return MakePath(TEXT("/Game/FrontRooms/UnityImported/Textures"), bExitLocked, Layer);
    }

    FSoftObjectPath LocalizedPath(FStringView Locale, bool bExitLocked, ELayer Layer)
    {
        for (const FLocale& Candidate : Locales)
            if (Locale.Equals(Candidate.Code, ESearchCase::CaseSensitive))
                return MakePath(FString(TEXT("/Game/FrontRooms/RuntimeMaterials/Print/StationPlan/")) + Candidate.Folder,
                    bExitLocked, Layer);
        return {};
    }

    UTexture2D* Load(FStringView Locale, bool bExitLocked, ELayer Layer)
    {
        if (auto* Localized = LoadTexture(LocalizedPath(Locale, bExitLocked, Layer))) return Localized;
        return LoadTexture(EnglishPath(bExitLocked, Layer));
    }
}
