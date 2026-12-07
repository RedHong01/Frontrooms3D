#include "FrontRoomsWindowFracture.h"
#include "FrontRoomsRuntimeMesh.h"

#include "Algo/AllOf.h"
#include "Engine/StaticMesh.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsGlass, Log, All);

namespace
{
    struct FGlassLibrary
    {
        using FVersion = int32 (*)();
        using FCreate = UPTRINT (*)(uint32, double, double, double, int32, int32, int32, float, float);
        using FDestroy = void (*)(UPTRINT);
        using FMeshSize = int32 (*)(UPTRINT, int32, int32*, int32*);
        using FReadMesh = int32 (*)(UPTRINT, int32, FFrontRoomsGlassVertex*, int32, uint16*, int32);

        using FDebrisSize = int32 (*)(UPTRINT, int32*, int32*);
        using FReadDebris = int32 (*)(UPTRINT, FFrontRoomsGlassShard*, int32, FVector3f*, int32);

        FCreate Create = nullptr;
        FDestroy Destroy = nullptr;
        FMeshSize MeshSize = nullptr;
        FReadMesh ReadMesh = nullptr;
        FDebrisSize DebrisSize = nullptr;
        FReadDebris ReadDebris = nullptr;

        explicit operator bool() const { return Create && Destroy && MeshSize && ReadMesh; }
    };

    FGlassLibrary LoadFractureLibrary()
    {
#if PLATFORM_WINDOWS
        const FString Installed = FPaths::Combine(FPlatformProcess::BaseDir(), TEXT("FrontRoomsGlassNative.dll"));
        const TCHAR* BuiltLibrary = TEXT("GlassNative/win-x64/FrontRoomsGlassNative.dll");
        const FString UserBuild = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / BuiltLibrary);
        // A per-run -UserDir moves ProjectSavedDir, while UBT still stages the library below the project.
        const FString ProjectBuild = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir() / TEXT("Saved") / BuiltLibrary);
        const FString& LocalBuild = IFileManager::Get().FileExists(*UserBuild) ? UserBuild : ProjectBuild;
#if WITH_EDITOR
        const FString& Candidate = IFileManager::Get().FileExists(*LocalBuild) ? LocalBuild : Installed;
#else
        const FString& Candidate = IFileManager::Get().FileExists(*Installed) ? Installed : LocalBuild;
#endif
        if (!IFileManager::Get().FileExists(*Candidate))
        {
            UE_LOG(LogFrontRoomsGlass, Warning, TEXT("The compiled FrontRooms glass library was not found. Window collision and interaction are available."));
            return {};
        }
        void* Handle = FPlatformProcess::GetDllHandle(*Candidate);
        if (!Handle) return {};

        // NativeAOT libraries live for the lifetime of the process. Unloading
        // them at actor, floor or module teardown is unsupported by their runtime.
        const auto Version = reinterpret_cast<FGlassLibrary::FVersion>(FPlatformProcess::GetDllExport(Handle, TEXT("FrontRoomsGlassAbiVersion")));
        if (!Version || Version() != 1)
        {
            UE_LOG(LogFrontRoomsGlass, Error, TEXT("The FrontRooms glass library ABI is incompatible."));
            return {};
        }
        return {
            reinterpret_cast<FGlassLibrary::FCreate>(FPlatformProcess::GetDllExport(Handle, TEXT("FrontRoomsGlassCreate"))),
            reinterpret_cast<FGlassLibrary::FDestroy>(FPlatformProcess::GetDllExport(Handle, TEXT("FrontRoomsGlassDestroy"))),
            reinterpret_cast<FGlassLibrary::FMeshSize>(FPlatformProcess::GetDllExport(Handle, TEXT("FrontRoomsGlassMeshSize"))),
            reinterpret_cast<FGlassLibrary::FReadMesh>(FPlatformProcess::GetDllExport(Handle, TEXT("FrontRoomsGlassReadMesh"))),
            reinterpret_cast<FGlassLibrary::FDebrisSize>(FPlatformProcess::GetDllExport(Handle, TEXT("FrontRoomsGlassDebrisSize"))),
            reinterpret_cast<FGlassLibrary::FReadDebris>(FPlatformProcess::GetDllExport(Handle, TEXT("FrontRoomsGlassReadDebris")))
        };
#else
        return {};
#endif
    }

    bool ReadStage(const FGlassLibrary& Library, UPTRINT Handle, int32 Stage, FFrontRoomsGlassMeshData& Data)
    {
        int32 Vertices = 0;
        int32 Indices = 0;
        if (!Library.MeshSize(Handle, Stage, &Vertices, &Indices) ||
            Vertices < 0 || Vertices > MAX_uint16 || Indices < 0 || Indices > 400000 || Indices % 3 != 0)
            return false;
        Data.Vertices.SetNumUninitialized(Vertices);
        Data.Indices.SetNumUninitialized(Indices);
        if (!Library.ReadMesh(Handle, Stage, Data.Vertices.GetData(), Vertices, Data.Indices.GetData(), Indices))
            return false;
        return Algo::AllOf(Data.Indices, [Vertices](uint16 Index) { return Index < Vertices; });
    }

    FVector3f MapAxes(const float (&Unity)[3])
    {
        return FVector3f(Unity[2], Unity[0], Unity[1]);
    }
}

TSharedPtr<const FFrontRoomsWindowFractureData, ESPMode::ThreadSafe>
GenerateFrontRoomsWindowFracture(const FFrontRoomsWindowFractureInput& Input)
{
    static const FGlassLibrary Library = LoadFractureLibrary();
    if (!Library) return {};
    // Unity FrontRoomsGlassBreakable.GlassType defaults to Annealed6, using
    // the desktop profile and the frame's approved tooth band.
    const UPTRINT Handle = Library.Create(Input.Seed, Input.Impact.X, Input.Impact.Y, Input.Rotation, Input.Side,
        0, 0, Input.KeyA, Input.KeyB);
    if (!Handle) return {};

    auto Data = MakeShared<FFrontRoomsWindowFractureData, ESPMode::ThreadSafe>();
    const bool bRead = ReadStage(Library, Handle, 1, Data->CrackFins) &&
        ReadStage(Library, Handle, 2, Data->SeparatedPane) && ReadStage(Library, Handle, 3, Data->FrameTeeth);
    if (bRead && Library.DebrisSize && Library.ReadDebris)
    {
        int32 Shards = 0;
        int32 HullPoints = 0;
        if (Library.DebrisSize(Handle, &Shards, &HullPoints) && Shards >= 0 && Shards <= 256 &&
            HullPoints >= 0 && HullPoints <= 16384)
        {
            Data->Shards.SetNumUninitialized(Shards);
            Data->ShardHullPoints.SetNumUninitialized(HullPoints);
            if (!Library.ReadDebris(Handle, Data->Shards.GetData(), Shards, Data->ShardHullPoints.GetData(), HullPoints))
            {
                Data->Shards.Reset();
                Data->ShardHullPoints.Reset();
            }
        }
    }
    Library.Destroy(Handle);
    if (!bRead) return {};
    return Data;
}

UStaticMesh* BuildFrontRoomsGlassStage(UObject* Outer, const FFrontRoomsGlassMeshData& Source,
    UMaterialInterface* Glass, UMaterialInterface* Edges, UMaterialInterface* Foil)
{
    if (Source.Indices.IsEmpty()) return nullptr;

    FMeshDescription Description;
    FStaticMeshAttributes Attributes(Description);
    Attributes.Register();
    auto Positions = Attributes.GetVertexPositions();
    auto Normals = Attributes.GetVertexInstanceNormals();
    auto Tangents = Attributes.GetVertexInstanceTangents();
    auto Signs = Attributes.GetVertexInstanceBinormalSigns();
    auto Colors = Attributes.GetVertexInstanceColors();
    auto UVs = Attributes.GetVertexInstanceUVs();
    auto SlotNames = Attributes.GetPolygonGroupMaterialSlotNames();
    UVs.SetNumChannels(4);

    TArray<FStaticMaterial> Materials;
    TArray<FVertexInstanceID> Instances;
    Instances.Init(FVertexInstanceID(INDEX_NONE), Source.Vertices.Num());
    for (const uint16 Index : Source.Indices)
    {
        if (Instances[Index].GetValue() != INDEX_NONE) continue;
        const FFrontRoomsGlassVertex& Authored = Source.Vertices[Index];
        const FVertexID Vertex = Description.CreateVertex();
        const FVertexInstanceID Instance = Description.CreateVertexInstance(Vertex);
        Instances[Index] = Instance;
        Positions[Vertex] = MapAxes(Authored.Position) * 100.f;
        const FVector3f Normal = MapAxes(Authored.Normal).GetSafeNormal();
        Normals[Instance] = Normal;
        const FVector3f Along = FVector3f::RightVector - Normal.Y * Normal;
        Tangents[Instance] = Along.GetSafeNormal(UE_SMALL_NUMBER, FVector3f::UpVector);
        Signs[Instance] = 1.f;
        Colors[Instance] = FVector4f(Authored.Color[0] / 255.f, Authored.Color[1] / 255.f,
            Authored.Color[2] / 255.f, Authored.Color[3] / 255.f);
        // UV0 serves the imported UE materials. Keep the original Unity metre
        // coordinates and vertex shader keys on separate channels.
        UVs.Set(Instance, 0, FVector2f(.5f + Authored.RestUV[0] / 1.391f, .5f - Authored.RestUV[1] / 1.642f));
        UVs.Set(Instance, 1, FVector2f(Authored.RestUV[0], Authored.RestUV[1]));
        UVs.Set(Instance, 2, FVector2f(Authored.GlassKey[0], Authored.GlassKey[1]));
        UVs.Set(Instance, 3, FVector2f(Authored.GlassKey[2], Authored.GlassKey[3]));
    }

    FPolygonGroupID FaceGroup(INDEX_NONE);
    FPolygonGroupID EdgeGroup(INDEX_NONE);
    FPolygonGroupID FoilGroup(INDEX_NONE);
    const auto EnsureGroup = [&](int32 Kind)
    {
        const bool bEdge = Kind != 0;
        const bool bFoil = Kind == 4;
        FPolygonGroupID& Group = bFoil ? FoilGroup : bEdge ? EdgeGroup : FaceGroup;
        if (Group.GetValue() != INDEX_NONE) return Group;
        Group = Description.CreatePolygonGroup();
        const FName Slot(bFoil ? TEXT("WindowFoil") : bEdge ? TEXT("GlassFractureEdge") : TEXT("GlassFace"));
        SlotNames[Group] = Slot;
        Materials.Emplace(bFoil && Foil ? Foil : bEdge && Edges ? Edges : Glass, Slot);
#if WITH_EDITORONLY_DATA
        Materials.Last().ImportedMaterialSlotName = Slot;
#endif
        return Group;
    };
    for (int32 First = 0; First < Source.Indices.Num(); First += 3)
    {
        const uint16 A = Source.Indices[First];
        const uint16 B = Source.Indices[First + 1];
        const uint16 C = Source.Indices[First + 2];
        if (A == B || A == C || B == C) continue;
        const int32 Kind = static_cast<int32>(Source.Vertices[A].GlassKey[3]);
        const FVertexInstanceID Corners[] = {Instances[A], Instances[C], Instances[B]};
        Description.CreateTriangle(EnsureGroup(Kind), MakeArrayView(Corners));
    }

    if (Description.Triangles().Num() == 0) return nullptr;
    UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer, NAME_None, RF_Transient);
    Mesh->SetStaticMaterials(Materials);
    UStaticMesh::FBuildMeshDescriptionsParams Params;
    Params.bFastBuild = true;
    Params.bBuildSimpleCollision = false;
    Params.bCommitMeshDescription = false;
    Params.bMarkPackageDirty = false;
    FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, {&Description});
    if (!Mesh->BuildFromMeshDescriptions({&Description}, Params)) return nullptr;
    // The window blocks movement with its pane collider. Only the moving
    // shards supply an additional body, using their own authored convex hulls.
    UBodySetup* Body = Mesh->GetBodySetup();
    Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
    Body->bNeverNeedsCookedCollisionData = true;
    return Mesh;
}
