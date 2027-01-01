#include "FrontRoomsRoomAssets.h"
#include "FrontRoomsPropForms.h"

#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsLostSheetPaperMaterial.h"
#include "FrontRoomsOfficeKitLod.h"
#include "FrontRoomsTitleDoor.h"
#include "FrontRoomsTitleVignetteArt.h"

#include "Containers/Ticker.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/CoreDelegates.h"
#include "Misc/PackageName.h"
#include "Tasks/Task.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectHash.h"

namespace
{
    // Long enough for the slowest retry. By then the new map holds what it uses.
    constexpr float RetrySeconds = 30.f;

    // Copies of names in the code that puts these parts up. A name that is missing here only costs a short wait there, and
    // one without an asset is skipped.
    const TCHAR* const Fixtures[] = {
        TEXT("Kit_OutletDuplex"), TEXT("Kit_OutletDuplex_Steel"), TEXT("Kit_OutletDuplex20"), TEXT("Kit_OutletDuplex_Cracked"),
        TEXT("Kit_OutletDuplex_Jumbo"), TEXT("Kit_OutletBare"), TEXT("Kit_OutletBlank"), TEXT("Kit_OutletToggle1"),
        TEXT("Kit_OutletToggle2"), TEXT("Kit_OutletHandyBox"), TEXT("Kit_JackPhone"), TEXT("Kit_JackData"), TEXT("Kit_JackBNC"),
        TEXT("Kit_JackPhone4Prong"), TEXT("Kit_FloorBoxTombstone"), TEXT("Kit_FloorBoxTombstone2"), TEXT("Kit_ConduitEMT"),
        TEXT("Kit_ConduitStrap"), TEXT("Kit_CeilingSensor")
    };
    const TCHAR* const BuildingKits[] = {
        // the stair and the lobby
        TEXT("Kit_StairFlight_SteelPan"), TEXT("Kit_StairLanding_SteelPan"), TEXT("Kit_StairGuard_Flight"),
        TEXT("Kit_StairGuard_Landing_1540"), TEXT("Kit_StairGuard_Landing_420"), TEXT("Kit_StairBarrier_2660"),
        TEXT("Kit_StairRail_Wall"), TEXT("Kit_StandpipeHoseValve"), TEXT("Kit_WrapFixture_4ft"), TEXT("Kit_EmergencyTwinHead"),
        TEXT("Kit_EmergencyTwinHead_Lamp"), TEXT("Kit_EmergencyTwinHead_Yoke"), TEXT("Kit_DoorFrame_StairSouth"),
        TEXT("Kit_DoorLeaf_StairWide"), TEXT("Kit_DoorFrame_StairNorth"), TEXT("Kit_DoorLeaf_StairNorth"),
        TEXT("Kit_DoorCloser_Body"), TEXT("Kit_DoorCloser_Shoe"), TEXT("Kit_DoorCloser_Arm"), TEXT("Kit_DoorCloser_Forearm"),
        // the EXIT and its key
        TEXT("Kit_DoorFrame_StairExit"), TEXT("Kit_DoorLeaf_Stair"), TEXT("Kit_DoorLite_Exit"), TEXT("Kit_ExitDevice_Crossbar"),
        TEXT("Kit_ExitSign"), TEXT("Kit_ExitSign_End"), TEXT("Kit_Lock_Lever"), TEXT("Kit_Lock_Rose"), TEXT("Kit_KeyRing"),
        TEXT("Kit_KeyTag_Long"), TEXT("Kit_Key_Zone"),
        // rooms under renovation
        TEXT("Kit_TransPaintTray"), TEXT("Kit_TransDropCloth"), TEXT("Kit_TransBucket"), TEXT("Kit_TransTileBox"), TEXT("Kit_StepStool")
    };
    const TCHAR* const BuildingSurfaces[] = {
        TEXT("Stair_Band"), TEXT("Stair_BandWalk"), TEXT("Stair_Block"), TEXT("Stair_BlockWalk"), TEXT("Stair_CutIn"),
        TEXT("Stair_DoorSteel"), TEXT("Stair_DoorSteelInside"), TEXT("Stair_Emt"), TEXT("Stair_Fill"), TEXT("Stair_Hinge"),
        TEXT("Stair_PrimerChip"), TEXT("Stair_RailEnamel"), TEXT("Stair_RailWorn"), TEXT("Stair_RedEnamel"), TEXT("Stair_Slab"),
        TEXT("Stair_SteelEnamel"), TEXT("Stair_ValveBrass"), TEXT("Stair_Kick"), TEXT("Stair_NeonPilotDriven"),
        TEXT("Stair_WrapLensDriven"), TEXT("Stair_DoorFrame_StairInside"), TEXT("Stair_DoorSteel_StairInside"),
        TEXT("Stair_Hinge_StairInside"), TEXT("Run_NeonPilot_StairInside"), TEXT("Run_SealedBeamLens_StairInside"),
        TEXT("Run_UnitLegend_StairInside"), TEXT("Run_WrapLens_StairInside"), TEXT("Painted_Metal_StairInside"),
        TEXT("Prop_Brass_StairInside"), TEXT("Prop_Chrome_StairInside"), TEXT("Prop_ChromeSatin_StairInside"),
        TEXT("Prop_GlassCRT_StairInside"), TEXT("Prop_LEDGreen_StairInside"), TEXT("Prop_LEDRed_StairInside"),
        TEXT("Prop_PlasticBlack_StairInside"), TEXT("Prop_PlasticGrey_StairInside"), TEXT("Prop_PlasticPutty_StairInside"),
        TEXT("Prop_Rubber_StairInside"), TEXT("Prop_SteelAlmond_StairInside"), TEXT("Prop_SteelBrown_StairInside"),
        TEXT("Door_Enamel"), TEXT("Glass_Wired"), TEXT("Glass_WiredDark"),
        TEXT("Office_Wall_Fresh"), TEXT("Office_Wall_CutIn"), TEXT("Wall_Primer"), TEXT("Wall_Stripped"), TEXT("Wall_Compound"),
        TEXT("Slab_Adhesive"), TEXT("Paper_Backing"), TEXT("Paper_Scrap"), TEXT("Paper_Peel"), TEXT("Office_Ceiling_New"),
        TEXT("L0_CeilingTile_Loose"), TEXT("Office_CarpetTile_Loose"), TEXT("Plenum_Dark"), TEXT("Chalk_Blue"),
        TEXT("Painted_Metal"), TEXT("Prop_Aluminium"), TEXT("Prop_PlasticGrey"), TEXT("Prop_TapeBeige"),
        // the shell's worn edges, skirting, ceiling tiles and carpet edge
        TEXT("L0_Wallpaper_Edge"), TEXT("Office_Wall_Edge"), TEXT("Station_Wall_Edge"), TEXT("Run_Wall_Edge"), TEXT("Cove_Base_Strip"),
        TEXT("L0_Ceiling_Snap"), TEXT("Office_Ceiling_Snap"), TEXT("L0_Carpet_Snap")
    };
    const TCHAR* const OtherAssets[] = {
        // The lamps. Every chunk asks for each kit whole, and nothing else holds the parts that no loaded room hangs.
        TEXT("Props/Troffer/Models/Troffer_L11/Troffer_L11_Lens"), TEXT("Props/Troffer/Models/Troffer_L11/Troffer_L11_Housing_L0"),
        TEXT("Props/Troffer/Models/Troffer_L11/Troffer_L11_Housing_L1"), TEXT("Props/Troffer/Models/Troffer_L11/Troffer_L11_Soil"),
        TEXT("Materials/M_Troffer_L11_Lens"), TEXT("LampEffects/M_Troffer_L11_Soil"),
        TEXT("Props/Troffer/Models/Troffer_L03/Troffer_L03_Lens"), TEXT("Props/Troffer/Models/Troffer_L03/Troffer_L03_Housing_L0"),
        TEXT("Props/Troffer/Models/Troffer_L03/Troffer_L03_Soil"), TEXT("Materials/M_Troffer_L03_Lens"),
        TEXT("LampEffects/M_Troffer_L03_Soil"),
        TEXT("Props/Lamps/Pendant/Models/ZL_PEND/ZL_PEND_Lens"), TEXT("Props/Lamps/Pendant/Models/ZL_PEND/ZL_PEND_Housing_L0"),
        TEXT("Props/Lamps/Pendant/Models/ZL_PEND/ZL_PEND_Glow"), TEXT("Materials/M_ZL_PEND_Lens"), TEXT("LampEffects/M_ZL_PEND_Glow"),
        TEXT("Props/Kit_KeyTag_Long_White/Kit_KeyTag_Long_White_Kit_KeyTag_Long_LOD0"),
        TEXT("Props/Kit_Key_Zone_Nickel/Kit_Key_Zone_Nickel_Kit_Key_Zone_LOD0"),
        TEXT("Props/Kit_EvacPlacard/Kit_EvacPlacard"), TEXT("Props/Kit_EvacPlacardLens/Kit_EvacPlacardLens"),
        TEXT("Textures/Prop_EvacPlan_A_Landing"), TEXT("Textures/Prop_EvacPlan_A_LandingPhase0"), TEXT("Textures/Prop_EvacPlan_Locked_E"),
        TEXT("Textures/UI/KeyHud/KeyB_key_2x"), TEXT("Textures/UI/KeyHud/KeyBKL_key_2x"), TEXT("Textures/UI/KeyHud/KeyB_long_white_2x"),
        TEXT("Textures/UI/KeyHud/KeyBKL_long_2x"), TEXT("Textures/UI/KeyHud/KeyNumTag_long_regular_2x"),
        TEXT("Textures/UI/KeyHud/KeyB_round_white_2x"), TEXT("Textures/UI/KeyHud/KeyBKL_round_2x"),
        TEXT("Textures/UI/KeyHud/KeyNumTag_round_regular_2x")
    };

    void Ask(const FSoftObjectPath& Path, bool bDetail);

    void AskForDetail(const FSoftObjectPath& Path)
    {
        const auto* Mesh = Cast<UStaticMesh>(Path.ResolveObject());
        if (!Mesh) return;
        for (const FSoftObjectPath& Level : FrontRoomsOfficeKitLod::Siblings(*Mesh)) Ask(Level, true);
        for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
        {
            if (!Slot.MaterialInterface) continue;
            const FSoftObjectPath Fade = FrontRoomsOfficeKitLod::FadeMaterialPath(*Slot.MaterialInterface);
            if (FPackageName::DoesPackageExist(Fade.GetLongPackageName())) Ask(Fade, false);
        }
    }

    // One request per asset: the engine then spreads them over the frames, and so also the search for the next ones.
    void Ask(const FSoftObjectPath& Path, bool bDetail)
    {
        static TSet<FSoftObjectPath> Asked[2];  // a kit may be asked for first without its detail and then with it
        bool bKnown = false;
        if (Path.IsNull() || (Asked[bDetail].Add(Path, &bKnown), bKnown)) return;
        FStreamableDelegate Then;
        if (bDetail) Then = FStreamableDelegate::CreateLambda([Path] { AskForDetail(Path); });
        constexpr bool bKeep = true;
        UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, MoveTemp(Then),
            FStreamableManager::DefaultAsyncLoadPriority, bKeep, false, TEXT("FrontRoomsRoomAssets"));
    }

    void AskIfThere(const FString& Package)
    {
        if (FPackageName::DoesPackageExist(Package)) Ask(FSoftObjectPath(Package + TEXT(".") + FPackageName::GetShortName(Package)), false);
    }

    /** The other forms of a model, at the same level. */
    void AskForForms(const FString& Package)
    {
        const FString Kit = FPackageName::GetShortName(FPackageName::GetLongPackagePath(Package));
        FString Level = FPackageName::GetShortName(Package);
        const bool bAlone = Level == Kit;
        if (Kit.IsEmpty() || !bAlone && !Level.RemoveFromStart(Kit + TEXT("_") + Kit)) return;      // another colour is fetched when it is first mounted
        for (const FName Form : FrontRoomsPropForms::FormsOf(FName(Kit)))
        {
            const FString Name = Form.ToString();
            AskIfThere(FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s"), *Name, *(bAlone ? Name : Name + TEXT("_") + Name + Level)));
        }
    }

    void AskForMesh(const FString& Kit, const FString& Part)
    {
        const FString Package = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s_%s"), *Kit, *Kit, *Part);
        AskIfThere(Package);
        AskForForms(Package);
    }

    void AskForSurface(const FString& Name)
    {
        AskIfThere(TEXT("/Game/FrontRooms/UnityImported/Materials/M_") + Name);
    }

    template<typename FCatalog> using TReading = UE::Tasks::TTask<TSharedPtr<FCatalog>>;
    TReading<FrontRoomsTitleDoor::FCatalog> TitleDoors;
    TReading<FrontRoomsTitleVignetteArt::FCatalog> TitleRooms;

    template<typename FCatalog>
    void Read(TReading<FCatalog>& Reading)
    {
        // An error is told by the title, which then reads the catalog once more.
        Reading = UE::Tasks::Launch(UE_SOURCE_LOCATION, [] { FString Error; return FCatalog::Load(Error); });
    }

    template<typename FCatalog>
    TSharedPtr<FCatalog> Take(TReading<FCatalog>& Reading)
    {
        if (!Reading.IsValid()) return nullptr;
        const TSharedPtr<FCatalog> Result = Reading.GetResult();
        Reading = {};
        return Result;
    }
}

void FrontRoomsRoomAssets::LoadAhead(TConstArrayView<FSoftObjectPath> Kits)
{
    for (const FSoftObjectPath& Kit : Kits)
    {
        Ask(Kit, false);
        if (!Kit.IsNull()) AskForForms(Kit.GetLongPackageName());
    }
}

void FrontRoomsRoomAssets::LoadOfficeAhead(TConstArrayView<FSoftObjectPath> Kits)
{
    for (const FSoftObjectPath& Kit : Kits) Ask(Kit, true);
}

void FrontRoomsRoomAssets::LoadBuildingAhead()
{
    for (const TCHAR* Kit : Fixtures)
        for (int32 Level = 0; Level < 3; ++Level) AskForMesh(Kit, FString::Printf(TEXT("%s_LOD%d"), Kit, Level));
    for (const TCHAR* Kit : BuildingKits) AskForMesh(Kit, FString(Kit) + TEXT("_LOD0"));
    for (const TCHAR* Name : BuildingSurfaces) AskForSurface(Name);
    for (const TCHAR* Asset : OtherAssets) AskIfThere(FString(TEXT("/Game/FrontRooms/UnityImported/")) + Asset);
    Ask(FSoftObjectPath(FrontRoomsLostSheetPaperMaterial::Path), false);
}

void FrontRoomsRoomAssets::LoadBrokenDoorsAhead()
{
    static bool bAsked = false;
    if (bAsked) return;
    bAsked = true;
    const TCHAR* const Stages[] = {TEXT("M"), TEXT("D1"), TEXT("D2"), TEXT("TORN")};
    for (const TCHAR* Leaf : {TEXT("Veneer"), TEXT("Steel"), TEXT("SteelLouvre"), TEXT("ReceptionTall"), TEXT("ReceptionTallP"), TEXT("Ward")})
        for (const TCHAR* Part : {TEXT("body_L0"), TEXT("body_L1"), TEXT("body_L2"), TEXT("armor_win_L2")})
            AskForMesh(FString::Printf(TEXT("Kit_DoorLeafBreak_%s_DA"), Leaf), Part);
    for (const TCHAR* Leaf : {TEXT("Veneer"), TEXT("Steel")})
        for (int32 Motif = 0; Motif < 3; ++Motif)
        {
            const FString Family = FString::Printf(TEXT("Kit_DoorLeafBreak_%s_DA"), Leaf);
            const FString Kit = FString::Printf(TEXT("%s_M%d"), *Family, Motif);
            const FString Debris = FString::Printf(TEXT("%s_Deb%d"), *Family, Motif);
            for (const TCHAR* Stage : Stages)
            {
                for (int32 Level = 0; Level < 3; ++Level)
                {
                    AskForMesh(Kit, FString::Printf(TEXT("cas_%s_L%d"), Stage, Level));
                    AskForMesh(Kit, FString::Printf(TEXT("armor_%s_L%d"), Stage, Level));
                }
                AskForMesh(Kit, FString(TEXT("leak_")) + Stage);
            }
            AskForMesh(Debris, TEXT("deb_strip"));
            for (const TCHAR* Piece : {TEXT("crm"), TEXT("spl"), TEXT("chip"), TEXT("gyp")})
                for (int32 Number = 0; Number < 16; ++Number)
                    AskForMesh(Debris, FString::Printf(TEXT("deb_%s_%02d"), Piece, Number));
        }
    for (const TCHAR* Face : {TEXT("Door_Veneer"), TEXT("Door_Veneer_OfficeMap"), TEXT("Door_BackOfHouse_Map"), TEXT("Prop_SteelBrown"),
        TEXT("Prop_WoodLaminate")})
        for (const TCHAR* Stage : Stages) AskForSurface(FString::Printf(TEXT("%s_Damage_%s"), Face, Stage));
    AskIfThere(FPackageName::ObjectPathToPackageName(FString(FrontRoomsDoorLeakMaterial::ObjectPath)));
}

void FrontRoomsRoomAssets::ReadTitleAhead()
{
    if (GIsEditor) return;  // the files may be made anew before the next title
    static const FDelegateHandle Exit = FCoreDelegates::OnEnginePreExit.AddLambda([] { TakeTitleDoors(); TakeTitleRooms(); });
    Read(TitleDoors);
    // Elsewhere the title has no furnished rooms, see AFrontRoomsTitleCamera::SelectProgramme.
    if (PLATFORM_DESKTOP && FApp::CanEverRender()) Read(TitleRooms);
}

TSharedPtr<FrontRoomsTitleDoor::FCatalog> FrontRoomsRoomAssets::TakeTitleDoors() { return Take(TitleDoors); }

TSharedPtr<FrontRoomsTitleVignetteArt::FCatalog> FrontRoomsRoomAssets::TakeTitleRooms() { return Take(TitleRooms); }

void FrontRoomsRoomAssets::KeepForRetry()
{
    static TArray<TStrongObjectPtr<UObject>> Kept;
    static const FDelegateHandle Exit = FCoreDelegates::OnEnginePreExit.AddLambda([] { Kept.Empty(); });

    TArray<UObject*> Packages;
    GetObjectsOfClass(UPackage::StaticClass(), Packages);
    Kept.Empty(Packages.Num());
    for (const UObject* Object : Packages)
    {
        const auto* Package = CastChecked<UPackage>(Object);
        if (Package->ContainsMap() || !Package->GetName().StartsWith(TEXT("/Game/"))) continue;
        if (UObject* Asset = Package->FindAssetInPackage()) Kept.Emplace(Asset);
    }
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
    {
        Kept.Empty();
        return false;
    }), RetrySeconds);
}
