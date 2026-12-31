#include "FrontRoomsStructuresKitRow.h"
#include "FrontRoomsGlassPane.h"

#include "FrontRoomsStructuresKitRowProfiles.inl"
#include "FrontRoomsSurfaceBinding.h"
#include "../../../UnrealCore/FrontRoomsStructuresKitRowPhysical.hpp"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsStructuresKitRow
{
    FVector ToWorld(Source::Point P) { return FVector(P.z,P.x,P.y)*100.; }
    Source::Point ToLocal(const FVector& P) { return {float(P.Y*.01),float(P.Z*.01),float(P.X*.01)}; }

    namespace
    {
        using namespace Source;
        using namespace UE::Geometry;

        constexpr const TCHAR* Names[]={
            TEXT("M_L0_Wallpaper"),TEXT("M_L0_Carpet"),TEXT("M_L0_Ceiling"),TEXT("M_Prop_WoodOak"),TEXT("M_Stair_Slab"),
            TEXT("M_Prop_PoolTile_FieldMesh"),TEXT("M_Prop_PoolTile_Nosing"),TEXT("M_Prop_PoolTile_Cap"),TEXT("M_Prop_StructTrim"),
            TEXT("M_Prop_Fireproofing"),TEXT("M_Prop_RailEnamel"),TEXT("M_Prop_StainlessSatin"),TEXT("M_Prop_WireMesh"),
            TEXT("M_Glass_Window"),TEXT("M_Prop_Rubber")
        };

        struct FKitPath { const TCHAR* Family;const TCHAR* Node; };
        constexpr FKitPath Fittings[]={
            {TEXT("Kit_RailBracket_PostTop_Painted"),TEXT("Kit_RailBracket_PostTop")},
            {TEXT("Kit_RailBracket_PostTop"),TEXT("Kit_RailBracket_PostTop")},
            {TEXT("Kit_RailPost_BaseFlange_Painted"),TEXT("Kit_RailPost_BaseFlange")},
            {TEXT("Kit_RailPost_BaseFlange"),TEXT("Kit_RailPost_BaseFlange")},
            {TEXT("Kit_RailEnd_Cap_Painted"),TEXT("Kit_RailEnd_Cap")},
            {TEXT("Kit_RailEnd_Cap"),TEXT("Kit_RailEnd_Cap")},
            {TEXT("Kit_GlassShoe_EndCap"),TEXT("Kit_GlassShoe_EndCap")},
            {TEXT("Kit_GlassShoe_EndCap_Stainless"),TEXT("Kit_GlassShoe_EndCap")},
        };
        constexpr float RailRadius=.0211f,PipeRadius=.0167f,TileCap=.045f;

        FVector Axis(Point P) { return FVector(P.z,P.x,P.y); }
        FQuat Rotate(Point Forward,Point LocalUp) { return FRotationMatrix::MakeFromXZ(Axis(Forward),Axis(LocalUp)).ToQuat(); }

        template<class T>
        T& Attach(AActor& Owner,USceneComponent& Root,const TCHAR* Label)
        {
            auto* C=NewObject<T>(&Owner,MakeUniqueObjectName(&Owner,T::StaticClass(),FName(Label)),RF_Transient);
            C->SetMobility(EComponentMobility::Static);
            C->SetupAttachment(&Root);
            C->SetCanEverAffectNavigation(false);
            Owner.AddInstanceComponent(C);
            return *C;
        }

        bool Load(TArray<UMaterialInterface*>& Materials,TArray<UStaticMesh*>& Kits,bool bWarm)
        {
            for (const auto* Name:Names)
            {
                const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"),Name,Name);
                auto* Asset=LoadObject<UMaterialInterface>(nullptr,*Path);
                if (!Asset)
                {
                    UE_LOG(LogTemp,Error,TEXT("KIT missing authored material %s"),*Path);
                    return false;
                }
                Materials.Add(bWarm?FrontRoomsSurfaceBinding::PrepareForDraw(Asset):Asset);
            }
            for (const auto& Kit:Fittings)
            {
                const FString Name=FString::Printf(TEXT("%s_%s_LOD0"),Kit.Family,Kit.Node);
                const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),Kit.Family,*Name,*Name);
                auto* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
                if (!Asset)
                {
                    UE_LOG(LogTemp,Error,TEXT("KIT missing authored rail fitting %s"),*Path);
                    return false;
                }
                Kits.Add(bWarm?FrontRoomsSurfaceBinding::PrepareMeshForDraw(Asset):Asset);
            }
            return true;
        }

        void AttachBody(AActor& Owner,USceneComponent& Root,const Body& Shape)
        {
            auto& Box=Attach<UBoxComponent>(Owner,Root,TEXT("KitRowDryBody"));
            Box.InitBoxExtent(ToWorld(Shape.size)*.5);
            Box.SetRelativeLocationAndRotation(ToWorld(Shape.centre),Rotate(Shape.forward,Shape.up));
            Box.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            Box.SetGenerateOverlapEvents(false);
            Box.RegisterComponent();
        }

        struct FDraw
        {
            FDynamicMesh3 Mesh;
            FDraw()
            {
                Mesh.EnableAttributes();
                Mesh.Attributes()->EnableMaterialID();
            }

            FIndex3i Vertex(Point P,Point N,FVector2f UV)
            {
                auto& Attr=*Mesh.Attributes();
                return FIndex3i(Mesh.AppendVertex(ToWorld(P)),Attr.PrimaryNormals()->AppendElement(FVector3f(Axis(N))),
                    Attr.PrimaryUV()->AppendElement(UV));
            }

            void Triangle(FIndex3i A,FIndex3i B,FIndex3i C,Surface S)
            {
                const int32 Id=Mesh.AppendTriangle(A.A,B.A,C.A);
                if (Id<0) return;
                auto& Attr=*Mesh.Attributes();
                Attr.PrimaryNormals()->SetTriangle(Id,FIndex3i(A.B,B.B,C.B));
                Attr.PrimaryUV()->SetTriangle(Id,FIndex3i(A.C,B.C,C.C));
                Attr.GetMaterialID()->SetScalarValue(Id,int32(S));
            }

            static FVector2f Planar(Point P,Point N)
            {
                const auto W=P+Site;
                const float X=FMath::Abs(N.x),Y=FMath::Abs(N.y),Z=FMath::Abs(N.z);
                if (X>=Y&&X>=Z) return FVector2f(W.z,W.y);
                if (Y>=X&&Y>=Z) return FVector2f(W.x,W.z);
                return FVector2f(W.x,W.y);
            }

            void Quad(Point A,Point B,Point C,Point D,Point Normal,Surface S,const Point* Along=nullptr)
            {
                const Point P[]={A,B,C,D};
                FIndex3i V[4];
                for (int32 I=0;I<4;++I)
                {
                    const auto UV=Along?FVector2f(Dot(P[I]+Site,*Along),P[I].y):Planar(P[I],Normal);
                    V[I]=Vertex(P[I],Normal,UV);
                }
                if (Dot(Cross(B-A,C-A),Normal)>0.f) Swap(V[1],V[3]);
                Triangle(V[0],V[1],V[2],S);
                Triangle(V[0],V[2],V[3],S);
            }

            void Box(const Body& B,Surface S,bool bPrism=false)
            {
                const auto Right=Unit(Cross(B.up,B.forward));
                const auto X=Right*(B.size.x*.5f),Y=B.up*(B.size.y*.5f),Z=B.forward*(B.size.z*.5f);
                auto Side=[&](Point A,Point U,Point V,Point N,const Point* Along)
                { Quad(A-U-V,A+U-V,A+U+V,A-U+V,N,S,Along); };
                Side(B.centre+X,Z,Y,Right,bPrism?&B.forward:nullptr);
                Side(B.centre-X,Z,Y,-Right,bPrism?&B.forward:nullptr);
                Side(B.centre+Y,X,Z,B.up,nullptr);
                Side(B.centre-Y,X,Z,-B.up,nullptr);
                Side(B.centre+Z,X,Y,B.forward,bPrism?&Right:nullptr);
                Side(B.centre-Z,X,Y,-B.forward,bPrism?&Right:nullptr);
            }

            void Sweep(const Profiles::Span& Shape,Point A,Point B,Surface S)
            {
                const auto Delta=B-A;
                const float LengthM=Length(Delta);
                if (LengthM<.001f) return;
                const auto Forward=Delta/LengthM;
                const auto Ref=std::abs(Forward.y)>.95f?Ahead:Up;
                const auto Right=Unit(Cross(Ref,Forward));
                const auto Vert=Cross(Forward,Right);
                const float U0=Dot(A+Site,Forward);
                TArray<FIndex3i> V;
                V.Reserve(Shape.vertexCount);
                for (int32 I=0;I<Shape.vertexCount;++I)
                {
                    const auto& P=Shape.vertices[I];
                    V.Add(Vertex(A+Right*P.x+Vert*P.y+Delta*P.z,
                        Unit(Right*P.nx+Vert*P.ny+Forward*P.nz),FVector2f(U0+LengthM*P.u,P.v)));
                }
                for (int32 I=0;I<Shape.indexCount;I+=3)
                    Triangle(V[Shape.indices[I]],V[Shape.indices[I+2]],V[Shape.indices[I+1]],S);
            }

            void Publish(AActor& Owner,USceneComponent& Root,const TArray<UMaterialInterface*>& Materials,const TCHAR* Label)
            {
                auto& Draw=Attach<UDynamicMeshComponent>(Owner,Root,Label);
                Draw.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                for (int32 I=0;I<Materials.Num();++I) Draw.SetMaterial(I,Materials[I]);
                FrontRoomsGlassPane::Frame(Mesh,int32(Surface::Glass));
                Draw.SetMesh(MoveTemp(Mesh));
                Draw.RegisterComponent();
            }
        };

        struct FHall
        {
            AActor& Owner;
            USceneComponent& Root;
            const TArray<UStaticMesh*>& Kits;
            Profile H;
            FDraw Paint;
            TSet<FIntVector> Posts;
            TArray<Point> GlassEnds;

            struct RailEnd { Point A,B; bool bCaps; };
            TArray<RailEnd> RailRuns;

            void Prism(Point A,Point B,float Lo,float Hi,float Thick,Surface Mat)
            {
                Paint.Box(Upright(A,B,Lo,Hi,Thick),Mat,true);
            }

            void Install(int32 Kit,Point Position,Point Across)
            {
                auto& Draw=Attach<UStaticMeshComponent>(Owner,Root,TEXT("KitRowSourceFitting"));
                Draw.SetStaticMesh(Kits[Kit+int32(IsTiled(H.hall))]);
                Draw.SetRelativeLocationAndRotation(ToWorld(Position),Rotate(Cross(Across,Up),Up));
                Draw.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Draw.RegisterComponent();
            }

            void operator()(CellSlab P)
            {
                Point A=P.corner,B=P.corner+Point{Cell,0,Cell};
                if (P.lid) B.y+=P.thickness;
                else A.y-=P.thickness;
                Paint.Box(Bounds(A,B),P.finish);
            }
            void operator()(Wall P) { Prism(P.first,P.second,P.floor,P.top,WallThickness,H.wall); }
            void operator()(Ledge E)
            {
                if (IsTiled(H.hall)||E.max.y-E.min.y<=.032f) Paint.Box(Bounds(E.min,E.max),H.wall);
                else
                {
                    auto A=E.min,B=E.max;
                    B.y-=.012f;
                    Paint.Box(Bounds(E.min,B),H.wall);
                    A.y=B.y;
                    Paint.Box(Bounds(A,E.max),H.floor);
                    const auto N=E.intoLow;
                    auto P0=E.first+N*.1f, P1=E.second+N*.1f;
                    P0.y=P1.y=E.max.y;
                    Carpet(P0,P1,N);
                }
            }

            void Carpet(Point A,Point B,Point N)
            {
                if (Dot(Cross(Up,Unit(B-A)),N)<0.f) std::swap(A,B);
                Paint.Sweep(Profiles::CarpetBar,A,B,Surface::Trim);
            }

            void operator()(EdgeBar E)
            {
                Carpet(E.first+Up*E.height,E.second+Up*E.height,E.outward);
            }
            void operator()(SectionFace E)
            {
                const auto A=E.first+E.outward*.0015f,B=E.second+E.outward*.0015f;
                Paint.Quad(A+Up*E.bottom,B+Up*E.bottom,B+Up*E.top,A+Up*E.top,E.outward,Surface::Concrete);
            }

            void operator()(Section E)
            {
                if (IsTiled(H.hall))
                {
                    const Point Q=E.first+E.into*.10f;
                    Paint.Box(Bounds(Min(Q,E.second)+Up*(E.floor-E.depth),Max(Q,E.second)+Up*(E.floor-E.thickness)),H.wall);
                    return;
                }
                if (Dot(Cross(Up,Unit(E.second-E.first)),-E.into)<0.f) Swap(E.first,E.second);
                const auto Out=-E.into,Along=Unit(E.second-E.first);
                const auto Lift=Out*.002f+Up*(E.floor-.014f);
                Paint.Sweep(Profiles::PourStop,E.first+Lift,E.second+Lift,Surface::Trim);
                const auto Web=E.into*(.025f-.002f+.09f)+Up*(E.floor-.25f);
                Paint.Sweep(Profiles::FireBeam,E.first-Along*.25f+Web,E.second+Along*.25f+Web,Surface::Fireproofing);
            }

            void operator()(Flight F)
            {
                const auto S=Steps(F);
                auto NosingAt=[&](Point Edge,float Height)
                {
                    const Point Side{S.up.z,0.f,-S.up.x};
                    auto A=Edge-Side*(S.width*.5f+.001f),B=Edge+Side*(S.width*.5f+.001f);
                    A.y=B.y=Height;
                    if (IsTiled(H.hall))
                    {
                        if (Dot(Cross(Up,Unit(B-A)),-S.up)<0.f) Swap(A,B);
                        Paint.Sweep(Profiles::PoolNosing,A,B,Surface::Nosing);
                    }
                    else Carpet(A,B,-S.up);
                };
                for (int I=1;I<S.count;++I)
                {
                    const auto A=S.foot+S.up*(Tread*(I-1));
                    const float Top=S.foot.y+I*S.riser;
                    Prism(A,A+S.up*Tread,S.foot.y,Top,S.width,H.floor);
                    NosingAt(A,Top);
                }
                const auto End=S.foot+S.up*((S.count-1)*Tread);
                NosingAt(End,F.high);
                Prism(End+S.up*.001f,End+S.up*.021f,F.high-S.riser,F.high-.002f,S.width,H.floor);
            }

            void Rake(Point A,Point B,float LowA,float LowB,float Rise,float W,Surface M)
            {
                const auto Dir=Unit(Point{B.x-A.x,0.f,B.z-A.z});
                const Point Side{Dir.z,0.f,-Dir.x};
                const auto Half=Side*(W*.5f);
                const Point Al{A.x,LowA,A.z},Bl{B.x,LowB,B.z};
                A=A+Up*Rise;
                B=B+Up*Rise;
                Paint.Quad(Al+Half,Bl+Half,B+Half,A+Half,Side,M,&Dir);
                Paint.Quad(Al-Half,Bl-Half,B-Half,A-Half,-Side,M,&Dir);
                Paint.Quad(Al+Half,Al-Half,A-Half,A+Half,-Dir,M,&Side);
                Paint.Quad(Bl+Half,Bl-Half,B-Half,B+Half,Dir,M,&Side);
                Paint.Quad(A+Half,B+Half,B-Half,A-Half,Up,M);
                Paint.Quad(Al+Half,Bl+Half,Bl-Half,Al-Half,-Up,M);
            }

            void operator()(Cheek E) { Rake(E.first,E.second,E.lowFirst,E.lowSecond,E.height,E.thickness,H.wall); }

            void operator()(RakeGuard G)
            {
                if (G.style==Guard::TileWall)
                {
                    const float High=GuardHeight-TileCap;
                    Rake(G.first,G.second,G.lowFirst,G.lowSecond,High,.2f,H.wall);
                    Paint.Sweep(Profiles::TileCap,G.first+Up*High,G.second+Up*High,Surface::Cap);
                }
                else
                {
                    Rake(G.first,G.second,G.lowFirst,G.lowSecond,GuardHeight-.04f,.16f,H.wall);
                    Rake(G.first,G.second,G.first.y+GuardHeight-.04f,G.second.y+GuardHeight-.04f,GuardHeight,.2f,H.cap);
                }
            }

            void Glass(const GuardRun& G,Point A,Point B,Point T,float Top)
            {
                for (const auto& P:GlassEnds)
                {
                    if (P.y>=G.floor-1e-3f) continue;
                    if (Length(Point{P.x-A.x,0,P.z-A.z})<1e-3f) A=A+T*.045f;
                    else if (Length(Point{P.x-B.x,0,P.z-B.z})<1e-3f) B=B-T*.045f;
                }
                GlassEnds.Add(G.first+Up*G.floor);
                GlassEnds.Add(G.second+Up*G.floor);
                const bool bPool=IsTiled(H.hall);
                const float Floor=G.floor,Len=Length(B-A);
                const auto Fa=A+Up*Floor,Fb=B+Up*Floor;
                Paint.Sweep(bPool?Profiles::ShoeStainless:Profiles::ShoeAluminium,Fa,Fb,Surface::Trim);
                Paint.Sweep(Profiles::GasketL,Fa,Fb,Surface::Rubber);
                Paint.Sweep(Profiles::GasketR,Fa,Fb,Surface::Rubber);
                const float GlassTop=bPool?Top-.038f+.018f:Top-.05f;
                const int32 Panes=FMath::Max(1,FMath::CeilToInt(Len/1.52f));
                const float PaneWidth=(Len-(Panes-1)*.006f)/Panes;
                for (int32 I=0;I<Panes;++I)
                {
                    const auto A0=A+T*(I*(PaneWidth+.006f));
                    Prism(A0,A0+T*PaneWidth,Floor+.025f,GlassTop,.012f,Surface::Glass);
                }
                if (bPool) Paint.Sweep(Profiles::CapRailStainless,A+Up*(Top-.038f),B+Up*(Top-.038f),Surface::Trim);
                else Prism(A-T*.01f,B+T*.01f,Top-.05f,Top,.2f,H.cap);
                Install(6,Fa,-T);
                Install(6,Fb,T);
            }

            bool AddPost(Point P,float Floor)
            {
                const FIntVector Key(int32(std::nearbyint(P.x*200.f)),int32(std::nearbyint(Floor*200.f)),int32(std::nearbyint(P.z*200.f)));
                if (Posts.Contains(Key)) return false;
                Posts.Add(Key);
                return true;
            }

            void Rail(const GuardRun& G,Point A,Point B,Point T,float Top)
            {
                const bool bRail=G.style==Guard::Rail;
                const auto Mat=IsTiled(H.hall)?Surface::Steel:Surface::Paint;
                const auto Len=Length(B-A);
                const auto Floor=G.floor;
                const int32 Count=FMath::Max(1,FMath::CeilToInt(Len/(bRail?1.2f:1.5f)));
                const float RailY=Top-RailRadius;
                for (int32 I=0;I<=Count;++I)
                {
                    const auto P=A+T*(Len*I/Count);
                    if (!AddPost(P,Floor)) continue;
                    if (bRail)
                    {
                        const auto PostTop=RailY-.040f;
                        Paint.Sweep(Profiles::Rail,P+Up*Floor,P+Up*PostTop,Mat);
                        Install(2,P+Up*Floor,T);
                        Install(0,P+Up*PostTop,T);
                    }
                    else Paint.Box({P+Up*((Floor+Top-.04f)*.5f),{.0508f,Top-.04f-Floor,.0508f},T},Mat);
                }
                const auto RailA=A+Up*RailY,RailB=B+Up*RailY;
                RailRuns.Add({RailA,RailB,bRail});
                Paint.Sweep(Profiles::Rail,RailA,RailB,Mat);

                const float Bay=Len/Count;
                if (bRail)
                {
                    const float Lower=Floor+.1f,Clear=Bay-2*RailRadius;
                    const float Inset=std::sqrt(RailRadius*RailRadius-PipeRadius*PipeRadius)-.0005f;
                    const int32 Pickets=FMath::Max(1,FMath::CeilToInt((Clear-.1524f)/(.1524f+.0127f)));
                    for (int32 I=0;I<Count;++I)
                    {
                        const auto P=A+T*(I*Bay);
                        Paint.Sweep(Profiles::Pipe,P+T*Inset+Up*Lower,P+T*(Bay-Inset)+Up*Lower,Mat);
                        for (int32 J=0;J<Pickets;++J)
                        {
                            const auto Q=P+T*(RailRadius+Clear*(J+1.f)/(Pickets+1.f));
                            Paint.Box({Q+Up*((Lower+RailY)*.5f),{.0127f,RailY-Lower,.0127f},T},Mat);
                        }
                    }
                }
                else
                {
                    const Point N{T.z,0.f,-T.x};
                    for (int32 I=0;I<Count;++I)
                    {
                        const auto P=A+T*(I*Bay+.0254f+.012f),Q=A+T*((I+1)*Bay-.0254f-.012f);
                        if (Dot(Q-P,Q-P)<.01f) continue;
                        const auto P0=P+Up*(Floor+.075f),Q0=Q+Up*(Floor+.075f),P1=P+Up*(Top-.06f),Q1=Q+Up*(Top-.06f);
                        Paint.Sweep(Profiles::Channel,P0,Q0,Mat);
                        Paint.Sweep(Profiles::Channel,Q0,Q1,Mat);
                        Paint.Sweep(Profiles::Channel,Q1,P1,Mat);
                        Paint.Sweep(Profiles::Channel,P1,P0,Mat);
                        Paint.Quad(P0+N*.0017f,Q0+N*.0017f,Q1+N*.0017f,P1+N*.0017f,N,Surface::Mesh,&T);
                        Paint.Quad(Q0-N*.0017f,P0-N*.0017f,P1-N*.0017f,Q1-N*.0017f,-N,Surface::Mesh,&T);
                    }
                }
            }

            void operator()(GuardRun G)
            {
                const auto T=Unit(G.second-G.first);
                const float Top=G.floor+GuardHeight;
                switch(G.style)
                {
                    case Guard::HalfWall:
                        Prism(G.first,G.second,G.floor,Top-.04f,.16f,H.wall);
                        Prism(G.first-T*.02f,G.second+T*.02f,Top-.04f,Top,.2f,H.cap);
                        break;
                    case Guard::TileWall:
                        Prism(G.first,G.second,G.floor,Top-TileCap,.2f,H.wall);
                        Paint.Sweep(Profiles::TileCap,G.first+Up*(Top-TileCap),G.second+Up*(Top-TileCap),Surface::Cap);
                        break;
                    case Guard::Glass:Glass(G,G.first,G.second,T,Top);break;
                    case Guard::Rail:
                    case Guard::Mesh:Rail(G,G.first-T*G.extendFirst,G.second+T*G.extendSecond,T,Top);break;
                    default:break;
                }
            }

            void FinishRails()
            {
                for (const auto& Run:RailRuns)
                {
                    if (!Run.bCaps) continue;
                    int32 AtA=0,AtB=0;
                    for (const auto& Other:RailRuns)
                    {
                        if (Length(Other.A-Run.A)<.001f||Length(Other.B-Run.A)<.001f) ++AtA;
                        if (Length(Other.A-Run.B)<.001f||Length(Other.B-Run.B)<.001f) ++AtB;
                    }
                    const auto T=Unit(Run.B-Run.A);
                    if (AtA==1) Install(4,Run.A,-T);
                    if (AtB==1) Install(4,Run.B,T);
                }
            }

            void operator()(Lamp) {}
        };
    }

    bool ValidateSourceMaterials()
    {
        TArray<UMaterialInterface*> Loaded;
        TArray<UStaticMesh*> Meshes;
        return Load(Loaded,Meshes,false);
    }

    bool FScene::Build(UWorld& World)
    {
        Reset();
        TArray<UMaterialInterface*> Palette;
        TArray<UStaticMesh*> Meshes;
        if (!Load(Palette,Meshes,true)) return false;
        FActorSpawnParameters Params;
        Params.ObjectFlags|=RF_Transient;
        auto* Actor=World.SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Params);
        if (!Actor) return false;
        Owner=Actor;
        auto* Root=NewObject<USceneComponent>(Actor,TEXT("KitRowOriginalHalls"),RF_Transient);
        Actor->SetRootComponent(Root);
        Actor->AddInstanceComponent(Root);
        Root->SetMobility(EComponentMobility::Static);
        Root->RegisterComponent();
        int32 Count=0;
        for (const auto Which:{Source::Hall::Level0,Source::Hall::Tile})
        {
            FHall HallArt{*Actor,*Root,Meshes,Source::Finish(Which),{},{},{},{}};
            const auto Ops=Source::Build(Which);
            auto BodyShapes=Source::Physical(Which);
            for (const auto& B:BodyShapes) AttachBody(*Actor,*Root,B);
            Count+=int32(BodyShapes.size());
            for (const auto& Op:Ops) std::visit(HallArt,Op);
            for (const auto& Part:Source::LowerRoomAndHeld(Which))
                if (Part.visible) HallArt.Paint.Box(Part.shape,Part.finish);
            HallArt.FinishRails();
            HallArt.Paint.Publish(*Actor,*Root,Palette,Which==Source::Hall::Tile?TEXT("OriginalTileHall"):TEXT("OriginalLevel0Hall"));
        }
        UE_LOG(LogTemp,Display,TEXT("KIT mounted both authored dry Module Row halls with %d physical pieces."),Count);
        return true;
    }

    void FScene::Reset()
    {
        if (auto* Actor=Owner.Get()) Actor->Destroy();
        Owner.Reset();
    }
}