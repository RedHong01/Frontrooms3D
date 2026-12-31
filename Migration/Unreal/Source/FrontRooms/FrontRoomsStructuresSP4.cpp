#include "FrontRoomsStructuresSP4.h"
#include "FrontRoomsGlassPane.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsTracedLight.h"
#include "FrontRoomsStructuresSP4BladeField.h"
#include "FrontRoomsStructuresSP4LaylightArt.h"
#include "FrontRoomsStructuresSP4LaylightLighting.h"
#include "FrontRoomsStructuresSP4PitCubicles.h"
#include "FrontRoomsStructuresWellRelayWitness.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/DynamicMeshComponent.h"

#include "../../../UnrealCore/FrontRoomsStructuresSP4StairPlate.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP4FullPlate.hpp"
#include "Algo/Reverse.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3LightingPolicy.hpp"
#include "CompGeom/PolygonTriangulation.h"
#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/Paths.h"

namespace FrontRoomsStructuresSP4
{
    namespace Source = frontrooms::structures::sp4;
    namespace Policy = frontrooms::migration::structures_sp3::lighting;
    using UE::Geometry::FDynamicMesh3;
    using UE::Geometry::FIndex3i;

    namespace
    {
        using FrontRoomsPhotometry::CandelaPerUnityIntensity;
        constexpr TCHAR MaterialRoot[] = TEXT("/Game/FrontRooms/UnityImported/Materials/");
        constexpr TCHAR KitRoot[] = TEXT("/Game/FrontRooms/UnityImported/Props/");
        enum EFinish : int32 { Wall, Carpet, Ceiling, Slab, Nosing, Painted, Glass, Putty, Stainless, Trim, Rubber, Aluminium, Lens, FinishCount };
        const TCHAR* const MaterialNames[] =
        {
            TEXT("M_Office_Wall"), TEXT("M_Office_Carpet"), TEXT("M_Office_Ceiling"), TEXT("M_Stair_Slab"),
            TEXT("M_Stair_Band"), TEXT("M_Painted_Metal"), TEXT("M_Glass_Window"), TEXT("M_Prop_SteelPutty"),
            TEXT("M_Prop_StainlessSatin"), TEXT("M_Prop_StructTrim"), TEXT("M_Prop_Rubber"), TEXT("M_Trans_AluminiumSatin")
        };

        FVector ToUnreal(Source::V V) { return FVector(V.z,V.x,V.y)*100.; }

        struct FStorefrontTodayFace
        {
            Source::V Points[4];
            Source::V Normal;
            FVector2f UV[4];
            EFinish Finish;
        };
#include "FrontRoomsStructuresSP4StorefrontToday.inl"
        FVector BoxSize(Source::V V) { return FVector(V.z,V.x,V.y)*100.; }
        FQuat Orientation(const Source::AxisBox& Box)
        {
            return FRotationMatrix::MakeFromXZ(ToUnreal(Box.forward),ToUnreal(Box.up)).ToQuat();
        }

        template<class Asset>
        Asset* ReadAsset(const TCHAR* Path, const FString& Name)
        {
            return LoadObject<Asset>(nullptr, *(FString(Path)+Name+TEXT(".")+FPaths::GetCleanFilename(Name)));
        }

        TArray<FVector2d> Section(Source::SweepSection Kind)
        {
            // The authored sections from FrontRoomsStructureProfiles, expressed in cm.
            if (Kind==Source::SweepSection::AbrasiveNosing)
                return {{0.,-2.2},{.15,-2.2},{.15,-.2},{-.1,.15},{-7.4,.15},{-7.6,0.}};
            if (Kind==Source::SweepSection::GlassShoe)
                return {{-3.2,0.},{3.2,0.},{3.2,10.2},{2.9,10.5},{1.5,10.5},{1.2,10.2},
                    {1.2,2.5},{-1.2,2.5},{-1.2,10.2},{-1.5,10.5},{-2.9,10.5},{-3.2,10.2}};
            TArray<FVector2d> Cap{{-2.5,0.},{-.8,0.},{-.8,2.},{.8,2.},{.8,0.},{2.5,0.}};
            for (int32 Edge=0;Edge<=12;++Edge)
            {
                const double Angle=PI*Edge/12.;
                Cap.Emplace(2.5*FMath::Cos(Angle),1.3+2.5*FMath::Sin(Angle));
            }
            return Cap;
        }

        void WriteLens(UInstancedStaticMeshComponent& Batch,int32 Index,float Level)
        {
            const FLinearColor Office(1.9888183f,2.121406f,2.209798f);
            const auto Color=FrontRoomsLampLens::LinearPropertyBlockEmission(Office*((1.8f/2.2f)*Level));
            const float Channels[]{Color.R,Color.G,Color.B};
            Batch.SetCustomData(Index,MakeArrayView(Channels));
        }
    }

    class FLighting
    {
        struct FBound
        {
            Policy::Fixture PolicyState;
            TWeakObjectPtr<USpotLightComponent> Light;
            TWeakObjectPtr<UInstancedStaticMeshComponent> LensBatch;
            int32 LensIndex=INDEX_NONE;
            float Peak=0.f;
        };
        TArray<FBound> Lamps;
        Policy::Clock Clock;
        int32 NextOrdinal;
        bool bInitial=true;
        bool bPreviousCurrent=false;
        bool bPreviousForced=false;

    public:
        explicit FLighting(int32 FirstOrdinal) : NextOrdinal(FirstOrdinal) {}

        void Add(USpotLightComponent& Light,Source::V SourceEmitter,bool bView,
            UInstancedStaticMeshComponent* LensBatch=nullptr,int32 LensIndex=INDEX_NONE)
        {
            auto& Entry=Lamps.AddDefaulted_GetRef();
            Entry.Light=&Light;
            Entry.LensBatch=LensBatch;
            Entry.LensIndex=LensIndex;
            Entry.Peak=Light.Intensity;
            SourceEmitter=SourceEmitter+Source::Site;
            Entry.PolicyState.mode=Policy::Roll({SourceEmitter.x,SourceEmitter.y,SourceEmitter.z},!LensBatch,4);
            Entry.PolicyState.ordinal=NextOrdinal++;
            Entry.PolicyState.spec.view=bView;
            Entry.PolicyState.spec.hasLens=LensBatch!=nullptr;
            if (LensBatch) WriteLens(*LensBatch,LensIndex,1.f);
        }

        void Tick(float Delta,FVector Eye,bool bCurrent,bool bForced,bool bReduceFlashing,bool bGameModes)
        {
            const bool bBudget=Clock.BudgetDue(Delta,bInitial || bCurrent!=bPreviousCurrent || bForced!=bPreviousForced);
            const bool bTraced=FrontRoomsTracedLight::IsLive();
            bInitial=false;
            bPreviousCurrent=bCurrent;
            bPreviousForced=bForced;
            for (auto& Entry:Lamps)
            {
                auto* Light=Entry.Light.Get();
                if (!Light) continue;
                auto& State=Entry.PolicyState;
                if (bBudget)
                    State.RefreshBudget(FrontRoomsPanelLight::FadeDistance(float(FVector::Distance(Eye,Light->GetComponentLocation())*.01),bTraced),
                        bCurrent,bForced);
                State.TickMode(Delta,bCurrent,true,bReduceFlashing,bGameModes);
                const auto& Output=State.output;
                if (Light->IsVisible()!=Output.visible) Light->SetVisibility(Output.visible);
                if (Output.visible && Light->Intensity!=Entry.Peak*Output.direct) Light->SetIntensity(Entry.Peak*Output.direct);
                if (Light->CastShadows!=Output.shadow) Light->SetCastShadows(Output.shadow);
                if (auto* Batch=Entry.LensBatch.Get(); Batch && Output.writeLens)
                    WriteLens(*Batch,Entry.LensIndex,Output.lens);
            }
        }
    };

    namespace
    {
        class FAssembly
        {
            AActor& Owner;
            USceneComponent& Root;
            FScene& Out;
            FDynamicMesh3 Mesh;
            TArray<UMaterialInterface*> Materials;
            TMap<UStaticMesh*,UInstancedStaticMeshComponent*> Batches;
            TArray<FVector> HorizontalGlassEnds;
            TArray<Source::Spot> LandingFixtures;
            TArray<Source::Storefront,TInlineAllocator<3>> BoardroomOpenings;
            UStaticMesh* Housing=nullptr;
            UStaticMesh* TrofferLens=nullptr;
            UMaterialInterface* TrofferLensMaterial=nullptr;
            int32 TrofferLensSlot=INDEX_NONE;
            UStaticMesh* ShoeEnd=nullptr;
            UStaticMesh* ColumnFlange=nullptr;
            UStaticMesh* ColumnSaddle=nullptr;
            UStaticMesh* RailEnd=nullptr;
            UStaticMesh* StorefrontJamb=nullptr;
            UStaticMesh* StorefrontMullion=nullptr;

            template<class T>
            T& AddComponent()
            {
                T* Component=NewObject<T>(&Owner,NAME_None,RF_Transient);
                Owner.AddInstanceComponent(Component);
                Component->SetupAttachment(&Root);
                Component->SetMobility(EComponentMobility::Movable);
                Out.Components.Add(Component);
                return *Component;
            }

            bool ReadAssets()
            {
                for (const TCHAR* Name:MaterialNames)
                {
                    UMaterialInterface* Material=FrontRoomsSurfaceBinding::PrepareForDraw(ReadAsset<UMaterialInterface>(MaterialRoot,Name));
                    if (!Material)
                    {
                        Out.Error=FString::Printf(TEXT("SP4 requires %s"),Name);
                        return false;
                    }
                    Materials.Add(Material);
                }
                auto* Emission=FrontRoomsSurfaceBinding::PrepareForDraw(
                    LoadObject<UMaterialInterface>(nullptr,FrontRoomsDoorLeakMaterial::ObjectPath));
                if (!Emission)
                {
                    Out.Error=TEXT("SP4 requires the shared editable unlit HDR color graph.");
                    return false;
                }
                auto* LandingLens=UMaterialInstanceDynamic::Create(Emission,&Owner);
                LandingLens->SetVectorParameterValue(FName(FrontRoomsDoorLeakMaterial::ColorParameter),
                    FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.5f,1.5f,1.5f)));
                Materials.Add(LandingLens);
                Housing=ReadAsset<UStaticMesh>(KitRoot,TEXT("Troffer/Models/Troffer_L03/Troffer_L03_Housing_L0"));
                TrofferLens=ReadAsset<UStaticMesh>(KitRoot,TEXT("Troffer/Models/Troffer_L03/Troffer_L03_Lens"));
                TrofferLensMaterial=FrontRoomsSurfaceBinding::PrepareForDraw(
                    ReadAsset<UMaterialInterface>(MaterialRoot,TEXT("M_Troffer_L03_Lens")));
                ShoeEnd=ReadAsset<UStaticMesh>(KitRoot,TEXT("Kit_GlassShoe_EndCap/Kit_GlassShoe_EndCap_Kit_GlassShoe_EndCap_LOD0"));
                ColumnFlange=ReadAsset<UStaticMesh>(KitRoot,TEXT("Kit_RailPost_BaseFlange_Putty/Kit_RailPost_BaseFlange_Putty_Kit_RailPost_BaseFlange_LOD0"));
                ColumnSaddle=ReadAsset<UStaticMesh>(KitRoot,TEXT("Kit_RailBracket_PostTop_Putty/Kit_RailBracket_PostTop_Putty_Kit_RailBracket_PostTop_LOD0"));
                RailEnd=ReadAsset<UStaticMesh>(KitRoot,TEXT("Kit_RailEnd_Cap_Putty/Kit_RailEnd_Cap_Putty_Kit_RailEnd_Cap_LOD0"));
                if (TrofferLens)
                {
                    const auto& Slots=TrofferLens->GetStaticMaterials();
                    TrofferLensSlot=Slots.IndexOfByPredicate([](const FStaticMaterial& Slot)
                    {
                        return Slot.MaterialSlotName.ToString().Contains(TEXT("Lens")) ||
                            Slot.ImportedMaterialSlotName.ToString().Contains(TEXT("Lens"));
                    });
                    if (TrofferLensSlot==INDEX_NONE && Slots.Num()==1) TrofferLensSlot=0;
                }
                if (!Housing || !TrofferLens || !TrofferLensMaterial || TrofferLensSlot==INDEX_NONE ||
                    !ShoeEnd || !ColumnFlange || !ColumnSaddle || !RailEnd)
                {
                    Out.Error=TEXT("SP4 requires the shared L03 body/lens and original putty guard fittings.");
                    return false;
                }
                return true;
            }

            void BeginRenderBatch()
            {
                Mesh=FDynamicMesh3();
                Mesh.EnableAttributes();
                Mesh.Attributes()->EnableMaterialID();
            }

            UDynamicMeshComponent* FinishRenderBatch(bool bLumen=true,bool bVisible=true)
            {
                if (!Mesh.TriangleCount()) return nullptr;
                auto& Draw=AddComponent<UDynamicMeshComponent>();
                Draw.ConfigureMaterialSet(Materials);
                FrontRoomsGlassPane::Frame(Mesh,Glass);
                Draw.SetMesh(MoveTemp(Mesh));
                Draw.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Draw.SetCanEverAffectNavigation(false);
                Draw.SetAffectDynamicIndirectLighting(bLumen);
                Draw.SetCastShadow(bLumen);
                Draw.SetVisibleInRayTracing(bLumen);
                Draw.SetVisibility(bVisible);
                Draw.RegisterComponent();
                return &Draw;
            }

            // Rooms go out in pieces that Lumen can light. Small parts that are swapped as one stay one component.
            void FinishShellBatch()
            {
                FrontRoomsGlassPane::Frame(Mesh,Glass);
                for (auto* Piece:FrontRoomsLumenShell::Mount(Root,Mesh,Materials)) Out.Components.Add(Piece);
            }

            void Face(TConstArrayView<FVector> Points,FVector Normal,EFinish Material,
                TConstArrayView<FVector2f> UVs={})
            {
                if (Points.Num()<3 || Normal.IsNearlyZero()) return;
                const FVector Cross=FVector::CrossProduct(Points[1]-Points[0],Points[2]-Points[0]);
                if (Cross.IsNearlyZero()) return;
                const bool bReverse=FVector::DotProduct(Cross,Normal)<0.;
                TArray<int32,TInlineAllocator<4>> Vertices,UvIndices,NormalIndices;
                auto& Attributes=*Mesh.Attributes();
                const FVector SourceOrigin=ToUnreal(Source::Site);
                for (int32 I=0;I<Points.Num();++I)
                {
                    const FVector Position=Points[I]+SourceOrigin;
                    const FVector Axis=Normal.GetAbs();
                    FVector2f UV;
                    if (UVs.IsValidIndex(I)) UV=UVs[I];
                    else if (Axis.Z>=Axis.X && Axis.Z>=Axis.Y) UV=FVector2f(Position.Y/100.,Position.X/100.);
                    else if (Axis.X>=Axis.Y) UV=FVector2f(Position.Y/100.,Position.Z/100.);
                    else UV=FVector2f(Position.X/100.,Position.Z/100.);
                    Vertices.Add(Mesh.AppendVertex(Points[I]));
                    UvIndices.Add(Attributes.PrimaryUV()->AppendElement(UV));
                    NormalIndices.Add(Attributes.PrimaryNormals()->AppendElement(FVector3f(Normal)));
                }
                for (int32 I=1;I<Points.Num()-1;++I)
                {
                    const int32 B=bReverse?I:I+1,C=bReverse?I+1:I;
                    const int32 Triangle=Mesh.AppendTriangle(Vertices[0],Vertices[B],Vertices[C]);
                    Attributes.GetMaterialID()->SetScalarValue(Triangle,Material);
                    Attributes.PrimaryUV()->SetTriangle(Triangle,FIndex3i(UvIndices[0],UvIndices[B],UvIndices[C]));
                    Attributes.PrimaryNormals()->SetTriangle(Triangle,FIndex3i(NormalIndices[0],NormalIndices[B],NormalIndices[C]));
                }
            }

            void Quad(const FVector (&Points)[4],FVector Normal,EFinish Material)
            {
                Face(MakeArrayView(Points),Normal,Material);
            }

            void RenderBox(FVector Lo,FVector Hi,EFinish Finish,const FTransform& Pose=FTransform::Identity)
            {
                const auto Corner=[&](double X,double Y,double Z){return Pose.TransformPosition(FVector(X,Y,Z));};
                const FVector P000=Corner(Lo.X,Lo.Y,Lo.Z),P001=Corner(Lo.X,Lo.Y,Hi.Z);
                const FVector P010=Corner(Lo.X,Hi.Y,Lo.Z),P011=Corner(Lo.X,Hi.Y,Hi.Z);
                const FVector P100=Corner(Hi.X,Lo.Y,Lo.Z),P101=Corner(Hi.X,Lo.Y,Hi.Z);
                const FVector P110=Corner(Hi.X,Hi.Y,Lo.Z),P111=Corner(Hi.X,Hi.Y,Hi.Z);
                const auto Direction=[&](FVector Local){return Pose.TransformVectorNoScale(Local);};
                Quad({P000,P010,P011,P001},Direction(-FVector::ForwardVector),Finish);
                Quad({P100,P101,P111,P110},Direction(FVector::ForwardVector),Finish);
                Quad({P000,P001,P101,P100},Direction(-FVector::RightVector),Finish);
                Quad({P010,P110,P111,P011},Direction(FVector::RightVector),Finish);
                Quad({P000,P100,P110,P010},Direction(FVector::DownVector),Finish);
                Quad({P001,P011,P111,P101},Direction(FVector::UpVector),Finish);
            }

            void RenderBox(const Source::AxisBox& Box,EFinish Finish)
            {
                const FVector Half=BoxSize(Box.size)*.5;
                RenderBox(-Half,Half,Finish,FTransform(Orientation(Box),ToUnreal(Box.center)));
            }

            UBoxComponent& Collide(FVector Center,FVector Size,FQuat Rotation=FQuat::Identity)
            {
                auto& Item=AddComponent<UBoxComponent>();
                Item.InitBoxExtent(Size*.5);
                Item.SetRelativeTransform(FTransform(Rotation,Center));
                Item.SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
                Item.SetCanEverAffectNavigation(false);
                Item.RegisterComponent();
                ++Out.BoxColliders;
                return Item;
            }

            UBoxComponent& Collide(const Source::AxisBox& Box)
            {
                return Collide(ToUnreal(Box.center),BoxSize(Box.size),Orientation(Box));
            }

            void SweepProfile(FVector A,FVector B,TConstArrayView<FVector2d> CrossSection,EFinish Finish,
                bool bClosed,bool bCap,bool bPlumb,double V0,double V1)
            {
                const FVector Direction=(B-A).GetSafeNormal();
                if (Direction.IsNearlyZero()) return;
                const FVector Reference=FMath::Abs(Direction.Z)>.95?FVector::ForwardVector:FVector::UpVector;
                const FVector Lateral=FVector::CrossProduct(Reference,Direction).GetSafeNormal();
                const FVector Vertical=bPlumb?FVector::UpVector:FVector::CrossProduct(Direction,Lateral);
                const auto Vertex=[&](FVector Point,const FVector2d& P){return Point+Lateral*P.X+Vertical*P.Y;};
                const double Run=(B-A).Size(), FirstU=FVector::DotProduct(A+ToUnreal(Source::Site),Direction)/100.;
                const int32 Segments=CrossSection.Num()-(bClosed?0:1);
                double Total=0.,Length=0.;
                for (int32 I=0;I<Segments;++I)
                    Total+=(CrossSection[(I+1)%CrossSection.Num()]-CrossSection[I]).Size();
                for (int32 I=0;I<Segments;++I)
                {
                    const auto C=CrossSection[I],D=CrossSection[(I+1)%CrossSection.Num()];
                    const auto Edge=D-C;
                    const FVector N=FVector::CrossProduct(Lateral*Edge.X+Vertical*Edge.Y,Direction).GetSafeNormal();
                    const double Next=Length+Edge.Size();
                    const FVector Points[]{Vertex(A,C),Vertex(B,C),Vertex(B,D),Vertex(A,D)};
                    const double VEnd=V1<0.?Total/100.:V1;
                    const double StartV=FMath::Lerp(V0,VEnd,Length/Total), EndV=FMath::Lerp(V0,VEnd,Next/Total);
                    const FVector2f Uv[]{FVector2f(FirstU,StartV),FVector2f(FirstU+Run/100.,StartV),
                        FVector2f(FirstU+Run/100.,EndV),FVector2f(FirstU,EndV)};
                    Face(Points,N,Finish,Uv);
                    Length=Next;
                }
                if (!bClosed || !bCap) return;
                TArray<FIndex3i> Triangles;
                PolygonTriangulation::TriangulateSimplePolygon(TArray<FVector2d>(CrossSection),Triangles,false);
                for (const auto& Triangle:Triangles)
                {
                    const FVector2d V0p=CrossSection[Triangle.A],V1p=CrossSection[Triangle.B],V2p=CrossSection[Triangle.C];
                    const FVector2f Uv[]{FVector2f(V0p*.01),FVector2f(V1p*.01),FVector2f(V2p*.01)};
                    const FVector Front[]{Vertex(A,V0p),Vertex(A,V1p),Vertex(A,V2p)};
                    const FVector Back[]{Vertex(B,V0p),Vertex(B,V1p),Vertex(B,V2p)};
                    Face(Front,-Direction,Finish,Uv);
                    Face(Back,Direction,Finish,Uv);
                }
            }

            void Tube(FVector A,FVector B,double Radius,bool bCap)
            {
                TArray<FVector2d> Circle;
                for (int32 Index=0;Index<24;++Index)
                {
                    const double Angle=2.*PI*Index/24.;
                    Circle.Emplace(Radius*FMath::Cos(Angle),Radius*FMath::Sin(Angle));
                }
                SweepProfile(A,B,Circle,Putty,true,bCap,false,0.,-1.);
            }

            UInstancedStaticMeshComponent& Batch(UStaticMesh& Asset)
            {
                auto*& Part=Batches.FindOrAdd(&Asset);
                if (Part) return *Part;
                Part=&AddComponent<UInstancedStaticMeshComponent>();
                Part->SetStaticMesh(&Asset);
                Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Part->SetCanEverAffectNavigation(false);
                if (&Asset==TrofferLens)
                {
                    Part->SetNumCustomDataFloats(FrontRoomsLampLens::ColorChannels);
                    Part->SetMaterial(TrofferLensSlot,TrofferLensMaterial);
                }
                if (&Asset==TrofferLens || &Asset==Housing) Part->SetCastShadow(false);
                Part->RegisterComponent();
                return *Part;
            }

            void Fitting(UStaticMesh& Asset,FVector Position,FVector Along)
            {
                Batch(Asset).AddInstance(FTransform(Along.Rotation(),Position));
            }

            UFrontRoomsPanelLightComponent& Spot(Source::V Emitter,float Intensity,float Range,float Inner,float Outer,
                FLinearColor AuthoredColor)
            {
                auto& Light=AddComponent<UFrontRoomsPanelLightComponent>();
                Light.SetRelativeLocation(ToUnreal(Emitter));
                Light.SetRelativeRotation(FVector::DownVector.Rotation());
                Light.SetInnerConeAngle(Inner*.5f);
                Light.SetOuterConeAngle(Outer*.5f);
                Light.SetAttenuationRadius(Range*100.f);
                Light.SetIntensityUnits(ELightUnits::Candelas);
                Light.SetIntensity(Intensity*CandelaPerUnityIntensity);
                Light.SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(AuthoredColor));
                Light.SetCastShadows(false);
                Light.RegisterComponent();
                return Light;
            }

            void HorizontalGlass(FVector A,FVector B)
            {
                const FVector Tangent=(B-A).GetSafeNormal2D();
                const FVector OriginalA=A,OriginalB=B;
                for (const FVector& End:HorizontalGlassEnds)
                {
                    if (End.Z>=A.Z-.1) continue;
                    if (FVector::Dist2D(End,A)<.1) A+=Tangent*4.5;
                    else if (FVector::Dist2D(End,B)<.1) B-=Tangent*4.5;
                }
                HorizontalGlassEnds.Add(OriginalA);
                HorizontalGlassEnds.Add(OriginalB);
                const auto V=[&](FVector P){return Source::V{float(P.Y/100.),float(P.Z/100.),float(P.X/100.)};};
                (*this)(Source::Sweep{V(A),V(B),Source::SweepSection::GlassShoe});
                constexpr double Cap=103.2;
                (*this)(Source::Sweep{V(A+FVector(0.,0.,Cap)),V(B+FVector(0.,0.,Cap)),Source::SweepSection::GlassCap});
                for (double Side : {-1.,1.})
                {
                    const double X0=Side>0.? .6 : -1.2,X1=Side>0.? 1.2 : -.6;
                    const FVector2d Gasket[]{{X0,9.5},{X1,9.5},{X1,10.3},{X0,10.3}};
                    SweepProfile(A,B,Gasket,Rubber,true,true,true,0.,-1.);
                }
                const double Run=(B-A).Size();
                const int32 Count=FMath::Max(1,FMath::CeilToInt(Run/152.));
                const double Length=(Run-(Count-1)*.6)/Count;
                for (int32 Index=0;Index<Count;++Index)
                {
                    const FVector P=A+Tangent*(Index*(Length+.6))+FVector(0.,0.,2.5);
                    (*this)(Source::Pane{V(P),V(P+Tangent*Length),1.025f,.012f,float(A.Z/100.),.15f,.08f});
                }
                Fitting(*ShoeEnd,A,-Tangent);
                Fitting(*ShoeEnd,B,Tangent);
            }

            void RailGuard(FVector A,FVector B)
            {
                constexpr double PostRadius=2.11, BottomPipe=1.67, Bar=1.27, Gap=15.24;
                const FVector Tangent=(B-A).GetSafeNormal2D();
                const double Run=FVector::Distance(A,B);
                const int32 Bays=FMath::Max(1,FMath::CeilToInt(Run/120.));
                const double Bay=Run/Bays,Clear=Bay-2.*PostRadius;
                const int32 Bars=FMath::Max(1,FMath::CeilToInt((Clear-Gap)/(Gap+Bar)));
                const FVector RailHeight(0.,0.,107.-PostRadius);
                const FVector PipeHeight(0.,0.,10.);
                for (int32 Index=0;Index<=Bays;++Index)
                {
                    const FVector Base=A+Tangent*(Index*Bay);
                    const FVector Top=Base+RailHeight-FVector(0.,0.,4.);
                    Tube(Base,Top,PostRadius,false);
                    Fitting(*ColumnFlange,Base,Tangent);
                    Fitting(*ColumnSaddle,Top,Tangent);
                    if (Index==Bays) continue;
                    const double Inset=FMath::Sqrt(FMath::Square(PostRadius)-FMath::Square(BottomPipe))-.05;
                    Tube(Base+PipeHeight+Tangent*Inset,Base+PipeHeight+Tangent*(Bay-Inset),BottomPipe,false);
                    for (int32 BarIndex=0;BarIndex<Bars;++BarIndex)
                    {
                        const FVector At=Base+Tangent*(PostRadius+Clear*(BarIndex+1)/(Bars+1));
                        const FVector Extent(Bar*.5,Bar*.5,0.);
                        RenderBox(At+PipeHeight-Extent,At+RailHeight+Extent,Putty);
                    }
                }
                Tube(A+RailHeight,B+RailHeight,PostRadius,true);
                Fitting(*RailEnd,A+RailHeight,-Tangent);
                Fitting(*RailEnd,B+RailHeight,Tangent);
            }

        public:
            FAssembly(AActor& InOwner,USceneComponent& InRoot,FScene& InOutput)
                : Owner(InOwner),Root(InRoot),Out(InOutput) {}

            bool Build(bool bFullPlate)
            {
                if (!ReadAssets()) return false;
                if (bFullPlate)
                {
                    StorefrontJamb=ReadAsset<UStaticMesh>(KitRoot,TEXT("Kit_StorefrontJamb/Kit_StorefrontJamb_Kit_StorefrontJamb_LOD0"));
                    StorefrontMullion=ReadAsset<UStaticMesh>(KitRoot,TEXT("Kit_StorefrontMullion/Kit_StorefrontMullion_Kit_StorefrontMullion_LOD0"));
                    if (!StorefrontJamb || !StorefrontMullion)
                    {
                        Out.Error=TEXT("SP4 full plate requires both original P17 storefront members.");
                        return false;
                    }
                }
                // Keep separate native mesh cards for the balcony, slot and B3 enclosures.
                BeginRenderBatch();
                if (bFullPlate)
                {
                    Source::FullPlates(*this);
                    FinishShellBatch();
                    BeginRenderBatch();
                    Source::PitAndRaisedWays(*this);
                }
                else
                {
                    Source::AdjoiningPlate(*this);
                    Source::SlotConnections(*this);
                }
                FinishShellBatch();
                BeginRenderBatch();
                Source::Build(Source::Route::Slot,*this);
                FinishShellBatch();
                BeginRenderBatch();
                Source::Build(Source::Route::Core,*this);
                FinishShellBatch();
                BeginRenderBatch();
                for (const Source::Spot& Fixture : LandingFixtures) RenderLandingFixture(Fixture);
                FinishRenderBatch(false);
                if (bFullPlate) BuildBoardroomStorefront();
                return true;
            }

            void operator()(Source::PlateBoundary Stop)
            {
                if (Stop.level==0) return;
                FinishShellBatch();
                BeginRenderBatch();
            }
            void operator()(Source::Shell) {}
            void operator()(Source::PlateCells) {}
            void operator()(Source::PlateCrossing) {}

            void operator()(Source::Box Box)
            {
                const FVector Lo=ToUnreal(Box.lo),Hi=ToUnreal(Box.hi);
                RenderBox(Lo,Hi,static_cast<EFinish>(Box.finish));
                if (Box.solid) Collide((Lo+Hi)*.5,Hi-Lo);
            }

            void operator()(Source::Prism Prism)
            {
                const Source::V Offset=Source::Up*((Prism.bottom+Prism.top)*.5f);
                const auto Box=Source::Between(Prism.a+Offset,Prism.b+Offset,Prism.thickness,Prism.top-Prism.bottom);
                RenderBox(Box,static_cast<EFinish>(Prism.finish));
                if (Prism.solid) Collide(Box);
            }

            void operator()(Source::BevelBox Box) { RenderBox(Box.pose,static_cast<EFinish>(Box.finish)); }

            void operator()(Source::Wall StructureWall)
            {
                Source::RectangularWallCollision(StructureWall,[&](Source::AxisBox Piece)
                {
                    RenderBox(Piece,Wall);
                    Collide(Piece);
                });
            }

            void operator()(Source::Flight Flight)
            {
                Source::FlightVisuals(Flight,Source::Profile::New,*this);
                Collide(Source::FlightCollider(Flight));
                ++Out.RampColliders;
            }

            void operator()(Source::Step Step)
            {
                const Source::Flight Flight=Step.AsFlight();
                Source::FlightVisuals(Flight,Source::Profile::New,[&](auto Item)
                {
                    if constexpr (std::is_same_v<decltype(Item),Source::Prism>)
                        Item.finish=Source::Finish::Carpet;
                    (*this)(Item);
                });
                Collide(Source::FlightCollider(Flight));
                ++Out.RampColliders;
            }

            void operator()(Source::Ramp Ramp)
            {
                const auto Pose=Source::RampBox(Ramp);
                RenderBox(Pose,static_cast<EFinish>(Ramp.finish));
                Collide(Pose);
                ++Out.RampColliders;
            }

            void operator()(Source::Ledge Ledge)
            {
                const FVector Lo=ToUnreal(Ledge.lo), Hi=ToUnreal(Ledge.hi);
                Collide((Lo+Hi)*.5,Hi-Lo);
                const FVector Pile(0.,0.,1.2);
                if (Hi.Z-Lo.Z>3.2)
                {
                    RenderBox(Lo,Hi-Pile,Wall);
                    RenderBox(FVector(Lo.X,Lo.Y,Hi.Z-Pile.Z),Hi,Carpet);
                }
                else RenderBox(Lo,Hi,Wall);
                (*this)(Source::CarpetEdge{Ledge.a+Ledge.intoLow*.1f,Ledge.b+Ledge.intoLow*.1f,
                    Ledge.intoLow,Ledge.hi.y});
            }

            void operator()(Source::CarpetEdge Edge)
            {
                Edge.a.y=Edge.b.y=Edge.floor;
                FVector A=ToUnreal(Edge.a),B=ToUnreal(Edge.b);
                if ((B-A).SizeSquared()<1.) return;
                if (FVector::DotProduct(FVector::CrossProduct(FVector::UpVector,B-A),ToUnreal(Edge.intoLow))<0.)
                    Swap(A,B);
                TArray<FVector2d> Section{{0.,-1.9},{.3,-1.9},{.3,-.1}};
                for (int32 I=1;I<3;++I)
                {
                    const double Angle=PI*.5*I/3.;
                    Section.Emplace(-.1+FMath::Cos(Angle)*.4,-.1+FMath::Sin(Angle)*.4);
                }
                Section.Append({FVector2d(-.1,.3),FVector2d(-3.8,.3),FVector2d(-4.,0.)});
                constexpr int32 Strip=7;
                SweepProfile(A,B,Section,Trim,false,false,true,
                    1.-(Strip+1)/16.+1.5/1024.,1.-Strip/16.-1.5/1024.);
            }

            void operator()(Source::SlabFace FaceSpec)
            {
                const FVector Normal=ToUnreal(FaceSpec.outward).GetSafeNormal();
                const FVector Offset=Normal*.15;
                const auto At=[&](Source::V P,float Height)
                {
                    P.y=Height;
                    return ToUnreal(P)+Offset;
                };
                Quad({At(FaceSpec.a,FaceSpec.bottom),At(FaceSpec.b,FaceSpec.bottom),
                    At(FaceSpec.b,FaceSpec.top),At(FaceSpec.a,FaceSpec.top)},Normal,Slab);
            }

            void operator()(Source::GlassBarrier Barrier)
            {
                const auto Lift=Source::Up*((Barrier.sill+Barrier.head)*.5f);
                Out.StorefrontBarrier=&Collide(
                    Source::Between(Barrier.a+Lift,Barrier.b+Lift,Barrier.depth,Barrier.head-Barrier.sill));
            }

            void StorefrontMember(UStaticMesh& MeshAsset,Source::V At,Source::V Direction,float Up)
            {
                At.y=Up;
                const double Yaw=ToUnreal(Direction).Rotation().Yaw-90.;
                Batch(MeshAsset).AddInstance(FTransform(FRotator(0.,Yaw,0.),ToUnreal(At)));
            }

            void operator()(Source::Storefront Opening)
            {
                BoardroomOpenings.Add(Opening);
            }

            void BuildBoardroomStorefront()
            {
                // Isolate the two appearances so Semicolon never rebuilds the plate or its pane collider.
                BeginRenderBatch();
                const int32 First=Out.Components.Num();
                for (const Source::Storefront& Opening:BoardroomOpenings) RenderStorefront(Opening);
                FinishRenderBatch();
                for (int32 I=First;I<Out.Components.Num();++I)
                    Out.StorefrontKitPresentation.Add(Out.Components[I]);

                BeginRenderBatch();
                for (const auto& Old:StorefrontTodayFaces)
                {
                    const FVector Points[]{ToUnreal(Old.Points[0]),ToUnreal(Old.Points[1]),
                        ToUnreal(Old.Points[2]),ToUnreal(Old.Points[3])};
                    Face(Points,ToUnreal(Old.Normal).GetSafeNormal(),Old.Finish,Old.UV);
                }
                Out.TodayStorefrontPresentation=FinishRenderBatch(true,false);
            }

            void RenderStorefront(const Source::Storefront& Opening)
            {
                constexpr float SfW=.04445f,SfD=.1143f,SfPocket=.008f,SfPocketDepth=.0127f,SfGlass=.00635f;
                const float Run=Source::Length(Opening.b-Opening.a);
                const auto Along=(Opening.b-Opening.a)*(1.f/Run);
                const float Foot=Opening.sill+SfW,Top=Opening.head-SfW,LightWidth=(Run-3.f*SfW)*.5f;
                const auto Lift=[](Source::V Point,float Y){Point.y=Y;return ToUnreal(Point);};
                constexpr double H=100.*SfW,W=50.*SfD,P=100.*SfPocket,Q=100.*SfPocketDepth,E=.06;
                TArray<FVector2d> Channel{{-W,0.},{W,0.},{W,H},{P+E,H},{P,H-E},{P,H-Q},
                    {-P,H-Q},{-P,H-E},{-P-E,H},{-W,H}};
                SweepProfile(Lift(Opening.a,Opening.sill),Lift(Opening.b,Opening.sill),Channel,Aluminium,true,true,true,0.,-1.);
                for (auto& Pnt:Channel) Pnt=FVector2d(-Pnt.X,H-Pnt.Y);
                SweepProfile(Lift(Opening.a,Top),Lift(Opening.b,Top),Channel,Aluminium,true,true,true,0.,-1.);
                StorefrontMember(*StorefrontJamb,Opening.a+Along*(SfW*.5f),Along,Foot);
                StorefrontMember(*StorefrontJamb,Opening.b-Along*(SfW*.5f),Along*-1.f,Foot);
                for (int32 I=0;I<2;++I)
                {
                    const float Start=SfW+I*(LightWidth+SfW);
                    if (I) StorefrontMember(*StorefrontMullion,Opening.a+Along*(Start-SfW*.5f),Along,Foot);
                    auto A=Opening.a+Along*(Start-SfPocketDepth+.0032f);
                    auto B=Opening.a+Along*(Start+LightWidth+SfPocketDepth-.0032f);
                    A.y=B.y=Foot-SfPocketDepth+.0048f;
                    (*this)(Source::Pane{A,B,Top-Foot+2.f*SfPocketDepth-.0080f,SfGlass,Opening.floor,0.f,0.f});
                    const auto G0=Opening.a+Along*Start,G1=Opening.a+Along*(Start+LightWidth);
                    for (double Side : {-1.,1.})
                    {
                        constexpr double Zi=100.*(SfGlass*.5f+.0001f),Zo=100.*(SfPocket-.0002f);
                        TArray<FVector2d> Gasket{{Side*Zi,-1.2},{Side*Zo,-1.2},{Side*Zo,0.}};
                        for (int32 K=1;K<=3;++K)
                        {
                            const double Angle=PI*K/4.;
                            Gasket.Emplace(Side*((Zo+Zi)*.5+(Zo-Zi)*.5*FMath::Cos(Angle)),
                                (Zo-Zi)*.5*.62*FMath::Sin(Angle));
                        }
                        Gasket.Emplace(Side*Zi,0.);
                        if (Side<0.) Algo::Reverse(Gasket);
                        SweepProfile(Lift(G0,Foot),Lift(G1,Foot),Gasket,Rubber,true,true,true,0.,-1.);
                        for (auto& Point:Gasket) Point*=-1.;
                        SweepProfile(Lift(G1,Top),Lift(G0,Top),Gasket,Rubber,true,true,true,0.,-1.);
                    }
                }
            }

            void operator()(Source::Rail Rail)
            {
                Collide(Source::GuardCollider(Rail));
                ++Out.GuardColliders;
                if (Rail.guard==Source::Guard::RakingGlass) Source::RakingGlassVisuals(Rail,*this);
                else if (Rail.guard==Source::Guard::Glass) HorizontalGlass(ToUnreal(Rail.a),ToUnreal(Rail.b));
                else RailGuard(ToUnreal(Rail.a),ToUnreal(Rail.b));
            }

            void operator()(Source::Sweep Sweep)
            {
                const bool bAbrasive=Sweep.section==Source::SweepSection::AbrasiveNosing;
                // Unity Trim sheet rows 1 (ShoeAluminium) and 3 (AbrasiveNosing).
                const int32 Strip=bAbrasive?3:1;
                const double V0=1.-(Strip+1)/16.+1.5/1024., V1=1.-Strip/16.-1.5/1024.;
                SweepProfile(ToUnreal(Sweep.a),ToUnreal(Sweep.b),Section(Sweep.section),Trim,
                    !bAbrasive,!bAbrasive,true,V0,V1);
            }

            void operator()(Source::Pane Pane)
            {
                const FVector A=ToUnreal(Pane.a), B=ToUnreal(Pane.b);
                const FVector Side=FVector::CrossProduct(FVector::UpVector,(B-A).GetSafeNormal2D());
                const FVector Off=Side*(Pane.depth*50.), Top(0.,0.,Pane.height*100.);
                Quad({A+Off,B+Off,B+Off+Top,A+Off+Top},Side,Glass);
                Quad({A-Off,B-Off,B-Off+Top,A-Off+Top},-Side,Glass);
                Quad({A-Off,A+Off,A+Off+Top,A-Off+Top},(A-B).GetSafeNormal2D(),Glass);
                Quad({B-Off,B+Off,B+Off+Top,B-Off+Top},(B-A).GetSafeNormal2D(),Glass);
                Quad({A-Off,B-Off,B+Off,A+Off},FVector::DownVector,Glass);
                Quad({A-Off+Top,B-Off+Top,B+Off+Top,A+Off+Top},FVector::UpVector,Glass);
            }

            void RenderLandingFixture(Source::Spot SourceSpot)
            {
                const FVector Mount=ToUnreal(SourceSpot.position);
                const double X=SourceSpot.fixture.y*50.,Y=SourceSpot.fixture.x*50.;
                RenderBox(Mount-FVector(X,Y,0.),Mount+FVector(X,Y,SourceSpot.fixture.z*100.),Painted);
                const FVector Center=Mount+FVector(0.,0.,-.2);
                const FVector LensX(X*.80,0.,0.),LensY(0.,Y*.86,0.);
                Quad({Center-LensX-LensY,Center+LensX-LensY,Center+LensX+LensY,Center-LensX+LensY},FVector::DownVector,Lens);
            }

            void operator()(Source::Spot SourceSpot)
            {
                LandingFixtures.Add(SourceSpot);
                const Source::V Position=SourceSpot.position-Source::Up*.05f;
                auto& Light=Spot(Position,SourceSpot.intensity,SourceSpot.range,SourceSpot.inner,SourceSpot.outer,
                    FLinearColor(.96f,.97f,1.f));
                Light.SetLens(SourceSpot.fixture.x*86.,SourceSpot.fixture.y*80.);
                Out.Lighting->Add(Light,Position,SourceSpot.view);
                ++Out.LandingSpots;
            }

            void operator()(Source::Troffer SourceTroffer)
            {
                const FVector Mount=ToUnreal(SourceTroffer.position);
                const FVector Hang=Mount-FVector(0.,0.,TrofferLens->GetBoundingBox().Max.Z+.1);
                Fitting(*Housing,Hang,FVector::ForwardVector);
                auto& Lenses=Batch(*TrofferLens);
                const int32 Index=Lenses.AddInstance(FTransform(Hang));
                const Source::V Position=SourceTroffer.position-Source::Up*.06f;
                auto& Light=Spot(Position,6.f*SourceTroffer.scale,SourceTroffer.range,96.f,162.f,FLinearColor(.90f,.96f,1.f));
                Light.SetLens(TrofferLens->GetBoundingBox().ShiftBy(Hang));
                Out.Lighting->Add(Light,Position,SourceTroffer.view,&Lenses,Index);
                ++Out.Troffers;
            }
        };
    }

    void FScene::Reset(AActor& Owner)
    {
        if (LaylightLighting) LaylightLighting->Reset();
        for (auto& Entry:Components)
            if (auto* Component=Entry.Get())
            {
                Owner.RemoveInstanceComponent(Component);
                Component->DestroyComponent();
            }
        *this=FScene();
    }

    void FScene::SetAssetsToday(bool bToday)
    {
        Blades.SetAssetsToday(bToday);
        SetPanelAssetsToday(TodayCubiclePresentation.Get(),CubicleKitPresentation,bToday);
        SetPanelAssetsToday(TodayStorefrontPresentation.Get(),StorefrontKitPresentation,bToday);
    }

    void FScene::Tick(float DeltaSeconds,FVector ViewEye,bool bCurrent,bool bForceCapture,bool bReduceFlashing,bool bGameLampModes)
    {
        if (LaylightLighting) LaylightLighting->Tick(DeltaSeconds,bCurrent,bForceCapture,bReduceFlashing,bGameLampModes);
        if (Lighting) Lighting->Tick(DeltaSeconds,ViewEye,bCurrent,bForceCapture,bReduceFlashing,bGameLampModes);
    }

    static bool BuildScene(AActor& Owner,USceneComponent& Root,FScene& Scene,int32 FirstShadowOrdinal,bool bFullPlate)
    {
        Scene.Reset(Owner);
        Scene.Lighting=MakeShared<FLighting>(FirstShadowOrdinal);
        if (FAssembly(Owner,Root,Scene).Build(bFullPlate)) return true;
        const FString Error=Scene.Error;
        Scene.Reset(Owner);
        Scene.Error=Error;
        return false;
    }
    bool Build(AActor& Owner,USceneComponent& Root,FScene& Scene,int32 FirstShadowOrdinal)
    {
        return BuildScene(Owner,Root,Scene,FirstShadowOrdinal,false);
    }
    bool BuildFullPlate(AActor& Owner,USceneComponent& Root,FScene& Scene,int32 FirstShadowOrdinal)
    {
        if(!BuildScene(Owner,Root,Scene,FirstShadowOrdinal,true))return false;
        FrontRoomsStructuresSP4LaylightArt::FParts Laylight;
        auto& Blades=Scene.Blades;
        if(!FrontRoomsStructuresSP4LaylightArt::Build(Owner,Root,Laylight))
        {
            Scene.Reset(Owner);
            Scene.Error=Laylight.Error;
            return false;
        }
        if(auto* Cover=Laylight.Canopy.Get())Scene.Components.Add(Cover);
        for(const auto& Batch:Laylight.BaysByVariant)
            if(auto* Shape=Batch.Get())Scene.Components.Add(Shape);
        if(!MountBladeField(Owner,Root,Blades) || !MountBladeToday(Owner,Root,Blades))
        {
            const FString Error=Blades.Error;
            Blades.Reset(Owner);
            Scene.Reset(Owner);
            Scene.Error=Error;
            return false;
        }
        Scene.Components.Append(Blades.Parts);
        namespace Office=FrontRoomsStructuresSP4PitCubicles;
        const auto MountCubicles=[&](auto Build)
        {
            Office::FParts Cubicles;
            if (!Build(Owner,Root,Cubicles))
            {
                const FString Error=Cubicles.Error;
                Cubicles.Reset(Owner);
                Scene.Reset(Owner);
                Scene.Error=Error;
                return false;
            }
            for (const auto& Batch:Cubicles.Batches)
                if (auto* Shape=Batch.Get()) Scene.Components.Add(Shape);
            for (const auto& Body:Cubicles.Bodies)
                if (auto* Shape=Body.Get()) Scene.Components.Add(Shape);
            Scene.CubicleKitPresentation.Append(Cubicles.NewOnlyBatches);
            return true;
        };
        if (!MountCubicles(Office::Build) || !MountCubicles(Office::BuildRaised) || !MountCubicles(Office::BuildPanelRows)) return false;
        FString CubicleError;
        auto* TodayCubicles=MountCubicleToday(Owner,Root,CubicleError);
        if (!TodayCubicles)
        {
            Scene.Reset(Owner);
            Scene.Error=MoveTemp(CubicleError);
            return false;
        }
        Scene.Components.Add(TodayCubicles);
        Scene.TodayCubiclePresentation=TodayCubicles;
        FrontRoomsStructuresWellRelayWitness::FParts Witness;
        const FVector Feet=ToUnreal({10.05f,-1.2f,8.15f});
        const FVector FacingPoint=ToUnreal({4.5f,0.f,2.2f});
        if (!FrontRoomsStructuresWellRelayWitness::BuildStandIn(Owner,Root,Feet,FacingPoint,Witness))
        {
            Scene.Reset(Owner);
            Scene.Error=Witness.Error;
            return false;
        }
        Scene.Components.Add(Witness.Draw.Get());
        Scene.Components.Add(Witness.Body.Get());
        Scene.Components.Add(Witness.Head.Get());
        Scene.LaylightLighting=MakeShared<FrontRoomsStructuresSP4LaylightLighting::FState>();
        if (!Scene.LaylightLighting->Build(Owner,Root,Laylight))
        {
            const FString Error=Scene.LaylightLighting->GetError();
            Scene.Reset(Owner);
            Scene.Error=Error;
            return false;
        }
        return true;
    }
}

