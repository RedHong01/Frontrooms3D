#include "FrontRoomsStructuresWellSurfaces.h"
#include "FrontRoomsGlassPane.h"

#include "../../../UnrealCore/FrontRoomsStructuresWellF0.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellGallery.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellUpperDetails.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellWallSolids.hpp"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMeshEditor.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Generators/MinimalBoxMeshGenerator.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsStructuresWellSurfaces
{
namespace
{
    namespace Well=frontrooms::migration::structures_well;
    namespace Upper=Well::upper;
    using namespace UE::Geometry;

    enum ESurface
    {
        ServiceWall, ServiceFloor, ServiceCeiling, ServiceLower,
        OfficeWall, OfficeFloor, OfficeCeiling, ArrivalWall, ArrivalFloor, ArrivalCeiling,
        Concrete, Plenum, Glazing, Oak, PoolTile, Count
    };

    struct FPalette { ESurface Wall,Floor,Ceiling; };
    constexpr FPalette Palettes[]={{ServiceWall,ServiceFloor,ServiceCeiling},
                                    {OfficeWall,OfficeFloor,OfficeCeiling},
                                    {ArrivalWall,ArrivalFloor,ArrivalCeiling}};
    constexpr const TCHAR* Packages[]={
        TEXT("M_RunB_BlockUpper"),TEXT("M_RunB_FloorWax"),TEXT("M_RunB_Soffit"),TEXT("M_RunB_BlockLower"),
        TEXT("M_Office_Wall"),TEXT("M_Office_Carpet"),TEXT("M_Office_Ceiling"),
        TEXT("M_L0_Wallpaper"),TEXT("M_L0_Carpet"),TEXT("M_L0_Ceiling"),
        TEXT("M_Stair_Slab"),TEXT("M_Plenum_Dark"),TEXT("M_Glass_Window"),TEXT("M_Prop_WoodOak"),TEXT("M_Prop_PoolTile_Field")
    };
    static_assert(UE_ARRAY_COUNT(Packages)==Count);
    constexpr ESurface UpperMaterials[]={
        ServiceLower,OfficeWall,OfficeFloor,ArrivalFloor,Glazing,ArrivalCeiling,OfficeCeiling,ServiceCeiling,Concrete,Plenum
    };
    static_assert(UE_ARRAY_COUNT(UpperMaterials)==static_cast<int32>(Upper::Finish::Plenum)+1);

    constexpr int32 StoryIndex(Well::Level Level) { return static_cast<int32>(Level); }

    FVector Cm(Well::Point P) { return 100.*FVector(P.north,P.east,P.up); }

    FVector2f Planar(const FVector& At,const FVector3f& N)
    {
        // The source world site preserves the phase of the original planar metres
        // even when an isolated test uses an owner positioned at origin.
        const FVector P=(At+SourceSite)*.01;
        const FVector3f Abs=N.GetAbs();
        if (Abs.Y>=Abs.Z && Abs.Y>=Abs.X) return {float(P.X),1.f-float(P.Z)};
        if (Abs.Z>=Abs.X && Abs.Z>=Abs.Y) return {float(P.Y),1.f-float(P.X)};
        return {float(P.Y),1.f-float(P.Z)};
    }

    class FAssemble
    {
    public:
        FAssemble(AActor& InOwner,USceneComponent& InRoot,FParts& InParts)
            : Owner(InOwner),Root(InRoot),Parts(InParts)
        {
            for(auto& Layer : Meshes)
                for(auto& Batch : Layer)
                {
                    Batch.EnableAttributes();
                    Batch.Attributes()->EnableMaterialID();
                }
        }

        bool LoadMaterials()
        {
            for(const TCHAR* Name:Packages)
            {
                const FString Complete=FString(TEXT("/Game/FrontRooms/UnityImported/Materials/"))+Name+TEXT(".")+Name;
                auto* Asset=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Complete));
                if(!Asset)
                {
                    UE_LOG(LogTemp,Error,TEXT("SP2 dry surfaces require %s"),*Complete);
                    return false;
                }
                Materials.Add(Asset);
            }
            return true;
        }

        void Box(int32 Storey,ESurface Material,FVector Min,FVector Max)
        {
            Add(Storey,Material,FOrientedBox3d((Min+Max)*.5,(Max-Min)*.5));
        }

        void Box(int32 Storey,ESurface Material,Well::Point Min,Well::Point Max)
        {
            Box(Storey,Material,Cm(Min),Cm(Max));
        }

        void Span(int32 Storey,ESurface Material,Well::Point From,Well::Point To,float Bottom,float Top,float Width)
        {
            const FVector A=Cm(From),B=Cm(To),Along=B-A;
            FVector Centre=(A+B)*.5;
            Centre.Z=(Bottom+Top)*50.;
            Add(Storey,Material,FOrientedBox3d(FFrame3d(Centre,Along.Rotation().Quaternion()),
                FVector(Along.Length()*.5,Width*50.,(Top-Bottom)*50.)));
        }

        void Plate(const Well::Storey& Storey)
        {
            const int32 Index=StoryIndex(Storey.level);
            const FPalette Finishes=Palettes[Index-1];
            Well::EmitPlate(Storey.plate,[&](Well::Element Piece)
            {
                if(Piece.surface==Well::Surface::Lamp)return;
                Box(Index,Piece.surface==Well::Surface::Floor?Finishes.Floor:Finishes.Ceiling,
                    Well::Point{Piece.minEast,Piece.low,Piece.minNorth},Well::Point{Piece.maxEast,Piece.high,Piece.maxNorth});
            });
            Well::EmitPlateEdges(Storey,[&](const auto& Piece)
            {
                using Item=std::decay_t<decltype(Piece)>;
                if constexpr (std::is_same_v<Item,Well::PlateWall>)
                {
                    Well::EmitWallSolids(Piece,[&](const auto& Solid){Box(Index,Finishes.Wall,Solid.min,Solid.max);});
                }
                else if constexpr (std::is_same_v<Item,Well::PlateGuard>)
                {
                    const auto Point=[&](float Along){
                        return Piece.axis==0?Well::Point{Piece.at,0.f,Along}:Well::Point{Along,0.f,Piece.at};
                    };
                    if(Piece.style==Well::GuardStyle::HalfWall)
                    {
                        Span(Index,ArrivalWall,Point(Piece.from),Point(Piece.to),Piece.floor,Piece.floor+1.03f,.16f);
                        Span(Index,Oak,Point(Piece.from-.02f),Point(Piece.to+.02f),
                            Piece.floor+1.03f,Piece.floor+Well::CoreGuardHeight,.20f);
                    }
                    else if(Piece.style==Well::GuardStyle::Glass)
                    {
                        GuardPane(Index,Point(Piece.from),Point(Piece.to),Piece.floor,Well::CoreGuardHeight);
                        if(Storey.level==Well::Level::Level0)
                            Span(Index,Oak,Point(Piece.from-.01f),Point(Piece.to+.01f),
                                Piece.floor+Well::CoreGuardHeight-.05f,Piece.floor+Well::CoreGuardHeight,.20f);
                    }
                }
            });
        }

        void Details()
        {
            const auto Apply=[&](int32 Index,const auto& Part)
            {
                using Item=std::decay_t<decltype(Part)>;
                if constexpr (std::is_same_v<Item,Upper::Block>)
                    Box(Index,UpperMaterials[static_cast<int32>(Part.finish)],Part.lo,Part.hi);
                else if constexpr (std::is_same_v<Item,Upper::Prism>)
                    Span(Index,UpperMaterials[static_cast<int32>(Part.finish)],Part.start,Part.end,Part.low,Part.high,Part.width);
                else if constexpr (std::is_same_v<Item,Upper::Guard>)
                {
                    if(Part.style==Well::GuardStyle::Glass)
                        GuardPane(Index,Part.start,Part.end,Part.floor,Part.height);
                }
            };
            Upper::EmitServiceDetails([&](const auto& Part){Apply(1,Part);});
            Upper::EmitOfficeDetails([&](const auto& Part){Apply(2,Part);});
            Upper::EmitTopDetails([&](const auto& Part){Apply(3,Part);});
            Upper::EmitRimBands([&](const Upper::Block& Part){Apply(Part.hi.up>15.f?3:2,Part);});
        }

        void PoolHall()
        {
            namespace Hall=Well::f0;
            namespace Gallery=Well::gallery;
            Hall::EmitHall([&](const auto& Piece)
            {
                using Item=std::decay_t<decltype(Piece)>;
                if constexpr (std::is_same_v<Item,Hall::Block>)
                {
                    // The arcades are the original separately captured curved art.
                    if(Piece.fabric==Hall::Fabric::ArcadePier || Piece.fabric==Hall::Fabric::ArcadeHead ||
                        Piece.fabric==Hall::Fabric::Coping)return;
                    const FQuat Rotation=Piece.axis==0?FQuat::Identity:FVector::RightVector.Rotation().Quaternion();
                    Add(0,PoolTile,FOrientedBox3d(FFrame3d(Cm(Piece.centre),Rotation),Cm(Piece.localSize)*.5));
                }
            });
            Gallery::EmitGallery([&](const auto& Piece)
            {
                using Item=std::decay_t<decltype(Piece)>;
                if constexpr (std::is_same_v<Item,Gallery::TileBlock>) Box(0,PoolTile,Piece.lo,Piece.hi);
                else
                    Span(0,PoolTile,Piece.start,Piece.end,Piece.floor,Piece.floor+Piece.height-Piece.cap,Piece.width);
            });
            Gallery::EmitLaylightTileCoffer([&](const auto& Piece){Box(0,PoolTile,Piece.lo,Piece.hi);});
        }

        void Register()
        {
            for(int32 Level=0;Level<4;++Level)
                for(int32 Role=0;Role<2;++Role)
                {
                    auto& Draw=Meshes[Level][Role];
                    if(Draw.TriangleCount()==0)continue;
                    auto* Component=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
                    Owner.AddInstanceComponent(Component);
                    Component->SetupAttachment(&Root);
                    Component->SetCanEverAffectNavigation(false);
                    Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                    Component->SetCastShadow(Role==0);
                    Component->SetAffectDynamicIndirectLighting(Role==0);
                    Component->ConfigureMaterialSet(Materials);
                    FrontRoomsGlassPane::Frame(Draw,Glazing);
                    Component->SetMesh(MoveTemp(Draw));
                    Component->RegisterComponent();
                    Parts.Batches.Add({Level,Role==1,Component});
                }
        }

    private:
        void Add(int32 Layer,ESurface Surface,const FOrientedBox3d& Shape)
        {
            if(Shape.Extents.GetMin()<=UE_SMALL_NUMBER)return;
            FMinimalBoxMeshGenerator Gen;
            Gen.Box=Shape;
            Gen.Generate();
            for(int32 Face=0;Face<Gen.Triangles.Num();++Face)
                for(int32 Corner=0;Corner<3;++Corner)
                    Gen.UVs[Gen.TriangleUVs[Face][Corner]]=Planar(Gen.Vertices[Gen.Triangles[Face][Corner]],
                        Gen.Normals[Gen.TriangleNormals[Face][Corner]]);

            FDynamicMesh3 Source;
            Source.Copy(&Gen);
            Source.Attributes()->EnableMaterialID();
            for(int32 Triangle : Source.TriangleIndicesItr())
                Source.Attributes()->GetMaterialID()->SetScalarValue(Triangle,Surface);
            FMeshIndexMappings Indices;
            FDynamicMeshEditor Assemble(&Meshes[Layer][Surface==Glazing?1:0]);
            Assemble.AppendMesh(&Source,Indices);
        }

        void GuardPane(int32 Layer,Well::Point A,Well::Point B,float Floor,float Height)
        {
            const FVector P=Cm(A),Q=Cm(B);
            const double Length=FVector::Dist2D(P,Q)*.01;
            const int32 PaneCount=FMath::Max(1,FMath::CeilToInt(Length/1.52));
            const double GlassSpan=(Length-(PaneCount-1)*.006)/PaneCount;
            const float Top=Floor+Height-(Layer==3?.05f:.02f);
            for(int32 I=0;I<PaneCount;++I)
            {
                const double From=I*(GlassSpan+.006),To=From+GlassSpan;
                const FVector P0=FMath::Lerp(P,Q,From/Length)*.01;
                const FVector P1=FMath::Lerp(P,Q,To/Length)*.01;
                Span(Layer,Glazing,{float(P0.Y),0.f,float(P0.X)},{float(P1.Y),0.f,float(P1.X)},Floor+.025f,Top,.012f);
            }
        }

        AActor& Owner;
        USceneComponent& Root;
        FParts& Parts;
        FDynamicMesh3 Meshes[4][2];
        TArray<UMaterialInterface*> Materials;
    };
}

bool BuildUpper(AActor& Owner,USceneComponent& Root,FParts& Parts)
{
    FAssemble Build(Owner,Root,Parts);
    if(!Build.LoadMaterials())return false;
    for(const auto& Storey:Well::Storeys)
        Build.Plate(Storey);
    Build.Details();
    Build.Register();
    return Parts.Batches.Num()==6;
}

bool BuildDryShell(AActor& Owner,USceneComponent& Root,FParts& Parts)
{
    FAssemble Build(Owner,Root,Parts);
    if(!Build.LoadMaterials())return false;
    Build.PoolHall();
    for(const auto& Storey:Well::Storeys)
        Build.Plate(Storey);
    Build.Details();
    Build.Register();
    return Parts.Batches.Num()==7;
}
}
