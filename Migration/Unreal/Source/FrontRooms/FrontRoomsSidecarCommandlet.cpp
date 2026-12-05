#include "FrontRoomsSidecarCommandlet.h"

#include "FrontRoomsSidecarImporter.h"
#include "FrontRoomsOfficeKitLod.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"

UFrontRoomsSidecarCommandlet::UFrontRoomsSidecarCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
}

int32 UFrontRoomsSidecarCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    if (FParse::Param(*Params, TEXT("OfficeLodFadeOnly"))) return FrontRoomsOfficeKitLod::BakeMaterials() ? 0 : 3;
#endif
    FString Directory;
    FString ReportPath;
    FString AssetRoot = TEXT("/Game/FrontRooms/UnityImported");
    int32 ExpectedCount = 113;
    const bool bApplyToAssets = FParse::Param(*Params, TEXT("ApplyToAssets"));
    const bool bVerifyAssets = FParse::Param(*Params, TEXT("VerifyAssets"));
    const bool bAssetForwardX = FParse::Param(*Params, TEXT("AssetForwardX"));
    FParse::Value(*Params, TEXT("Sidecars="), Directory);
    FParse::Value(*Params, TEXT("Report="), ReportPath);
    FParse::Value(*Params, TEXT("AssetRoot="), AssetRoot);
    FParse::Value(*Params, TEXT("ExpectedCount="), ExpectedCount);
    if ((bApplyToAssets && bVerifyAssets) || ExpectedCount < 1 ||
        !AssetRoot.StartsWith(TEXT("/Game/")) || !FPackageName::IsValidLongPackageName(AssetRoot))
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms sidecars require a valid /Game asset root, positive record count and separate apply/verify runs"));
        return 1;
    }
    if (Directory.IsEmpty()) Directory = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../../Assets/Resources/Props/Models"));
    if (ReportPath.IsEmpty()) ReportPath = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("../exports/unreal_sidecar_report.json"));

    TArray<FFrontRoomsSidecarRecord> Records;
    FFrontRoomsSidecarImportReport Report;
    const bool bValid = FFrontRoomsSidecarImporter::LoadDirectory(Directory, Records, Report, ExpectedCount);
    bool bAssetsApplied = true;
    bool bAssetsVerified = true;
    if (bValid)
    {
        if (bApplyToAssets) bAssetsApplied = FFrontRoomsSidecarImporter::ApplyToImportedAssets(AssetRoot, Records, Report, bAssetForwardX);
        if (bVerifyAssets) bAssetsVerified = FFrontRoomsSidecarImporter::VerifyImportedAssets(AssetRoot, Records, Report, bAssetForwardX);
    }
    if (!FFrontRoomsSidecarImporter::WriteReportJson(ReportPath, Directory, Records, Report))
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms sidecar report could not be written: %s"), *ReportPath);
        return 2;
    }
    UE_LOG(LogTemp, Display, TEXT("FrontRooms sidecar report: %s"), *ReportPath);
    UE_LOG(LogTemp, Display, TEXT("FrontRooms sidecar coverage: %d/%d records, %d collider boxes, %d anchors, %d LOD records, axis=%d scale=%d, aggregate=%s"),
        Report.RecordCount, Report.ExpectedCount, Report.ColliderCount, Report.AnchorCount, Report.LodRecordCount,
        Report.AxisRecordCount, Report.ScaleRecordCount, *Report.AggregateSha1);
    if (!bValid)
    {
        for (const FString& Error : Report.Errors) UE_LOG(LogTemp, Error, TEXT("FrontRooms sidecar: %s"), *Error);
        return 1;
    }
    if (bApplyToAssets)
    {
        for (const FString& Error : Report.AssetErrors) UE_LOG(LogTemp, Warning, TEXT("FrontRooms sidecar asset factory: %s"), *Error);
        UE_LOG(LogTemp, Display, TEXT("FrontRooms sidecar asset factory %s: %d/%d assets, %d box colliders, %d LOD values, %d anchors"),
            bAssetsApplied ? TEXT("passed") : TEXT("completed with skips"), Report.AssetAppliedCount, Report.AssetRecordCount,
            Report.AssetColliderCount, Report.AssetLodCount, Report.AssetAnchorCount);
        if (!bAssetsApplied) return 3;
    }
    if (bVerifyAssets)
    {
        for (const FString& Error : Report.AssetErrors) UE_LOG(LogTemp, Error, TEXT("FrontRooms sidecar asset verification: %s"), *Error);
        if (!bAssetsVerified) return 4;
        UE_LOG(LogTemp, Display, TEXT("FrontRooms sidecar asset verification passed: %d/%d saved meshes"), Report.AssetVerifiedCount, Report.AssetRecordCount);
    }
    UE_LOG(LogTemp, Display, TEXT("FrontRooms sidecars passed: %d Unity prop contracts imported and validated"), Report.RecordCount);
    return 0;
}
