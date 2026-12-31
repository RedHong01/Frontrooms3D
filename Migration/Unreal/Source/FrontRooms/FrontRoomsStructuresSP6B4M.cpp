#include "FrontRoomsStructuresSP6B4M.h"

#include "FrontRoomsStructuresSP6B4MData.inl"
#include "FrontRoomsStructuresSP6B4MTodayData.inl"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsSurfaceBinding.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

namespace FrontRoomsStructuresSP6B4M
{
    namespace
    {
        bool Decode(FDynamicMesh3& Geometry,bool bToday,int32 NumSlots)
        {
            const int32 EncodedSize=bToday ? TodayData::Base64Chars : Data::Base64Chars;
            const auto Chunks=bToday ? MakeArrayView(TodayData::Chunks) : MakeArrayView(Data::Chunks);
            FString Encoded;
            Encoded.Reserve(EncodedSize);
            for (const char* Chunk:Chunks) Encoded+=ANSI_TO_TCHAR(Chunk);
            TArray<uint8> Packed;
            if (Encoded.Len()!=EncodedSize || !FBase64::Decode(Encoded,Packed)) return false;
            TArray<uint8> Bytes;
            Bytes.SetNumUninitialized(bToday ? TodayData::GeometryBytes : Data::GeometryBytes);
            if (!FCompression::UncompressMemory(NAME_Zlib,Bytes.GetData(),Bytes.Num(),Packed.GetData(),Packed.Num())) return false;

            FMemoryReader Reader(Bytes);
            Geometry.EnableAttributes();
            auto& Attr=*Geometry.Attributes();
            Attr.EnableMaterialID();
            for (int32 Slot=0;Slot<NumSlots;++Slot)
            {
                int32 NumVertices=0,NumIndices=0;
                Reader<<NumVertices<<NumIndices;
                if (Reader.IsError() || NumVertices<1 || NumVertices>65535 ||
                    NumIndices<3 || NumIndices%3!=0 || int64(NumVertices)*32+int64(NumIndices)*2>Reader.TotalSize()-Reader.Tell())
                    return false;
                const int32 Start=Geometry.MaxVertexID();
                const int32 NormalStart=Attr.PrimaryNormals()->MaxElementID();
                const int32 UvStart=Attr.PrimaryUV()->MaxElementID();
                for (int32 I=0;I<NumVertices;++I)
                {
                    float X,Y,Z,Nx,Ny,Nz,U,V;
                    Reader<<X<<Y<<Z<<Nx<<Ny<<Nz<<U<<V;
                    Geometry.AppendVertex(FVector(Z,X,Y)*100.);
                    Attr.PrimaryNormals()->AppendElement(FVector3f(Nz,Nx,Ny));
                    // Match the imported Unity mesh-UV convention shared with D4 and Casbah.
                    Attr.PrimaryUV()->AppendElement(FVector2f(U,1.f-V));
                }
                for (int32 I=0;I<NumIndices;I+=3)
                {
                    uint16 A,B,C;
                    Reader<<A<<B<<C;
                    if (A>=NumVertices || B>=NumVertices || C>=NumVertices) return false;
                    const int32 Id=Geometry.AppendTriangle(Start+A,Start+C,Start+B);
                    if (Id<0) return false;
                    Attr.PrimaryNormals()->SetTriangle(Id,{NormalStart+A,NormalStart+C,NormalStart+B});
                    Attr.PrimaryUV()->SetTriangle(Id,{UvStart+A,UvStart+C,UvStart+B});
                    Attr.GetMaterialID()->SetScalarValue(Id,Slot);
                }
            }
            return !Reader.IsError() && Reader.Tell()==Reader.TotalSize() && Geometry.TriangleCount()==(bToday ? TodayData::TriangleCount : Data::TriangleCount);
        }

        UDynamicMeshComponent* DrawFlight(AActor& Owner,USceneComponent& Root,bool bToday)
        {
            const auto Slots=bToday ? MakeArrayView(TodayData::SurfaceSlots) : MakeArrayView(Data::SurfaceSlots);
            TArray<UMaterialInterface*> Palette;
            for (const TCHAR* Label:Slots)
            {
                const TCHAR* Folder=bToday && FCString::Strcmp(Label,TEXT("M_RoutePoolNosing"))==0
                    ? TEXT("/Game/FrontRooms/PoolRoute/Materials") : TEXT("/Game/FrontRooms/UnityImported/Materials");
                const FString Path=FString::Printf(TEXT("%s/%s.%s"),Folder,Label,Label);
                auto* Material=LoadObject<UMaterialInterface>(nullptr,*Path);
                if (!Material || Material->GetBlendMode()!=BLEND_Opaque)
                {
                    UE_LOG(LogTemp,Error,TEXT("SP6 B4-M requires its original opaque surface %s"),*Path);
                    return nullptr;
                }
                Palette.Add(FrontRoomsSurfaceBinding::PrepareForDraw(Material));
            }
            FDynamicMesh3 Geometry;
            if (!Decode(Geometry,bToday,Slots.Num())) return nullptr;
            const FName Name=bToday ? TEXT("B4MTodayTreadsAndRibbons") : TEXT("B4MOriginalTreadsAndRibbons");
            auto* Draw=NewObject<UFrontRoomsShellComponent>(&Owner,Name,RF_Transient);
            Owner.AddInstanceComponent(Draw);
            Draw->SetMobility(EComponentMobility::Static);
            Draw->SetupAttachment(&Root);
            Draw->SetCanEverAffectNavigation(false);
            Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Draw->SetVisibility(!bToday);
            Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
            FrontRoomsLumenShell::FillWhole(*Draw,MoveTemp(Geometry),Palette);
            Draw->RegisterComponent();
            return Draw;
        }
    }

    void FParts::SetAssetsToday(bool bToday)
    {
        if (auto* New=NewDraw.Get()) New->SetVisibility(!bToday);
        if (auto* Old=TodayDraw.Get()) Old->SetVisibility(bToday);
    }

    bool Mount(AActor& Owner,USceneComponent& Root,FParts& Parts)
    {
        Parts.NewDraw=DrawFlight(Owner,Root,false);
        Parts.TodayDraw=DrawFlight(Owner,Root,true);
        return Parts.NewDraw.IsValid() && Parts.TodayDraw.IsValid();
    }
}
