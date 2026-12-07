#include "FrontRoomsStructuresSP1Tower.h"

#include "FrontRoomsStructuresSP1TowerData.inl"
#include "FrontRoomsStructuresSP1SpineData.inl"
#include "FrontRoomsStructuresSP1EastCourtData.inl"
#include "FrontRoomsSurfaceBinding.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"

namespace FrontRoomsStructuresSP1Tower
{
    namespace
    {
        using namespace UE::Geometry;

        struct FPoint
        {
            float X,Y,Z;
            FVector3f Axis() const { return {Z,X,Y}; }
            FVector Centimetres() const { return FVector(Axis())*100.; }
        };

        struct FSurfaceVertex
        {
            FPoint Position;
            FPoint Normal;
            FVector2f Metres;
        };
        static_assert(sizeof(FSurfaceVertex)==32 && sizeof(FPoint)==12);

        struct FBracket
        {
            FPoint Position;
            FPoint Right;
        };
        static_assert(sizeof(FBracket)==24);

        class FSourceReader
        {
        public:
            bool Open(TConstArrayView<const char*> Chunks,int32 EncodedChars,int32 RawBytes)
            {
                FString Encoded;
                Encoded.Reserve(EncodedChars);
                for (const char* Chunk:Chunks) Encoded.Append(ANSI_TO_TCHAR(Chunk));
                TArray<uint8> Compressed;
                if (!FBase64::Decode(Encoded,Compressed)) return false;
                Bytes.SetNumUninitialized(RawBytes);
                return FCompression::UncompressMemory(NAME_Zlib,Bytes.GetData(),Bytes.Num(),
                    Compressed.GetData(),Compressed.Num());
            }

            template<typename T>
            bool Read(T& Value)
            {
                if (int32(sizeof(T))>Bytes.Num()-Offset) return false;
                FMemory::Memcpy(&Value,Bytes.GetData()+Offset,sizeof(T));
                Offset+=sizeof(T);
                return true;
            }

            bool AtEnd() const { return Offset==Bytes.Num(); }

        private:
            TArray<uint8> Bytes;
            int32 Offset=0;
        };

        // Source Unity normals and UVs are retained. The local axis conversion is cyclic
        // (preserving handedness), so reverse the source triangle corners for UE DMC/Chaos.
        bool ReadMesh(FSourceReader& Reader,FDynamicMesh3& Mesh,int32 Slot)
        {
            uint32 Vertices,Indices;
            if (!Reader.Read(Vertices) || !Reader.Read(Indices) || Vertices>65535 ||
                Indices%3!=0 || Indices>100000) return false;
            const int32 Base=Mesh.MaxVertexID();
            const bool bSurface=Slot!=INDEX_NONE;
            auto* Attr=bSurface?Mesh.Attributes():nullptr;
            TArray<FIndex3i> OverlayCorners;
            if (Attr) OverlayCorners.Reserve(Vertices);
            for (uint32 I=0;I<Vertices;++I)
            {
                if (Attr)
                {
                    FSurfaceVertex V;
                    if (!Reader.Read(V)) return false;
                    Mesh.AppendVertex(V.Position.Centimetres());
                    OverlayCorners.Emplace(INDEX_NONE,Attr->PrimaryNormals()->AppendElement(V.Normal.Axis()),
                        Attr->PrimaryUV()->AppendElement(FVector2f(V.Metres.X,1.f-V.Metres.Y)));
                }
                else
                {
                    FPoint P;
                    if (!Reader.Read(P)) return false;
                    Mesh.AppendVertex(P.Centimetres());
                }
            }
            for (uint32 I=0;I<Indices;I+=3)
            {
                uint16 A,B,C;
                if (!Reader.Read(A) || !Reader.Read(B) || !Reader.Read(C) ||
                    A>=Vertices || B>=Vertices || C>=Vertices) return false;
                const int32 Triangle=Mesh.AppendTriangle(Base+A,Base+C,Base+B);
                if (Triangle<0) return false;
                if (!Attr) continue;
                Attr->PrimaryNormals()->SetTriangle(Triangle,{OverlayCorners[A].B,OverlayCorners[C].B,OverlayCorners[B].B});
                Attr->PrimaryUV()->SetTriangle(Triangle,{OverlayCorners[A].C,OverlayCorners[C].C,OverlayCorners[B].C});
                Attr->GetMaterialID()->SetScalarValue(Triangle,Slot);
            }
            return true;
        }

        template<typename T>
        T& Attach(AActor& Owner,USceneComponent& Root,const TCHAR* Name)
        {
            auto* Component=NewObject<T>(&Owner,MakeUniqueObjectName(&Owner,T::StaticClass(),FName(Name)),RF_Transient);
            Component->SetMobility(EComponentMobility::Static);
            Component->SetupAttachment(&Root);
            Component->SetCanEverAffectNavigation(false);
            Component->SetGenerateOverlapEvents(false);
            Owner.AddInstanceComponent(Component);
            return *Component;
        }
        bool LoadMaterials(TConstArrayView<const TCHAR*> Slots,TArray<UMaterialInterface*>& Materials)
        {
            for (const TCHAR* Label:Slots)
            {
                const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"),Label,Label);
                auto* Material=LoadObject<UMaterialInterface>(nullptr,*Path);
                if (!Material)
                {
                    UE_LOG(LogTemp,Error,TEXT("SP1 dry geometry cannot find authored finish: %s"),*Path);
                    return false;
                }
                Materials.Add(FrontRoomsSurfaceBinding::PrepareForDraw(Material));
            }
            return true;
        }

        void Publish(AActor& Owner,USceneComponent& Root,FDynamicMesh3& Draw,FDynamicMesh3& Body,
            TConstArrayView<UMaterialInterface*> Materials,const TCHAR* SurfaceLabel,const TCHAR* BodyLabel)
        {
            auto& Skin=Attach<UDynamicMeshComponent>(Owner,Root,SurfaceLabel);
            Skin.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Skin.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
            for (int32 I=0;I<Materials.Num();++I) Skin.SetMaterial(I,Materials[I]);
            Skin.SetMesh(MoveTemp(Draw));
            Skin.RegisterComponent();

            auto& Solid=Attach<UDynamicMeshComponent>(Owner,Root,BodyLabel);
            Solid.SetVisibility(false);
            Solid.SetHiddenInGame(true);
            Solid.SetCastShadow(false);
            Solid.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            Solid.SetComplexAsSimpleCollisionEnabled(true,false);
            Solid.SetMesh(MoveTemp(Body));
            Solid.RegisterComponent();
            Solid.UpdateCollision(false);

        }
    }

    bool Mount(AActor& Owner,USceneComponent& Root)
    {
        FSourceReader Reader;
        uint32 Header,Slots,NumBrackets;
        if (!Reader.Open(Data::Chunks,Data::Base64Chars,Data::RawBytes) || !Reader.Read(Header) || Header!=0x31575453u ||
            !Reader.Read(Slots) || Slots!=UE_ARRAY_COUNT(Data::SurfaceSlots) ||
            !Reader.Read(NumBrackets) || NumBrackets!=5) return false;
        TArray<UMaterialInterface*> Materials;
        if (!LoadMaterials(Data::SurfaceSlots,Materials)) return false;
        auto* BracketMesh=LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Props/Kit_RailBracket_Wall/Kit_RailBracket_Wall_Kit_RailBracket_Wall_LOD0.Kit_RailBracket_Wall_Kit_RailBracket_Wall_LOD0"));
        if (!BracketMesh) return false;
        FrontRoomsSurfaceBinding::PrepareMeshForDraw(BracketMesh);

        FDynamicMesh3 Draw,Body;
        Draw.EnableAttributes();
        Draw.Attributes()->EnableMaterialID();
        for (uint32 Slot=0;Slot<Slots;++Slot)
            if (!ReadMesh(Reader,Draw,Slot)) return false;
        if (!ReadMesh(Reader,Body,INDEX_NONE) || Draw.TriangleCount()!=14504 || Body.TriangleCount()!=4728) return false;
        FBracket Brackets[5];
        for (auto& Bracket:Brackets)
            if (!Reader.Read(Bracket)) return false;
        if (!Reader.AtEnd()) return false;

        Publish(Owner,Root,Draw,Body,Materials,TEXT("SP1TowerAuthoredTile"),TEXT("SP1TowerWalkAndWalls"));

        for (const auto& Bracket:Brackets)
        {
            auto& Art=Attach<UStaticMeshComponent>(Owner,Root,TEXT("SP1TowerRailBracket"));
            const FVector Forward=FVector::CrossProduct(FVector(Bracket.Right.Axis()),FVector::UpVector);
            Art.SetRelativeLocationAndRotation(Bracket.Position.Centimetres(),Forward.Rotation());
            Art.SetStaticMesh(BracketMesh);
            Art.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Art.RegisterComponent();
        }
        return true;
    }
}

namespace
{
    bool MountDryPacket(AActor& Owner,USceneComponent& Root,TConstArrayView<const char*> Chunks,
        int32 EncodedChars,int32 RawBytes,uint32 Magic,TConstArrayView<const TCHAR*> SurfaceSlots,
        int32 DrawTriangles,int32 SolidTriangles,const TCHAR* SurfaceLabel,const TCHAR* SolidLabel)
    {
        using namespace UE::Geometry;
        using namespace FrontRoomsStructuresSP1Tower;
        FSourceReader Reader;
        uint32 Header,Slots,Reserved;
        if (!Reader.Open(Chunks,EncodedChars,RawBytes) || !Reader.Read(Header) || Header!=Magic ||
            !Reader.Read(Slots) || Slots!=uint32(SurfaceSlots.Num()) || !Reader.Read(Reserved) || Reserved!=0) return false;
        TArray<UMaterialInterface*> Materials;
        if (!LoadMaterials(SurfaceSlots,Materials)) return false;
        FDynamicMesh3 Draw,Body;
        Draw.EnableAttributes();
        Draw.Attributes()->EnableMaterialID();
        for (uint32 Slot=0;Slot<Slots;++Slot)
            if (!ReadMesh(Reader,Draw,Slot)) return false;
        if (!ReadMesh(Reader,Body,INDEX_NONE) || Draw.TriangleCount()!=DrawTriangles ||
            Body.TriangleCount()!=SolidTriangles || !Reader.AtEnd()) return false;
        Publish(Owner,Root,Draw,Body,Materials,SurfaceLabel,SolidLabel);
        return true;
    }
}

bool FrontRoomsStructuresSP1Spine::Mount(AActor& Owner,USceneComponent& Root)
{
    return MountDryPacket(Owner,Root,Data::Chunks,Data::Base64Chars,Data::RawBytes,0x314E5053u,
        Data::SurfaceSlots,69570,23400,TEXT("SP1SpineAuthoredTile"),TEXT("SP1SpineArchCollision"));
}

bool FrontRoomsStructuresSP1EastCourt::Mount(AActor& Owner,USceneComponent& Root)
{
    return MountDryPacket(Owner,Root,Data::Chunks,Data::Base64Chars,Data::RawBytes,0x31544345u,
        Data::SurfaceSlots,3070,180,TEXT("SP1EastCourtAuthoredTile"),TEXT("SP1EastCourtDryCollision"));
}
