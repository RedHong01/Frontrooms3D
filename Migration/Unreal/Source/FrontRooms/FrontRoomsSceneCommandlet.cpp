#include "FrontRoomsSceneCommandlet.h"
#include "FrontRoomsTitleEffectsMaterial.h"
#include "FrontRoomsTitleDoorMaterials.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "HAL/FileManager.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/JsonSerializer.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshOperations.h"
#include "UObject/SavePackage.h"

namespace
{
    using FObject = TSharedPtr<FJsonObject>;
    using FValues = TArray<TSharedPtr<FJsonValue>>;

    FObject ReadJson(const FString& Path)
    {
        FString Json;
        FObject Root;
        if (FFileHelper::LoadFileToString(Json, *Path))
        {
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root);
        }
        return Root;
    }

    FObject Child(const FObject& Object, const TCHAR* Key)
    {
        const FObject* Value = nullptr;
        return Object && Object->TryGetObjectField(Key, Value) ? *Value : FObject();
    }

    const FValues& List(const FObject& Object, const TCHAR* Key)
    {
        static const FValues Empty;
        const FValues* Values = nullptr;
        return Object && Object->TryGetArrayField(Key, Values) ? *Values : Empty;
    }

    FString Text(const FObject& Object, const TCHAR* Key)
    {
        FString Result;
        if (Object) Object->TryGetStringField(Key, Result);
        return Result;
    }

    double Number(const FObject& Object, const TCHAR* Key, double Default = 0)
    {
        double Result;
        return Object && Object->TryGetNumberField(Key, Result) ? Result : Default;
    }

    bool Flag(const FObject& Object, const TCHAR* Key, bool Default)
    {
        bool Result;
        return Object && Object->TryGetBoolField(Key, Result) ? Result : Default;
    }

    FVector Axes(const FObject& Point, double Default = 0)
    {
        return FVector(Number(Point, TEXT("z"), Default), Number(Point, TEXT("x"), Default), Number(Point, TEXT("y"), Default));
    }

    FTransform LocalTransform(const FObject& Node)
    {
        const FObject Rotation = Child(Node, TEXT("rotation"));
        const FVector Axis = Axes(Rotation);
        const FQuat Orientation(Axis.X, Axis.Y, Axis.Z, Number(Rotation, TEXT("w"), 1));
        return FTransform(Orientation.GetNormalized(), Axes(Child(Node, TEXT("position"))) * 100.0, Axes(Child(Node, TEXT("scale")), 1));
    }

    FString AssetPath(const FString& Package)
    {
        return Package + TEXT(".") + FPackageName::GetLongPackageAssetName(Package);
    }

    TMap<FString, FString> ImportedMeshFolders(const FString& BridgePath)
    {
        TMap<FString, FString> Result;
        if (BridgePath.IsEmpty()) return Result;
        const FObject Bridge = ReadJson(BridgePath);
        for (const auto& Value : List(Bridge, TEXT("files")))
        {
            const FObject Entry = Value->AsObject();
            const FString Folder = Text(Entry, TEXT("unrealFolder"));
            if (Text(Entry, TEXT("kind")) == TEXT("mesh") && Folder.StartsWith(TEXT("/Game/FrontRooms/UnityImported/")))
                Result.Add(Text(Entry, TEXT("source")), Folder);
        }
        return Result;
    }

    UStaticMesh* FindMesh(const FObject& Mesh, const FObject& Bindings, const TMap<FString, FString>& SourceFolders, const TArray<FAssetData>& Assets)
    {
        const FString Explicit = Text(Bindings, *Text(Mesh, TEXT("id")));
        if (!Explicit.IsEmpty()) return LoadObject<UStaticMesh>(nullptr, *Explicit);

        const FObject Asset = Child(Mesh, TEXT("asset"));
        const FString MeshName = Text(Asset, TEXT("name"));
        const FString SourcePath = Text(Asset, TEXT("path"));
        const FString ExactFolder = SourceFolders.FindRef(SourcePath);
        const FString FolderSuffix = TEXT("/") + FPaths::GetBaseFilename(SourcePath);
        if (MeshName.IsEmpty() || FolderSuffix.Len() <= 1) return nullptr;
        if (!SourceFolders.IsEmpty() && ExactFolder.IsEmpty()) return nullptr;

        const FAssetData* Exact = nullptr;
        const FAssetData* Compatible = nullptr;
        int32 ExactCount = 0;
        int32 CompatibleCount = 0;
        for (const FAssetData& Candidate : Assets)
        {
            const FString PackageFolder = Candidate.PackagePath.ToString();
            if (ExactFolder.IsEmpty() ? !PackageFolder.EndsWith(FolderSuffix, ESearchCase::IgnoreCase)
                                      : !PackageFolder.Equals(ExactFolder, ESearchCase::IgnoreCase)) continue;
            const FString Name = Candidate.AssetName.ToString();
            if (Name.Equals(MeshName, ESearchCase::IgnoreCase))
            {
                Exact = &Candidate;
                ++ExactCount;
            }
            else if (Name.EndsWith(TEXT("_") + MeshName, ESearchCase::IgnoreCase))
            {
                Compatible = &Candidate;
                ++CompatibleCount;
            }
        }
        if (ExactCount == 1) return Cast<UStaticMesh>(Exact->GetAsset());
        return ExactCount == 0 && CompatibleCount == 1 ? Cast<UStaticMesh>(Compatible->GetAsset()) : nullptr;
    }

    UStaticMesh* BuildEmbedded(const FObject& Source, const FString& Folder)
    {
        const FString MeshName = TEXT("SM_") + FMD5::HashAnsiString(*Text(Source, TEXT("id")));
        const FString PackageName = Folder / MeshName;
        if (FPackageName::DoesPackageExist(PackageName))
        {
            return LoadObject<UStaticMesh>(nullptr, *AssetPath(PackageName));
        }

        const FValues& Points = List(Source, TEXT("vertices"));
        const FValues& Normals = List(Source, TEXT("normals"));
        const FValues& UVs = List(Source, TEXT("uv0"));
        const FValues& SecondaryUVs = List(Source, TEXT("uv1"));
        const FValues& Colors = List(Source, TEXT("colors"));
        const FValues& Sections = List(Source, TEXT("sections"));
        if (Points.IsEmpty() || Sections.IsEmpty()) return nullptr;
        const bool bHaveNormals = Normals.Num() == Points.Num();

        FMeshDescription Description;
        FStaticMeshAttributes Attributes(Description);
        Attributes.Register();
        auto Positions = Attributes.GetVertexPositions();
        auto InstanceNormals = Attributes.GetVertexInstanceNormals();
        auto InstanceUVs = Attributes.GetVertexInstanceUVs();
        auto InstanceColors = Attributes.GetVertexInstanceColors();
        auto SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();
        InstanceUVs.SetNumChannels(SecondaryUVs.Num() == Points.Num() ? 2 : 1);
        TArray<FVertexID> VertexIds;
        VertexIds.Reserve(Points.Num());
        for (const auto& Point : Points)
        {
            const FVertexID Vertex = Description.CreateVertex();
            Positions[Vertex] = FVector3f(Axes(Point->AsObject()) * 100.0);
            VertexIds.Add(Vertex);
        }

        TArray<FStaticMaterial> Slots;
        for (const auto& SectionValue : Sections)
        {
            const FObject Section = SectionValue->AsObject();
            const FValues& Indices = List(Section, TEXT("indices"));
            if (Text(Section, TEXT("topology")) != TEXT("Triangles") || Indices.Num() % 3 != 0) return nullptr;

            const FName Slot(*FString::Printf(TEXT("Slot_%d"), Slots.Num()));
            Slots.Emplace(nullptr, Slot, Slot);
            const FPolygonGroupID Group = Description.CreatePolygonGroup();
            SlotNames[Group] = Slot;

            for (int32 First = 0; First < Indices.Num(); First += 3)
            {
                int32 Corners[3] = {};
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    double Index;
                    if (!Indices[First + Corner]->TryGetNumber(Index) || Index < 0 || Index >= VertexIds.Num() ||
                        static_cast<int32>(Index) != Index) return nullptr;
                    Corners[Corner] = static_cast<int32>(Index);
                }
                const FVector3f A = Positions[VertexIds[Corners[0]]];
                const FVector3f B = Positions[VertexIds[Corners[1]]];
                const FVector3f C = Positions[VertexIds[Corners[2]]];
                const FVector3f FaceNormal = FVector3f::CrossProduct(C - A, B - A);
                if (FaceNormal.IsNearlyZero()) continue;
                if (bHaveNormals)
                {
                    const FVector AuthoredNormal = Axes(Normals[Corners[0]]->AsObject()) +
                        Axes(Normals[Corners[1]]->AsObject()) + Axes(Normals[Corners[2]]->AsObject());
                    if (FVector::DotProduct(FVector(FaceNormal), AuthoredNormal) < 0) Swap(Corners[1], Corners[2]);
                }

                FVertexInstanceID Instances[3];
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    const int32 Index = Corners[Corner];
                    const FVertexInstanceID Instance = Description.CreateVertexInstance(VertexIds[Index]);
                    Instances[Corner] = Instance;
                    if (bHaveNormals) InstanceNormals[Instance] = FVector3f(Axes(Normals[Index]->AsObject()).GetSafeNormal());
                    if (Colors.IsValidIndex(Index))
                    {
                        const auto Color = Colors[Index]->AsObject();
                        InstanceColors[Instance] = FVector4f(Number(Color, TEXT("r")), Number(Color, TEXT("g")),
                            Number(Color, TEXT("b")), Number(Color, TEXT("a"), 1));
                    }
                    if (InstanceUVs.GetNumChannels() == 2)
                    {
                        const auto UV = SecondaryUVs[Index]->AsObject();
                        InstanceUVs.Set(Instance, 1, FVector2f(Number(UV, TEXT("x")), 1.0 - Number(UV, TEXT("y"))));
                    }
                    if (UVs.IsValidIndex(Index))
                    {
                        const FObject UV = UVs[Index]->AsObject();
                        InstanceUVs.Set(Instance, 0, FVector2f(Number(UV, TEXT("x")), 1.0 - Number(UV, TEXT("y"))));
                    }
                }
                Description.CreateTriangle(Group, MakeArrayView(Instances));
            }
        }
        if (Description.Triangles().Num() == 0) return nullptr;

        FStaticMeshOperations::ComputeTriangleTangentsAndNormals(Description);
        FStaticMeshOperations::ComputeTangentsAndNormals(Description, bHaveNormals ? EComputeNTBsFlags::Tangents : EComputeNTBsFlags::Normals);
        UPackage* Package = CreatePackage(*PackageName);
        UStaticMesh* Mesh = NewObject<UStaticMesh>(Package, *MeshName, RF_Public | RF_Standalone);
        Mesh->SetStaticMaterials(Slots);
        UStaticMesh::FBuildMeshDescriptionsParams Build;
        Build.bUseHashAsGuid = true;
        if (!Mesh->BuildFromMeshDescriptions({&Description}, Build)) return nullptr;
        Mesh->GetBodySetup()->CollisionTraceFlag = CTF_UseComplexAsSimple;

        FSavePackageArgs Save;
        Save.TopLevelFlags = RF_Public | RF_Standalone;
        const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
        if (!UPackage::SavePackage(Package, Mesh, *Filename, Save)) return nullptr;
        FAssetRegistryModule::AssetCreated(Mesh);
        return Mesh;
    }

    enum class ERoomArt { TitleVignettes, TitleDoors, StationEntrance };

    int32 BakeTitleArt(const FString& Source, const FString& BridgePath, const FString& RuntimePath, ERoomArt Scope)
    {
        const auto Catalog = ReadJson(Source);
        const bool bStation = Scope == ERoomArt::StationEntrance;
        const bool bDoors = Scope != ERoomArt::TitleVignettes;
        const TCHAR* Schema = bStation ? TEXT("frontrooms.unreal.station-entrance")
            : bDoors ? TEXT("frontrooms.unreal.title-doors") : TEXT("frontrooms.unreal.title-vignettes");
        const TCHAR* Entries = bStation ? TEXT("parts") : bDoors ? TEXT("doors") : TEXT("families");
        if (!Catalog || Text(Catalog, TEXT("schema")) != Schema ||
            Number(Catalog, TEXT("version")) != 1 || List(Catalog, Entries).IsEmpty() ||
            List(Catalog, TEXT("meshes")).IsEmpty() || RuntimePath.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("Provide a Unity title art catalog and -TitleRuntime=<output JSON>."));
            return 1;
        }

        const TMap<FString, FString> Folders = ImportedMeshFolders(BridgePath);
        if (Folders.IsEmpty())
        {
            UE_LOG(LogTemp, Error, TEXT("Provide -AssetBridge with the imported static mesh folders."));
            return 1;
        }
        auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
        Registry.SearchAllAssets(true);
        TArray<FAssetData> Imported;
        Registry.GetAssetsByPath(FName(TEXT("/Game/FrontRooms/UnityImported")), Imported, true);
        Imported.RemoveAll([](const auto& Data) { return Data.AssetClassPath != UStaticMesh::StaticClass()->GetClassPathName(); });

        // The packages contain only reusable room-local art. Native programme logic chooses when and where it is attached.
        const auto Hash = LexToString(FMD5Hash::HashFile(*Source));
        const TCHAR* GeometryFolder = bStation ? TEXT("/Game/FrontRooms/UnityImported/StationEntrance/")
            : bDoors ? TEXT("/Game/FrontRooms/UnityImported/TitleDoors/") : TEXT("/Game/FrontRooms/UnityImported/TitleVignettes/");
        const FString Geometry = GeometryFolder + Hash;
        const FObject Overrides = MakeShared<FJsonObject>();
        int32 Bound = 0, Embedded = 0, Missing = 0;
        TMap<int32, int32> EmbeddedSlotCounts;
        for (const auto& Value : List(Catalog, TEXT("meshes")))
        {
            const FObject Record = Value->AsObject();
            if (!Record) { ++Missing; continue; }
            const FString Id = FString::FromInt(static_cast<int32>(Number(Record, TEXT("id"), -1.0)));
            Record->SetStringField(TEXT("id"), TEXT("title-mesh:") + Id);
            const bool bIsEmbedded = !List(Record, TEXT("vertices")).IsEmpty();
            UStaticMesh* Mesh = bIsEmbedded
                ? BuildEmbedded(Record, Geometry)
                : FindMesh(Record, Overrides, Folders, Imported);
            Record->SetNumberField(TEXT("id"), FCString::Atoi(*Id));
            if (Mesh)
            {
                ++Bound;
                if (bIsEmbedded)
                {
                    ++Embedded;
                    EmbeddedSlotCounts.Add(FCString::Atoi(*Id), Mesh->GetStaticMaterials().Num());
                }
                Record->SetStringField(TEXT("package"), Mesh->GetPathName());
            }
            else
            {
                const auto Asset = Child(Record, TEXT("asset"));
                UE_LOG(LogTemp, Error, TEXT("Title vignette mesh %s unresolved: %s (%s)."), *Id,
                    *Text(Asset, TEXT("name")), *Text(Asset, TEXT("path")));
                ++Missing;
            }
            for (const TCHAR* Field : {TEXT("vertices"), TEXT("normals"), TEXT("uv0"), TEXT("uv1"), TEXT("colors"), TEXT("sections")})
                Record->RemoveField(Field);
        }
        int32 BoundMaterials = 0, MissingMaterials = 0;
        TSet<int32> BoundMaterialIds;
        for (const auto& Value : List(Catalog, TEXT("materials")))
        {
            const FObject Record = Value->AsObject();
            if (!Record) { ++MissingMaterials; continue; }
            FString Name = Text(Child(Record, TEXT("asset")), TEXT("name"));
            Name.RemoveFromEnd(TEXT(" (Instance)"));
            const FString Package = TEXT("/Game/FrontRooms/UnityImported/Materials/M_") + Name;
            const int32 MaterialId = static_cast<int32>(Number(Record, TEXT("id"), -1));
            if (auto* Native = bDoors ? FrontRoomsTitleDoorMaterials::Bake(Record, false, bStation)
                : FrontRoomsTitleEffectsMaterial::Bake(Record))
            {
                Record->SetStringField(TEXT("package"), Native->GetPathName());
                if (MaterialId >= 0) BoundMaterialIds.Add(MaterialId);
                ++BoundMaterials;
            }
            else if (FPackageName::IsValidLongPackageName(Package) && FPackageName::DoesPackageExist(Package))
            {
                Record->SetStringField(TEXT("package"), AssetPath(Package));
                if (MaterialId >= 0) BoundMaterialIds.Add(MaterialId);
                ++BoundMaterials;
            }
            else
            {
                ++MissingMaterials;
                if (bDoors) UE_LOG(LogTemp, Error, TEXT("Unresolved title door material %s."), *Name);
            }
        }

        int32 CheckedEmbeddedSlots = 0;
        int32 MissingEmbeddedSlots = 0;
        for (const auto& Entry : List(Catalog, Entries))
        {
            const auto Profile = Entry->AsObject();
            for (const auto& Value : List(Profile, TEXT("nodes")))
            {
                const auto Node = Value->AsObject();
                if (!Flag(Node, TEXT("active"), false) || !Flag(Node, TEXT("render"), false)) continue;
                const int32 MeshId = static_cast<int32>(Number(Node, TEXT("mesh"), -1));
                const int32* ExpectedSlots = EmbeddedSlotCounts.Find(MeshId);
                if (!ExpectedSlots) continue;

                // Embedded geometry is shared across renderers. Its real surfaces come from this node's overrides.
                const auto& Slots = List(Node, TEXT("materials"));
                for (int32 Slot = 0; Slot < *ExpectedSlots; ++Slot)
                {
                    ++CheckedEmbeddedSlots;
                    double Id = -1;
                    if (Slots.IsValidIndex(Slot) && Slots[Slot]->TryGetNumber(Id)
                        && Id >= 0 && Id <= MAX_int32 && Id == static_cast<int32>(Id)
                        && BoundMaterialIds.Contains(static_cast<int32>(Id)))
                    {
                        continue;
                    }
                    ++MissingEmbeddedSlots;
                    UE_LOG(LogTemp, Error, TEXT("Visible embedded title node %s has no authored material at mesh %d slot %d."),
                        *Text(Node, TEXT("name")), MeshId, Slot);
                }
            }
        }
        if (MissingEmbeddedSlots > 0)
        {
            UE_LOG(LogTemp, Error, TEXT("Preserved the previous title runtime manifest. Missing %d of %d embedded renderer bindings."),
                MissingEmbeddedSlots, CheckedEmbeddedSlots);
            return 2;
        }

        if (bStation && (Missing > 0 || MissingMaterials > 0))
        {
            UE_LOG(LogTemp, Error, TEXT("Preserved the previous station entrance manifest. Missing %d meshes and %d materials."),
                Missing, MissingMaterials);
            return 2;
        }

        Catalog->SetNumberField(TEXT("checkedEmbeddedRendererSlots"), CheckedEmbeddedSlots);
        Catalog->SetStringField(TEXT("templateHash"), Hash);
        Catalog->SetNumberField(TEXT("boundMeshes"), Bound);
        Catalog->SetNumberField(TEXT("embeddedMeshes"), Embedded);
        Catalog->SetNumberField(TEXT("missingMeshes"), Missing);
        Catalog->SetNumberField(TEXT("boundMaterials"), BoundMaterials);
        Catalog->SetNumberField(TEXT("missingMaterials"), MissingMaterials);
        FString Json;
        FJsonSerializer::Serialize(Catalog.ToSharedRef(), TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Json));
        IFileManager::Get().MakeDirectory(*FPaths::GetPath(RuntimePath), true);
        if (!FFileHelper::SaveStringToFile(Json + TEXT("\n"), *RuntimePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
        {
            UE_LOG(LogTemp, Error, TEXT("Could not write title runtime art manifest %s."), *RuntimePath);
            return 1;
        }
        UE_LOG(LogTemp, Display, TEXT("FrontRooms title art catalog: entries=%d, meshes=%d, embedded=%d, missingMeshes=%d, materials=%d, deferredMaterials=%d, embeddedRendererSlots=%d, file=%s."),
            List(Catalog, Entries).Num(), Bound, Embedded, Missing, BoundMaterials, MissingMaterials, CheckedEmbeddedSlots, *RuntimePath);
        return Missing == 0 && (!bDoors || MissingMaterials == 0) ? 0 : 2;
    }


    template <typename T>
    T* AddComponent(AActor* Actor)
    {
        T* Component = NewObject<T>(Actor, NAME_None, RF_Transactional);
        Actor->AddInstanceComponent(Component);
        Component->SetupAttachment(Actor->GetRootComponent());
        return Component;
    }

    bool AddCollider(AActor* Actor, const FObject& Source, UStaticMesh* ColliderMesh)
    {
        if (!Flag(Source, TEXT("enabled"), true)) return true;

        const FString Type = Text(Source, TEXT("type"));
        UPrimitiveComponent* Component = nullptr;
        if (Type == TEXT("BoxCollider"))
        {
            UBoxComponent* Box = AddComponent<UBoxComponent>(Actor);
            Box->InitBoxExtent(Axes(Child(Source, TEXT("size"))) * 50.0);
            Component = Box;
        }
        else if (Type == TEXT("SphereCollider"))
        {
            USphereComponent* Sphere = AddComponent<USphereComponent>(Actor);
            Sphere->InitSphereRadius(Number(Source, TEXT("radius")) * 100.0);
            Component = Sphere;
        }
        else if (Type == TEXT("CapsuleCollider"))
        {
            UCapsuleComponent* Capsule = AddComponent<UCapsuleComponent>(Actor);
            const float Radius = Number(Source, TEXT("radius")) * 100.0;
            Capsule->InitCapsuleSize(Radius, FMath::Max(Radius, static_cast<float>(Number(Source, TEXT("height")) * 50.0)));
            const int32 Direction = Number(Source, TEXT("direction"), 1);
            const FVector Axis = Direction == 0 ? FVector::RightVector : Direction == 2 ? FVector::ForwardVector : FVector::UpVector;
            Capsule->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::UpVector, Axis));
            Component = Capsule;
        }
        else if (Type == TEXT("MeshCollider") && ColliderMesh)
        {
            UStaticMeshComponent* Collision = AddComponent<UStaticMeshComponent>(Actor);
            Collision->SetStaticMesh(ColliderMesh);
            Collision->SetVisibility(false);
            Collision->SetHiddenInGame(true);
            Component = Collision;
        }
        if (!Component) return false;
        const bool bTrigger = Flag(Source, TEXT("trigger"), false);
        Component->SetRelativeLocation(Axes(Child(Source, TEXT("center"))) * 100.0);
        Component->SetCollisionProfileName(bTrigger ? TEXT("OverlapAll") : TEXT("BlockAll"));
        Component->SetGenerateOverlapEvents(bTrigger);
        Component->RegisterComponent();
        return true;
    }

    bool AddLight(AActor* Actor, const FObject& Source)
    {
        if (!Flag(Source, TEXT("enabled"), true)) return true;

        const FString Type = Text(Source, TEXT("type"));
        ULightComponent* Light = nullptr;
        if (Type == TEXT("Directional"))
        {
            Light = AddComponent<UDirectionalLightComponent>(Actor);
        }
        else if (Type == TEXT("Point") || Type == TEXT("Spot"))
        {
            ULocalLightComponent* Local = nullptr;
            if (Type == TEXT("Spot"))
            {
                USpotLightComponent* Spot = AddComponent<USpotLightComponent>(Actor);
                Spot->SetOuterConeAngle(Number(Source, TEXT("spotAngle")) * 0.5);
                Spot->SetInnerConeAngle(Number(Source, TEXT("innerSpotAngle")) * 0.5);
                Local = Spot;
            }
            else
            {
                Local = AddComponent<UPointLightComponent>(Actor);
            }
            Local->SetAttenuationRadius(Number(Source, TEXT("range")) * 100.0);
            Local->SetIntensityUnits(ELightUnits::Lumens);
            Light = Local;
        }
        if (!Light) return false;
        const FObject Color = Child(Source, TEXT("color"));
        Light->SetLightColor(FLinearColor(Number(Color, TEXT("r"), 1), Number(Color, TEXT("g"), 1), Number(Color, TEXT("b"), 1)));
        // Local preview lights use UE lumens. Review exposure and calibrate separately.
        Light->SetIntensity(Number(Source, TEXT("intensity")) * (Type == TEXT("Directional") ? 1.0 : 1000.0));
        Light->SetCastShadows(Text(Source, TEXT("shadows")) != TEXT("None"));
        Light->RegisterComponent();
        return true;
    }

    const FObject* MeshDefinition(const TMap<FString, FObject>& Meshes, const FString& Id)
    {
        return Id.IsEmpty() ? nullptr : Meshes.Find(Id);
    }
}
#endif

UFrontRoomsSceneCommandlet::UFrontRoomsSceneCommandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UFrontRoomsSceneCommandlet::Main(const FString& Params)
{
#if !WITH_EDITOR
    return 1;
#else
    FString SnapshotPath, OutputLevel, BindingsPath, ReportPath, BridgePath;
    FParse::Value(*Params, TEXT("Snapshot="), SnapshotPath);
    FParse::Value(*Params, TEXT("OutputLevel="), OutputLevel);
    FParse::Value(*Params, TEXT("Bindings="), BindingsPath);
    FParse::Value(*Params, TEXT("AssetBridge="), BridgePath);
    FString TitleSource, TitleRuntime;
    if (FParse::Value(*Params, TEXT("StationEntranceArt="), TitleSource))
    {
        FParse::Value(*Params, TEXT("StationEntranceRuntime="), TitleRuntime);
        return BakeTitleArt(TitleSource, BridgePath, TitleRuntime, ERoomArt::StationEntrance);
    }
    const bool bTitleDoors = FParse::Value(*Params, TEXT("TitleDoors="), TitleSource);
    if (bTitleDoors || FParse::Value(*Params, TEXT("TitleVignettes="), TitleSource))
    {
        FParse::Value(*Params, TEXT("TitleRuntime="), TitleRuntime);
        return BakeTitleArt(TitleSource, BridgePath, TitleRuntime,
            bTitleDoors ? ERoomArt::TitleDoors : ERoomArt::TitleVignettes);
    }
    FParse::Value(*Params, TEXT("Report="), ReportPath);
    const FString Scope = TEXT("/Game/FrontRooms/UnityMapped/");
    if (SnapshotPath.IsEmpty() || ReportPath.IsEmpty() || !OutputLevel.StartsWith(Scope) ||
        !FPackageName::IsValidLongPackageName(OutputLevel) || FPackageName::DoesPackageExist(OutputLevel))
    {
        UE_LOG(LogTemp, Error, TEXT("Provide -Snapshot, -Report and a fresh -OutputLevel under %s."), *Scope);
        return 1;
    }

    const FObject Snapshot = ReadJson(SnapshotPath);
    const FObject Bindings = BindingsPath.IsEmpty() ? MakeShared<FJsonObject>() : ReadJson(BindingsPath);
    if (!Snapshot || !Bindings || Text(Snapshot, TEXT("schema")) != TEXT("frontrooms.unreal.scene-snapshot") ||
        Number(Snapshot, TEXT("schemaVersion")) != 1 || Text(Snapshot, TEXT("mapSpace")) != TEXT("unity-left-handed-y-up-metres") ||
        List(Snapshot, TEXT("nodes")).IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("Scene snapshot or bindings are missing or invalid."));
        return 1;
    }

    TMap<FString, FObject> Meshes;
    for (const auto& Value : List(Snapshot, TEXT("meshes")))
    {
        const FObject Object = Value->AsObject();
        const FString Id = Text(Object, TEXT("id"));
        if (Id.IsEmpty() || Meshes.Contains(Id))
        {
            UE_LOG(LogTemp, Error, TEXT("Duplicate or missing source mesh ID: %s"), *Id);
            return 1;
        }
        Meshes.Add(Id, Object);
    }

    const TMap<FString, FString> SourceFolders = ImportedMeshFolders(BridgePath);
    if (!BridgePath.IsEmpty() && SourceFolders.IsEmpty())
    {
        UE_LOG(LogTemp, Error, TEXT("The asset bridge contains no imported static mesh folders."));
        return 1;
    }

    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return 1;
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();

    auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FAssetData> RegistryAssets;
    Registry.GetAssetsByPath(FName(TEXT("/Game/FrontRooms/UnityImported")), RegistryAssets, true);
    RegistryAssets.RemoveAll([](const FAssetData& Data) { return Data.AssetClassPath != UStaticMesh::StaticClass()->GetClassPathName(); });

    const FString SnapshotHash = LexToString(FMD5Hash::HashFile(*SnapshotPath));
    const FString Geometry = Scope + TEXT("Geometry/") + SnapshotHash;
    const FObject MeshBindings = Child(Bindings, TEXT("meshes"));
    const FObject MaterialBindings = Child(Bindings, TEXT("materials"));
    TMap<FString, FString> MaterialNames;
    for (const auto& Value : List(Snapshot, TEXT("materials")))
    {
        const FObject Entry = Value->AsObject();
        MaterialNames.Add(Text(Entry, TEXT("id")), Text(Child(Entry, TEXT("asset")), TEXT("name")));
    }
    TMap<FString, UMaterialInterface*> ResolvedMaterials;
    const auto ResolveMaterial = [&](const FString& Id) -> UMaterialInterface*
    {
        if (Id.IsEmpty()) return nullptr;
        if (UMaterialInterface* const* Value = ResolvedMaterials.Find(Id)) return *Value;
        FString Target = Text(MaterialBindings, *Id);
        const FString Name = MaterialNames.FindRef(Id);
        if (Target.IsEmpty() && !Name.IsEmpty())
        {
            const FString Package = TEXT("/Game/FrontRooms/UnityImported/Materials/M_") + Name;
            if (FPackageName::IsValidLongPackageName(Package) && FPackageName::DoesPackageExist(Package))
            {
                Target = AssetPath(Package);
            }
        }
        UMaterialInterface* Material = Target.IsEmpty() ? nullptr : LoadObject<UMaterialInterface>(nullptr, *Target);
        ResolvedMaterials.Add(Id, Material);
        return Material;
    };

    TMap<FString, UStaticMesh*> Resolved;
    const auto ResolveMesh = [&](const FString& Id) -> UStaticMesh*
    {
        if (UStaticMesh* const* Value = Resolved.Find(Id)) return *Value;
        const FObject* Source = MeshDefinition(Meshes, Id);
        UStaticMesh* Mesh = nullptr;
        if (Source)
        {
            const FString Type = Text(*Source, TEXT("geometry"));
            if (Type == TEXT("embedded")) Mesh = BuildEmbedded(*Source, Geometry);
            if (Type == TEXT("asset")) Mesh = FindMesh(*Source, MeshBindings, SourceFolders, RegistryAssets);
        }
        Resolved.Add(Id, Mesh);
        return Mesh;
    };

    TMap<FString, USceneComponent*> Nodes;
    TSet<FString> Seen, MissingMeshes, MissingMaterials, MissingColliders, UnsupportedLights;
    int32 VisibleMeshes = 0;
    for (const auto& Value : List(Snapshot, TEXT("nodes")))
    {
        const FObject Node = Value->AsObject();
        const FString Id = Text(Node, TEXT("id"));
        const FString ParentId = Text(Node, TEXT("parentId"));
        if (Id.IsEmpty() || Seen.Contains(Id) || (!ParentId.IsEmpty() && !Seen.Contains(ParentId)))
        {
            UE_LOG(LogTemp, Error, TEXT("Invalid, duplicate or out-of-order node %s (parent %s)"), *Id, *ParentId);
            return 1;
        }
        Seen.Add(Id);
        USceneComponent* Parent = Nodes.FindRef(ParentId);
        if (!Flag(Node, TEXT("active"), true) || (!ParentId.IsEmpty() && !Parent)) continue;

        AActor* Actor = World->SpawnActor<AActor>();
        if (!Actor) return 1;
        Actor->SetActorLabel(Text(Node, TEXT("name")));
        Actor->Tags.Add(FName(*FMD5::HashAnsiString(*Id)));
        USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("UnityTransform"), RF_Transactional);
        Actor->AddInstanceComponent(Root);
        Actor->SetRootComponent(Root);
        if (Parent) Root->SetupAttachment(Parent);
        Root->SetRelativeTransform(LocalTransform(Node));
        Root->RegisterComponent();
        Nodes.Add(Id, Root);

        const FString MeshId = Text(Node, TEXT("mesh"));
        if (!MeshId.IsEmpty() && Flag(Node, TEXT("rendererEnabled"), true))
        {
            if (UStaticMesh* Mesh = ResolveMesh(MeshId))
            {
                UStaticMeshComponent* Render = AddComponent<UStaticMeshComponent>(Actor);
                Render->SetStaticMesh(Mesh);
                Render->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Render->SetCastShadow(Text(Node, TEXT("shadowCasting")) != TEXT("Off"));
                for (int32 Slot = 0; Slot < Render->GetNumMaterials(); ++Slot)
                {
                    const FValues& SourceMaterials = List(Node, TEXT("materials"));
                    if (!SourceMaterials.IsValidIndex(Slot)) continue;
                    const FString Material = SourceMaterials[Slot]->AsString();
                    if (UMaterialInterface* ResolvedMaterial = ResolveMaterial(Material)) Render->SetMaterial(Slot, ResolvedMaterial);
                    else if (!Material.IsEmpty()) MissingMaterials.Add(Material);
                }
                Render->RegisterComponent();
                ++VisibleMeshes;
            }
            else
            {
                MissingMeshes.Add(MeshId);
            }
        }

        for (const auto& ColliderValue : List(Node, TEXT("colliders")))
        {
            const FObject Collider = ColliderValue->AsObject();
            const FString ColliderMesh = Text(Collider, TEXT("mesh"));
            if (!AddCollider(Actor, Collider, ColliderMesh.IsEmpty() ? nullptr : ResolveMesh(ColliderMesh)))
            {
                MissingColliders.Add(Id + TEXT(": ") + Text(Collider, TEXT("type")) + TEXT(" ") + ColliderMesh);
            }
        }
        for (const auto& LightValue : List(Node, TEXT("light")))
        {
            const FObject Light = LightValue->AsObject();
            if (!AddLight(Actor, Light)) UnsupportedLights.Add(Id + TEXT(": ") + Text(Light, TEXT("type")));
        }
    }

    if (const FObject Spawn = Child(Snapshot, TEXT("spawn")))
    {
        if (const USceneComponent* MapRoot = Nodes.FindRef(TEXT("map")))
        {
            const FVector Foot = MapRoot->GetComponentTransform().TransformPosition(Axes(Spawn) * 100.0);
            if (APlayerStart* Entry = World->SpawnActor<APlayerStart>(Foot + FVector(0, 0, 100), MapRoot->GetComponentRotation()))
            {
                Entry->SetActorLabel(TEXT("Unity Entry"));
            }
        }
    }

    const bool bSaved = VisibleMeshes > 0 && UEditorLoadingAndSavingUtils::SaveMap(World, OutputLevel);
    const bool bComplete = bSaved && MissingMeshes.IsEmpty() && MissingMaterials.IsEmpty() &&
        MissingColliders.IsEmpty() && UnsupportedLights.IsEmpty();
    FObject Report = MakeShared<FJsonObject>();
    Report->SetStringField(TEXT("status"), bComplete ? TEXT("passed") : (bSaved ? TEXT("partial") : TEXT("failed")));
    Report->SetStringField(TEXT("sourceCommit"), Text(Snapshot, TEXT("sourceCommit")));
    Report->SetStringField(TEXT("snapshotMd5"), SnapshotHash);
    Report->SetStringField(TEXT("level"), bSaved ? OutputLevel : TEXT(""));
    Report->SetNumberField(TEXT("seed"), Number(Snapshot, TEXT("seed")));
    Report->SetNumberField(TEXT("builtChunks"), Number(Snapshot, TEXT("builtChunkCount")));
    Report->SetNumberField(TEXT("activeNodes"), Nodes.Num());
    Report->SetNumberField(TEXT("visibleMeshes"), VisibleMeshes);
    const auto Record = [&](const TCHAR* Key, const TSet<FString>& Items)
    {
        TArray<FString> Sorted = Items.Array();
        Sorted.Sort();
        FValues Values;
        for (const FString& Item : Sorted) Values.Add(MakeShared<FJsonValueString>(Item));
        Report->SetArrayField(Key, Values);
    };
    Record(TEXT("missingMeshes"), MissingMeshes);
    Record(TEXT("unboundMaterials"), MissingMaterials);
    Record(TEXT("missingColliders"), MissingColliders);
    Record(TEXT("unsupportedLights"), UnsupportedLights);

    FString Result;
    if (!FJsonSerializer::Serialize(Report.ToSharedRef(), TJsonWriterFactory<>::Create(&Result)) ||
        !FFileHelper::SaveStringToFile(Result, *ReportPath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) return 1;

    UE_LOG(LogTemp, Display, TEXT("Unity scene import: %s, %d visible meshes. Report: %s"), *Text(Report, TEXT("status")), VisibleMeshes, *ReportPath);
    return bComplete ? 0 : (bSaved ? 2 : 1);
#endif
}
