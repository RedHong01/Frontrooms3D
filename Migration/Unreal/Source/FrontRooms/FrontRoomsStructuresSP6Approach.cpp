#include "FrontRoomsStructuresSP6Approach.h"

#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsStructuresSP6ApproachData.inl"
#include "FrontRoomsSurfaceBinding.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"

namespace FrontRoomsStructuresSP6Approach
{
    namespace
    {
        using namespace UE::Geometry;
        namespace Source=FrontRoomsStructuresSP6::Source;
        using Source::Vec3;
        using FrontRoomsStructuresSP6::ToWorld;

        FVector Axis(Vec3 V) { return FVector(V.z,V.x,V.y); }

        struct FReader
        {
            TArray<uint8> Data;
            int32 Position=0;

            bool Has(int32 Bytes) const { return Bytes>=0 && Bytes<=Data.Num()-Position; }

            template<class T>
            T Read()
            {
                check(Has(sizeof(T)));
                T Result;
                FMemory::Memcpy(&Result,Data.GetData()+Position,sizeof(T));
                Position+=sizeof(T);
                return Result;
            }

            bool Decode()
            {
                FString Text;
                Text.Reserve(Art::Base64Chars);
                for (const auto* Part:Art::Chunks) Text.Append(ANSI_TO_TCHAR(Part));
                if (Text.Len()!=Art::Base64Chars) return false;
                TArray<uint8> Packed;
                if (!FBase64::Decode(Text,Packed) || Packed.Num()!=Art::CompressedBytes) return false;
                Data.SetNumUninitialized(Art::GeometryBytes);
                return FCompression::UncompressMemory(NAME_Zlib,Data.GetData(),Data.Num(),Packed.GetData(),Packed.Num());
            }
        };

        bool LoadMaterials(TArray<UMaterialInterface*>& Palette,bool bPrepare)
        {
            for (const TCHAR* Name:Art::Materials)
            {
                const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"),Name,Name);
                auto* Asset=LoadObject<UMaterialInterface>(nullptr,*Path);
                if (!Asset)
                {
                    UE_LOG(LogTemp,Error,TEXT("SP6 dry approach missing authored surface %s"),*Path);
                    return false;
                }
                Palette.Add(bPrepare?FrontRoomsSurfaceBinding::PrepareForDraw(Asset):Asset);
            }
            return true;
        }

        template<class T>
        T& Attach(AActor& Actor,USceneComponent& Root,const TCHAR* Label)
        {
            auto* Out=NewObject<T>(&Actor,MakeUniqueObjectName(&Actor,T::StaticClass(),FName(Label)),RF_Transient);
            Out->SetMobility(EComponentMobility::Static);
            Out->SetupAttachment(&Root);
            Out->SetCanEverAffectNavigation(false);
            Actor.AddInstanceComponent(Out);
            return *Out;
        }

        void Collider(AActor& Actor,USceneComponent& Root,const Source::Box& Box)
        {
            auto& C=Attach<UBoxComponent>(Actor,Root,TEXT("SP6ApproachCollider"));
            C.InitBoxExtent(ToWorld(Box.size)*.5);
            C.SetRelativeLocationAndRotation(ToWorld(Box.centre),FRotationMatrix::MakeFromXZ(Axis(Box.forward),Axis(Box.up)).ToQuat());
            C.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            C.SetGenerateOverlapEvents(false);
            C.RegisterComponent();
        }

        struct FDrawBox
        {
            Source::Box Geometry;
            uint32 Slot;
            uint32 Prism;
        };
        static_assert(sizeof(Source::Box)==48 && sizeof(FDrawBox)==56);

        struct FVertex
        {
            Vec3 Position,Normal;
            float U,V;
        };
        static_assert(sizeof(FVertex)==32);

        class FArtMesh
        {
        public:
            FArtMesh()
            {
                Mesh.EnableAttributes();
                Mesh.Attributes()->EnableMaterialID();
            }

            bool Batch(FReader& Reader,int32 MatCount)
            {
                if (!Reader.Has(12)) return false;
                const uint32 Slot=Reader.Read<uint32>(),VertexCount=Reader.Read<uint32>(),IndexCount=Reader.Read<uint32>();
                if (Slot>=uint32(MatCount) || VertexCount>=65536 || IndexCount>500000 || IndexCount%3!=0 ||
                    !Reader.Has(int32(VertexCount*sizeof(FVertex)+IndexCount*sizeof(uint16)))) return false;
                TArray<FIndex3i> Records;
                Records.Reserve(VertexCount);
                for (uint32 I=0;I<VertexCount;++I) Records.Add(Vertex(Reader.Read<FVertex>()));
                for (uint32 I=0;I<IndexCount;I+=3)
                {
                    const uint16 A=Reader.Read<uint16>(),B=Reader.Read<uint16>(),C=Reader.Read<uint16>();
                    if (A>=VertexCount || B>=VertexCount || C>=VertexCount) return false;
                    Emit(Records[A],Records[C],Records[B],Slot);
                }
                return true;
            }

            void Box(const FDrawBox& Product)
            {
                const auto& Shape=Product.Geometry;
                const Vec3 Right=Source::Normal(Source::Cross(Shape.up,Shape.forward));
                const Vec3 X=Right*(Shape.size.x*.5f),Y=Shape.up*(Shape.size.y*.5f),Z=Shape.forward*(Shape.size.z*.5f);
                auto Face=[&](Vec3 Centre,Vec3 U,Vec3 V,Vec3 N,const Vec3* PrismAxis)
                {
                    const Vec3 P[]={Centre-U-V,Centre+U-V,Centre+U+V,Centre-U+V};
                    FIndex3i Records[4];
                    for(int32 I=0;I<4;++I)
                    {
                        const Vec3 World=P[I]+Source::Site;
                        const FVector2f UV=PrismAxis ? FVector2f(Source::Dot(World,*PrismAxis),World.y) : Planar(World,N);
                        Records[I]=Vertex({P[I],N,UV.X,UV.Y});
                    }
                    if(Source::Dot(Source::Cross(P[1]-P[0],P[2]-P[0]),N)>0.f) Swap(Records[1],Records[3]);
                    Emit(Records[0],Records[1],Records[2],Product.Slot);
                    Emit(Records[0],Records[2],Records[3],Product.Slot);
                };
                const Vec3* Along=Product.Prism ? &Shape.forward : nullptr;
                const Vec3* Side=Product.Prism ? &Right : nullptr;
                Face(Shape.centre+X,Z,Y,Right,Along);
                Face(Shape.centre-X,Z,Y,-Right,Along);
                Face(Shape.centre+Y,X,Z,Shape.up,nullptr);
                Face(Shape.centre-Y,X,Z,-Shape.up,nullptr);
                Face(Shape.centre+Z,X,Y,Shape.forward,Side);
                Face(Shape.centre-Z,X,Y,-Shape.forward,Side);
            }

            void MountDraw(AActor& Owner,USceneComponent& Root,const TArray<UMaterialInterface*>& Palette,const TCHAR* Label)
            {
                auto& Draw=Attach<UDynamicMeshComponent>(Owner,Root,Label);
                Draw.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                for(int32 I=0;I<Palette.Num();++I) Draw.SetMaterial(I,Palette[I]);
                Draw.SetMesh(MoveTemp(Mesh));
                Draw.RegisterComponent();
            }

        private:
            static FVector2f Planar(Vec3 W,Vec3 N)
            {
                const float X=FMath::Abs(N.x),Y=FMath::Abs(N.y),Z=FMath::Abs(N.z);
                if (X>=Y && X>=Z) return FVector2f(W.z,W.y);
                if (Y>=X && Y>=Z) return FVector2f(W.x,W.z);
                return FVector2f(W.x,W.y);
            }

            FIndex3i Vertex(const FVertex& Input)
            {
                auto& A=*Mesh.Attributes();
                return FIndex3i(Mesh.AppendVertex(ToWorld(Input.Position)),
                    A.PrimaryNormals()->AppendElement(FVector3f(Axis(Input.Normal))),
                    A.PrimaryUV()->AppendElement(FVector2f(Input.U,Input.V)));
            }

            void Emit(FIndex3i A,FIndex3i B,FIndex3i C,int32 Slot)
            {
                const int32 Id=Mesh.AppendTriangle(A.A,B.A,C.A);
                if(Id<0) return;
                auto& Attr=*Mesh.Attributes();
                Attr.PrimaryNormals()->SetTriangle(Id,FIndex3i(A.B,B.B,C.B));
                Attr.PrimaryUV()->SetTriangle(Id,FIndex3i(A.C,B.C,C.C));
                Attr.GetMaterialID()->SetScalarValue(Id,Slot);
            }

            FDynamicMesh3 Mesh;
        };
    }

    bool ValidateSourceMaterials()
    {
        TArray<UMaterialInterface*> Palette;
        return LoadMaterials(Palette,false);
    }

    bool Mount(AActor& Owner,USceneComponent& Root)
    {
        TArray<UMaterialInterface*> Palette;
        FReader Reader;
        if (!LoadMaterials(Palette,true) || !Reader.Decode() || !Reader.Has(8) ||
            Reader.Read<uint32>()!=0x36415246u || Reader.Read<uint32>()!=5) return false;
        const TCHAR* Labels[]={TEXT("SP6Corridor"),TEXT("SP6BeachHall"),TEXT("SP6Island"),TEXT("SP6C9"),TEXT("SP6WeirTerraces")};
        int32 TotalColliders=0;
        for (const auto* Label:Labels)
        {
            if (!Reader.Has(12)) return false;
            const uint32 Bodies=Reader.Read<uint32>(),Boxes=Reader.Read<uint32>(),Meshes=Reader.Read<uint32>();
            if (Bodies>1000 || Boxes>1000 || Meshes>uint32(Palette.Num()) ||
                !Reader.Has(int32(Bodies*sizeof(Source::Box)+Boxes*sizeof(FDrawBox)))) return false;
            for (uint32 I=0;I<Bodies;++I) Collider(Owner,Root,Reader.Read<Source::Box>());
            TotalColliders+=int32(Bodies);
            FArtMesh ArtDraw;
            for (uint32 I=0;I<Boxes;++I)
            {
                const auto Piece=Reader.Read<FDrawBox>();
                if (Piece.Slot>=uint32(Palette.Num()) || Piece.Prism>1) return false;
                ArtDraw.Box(Piece);
            }
            for (uint32 I=0;I<Meshes;++I)
                if (!ArtDraw.Batch(Reader,Palette.Num())) return false;
            ArtDraw.MountDraw(Owner,Root,Palette,Label);
        }
        if (Reader.Position!=Reader.Data.Num()) return false;
        UE_LOG(LogTemp,Display,TEXT("SP6 dry approach mounted five source rooms with %d colliders and %d authored tile roles"),TotalColliders,Palette.Num());
        return true;
    }
}