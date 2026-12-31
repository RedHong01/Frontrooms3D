#include "FrontRoomsShellMeshAsset.h"

#include "Engine/StaticMesh.h"
#include "HAL/IConsoleManager.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsShellMeshAsset
{
    namespace
    {
        FString PackageName(const TCHAR* Folder, const FString& Name)
        {
            return FString::Printf(TEXT("/Game/FrontRooms/Shell/%s/%s"), Folder, *Name);
        }

        TAutoConsoleVariable<int32> Detail(TEXT("FrontRooms.ShellDetail"), 1,
            TEXT("1: worn wall edges, skirting in lengths, ceiling tiles in their grid, tucked carpet. 0: plain boxes. For rooms built after the change."));
    }

    bool IsDetailed() { return Detail.GetValueOnGameThread() != 0; }

    UStaticMesh* Load(const TCHAR* Folder, const FString& Name)
    {
        // Read once and kept, so that no chunk waits for the disk.
        static TMap<FString, TWeakObjectPtr<UStaticMesh>> Known;
        const FString Path = PackageName(Folder, Name);
        auto& Mesh = Known.FindOrAdd(Path);
        if (!Mesh.IsValid())
        {
            Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn);
            if (Mesh.IsValid()) Mesh->AddToRoot();
        }
        return Mesh.Get();
    }

#if WITH_EDITOR
    bool Save(const TCHAR* Folder, const FString& Name, int32 Slots, FMeshDescription&& Description, TConstArrayView<FLod> Lods)
    {
        const FString Path = PackageName(Folder, Name);
        UPackage* Package = CreatePackage(*Path);
        Package->FullyLoad();
        UStaticMesh* Mesh = FindObject<UStaticMesh>(Package, *Name);
        const bool bNew = Mesh == nullptr;
        if (bNew) Mesh = NewObject<UStaticMesh>(Package, *Name, RF_Public | RF_Standalone);
        Mesh->GetStaticMaterials().Reset();
        for (int32 Slot = 0; Slot < Slots; ++Slot)
        {
            const FName SlotName(*FString::Printf(TEXT("Surface%d"), Slot));
            Mesh->GetStaticMaterials().Emplace(nullptr, SlotName, SlotName);
        }
        Mesh->SetNumSourceModels(0);
        for (const FLod& Lod : Lods)
        {
            auto& Model = Mesh->AddSourceModel();
            Model.BuildSettings.bRecomputeNormals = false;
            Model.BuildSettings.bRecomputeTangents = false;
            Model.BuildSettings.bGenerateLightmapUVs = false;
            Model.BuildSettings.bUseFullPrecisionUVs = true;
            Model.BuildSettings.bRemoveDegenerates = true;
            Model.ReductionSettings.PercentTriangles = Lod.Triangles;
            Model.ScreenSize = Lod.ScreenSize;
        }
        Mesh->SetAutoComputeLODScreenSize(false);
        Mesh->CreateMeshDescription(0, MoveTemp(Description));
        Mesh->CommitMeshDescription(0);
        Mesh->SetLightMapCoordinateIndex(0);
        Mesh->CreateBodySetup();
        Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData = true;
        Mesh->Build(true);
        Mesh->PostEditChange();
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        const FString File = FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension());
        if (!UPackage::SavePackage(Package, Mesh, *File, Args)) return false;
        if (bNew) FAssetRegistryModule::AssetCreated(Mesh);
        return true;
    }
#endif
}
