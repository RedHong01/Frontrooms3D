#include "FrontRoomsRunLightLeavesSide.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "UDynamicMesh.h"

namespace FrontRoomsRunLightLeavesSide
{
    namespace
    {
        namespace Leaves = frontrooms::migration::run_recede::light_leaves;
        using namespace UE::Geometry;
        using Leaves::Point;
        using Leaves::body::Pose;

        FVector ToCentimetres(Point Value)
        {
            return FVector(Value.z,Value.x,Value.y)*100.;
        }

        FTransform ToCentimetres(const Pose& Value)
        {
            const auto& Q=Value.rotation;
            return FTransform(FQuat(Q.z,Q.x,Q.y,Q.w).GetNormalized(),ToCentimetres(Value.center));
        }

        template<typename T> T* MakePart(AActor& Owner,USceneComponent& Corridor,FName Tag)
        {
            auto* Part=NewObject<T>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Corridor);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCanEverAffectNavigation(false);
            Part->SetVisibility(false);
            Part->ComponentTags.Add(Tag);
            return Part;
        }

        struct FMeshRange { int32 Vertex=INDEX_NONE,Normal=INDEX_NONE; };

        template<std::size_t VertexCount> FMeshRange Append(FDynamicMesh3& Mesh,
            const std::array<Source::SideVertex,VertexCount>& Vertices,std::span<const std::uint8_t> Indices,
            const FTransform& PoseCm,int32 FaceMaterial,int32 OtherMaterial)
        {
            auto& UVs=*Mesh.Attributes()->PrimaryUV();
            auto& Normals=*Mesh.Attributes()->PrimaryNormals();
            int32 Points[VertexCount],Texels[VertexCount],Directions[VertexCount];
            for(std::size_t Index=0;Index<VertexCount;++Index)
            {
                const auto& Vertex=Vertices[Index];
                const auto& N=Vertex.normal;
                Points[Index]=Mesh.AppendVertex(PoseCm.TransformPosition(ToCentimetres(Vertex.position)));
                Texels[Index]=UVs.AppendElement(FVector2f(Vertex.u,1.f-Vertex.v));
                Directions[Index]=Normals.AppendElement(FVector3f(PoseCm.TransformVectorNoScale(FVector(N.z,N.x,N.y))));
            }
            for(std::size_t Start=0;Start<Indices.size();Start+=3)
            {
                // Same clockwise reversal as the established SP7 living-head native mesh path.
                const auto A=Indices[Start],B=Indices[Start+2],C=Indices[Start+1];
                const int32 Triangle=Mesh.AppendTriangle(Points[A],Points[B],Points[C]);
                UVs.SetTriangle(Triangle,{Texels[A],Texels[B],Texels[C]});
                Normals.SetTriangle(Triangle,{Directions[A],Directions[B],Directions[C]});
                Mesh.Attributes()->GetMaterialID()->SetScalarValue(Triangle,Start<6 ? FaceMaterial : OtherMaterial);
            }
            return {Points[0],Directions[0]};
        }

        FDynamicMesh3 NewMesh()
        {
            FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            Mesh.Attributes()->EnableMaterialID();
            return Mesh;
        }

        struct FBrick
        {
            int32 Index=INDEX_NONE;
            Source::SideArt Art;
            FTransform PoseCm=FTransform::Identity;
            FMeshRange Visible,Shadow;
            Source::SkinRead Last;
            bool bChanged=false;
        };

        struct FCell
        {
            TWeakObjectPtr<UDynamicMeshComponent> Draw,Shadow;
            TArray<FBrick> Bricks;
        };

        UDynamicMeshComponent* AttachMesh(AActor& Owner,USceneComponent& Corridor,FDynamicMesh3&& Mesh,
            const TArray<UMaterialInterface*>& Materials,FName Tag,bool bShadowOnly)
        {
            auto* Part=MakePart<UDynamicMeshComponent>(Owner,Corridor,Tag);
            Part->SetMesh(MoveTemp(Mesh));
            Part->ConfigureMaterialSet(Materials);
            Part->SetTangentsType(bShadowOnly ? EDynamicMeshComponentTangentsMode::NoTangents :
                EDynamicMeshComponentTangentsMode::AutoCalculated);
            Part->SetCastShadow(false);
            if(bShadowOnly)
            {
                Part->SetRenderInMainPass(false);
                Part->SetRenderInDepthPass(false);
                Part->SetCastHiddenShadow(true);
                Part->SetHiddenInGame(true);
            }
            Part->RegisterComponent();
            return Part;
        }

        void ChangeMesh(UDynamicMeshComponent& Component,const TArray<FBrick>& Bricks,bool bShadow)
        {
            Component.GetDynamicMesh()->EditMesh([&](FDynamicMesh3& Mesh)
            {
                auto& Normals=*Mesh.Attributes()->PrimaryNormals();
                for(const FBrick& Brick:Bricks)
                {
                    if(!Brick.bChanged || (bShadow && !Brick.Last.shadow)) continue;
                    const FMeshRange Range=bShadow ? Brick.Shadow : Brick.Visible;
                    for(int32 I=0;I<static_cast<int32>(Brick.Art.vertices.size());++I)
                    {
                        const auto& Vertex=Brick.Art.vertices[I];
                        const auto& N=Vertex.normal;
                        Mesh.SetVertex(Range.Vertex+I,Brick.PoseCm.TransformPosition(ToCentimetres(Vertex.position)));
                        if(!bShadow)
                            Normals.SetElement(Range.Normal+I,FVector3f(Brick.PoseCm.TransformVectorNoScale(FVector(N.z,N.x,N.y))));
                    }
                }
            },EDynamicMeshChangeType::DeformationEdit,
                EDynamicMeshAttributeChangeFlags::VertexPositions | EDynamicMeshAttributeChangeFlags::NormalsTangents,true);
            if(!bShadow) Component.InvalidateAutoCalculatedTangents();
            Component.FastNotifyPositionsUpdated(!bShadow);
        }
    }

    Source::Bounds RendererBounds(const FBox& MeshLocalBounds,const FMatrix& MeshToCorridor,Source::Bounds Properties)
    {
        if(!MeshLocalBounds.IsValid)
        {
            Properties.hasMaterial=false;
            return Properties;
        }
        const FBox Bounds=MeshLocalBounds.TransformBy(MeshToCorridor);
        const auto Convert=[](FVector Value)
        {
            return Point{float(Value.Y*.01),float(Value.Z*.01),float(Value.X*.01)};
        };
        const auto World=[&](FVector Value)
        {
            const Point Local=Convert(Value);
            return Point{Source::SourceSite.x+Local.x,Source::SourceSite.y+Local.y,Source::SourceSite.z+Local.z};
        };
        Properties.min=World(Bounds.Min);
        Properties.max=World(Bounds.Max);
        Properties.center=World(Bounds.GetCenter());
        Properties.size=Convert(Bounds.GetSize());
        return Properties;
    }

    struct FState::FScene
    {
        explicit FScene(std::vector<Source::SideBrick> Bricks) : Rules(std::move(Bricks)) {}
        Source::Sides Rules;
        FLayoutStats Layout;
        std::array<FCell,2*Source::SideRenderCells> Cells;
        TArray<TWeakObjectPtr<UPrimitiveComponent>> DrawParts;
        TArray<TWeakObjectPtr<UPrimitiveComponent>> FixedShadows;
        struct FStock { TWeakObjectPtr<UPrimitiveComponent> Part; bool bWasVisible; };
        TArray<FStock> Stock;
        bool bActive=false;

        FRenderStats Sync()
        {
            FRenderStats Stats;
            for(FCell& Cell:Cells)
            {
                bool bDrawChanged=false,bShadowMoved=false,bShadowMembershipChanged=false;
                int32 CellShadowBricks=0;
                for(FBrick& Brick:Cell.Bricks)
                {
                    Brick.bChanged=false;
                    if(!Brick.Last.awake && !Rules.IsAwake(Brick.Index)) continue;
                    const auto Sample=Rules.Sample(Brick.Index);
                    const auto Change=Source::UpdateDrawState(Brick.Last,Sample);
                    Brick.bChanged=Change.positions;
                    if(Brick.bChanged) Brick.PoseCm=ToCentimetres(Sample.pose);
                    bDrawChanged|=Brick.bChanged;
                    bShadowMoved|=Brick.bChanged && Sample.shadow;
                    bShadowMembershipChanged|=Change.shadowMembership;
                    Stats.BricksChanged+=Brick.bChanged;
                    CellShadowBricks+=Brick.Last.shadow;
                }
                Stats.ShadowBricks+=CellShadowBricks;
                if(auto* Draw=Cell.Draw.Get(); Draw && bDrawChanged)
                {
                    ChangeMesh(*Draw,Cell.Bricks,false);
                    ++Stats.VisibleBatchesUpdated;
                }
                if(auto* Shadow=Cell.Shadow.Get(); Shadow && (bShadowMembershipChanged || bShadowMoved))
                {
                    if(bShadowMembershipChanged)
                    {
                        FDynamicMesh3 Mesh=NewMesh();
                        for(FBrick& Brick:Cell.Bricks)
                            if(Brick.Last.shadow)
                                Brick.Shadow=Append(Mesh,Brick.Art.vertices,Brick.Art.indices,Brick.PoseCm,0,0);
                        Shadow->SetMesh(MoveTemp(Mesh));
                        Shadow->SetCastShadow(CellShadowBricks>0);
                        Shadow->SetVisibility(CellShadowBricks>0);
                    }
                    else
                        ChangeMesh(*Shadow,Cell.Bricks,true);
                    ++Stats.ShadowBatchesUpdated;
                }
            }
            return Stats;
        }
    };

    FState::FState()=default;
    FState::~FState()=default;

    bool FState::Build(AActor& Owner,USceneComponent& Corridor,UStaticMesh& UnitCube,
        TConstArrayView<Source::Bounds> RenderBounds,const FMaterials& Materials)
    {
        if(Scene || !Materials.LowerPaint || !Materials.UpperPaint || !Materials.Core || !Materials.Cavity ||
            !Materials.Shadow) return false;
        const auto Pins=Source::FixturePins({RenderBounds.GetData(),static_cast<std::size_t>(RenderBounds.Num())});
        Scene=MakeUnique<FScene>(Source::Skin(Pins));
        const auto& Bricks=Scene->Rules.GetBricks();
        Scene->Layout.Bricks=static_cast<int32>(Bricks.size());
        Scene->Layout.Pins=static_cast<int32>(Pins.size());
        for(const auto& Brick:Bricks)
        {
            Scene->Layout.PinnedBricks+=Brick.pinned;
            Scene->Layout.SupportLinks+=static_cast<int32>(Brick.below.size());
        }
        const TArray<UMaterialInterface*> BrickMaterials={Materials.LowerPaint,Materials.UpperPaint,Materials.Core};
        for(int32 Index=0;Index<static_cast<int32>(Bricks.size());++Index)
        {
            const auto& Brick=Bricks[Index];
            auto& Draw=Scene->Cells[Source::SideRenderBatch(Brick)].Bricks.AddDefaulted_GetRef();
            Draw.Index=Index;
            Draw.Art=Source::BlockArt(Brick);
            Draw.Last=Scene->Rules.Sample(Index);
            Draw.PoseCm=ToCentimetres(Draw.Last.pose);
        }
        for(FCell& Cell:Scene->Cells)
        {
            if(Cell.Bricks.IsEmpty()) continue;
            FDynamicMesh3 Mesh=NewMesh();
            for(FBrick& Brick:Cell.Bricks)
            {
                const int32 Paint=Bricks[Brick.Index].seat.y<1.2f ? 0 : 1;
                Brick.Visible=Append(Mesh,Brick.Art.vertices,Brick.Art.indices,Brick.PoseCm,Paint,2);
            }
            Cell.Draw=AttachMesh(Owner,Corridor,MoveTemp(Mesh),BrickMaterials,TEXT("SP7LivingSideBricks"),false);
            Cell.Shadow=AttachMesh(Owner,Corridor,NewMesh(),{Materials.Shadow},TEXT("SP7LivingSideMovingShadow"),true);
            Scene->DrawParts.Add(Cell.Draw.Get());
        }
        for(const auto& Back:Source::Backing())
        {
            if(Back.castsOnly)
            {
                auto* Proxy=MakePart<UStaticMeshComponent>(Owner,Corridor,TEXT("SP7LivingSideShadow"));
                Proxy->SetStaticMesh(&UnitCube);
                Proxy->SetMaterial(0,Materials.Shadow);
                Proxy->SetRelativeLocation(ToCentimetres(Back.center));
                Proxy->SetRelativeScale3D(ToCentimetres(Back.size)/100.);
                Proxy->SetCastShadow(false);
                Proxy->SetRenderInMainPass(false);
                Proxy->SetRenderInDepthPass(false);
                Proxy->SetCastHiddenShadow(true);
                Proxy->SetHiddenInGame(true);
                Proxy->RegisterComponent();
                Scene->FixedShadows.Add(Proxy);
            }
            else
            {
                constexpr std::array<std::uint8_t,6> Indices={0,1,2,0,2,3};
                FDynamicMesh3 Bed=NewMesh();
                Append(Bed,Source::BedArt(Back),Indices,FTransform::Identity,0,0);
                Scene->DrawParts.Add(AttachMesh(Owner,Corridor,MoveTemp(Bed),{Materials.Cavity},TEXT("SP7LivingSideCavity"),false));
            }
        }
        return true;
    }

    bool FState::Arm(bool bSees,TConstArrayView<UPrimitiveComponent*> StockFinishes)
    {
        if(!Scene || StockFinishes.IsEmpty()) return false;
        TSet<UPrimitiveComponent*> Unique;
        for(auto* Part:StockFinishes)
        {
            if(!IsValid(Part) || Unique.Contains(Part)) return false;
            Unique.Add(Part);
        }
        Exit();
        Scene->Rules.Arm(bSees);
        Scene->Sync();
        for(auto* Part:StockFinishes)
        {
            Scene->Stock.Add({Part,Part->GetVisibleFlag()});
            Part->SetVisibility(false);
        }
        for(const auto& Weak:Scene->DrawParts)
            if(auto* Part=Weak.Get()) Part->SetVisibility(true);
        for(const auto& Weak:Scene->FixedShadows)
            if(auto* Part=Weak.Get())
            {
                Part->SetCastShadow(true);
                Part->SetVisibility(true);
            }
        Scene->bActive=true;
        return true;
    }

    void FState::Trip(float FeetMetres,float FrontSpeed,float RestLine,float FinalLine)
    {
        if(Scene && Scene->bActive) Scene->Rules.Trip(FeetMetres,FrontSpeed,RestLine,FinalLine);
    }

    void FState::Tell(float Now,float RoomClock,float LandTime)
    {
        if(Scene && Scene->bActive) Scene->Rules.Tell(Now,RoomClock,LandTime);
    }

    FRenderStats FState::Tick(const Source::SkinFrame& Frame)
    {
        if(!Scene || !Scene->bActive) return {};
        Scene->Rules.Advance(Frame);
        return Scene->Sync();
    }

    FLayoutStats FState::GetLayout() const
    {
        return Scene ? Scene->Layout : FLayoutStats{};
    }

#if WITH_DEV_AUTOMATION_TESTS
    TOptional<Source::SkinRead> FState::ReadBrickForTest(int32 Index) const
    {
        if(!Scene || !Scene->bActive || Index<0 ||
            static_cast<std::size_t>(Index)>=Scene->Rules.GetBricks().size()) return {};
        return Scene->Rules.Sample(static_cast<std::size_t>(Index));
    }
#endif

    void FState::Calm()
    {
        if(Scene && Scene->bActive) Scene->Rules.Calm();
    }

    void FState::Exit()
    {
        if(!Scene || !Scene->bActive) return;
        for(const auto& Entry:Scene->Stock)
            if(auto* Part=Entry.Part.Get()) Part->SetVisibility(Entry.bWasVisible);
        Scene->Stock.Reset();
        for(const auto& Weak:Scene->DrawParts)
            if(auto* Part=Weak.Get()) Part->SetVisibility(false);
        for(const auto& Weak:Scene->FixedShadows)
            if(auto* Part=Weak.Get())
            {
                Part->SetCastShadow(false);
                Part->SetVisibility(false);
            }
        for(FCell& Cell:Scene->Cells)
            if(auto* Part=Cell.Shadow.Get())
            {
                Part->SetCastShadow(false);
                Part->SetVisibility(false);
            }
        Scene->bActive=false;
    }

    void FState::Reset()
    {
        if(!Scene) return;
        Exit();
        for(const auto& Weak:Scene->DrawParts)
            if(auto* Part=Weak.Get()) Part->DestroyComponent();
        for(const auto& Weak:Scene->FixedShadows)
            if(auto* Part=Weak.Get()) Part->DestroyComponent();
        for(FCell& Cell:Scene->Cells)
            if(auto* Part=Cell.Shadow.Get()) Part->DestroyComponent();
        Scene.Reset();
    }
}
