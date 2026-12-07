#include "FrontRoomsStationPaperDateOverlay.h"

#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationPaperDateGeometry.h"
#include "FrontRoomsStationPaperDates.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsStationPaperDateOverlay
{
    using FrontRoomsStationPaperDates::FPatch;
    using FrontRoomsStationPaperDateGeometry::SegmentsX;
    using FrontRoomsStationPaperDateGeometry::SegmentsY;

    namespace
    {
        struct FVertex
        {
            FVector Location;
            FVector Normal;
        };

        struct FProjection
        {
            FName Slot;
            FString Mesh;
            TArray<FVertex> Vertices;
            bool bReverse = false;
        };

        bool LoadProjections(TArray<FProjection>& Projections)
        {
            FString Text;
            TSharedPtr<FJsonObject> Document;
            const TArray<TSharedPtr<FJsonValue>>* Mounts = nullptr;
            if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / FrontRoomsStationPaperDateGeometry::DataFile)) ||
                !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Document) || !Document ||
                Document->GetIntegerField(TEXT("version")) != 1 ||
                Document->GetStringField(TEXT("unitySource")) != TEXT("2472238a264878a0605becb3e54d2cc5e88e6bca") ||
                !Document->TryGetArrayField(TEXT("mounts"), Mounts) || Mounts->Num() != 3) return false;
            TSet<FName> Seen;
            for (const auto& Entry : *Mounts)
            {
                const auto Object = Entry->AsObject();
                if (!Object) return false;
                auto& Projection = Projections.AddDefaulted_GetRef();
                Projection.Slot = FName(*Object->GetStringField(TEXT("slot")));
                Projection.Mesh = Object->GetStringField(TEXT("mesh"));
                Projection.bReverse = Object->GetBoolField(TEXT("reverseWinding"));
                bool bKnownMount = false;
                for (const auto& Mount : FrontRoomsStationPaperDateGeometry::Mounts)
                    bKnownMount |= Projection.Slot == FName(Mount.DateSlot) &&
                        Projection.Mesh == FrontRoomsStationPaperDateGeometry::SourceMeshPath(Mount.Kit);
                if (!bKnownMount || Seen.Contains(Projection.Slot)) return false;
                Seen.Add(Projection.Slot);
                const TArray<TSharedPtr<FJsonValue>>* Vertices = nullptr;
                if (!Object->TryGetArrayField(TEXT("vertices"), Vertices) ||
                    Vertices->Num() != (SegmentsX + 1) * (SegmentsY + 1)) return false;
                for (const auto& EntryVertex : *Vertices)
                {
                    const auto& Values = EntryVertex->AsArray();
                    if (Values.Num() != 6) return false;
                    const FVector At(Values[0]->AsNumber(), Values[1]->AsNumber(), Values[2]->AsNumber());
                    const FVector Normal(Values[3]->AsNumber(), Values[4]->AsNumber(), Values[5]->AsNumber());
                    if (At.ContainsNaN() || Normal.ContainsNaN() || !Normal.IsNormalized()) return false;
                    Projection.Vertices.Add({At, Normal});
                }
            }
            return true;
        }

        UTexture2D* DateTexture(AActor& Owner, const FPatch& Patch)
        {
            FIntPoint Size = Patch.AtlasTexels.Size();
            if (Size.X < 1 || Size.Y < 1 || Patch.Pixels.Num() != Size.X * Size.Y) return nullptr;
            auto* Texture = NewObject<UTexture2D>(&Owner, NAME_None, RF_Transient);
            auto* Data = new FTexturePlatformData();
            Data->PixelFormat = PF_B8G8R8A8;
            Data->SizeX = Size.X;
            Data->SizeY = Size.Y;
            Data->SetNumSlices(1);
            TArray<FColor> Pixels = Patch.Pixels;
            for (;;)
            {
                auto* Mip = new FTexture2DMipMap(Size.X, Size.Y, 1);
                Data->Mips.Add(Mip);
                const int64 Bytes = int64(Pixels.Num()) * sizeof(FColor);
                Mip->BulkData.Lock(LOCK_READ_WRITE);
                FMemory::Memcpy(Mip->BulkData.Realloc(Bytes), Pixels.GetData(), Bytes);
                Mip->BulkData.Unlock();
                if (Size.X == 1 && Size.Y == 1) break;

                // Keep every texel of the odd-sized authored crop at distance.
                // Average each printed colour in linear light, with clamped addressing.
                const FIntPoint Next(FMath::Max(1, Size.X / 2), FMath::Max(1, Size.Y / 2));
                TArray<FColor> Down;
                Down.Reserve(Next.X * Next.Y);
                for (int32 Y = 0; Y < Next.Y; ++Y)
                for (int32 X = 0; X < Next.X; ++X)
                {
                    const FIntPoint First(X * Size.X / Next.X, Y * Size.Y / Next.Y);
                    const FIntPoint End((X + 1) * Size.X / Next.X, (Y + 1) * Size.Y / Next.Y);
                    FLinearColor Sum(0.f, 0.f, 0.f, 0.f);
                    for (int32 J = First.Y; J < End.Y; ++J)
                    for (int32 I = First.X; I < End.X; ++I)
                        Sum += FLinearColor(Pixels[J * Size.X + I]);
                    Down.Add((Sum / ((End.X - First.X) * (End.Y - First.Y))).ToFColorSRGB());
                }
                Pixels = MoveTemp(Down);
                Size = Next;
            }
            Texture->SetPlatformData(Data);
            Texture->SRGB = true;
            Texture->Filter = TF_Trilinear;
            Texture->AddressX = Texture->AddressY = TA_Clamp;
            Texture->NeverStream = true;
            Texture->bNotOfflineProcessed = true;
            Texture->UpdateResource();
            return Texture;
        }

        UE::Geometry::FDynamicMesh3 Grid(const FProjection& Projection)
        {
            using namespace UE::Geometry;
            FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            auto& Normals = *Mesh.Attributes()->PrimaryNormals();
            auto& UVs = *Mesh.Attributes()->PrimaryUV();
            for (int32 Index = 0; Index < Projection.Vertices.Num(); ++Index)
            {
                const FVertex& Vertex = Projection.Vertices[Index];
                Mesh.AppendVertex(Vertex.Location);
                Normals.AppendElement(FVector3f(Vertex.Normal));
                UVs.AppendElement(FVector2f(float(Index % (SegmentsX + 1)) / SegmentsX,
                    float(Index / (SegmentsX + 1)) / SegmentsY));
            }
            for (int32 Row = 0; Row < SegmentsY; ++Row)
            for (int32 Column = 0; Column < SegmentsX; ++Column)
            {
                const int32 A = Row * (SegmentsX + 1) + Column;
                const int32 B = A + 1, C = A + SegmentsX + 2, D = A + SegmentsX + 1;
                const FIndex3i First = Projection.bReverse ? FIndex3i(A, C, B) : FIndex3i(A, B, C);
                const FIndex3i Second = Projection.bReverse ? FIndex3i(A, D, C) : FIndex3i(A, C, D);
                for (const FIndex3i& Triangle : {First, Second})
                {
                    const int32 ID = Mesh.AppendTriangle(Triangle);
                    Normals.SetTriangle(ID, Triangle);
                    UVs.SetTriangle(ID, Triangle);
                }
            }
            return Mesh;
        }
    }

    void Mount(FFrontRoomsStationEnvironment& Station, const FrontRoomsStationPaperDates::FRunPrint& Print)
    {
        if (Print.Stamp.IsEmpty() || Station.PaperDateStamp == Print.Stamp || Station.PaperPrints.IsEmpty()) return;
        static const TArray<FProjection> Projections = [] {
            TArray<FProjection> Result;
            if (!LoadProjections(Result))
            {
                UE_LOG(LogTemp, Warning, TEXT("The native StationPaper date projections are unavailable."));
                Result.Reset();
            }
            return Result;
        }();
        auto* Base = LoadObject<UMaterialInterface>(nullptr, MaterialPath, nullptr, LOAD_NoWarn);
        if (Projections.IsEmpty() || !Base) return;

        for (const auto& Old : Station.PaperDateOverlays)
            if (auto* Part = Old.Get())
            {
                Part->GetOwner()->RemoveInstanceComponent(Part);
                Station.Components.Remove(TWeakObjectPtr<USceneComponent>(Part));
                Part->DestroyComponent();
            }
        Station.PaperDateOverlays.Reset();
        for (const auto& Entry : Station.PaperPrints)
        {
            auto* Source = Entry.Get();
            const auto* Mesh = Source ? Source->GetStaticMesh().Get() : nullptr;
            if (!Mesh) continue;
            const FString MeshPath = Mesh->GetPathName();
            const FProjection* Projection = Projections.FindByPredicate([&](const auto& Candidate) { return Candidate.Mesh == MeshPath; });
            if (!Projection) continue;
            const FPatch* Patch = Print.Patches.FindByPredicate([&](const auto& Candidate) { return Candidate.Slot == Projection->Slot; });
            if (!Patch) continue;

            auto& Owner = *Source->GetOwner();
            auto* Texture = DateTexture(Owner, *Patch);
            auto* Material = Texture ? UMaterialInstanceDynamic::Create(Base, &Owner) : nullptr;
            if (!Material) continue;
            Material->SetTextureParameterValue(TextureParameter, Texture);

            auto* Overlay = NewObject<UDynamicMeshComponent>(&Owner, NAME_None, RF_Transient);
            Overlay->ComponentTags.Add(ComponentTag);
            Overlay->ComponentTags.Add(Projection->Slot);
            Owner.AddInstanceComponent(Overlay);
            Overlay->SetupAttachment(Source);
            Overlay->SetMobility(Source->GetMobility());
            Overlay->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Overlay->SetCanEverAffectNavigation(false);
            Overlay->SetCastShadow(false);
            Overlay->SetMaterial(0, Material);
            Overlay->SetMesh(Grid(*Projection));
            Overlay->RegisterComponent();
            Station.Components.Add(Overlay);
            Station.PaperDateOverlays.Add(Overlay);
        }
        Station.PaperDateStamp = Print.Stamp;
        RefreshVisibility(Station);
    }

    void RefreshVisibility(const FFrontRoomsStationEnvironment& Station)
    {
        for (const auto& Entry : Station.PaperDateOverlays)
            if (auto* Overlay = Entry.Get())
            {
                const auto* Source = Overlay->GetAttachParent();
                const bool bVisible = Source && Source->ShouldRender();
                if (Overlay->IsVisible() != bVisible) Overlay->SetVisibility(bVisible);
            }
    }
}

#if WITH_EDITOR

#include "AssetRegistry/AssetRegistryModule.h"
#include "FrontRoomsStationPaperArt.h"
#include "HAL/FileManager.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"

bool FrontRoomsStationPaperDateOverlay::BakeMaterial(FString& Error)
{
    const auto* Stock = LoadObject<UMaterial>(nullptr, FrontRoomsStationPaperArt::EnglishMaterialPath);
    const auto* Atlas = Cast<UTexture2D>(FrontRoomsStationPaperArt::TexturePath(TEXTVIEW("en"), 0).TryLoad());
    if (!Stock || !Atlas)
    {
        Error = TEXT("The native English station paper graph or its original albedo is missing.");
        return false;
    }
    const FSoftObjectPath Destination(MaterialPath);
    const FString PackageName = Destination.GetLongPackageName();
    static const FName SourceTag(TEXT("FrontRoomsStationPaperDateShaderSource"));
    const FString Fingerprint = TEXT("StationPaperDates/1/") + Stock->GetLightingGuid().ToString();
    if (FPackageName::DoesPackageExist(PackageName))
    {
        auto* Existing = Cast<UMaterial>(Destination.TryLoad());
        UTexture* ParameterTexture = nullptr;
        if (Existing && Existing->GetOutermost()->GetMetaData().GetValue(Existing, SourceTag) == Fingerprint &&
            Existing->GetTextureParameterValue(FMaterialParameterInfo(TextureParameter), ParameterTexture) &&
            ParameterTexture == Atlas) return true;
        Error = TEXT("The existing station paper date overlay material differs from its original shader recipe.");
        return false;
    }

    auto* Package = CreatePackage(*PackageName);
    auto* Material = DuplicateObject<UMaterial>(Stock, Package, FName(*Destination.GetAssetName()));
    if (!Material)
    {
        Error = TEXT("Could not duplicate the native station paper graph.");
        return false;
    }
    UMaterialExpressionTextureSample* Old = nullptr;
    for (UMaterialExpression* Expression : Material->GetExpressions())
    {
        auto* Sample = Cast<UMaterialExpressionTextureSample>(Expression);
        if (!Sample || Sample->Texture != Atlas) continue;
        if (Old || Sample->GetClass() != UMaterialExpressionTextureSample::StaticClass() || Sample->TextureObject.Expression)
        {
            Error = TEXT("The stock station paper must have a single direct albedo sample.");
            return false;
        }
        Old = Sample;
    }
    if (!Old)
    {
        Error = TEXT("The native station paper graph does not sample its authored albedo.");
        return false;
    }

    Material->PreEditChange(nullptr);
    auto* Sample = NewObject<UMaterialExpressionTextureSampleParameter2D>(Material, NAME_None, RF_Transactional);
    Sample->Material = Material;
    Sample->ParameterName = TextureParameter;
    Sample->Texture = Old->Texture;
    Sample->SamplerType = Old->SamplerType;
    Sample->SamplerSource = SSM_FromTextureAsset;
    Sample->Coordinates = Old->Coordinates;
    Sample->CoordinatesDX = Old->CoordinatesDX;
    Sample->CoordinatesDY = Old->CoordinatesDY;
    Sample->MipValue = Old->MipValue;
    Sample->MipValueMode = Old->MipValueMode;
    Sample->GatherMode = Old->GatherMode;
    Sample->AutomaticViewMipBias = Old->AutomaticViewMipBias;
    Sample->AutomaticViewMipBiasValue = Old->AutomaticViewMipBiasValue;
    Sample->ConstCoordinate = Old->ConstCoordinate;
    Sample->ConstMipValue = Old->ConstMipValue;
    Sample->MaterialExpressionEditorX = Old->MaterialExpressionEditorX;
    Sample->MaterialExpressionEditorY = Old->MaterialExpressionEditorY;
    auto& Collection = Material->GetExpressionCollection();
    Collection.AddExpression(Sample);

    for (UMaterialExpression* Expression : Material->GetExpressions())
        for (FExpressionInputIterator Input(Expression); Input; ++Input)
            if (Input.Input->Expression == Old) Input.Input->Expression = Sample;
    for (int32 Property = MP_BaseColor; Property < MP_MAX; ++Property)
        if (auto* Input = Material->GetExpressionInputForProperty(static_cast<EMaterialProperty>(Property));
            Input && Input->Expression == Old) Input->Expression = Sample;
    Collection.RemoveExpression(Old);

    Material->SetFlags(RF_Public | RF_Standalone);
    Material->PostEditChange();
    Package->GetMetaData().SetValue(Material, SourceTag, *Fingerprint);
    Package->MarkPackageDirty();
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!IFileManager::Get().MakeDirectory(*FPaths::GetPath(Filename), true) ||
        !UPackage::SavePackage(Package, Material, *Filename, Args))
    {
        Error = TEXT("Could not save the generated station paper date overlay material.");
        return false;
    }
    FAssetRegistryModule::AssetCreated(Material);
    return true;
}

#endif
