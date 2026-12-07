#include "FrontRoomsStationPaperDateGeometry.h"

FString FrontRoomsStationPaperDateGeometry::SourceMeshPath(const TCHAR* Kit)
{
    return FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s_%s_LOD0.%s_%s_LOD0"), Kit, Kit, Kit, Kit, Kit);
}

#if WITH_EDITOR

#include "FrontRoomsStationPaperArt.h"
#include "FrontRoomsStationPaperDates.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "HAL/FileManager.h"
#include "MeshDescription.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "StaticMeshAttributes.h"

namespace FrontRoomsStationPaperDateGeometry
{
    namespace
    {
        constexpr double LiftCentimetres = .03;

        struct FCorner
        {
            FVector Position;
            FVector Normal;
            FVector2D UV;
        };

        struct FTriangle
        {
            FCorner Corner[3];
        };

        double Cross2D(FVector2D A, FVector2D B) { return A.X * B.Y - A.Y * B.X; }

        bool ReadTriangles(const UStaticMesh& Mesh, TArray<FTriangle>& Triangles)
        {
            const FMeshDescription* Source = Mesh.GetMeshDescription(0);
            if (!Source || Mesh.GetNumSourceModels() < 1) return false;
            const auto Scale = Mesh.GetSourceModel(0).BuildSettings.BuildScale3D;
            if (Scale.GetAbsMin() <= UE_SMALL_NUMBER) return false;
            const FStaticMeshConstAttributes Attributes(*Source);
            const auto Positions = Attributes.GetVertexPositions();
            const auto Normals = Attributes.GetVertexInstanceNormals();
            const auto UVs = Attributes.GetVertexInstanceUVs();
            const auto Materials = Attributes.GetPolygonGroupMaterialSlotNames();
            if (!Positions.IsValid() || !Normals.IsValid() || !UVs.IsValid() || UVs.GetNumChannels() < 1 ||
                !Materials.IsValid()) return false;

            for (const FTriangleID Index : Source->Triangles().GetElementIDs())
            {
                if (Materials[Source->GetTrianglePolygonGroup(Index)] != FrontRoomsStationPaperArt::SlotName) continue;
                auto& Triangle = Triangles.AddDefaulted_GetRef();
                const auto Instances = Source->GetTriangleVertexInstances(Index);
                for (int32 I = 0; I < 3; ++I)
                {
                    const auto Instance = Instances[I];
                    Triangle.Corner[I] = {FVector(Positions[Source->GetVertexInstanceVertex(Instance)]) * Scale,
                        (FVector(Normals[Instance]) / Scale).GetSafeNormal(), FVector2D(UVs.Get(Instance, 0))};
                }
            }
            return !Triangles.IsEmpty();
        }

        bool IsOriginalPage(const FTriangle& Triangle, const FPaperMount& Field)
        {
            const FCorner& A = Triangle.Corner[0];
            const FCorner& B = Triangle.Corner[1];
            const FCorner& C = Triangle.Corner[2];
            constexpr double Atlas = FrontRoomsStationPaperDates::AtlasSize;
            if (FMath::Max3(A.UV.X, B.UV.X, C.UV.X) < Field.DateRect.Min.X / Atlas ||
                FMath::Min3(A.UV.X, B.UV.X, C.UV.X) > Field.DateRect.Max.X / Atlas ||
                FMath::Max3(A.UV.Y, B.UV.Y, C.UV.Y) < Field.DateRect.Min.Y / Atlas ||
                FMath::Min3(A.UV.Y, B.UV.Y, C.UV.Y) > Field.DateRect.Max.Y / Atlas) return false;
            const FVector2D BUV = B.UV - A.UV, CUV = C.UV - A.UV;
            const double Area = Cross2D(BUV, CUV);
            if (FMath::Abs(Area) < 1.e-12) return false;
            const FVector E1 = B.Position - A.Position, E2 = C.Position - A.Position;
            const double UScale = ((E1 * CUV.Y - E2 * BUV.Y) / Area).Length();
            const double VScale = ((E2 * BUV.X - E1 * CUV.X) / Area).Length();
            // The asset uses centimetres. A full UV unit spans four atlas cells.
            const FVector2D Expected = Field.PageMillimetres * .4;
            return FMath::Abs(UScale / Expected.X - 1.) <= .2 && FMath::Abs(VScale / Expected.Y - 1.) <= .2;
        }

        bool Sample(FVector2D At, const TArray<const FTriangle*>& Candidates, FVector& Position, FVector& Normal, FVector& Front)
        {
            for (const auto* Triangle : Candidates)
            {
                const FCorner& A = Triangle->Corner[0];
                const FCorner& B = Triangle->Corner[1];
                const FCorner& C = Triangle->Corner[2];
                const FVector2D Delta = At - A.UV, BUV = B.UV - A.UV, CUV = C.UV - A.UV;
                const double Area = Cross2D(BUV, CUV);
                const double WB = Cross2D(Delta, CUV) / Area;
                const double WC = Cross2D(BUV, Delta) / Area;
                const double WA = 1. - WB - WC;
                if (FMath::Min3(WA, WB, WC) < -1.e-4) continue;
                Front = FVector::CrossProduct(B.Position - A.Position, C.Position - A.Position).GetSafeNormal();
                if (Front.IsNearlyZero()) continue;
                // UE uses the opposite triangle winding from the source. The accepted imported
                // shading normals disambiguate the front, including a reflected source transform.
                if (FVector::DotProduct(Front, A.Normal + B.Normal + C.Normal) < 0.) Front = -Front;
                Normal = (WA * A.Normal + WB * B.Normal + WC * C.Normal).GetSafeNormal();
                if (Normal.IsNearlyZero()) Normal = Front;
                Position = WA * A.Position + WB * B.Position + WC * C.Position + Front * LiftCentimetres;
                return true;
            }
            return false;
        }

        TSharedPtr<FJsonObject> Geometry(const UStaticMesh& Mesh, const TArray<FTriangle>& Triangles, const FPaperMount& Field)
        {
            TArray<const FTriangle*> Candidates;
            for (const FTriangle& Triangle : Triangles)
                if (IsOriginalPage(Triangle, Field)) Candidates.Add(&Triangle);
            if (Candidates.IsEmpty()) return nullptr;

            TArray<TSharedPtr<FJsonValue>> Vertices;
            FVector TopLeft, TopRight, NextRight, FrontAtOrigin;
            for (int32 Row = 0; Row <= SegmentsY; ++Row)
            for (int32 Column = 0; Column <= SegmentsX; ++Column)
            {
                constexpr double Atlas = FrontRoomsStationPaperDates::AtlasSize;
                const FVector2D UV(FMath::Lerp(double(Field.DateRect.Min.X), double(Field.DateRect.Max.X),
                    double(Column) / SegmentsX) / Atlas, FMath::Lerp(double(Field.DateRect.Min.Y),
                    double(Field.DateRect.Max.Y), double(Row) / SegmentsY) / Atlas);
                FVector At, Normal, Front;
                if (!Sample(UV, Candidates, At, Normal, Front)) return nullptr;
                if (Row == 0 && Column == 0) { TopLeft = At; FrontAtOrigin = Front; }
                if (Row == 0 && Column == 1) TopRight = At;
                if (Row == 1 && Column == 1) NextRight = At;
                TArray<TSharedPtr<FJsonValue>> Values;
                for (double Value : {At.X, At.Y, At.Z, Normal.X, Normal.Y, Normal.Z})
                    Values.Add(MakeShared<FJsonValueNumber>(Value));
                Vertices.Add(MakeShared<FJsonValueArray>(MoveTemp(Values)));
            }
            const bool bReverse = FVector::DotProduct(
                FVector::CrossProduct(TopRight - TopLeft, NextRight - TopLeft), FrontAtOrigin) > 0.;

            auto Result = MakeShared<FJsonObject>();
            Result->SetStringField(TEXT("mesh"), Mesh.GetPathName());
            Result->SetStringField(TEXT("slot"), Field.DateSlot);
            Result->SetBoolField(TEXT("reverseWinding"), bReverse);
            Result->SetArrayField(TEXT("vertices"), MoveTemp(Vertices));
            return Result;
        }
    }

    bool Export(const FString& Output, FString& Error)
    {
        static const TCHAR* Kits[] = {TEXT("Kit_Clipboard"), TEXT("Kit_RegisterBook"), TEXT("Kit_Clipboard_Wall"),
            TEXT("Kit_KeyCabinet_Putty"), TEXT("Kit_TentCard"), TEXT("Kit_BinderPostOrders"), TEXT("Kit_DeskBlotter"), TEXT("Kit_NoticeBoard")};
        TArray<TSharedPtr<FJsonValue>> Records;
        for (const TCHAR* Kit : Kits)
        {
            const FString Path = SourceMeshPath(Kit);
            const auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
            TArray<FTriangle> Triangles;
            if (!Mesh || !ReadTriangles(*Mesh, Triangles))
            {
                Error = FString::Printf(TEXT("No original LOD0 Prop_StationPaper triangle data on %s."), *Path);
                return false;
            }
            for (const FPaperMount& Field : Mounts)
            {
                const auto Projected = Geometry(*Mesh, Triangles, Field);
                const bool bExpected = FCString::Strcmp(Kit, Field.Kit) == 0;
                if (Projected.IsValid() != bExpected)
                {
                    Error = FString::Printf(TEXT("The native atlas projection of %s/%s differs from the pinned paper ownership."),
                        Kit, Field.DateSlot);
                    return false;
                }
                if (Projected) Records.Add(MakeShared<FJsonValueObject>(Projected));
            }
        }

        const auto Root = MakeShared<FJsonObject>();
        Root->SetNumberField(TEXT("version"), 1);
        Root->SetStringField(TEXT("unitySource"), TEXT("2472238a264878a0605becb3e54d2cc5e88e6bca"));
        Root->SetArrayField(TEXT("mounts"), MoveTemp(Records));
        FString Text;
        const auto Writer = TJsonWriterFactory<>::Create(&Text);
        if (!FJsonSerializer::Serialize(Root, Writer) ||
            !IFileManager::Get().MakeDirectory(*FPaths::GetPath(FPaths::ConvertRelativePathToFull(Output)), true) ||
            !FFileHelper::SaveStringToFile(Text + TEXT("\n"), *Output, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
        {
            Error = FString::Printf(TEXT("Could not save the date overlay geometry to %s."), *Output);
            return false;
        }
        return true;
    }
}

#endif
