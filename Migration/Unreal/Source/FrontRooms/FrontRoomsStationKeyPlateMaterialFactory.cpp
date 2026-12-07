#include "FrontRoomsStationKeyPlateMaterialFactory.h"

#if WITH_EDITOR
#include "FrontRoomsAlarmZoneCardArt.h"
#include "FrontRoomsSafetyPlacardArt.h"
#include "FrontRoomsStationAnnunciatorArt.h"
#include "FrontRoomsStationBusinessHoursArt.h"
#include "FrontRoomsStationKeyPlateArt.h"
#include "FrontRoomsStationPaperArt.h"
#include "FrontRoomsPrintAssets.h"
#include "FrontRoomsWaitingPrintArt.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "EditorFramework/AssetImportData.h"
#include "Containers/ArrayView.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "UObject/SoftObjectPath.h"

namespace FrontRoomsStationKeyPlateMaterialFactory
{
    namespace
    {
        struct FSource
        {
            const TCHAR* Language;
            const TCHAR* PngSha1[3];
        };

        // Unity 2472238a264878a0605becb3e54d2cc5e88e6bca. The zh-Hans full PNG is the source verified by the patch plan.
        constexpr FSource KeyPlateEnglish{TEXT("en"), {TEXT("42D6785EB69FAF394372C7E30B42550C2E9FDCBF")}};
        constexpr FSource KeyPlateLocales[] = {
            {TEXT("de"), {TEXT("7F5F79F3148591404FC186ECF88586D81C3F7ED4")}},
            {TEXT("es"), {TEXT("26B6E0D5DA8B7B092937F15218305091B5851DE0")}},
            {TEXT("fr"), {TEXT("FD4AAB774920DBA85830D42CD616F34B0ACE219E")}},
            {TEXT("ja"), {TEXT("5950CB8D912C744BD79C81735434458F84608B29")}},
            {TEXT("ko"), {TEXT("60D305B88C4B31C9AEC73ACDBC6BA32782F102F9")}},
            {TEXT("pt-BR"), {TEXT("E08EF5D559B3B918E2A84459A9BC3B71049D9D5F")}},
            {TEXT("ru"), {TEXT("8240CB5F1F3C8DCB9F2B2340D958B24BBD9F942A")}},
            {TEXT("zh-Hans"), {TEXT("9A09704CA51BF325C96D3CFABDCA90C22D9F152D")}},
            {TEXT("zh-Hant"), {TEXT("49E44770759462EC31919E6521E9F7645110236C")}}
        };
        constexpr FSource AnnunciatorEnglish{TEXT("en"), {TEXT("94B359A4D7324D9C16A61F8B7D34702A4CF29902")}};
        constexpr FSource AnnunciatorLocales[] = {
            {TEXT("de"), {TEXT("2F872FCC266880CC8D3362360B781BDB6A354B30")}},
            {TEXT("es"), {TEXT("C7D20BF4C97A34A67B51C542CC2082A9DFE6F15D")}},
            {TEXT("fr"), {TEXT("365BFFA4A7EC21263CC8D57645140C247E46EE4F")}},
            {TEXT("ja"), {TEXT("E78916503F843E1119A07AE17270BBE65800099F")}},
            {TEXT("ko"), {TEXT("E68E33FC7D96C36D511691B2CD5BE5C31E99F0A2")}},
            {TEXT("pt-BR"), {TEXT("417F127A5FEB31D717D74F807F9FCC14287E1300")}},
            {TEXT("ru"), {TEXT("7428D3B05B98C7153D52DFACDB2EE275E6CC8A89")}},
            {TEXT("zh-Hans"), {TEXT("530BB7C1CD082C7E94DE98A20D949FEE08FB3726")}},
            {TEXT("zh-Hant"), {TEXT("916876CC7CC6CFFCC03F21DB7D6EF75FD06758D8")}}
        };
        constexpr FSource BusinessEnglish{TEXT("en"), {TEXT("20D3A53EF2C57D6AF5F558612D2AB8E40A53EA97"), TEXT("1695DC08684D0BD2143B67C983340A3588479DA8"), TEXT("5C006F37969B4B7494B8C17A93CE4C18B5DAE340")}};
        constexpr FSource BusinessLocales[] = {
            {TEXT("de"), {TEXT("17C38B577E75BCE6B08D9B17E88D99AFA13A1FA8"), TEXT("072CDBC7143A47FAE5BD62A0736D6B5C57784AFD"), TEXT("30141F7C1EB0C87E3A1AC07E9A1EE9F61067B695")}},
            {TEXT("es"), {TEXT("4D9663FC1A9402BD0FF4EC5C80EA9219D0137851"), TEXT("919C746ADF7B18A84FE424D7B82648FBA40CB4B3"), TEXT("74D25EEF7C69321B10ED14111442F3D009FAA136")}},
            {TEXT("fr"), {TEXT("D78F11550D35288313E22C865E78B68CAB115B1D"), TEXT("39EE7A92EA0F2EE09A10A0D5CC81AA6274FBA324"), TEXT("9B227AA21F5A08D34D48AD497567AB590E087BB0")}},
            {TEXT("ja"), {TEXT("58C3847A017D257F4951A3211964004B522252D4"), TEXT("3B9EE2C3CD5CEC1E7DFE9A03D66F3C54B6EB9AE8"), TEXT("AC8378D386D49A5E6C5D362FAB1F02F1B75E5BC4")}},
            {TEXT("ko"), {TEXT("91278CE7FA6F8A259279AC9D8C7E68391B7F3DAE"), TEXT("C4002D718DA8F07B85D23AC3FDF8700BD5702A85"), TEXT("A07E8D32959834DF3D418224C4926DAD296CF945")}},
            {TEXT("pt-BR"), {TEXT("2D0E9C609E7FA2095BE4DBBD59A5EF0B9F1CD8F6"), TEXT("204CD46216181B17FB5C3D1731C127453C08FDE7"), TEXT("49DE45965F5EDEAADB7D0131697E9D667870AAB7")}},
            {TEXT("ru"), {TEXT("2577D2BD015CA25CF68A2508626740FAAA4D8FF7"), TEXT("A849D97D6C8FE931CB0C7415D9C93CC91F537156"), TEXT("3476999DE7DABC4F77864C546BB336D337004F9F")}},
            {TEXT("zh-Hans"), {TEXT("AE2E471826C3F085DADFE8DABB746AA4D027A754"), TEXT("6BE7BDAAE544C6051C879E2FEF2D99139EB65D82"), TEXT("967E2B243539B26E308DF336161BF84537F16B1F")}},
            {TEXT("zh-Hant"), {TEXT("8CB21EE2E2B6F1D956B781B5C6072DB745FADC4C"), TEXT("32A7E6DC4185B5533D317709A5B398B8490790B5"), TEXT("5B12D1FAD7749213FF023D8E04E6354CD4CC46D4")}}
        };
        // Unity 2472238a264878a0605becb3e54d2cc5e88e6bca, original WorldText swapped PNGs.
        constexpr FSource NoSmokingEnglish{TEXT("en"), {TEXT("FE7A341E24D47D31A207EA03F55ECBC7291D5A66"), TEXT("714190700661710445EAAFF2D25C1E72DF3AB856"), TEXT("B42A3542BAB6A730566441B3ECEEE2C15B643D32")}};
        constexpr FSource NoSmokingLocales[] = {
            {TEXT("de"), {TEXT("D960F9416202D929EA27885F1127246DAB27D6B6"), TEXT("3973CFA08E33BCAC2C0924C9D5E695A1BF5020CE"), TEXT("37C1099D4EFA9791E4D88E968144BF13BC404992")}},
            {TEXT("es"), {TEXT("A82FEE47ED37641DC8E6201C2894B4A2E059FD42"), TEXT("5AEDDF429F81A97F184E3C92A677498C6C77E87B"), TEXT("D68FC2AF145005BB98568355D4128C5F20F9FCE4")}},
            {TEXT("fr"), {TEXT("08FB228D1550CAFAA8CF02306439F351A35B1CE8"), TEXT("B69D0F3A1F654A3A5C0B9E75D0643E51512BB14B"), TEXT("5E8C50A7949B74B3F090F849AFB4FC648A9758C8")}},
            {TEXT("ja"), {TEXT("5A2FDF36BB526D8E82FE810DB0E671FA3B84A08F"), TEXT("6CA52709CA2DFEAEFA45376598716345A74A2280"), TEXT("710B5C6607AF6F6EF2E34B6E0710159630CEAEF3")}},
            {TEXT("ko"), {TEXT("CACBC065A64E6B1AD3FB242F4110D04F8C350AF7"), TEXT("38AF965B6C1EF3710A50698C115726DF79D7E4E3"), TEXT("9EECB7F8608A4ACBFF02BE30BF00E11716E7ABCB")}},
            {TEXT("pt-BR"), {TEXT("E7D89AFD75B4DFD2BA64A85977ED916FBE7F4157"), TEXT("E87F4E192AC5B3F12F6C8E4F5C6F33103909A52F"), TEXT("A212BF939D0FF9E77D17420B13392C89CAACD60D")}},
            {TEXT("ru"), {TEXT("5F74164E5C6D2157166B89EE72AF98084915CFE5"), TEXT("ADF61F6D919195E78831B8AA7BC8385BBAB7C505"), TEXT("6FD8D8212C739109F1195EE8AB33BCB7E4FDE287")}},
            {TEXT("zh-Hans"), {TEXT("57362B3BF6F73F2878CAE0A5DBDABDFC14754778"), TEXT("803F160C37FC8236425AB59F9AC8716AEE07E84F"), TEXT("7233F7891FA349474A95DAA705B002BD518D02AF")}},
            {TEXT("zh-Hant"), {TEXT("464F9FE039951C58CC6830AAF549A898C26402E6"), TEXT("AB53F838D034B83A125D78C60A0894E35BD911E5"), TEXT("2BC056F1DAAB5DD0666E8F3477ED0E7B7C8AC400")}}
        };
        constexpr FSource MagazineEnglish{TEXT("en"), {TEXT("3E286A419FFAB106C7488E25F1AB2E831EE15547")}};
        constexpr FSource MagazineLocales[] = {
            {TEXT("de"), {TEXT("41118A51A09B636F9654A5B8B91B5FCB5D2CB89B")}},
            {TEXT("es"), {TEXT("5E693BAB05A79423240BC9EBDA74FDDAA525FB3B")}},
            {TEXT("fr"), {TEXT("D083F086A9CB7F2D79AC95F6644029A226EFC838")}},
            {TEXT("ja"), {TEXT("C627736CFC2A5EC55EB6B3E3AD1A9100C57AE71B")}},
            {TEXT("ko"), {TEXT("B3D7A0A9451F8E501BA4E08893520697BDAADFF5")}},
            {TEXT("pt-BR"), {TEXT("450C2C8B27CE162DFF14BCF7C9DF0D6E9AC51DA0")}},
            {TEXT("ru"), {TEXT("F6E71D33E949C633028B85F2AE58978393FF4465")}},
            {TEXT("zh-Hans"), {TEXT("A6DC67FD59B08E5B0063AD511813B9171D46581B")}},
            {TEXT("zh-Hant"), {TEXT("8C21B684EC58E6E26599DA098EA35FC54C2C0CBC")}}
        };
        // Unity 2472238a264878a0605becb3e54d2cc5e88e6bca, exact printed colour and glow.
        constexpr FSource AlarmCardEnglish{TEXT("en"), {TEXT("24EA0AE52BBA33106F6C4AE821FBE9D519A60D27"), TEXT("1EBA86567DC76D7C969CD8F2BD3D57BD25200985")}};
        constexpr FSource AlarmCardLocales[] = {
            {TEXT("de"), {TEXT("7256AF896249BC8BCD063B4A241D5F2824730041"), TEXT("FC0314D6CE0189BE4E7F4C484B79D058820D0768")}},
            {TEXT("es"), {TEXT("4E2769D9B6736F0D1EF6DA547F7407FB6EAD0BC8"), TEXT("983A7C4152FFA696379BC3960D42B5E9AE7AB9AB")}},
            {TEXT("fr"), {TEXT("87C7B95E0B0C0155D08BFF9E9A3C97FFEEE21CA7"), TEXT("DDDA340FC2220543244CC1E15AF289B9BCCD287B")}},
            {TEXT("ja"), {TEXT("E5751DFD2C10A8E34AE90956C944A8C38BB6C681"), TEXT("CDB0F805C5DC2A75486CE4906452F491CF61E50C")}},
            {TEXT("ko"), {TEXT("310D28E6BF41B227F6451AAF404FC9D4058FDECE"), TEXT("3E31AFE576E67514A9B85D7B8AB1C251D50BDBD7")}},
            {TEXT("pt-BR"), {TEXT("AB4C16DC9F3393D9352ACDF2F3D4919B51D9755D"), TEXT("458C18FFF1C6C81D3B796CB70CB3040BED8D2889")}},
            {TEXT("ru"), {TEXT("AC726257595565C1CEB81648442DCC104C0AB4E3"), TEXT("58CD613154B9E3A1E4D1260F73B642561C101537")}},
            {TEXT("zh-Hans"), {TEXT("B87ECD48EC120A6DED5CBACDC0E521E0C634B404"), TEXT("B67A1B2A303247A48FA0D120FE0782DEEE3BA905")}},
            {TEXT("zh-Hant"), {TEXT("46836842F245C807CD3D97A41C4A458F32C137FC"), TEXT("0E75499A060C9BDD1E99BF9246CDBBE2DE3E828C")}}
        };
        // Unity 2472238a264878a0605becb3e54d2cc5e88e6bca, all full station-paper swaps.
        // The Simplified Chinese source provides a rect plan and authored mip tail instead of a full PNG.
        constexpr FSource PaperEnglish{TEXT("en"), {TEXT("74CBA6D1FD4C7A23C14F6B37200EA55BDFD456CA")}};
        constexpr FSource PaperFullLocales[] = {
            {TEXT("de"), {TEXT("B02A32318178B00E0110BBDB9F05F3A966B29116")}},
            {TEXT("es"), {TEXT("56D53A87855C1FBEAA204131F3C157853FB1ED2A")}},
            {TEXT("fr"), {TEXT("F93126AA5660BECBEB9007B473FECA6BCCEEE6EC")}},
            {TEXT("pt-BR"), {TEXT("22465A739CD9E47ED4C87300B9CF3193520C0D0E")}}
        };

        constexpr TCHAR PaperMipSha1[] = TEXT("FB234F217B07C00DC73FB97318809DE7F867C8FF");
        constexpr FSource PaperPatchedLocale{TEXT("zh-Hans"), {PaperMipSha1}};
        constexpr int32 PaperMipCount = 13;

        struct FPinnedPaperInput
        {
            const TCHAR* Path;
            const TCHAR* Sha1;
        };
        constexpr FPinnedPaperInput PaperPatchInputs[] = {
            {TEXT("Assets/Resources/WorldText/manifest.json"), TEXT("8C266E59CE587E4B8F7288E940DE3160BD15FE61")},
            {TEXT("Assets/Resources/Surfaces/Textures/Prop_StationPaper_A.png"), TEXT("74CBA6D1FD4C7A23C14F6B37200EA55BDFD456CA")},
            {TEXT("Assets/Resources/Surfaces/Textures/Prop_StationPaper_A.png.meta"), TEXT("037B40836DBBB157AAD1A2EF3D43049632566EF7")},
            {TEXT("Assets/Resources/WorldText/zh-Hans/Surfaces/Textures/Prop_StationPaper_A~patch.json"), TEXT("527E01256AEBCE676DCE401246F11B2D35F9FC0F")},
            {TEXT("Assets/Resources/WorldText/zh-Hans/Surfaces/Textures/Prop_StationPaper_A~patch0.png"), TEXT("FCFD30BFF20C23092FC9D2E7C9D3E0EC6306D7E1")},
            {TEXT("Assets/Resources/WorldText/zh-Hans/Surfaces/Textures/Prop_StationPaper_A~patch1.png"), TEXT("0FEE6824FB77D870D19B2ECFB684319C3359B7FB")},
            {TEXT("Assets/Resources/WorldText/zh-Hans/Surfaces/Textures/Prop_StationPaper_A~patchtail.png"), TEXT("0A74FC4B23BFE321FB0638EE17FE30F7A2244EE4")}
        };

        bool ReadPinnedFile(const FString& Filename, const TCHAR* Sha1, TArray64<uint8>& Bytes)
        {
            return FFileHelper::LoadFileToArray(Bytes, *Filename) &&
                FSHA1::HashBuffer(Bytes.GetData(), Bytes.Num()).ToString().Equals(Sha1, ESearchCase::IgnoreCase);
        }

        // Unity 2472238a264878a0605becb3e54d2cc5e88e6bca, original authored safety placard textures.
        constexpr FSource RescueEnglish{TEXT("en"), {TEXT("4671013A50DB43CEDF97B811978ACE3156262CDA"), TEXT("DED008D00FA3F4C7D091DFC688FD8A09C29D243E")}};
        constexpr FSource RescueLocales[] = {
            {TEXT("de"), {TEXT("D4E91D5F46B59FBB686FEB003D081E46DF9C3901"), TEXT("C328AACD1EAA31581F68915F23FDF4B5FD9A4CE4")}},
            {TEXT("es"), {TEXT("329F96E52AD34223B6EE3BF088556DF6E2A83F7A"), TEXT("195B635D26FBBBCDFC8489E91778BF7E8769C9A7")}},
            {TEXT("fr"), {TEXT("5CBBDB618399DCFCCE2585CCA68E38B2E6C1A1C0"), TEXT("35B91D9A0DBFB698F6A6BB66592424729DB463D1")}},
            {TEXT("ja"), {TEXT("FEF6295113D378976A693DE06DF86F53203AA45E"), TEXT("8B5CE0FFF375E350EC1BAF3509EE7BDC859AC94C")}},
            {TEXT("ko"), {TEXT("35E8CF95D711E1B1C7C6BD4F30A0B1C715CB0B48"), TEXT("1970EE3590818AF57673FE5841C778692FB446E1")}},
            {TEXT("pt-BR"), {TEXT("7B067C2ACF8434188620B23A36E372792E8B7B7A"), TEXT("F062C9920C82D2D8444B3F1E0ED650E647DC613F")}},
            {TEXT("ru"), {TEXT("6D403ADB1A2B1BAA0BE9CC0644FB20BD123C31BD"), TEXT("DC962081C8A0EBDE4F4021C9BA530678DE6913B3")}},
            {TEXT("zh-Hans"), {TEXT("41D8C4CFA13E60891F30563A07A3DA0AA1021DD0"), TEXT("6935A1458DB2E8B91E2785C219D6FE5D06BD773D")}},
            {TEXT("zh-Hant"), {TEXT("36292DA530B7B68915DE2F81E8B510ED1EEE9BCC"), TEXT("29EA6BB041F39F31F190913BFBB2922397322882")}}
        };
        constexpr FSource DoorPlacardEnglish{TEXT("en"), {TEXT("516991D38F394D20117D97AA2B8E59D96C9BFB79")}};
        constexpr FSource DoorPlacardLocales[] = {
            {TEXT("de"), {TEXT("A0D6D58586E98E18470B7752760CBC624F5ABD6B")}},
            {TEXT("es"), {TEXT("50FC368C44928B5D80953C57B80BE7DCA838E6B1")}},
            {TEXT("fr"), {TEXT("035A3905D9B117C359979B1621A1914BDB201ADF")}},
            {TEXT("ja"), {TEXT("9047AFCF90E70AE07C8DDD2E943CF2885C019295")}},
            {TEXT("ko"), {TEXT("B68C4FBE71671EE7AE018EE09927E7B44F2B9D40")}},
            {TEXT("pt-BR"), {TEXT("43E9A5DB262708B76768C977126B38B21AD84271")}},
            {TEXT("ru"), {TEXT("30479EB1CA4BD759EA309A0B9DAF55A4B7F14CFE")}},
            {TEXT("zh-Hans"), {TEXT("1378235E7DE504C415AF3407C182F5650E6F21AD")}},
            {TEXT("zh-Hant"), {TEXT("999A0B51B4DA99CA1F736AA2968697F6E6B55E39")}}
        };
        struct FChannel
        {
            const TCHAR* Png;
            bool bSrgb;
            TextureCompressionSettings Compression;
        };
        constexpr FChannel KeyPlateChannels[] = {
            {TEXT("Surfaces/Textures/Prop_StationKeyPlate_A.png"), true, TC_Default}
        };
        constexpr FChannel AnnunciatorChannels[] = {
            {TEXT("Surfaces/Textures/Prop_AnnunciatorLabel_A.png"), true, TC_Default}
        };
        constexpr FChannel BusinessChannels[] = {
            {TEXT("Surfaces/Textures/Prop_PlateBusinessHours_A.png"), true, TC_Default},
            {TEXT("Surfaces/Textures/Prop_PlateBusinessHours_N.png"), false, TC_Normalmap},
            {TEXT("Surfaces/Textures/Prop_PlateBusinessHours_S.png"), false, TC_Masks}
        };

        constexpr FChannel NoSmokingChannels[] = {
            {TEXT("Surfaces/Textures/Prop_SignNoSmoking_A.png"), true, TC_Default},
            {TEXT("Surfaces/Textures/Prop_SignNoSmoking_N.png"), false, TC_Normalmap},
            {TEXT("Surfaces/Textures/Prop_SignNoSmoking_S.png"), false, TC_Masks}
        };
        constexpr FChannel MagazineChannels[] = {
            {TEXT("Surfaces/Textures/Prop_MagazineCover_A.png"), true, TC_Default}
        };

        constexpr FChannel AlarmCardChannels[] = {
            {TEXT("Print/AlarmTell/alarm_zone_card_albedo.png"), true, TC_Default},
            {TEXT("Print/AlarmTell/alarm_zone_card_glow.png"), true, TC_Default}
        };

        constexpr FChannel PaperChannels[] = {
            {TEXT("Surfaces/Textures/Prop_StationPaper_A.png"), true, TC_Default}
        };

        constexpr FChannel RescueSignChannels[] = {
            {TEXT("Print/Stair/rescue_face_albedo.png"), true, TC_Default},
            {TEXT("Print/Stair/rescue_face_glow.png"), true, TC_Default}
        };
        constexpr FChannel AlarmPlacardChannels[] = {
            {TEXT("Print/AlarmDoor/alarm_door_placard_albedo.png"), true, TC_Default}
        };

        FSoftObjectPath KeyPlateTexture(FStringView Language, int32)
        {
            return FrontRoomsStationKeyPlateArt::TexturePath(Language);
        }

        FSoftObjectPath AnnunciatorTexture(FStringView Language, int32)
        {
            return FrontRoomsStationAnnunciatorArt::TexturePath(Language);
        }

        constexpr TCHAR AnnunciatorMaterialFolder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Print/AnnunciatorLabel/");
        struct FPrint
        {
            const TCHAR* Label;
            TConstArrayView<FChannel> Channels;
            FIntPoint SourceSize;
            const TCHAR* EnglishMaterial;
            const TCHAR* OutputFolder;
            const TCHAR* FingerprintVersion;
            FName FingerprintTag;
            const FSource& English;
            TConstArrayView<FSource> Locales;
            FSoftObjectPath (*TexturePath)(FStringView, int32);
            FSoftObjectPath (*MaterialPath)(FStringView);
        };

        const FPrint KeyPlate{
            TEXT("Station key-plate"), KeyPlateChannels, {2048, 1024},
            FrontRoomsStationKeyPlateArt::EnglishMaterialPath, TEXT("/Game/FrontRooms/RuntimeMaterials/Print/StationKeyPlate/"),
            TEXT("StationKeyPlate/1/"), FName(TEXT("FrontRoomsStationKeyPlateSource")), KeyPlateEnglish, KeyPlateLocales,
            KeyPlateTexture, FrontRoomsStationKeyPlateArt::MaterialPath
        };
        const FPrint Annunciator{
            TEXT("Annunciator label"), AnnunciatorChannels, {2048, 1024},
            FrontRoomsStationAnnunciatorArt::EnglishMaterialPath, AnnunciatorMaterialFolder,
            TEXT("AnnunciatorLabel/1/"), FName(TEXT("FrontRoomsAnnunciatorLabelSource")), AnnunciatorEnglish, AnnunciatorLocales,
            AnnunciatorTexture, FrontRoomsStationAnnunciatorArt::MaterialPath
        };
        const FPrint BusinessHours{
            TEXT("Business-hours plate"), BusinessChannels, {1832, 612},
            FrontRoomsStationBusinessHoursArt::EnglishMaterialPath, FrontRoomsStationBusinessHoursArt::MaterialFolder,
            TEXT("BusinessHours/1/"), FName(TEXT("FrontRoomsBusinessHoursPrintSource")), BusinessEnglish, BusinessLocales,
            FrontRoomsStationBusinessHoursArt::TexturePath, FrontRoomsStationBusinessHoursArt::MaterialPath
        };

        const FPrint NoSmoking{
            TEXT("No Smoking sign"), NoSmokingChannels, {1024, 256},
            FrontRoomsWaitingPrintArt::NoSmoking::EnglishMaterialPath, FrontRoomsWaitingPrintArt::NoSmoking::MaterialFolder,
            TEXT("SignNoSmoking/1/"), FName(TEXT("FrontRoomsNoSmokingPrintSource")), NoSmokingEnglish, NoSmokingLocales,
            FrontRoomsWaitingPrintArt::NoSmoking::TexturePath, FrontRoomsWaitingPrintArt::NoSmoking::MaterialPath
        };
        const FPrint Magazine{
            TEXT("Magazine cover"), MagazineChannels, {1024, 1024},
            FrontRoomsWaitingPrintArt::Magazine::EnglishMaterialPath, FrontRoomsWaitingPrintArt::Magazine::MaterialFolder,
            TEXT("MagazineCover/1/"), FName(TEXT("FrontRoomsMagazinePrintSource")), MagazineEnglish, MagazineLocales,
            FrontRoomsWaitingPrintArt::Magazine::TexturePath, FrontRoomsWaitingPrintArt::Magazine::MaterialPath
        };

        const FPrint AlarmCard{
            TEXT("ALARM ZONE card"), AlarmCardChannels, {2032, 1216},
            FrontRoomsAlarmZoneCardArt::EnglishMaterialPath, FrontRoomsAlarmZoneCardArt::MaterialFolder,
            TEXT("AlarmZoneCard/1/"), FName(TEXT("FrontRoomsAlarmZoneCardSource")), AlarmCardEnglish, AlarmCardLocales,
            FrontRoomsAlarmZoneCardArt::TexturePath, FrontRoomsAlarmZoneCardArt::MaterialPath
        };

        const FPrint StationPaper{
            TEXT("Station paper full swaps"), PaperChannels, {4096, 4096},
            FrontRoomsStationPaperArt::EnglishMaterialPath, FrontRoomsStationPaperArt::MaterialFolder,
            TEXT("StationPaper/1/"), FName(TEXT("FrontRoomsStationPaperSource")), PaperEnglish, PaperFullLocales,
            FrontRoomsStationPaperArt::TexturePath, FrontRoomsStationPaperArt::MaterialPath
        };

        const FPrint RescueSign{
            TEXT("stair rescue-assistance sign"), RescueSignChannels, {1880, 660},
            FrontRoomsSafetyPlacardArt::StairRescue::EnglishMaterialPath, FrontRoomsSafetyPlacardArt::StairRescue::MaterialFolder,
            TEXT("StairRescueFace/1/"), FName(TEXT("FrontRoomsStairRescueFaceSource")), RescueEnglish, RescueLocales,
            FrontRoomsSafetyPlacardArt::StairRescue::TexturePath, FrontRoomsSafetyPlacardArt::StairRescue::MaterialPath
        };
        const FPrint AlarmPlacard{
            TEXT("alarm-door placard"), AlarmPlacardChannels, {2048, 408},
            FrontRoomsSafetyPlacardArt::AlarmDoor::EnglishMaterialPath, FrontRoomsSafetyPlacardArt::AlarmDoor::MaterialFolder,
            TEXT("AlarmDoorPlacard/1/"), FName(TEXT("FrontRoomsAlarmDoorPlacardSource")), DoorPlacardEnglish, DoorPlacardLocales,
            FrontRoomsSafetyPlacardArt::AlarmDoor::TexturePath, FrontRoomsSafetyPlacardArt::AlarmDoor::MaterialPath
        };

        FString SourcePngPath(const FPrint& Print, const FSource& Source, const FChannel& Channel)
        {
            FString Path(TEXT("Assets/Resources/"));
            if (FCString::Strcmp(Source.Language, Print.English.Language) != 0)
                Path += FString(TEXT("WorldText/")) + Source.Language + TEXT("/");
            return Path + Channel.Png;
        }

        bool VerifyImport(const UTexture2D& Texture, const FString& RelativePng, const TArray64<uint8>& Original)
        {
            if (!Texture.AssetImportData) return false;
            const auto& Files = Texture.AssetImportData->GetSourceData().SourceFiles;
            if (Files.Num() != 1 || !Files[0].FileHash.IsValid()) return false;
            FString ImportPath = Files[0].RelativeFilename;
            FPaths::NormalizeFilename(ImportPath);
            return (ImportPath == RelativePng || ImportPath.EndsWith(TEXT("/") + RelativePng, ESearchCase::CaseSensitive)) &&
                LexToString(Files[0].FileHash).Equals(
                    FMD5::HashBytes(Original.GetData(), Original.Num()), ESearchCase::IgnoreCase);
        }

        bool VerifyPixels(UTexture2D& Texture, const TArray64<uint8>& Original, FIntPoint Size)
        {
            FImage Image;
            if (!FImageUtils::DecompressImage(Original.GetData(), Original.Num(), Image) ||
                Image.SizeX != Size.X || Image.SizeY != Size.Y || Image.NumSlices != 1)
                return false;
            Image.ChangeFormat(ERawImageFormat::BGRA8, Image.GammaSpace);
            TArray64<uint8> Pixels;
            return Texture.Source.IsValid() && Texture.Source.GetSizeX() == Image.SizeX &&
                Texture.Source.GetSizeY() == Image.SizeY && Texture.Source.GetNumSlices() == 1 &&
                Texture.Source.GetFormat() == TSF_BGRA8 && Texture.Source.GetMipData(Pixels, 0) &&
                Pixels.Num() == Image.RawData.Num() &&
                FMemory::Memcmp(Pixels.GetData(), Image.RawData.GetData(), Pixels.Num()) == 0;
        }

        UTexture2D* ReadTexture(const FPrint& Print, const FString& Root, const FSource& Source, int32 Index, FString& Error)
        {
            const FChannel& Channel = Print.Channels[Index];
            const FString RelativePng = SourcePngPath(Print, Source, Channel);
            const FString Filename = Root / RelativePng;
            TArray64<uint8> Original;
            if (!FFileHelper::LoadFileToArray(Original, *Filename) ||
                !FSHA1::HashBuffer(Original.GetData(), Original.Num()).ToString().Equals(
                    Source.PngSha1[Index], ESearchCase::IgnoreCase))
            {
                Error = FString::Printf(TEXT("%s PNG differs from pinned Unity source: %s"), Print.Label, *Filename);
                return nullptr;
            }
            const auto Path = Print.TexturePath(Source.Language, Index);
            auto* Texture = Cast<UTexture2D>(Path.TryLoad());
            if (!Texture || Texture->GetPathName() != Path.ToString() || Texture->SRGB != Channel.bSrgb ||
                Texture->CompressionSettings != Channel.Compression || !VerifyImport(*Texture, RelativePng, Original) ||
                !VerifyPixels(*Texture, Original, Print.SourceSize))
            {
                Error = FString::Printf(TEXT("The admitted %s texture differs from its original PNG: %s"), Print.Label, *Path.ToString());
                return nullptr;
            }
            TArray<FString> ImportSettings;
            if (!FFileHelper::LoadFileToStringArray(ImportSettings, *(Filename + TEXT(".meta"))) ||
                !ImportSettings.Contains(TEXT("  streamingMipmaps: 0")) ||
                !ImportSettings.Contains(TEXT("    enableMipMap: 1")) ||
                !ImportSettings.Contains(TEXT("    mipMapMode: 0")))
            {
                Error = FString::Printf(TEXT("Expected non-streamed mipmaps on the Unity %s: %s"), Print.Label, *Filename);
                return nullptr;
            }
            return Texture;
        }

        bool SameTextureSettings(const UTexture2D& A, const UTexture2D& B, bool bAuthoredMips = false)
        {
            return A.SRGB == B.SRGB && A.CompressionSettings == B.CompressionSettings &&
                A.CompressionNoAlpha == B.CompressionNoAlpha && A.CompressionQuality == B.CompressionQuality &&
                A.bFlipGreenChannel == B.bFlipGreenChannel && A.VirtualTextureStreaming == B.VirtualTextureStreaming &&
                A.LODGroup == B.LODGroup && A.LODBias == B.LODBias && A.Filter == B.Filter &&
                A.AddressX == B.AddressX && A.AddressY == B.AddressY && A.PowerOfTwoMode == B.PowerOfTwoMode &&
                (bAuthoredMips ? B.MipGenSettings == TMGS_LeaveExistingMips : A.MipGenSettings == B.MipGenSettings) &&
                A.MaxTextureSize == B.MaxTextureSize &&
                A.AdjustBrightness == B.AdjustBrightness && A.AdjustBrightnessCurve == B.AdjustBrightnessCurve &&
                A.AdjustVibrance == B.AdjustVibrance && A.AdjustSaturation == B.AdjustSaturation &&
                A.AdjustRGBCurve == B.AdjustRGBCurve && A.AdjustHue == B.AdjustHue &&
                A.AdjustMinAlpha == B.AdjustMinAlpha && A.AdjustMaxAlpha == B.AdjustMaxAlpha;
        }

        UMaterialExpressionTextureSample* FindPlateSample(UMaterial& Material, const UTexture2D& Texture)
        {
            UMaterialExpressionTextureSample* Sample = nullptr;
            for (UMaterialExpression* Expression : Material.GetExpressions())
            {
                const auto* TextureExpression = Cast<UMaterialExpressionTextureBase>(Expression);
                if (!TextureExpression || TextureExpression->Texture != &Texture) continue;
                if (Sample || TextureExpression->GetClass() != UMaterialExpressionTextureSample::StaticClass())
                    return nullptr;
                Sample = CastChecked<UMaterialExpressionTextureSample>(Expression);
            }
            return Sample;
        }

        using FTextureSwaps = TMap<const UTexture2D*, UTexture2D*>;
        using FExpressionCopies = TMap<const UMaterialExpression*, const UMaterialExpression*>;

        bool SameInput(const FExpressionInput* Stock, const FExpressionInput* Copy, const FExpressionCopies& Copies)
        {
            if (!Stock || !Copy) return Stock == Copy;
            if (Stock->Expression && !Copies.Contains(Stock->Expression)) return false;
            return Copies.FindRef(Stock->Expression) == Copy->Expression && Stock->OutputIndex == Copy->OutputIndex &&
                Stock->Mask == Copy->Mask && Stock->MaskR == Copy->MaskR && Stock->MaskG == Copy->MaskG &&
                Stock->MaskB == Copy->MaskB && Stock->MaskA == Copy->MaskA;
        }

        bool SameGraph(UMaterial& Stock, UMaterial& Copy, const FTextureSwaps& Swaps)
        {
            const auto StockExpressions = Stock.GetExpressions();
            const auto CopyExpressions = Copy.GetExpressions();
            if (StockExpressions.Num() != CopyExpressions.Num() || Stock.MaterialDomain != Copy.MaterialDomain ||
                Stock.GetBlendMode() != Copy.GetBlendMode() || Stock.GetShadingModels() != Copy.GetShadingModels() ||
                Stock.IsTwoSided() != Copy.IsTwoSided())
                return false;

            FExpressionCopies Copies;
            for (int32 Index = 0; Index < StockExpressions.Num(); ++Index)
            {
                const UMaterialExpression* A = StockExpressions[Index];
                const UMaterialExpression* B = CopyExpressions[Index];
                if (!A || !B || A == B || A->GetClass() != B->GetClass() || A->GetFName() != B->GetFName())
                    return false;
                Copies.Add(A, B);
                if (const auto* Original = Cast<UMaterialExpressionTextureBase>(A))
                {
                    const auto* Duplicate = CastChecked<UMaterialExpressionTextureBase>(B);
                    const UTexture* Expected = Original->Texture.Get();
                    if (auto* Replacement = Swaps.FindRef(Cast<UTexture2D>(Expected))) Expected = Replacement;
                    if (Duplicate->Texture != Expected || Duplicate->SamplerType != Original->SamplerType) return false;
                }
                if (const auto* Original = Cast<UMaterialExpressionTextureSample>(A))
                {
                    const auto* Duplicate = CastChecked<UMaterialExpressionTextureSample>(B);
                    if (Duplicate->MipValueMode != Original->MipValueMode ||
                        Duplicate->SamplerSource != Original->SamplerSource ||
                        Duplicate->GatherMode != Original->GatherMode ||
                        Duplicate->AutomaticViewMipBias != Original->AutomaticViewMipBias ||
                        Duplicate->ConstCoordinate != Original->ConstCoordinate ||
                        Duplicate->ConstMipValue != Original->ConstMipValue)
                        return false;
                }
                if (const auto* Original = Cast<UMaterialExpressionCustom>(A))
                {
                    const auto* Duplicate = CastChecked<UMaterialExpressionCustom>(B);
                    if (Duplicate->Code != Original->Code || Duplicate->OutputType != Original->OutputType) return false;
                }
            }
            for (int32 Index = 0; Index < StockExpressions.Num(); ++Index)
            {
                FExpressionInputIterator Original(StockExpressions[Index]);
                FExpressionInputIterator Localized(CopyExpressions[Index]);
                for (; Original && Localized; ++Original, ++Localized)
                    if (!SameInput(Original.Input, Localized.Input, Copies)) return false;
                if (static_cast<bool>(Original) != static_cast<bool>(Localized)) return false;
            }
            for (int32 Index = MP_BaseColor; Index < MP_MAX; ++Index)
            {
                const auto Property = static_cast<EMaterialProperty>(Index);
                if (!SameInput(Stock.GetExpressionInputForProperty(Property), Copy.GetExpressionInputForProperty(Property), Copies))
                    return false;
            }
            return true;
        }

        bool FixPrintMipResidency(UTexture2D& Texture, int32& Saved, FString& Error)
        {
            const bool bMissingMipChain = Texture.MipGenSettings == TMGS_NoMipmaps;
            if (Texture.NeverStream && !bMissingMipChain) return true;

            // Match Unity's box-filtered, non-streamed print atlas without changing the source pixels or UVs.
            Texture.PreEditChange(nullptr);
            Texture.NeverStream = true;
            if (bMissingMipChain) Texture.MipGenSettings = TMGS_SimpleAverage;
            Texture.PostEditChange();
            UPackage* Package = Texture.GetOutermost();
            Package->MarkPackageDirty();
            const FString Filename = FPackageName::LongPackageNameToFilename(
                Package->GetName(), FPackageName::GetAssetPackageExtension());
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            if (!UPackage::SavePackage(Package, &Texture, *Filename, Args))
            {
                Error = FString::Printf(TEXT("Could not save original print mip settings: %s"), *Texture.GetPathName());
                return false;
            }
            ++Saved;
            return true;
        }

        bool SaveVariant(UMaterial& Material, FName FingerprintTag, const FString& Fingerprint)
        {
            auto* Package = Material.GetOutermost();
            Package->GetMetaData().SetValue(&Material, FingerprintTag, *Fingerprint);
            Material.SetFlags(RF_Public | RF_Standalone);
            Package->MarkPackageDirty();
            const FString Filename = FPackageName::LongPackageNameToFilename(
                Package->GetName(), FPackageName::GetAssetPackageExtension());
            if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true)) return false;
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            if (!UPackage::SavePackage(Package, &Material, *Filename, Args)) return false;
            FAssetRegistryModule::AssetCreated(&Material);
            return true;
        }
    }

    static bool BakePrint(const FPrint& Print, const FString& UnityRoot, FString& Error, UTexture2D* AuthoredCopy = nullptr)
    {
        const FString Root = FPaths::ConvertRelativePathToFull(UnityRoot);
        if (AuthoredCopy && (Print.Channels.Num() != 1 || Print.Locales.Num() != 1 ||
            FSoftObjectPath(AuthoredCopy) != Print.TexturePath(Print.Locales[0].Language, 0)))
        {
            Error = TEXT("The authored mip chain does not match one exact print channel and locale.");
            return false;
        }
        auto* Base = LoadObject<UMaterial>(nullptr, Print.EnglishMaterial);
        if (!Base || Base->GetPathName() != Print.EnglishMaterial)
        {
            Error = FString::Printf(TEXT("The native English %s material is missing."), Print.Label);
            return false;
        }

        TArray<UTexture2D*, TInlineAllocator<3>> EnglishTextures;
        for (int32 Channel = 0; Channel < Print.Channels.Num(); ++Channel)
        {
            auto* Texture = ReadTexture(Print, Root, Print.English, Channel, Error);
            if (!Texture) return false;
            const auto* Sample = FindPlateSample(*Base, *Texture);
            if (!Sample || Sample->TextureObject.Expression ||
                Sample->SamplerType != MaterialExpressionUtils::GetSamplerTypeForTexture(Texture))
            {
                Error = FString::Printf(TEXT("The native %s must have one unparameterized sample of %s."),
                    Print.Label, Print.Channels[Channel].Png);
                return false;
            }
            EnglishTextures.Add(Texture);
        }

        struct FEntry
        {
            FSoftObjectPath Path;
            FString Fingerprint;
            FTextureSwaps Swaps;
            UMaterial* Material = nullptr;
        };
        TArray<FEntry> Entries;
        Entries.SetNum(Print.Locales.Num());
        TSet<FSoftObjectPath> Outputs;
        const FString BaseFingerprint = FString(Print.FingerprintVersion) + Base->GetLightingGuid().ToString();
        for (int32 Index = 0; Index < Entries.Num(); ++Index)
        {
            const FSource& Source = Print.Locales[Index];
            FEntry& Entry = Entries[Index];
            Entry.Fingerprint = BaseFingerprint;
            for (int32 Channel = 0; Channel < Print.Channels.Num(); ++Channel)
            {
                auto* Texture = AuthoredCopy ? AuthoredCopy : ReadTexture(Print, Root, Source, Channel, Error);
                if (!Texture) return false;
                const auto* Stock = EnglishTextures[Channel];
                if (!SameTextureSettings(*Stock, *Texture, AuthoredCopy != nullptr) ||
                    MaterialExpressionUtils::GetSamplerTypeForTexture(Texture) !=
                        MaterialExpressionUtils::GetSamplerTypeForTexture(Stock))
                {
                    Error = FString::Printf(TEXT("%s texture settings differ from the native print: %s, %s"),
                        Print.Label, Source.Language, Print.Channels[Channel].Png);
                    return false;
                }
                Entry.Swaps.Add(Stock, Texture);
                Entry.Fingerprint += FString(TEXT("/")) + Print.English.PngSha1[Channel] + TEXT("/") + Source.PngSha1[Channel];
            }

            Entry.Path = Print.MaterialPath(Source.Language);
            if (!Entry.Path.GetLongPackageName().StartsWith(Print.OutputFolder, ESearchCase::CaseSensitive) ||
                Outputs.Contains(Entry.Path))
            {
                Error = FString::Printf(TEXT("Invalid or duplicate %s material destination: %s"), Print.Label, *Entry.Path.ToString());
                return false;
            }
            Outputs.Add(Entry.Path);
            if (FPackageName::DoesPackageExist(Entry.Path.GetLongPackageName()))
            {
                Entry.Material = Cast<UMaterial>(Entry.Path.TryLoad());
                if (!Entry.Material || Entry.Material->GetPathName() != Entry.Path.ToString() ||
                    Entry.Fingerprint != Entry.Material->GetOutermost()->GetMetaData().GetValue(Entry.Material, Print.FingerprintTag) ||
                    !SameGraph(*Base, *Entry.Material, Entry.Swaps))
                {
                    Error = FString::Printf(TEXT("Existing localized %s material differs from its bake: %s"), Print.Label, *Entry.Path.ToString());
                    return false;
                }
            }
            else if (Entry.Path.ResolveObject())
            {
                Error = FString::Printf(TEXT("Unexpected unsaved %s material at %s"), Print.Label, *Entry.Path.ToString());
                return false;
            }
        }

        int32 SavedTextures = 0;
        for (auto* Texture : EnglishTextures)
            if (!FixPrintMipResidency(*Texture, SavedTextures, Error)) return false;
        for (const FEntry& Entry : Entries)
            for (const auto* Stock : EnglishTextures)
                if (!FixPrintMipResidency(*Entry.Swaps.FindChecked(Stock), SavedTextures, Error)) return false;
        UE_LOG(LogTemp, Display, TEXT("%s texture residency: %d checked, %d saved."),
            Print.Label, EnglishTextures.Num() * (1 + Entries.Num()), SavedTextures);

        int32 Saved = 0;
        for (int32 Index = 0; Index < Entries.Num(); ++Index)
        {
            FEntry& Entry = Entries[Index];
            if (Entry.Material) continue;
            Entry.Material = DuplicateObject<UMaterial>(Base, CreatePackage(*Entry.Path.GetLongPackageName()),
                FName(*Entry.Path.GetAssetName()));
            if (!Entry.Material)
            {
                Error = FString::Printf(TEXT("Could not duplicate the native %s material."), Print.Label);
                return false;
            }
            Entry.Material->PreEditChange(nullptr);
            for (const auto& Swap : Entry.Swaps)
            {
                auto* Sample = FindPlateSample(*Entry.Material, *Swap.Key);
                if (!Sample)
                {
                    Error = FString::Printf(TEXT("Could not duplicate a native %s texture sample for %s"),
                        Print.Label, Print.Locales[Index].Language);
                    return false;
                }
                Sample->Texture = Swap.Value;
            }
            Entry.Material->PostEditChange();
            if (!SameGraph(*Base, *Entry.Material, Entry.Swaps) ||
                !SaveVariant(*Entry.Material, Print.FingerprintTag, Entry.Fingerprint))
            {
                Error = FString::Printf(TEXT("Could not save the equivalent %s graph: %s"), Print.Label, Print.Locales[Index].Language);
                return false;
            }
            ++Saved;
        }
        UE_LOG(LogTemp, Display, TEXT("%s materials: %d checked, %d saved."), Print.Label, Print.Locales.Num(), Saved);
        return true;
    }

    bool Bake(const FString& UnityRoot, FString& Error)
    {
        return BakePrint(KeyPlate, UnityRoot, Error);
    }

    bool BakeAnnunciator(const FString& UnityRoot, FString& Error)
    {
        return BakePrint(Annunciator, UnityRoot, Error);
    }

    bool BakeBusinessHours(const FString& UnityRoot, FString& Error)
    {
        return BakePrint(BusinessHours, UnityRoot, Error);
    }

    bool BakeWaitingPrints(const FString& UnityRoot, FString& Error)
    {
        return BakePrint(NoSmoking, UnityRoot, Error) && BakePrint(Magazine, UnityRoot, Error);
    }

    bool BakeAlarmZoneCards(const FString& UnityRoot, FString& Error)
    {
        return BakePrint(AlarmCard, UnityRoot, Error);
    }

    bool BakeSecondarySafetyPlacards(const FString& UnityRoot, FString& Error)
    {
        return BakePrint(RescueSign, UnityRoot, Error) && BakePrint(AlarmPlacard, UnityRoot, Error);
    }

    bool BakeStationPaperFullSwaps(const FString& UnityRoot, FString& Error)
    {
        return BakePrint(StationPaper, UnityRoot, Error);
    }


    static bool BakeAuthoredMips(const FString& PayloadRoot, const TCHAR* Label, const TCHAR* IndexSha1,
        const TCHAR* OutputFolder, FName SourceTag, TConstArrayView<const TCHAR*> Locales,
        TConstArrayView<const TCHAR*> Channels, TConstArrayView<const TCHAR*> Materials, FString& Error)
    {
        constexpr TCHAR SourceVersion[] = TEXT("2472238a264878a0605becb3e54d2cc5e88e6bca");
        const int32 NumChannels = Channels.Num();
        const int32 NumRows = Locales.Num() * NumChannels;
        const FString Root = FPaths::ConvertRelativePathToFull(PayloadRoot);

        TArray64<uint8> Bytes;
        if (!ReadPinnedFile(Root / TEXT("index.tsv"), IndexSha1, Bytes))
        {
            Error = FString::Printf(TEXT("%s: the texture index differs from the audited Unity DX12 mip export."), Label);
            return false;
        }
        FString Index;
        FFileHelper::BufferToString(Index, Bytes.GetData(), static_cast<int32>(Bytes.Num()));
        TArray<FString> Rows;
        Index.ParseIntoArrayLines(Rows);
        if (Rows.Num() != NumRows)
        {
            Error = FString::Printf(TEXT("%s: the texture index is incomplete."), Label);
            return false;
        }

        TArray<UTexture2D*> Stock;
        Stock.SetNumZeroed(NumChannels);
        for (int32 Channel = 0; Channel < NumChannels; ++Channel)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/%s.%s"),
                Channels[Channel], Channels[Channel]);
            Stock[Channel] = LoadObject<UTexture2D>(nullptr, *Path);
            if (!Stock[Channel])
            {
                Error = FString::Printf(TEXT("%s: the English texture is missing: %s"), Label, *Path);
                return false;
            }
        }

        TArray<UMaterial*> Bases;
        for (const TCHAR* Name : Materials)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), Name, Name);
            auto* Material = LoadObject<UMaterial>(nullptr, *Path);
            if (!Material)
            {
                Error = FString::Printf(TEXT("%s: the English material is missing: %s"), Label, *Path);
                return false;
            }
            Bases.Add(Material);
        }

        int32 Saved = 0;
        for (int32 Language = 0; Language < Locales.Num(); ++Language)
        {
            const FString Locale(Locales[Language]);
            const FString Folder = FString(OutputFolder) + Locale.Replace(TEXT("-"), TEXT("_"));
            FTextureSwaps Swaps;
            FString BakeIdentity = FString(SourceVersion) + TEXT("/") + Label + TEXT("/2/");
            for (int32 Channel = 0; Channel < NumChannels; ++Channel)
            {
                TArray<FString> Columns;
                Rows[Language * NumChannels + Channel].ParseIntoArray(Columns, TEXT("\t"), false);
                const FString Filename = Locale + TEXT("_") + Channels[Channel] + TEXT(".bgra");
                const auto& Texture = *Stock[Channel];
                if (Columns.Num() != 7 || Columns[0] != Locale || Columns[1] != Channels[Channel] ||
                    FCString::Atoi(*Columns[2]) != Texture.Source.GetSizeX() ||
                    FCString::Atoi(*Columns[3]) != Texture.Source.GetSizeY() ||
                    (Columns[5] == TEXT("1")) != Texture.SRGB ||
                    !ReadPinnedFile(Root / Filename, *Columns[6], Bytes))
                {
                    Error = FString::Printf(TEXT("%s: the mip payload differs from the native stock texture: %s"), Label, *Filename);
                    return false;
                }
                const FString Name = Channels[Channel];
                const auto Path = FSoftObjectPath(Folder / Name + TEXT(".") + Name);
                const FString Identity = FString(SourceVersion) + TEXT("/") + Label + TEXT("/2/") + Columns[6];
                auto* Localized = FrontRoomsPrintAssets::CommitAuthored2DMips(Texture, Path, Bytes,
                    FCString::Atoi(*Columns[4]), Identity, Error);
                if (!Localized) return false;
                Swaps.Add(&Texture, Localized);
                BakeIdentity += Columns[6] + TEXT("/");
            }

            for (int32 MaterialIndex = 0; MaterialIndex < Bases.Num(); ++MaterialIndex)
            {
                auto* Base = Bases[MaterialIndex];
                const FString Name = Materials[MaterialIndex];
                const FString Identity = BakeIdentity + Base->GetLightingGuid().ToString();
                const auto Destination = FSoftObjectPath(Folder / Name + TEXT(".") + Name);
                if (FPackageName::DoesPackageExist(Destination.GetLongPackageName()))
                {
                    auto* Existing = Cast<UMaterial>(Destination.TryLoad());
                    if (!Existing || Identity != Existing->GetOutermost()->GetMetaData().GetValue(Existing, SourceTag) ||
                        !SameGraph(*Base, *Existing, Swaps))
                    {
                        Error = FString::Printf(TEXT("%s: the generated material differs from its source: %s."),
                            Label, *Destination.ToString());
                        return false;
                    }
                    continue;
                }

                auto* Copy = DuplicateObject<UMaterial>(Base, CreatePackage(*Destination.GetLongPackageName()), FName(*Name));
                if (!Copy)
                {
                    Error = FString::Printf(TEXT("%s: could not duplicate the native material: %s."), Label, *Name);
                    return false;
                }
                Copy->PreEditChange(nullptr);
                int32 Reassigned = 0;
                for (UMaterialExpression* Expression : Copy->GetExpressions())
                {
                    auto* Sample = Cast<UMaterialExpressionTextureBase>(Expression);
                    if (auto* Replacement = Sample ? Swaps.FindRef(Cast<UTexture2D>(Sample->Texture.Get())) : nullptr)
                    {
                        Sample->Texture = Replacement;
                        ++Reassigned;
                    }
                }
                Copy->PostEditChange();
                if (!Reassigned || !SameGraph(*Base, *Copy, Swaps) || !SaveVariant(*Copy, SourceTag, Identity))
                {
                    Error = FString::Printf(TEXT("%s: could not save the native material graph: %s."),
                        Label, *Destination.ToString());
                    return false;
                }
                ++Saved;
            }
        }
        UE_LOG(LogTemp, Display, TEXT("%s prints: %d complete mip chains and %d native material variants checked, %d materials saved."),
            Label, NumRows, Locales.Num() * Materials.Num(), Saved);
        return true;
    }

    bool BakeExitSign(const FString& PayloadRoot, FString& Error)
    {
        constexpr const TCHAR* Locales[] = { TEXT("en"), TEXT("de"), TEXT("es"), TEXT("fr"), TEXT("ja"),
            TEXT("ko"), TEXT("pt-BR"), TEXT("ru"), TEXT("zh-Hans"), TEXT("zh-Hant") };
        constexpr const TCHAR* Channels[] = {
            TEXT("ExitSign_Diffuser_A"), TEXT("ExitSign_Diffuser_E"),
            TEXT("ExitSign_Diffuser_F"), TEXT("ExitSign_Diffuser_S"),
            TEXT("ExitSign_Face_A"), TEXT("ExitSign_Face_N"), TEXT("ExitSign_Face_S") };
        constexpr const TCHAR* Materials[] = { TEXT("M_ExitSign_Diffuser"),
            TEXT("M_ExitSign_Diffuser_Dead"), TEXT("M_ExitSign_Face") };
        return BakeAuthoredMips(PayloadRoot, TEXT("EXIT"), TEXT("52D8357AD0474FD994451003BD6E51F24A689069"),
            TEXT("/Game/FrontRooms/RuntimeMaterials/Print/ExitSign/"), FName(TEXT("FrontRoomsExitSignPrintSource")),
            Locales, Channels, Materials, Error);
    }

    bool BakeKeyTagNo(const FString& PayloadRoot, FString& Error)
    {
        constexpr const TCHAR* Locales[] = { TEXT("en"), TEXT("zh-Hans") };
        constexpr const TCHAR* Channels[] = { TEXT("Prop_KeyTagNo_A"), TEXT("Prop_KeyTagNo_S") };
        constexpr const TCHAR* Materials[] = { TEXT("M_Prop_KeyTagNo") };
        return BakeAuthoredMips(PayloadRoot, TEXT("STAIR A"), TEXT("72D2CACC7D8E08E566C3F8406BD8A388441F6349"),
            TEXT("/Game/FrontRooms/RuntimeMaterials/Print/KeyTagNo/"), FName(TEXT("FrontRoomsKeyTagPrintSource")),
            Locales, Channels, Materials, Error);
    }

    bool BakeStationPaperZhHans(const FString& UnityRoot, const FString& MipPayload, FString& Error)
    {
        TArray64<uint8> Bytes;
        for (const FPinnedPaperInput& Source : PaperPatchInputs)
        {
            if (!ReadPinnedFile(UnityRoot / Source.Path, Source.Sha1, Bytes))
            {
                Error = FString::Printf(TEXT("Station paper input differs from pinned Unity source: %s"), Source.Path);
                return false;
            }
        }
        if (!ReadPinnedFile(MipPayload, PaperMipSha1, Bytes) || Bytes.Num() != 89478484)
        {
            Error = TEXT("Station paper mip payload does not match the audited BGRA8 composition and original mip tail.");
            return false;
        }

        const auto* English = ReadTexture(StationPaper, UnityRoot, PaperEnglish, 0, Error);
        if (!English) return false;
        const FString Identity = FString(TEXT("2472238a264878a0605becb3e54d2cc5e88e6bca/StationPaper/")) + PaperMipSha1;
        auto* Texture = FrontRoomsPrintAssets::CommitAuthored2DMips(*English,
            StationPaper.TexturePath(PaperPatchedLocale.Language, 0), Bytes, PaperMipCount, Identity, Error);
        if (!Texture) return false;

        FPrint Patched = StationPaper;
        Patched.Locales = MakeArrayView(&PaperPatchedLocale, 1);
        return BakePrint(Patched, UnityRoot, Error, Texture);
    }
}
#endif
