#include "FrontRoomsSidecarImporter.h"

#include "Components/BoxComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/StaticMeshSourceData.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "Math/RotationMatrix.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "PhysicsEngine/BodySetup.h"
#include "PhysicsEngine/ShapeElem.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/MetaData.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/SavePackage.h"

namespace FrontRoomsSidecarPrivate
{
    constexpr double UnrealCentimetresPerMetre = 100.0;
    const TCHAR* const AnchorSocketTag = TEXT("FrontRooms.UnitySidecarAnchor");

    FVector ToAssetPoint(const FVector& Point, bool bAssetForwardX)
    {
        // Unity defines X right, Y up, Z forward. The FBX importer can put forward on X or -Y.
        return (bAssetForwardX ? FVector(Point.Z, Point.X, Point.Y) : FVector(Point.X, -Point.Z, Point.Y))
            * UnrealCentimetresPerMetre;
    }

    FVector ToAssetSize(const FVector& Size, bool bAssetForwardX)
    {
        return (bAssetForwardX ? FVector(Size.Z, Size.X, Size.Y) : FVector(Size.X, Size.Z, Size.Y))
            * UnrealCentimetresPerMetre;
    }

    bool GetSeatRotation(const FFrontRoomsSidecarRecord& Record, bool bAssetForwardX, FRotator& OutRotation)
    {
        const FFrontRoomsSidecarAnchor* Seat = Record.Anchors.FindByPredicate([](const FFrontRoomsSidecarAnchor& Anchor)
        {
            return Anchor.Name == TEXT("seat");
        });
        const FFrontRoomsSidecarAnchor* Up = Record.Anchors.FindByPredicate([](const FFrontRoomsSidecarAnchor& Anchor)
        {
            return Anchor.Name == TEXT("seat_up");
        });
        const FFrontRoomsSidecarAnchor* Front = Record.Anchors.FindByPredicate([](const FFrontRoomsSidecarAnchor& Anchor)
        {
            return Anchor.Name == TEXT("seat_front");
        });
        if (!Seat || !Up || !Front) return false;
        const FVector Forward = ToAssetPoint(Front->Position - Seat->Position, bAssetForwardX).GetSafeNormal();
        const FVector Vertical = ToAssetPoint(Up->Position - Seat->Position, bAssetForwardX).GetSafeNormal();
        if (FVector::CrossProduct(Forward, Vertical).IsNearlyZero()) return false;
        OutRotation = FRotationMatrix::MakeFromXZ(Forward, Vertical).Rotator();
        return true;
    }

#if WITH_EDITOR
    /** Load the StaticMesh from a prop import folder, tolerating FBX object
     * names that do not match the variant folder name. */
    UStaticMesh* FindImportedMesh(const FString& AssetRoot, const FString& Name, FString& OutPath)
    {
        const FString PackageFolder = FPaths::Combine(AssetRoot, TEXT("Props"), Name);
        if (!FPackageName::IsValidLongPackageName(PackageFolder)) return nullptr;
        const FString Folder = FPackageName::LongPackageNameToFilename(PackageFolder);
        const FString ExactBase = PackageFolder / Name;
        const FString ExactBaseObject = ExactBase + TEXT(".") + Name;
        const FString ExactLodObject = ExactBase + TEXT("_LOD0.") + Name + TEXT("_LOD0");
        for (const FString& Candidate : { ExactLodObject, ExactBaseObject })
        {
            if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Candidate))
            {
                OutPath = Candidate;
                return Mesh;
            }
        }

        TArray<FString> Packages;
        IFileManager::Get().FindFiles(Packages, *FPaths::Combine(Folder, TEXT("*.uasset")), true, false);
        Packages.Sort();
        UStaticMesh* FirstMesh = nullptr;
        FString FirstPath;
        for (const FString& Filename : Packages)
        {
            const FString ObjectName = FPaths::GetBaseFilename(Filename);
            const FString PackagePath = PackageFolder / ObjectName;
            UPackage* Package = LoadPackage(nullptr, *PackagePath, LOAD_None);
            if (Package == nullptr) continue;
            UStaticMesh* PackageMesh = nullptr;
            ForEachObjectWithOuter(Package, [&](UObject* Object)
            {
                if (PackageMesh == nullptr) PackageMesh = Cast<UStaticMesh>(Object);
            });
            if (PackageMesh == nullptr) continue;
            if (FirstMesh == nullptr)
            {
                FirstMesh = PackageMesh;
                FirstPath = PackageMesh->GetPathName();
            }
            if (ObjectName.EndsWith(TEXT("_LOD0")))
            {
                OutPath = PackageMesh->GetPathName();
                return PackageMesh;
            }
        }
        if (FirstMesh != nullptr) OutPath = FirstPath;
        return FirstMesh;
    }

    FString JoinAnchorNames(const TArray<FFrontRoomsSidecarAnchor>& Anchors)
    {
        TArray<FString> Names;
        Names.Reserve(Anchors.Num());
        for (const FFrontRoomsSidecarAnchor& Anchor : Anchors) Names.Add(Anchor.Name);
        return FString::Join(Names, TEXT(";"));
    }

    FString JoinFloats(const TArray<float>& Values)
    {
        TArray<FString> Strings;
        Strings.Reserve(Values.Num());
        for (const float Value : Values) Strings.Add(FString::SanitizeFloat(Value));
        return FString::Join(Strings, TEXT(","));
    }

    bool SaveMeshPackage(UStaticMesh* Mesh)
    {
        if (Mesh == nullptr || Mesh->GetOutermost() == nullptr) return false;
        UPackage* Package = Mesh->GetOutermost();
        const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs SaveArgs;
        SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
        SaveArgs.SaveFlags = SAVE_None;
        return UPackage::SavePackage(Package, Mesh, *Filename, SaveArgs);
    }

    bool ApplyAnchorSockets(UStaticMesh& Mesh, const FFrontRoomsSidecarRecord& Record, bool bAssetForwardX, FString& OutError)
    {
        FRotator SeatRotation;
        const bool bHasSeatBasis = GetSeatRotation(Record, bAssetForwardX, SeatRotation);
        if (Record.Name == TEXT("Kit_PhoneCradle") && !bHasSeatBasis)
        {
            OutError = TEXT("phone cradle has an invalid seat/seat_up/seat_front basis");
            return false;
        }

        TSet<FName> ExpectedSockets;
        for (const FFrontRoomsSidecarAnchor& Anchor : Record.Anchors)
        {
            const FName Name(*Anchor.Name);
            const UStaticMeshSocket* Existing = Mesh.FindSocket(Name);
            if (Existing && Existing->Tag != AnchorSocketTag)
            {
                OutError = FString::Printf(TEXT("socket %s already belongs to the mesh"), *Anchor.Name);
                return false;
            }
            ExpectedSockets.Add(Name);
        }
        for (UStaticMeshSocket* Socket : Mesh.GetSocketsByTag(AnchorSocketTag))
        {
            if (!ExpectedSockets.Contains(Socket->SocketName)) Mesh.RemoveSocket(Socket);
        }
        for (const FFrontRoomsSidecarAnchor& Anchor : Record.Anchors)
        {
            const FName Name(*Anchor.Name);
            UStaticMeshSocket* Socket = Mesh.FindSocket(Name);
            if (Socket == nullptr)
            {
                Socket = NewObject<UStaticMeshSocket>(&Mesh);
                Socket->SocketName = Name;
                Socket->Tag = AnchorSocketTag;
                Mesh.AddSocket(Socket);
            }
            Socket->Modify();
            Socket->RelativeLocation = ToAssetPoint(Anchor.Position, bAssetForwardX);
            Socket->RelativeRotation = bHasSeatBasis && Name == FName(TEXT("seat")) ? SeatRotation : FRotator::ZeroRotator;
            Socket->RelativeScale = FVector::OneVector;
        }
        return true;
    }

    bool VerifySidecarMesh(UStaticMesh& Mesh, const FFrontRoomsSidecarRecord& Record, bool bAssetForwardX, FString& OutError)
    {
        constexpr double GeometryToleranceCm = 0.1;
        FMetaData& Metadata = Mesh.GetOutermost()->GetMetaData();
        if (FString(Metadata.GetValue(&Mesh, TEXT("FrontRooms.SidecarSha1"))) != Record.SourceSha1)
        {
            OutError = TEXT("saved asset has a different sidecar hash");
            return false;
        }
        if (Mesh.GetSocketsByTag(AnchorSocketTag).Num() != Record.Anchors.Num())
        {
            OutError = TEXT("saved sidecar socket count does not match");
            return false;
        }
        for (const FFrontRoomsSidecarAnchor& Anchor : Record.Anchors)
        {
            const UStaticMeshSocket* Socket = Mesh.FindSocket(FName(*Anchor.Name));
            if (!Socket || Socket->Tag != AnchorSocketTag ||
                !Socket->RelativeLocation.Equals(ToAssetPoint(Anchor.Position, bAssetForwardX), GeometryToleranceCm))
            {
                OutError = FString::Printf(TEXT("saved socket %s is absent or misplaced"), *Anchor.Name);
                return false;
            }
        }
        if (Record.bNoCollider)
        {
            const UBodySetup* BodySetup = Mesh.GetBodySetup();
            if (BodySetup == nullptr || BodySetup->AggGeom.GetElementCount() != 0 ||
                BodySetup->CollisionTraceFlag != CTF_UseSimpleAsComplex ||
                BodySetup->DefaultInstance.GetCollisionProfileName() != UCollisionProfile::NoCollision_ProfileName)
            {
                OutError = TEXT("saved mesh still has collision despite noCollider");
                return false;
            }
        }
        if (Record.Name == TEXT("Kit_PhoneCradle"))
        {
            const UStaticMeshSocket* Seat = Mesh.FindSocket(FName(TEXT("seat")));
            FRotator Rotation;
            if (!Seat || !GetSeatRotation(Record, bAssetForwardX, Rotation) ||
                !Seat->RelativeRotation.Equals(Rotation, 0.1))
            {
                OutError = TEXT("saved phone seat rotation does not match the sidecar");
                return false;
            }
            const FBox MeshBox = Mesh.GetBoundingBox();
            const FVector A = ToAssetPoint(Record.BoundsMin, bAssetForwardX);
            const FVector B = ToAssetPoint(Record.BoundsMax, bAssetForwardX);
            if (!MeshBox.Min.Equals(A.ComponentMin(B), GeometryToleranceCm) ||
                !MeshBox.Max.Equals(A.ComponentMax(B), GeometryToleranceCm))
            {
                OutError = FString::Printf(TEXT("saved phone cradle bounds [%s]–[%s] do not match the sidecar [%s]–[%s]"),
                    *MeshBox.Min.ToString(), *MeshBox.Max.ToString(), *A.ComponentMin(B).ToString(), *A.ComponentMax(B).ToString());
                return false;
            }
        }
        return true;
    }
#endif

    bool ReadVector(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, FVector& Out, int32 ExpectedCount)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (!Object.IsValid() || !Object->TryGetArrayField(Field, Values) || Values == nullptr || Values->Num() != ExpectedCount)
        {
            return false;
        }
        Out = FVector::ZeroVector;
        for (int32 Index = 0; Index < ExpectedCount; ++Index)
        {
            if (!(*Values)[Index].IsValid() || (*Values)[Index]->Type != EJson::Number)
            {
                return false;
            }
            const float Value = static_cast<float>((*Values)[Index]->AsNumber());
            if (!FMath::IsFinite(Value)) return false;
            Out[Index] = Value;
        }
        return true;
    }

    bool ReadVector2(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, FVector& Out)
    {
        FVector Temp;
        if (!ReadVector(Object, Field, Temp, 2)) return false;
        Out.X = Temp.X;
        Out.Y = Temp.Y;
        Out.Z = 0.0f;
        return true;
    }

    bool ReadVector3(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, FVector& Out)
    {
        return ReadVector(Object, Field, Out, 3);
    }

    bool ReadNumberArray(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, TArray<float>& Out)
    {
        Out.Reset();
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (!Object.IsValid() || !Object->TryGetArrayField(Field, Values) || Values == nullptr) return false;
        for (const TSharedPtr<FJsonValue>& Value : *Values)
        {
            if (!Value.IsValid()) return false;
            // Unity sidecars encode an infinite cull distance as JSON null.
            if (Value->Type == EJson::Null)
            {
                Out.Add(-1.0f);
                continue;
            }
            if (Value->Type != EJson::Number) return false;
            const float Number = static_cast<float>(Value->AsNumber());
            if (!FMath::IsFinite(Number)) return false;
            Out.Add(Number);
        }
        return true;
    }

    bool ReadString(const TSharedPtr<FJsonObject>& Object, const TCHAR* Field, FString& Out)
    {
        return Object.IsValid() && Object->TryGetStringField(Field, Out) && !Out.IsEmpty();
    }

    FString Sha1ForText(const FString& Text)
    {
        FTCHARToUTF8 Bytes(*Text);
        const FSHAHash Hash = FSHA1::HashBuffer(Bytes.Get(), Bytes.Length());
        return BytesToHex(Hash.Hash, UE_ARRAY_COUNT(Hash.Hash));
    }

    void AddError(FFrontRoomsSidecarImportReport& Report, const FString& Filename, const FString& Error)
    {
        if (Report.Errors.Num() < 24)
        {
            Report.Errors.Add(FString::Printf(TEXT("%s: %s"), *FPaths::GetCleanFilename(Filename), *Error));
        }
    }
}

bool FFrontRoomsSidecarImporter::LoadRecord(const FString& Filename, FFrontRoomsSidecarRecord& OutRecord, FString& OutError)
{
    FString JsonText;
    if (!FFileHelper::LoadFileToString(JsonText, *Filename))
    {
        OutError = TEXT("could not read JSON");
        return false;
    }

    TSharedPtr<FJsonObject> Root;
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
    {
        OutError = TEXT("invalid JSON");
        return false;
    }

    OutRecord = FFrontRoomsSidecarRecord();
    OutRecord.SourceFilename = Filename;
    OutRecord.SourceSha1 = FrontRoomsSidecarPrivate::Sha1ForText(JsonText);
    if (!FrontRoomsSidecarPrivate::ReadString(Root, TEXT("name"), OutRecord.Name))
    {
        OutError = TEXT("missing name");
        return false;
    }
    if (!FrontRoomsSidecarPrivate::ReadString(Root, TEXT("frontAxis"), OutRecord.FrontAxis) ||
        !((OutRecord.FrontAxis == TEXT("+X")) || (OutRecord.FrontAxis == TEXT("-X")) ||
          (OutRecord.FrontAxis == TEXT("+Y")) || (OutRecord.FrontAxis == TEXT("-Y")) ||
          (OutRecord.FrontAxis == TEXT("+Z")) || (OutRecord.FrontAxis == TEXT("-Z"))))
    {
        OutError = TEXT("missing or invalid frontAxis");
        return false;
    }
    if (!FrontRoomsSidecarPrivate::ReadString(Root, TEXT("placement"), OutRecord.Placement))
    {
        OutError = TEXT("missing placement");
        return false;
    }
    if (!FrontRoomsSidecarPrivate::ReadVector3(Root, TEXT("boundsMin"), OutRecord.BoundsMin) ||
        !FrontRoomsSidecarPrivate::ReadVector3(Root, TEXT("boundsMax"), OutRecord.BoundsMax) ||
        !FrontRoomsSidecarPrivate::ReadVector2(Root, TEXT("footprintCentre"), OutRecord.FootprintCentre) ||
        !FrontRoomsSidecarPrivate::ReadVector2(Root, TEXT("footprintSize"), OutRecord.FootprintSize))
    {
        OutError = TEXT("missing or malformed bounds/footprint metadata");
        return false;
    }

    double Number = 0.0;
    if (!Root->TryGetNumberField(TEXT("triangles"), Number) || Number < 0.0 || Number > INT32_MAX)
    {
        OutError = TEXT("missing or invalid triangles");
        return false;
    }
    OutRecord.Triangles = static_cast<int32>(Number);
    if (Root->TryGetNumberField(TEXT("trianglesLod1"), Number))
    {
        if (Number < 0.0 || Number > OutRecord.Triangles)
        {
            OutError = TEXT("trianglesLod1 exceeds triangles");
            return false;
        }
        OutRecord.TrianglesLod1 = static_cast<int32>(Number);
    }
    if (Root->TryGetNumberField(TEXT("service"), Number)) OutRecord.Service = static_cast<float>(Number);
    if (Root->TryGetNumberField(TEXT("minCeiling"), Number)) OutRecord.MinCeiling = static_cast<float>(Number);
    Root->TryGetBoolField(TEXT("noCollider"), OutRecord.bNoCollider);

    const TArray<TSharedPtr<FJsonValue>>* ColliderValues = nullptr;
    if (!Root->TryGetArrayField(TEXT("colliders"), ColliderValues) || ColliderValues == nullptr)
    {
        OutError = TEXT("missing colliders array");
        return false;
    }
    for (const TSharedPtr<FJsonValue>& Value : *ColliderValues)
    {
        const TSharedPtr<FJsonObject> Collider = Value.IsValid() ? Value->AsObject() : nullptr;
        FFrontRoomsSidecarBox Box;
        if (!FrontRoomsSidecarPrivate::ReadVector3(Collider, TEXT("centre"), Box.Centre) ||
            !FrontRoomsSidecarPrivate::ReadVector3(Collider, TEXT("size"), Box.Size) ||
            Box.Size.X <= 0.0f || Box.Size.Y <= 0.0f || Box.Size.Z <= 0.0f)
        {
            OutError = TEXT("malformed collider box");
            return false;
        }
        OutRecord.Colliders.Add(Box);
    }
    if (OutRecord.bNoCollider && OutRecord.Colliders.Num() != 0)
    {
        OutError = TEXT("noCollider sidecar contains collider boxes");
        return false;
    }

    const TArray<TSharedPtr<FJsonValue>>* AnchorValues = nullptr;
    if (!Root->TryGetArrayField(TEXT("anchors"), AnchorValues) || AnchorValues == nullptr)
    {
        OutError = TEXT("missing anchors array");
        return false;
    }
    TSet<FName> AnchorNames;
    for (const TSharedPtr<FJsonValue>& Value : *AnchorValues)
    {
        const TSharedPtr<FJsonObject> AnchorObject = Value.IsValid() ? Value->AsObject() : nullptr;
        FFrontRoomsSidecarAnchor Anchor;
        if (!FrontRoomsSidecarPrivate::ReadString(AnchorObject, TEXT("name"), Anchor.Name) ||
            !FrontRoomsSidecarPrivate::ReadVector3(AnchorObject, TEXT("pos"), Anchor.Position))
        {
            OutError = TEXT("malformed anchor");
            return false;
        }
        const FName SocketName(*Anchor.Name);
        if (SocketName.IsNone() || AnchorNames.Contains(SocketName))
        {
            OutError = TEXT("invalid or duplicate anchor name");
            return false;
        }
        AnchorNames.Add(SocketName);
        OutRecord.Anchors.Add(MoveTemp(Anchor));
    }

    TArray<float> Distances;
    TArray<float> Ratios;
    const bool bHasDistances = Root->HasField(TEXT("lodDistances"));
    const bool bHasRatios = Root->HasField(TEXT("lodRatios"));
    if (bHasRatios && !bHasDistances)
    {
        OutError = TEXT("lodRatios requires lodDistances");
        return false;
    }
    if (bHasDistances)
    {
        if (!FrontRoomsSidecarPrivate::ReadNumberArray(Root, TEXT("lodDistances"), Distances) ||
            Distances.IsEmpty() ||
            (bHasRatios && (!FrontRoomsSidecarPrivate::ReadNumberArray(Root, TEXT("lodRatios"), Ratios) ||
                Ratios.IsEmpty() || Ratios.Num() > Distances.Num())))
        {
            OutError = TEXT("malformed LOD metadata");
            return false;
        }
        for (const float Distance : Distances)
        {
            // Unity also uses zero for an uncapped cull distance. Null becomes -1 above.
            if (Distance != -1.0f && Distance < 0.0f)
            {
                OutError = TEXT("LOD distance outside valid range");
                return false;
            }
        }
        for (const float Ratio : Ratios)
        {
            if (Ratio < -1.0f || Ratio > 1.0f)
            {
                OutError = TEXT("LOD ratio outside valid range");
                return false;
            }
        }
        OutRecord.LodDistances = MoveTemp(Distances);
        OutRecord.LodRatios = MoveTemp(Ratios);
        OutRecord.bHasLod = true;
    }

    const FVector BoundsExtent = OutRecord.BoundsMax - OutRecord.BoundsMin;
    if (BoundsExtent.X <= 0.0f || BoundsExtent.Y <= 0.0f || BoundsExtent.Z <= 0.0f ||
        OutRecord.FootprintSize.X <= 0.0f || OutRecord.FootprintSize.Y <= 0.0f || OutRecord.MinCeiling < 0.0f)
    {
        OutError = TEXT("non-positive bounds/footprint/ceiling metadata");
        return false;
    }
    return true;
}

bool FFrontRoomsSidecarImporter::LoadDirectory(const FString& Directory, TArray<FFrontRoomsSidecarRecord>& OutRecords, FFrontRoomsSidecarImportReport& OutReport, int32 ExpectedCount)
{
    OutRecords.Reset();
    OutReport = FFrontRoomsSidecarImportReport();
    OutReport.ExpectedCount = ExpectedCount;
    TArray<FString> Files;
    IFileManager::Get().FindFiles(Files, *(FPaths::Combine(Directory, TEXT("*.json"))), true, false);
    Files.Sort();
    if (Files.Num() == 0)
    {
        OutReport.Errors.Add(FString::Printf(TEXT("no sidecar JSON files found in %s"), *Directory));
        return false;
    }

    FSHA1 Aggregate;
    TSet<FString> Names;
    for (const FString& Basename : Files)
    {
        const FString Filename = FPaths::Combine(Directory, Basename);
        FFrontRoomsSidecarRecord Record;
        FString Error;
        if (!LoadRecord(Filename, Record, Error))
        {
            FrontRoomsSidecarPrivate::AddError(OutReport, Filename, Error);
            continue;
        }
        if (Names.Contains(Record.Name))
        {
            FrontRoomsSidecarPrivate::AddError(OutReport, Filename, TEXT("duplicate sidecar name"));
            continue;
        }
        Names.Add(Record.Name);
        FTCHARToUTF8 NameBytes(*Record.Name);
        Aggregate.Update(reinterpret_cast<const uint8*>(NameBytes.Get()), NameBytes.Length());
        FTCHARToUTF8 HashBytes(*Record.SourceSha1);
        Aggregate.Update(reinterpret_cast<const uint8*>(HashBytes.Get()), HashBytes.Length());
        ++OutReport.RecordCount;
        if (Record.Colliders.Num() > 0) { ++OutReport.ColliderRecordCount; OutReport.ColliderCount += Record.Colliders.Num(); }
        if (Record.Anchors.Num() > 0) { ++OutReport.AnchorRecordCount; OutReport.AnchorCount += Record.Anchors.Num(); }
        if (Record.bHasLod) ++OutReport.LodRecordCount;
        if (!Record.FrontAxis.IsEmpty()) ++OutReport.AxisRecordCount;
        if (Record.FootprintSize.X > 0.0f && Record.FootprintSize.Y > 0.0f) ++OutReport.ScaleRecordCount;
        OutRecords.Add(MoveTemp(Record));
    }

    const FSHAHash AggregateHash = Aggregate.Finalize();
    OutReport.AggregateSha1 = BytesToHex(AggregateHash.Hash, UE_ARRAY_COUNT(AggregateHash.Hash));
    OutReport.bValid = OutReport.Errors.Num() == 0 && OutReport.RecordCount == OutReport.ExpectedCount &&
        OutReport.AxisRecordCount == OutReport.ExpectedCount && OutReport.ScaleRecordCount == OutReport.ExpectedCount;
    if (!OutReport.bValid && OutReport.Errors.Num() == 0)
    {
        OutReport.Errors.Add(FString::Printf(TEXT("expected %d valid sidecars, got %d"), OutReport.ExpectedCount, OutReport.RecordCount));
    }
    return OutReport.bValid;
}

bool FFrontRoomsSidecarImporter::WriteReportJson(const FString& Filename, const FString& Directory, const TArray<FFrontRoomsSidecarRecord>& Records, const FFrontRoomsSidecarImportReport& Report)
{
    TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
    Root->SetStringField(TEXT("schema"), TEXT("frontrooms.unreal.sidecar-report"));
    Root->SetNumberField(TEXT("schemaVersion"), 1);
    Root->SetStringField(TEXT("sourceDirectory"), Directory);
    Root->SetBoolField(TEXT("valid"), Report.bValid);
    Root->SetNumberField(TEXT("expectedCount"), Report.ExpectedCount);
    Root->SetNumberField(TEXT("recordCount"), Report.RecordCount);
    Root->SetNumberField(TEXT("colliderRecordCount"), Report.ColliderRecordCount);
    Root->SetNumberField(TEXT("colliderCount"), Report.ColliderCount);
    Root->SetNumberField(TEXT("anchorRecordCount"), Report.AnchorRecordCount);
    Root->SetNumberField(TEXT("anchorCount"), Report.AnchorCount);
    Root->SetNumberField(TEXT("lodRecordCount"), Report.LodRecordCount);
    Root->SetNumberField(TEXT("axisRecordCount"), Report.AxisRecordCount);
    Root->SetNumberField(TEXT("scaleRecordCount"), Report.ScaleRecordCount);
    Root->SetBoolField(TEXT("assetsRequested"), Report.bAssetsRequested);
    Root->SetNumberField(TEXT("assetRecordCount"), Report.AssetRecordCount);
    Root->SetNumberField(TEXT("assetAppliedCount"), Report.AssetAppliedCount);
    Root->SetNumberField(TEXT("assetSkippedCount"), Report.AssetSkippedCount);
    Root->SetNumberField(TEXT("assetColliderCount"), Report.AssetColliderCount);
    Root->SetNumberField(TEXT("assetLodCount"), Report.AssetLodCount);
    Root->SetNumberField(TEXT("assetAnchorCount"), Report.AssetAnchorCount);
    Root->SetBoolField(TEXT("assetVerificationRequested"), Report.bAssetVerificationRequested);
    Root->SetNumberField(TEXT("assetVerifiedCount"), Report.AssetVerifiedCount);
    Root->SetStringField(TEXT("aggregateSha1"), Report.AggregateSha1);

    TArray<TSharedPtr<FJsonValue>> Errors;
    for (const FString& Error : Report.Errors) Errors.Add(MakeShared<FJsonValueString>(Error));
    Root->SetArrayField(TEXT("errors"), Errors);

    TArray<TSharedPtr<FJsonValue>> AppliedAssets;
    for (const FString& Asset : Report.AppliedAssets) AppliedAssets.Add(MakeShared<FJsonValueString>(Asset));
    Root->SetArrayField(TEXT("appliedAssets"), AppliedAssets);
    TArray<TSharedPtr<FJsonValue>> SkippedAssets;
    for (const FString& Asset : Report.SkippedAssets) SkippedAssets.Add(MakeShared<FJsonValueString>(Asset));
    Root->SetArrayField(TEXT("skippedAssets"), SkippedAssets);
    TArray<TSharedPtr<FJsonValue>> AssetErrors;
    for (const FString& Error : Report.AssetErrors) AssetErrors.Add(MakeShared<FJsonValueString>(Error));
    Root->SetArrayField(TEXT("assetErrors"), AssetErrors);

    TArray<TSharedPtr<FJsonValue>> Items;
    for (const FFrontRoomsSidecarRecord& Record : Records)
    {
        TSharedRef<FJsonObject> Item = MakeShared<FJsonObject>();
        Item->SetStringField(TEXT("name"), Record.Name);
        Item->SetStringField(TEXT("source"), Record.SourceFilename);
        Item->SetStringField(TEXT("sha1"), Record.SourceSha1);
        Item->SetStringField(TEXT("frontAxis"), Record.FrontAxis);
        Item->SetStringField(TEXT("placement"), Record.Placement);
        Item->SetBoolField(TEXT("noCollider"), Record.bNoCollider);
        Item->SetNumberField(TEXT("colliderCount"), Record.Colliders.Num());
        Item->SetNumberField(TEXT("anchorCount"), Record.Anchors.Num());
        Item->SetNumberField(TEXT("triangles"), Record.Triangles);
        Item->SetNumberField(TEXT("trianglesLod1"), Record.TrianglesLod1);
        Item->SetNumberField(TEXT("minCeiling"), Record.MinCeiling);
        Item->SetNumberField(TEXT("footprintWidth"), Record.FootprintSize.X);
        Item->SetNumberField(TEXT("footprintDepth"), Record.FootprintSize.Y);
        Item->SetNumberField(TEXT("lodCount"), Record.LodDistances.Num());
        Items.Add(MakeShared<FJsonValueObject>(Item));
    }
    Root->SetArrayField(TEXT("records"), Items);

    FString Text;
    const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
    if (!FJsonSerializer::Serialize(Root, Writer)) return false;
    return FFileHelper::SaveStringToFile(Text, *Filename);
}

int32 FFrontRoomsSidecarImporter::ApplyBoxColliders(AActor* Owner, const FFrontRoomsSidecarRecord& Record, TArray<UBoxComponent*>& OutComponents)
{
    OutComponents.Reset();
    if (Owner == nullptr || Record.bNoCollider) return 0;
    USceneComponent* Root = Owner->GetRootComponent();
    for (int32 Index = 0; Index < Record.Colliders.Num(); ++Index)
    {
        const FFrontRoomsSidecarBox& Box = Record.Colliders[Index];
        const FName ComponentName = MakeUniqueObjectName(Owner, UBoxComponent::StaticClass(), FName(*FString::Printf(TEXT("%s_Collider_%d"), *Record.Name, Index)));
        UBoxComponent* Component = NewObject<UBoxComponent>(Owner, ComponentName);
        if (Component == nullptr) continue;
        Component->SetBoxExtent(Box.Size * (FrontRoomsSidecarPrivate::UnrealCentimetresPerMetre / 2.0), false);
        Component->SetRelativeLocation(Box.Centre * FrontRoomsSidecarPrivate::UnrealCentimetresPerMetre);
        Component->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Component->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        if (Root != nullptr) Component->AttachToComponent(Root, FAttachmentTransformRules::KeepRelativeTransform);
        Component->RegisterComponent();
        OutComponents.Add(Component);
    }
    return OutComponents.Num();
}

bool FFrontRoomsSidecarImporter::ApplyToImportedAssets(const FString& AssetRoot, const TArray<FFrontRoomsSidecarRecord>& Records, FFrontRoomsSidecarImportReport& InOutReport, bool bAssetForwardX)
{
#if !WITH_EDITOR
    InOutReport.AssetErrors.Add(TEXT("sidecar asset factory requires an editor build"));
    return false;
#else
    InOutReport.bAssetsRequested = true;
    InOutReport.AssetRecordCount = Records.Num();
    bool bAllApplied = true;
    for (const FFrontRoomsSidecarRecord& Record : Records)
    {
        FString MeshPath;
        UStaticMesh* Mesh = FrontRoomsSidecarPrivate::FindImportedMesh(AssetRoot, Record.Name, MeshPath);
        if (Mesh == nullptr)
        {
            ++InOutReport.AssetSkippedCount;
            InOutReport.SkippedAssets.Add(Record.Name);
            InOutReport.AssetErrors.Add(FString::Printf(TEXT("%s: imported StaticMesh not found"), *Record.Name));
            bAllApplied = false;
            continue;
        }

        Mesh->Modify();
        FString SocketError;
        if (!FrontRoomsSidecarPrivate::ApplyAnchorSockets(*Mesh, Record, bAssetForwardX, SocketError))
        {
            ++InOutReport.AssetSkippedCount;
            InOutReport.SkippedAssets.Add(Record.Name);
            InOutReport.AssetErrors.Add(FString::Printf(TEXT("%s: %s"), *Record.Name, *SocketError));
            bAllApplied = false;
            continue;
        }

        FMetaData& Metadata = Mesh->GetOutermost()->GetMetaData();
        int32 AppliedBoxes = 0;
        if (Record.bNoCollider || Record.Colliders.Num() > 0)
        {
            Mesh->CreateBodySetup();
            if (UBodySetup* BodySetup = Mesh->GetBodySetup())
            {
                BodySetup->Modify();
                if (Record.bNoCollider)
                {
                    BodySetup->AggGeom.EmptyElements();
                    BodySetup->DefaultInstance.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                }
                else
                {
                    BodySetup->AggGeom.BoxElems.Reset();
                    if (FString(Metadata.GetValue(Mesh, TEXT("FrontRooms.NoCollider"))) == TEXT("true") &&
                        BodySetup->DefaultInstance.GetCollisionProfileName() == UCollisionProfile::NoCollision_ProfileName)
                    {
                        BodySetup->DefaultInstance.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
                    }
                }
                for (const FFrontRoomsSidecarBox& Box : Record.Colliders)
                {
                    FKBoxElem Element;
                    Element.Center = FrontRoomsSidecarPrivate::ToAssetPoint(Box.Centre, bAssetForwardX);
                    const FVector SizeCm = FrontRoomsSidecarPrivate::ToAssetSize(Box.Size, bAssetForwardX);
                    Element.X = SizeCm.X;
                    Element.Y = SizeCm.Y;
                    Element.Z = SizeCm.Z;
                    BodySetup->AggGeom.BoxElems.Add(Element);
                    ++AppliedBoxes;
                }
                BodySetup->CollisionTraceFlag = CTF_UseSimpleAsComplex;
                BodySetup->InvalidatePhysicsData();
                BodySetup->CreatePhysicsMeshes();
                Mesh->SetCustomizedCollision(true);
                InOutReport.AssetColliderCount += AppliedBoxes;
            }
        }

#if WITH_EDITORONLY_DATA
        if (Record.bHasLod && Record.LodRatios.Num() > 0 && Mesh->GetNumSourceModels() > 0)
        {
            const int32 Count = FMath::Min(Mesh->GetNumSourceModels(), Record.LodRatios.Num());
            for (int32 LodIndex = 0; LodIndex < Count; ++LodIndex)
            {
                const float Ratio = Record.LodRatios[LodIndex];
                if (Ratio < 0.0f) continue;
                Mesh->GetSourceModel(LodIndex).ScreenSize.Default = FMath::Clamp(Ratio, 0.01f, 1.0f);
                ++InOutReport.AssetLodCount;
            }
        }
#endif

        // Distances are in metres. Only authored ratios drive UE screen sizes.
        Metadata.SetValue(Mesh, TEXT("FrontRooms.SidecarSha1"), *Record.SourceSha1);
        Metadata.SetValue(Mesh, TEXT("FrontRooms.Units"), TEXT("UnityMetres;UnrealCentimetres"));
        Metadata.SetValue(Mesh, TEXT("FrontRooms.AnchorCount"), *LexToString(Record.Anchors.Num()));
        Metadata.SetValue(Mesh, TEXT("FrontRooms.AnchorNames"), *FrontRoomsSidecarPrivate::JoinAnchorNames(Record.Anchors));
        Metadata.SetValue(Mesh, TEXT("FrontRooms.LodDistances"), *FrontRoomsSidecarPrivate::JoinFloats(Record.LodDistances));
        Metadata.SetValue(Mesh, TEXT("FrontRooms.LodRatios"), *FrontRoomsSidecarPrivate::JoinFloats(Record.LodRatios));
        Metadata.SetValue(Mesh, TEXT("FrontRooms.ColliderCount"), *LexToString(AppliedBoxes));
        Metadata.SetValue(Mesh, TEXT("FrontRooms.NoCollider"), Record.bNoCollider ? TEXT("true") : TEXT("false"));
        Metadata.SetValue(Mesh, TEXT("FrontRooms.FrontAxis"), *Record.FrontAxis);

        if (!FrontRoomsSidecarPrivate::SaveMeshPackage(Mesh))
        {
            ++InOutReport.AssetSkippedCount;
            InOutReport.SkippedAssets.Add(Record.Name);
            InOutReport.AssetErrors.Add(FString::Printf(TEXT("%s: failed to save %s"), *Record.Name, *MeshPath));
            bAllApplied = false;
            continue;
        }
        InOutReport.AssetAnchorCount += Record.Anchors.Num();
        ++InOutReport.AssetAppliedCount;
        InOutReport.AppliedAssets.Add(MeshPath);
    }
    return bAllApplied;
#endif
}

bool FFrontRoomsSidecarImporter::VerifyImportedAssets(const FString& AssetRoot, const TArray<FFrontRoomsSidecarRecord>& Records, FFrontRoomsSidecarImportReport& InOutReport, bool bAssetForwardX)
{
    InOutReport.bAssetVerificationRequested = true;
    InOutReport.AssetRecordCount = Records.Num();
#if !WITH_EDITOR
    InOutReport.AssetErrors.Add(TEXT("sidecar asset verification requires an editor build"));
    return false;
#else
    for (const FFrontRoomsSidecarRecord& Record : Records)
    {
        FString MeshPath;
        UStaticMesh* Mesh = FrontRoomsSidecarPrivate::FindImportedMesh(AssetRoot, Record.Name, MeshPath);
        FString Error;
        if (Mesh == nullptr) Error = TEXT("saved mesh could not be loaded");
        else if (FrontRoomsSidecarPrivate::VerifySidecarMesh(*Mesh, Record, bAssetForwardX, Error))
        {
            ++InOutReport.AssetVerifiedCount;
            continue;
        }
        InOutReport.AssetErrors.Add(FString::Printf(TEXT("%s: %s"), *Record.Name, *Error));
    }
    return InOutReport.AssetVerifiedCount == Records.Num();
#endif
}
