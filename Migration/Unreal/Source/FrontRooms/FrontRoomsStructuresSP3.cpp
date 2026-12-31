#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsGlassPane.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsStructuresSP3Field.hpp"
#include "FrontRoomsStructuresSP3Flight.hpp"
#include "FrontRoomsStructuresSP3Computer.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP3V1V2Fixtures.hpp"
#include "FrontRoomsStructuresSP3SplitL.hpp"
#include "FrontRoomsStructuresSP3Spiral.hpp"
#include "FrontRoomsStructuresSP3Tall.hpp"
#include "FrontRoomsStructuresSP3Lighting.h"
#include "FrontRoomsStructuresSP3EasternBodies.hpp"
#include "FrontRoomsStructuresSP3IslandSweep.hpp"
#include "FrontRoomsStructuresSP3LoungeBodies.hpp"
#include "FrontRoomsStructuresSP3MezzanineBodies.hpp"
#include "FrontRoomsStructuresSP3Materials.h"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsStructuresWellRelayWitness.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "MaterialCachedData.h"
#include "PhysicsEngine/BodySetup.h"
#include "Math/RotationMatrix.h"
#include "Misc/Paths.h"

namespace FrontRoomsStructuresSP3
{
namespace
{
    namespace Source = frontrooms::migration::structures_sp3;
    namespace LightingPolicy = Source::lighting;
    namespace Computer = Source::computer;
    namespace ComputerFurniture = frontrooms::migration::sp3_computer_furnishing;
    namespace V1V2 = frontrooms::migration::sp3_v1_v2;

    FVector FurnitureCentimetres(ComputerFurniture::Vector V) { return FVector(V.north,V.east,V.up)*100.; }
    namespace Split = Source::split_l;
    namespace Spiral = Source::spiral;
    namespace Tall = Source::tall;
    namespace East = Source::east;
    namespace Islands = Source::islands;
    namespace Lounge = Source::lounge;
    namespace Tail = Source::tail;
    using UE::Geometry::FDynamicMesh3;
    using UE::Geometry::FIndex3i;

    constexpr double GuardHeight = 107.;
    constexpr double RailRadius = 2.11;
    constexpr double PipeRadius = 1.67;
    // Neutral receiver calibration shared with the native WallBox lobes on DX12.
    using FrontRoomsPhotometry::CandelaPerUnityIntensity;
    constexpr TCHAR MeshRoot[] = TEXT("/Game/FrontRooms/UnityImported/Props/");
    constexpr TCHAR MaterialRoot[] = TEXT("/Game/FrontRooms/UnityImported/Materials/");

    enum class EFinish : int32 { Carpet, Paper, Ceiling, Concrete, Galvanised, Painted, Rail, Trim, Glass, Rubber, Plenum, LooseTile, RelayWitness, IslandOak, IslandFireproofing };
    const TCHAR* const Finishes[] = { TEXT("M_L0_Carpet"), TEXT("M_L0_Wallpaper"), TEXT("M_L0_Ceiling"), TEXT("M_Stair_Slab"),
        TEXT("M_RunB_GalvSteel"), TEXT("M_Painted_Metal"), TEXT("M_Prop_RailEnamel"), TEXT("M_Prop_StructTrim"),
        TEXT("M_Glass_Window"), TEXT("M_Prop_Rubber"), TEXT("M_Plenum_Dark"), TEXT("M_L0_CeilingTile_Loose") };

    FVector ToUE(Source::Point P) { return FVector(P.z, P.x, P.y); }

    template <class T>
    T* ReadAsset(const TCHAR* Base, const FString& Name)
    {
        return LoadObject<T>(nullptr, *(FString(Base) + Name + TEXT(".") + FPaths::GetCleanFilename(Name)));
    }

    UStaticMesh* FindKit(const TCHAR* Folder, const TCHAR* Asset)
    {
        return ReadAsset<UStaticMesh>(MeshRoot, FString(Folder) + TEXT("/") + Asset);
    }

    class FBuild
    {
        AActor& Owner;
        USceneComponent& Root;
        FPlate& Out;
        FDynamicMesh3 Mesh;
        TMap<UStaticMesh*, UInstancedStaticMeshComponent*> Batches;
        TSet<FIntVector> SharedPosts;
        TMap<FIntVector, int32> RailEndpoints;
        struct FFreeRailEnd { FVector At, Facing; };
        TArray<FFreeRailEnd> JoinedRailEnds;
        TArray<FVector> GlassEnds;
        TArray<UMaterialInterface*> Materials;
        UStaticMesh* TrofferHousing = nullptr;
        UStaticMesh* TrofferLens = nullptr;
        UMaterialInterface* TrofferLensMaterial = nullptr;
        int32 LensSlot = INDEX_NONE;
        UStaticMesh* Flange = nullptr;
        UStaticMesh* Saddle = nullptr;
        UStaticMesh* EndCap = nullptr;
        UStaticMesh* ShoeEnd = nullptr;
        UStaticMesh* CableWhips = nullptr;
        std::array<UStaticMesh*,Tall::Furniture.size()> TallFurniture{};
        UStaticMesh* TallSoil = nullptr;
        UMaterialInterface* TallSoilMaterial = nullptr;
        int32 TallSoilSlot = INDEX_NONE;
        std::array<UStaticMesh*, 6> ComputerFloorMeshes{};
        std::array<UStaticMesh*, ComputerFurniture::Assets.size()> ComputerFurnitureMeshes{};
        std::array<UStaticMesh*,East::Kits.size()> EasternKits{};
        std::array<UStaticMesh*,Lounge::Kits.size()> LoungeKits{};
        std::array<UStaticMesh*,Tail::Kits.size()> MezzanineKits{};

        template<class T> T& Component()
        {
            T* Item = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Item);
            Item->SetupAttachment(&Root);
            Item->SetMobility(EComponentMobility::Movable);
            Out.Components.Add(Item);
            return *Item;
        }

        void Quad(const FVector (&Points)[4], FVector Facing, EFinish Finish, const FVector2f* ExplicitUV = nullptr)
        {
            const FVector Cross = FVector::CrossProduct(Points[1]-Points[0], Points[2]-Points[0]);
            if (Cross.IsNearlyZero()) return;
            const FVector Normal = Facing.IsNearlyZero() ? Cross.GetSafeNormal() : Facing;
            const bool bReverse = FVector::DotProduct(Cross, Normal) < 0.;
            auto& Attributes = *Mesh.Attributes();
            int32 Vertices[4], Normals[4], UVs[4];
            for (int32 Index = 0; Index < 4; ++Index)
            {
                const FVector P = Points[Index];
                const bool bHorizontal = FMath::Abs(Normal.Z) > .5;
                const bool bAlongY = FMath::Abs(Normal.X) > .5;
                const FVector2f UV = ExplicitUV ? ExplicitUV[Index] : bHorizontal ? FVector2f(P.Y/100., P.X/100.)
                    : FVector2f((bAlongY ? P.Y : P.X)/100., P.Z/100.);
                Vertices[Index] = Mesh.AppendVertex(P);
                Normals[Index] = Attributes.PrimaryNormals()->AppendElement(FVector3f(Normal));
                UVs[Index] = Attributes.PrimaryUV()->AppendElement(UV);
            }
            for (int32 Index = 1; Index < 3; ++Index)
            {
                const int32 B = bReverse ? Index : Index + 1;
                const int32 C = bReverse ? Index + 1 : Index;
                const int32 Id = Mesh.AppendTriangle(Vertices[0], Vertices[B], Vertices[C]);
                Attributes.GetMaterialID()->SetScalarValue(Id, static_cast<int32>(Finish));
                Attributes.PrimaryNormals()->SetTriangle(Id, FIndex3i(Normals[0], Normals[B], Normals[C]));
                Attributes.PrimaryUV()->SetTriangle(Id, FIndex3i(UVs[0], UVs[B], UVs[C]));
            }
        }

        void Prism(FVector Start, FVector End, double Bottom, double Top, double Width, EFinish Finish, bool bSolid)
        {
            if (Top <= Bottom || Start.Equals(End)) return;
            const FVector Side = FVector::CrossProduct(FVector::UpVector, (End-Start).GetSafeNormal2D());
            const FVector A = FVector(Start.X, Start.Y, Bottom) - Width*.5*Side;
            const FVector B = FVector(End.X, End.Y, Top) + Width*.5*Side;
            Box(A.ComponentMin(B), A.ComponentMax(B), Finish, bSolid);
        }

        void Box(FVector A, FVector B, EFinish Finish, bool bSolid = true, const FTransform& Transform = FTransform::Identity)
        {
            if (B.X <= A.X || B.Y <= A.Y || B.Z <= A.Z) return;
            const auto Point = [&](double X,double Y,double Z){ return Transform.TransformPosition(FVector(X,Y,Z)); };
            const auto Dir = [&](FVector V){ return Transform.TransformVectorNoScale(V); };
            const FVector P000=Point(A.X,A.Y,A.Z), P001=Point(A.X,A.Y,B.Z), P010=Point(A.X,B.Y,A.Z), P011=Point(A.X,B.Y,B.Z);
            const FVector P100=Point(B.X,A.Y,A.Z), P101=Point(B.X,A.Y,B.Z), P110=Point(B.X,B.Y,A.Z), P111=Point(B.X,B.Y,B.Z);
            Quad({P000,P010,P011,P001}, Dir(-FVector::ForwardVector), Finish);
            Quad({P100,P101,P111,P110}, Dir(FVector::ForwardVector), Finish);
            Quad({P000,P001,P101,P100}, Dir(-FVector::RightVector), Finish);
            Quad({P010,P110,P111,P011}, Dir(FVector::RightVector), Finish);
            Quad({P000,P100,P110,P010}, Dir(FVector::DownVector), Finish);
            Quad({P001,P011,P111,P101}, Dir(FVector::UpVector), Finish);
            if (bSolid) Collision(Transform.TransformPosition((A+B)*.5), B-A, Transform.GetRotation());
        }

        void Box(Source::Box Bounds, EFinish Finish, bool bSolid = true)
        {
            Box(ToUE(Bounds.min), ToUE(Bounds.max), Finish, bSolid);
        }

        UBoxComponent& Collision(FVector Centre, FVector Size, FQuat Rotation = FQuat::Identity, bool bEnabled = true)
        {
            auto& Collider = Component<UBoxComponent>();
            Collider.InitBoxExtent(Size*.5);
            Collider.SetRelativeTransform(FTransform(Rotation, Centre));
            Collider.SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
            Collider.SetCanEverAffectNavigation(false);
            if (!bEnabled) Collider.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Collider.RegisterComponent();
            ++Out.BoxColliders;
            return Collider;
        }

        void Slab(double X0, double Z0, double X1, double Z1, double Y, double Thickness, EFinish Finish, bool bLid = false)
        {
            const double Bottom = bLid ? Y : Y-Thickness;
            Box({{X0, Bottom, Z0}, {X1, Bottom+Thickness, Z1}}, Finish);
        }

        int32 Place(UStaticMesh& MeshAsset, FVector Position, FQuat Rotation = FQuat::Identity)
        {
            auto*& Batch = Batches.FindOrAdd(&MeshAsset);
            if (!Batch)
            {
                Batch = &Component<UInstancedStaticMeshComponent>();
                Batch->SetStaticMesh(&MeshAsset);
                if (&MeshAsset == TrofferLens)
                {
                    Batch->SetNumCustomDataFloats(FrontRoomsLampLens::ColorChannels);
                    Batch->SetMaterial(LensSlot, TrofferLensMaterial);
                }
                if (&MeshAsset==TrofferLens || &MeshAsset==TrofferHousing) Batch->SetCastShadow(false);
                if (&MeshAsset==TallSoil)
                {
                    Batch->SetMaterial(TallSoilSlot,TallSoilMaterial);
                    Batch->SetCastShadow(false);
                    Batch->SetCullDistances(0,FrontRoomsLampSpecialMaterials::TrofferSoilCullCm);
                }
                Batch->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Batch->SetCanEverAffectNavigation(false);
                Batch->RegisterComponent();
            }
            return Batch->AddInstance(FTransform(Rotation, Position));
        }

        UFrontRoomsPanelLightComponent& Spot(FVector Position, FVector Direction, float Intensity, float Range, float Inner, float Outer,
            FLinearColor AuthoredColor)
        {
            auto& Lamp = Component<UFrontRoomsPanelLightComponent>();
            Lamp.SetRelativeLocation(Position);
            Lamp.SetRelativeRotation(Direction.Rotation());
            Lamp.SetInnerConeAngle(Inner);
            Lamp.SetOuterConeAngle(Outer);
            Lamp.SetAttenuationRadius(Range);
            Lamp.SetIntensityUnits(ELightUnits::Candelas);
            Lamp.SetIntensity(CandelaPerUnityIntensity * Intensity);
            Lamp.SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(AuthoredColor));
            Lamp.SetCastShadows(false);
            Lamp.RegisterComponent();
            return Lamp;
        }

        void Troffer(double X, double Y, double Z, float Gain = 1.f, float Range = 1000.f, bool bView = false,
            float Inner = 48.f, float Outer = 81.f)
        {
            const FVector CeilingMount = ToUE({X, Y, Z + Source::TrofferNorthOffset});
            // The source lay-in has no ceiling hole. The shared lens and housing
            // hang from the lens bounding plane, while the emitter stays in place.
            const double Hang = TrofferLens->GetBoundingBox().Max.Z + 0.1;
            const FVector HungMount = CeilingMount - FVector(0, 0, Hang);
            Place(*TrofferHousing, HungMount);
            const int32 Index = Place(*TrofferLens, HungMount);
            const FVector Position = CeilingMount - FVector(0, 0, 6);
            auto& Lamp = Spot(Position, FVector::DownVector, 5.f * Gain, Range, Inner, Outer, FLinearColor(1.f,.96f,.88f));
            Lamp.SetLens(TrofferLens->GetBoundingBox().ShiftBy(HungMount));
            LightingPolicy::Spec Spec;
            Spec.view = bView;
            Out.Lighting->Add(Lamp, Position, Spec, Batches.FindChecked(TrofferLens), Index);
            ++Out.RenderedTroffers;
            ++Out.DirectTroffers;
        }

        bool ReadV4Kits()
        {
            using namespace FrontRoomsLampSpecialMaterials;
            TallSoil=LoadMesh(EPart::TrofferSoil);
            TallSoilMaterial=FrontRoomsSurfaceBinding::PrepareForDraw(LoadMaterial(EPart::TrofferSoil));
            TallSoilSlot=TallSoil?FindSlot(*TallSoil,EPart::TrofferSoil):INDEX_NONE;
            if (!TallSoilMaterial || TallSoilSlot==INDEX_NONE)
            {
                Out.Error=TEXT("SP3 Tall requires the authored L03 desktop soil layer.");
                return false;
            }
            for (std::size_t Index=0;Index<Tall::Furniture.size();++Index)
            {
                const auto& Part=Tall::Furniture[Index];
                const FString Kit=UTF8_TO_TCHAR(Part.kit);
                auto* Asset=FindKit(*Kit,*(Kit+TEXT("_")+Kit+TEXT("_LOD0")));
                if (!Asset || (Part.collides && (!Asset->GetBodySetup() || Asset->GetBodySetup()->AggGeom.BoxElems.IsEmpty())))
                {
                    Out.Error=FString::Printf(TEXT("SP3 Tall imported kit or authored collision missing: %s"),*Kit);
                    return false;
                }
                TallFurniture[Index]=Asset;
            }
            return true;
        }

        void V4()
        {
            for (const auto& Fixture : Tall::Lights())
            {
                if (Fixture.troffer)
                {
                    Troffer(Fixture.mount.x,Fixture.mount.y,Fixture.mount.z-Source::TrofferNorthOffset,
                        Fixture.intensity/5.f,Fixture.range,Fixture.view,Fixture.inner*.5f,Fixture.outer*.5f);
                    Place(*TallSoil,ToUE(Fixture.mount));
                    continue;
                }
                const FVector Position=ToUE(Tall::Emitter(Fixture));
                auto& Lamp=Spot(Position,ToUE(Fixture.direction),Fixture.intensity,Fixture.range,Fixture.inner*.5f,
                    Fixture.outer*.5f,FLinearColor(Fixture.red,Fixture.green,Fixture.blue));
                if (Fixture.noShadow) FrontRoomsPanelLight::StandIn(Lamp); // The source calls these its grid's bounce.
                LightingPolicy::Spec Spec;
                Spec.view=Fixture.view;
                Spec.outside=Fixture.outsideShadowOrder;
                Spec.noShadow=Fixture.noShadow;
                Spec.hasLens=false;
                Out.Lighting->Add(Lamp,Position,Spec);
            }

            for (std::size_t Index=0;Index<Tall::Furniture.size();++Index)
            {
                const auto& Part=Tall::Furniture[Index];
                auto& Prop=Component<UStaticMeshComponent>();
                Prop.SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(TallFurniture[Index]));
                Prop.SetRelativeTransform(FTransform(FRotator(0.,Part.yaw,0.),ToUE(Part.origin)));
                Prop.SetCollisionProfileName(Part.collides?UCollisionProfile::BlockAllDynamic_ProfileName:
                    UCollisionProfile::NoCollision_ProfileName);
                Prop.SetCanEverAffectNavigation(false);
                Prop.RegisterComponent();
            }
        }
        FVector Along(Source::Axis Axis, double Line, double S, double Height = 0.) const
        {
            return Axis == Source::Axis::X ? FVector(S,Line,Height) : FVector(Line,S,Height);
        }

        void Wall(const Source::WallRun& Run)
        {
            const auto WallSection = [&](double From, double To, double Base, double Top)
            {
                Prism(Along(Run.axis, Run.at, From), Along(Run.axis, Run.at, To), Base, Top,
                    Source::WallThickness, EFinish::Paper, true);
            };
            double Cursor = Run.from;
            for (const auto& Opening : Run.openings)
            {
                const double From = Run.from + Opening.from, To = Run.from + Opening.to;
                WallSection(Cursor, From, Run.floor, Run.ceiling);
                WallSection(From, To, Run.floor, Opening.sill);
                WallSection(From, To, Opening.lintel, Run.ceiling);
                Cursor = To;
            }
            WallSection(Cursor, Run.to, Run.floor, Run.ceiling);
        }

        static FIntVector RailKey(FVector Point)
        {
            return FIntVector(FMath::RoundToInt(Point.X*100.), FMath::RoundToInt(Point.Y*100.), FMath::RoundToInt(Point.Z*100.));
        }

        void CircularTube(FVector A, FVector B, double Radius, int32 Sides)
        {
            const FVector Axis = (B-A).GetSafeNormal();
            if (Axis.IsNearlyZero()) return;
            const FVector Ref = FMath::Abs(Axis.Z) > .99 ? FVector::RightVector : FVector::UpVector;
            const FVector Right = FVector::CrossProduct(Ref, Axis).GetSafeNormal();
            const FVector Up = FVector::CrossProduct(Axis, Right);
            const double Full = 2.*UE_DOUBLE_PI;
            for (int32 Index=0; Index<Sides; ++Index)
            {
                const double T = Full*Index/Sides, N = Full*(Index+1)/Sides;
                const FVector P = Right*FMath::Cos(T) + Up*FMath::Sin(T);
                const FVector Q = Right*FMath::Cos(N) + Up*FMath::Sin(N);
                const FVector2f UV[4]{{0.f, float(Radius*T/100.)}, {float((B-A).Length()/100.),float(Radius*T/100.)},
                    {float((B-A).Length()/100.),float(Radius*N/100.)},{0.f,float(Radius*N/100.)}};
                Quad({A+P*Radius,B+P*Radius,B+Q*Radius,A+Q*Radius}, (P+Q).GetSafeNormal(), EFinish::Rail, UV);
            }
        }

        void Fit(UStaticMesh& Asset, FVector Position, FVector UnityX)
        {
            // Unity model +X becomes Unreal +Y. Derive the model's forward +X from that preserved authored axis.
            const FVector Forward = FVector::CrossProduct(UnityX.GetSafeNormal2D(), FVector::UpVector);
            Place(Asset, Position, Forward.Rotation().Quaternion());
        }

        void Rail(FVector A, FVector B, double JoinStart, double JoinEnd, bool bShare)
        {
            const FVector T = (B-A).GetSafeNormal2D();
            if (T.IsNearlyZero()) return;
            const double OriginalLength = (B-A).Length();
            Collision((A+B)*.5 + FVector(0,0,GuardHeight*.5), FVector(OriginalLength,5,GuardHeight), T.Rotation().Quaternion());
            A -= T*JoinStart;
            B += T*JoinEnd;
            const double Length = (B-A).Length();
            const int32 Bays = FMath::Max(1,FMath::CeilToInt(Length/120.));
            const FVector RailHeight(0,0,GuardHeight-RailRadius);
            for (int32 Index=0; Index<=Bays; ++Index)
            {
                const FVector P = FMath::Lerp(A,B,double(Index)/Bays);
                const FIntVector Key = RailKey(P);
                if (bShare && SharedPosts.Contains(Key)) continue;
                if (bShare) SharedPosts.Add(Key);
                const FVector Top = P + RailHeight - FVector(0,0,4);
                CircularTube(P,Top,RailRadius,24);
                Fit(*Flange,P,T);
                Fit(*Saddle,Top,T);
            }
            CircularTube(A+RailHeight,B+RailHeight,RailRadius,24);
            if (bShare)
            {
                ++RailEndpoints.FindOrAdd(RailKey(A+RailHeight));
                ++RailEndpoints.FindOrAdd(RailKey(B+RailHeight));
                JoinedRailEnds.Add({A+RailHeight,-T});
                JoinedRailEnds.Add({B+RailHeight,T});
            }
            else
            {
                Fit(*EndCap,A+RailHeight,-T);
                Fit(*EndCap,B+RailHeight,T);
            }
            const double BayLength = Length/Bays;
            const double Clear = BayLength-2.*RailRadius;
            const int32 Pickets = FMath::Max(1,FMath::CeilToInt((Clear-15.24)/(15.24+1.27)));
            const double Cope = FMath::Sqrt(RailRadius*RailRadius-PipeRadius*PipeRadius)-.05;
            for (int32 Bay=0; Bay<Bays; ++Bay)
            {
                const FVector Start = A + T*(Bay*BayLength);
                CircularTube(Start + T*Cope + FVector(0,0,10), Start + T*(BayLength-Cope) + FVector(0,0,10), PipeRadius,20);
                for (int32 Index=1; Index<=Pickets; ++Index)
                {
                    const FVector P = Start + T*(RailRadius + Clear*Index/(Pickets+1));
                    Box(P+FVector(-.635,-.635,10),P+FVector(.635,.635,RailHeight.Z),EFinish::Rail,false);
                }
            }
            ++Out.RailSpans;
        }

        void Section(FVector A, FVector B, FVector Outward, TConstArrayView<FVector2d> Profile, EFinish Finish, int32 Strip)
        {
            double Travel = 0.;
            const double Length = (B-A).Length();
            double Perimeter = 0.;
            for (int32 Index=1; Index<Profile.Num(); ++Index) Perimeter += (Profile[Index]-Profile[Index-1]).Length();
            const FVector AlongRun = (B-A).GetSafeNormal();
            const double U0 = FVector::DotProduct(Root.GetComponentLocation()+A, AlongRun)/100.;
            const double V0 = Strip < 0 ? 0. : 1.-(Strip+1)/16.+1.5/1024.;
            const double V1 = Strip < 0 ? Perimeter/100. : 1.-Strip/16.-1.5/1024.;
            for (int32 Index=1; Index<Profile.Num(); ++Index)
            {
                const FVector2d From = Profile[Index-1], To = Profile[Index];
                const FVector P = Outward*From.X + FVector(0,0,From.Y);
                const FVector Q = Outward*To.X + FVector(0,0,To.Y);
                const double Next = Travel + (To-From).Length();
                const float U = float(U0), UEnd = float(U0+Length/100.);
                const float VA = float(FMath::Lerp(V0,V1,Travel/Perimeter)), VB = float(FMath::Lerp(V0,V1,Next/Perimeter));
                const FVector2f UV[4]{{U,VA},{UEnd,VA},{UEnd,VB},{U,VB}};
                const FVector Normal = (Outward*(To.Y-From.Y) - FVector(0,0,To.X-From.X)).GetSafeNormal();
                Quad({A+P,B+P,B+Q,A+Q}, Normal, Finish, UV);
                Travel = Next;
            }
        }

        void CarpetBar(FVector A, FVector B, FVector Outward)
        {
            constexpr double T=.3, R=.4;
            const FVector2d Profile[]{{0,-1.9},{T,-1.9},{T,-.1},
                {-.1 + R*FMath::Cos(UE_DOUBLE_PI/6.), -.1 + R*.5},
                {-.1 + R*.5, -.1 + R*FMath::Sin(UE_DOUBLE_PI/3.)},
                {-.1,T},{-3.8,T},{-4.,0}};
            Section(A,B,Outward,Profile,EFinish::Trim,7);
        }

        void Glass(FVector A, FVector B)
        {
            const FVector T = (B-A).GetSafeNormal2D();
            Collision((A+B)*.5+FVector(0,0,GuardHeight*.5),
                FVector((B-A).Length(),6,GuardHeight), T.Rotation().Quaternion());
            const FVector OldA = A, OldB = B;
            for (FVector Previous : GlassEnds)
            {
                if (Previous.Z >= A.Z-.1) continue;
                if (FVector::DistSquared2D(A,Previous)<.01) A += T*4.5;
                else if (FVector::DistSquared2D(B,Previous)<.01) B -= T*4.5;
            }
            GlassEnds.Add(OldA);
            GlassEnds.Add(OldB);
            const double Length = (B-A).Length();
            const int32 Panes = FMath::Max(1,FMath::CeilToInt(Length/152.));
            const double Pane = (Length-(Panes-1)*.6)/Panes;
            for (int32 Index=0; Index<Panes; ++Index)
            {
                const FVector From = A+T*(Index*(Pane+.6));
                Prism(From,From+T*Pane,A.Z+2.5,A.Z+GuardHeight-2.,1.2,EFinish::Glass,false);
            }
            Fit(*ShoeEnd,A,-T);
            Fit(*ShoeEnd,B,T);
            // Exact source GlassShoe/ShoeGasket/CapRail cross-sections in centimetres.
            const FVector Outward=FVector::CrossProduct(FVector::UpVector,T);
            const FVector2d Shoe[]{{-3.2,0},{3.2,0},{3.2,10.2},{2.9,10.5},{1.5,10.5},{1.2,10.2},
                {1.2,2.5},{-1.2,2.5},{-1.2,10.2},{-1.5,10.5},{-2.9,10.5},{-3.2,10.2},{-3.2,0}};
            const FVector2d LeftGasket[]{{-1.2,9.5},{-.6,9.5},{-.6,10.3},{-1.2,10.3},{-1.2,9.5}};
            const FVector2d RightGasket[]{{.6,9.5},{1.2,9.5},{1.2,10.3},{.6,10.3},{.6,9.5}};
            TArray<FVector2d,TInlineAllocator<20>> Cap{{-2.5,0},{-.8,0},{-.8,2},{.8,2},{.8,0},{2.5,0}};
            for (int32 Index=0;Index<=12;++Index)
            {
                const double Angle=UE_DOUBLE_PI*Index/12.;
                Cap.Emplace(FMath::Cos(Angle)*2.5,1.3+FMath::Sin(Angle)*2.5);
            }
            const FVector2d FirstCapVertex = Cap[0];
            Cap.Add(FirstCapVertex);
            const FVector Top(0,0,GuardHeight-3.8);
            Section(A,B,Outward,Shoe,EFinish::Trim,1);
            Section(A,B,Outward,LeftGasket,EFinish::Rubber,-1);
            Section(A,B,Outward,RightGasket,EFinish::Rubber,-1);
            Section(A+Top,B+Top,Outward,Cap,EFinish::Trim,1);
        }

        void Plate()
        {
            const Source::Field Field = Source::MakeField();
            for (int32 Z=0; Z<Source::Depth; ++Z) for (int32 X=0; X<Source::Width; ++X)
            {
                const auto& Tile = Field.At(X,Z);
                const double X0=X*Source::Cell, Z0=Z*Source::Cell;
                if (Tile.DrawFloor()) Slab(X0,Z0,X0+300,Z0+300,Tile.floor,Source::FloorThickness,EFinish::Carpet);
                if (Tile.DrawLid()) Slab(X0,Z0,X0+300,Z0+300,Tile.ceiling,Source::LidThickness,EFinish::Ceiling,true);
                if (Tile.HasTroffer()) Troffer(X0+150,Tile.ceiling,Z0+150);
            }
            for (const auto& Guard : Field.guards)
            {
                const auto Key = Guard.key;
                for (const auto& Part : Guard.parts)
                {
                    const double At=Key.line*300+8*Guard.occupiedSide, AlongStart=Key.along*300;
                    const FVector A=Along(Key.axis,At,AlongStart+Part.span.from,Guard.height);
                    const FVector B=Along(Key.axis,At,AlongStart+Part.span.to,Guard.height);
                    if (Guard.style==Source::Guard::Rail) Rail(A,B,Part.joinFrom,Part.joinTo,true);
                    else Glass(A,B);
                }
            }
            for (const auto& End : JoinedRailEnds)
                if (RailEndpoints.FindChecked(RailKey(End.At))==1) Fit(*EndCap,End.At,End.Facing);

            for (const auto& Run : Field.ledges) for (const auto& Span : Run.spans)
            {
                const auto Key=Run.key;
                const double AlongStart=Key.along*300, At=Key.line*300;
                const FVector A=Along(Key.axis,At,AlongStart+Span.from), B=Along(Key.axis,At,AlongStart+Span.to);
                const FVector Outward=Along(Key.axis,Run.lowerSide,0.);
                const FVector Lo=(A+Outward*10.).ComponentMin(B)+FVector(0,0,Run.bottom);
                const FVector Hi=(A+Outward*10.).ComponentMax(B)+FVector(0,0,Run.top);
                Collision((Lo+Hi)*.5,Hi-Lo);
                Box(Lo,FVector(Hi.X,Hi.Y,Hi.Z-1.2),EFinish::Paper,false);
                Box(FVector(Lo.X,Lo.Y,Hi.Z-1.2),Hi,EFinish::Carpet,false);
                CarpetBar(A+Outward*10.+FVector(0,0,Hi.Z),B+Outward*10.+FVector(0,0,Hi.Z),Outward);
            }
            for (const auto& Run : Field.walls) Wall(Run);
            for (const auto& Step : Field.steps)
            {
                const auto Key=Step.key;
                const auto Mid=Key.along*300.+(Step.span.from+Step.span.to)*.5;
                const auto Edge=Key.axis==Source::Axis::X ? Source::Point{Key.line*300.,0,Mid} : Source::Point{Mid,0,Key.line*300.};
                const auto Up=Key.axis==Source::Axis::X ? Source::Point{double(Step.riseSide),0,0} : Source::Point{0,0,double(Step.riseSide)};
                Flight(Source::PlateFlight(Edge,Up,Step.span.to-Step.span.from,Step.bottom,Step.top));
            }
        }

        void Flight(const Source::Flight& Steps)
        {
            const FVector Dir=ToUE(Steps.up);
            const FVector Side=FVector::CrossProduct(FVector::UpVector,Dir);
            const auto Riser = [&](FVector A, FVector B, double Bottom, double Top)
            {
                Prism(A,B,Bottom,Top,Steps.width,EFinish::Carpet,false);
            };
            for (int32 Index=1; Index<Steps.risers; ++Index)
            {
                const FVector Edge=ToUE(Steps.TreadEdge(Index));
                const double Extent=Steps.width*.5+.1;
                Riser(Edge,Edge+Dir*Steps.going,Steps.foot.y,Edge.Z);
                CarpetBar(Edge-Side*Extent,Edge+Side*Extent,-Dir);
            }
            const FVector Top=ToUE(Steps.RampEnd());
            CarpetBar(Top-Side*(Steps.width*.5+.1),Top+Side*(Steps.width*.5+.1),-Dir);
            Riser(ToUE(Steps.TopRiserStart()),ToUE(Steps.TopRiserEnd()),Top.Z-Steps.riser,Top.Z-.2);
            const FVector Start=ToUE(Steps.RampStart());
            const FVector Slope=(Top-Start).GetSafeNormal();
            const FVector Normal=FVector::CrossProduct(Slope,Side).GetSafeNormal();
            const FQuat Rotation=FRotationMatrix::MakeFromXZ(Slope,Normal).ToQuat();
            Collision((Start+Top)*.5-Normal*(Source::RampThickness*.5),
                FVector((Top-Start).Length(),Steps.width,Source::RampThickness),Rotation);
            ++Out.RampColliders;
        }

        void MissingTiles()
        {
            constexpr double Y=290.;
            for (int32 Row=0;Row<5;++Row)
            {
                const double Z=2100.+Row*60.;
                const double Gap = Row==0 ? 60. : Row==4 ? 240. : -1.;
                if (Gap<0.) Slab(0,Z,300,Z+60.,Y,16.,EFinish::Ceiling,true);
                else
                {
                    Slab(0,Z,Gap,Z+60.,Y,16.,EFinish::Ceiling,true);
                    if (Gap+60.<300.) Slab(Gap+60.,Z,300,Z+60.,Y,16.,EFinish::Ceiling,true);
                    Box({{Gap-5.,Y+16.,Z-5.},{Gap+65.,Y+70.,Z+65.}},EFinish::Plenum,false);
                }
            }
            const FQuat Tilt(FVector::ForwardVector,FMath::DegreesToRadians(-28.));
            const FVector Centre=ToUE({62.,Y-.8,2130.}) + Tilt.RotateVector(ToUE({29.75,0,0}));
            const FVector Half(29.75,29.75,.8);
            Box(-Half,Half,EFinish::LooseTile,false,FTransform(Tilt,Centre));
            Place(*CableWhips,ToUE({270.,Y,2370.}));
            Troffer(150,Y,2250);
        }

        void V1()
        {
            const auto Cut=Source::V1Cut;
            Box({{1770,0,1770},{1830,290,1830}},EFinish::Paper);
            Box({{1770,0,570},{1830,290,630}},EFinish::Paper);
            MissingTiles();
            Slab(Cut.minX,Cut.minZ,Cut.maxX,Cut.maxZ,290,16,EFinish::Ceiling,true);
            for (int32 Z : {1350,1650}) for (int32 X : {750,1050}) Troffer(X,290,Z);
            Box({{500,-25,1100},{1300,-5,1200}},EFinish::Concrete);
            Box({{500,-25,1800},{1300,-5,1900}},EFinish::Concrete);
            Box({{500,-25,1200},{600,-5,1800}},EFinish::Concrete);
            Box({{1200,-25,1200},{1300,-5,1800}},EFinish::Concrete);
            Box({{250,-75,1825},{1550,-35,1885}},EFinish::Galvanised,false);
            Box({{960,-50,850},{966,-44,1195}},EFinish::Painted,false);
            Box({{960,-50,1805},{966,-44,2150}},EFinish::Painted,false);
            for (double Z : {1200.,1800.})
            {
                const double Direction=Z==1200. ? 1. : -1.;
                CarpetBar(ToUE({600,0,Z}),ToUE({1200,0,Z}),ToUE({0,0,Direction}));
                const double Face=Z+Direction*.15;
                Quad({ToUE({600,-5,Face}),ToUE({1200,-5,Face}),ToUE({1200,-1.2,Face}),ToUE({600,-1.2,Face})},
                    ToUE({0,0,Direction}),EFinish::Concrete);
            }
            for (double X : {600.,1200.})
            {
                const double Direction=X==600. ? 1. : -1.;
                CarpetBar(ToUE({X,0,1200}),ToUE({X,0,1800}),ToUE({Direction,0,0}));
                const double Face=X+Direction*.15;
                Quad({ToUE({Face,-5,1200}),ToUE({Face,-5,1800}),ToUE({Face,-1.2,1800}),ToUE({Face,-1.2,1200})},
                    ToUE({Direction,0,0}),EFinish::Concrete);
            }
            Slab(0,600,1800,2400,Cut.patchFloor,20,EFinish::Carpet);
            for (double Z : {600.,2400.})
                Prism(ToUE({-8,0,Z}),ToUE({1808,0,Z}),Cut.patchFloor,Cut.patchCeiling,16,EFinish::Paper,true);
            for (double X : {0.,1800.})
                Prism(ToUE({X,0,600}),ToUE({X,0,2400}),Cut.patchFloor,Cut.patchCeiling,16,EFinish::Paper,true);
            Slab(0,600,1800,1200,Cut.patchCeiling,16,EFinish::Ceiling,true);
            Slab(0,1800,1800,2400,Cut.patchCeiling,16,EFinish::Ceiling,true);
            Slab(0,1200,600,1800,Cut.patchCeiling,16,EFinish::Ceiling,true);
            Slab(1200,1200,1800,1800,Cut.patchCeiling,16,EFinish::Ceiling,true);
            for (int32 X=0; X<6; ++X) for (int32 Z=2; Z<8; ++Z)
                if (X<2 || X>3 || Z<4 || Z>5) Troffer(X*300+150,Cut.patchCeiling,Z*300+150);
        }

        bool MountV1Furniture()
        {
            std::array<UStaticMesh*,V1V2::V1Assets.size()> Meshes{};
            for (std::size_t I=0;I<V1V2::V1Assets.size();++I)
            {
                const auto& Asset=V1V2::V1Assets[I];
                Meshes[I]=FrontRoomsSurfaceBinding::PrepareMeshForDraw(
                    FindKit(UTF8_TO_TCHAR(Asset.name),UTF8_TO_TCHAR(Asset.importedObject)));
                if (!Meshes[I])
                {
                    Out.Error=FString::Printf(TEXT("SP3 V1 lower room furniture is missing its authored mesh: %hs"),Asset.name);
                    return false;
                }
            }
            for (const auto& Part:V1V2::V1Furniture)
            {
                const auto& Asset=V1V2::V1Assets[Part.asset];
                const FTransform At(FRotator(0.,Part.yaw,0.),FurnitureCentimetres(Part.origin));
                // The lower patch is its own source room. Do not combine these instances with the computer room.
                auto& Draw=Component<UStaticMeshComponent>();
                Draw.SetStaticMesh(Meshes[Part.asset]);
                Draw.SetRelativeTransform(At);
                Draw.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Draw.SetCastShadow(Asset.castsShadow);
                Draw.SetCanEverAffectNavigation(false);
                Draw.RegisterComponent();
                for (std::size_t I=0;Part.useSidecarBoxes && I<Asset.boxCount;++I)
                {
                    const auto& Body=V1V2::V1Bodies[Asset.firstBox+I];
                    Collision(At.TransformPosition(FurnitureCentimetres(Body.offset)),
                        FurnitureCentimetres(Body.size),At.GetRotation());
                }
            }
            return true;
        }

        bool MountV2Relay()
        {
            FrontRoomsStructuresWellRelayWitness::FParts Relay;
            if (!FrontRoomsStructuresWellRelayWitness::BuildStandIn(Owner,Root,
                FurnitureCentimetres(V1V2::V2RelayFeet),FurnitureCentimetres(V1V2::V2RelayFacingPoint),Relay))
            {
                Out.Error=Relay.Error;
                return false;
            }
            Out.Components.Add(Relay.Draw.Get());
            Out.Components.Add(Relay.Body.Get());
            Out.Components.Add(Relay.Head.Get());
            return true;
        }

        void SlopingGuard(Source::GuardSlope SourceRail)
        {
            const FVector A=ToUE(SourceRail.from), B=ToUE(SourceRail.to);
            const FVector Dir=(B-A).GetSafeNormal();
            const FVector Mid=(A+B)*.5;
            const auto Rotation=FRotationMatrix::MakeFromXZ(Dir,FVector::UpVector).ToQuat();
            Collision(Mid+FVector(0,0,53.5),FVector((B-A).Length(),5,107),Rotation);
            const int32 Count=FMath::Max(1,FMath::CeilToInt((B-A).Size2D()/120.));
            for (int32 Index=0;Index<=Count;++Index)
            {
                const FVector At=FMath::Lerp(A,B,double(Index)/Count);
                Box(At-FVector(2,2,0),At+FVector(2,2,107),EFinish::Painted,false);
            }
            const auto Beam = [&](double Height,double Wide,double Extend)
            {
                const FVector Half=Dir*((B-A).Length()+Extend)*.5;
                const FVector Side=FVector::CrossProduct(FVector::UpVector,Dir).GetSafeNormal()*Wide*.5;
                const FVector Up=FVector::CrossProduct(Dir,Side).GetSafeNormal()*Wide*.5;
                for (int32 Sign : {-1,1})
                {
                    const FVector Base=Mid+FVector(0,0,Height)+Side*Sign;
                    Quad({Base-Half-Up,Base+Half-Up,Base+Half+Up,Base-Half+Up},Side.GetSafeNormal()*Sign,EFinish::Painted);
                    const FVector Top=Mid+FVector(0,0,Height)+Up*Sign;
                    Quad({Top-Half-Side,Top+Half-Side,Top+Half+Side,Top-Half+Side},Up.GetSafeNormal()*Sign,EFinish::Painted);
                }
            };
            Beam(104.5,5.,4.);
            Beam(53.,3.,0.);
        }

        void V2()
        {
            Flight(Source::V2MainFlight);
            const auto Blocker=Source::V2UnderRunBlocker;
            const FVector A=ToUE(Blocker.min), B=ToUE(Blocker.max);
            Collision((A+B)*.5,B-A);
            Box(Source::V2StageLedge,EFinish::Paper);
            Rail(ToUE(Source::V2StageRail.from),ToUE(Source::V2StageRail.to),0,0,false);
            SlopingGuard(Source::V2FlightCheek);
            Flight(Source::V2EastFlight);
            SlopingGuard(Source::V2EastCheek);
            for (int32 X=8;X<=11;++X) for (int32 Z=4;Z<=7;++Z) Troffer(300*X+150,290,300*Z+150,1.6f,1200.f,true);
            for (int32 X=7;X<=12;++X) Troffer(300*X+150,290,1050,1.f,1000.f,true);
        }

        bool ReadComputerKits()
        {
            for (const auto& Part : Computer::AccessFloor)
            {
                UStaticMesh*& MeshAsset = ComputerFloorMeshes[static_cast<size_t>(Part.kit)];
                if (MeshAsset) continue;
                const FString Kit = UTF8_TO_TCHAR(Computer::Name(Part.kit));
                MeshAsset = FindKit(*Kit, *(Kit + TEXT("_") + Kit + TEXT("_LOD0")));
                if (!MeshAsset)
                {
                    Out.Error = FString::Printf(TEXT("SP3 authored computer floor piece missing: %s"), *Kit);
                    return false;
                }
            }
            for (std::size_t Index=0;Index<ComputerFurniture::Assets.size();++Index)
            {
                const auto& Part=ComputerFurniture::Assets[Index];
                auto* MeshAsset=FrontRoomsSurfaceBinding::PrepareMeshForDraw(
                    FindKit(UTF8_TO_TCHAR(Part.name),UTF8_TO_TCHAR(Part.importedObject)));
                if (!MeshAsset)
                {
                    Out.Error=FString::Printf(TEXT("SP3 original computer equipment missing: %hs"),Part.name);
                    return false;
                }
                ComputerFurnitureMeshes[Index]=MeshAsset;
            }
            return true;
        }

        void MountComputerFurniture()
        {
            for (const auto& Part:ComputerFurniture::Furniture)
            {
                const auto& Asset=ComputerFurniture::Assets[Part.asset];
                auto* MeshAsset=ComputerFurnitureMeshes[Part.asset];
                const FTransform At(FRotator(0.,Part.yaw,0.),FurnitureCentimetres(Part.origin));
                Place(*MeshAsset,At.GetLocation(),At.GetRotation());
                if (!Asset.castsShadow) Batches.FindChecked(MeshAsset)->SetCastShadow(false);
                if (!Part.useSidecarBoxes) continue;
                for (std::size_t Offset=0;Offset<Asset.boxCount;++Offset)
                {
                    const auto& Shape=ComputerFurniture::Bodies[Asset.firstBox+Offset];
                    Collision(At.TransformPosition(FurnitureCentimetres(Shape.offset)),
                        FurnitureCentimetres(Shape.size),At.GetRotation());
                }
            }
        }

        void ComputerRamp()
        {
            for (const auto& Deck : Computer::RaisedDeck) Box(Deck, EFinish::Carpet);
            const auto Ramp = Computer::Ramp();
            const FQuat Orientation = FRotationMatrix::MakeFromXZ(ToUE(Ramp.direction), ToUE(Ramp.normal)).ToQuat();
            const FVector Half(Ramp.length*.5, Ramp.width*.5, Ramp.thickness*.5);
            Box(-Half, Half, EFinish::Carpet, true, FTransform(Orientation, ToUE(Ramp.center)));
            ++Out.RampColliders;
            Box(Computer::Ceiling, EFinish::Ceiling);
            for (const auto& Light : Computer::TrofferMounts)
                Troffer(Light.x, Light.y, Light.z - Source::TrofferNorthOffset);
            for (const auto& Part : Computer::AccessFloor)
                Place(*ComputerFloorMeshes[static_cast<size_t>(Part.kit)], ToUE(Part.pose),
                    FRotator(0., Part.yaw, 0.).Quaternion());
            MountComputerFurniture();
        }
        void BuildSpiralGeometry(Source::Point Offset,bool bPrimary)
        {
            const auto Plan=Spiral::Make();
            for (auto Face : Plan.art)
            {
                // The circular newel caps duplicate their center corner. Start
                // such a fan quad at the duplicate corner, keeping its one valid triangle.
                for (auto& Vertex:Face.vertices) Vertex=Vertex+Offset;
                const auto& P=Face.vertices;
                const int32 FaceStart=ToUE(P[0]).Equals(ToUE(P[1]),.00001) ? 1 : 0;
                FVector Points[4];
                FVector2f UVs[4];
                for (int32 Index=0; Index<4; ++Index)
                {
                    const int32 Src=(Index+FaceStart)%4;
                    Points[Index]=ToUE(P[Src]);
                    const auto UV=Spiral::Texel(Face,Src);
                    UVs[Index]=FVector2f(UV.u,UV.v);
                }
                Quad(Points,ToUE(Face.normal),Face.finish==Spiral::Finish::Carpet?EFinish::Carpet:EFinish::Painted,
                    UVs);
            }
            for (const auto& Volume : Plan.collision)
                Collision(ToUE(Volume.center+Offset),FVector(Volume.length,Volume.width,Volume.height),
                    ToUE(Volume.forward).Rotation().Quaternion());

            FDynamicMesh3 Walk;
            for (const auto& Points : Plan.walk)
            {
                const int32 A=Walk.AppendVertex(ToUE(Points[0]+Offset));
                const int32 B=Walk.AppendVertex(ToUE(Points[1]+Offset));
                const int32 C=Walk.AppendVertex(ToUE(Points[2]+Offset));
                const int32 D=Walk.AppendVertex(ToUE(Points[3]+Offset));
                // Same diagonal as the original SolidQuad and the tested Pool
                // route collision mesh. Chaos reverses the UE mesh winding.
                Walk.AppendTriangle(A,C,B);
                Walk.AppendTriangle(A,D,C);
            }
            if (bPrimary) Out.SpiralWalkTriangles=Walk.TriangleCount();
            else Out.MezzanineSpiralWalkTriangles=Walk.TriangleCount();
            auto& Contact=Component<UDynamicMeshComponent>();
            Contact.SetHiddenInGame(true);
            Contact.SetVisibility(false);
            Contact.SetCanEverAffectNavigation(false);
            Contact.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Contact.RegisterComponent();
            Contact.SetComplexAsSimpleCollisionEnabled(true,false);
            Contact.SetMesh(MoveTemp(Walk));
            Contact.UpdateCollision(false);
            Contact.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);

        }

        void SpiralRelayBlocker(Source::Box Blocker)
        {
            const FVector Low=ToUE(Blocker.min),High=ToUE(Blocker.max);
            auto& Part=Collision((Low+High)*.5,High-Low,FQuat::Identity,false);
            Out.SpiralRelayBlockers.Add(&Part);
        }

        void SpiralRide()
        {
            BuildSpiralGeometry({0,0,0},true);
            Box(Spiral::Landing,EFinish::Carpet);
            for (const auto& Guard : Spiral::LandingGlass) Glass(ToUE(Guard.from),ToUE(Guard.to));
            for (const auto& Blocker : Spiral::RelayBlockers) SpiralRelayBlocker(Blocker);
        }
        void SplitL(bool bSpiral)
        {
            Box(Split::GallerySlab, EFinish::Carpet);
            Box(Split::WestLanding, EFinish::Carpet);
            Box(Split::LBase, EFinish::Paper);
            Flight(Split::LFlight);
            SlopingGuard(Split::LGuard);
            for (const auto& Rail : Split::PlatformGuards) SlopingGuard(Rail);
            if (bSpiral) SpiralRide();
            for (const auto& Rail : Split::GalleryGlass) Glass(ToUE(Rail.from), ToUE(Rail.to));
            for (const auto& Light : Split::Lights())
                Troffer(Light.mount.x, Light.mount.y, Light.mount.z - Source::TrofferNorthOffset, Light.gain, Light.range);
        }
        bool ReadEasternKits()
        {
            using FrontRoomsStructuresSP3Materials::WitnessMaterial;
            auto* Witness = LoadObject<UMaterialInterface>(nullptr, WitnessMaterial);
            if (!Witness)
            {
                Out.Error=TEXT("Bake the authored SP3 Relay witness material before mounting the eastern plate.");
                return false;
            }
            Materials.Add(FrontRoomsSurfaceBinding::PrepareForDraw(Witness));
            for (std::size_t Index=0; Index<East::Kits.size(); ++Index)
            {
                const auto& Part=East::Kits[Index];
                auto* Asset=FindKit(UTF8_TO_TCHAR(Part.name.data()),UTF8_TO_TCHAR(Part.asset.data()));
                if (!Asset)
                {
                    Out.Error=FString::Printf(TEXT("SP3 Training asset missing: %s"), UTF8_TO_TCHAR(Part.name.data()));
                    return false;
                }
                EasternKits[Index]=Asset;
            }
            return true;
        }

        void EasternWitness()
        {
            const FVector Base=ToUE(East::RelayWitness);
            // Unity's static Capsule and Sphere, not the live Relay body.
            auto& Body=Component<UCapsuleComponent>();
            Body.InitCapsuleSize(30.,87.5);
            Body.SetRelativeLocation(Base+FVector(0,0,87.5));
            Body.SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
            Body.SetCanEverAffectNavigation(false);
            Body.RegisterComponent();
            auto& Head=Component<USphereComponent>();
            Head.InitSphereRadius(15.);
            Head.SetRelativeLocation(Base+FVector(0,0,190.));
            Head.SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
            Head.SetCanEverAffectNavigation(false);
            Head.RegisterComponent();

            const auto Surface=[&](double Radius,double YScale,double Centre,double Barrel)
            {
                constexpr int32 Sides=24, Rings=12;
                const auto At=[&](int32 Ring,int32 Side,bool bTop)
                {
                    const double Pitch=.5*UE_DOUBLE_PI*Ring/Rings;
                    const double Azimuth=2.*UE_DOUBLE_PI*Side/Sides;
                    const double Height=(Barrel+YScale*FMath::Sin(Pitch))*(bTop?1.:-1.);
                    const double Radial=Radius*FMath::Cos(Pitch);
                    return Base+FVector(Radial*FMath::Cos(Azimuth),Radial*FMath::Sin(Azimuth),Centre+Height);
                };
                for (int32 Side=0;Side<Sides;++Side)
                {
                    if (Barrel>0.)
                        Quad({At(0,Side,false),At(0,Side+1,false),At(0,Side+1,true),At(0,Side,true)},
                            FVector::ZeroVector,EFinish::RelayWitness);
                    for (bool bTop : {false,true})
                    {
                        for (int32 Ring=0;Ring<Rings;++Ring)
                        {
                            const FVector A=At(Ring,Side,bTop),B=At(Ring,Side+1,bTop);
                            const FVector C=At(Ring+1,Side+1,bTop),D=At(Ring+1,Side,bTop);
                            const FVector Outward=(A+B+C+D)*.25-(Base+FVector(0,0,Centre+(bTop?Barrel:-Barrel)));
                            Quad({A,B,C,D},Outward.GetSafeNormal(),EFinish::RelayWitness);
                        }
                    }
                }
            };
            Surface(30.,43.75,87.5,43.75);
            Surface(15.,15.,190.,0.);
        }

        void EasternTrainingBowl(const Islands::Plate* IslandPlate,bool bLounge,const Tail::Plate* End)
        {
            const auto Plate=East::MakePlate();
            for (int32 Z=0; Z<East::Rows; ++Z)
            {
                for (int32 X=0; X<East::Columns; ++X)
                {
                    const auto& Tile=Plate.At(X,Z);
                    const double X0=East::OriginX+X*Source::Cell,Z0=Z*Source::Cell;
                    if (Tile.DrawFloor()) Slab(X0,Z0,X0+300,Z0+300,Tile.floor,Source::FloorThickness,EFinish::Carpet);
                    if (Tile.DrawLid()) Slab(X0,Z0,X0+300,Z0+300,Tile.ceiling,Source::LidThickness,EFinish::Ceiling,true);
                    if (Tile.HasTroffer()) Troffer(X0+150,Tile.ceiling,Z0+150);
                }
                // Maintain the authored global ShadowOrdinal across the rest of
                // the plate, including lamps east of the mounted walkable slice.
                int32 IncludedIslands=0;
                if (IslandPlate && Z<Islands::Rows)
                {
                    for (int32 X=0;X<Islands::Columns;++X)
                    {
                        const auto& Tile=IslandPlate->At(X,Z);
                        const double X0=Islands::OriginX+300*X,Z0=300*Z;
                        if (Tile.DrawFloor()) Slab(X0,Z0,X0+300,Z0+300,Tile.floor,Source::FloorThickness,EFinish::Carpet);
                        if (Tile.DrawLid()) Slab(X0,Z0,X0+300,Z0+300,Tile.ceiling,Source::LidThickness,EFinish::Ceiling,true);
                        if (!Tile.HasTroffer()) continue;
                        Troffer(X0+150,Tile.ceiling,Z0+150);
                        ++IncludedIslands;
                    }
                }
                int32 IncludedLounge=0;
                if (bLounge && Z==1)
                {
                    for (int32 X0=Lounge::CorridorFrom;X0<Lounge::CorridorTo;X0+=300)
                    {
                        Slab(X0,300,X0+300,600,0.,5.,EFinish::Carpet);
                        Slab(X0,300,X0+300,600,290.,16.,EFinish::Ceiling,true);
                        Troffer(X0+150,290.,450.);
                        ++IncludedLounge;
                    }
                }
                int32 IncludedTail=0;
                if (End && Z<Tail::Rows)
                {
                    for (int32 X=0;X<Tail::Columns;++X)
                    {
                        const auto& Tile=End->At(X,Z);
                        const double X0=Tail::OriginX+300*X,Z0=300*Z;
                        if (Tile.DrawFloor()) Slab(X0,Z0,X0+300,Z0+300,Tile.floor,Source::FloorThickness,EFinish::Carpet);
                        if (Tile.DrawLid()) Slab(X0,Z0,X0+300,Z0+300,Tile.ceiling,Source::LidThickness,EFinish::Ceiling,true);
                        if (!Tile.HasTroffer()) continue;
                        Troffer(X0+150,Tile.ceiling,Z0+150);
                        ++IncludedTail;
                    }
                }
                Out.Lighting->SkipShadowOrdinals(East::LampsAfterSliceByRow[Z]-IncludedIslands-IncludedLounge-IncludedTail);
            }

            for (const auto& Run:Plate.walls) Wall(Run);
            for (const auto& Soffit:Plate.soffits) Box(Soffit,EFinish::Paper,false);
            DryLedges(Plate.ledges,East::OriginX);
            for (const auto& Steps:Plate.flights) Flight(Steps);

            for (const auto& Placement:East::Furniture())
            {
                const auto* Authored=East::FindKit(Placement.name);
                check(Authored);
                auto& Visible=Component<UStaticMeshComponent>();
                UStaticMesh* Asset=EasternKits[Authored-East::Kits.data()];
                Visible.SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Asset));
                const FTransform Pose(FRotator(0.,Placement.yaw,0.),ToUE(Placement.floor));
                Visible.SetRelativeTransform(Pose);
                Visible.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Visible.SetCanEverAffectNavigation(false);
                Visible.RegisterComponent();
                if (!Placement.body) continue;
                for (std::size_t Index=0;Index<Authored->bodyCount;++Index)
                {
                    const auto& Body=East::Bodies[Authored->firstBody+Index];
                    Collision(Pose.TransformPosition(ToUE(Body.centre)),ToUE(Body.size),Pose.GetRotation());
                }
            }
            EasternWitness();
            for (int32 X=9;X<=14;++X)
                for (int32 Z=8; Z<=9; ++Z)
                    Troffer(East::OriginX+X*300+150,Z==8?230:290,Z*300+150,1.f,1000.f,true);
        }

        bool ReadF7Materials()
        {
            for (const TCHAR* Name : {TEXT("M_Prop_WoodOak"),TEXT("M_Prop_Fireproofing")})
            {
                auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(ReadAsset<UMaterialInterface>(MaterialRoot,Name));
                if (!Material)
                {
                    Out.Error=FString::Printf(TEXT("SP3 authored island material missing: %s"),Name);
                    return false;
                }
                Materials.Add(Material);
            }
            return true;
        }

        void F7Guard(const Islands::HalfWall& Guard,double Height=107.)
        {
            const FVector A=ToUE(Guard.from),B=ToUE(Guard.to);
            const FVector T=(B-A).GetSafeNormal();
            Prism(A,B,Guard.floor,Guard.floor+Height-4.,16.,EFinish::Paper,true);
            Prism(A-T*2.,B+T*2.,Guard.floor+Height-4.,Guard.floor+Height,20.,EFinish::IslandOak,false);
        }

        void F7Horizontal(double X0,double Z0,double X1,double Z1,double H,bool bUp,EFinish Finish)
        {
            Quad({ToUE({X0,H,Z0}),ToUE({X1,H,Z0}),ToUE({X1,H,Z1}),ToUE({X0,H,Z1})},
                bUp?FVector::UpVector:FVector::DownVector,Finish);
        }

        void F7Vertical(Source::Point A,Source::Point B,Source::Point Outward,double Low,double High,EFinish Finish)
        {
            Quad({ToUE({A.x,Low,A.z}),ToUE({B.x,Low,B.z}),ToUE({B.x,High,B.z}),ToUE({A.x,High,A.z})},ToUE(Outward),Finish);
        }

        void F7Sweep(std::span<const Source::Point> Path,std::span<const Islands::UV> SectionProfile,
            bool bClosed,int32 Strip,EFinish Finish)
        {
            for (const auto& Face : Islands::Sweep(Path,SectionProfile,bClosed,Strip))
            {
                const auto& P=Face.corners;
                FVector2f UV[4];
                for (int32 Index=0;Index<4;++Index) UV[Index]=FVector2f(Face.uv[Index].x,Face.uv[Index].y);
                Quad({ToUE(P[0]),ToUE(P[1]),ToUE(P[2]),ToUE(P[3])},ToUE(Face.normal),Finish,UV);
            }
        }

        void F7Patch()
        {
            const auto Collider=Islands::PatchCollider;
            Collision(ToUE((Collider.min+Collider.max)*.5),ToUE(Collider.max-Collider.min));
            for (const auto& WallPart : Islands::PatchWallColliders)
            {
                const FVector A=ToUE(WallPart.from),B=ToUE(WallPart.to);
                const FVector V=FVector::CrossProduct(FVector::UpVector,(B-A).GetSafeNormal2D())*8.;
                const FVector P=A-V+FVector(0,0,WallPart.floor),Q=B+V+FVector(0,0,WallPart.head);
                const FVector Min=P.ComponentMin(Q),Max=P.ComponentMax(Q);
                Collision((Min+Max)*.5,Max-Min);
            }
            Box(Islands::PatchFinish,EFinish::Carpet,false);
            for (const auto& WallPart : Islands::PatchWallFinishes)
                Prism(ToUE(WallPart.from),ToUE(WallPart.to),WallPart.floor,WallPart.head,16.,EFinish::Paper,false);
            for (const auto& Rect : Islands::IslandLids)
            {
                Slab(Rect.x0,Rect.z0,Rect.x1,Rect.z1,Islands::PatchLid,16.,EFinish::Ceiling,true);
                for (int32 X=Rect.x0+150;X<Rect.x1;X+=300)
                    for (int32 Z=Rect.z0+150;Z<Rect.z1;Z+=300)
                        Troffer(X,Islands::PatchLid,Z);
            }
        }

        void F7LaneFinish()
        {
            for (const auto& Loop : Islands::BeamLoops)
            {
                const auto Path=Islands::BeamPath(Loop);
                F7Sweep(Path,Islands::CoatedBeamSection,true,INDEX_NONE,EFinish::IslandFireproofing);
            }
            for (const auto& Pour : Islands::PourStops)
            {
                auto Path=Pour.path;
                for (int32 I=0;I<Pour.count;++I) Path[I].y=Pour.floor-1.4;
                F7Sweep(std::span<const Source::Point>(Path.data(),Pour.count),Islands::PourStopSection,false,5,EFinish::Trim);
            }
            for (const auto& Fill : Islands::BridgeFill) Box(Fill,EFinish::Concrete,false);
            for (const auto& Side : Islands::UpperRisers)
            {
                const auto Offset=Side.outward*.25;
                F7Vertical(Side.from+Offset,Side.to+Offset,Side.outward,Side.floor-15.,Side.floor-1.6,EFinish::Carpet);
            }
            for (std::size_t I=0;I<Islands::Bridges.size();++I)
            {
                const auto& Deck=Islands::Bridges[I].deck;
                F7Horizontal(Deck.min.x,Deck.min.z,Deck.max.x+(I<2?Islands::BeamFaceBack:0.),Deck.max.z,
                    Deck.min.y-.2,false,EFinish::Plenum);
            }
            for (std::size_t I=0;I<Islands::IslandLids.size();++I)
            {
                const auto Rect=Islands::IslandLids[I];
                F7Horizontal(Rect.x0,Rect.z0,Rect.x1,Rect.z1,30.*(I+1)-25.2,false,EFinish::Plenum);
                F7Horizontal(Rect.x0,Rect.z0,Rect.x1,Rect.z1,-83.9,true,EFinish::Plenum);
                const double X0=Rect.x0-.05,X1=Rect.x1+.05,Z0=Rect.z0-.05,Z1=Rect.z1+.05;
                F7Vertical({X0,0,Z0},{X1,0,Z0},{0,0,-1},-97.88,-83.7,EFinish::Plenum);
                F7Vertical({X1,0,Z1},{X0,0,Z1},{0,0,1},-97.88,-83.7,EFinish::Plenum);
                F7Vertical({X0,0,Z1},{X0,0,Z0},{-1,0,0},-97.88,-83.7,EFinish::Plenum);
                F7Vertical({X1,0,Z0},{X1,0,Z1},{1,0,0},-97.88,-83.7,EFinish::Plenum);
                const auto Path=Islands::GridAnglePath(Rect);
                F7Sweep(Path,Islands::IslandAngleSection,false,4,EFinish::Trim);
            }
        }

        void F7Islands(const Islands::Plate& IslandPlate)
        {
            for (const auto& Run : IslandPlate.walls) Wall(Run);
            for (const auto& Guard : IslandPlate.guards) F7Guard(Guard);
            for (const auto& Face : IslandPlate.voidFaces)
            {
                const FVector Base(0,0,Face.floor);
                CarpetBar(ToUE(Face.from)+Base,ToUE(Face.to)+Base,ToUE(Face.outward));
                const auto Offset=Face.outward*.15;
                F7Vertical(Face.from+Offset,Face.to+Offset,Face.outward,Face.floor-5.,Face.floor-1.2,EFinish::Concrete);
            }
            for (const auto& Bridge : Islands::Bridges)
            {
                Box(Bridge.deck,EFinish::Carpet);
                F7Guard(Bridge.sideA);
                F7Guard(Bridge.sideB);
                Flight(Source::PlateFlight(Bridge.stairEdge,Bridge.up,170,Bridge.floor,Bridge.top));
            }
            for (int32 X=0;X<Islands::Columns;++X)
                for (int32 Z=0;Z<Islands::Rows;++Z)
                {
                    if (IslandPlate.At(X,Z).kind!=Source::Kind::Void) continue;
                    const double X0=Islands::OriginX+300*X,Z0=300*Z;
                    Slab(X0,Z0,X0+300,Z0+300,290,16,EFinish::Ceiling,true);
                    Troffer(X0+150,290,Z0+150);
                }
            F7Patch();
            F7LaneFinish();
        }

        bool ReadLoungeKits()
        {
            for (std::size_t Index=0;Index<Lounge::Kits.size();++Index)
            {
                const auto& Kit=Lounge::Kits[Index];
                auto* Asset=FindKit(UTF8_TO_TCHAR(Kit.name.data()),UTF8_TO_TCHAR(Kit.asset.data()));
                if (!Asset)
                {
                    Out.Error=FString::Printf(TEXT("SP3 authored lounge asset missing: %s"),UTF8_TO_TCHAR(Kit.name.data()));
                    return false;
                }
                LoungeKits[Index]=Asset;
            }
            return true;
        }

        void SunkenLounge()
        {
            for (const auto& WallPart : Lounge::Walls) Wall(WallPart);
            for (const auto& Rim : Lounge::Rims) Box(Rim,EFinish::Carpet);
            Box(Lounge::Pit,EFinish::Carpet);
            for (const auto& Steps : Lounge::Flights) Flight(Steps);
            for (const auto& Guard : Lounge::Guards) F7Guard(Guard,110.);
            for (const auto& Finish : Lounge::Faces) Box(Finish,EFinish::Paper,false);
            Slab(14700,600,15600,1500,Lounge::Ceiling,16.,EFinish::Ceiling,true);
            for (int32 X=14850;X<15600;X+=300)
                for (int32 Z=750;Z<1500;Z+=300) Troffer(X,Lounge::Ceiling,Z);

            for (const auto& Placement : Lounge::Furniture)
            {
                const auto* Authored=Lounge::FindKit(Placement.name);
                check(Authored);
                auto& Visible=Component<UStaticMeshComponent>();
                UStaticMesh* Asset=LoungeKits[Authored-Lounge::Kits.data()];
                Visible.SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Asset));
                const FTransform Pose(FRotator(0.,Placement.yaw,0.),ToUE(Placement.floor));
                Visible.SetRelativeTransform(Pose);
                Visible.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Visible.SetCanEverAffectNavigation(false);
                Visible.RegisterComponent();
                if (!Placement.body) continue;
                for (std::size_t Index=0;Index<Authored->bodyCount;++Index)
                {
                    const auto& Body=Lounge::Bodies[Authored->firstBody+Index];
                    Collision(Pose.TransformPosition(ToUE(Body.centre)),ToUE(Body.size),Pose.GetRotation());
                }
            }
        }

        void DryLedges(const std::vector<Source::LedgeRun>& Ledges,int32 OriginX)
        {
            for (const auto& Run:Ledges)
            {
                const auto Key=Run.key;
                const double Start=(Key.axis==Source::Axis::Z?OriginX:0)+Key.along*Source::Cell;
                const double At=(Key.axis==Source::Axis::X?OriginX:0)+Key.line*Source::Cell;
                const FVector IntoLow=Along(Key.axis,Run.lowerSide,0.);
                for (const auto& Span:Run.spans)
                {
                    const FVector A=Along(Key.axis,At,Start+Span.from,Run.top);
                    const FVector B=Along(Key.axis,At,Start+Span.to,Run.top);
                    const FVector High=(A+IntoLow*10.).ComponentMax(B);
                    FVector Low=(A+IntoLow*10.).ComponentMin(B);
                    Low.Z=Run.bottom;
                    Collision((Low+High)*.5,High-Low);
                    Box(Low,FVector(High.X,High.Y,High.Z-1.2),EFinish::Paper,false);
                    Box(FVector(Low.X,Low.Y,High.Z-1.2),High,EFinish::Carpet,false);
                    CarpetBar(A+IntoLow*10.,B+IntoLow*10.,IntoLow);
                }
            }
        }

        bool ReadMezzanineKits()
        {
            for (std::size_t Index=0;Index<Tail::Kits.size();++Index)
            {
                const auto& Kit=Tail::Kits[Index];
                auto* Asset=FindKit(UTF8_TO_TCHAR(Kit.name.data()),UTF8_TO_TCHAR(Kit.asset.data()));
                if (!Asset)
                {
                    Out.Error=FString::Printf(TEXT("SP3 authored file room asset missing: %s"),UTF8_TO_TCHAR(Kit.name.data()));
                    return false;
                }
                MezzanineKits[Index]=Asset;
            }
            return true;
        }

        void IssueLocalProbe(const Tail::Probe& SourceProbe)
        {
            const FVector Centre=ToUE(SourceProbe.centre),Half=ToUE(SourceProbe.extent)*.5;
            auto& Probe=Out.LocalProbes.AddDefaulted_GetRef();
            Probe.Influence=FBox(Centre-Half,Centre+Half);
            Probe.Capture=ToUE(SourceProbe.eye);
            Probe.Resolution=SourceProbe.resolution;
            Probe.FarClipCm=FMath::Max(2000.,(Half*2.).Length());
        }

        void FileMezzanine()
        {
            Box(Tail::Gallery,EFinish::Carpet);
            for (const auto& Placement:Tail::Furniture())
            {
                const auto* Authored=Tail::FindKit(Placement.name);
                check(Authored);
                auto& Visible=Component<UStaticMeshComponent>();
                UStaticMesh* Asset=MezzanineKits[Authored-Tail::Kits.data()];
                Visible.SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Asset));
                const FTransform Pose(FRotator(0.,Placement.yaw,0.),ToUE(Placement.floor));
                Visible.SetRelativeTransform(Pose);
                Visible.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Visible.SetCanEverAffectNavigation(false);
                Visible.RegisterComponent();
                if (!Placement.body) continue;
                for (std::size_t Index=0;Index<Authored->bodyCount;++Index)
                {
                    const auto& Body=Tail::Bodies[Authored->firstBody+Index];
                    Collision(Pose.TransformPosition(ToUE(Body.centre)),ToUE(Body.size),Pose.GetRotation());
                }
            }
            // The gallery soffit lights are not on the default thirty-centimetre
            // north line. Preserve their actual source luminaire mount at 12.75m.
            for (int32 X=17250;X<=18150;X+=300) Troffer(X,250.,1275.-Source::TrofferNorthOffset);

            BuildSpiralGeometry(Tail::SpiralOffset,false);
            Box(Tail::SpiralLanding,EFinish::Carpet);
            for (const auto& Guard:Tail::Glass) Glass(ToUE(Guard.from),ToUE(Guard.to));
            for (const auto& Blocker:Tail::RelayBlockers) SpiralRelayBlocker(Blocker);

            Flight(Tail::Straight);
            Box(Tail::FlightLanding,EFinish::Carpet);
            Collision(ToUE((Tail::FlightBlocker.min+Tail::FlightBlocker.max)*.5),
                ToUE(Tail::FlightBlocker.max-Tail::FlightBlocker.min));
            const FVector A=ToUE(Tail::StraightGuard.from),B=ToUE(Tail::StraightGuard.to);
            const FVector Slope=B-A,Middle=(A+B)*.5;
            const double Length=Slope.Length();
            const auto Rotation=FRotationMatrix::MakeFromXZ(Slope,FVector::UpVector).ToQuat();
            const int32 Posts=FMath::Max(1,FMath::CeilToInt(Slope.Size2D()/120.));
            for (int32 Index=0;Index<=Posts;++Index)
            {
                const FVector Point=FMath::Lerp(A,B,double(Index)/Posts);
                Box(Point-FVector(2,2,0),Point+FVector(2,2,107),EFinish::Painted,false);
            }
            const auto SteelBar=[&](double Height,FVector Half)
            {
                Box(-Half,Half,EFinish::Painted,false,FTransform(Rotation,Middle+FVector(0,0,Height)));
            };
            SteelBar(104.5,FVector((Length+4.)*.5,2.5,2.5));
            SteelBar(53.,FVector(Length*.5,1.5,1.5));
            Collision(Middle+FVector(0,0,53.5),FVector(Length,5.,107.),Rotation);
        }

        void EasternPlateTail(const Tail::Plate& End)
        {
            for (const auto& WallPart:End.walls) Wall(WallPart);
            DryLedges(End.ledges,Tail::OriginX);
            for (const auto& Steps:End.flights) Flight(Steps);
        }

    public:
        FBuild(AActor& InOwner, USceneComponent& InRoot, FPlate& InOutput) : Owner(InOwner), Root(InRoot), Out(InOutput)
        {
            Mesh.EnableAttributes();
            Mesh.Attributes()->EnableMaterialID();
        }

        bool Run(FOptions Options)
        {
            for (const auto* Name : Finishes)
            {
                auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(ReadAsset<UMaterialInterface>(MaterialRoot,Name));
                if (!Material)
                {
                    Out.Error=FString::Printf(TEXT("SP3 authored material missing: %s"), Name);
                    return false;
                }
                Materials.Add(Material);
            }
            const TCHAR* Troffer=TEXT("Troffer/Models/Troffer_L03");
            TrofferHousing=FindKit(Troffer,TEXT("Troffer_L03_Housing_L0"));
            TrofferLens=FindKit(Troffer,TEXT("Troffer_L03_Lens"));
            Flange=FindKit(TEXT("Kit_RailPost_BaseFlange_Painted"),TEXT("Kit_RailPost_BaseFlange_Painted_Kit_RailPost_BaseFlange_LOD0"));
            Saddle=FindKit(TEXT("Kit_RailBracket_PostTop_Painted"),TEXT("Kit_RailBracket_PostTop_Painted_Kit_RailBracket_PostTop_LOD0"));
            EndCap=FindKit(TEXT("Kit_RailEnd_Cap_Painted"),TEXT("Kit_RailEnd_Cap_Painted_Kit_RailEnd_Cap_LOD0"));
            ShoeEnd=FindKit(TEXT("Kit_GlassShoe_EndCap"),TEXT("Kit_GlassShoe_EndCap_Kit_GlassShoe_EndCap_LOD0"));
            CableWhips=FindKit(TEXT("Kit_CableWhips"),TEXT("Kit_CableWhips_Kit_CableWhips_LOD0"));
            if (!TrofferHousing || !TrofferLens || !Flange || !Saddle || !EndCap || !ShoeEnd || !CableWhips)
            {
                Out.Error=TEXT("SP3 L03, CableWhips or imported guard fittings missing.");
                return false;
            }
            TrofferLensMaterial = FrontRoomsSurfaceBinding::PrepareForDraw(
                ReadAsset<UMaterialInterface>(MaterialRoot, TEXT("M_Troffer_L03_Lens")));
            const auto& Slots = TrofferLens->GetStaticMaterials();
            LensSlot = Slots.IndexOfByPredicate([](const FStaticMaterial& Slot)
            {
                static const FName AuthoredName(TEXT("LampOpt_L03_Lens"));
#if WITH_EDITORONLY_DATA
                if (Slot.ImportedMaterialSlotName == AuthoredName) return true;
#endif
                return Slot.MaterialSlotName == AuthoredName;
            });
            if (LensSlot == INDEX_NONE && Slots.Num() == 1) LensSlot = 0;
            if (!TrofferLensMaterial || LensSlot == INDEX_NONE ||
                !TrofferLensMaterial->GetCachedExpressionData().bHasPerInstanceCustomData)
            {
                Out.Error = TEXT("SP3 needs the imported L03 lens slot with its per-instance emissive material.");
                return false;
            }
            if (Options.bV4 && !ReadV4Kits()) return false;
            if (Options.bComputerRamp && !ReadComputerKits()) return false;
            const bool bMezz=Options.bFileMezzanine || Options.bF8FlatLid;
            const bool bLounge=Options.bSunkenLounge || bMezz;
            const bool bIslands=Options.bF7Islands || bLounge;
            const bool bEast=Options.bEasternTrainingBowl || bIslands;
            if (bEast && !ReadEasternKits()) return false;
            if (bIslands && !ReadF7Materials()) return false;
            if (bLounge && !ReadLoungeKits()) return false;
            if (bMezz && !ReadMezzanineKits()) return false;
            Out.Lighting = MakeShared<FLighting>(Options.FirstShadowOrdinal);
            const bool bSplit = Options.bSplitL || Options.bSpiral;
            Plate();
            V1();
            if (!MountV1Furniture()) return false;
            if (Options.bV2)
            {
                V2();
                if (!MountV2Relay()) return false;
            }
            else if (Options.bV4 || Options.bComputerRamp || bSplit || bEast) Out.Lighting->SkipShadowOrdinals(22);
            if (Options.bV4) V4();
            else if (Options.bComputerRamp || bSplit || bEast) Out.Lighting->SkipShadowOrdinals(12);
            if (Options.bComputerRamp) ComputerRamp();
            else if (bSplit || bEast) Out.Lighting->SkipShadowOrdinals(2);
            if (bSplit) SplitL(Options.bSpiral);
            else if (bEast) Out.Lighting->SkipShadowOrdinals(16);
            if (bIslands)
            {
                const auto IslandPlate=Islands::MakePlate();
                const TOptional<Tail::Plate> End=bMezz ? TOptional<Tail::Plate>(Tail::MakePlate(Options.bF8FlatLid)) : TOptional<Tail::Plate>();
                EasternTrainingBowl(&IslandPlate,bLounge,End.IsSet()?&End.GetValue():nullptr);
                F7Islands(IslandPlate);
                if (bLounge) SunkenLounge();
                if (End.IsSet())
                {
                    EasternPlateTail(End.GetValue());
                    FileMezzanine();
                    IssueLocalProbe(Tail::MezzProbe);
                    if (Options.bF8FlatLid) IssueLocalProbe(Tail::F8Probe);
                }
            }
            else if (bEast) EasternTrainingBowl(nullptr,false,nullptr);
            FrontRoomsGlassPane::Frame(Mesh,int32(EFinish::Glass));
            for (auto* Piece : FrontRoomsLumenShell::Mount(Root,Mesh,Materials)) Out.Components.Add(Piece);
            return true;
        }
    };
}

void FPlate::SetSpiralRelayBody(bool bEnabled)
{
    for (const auto& Entry : SpiralRelayBlockers)
        if (auto* Blocker=Entry.Get())
            Blocker->SetCollisionEnabled(bEnabled?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
}

void FPlate::Reset(AActor& Owner)
{
    for (auto& Reference : Components)
        if (auto* Component = Reference.Get())
        {
            Owner.RemoveInstanceComponent(Component);
            Component->DestroyComponent();
        }
    *this = FPlate{};
}

bool Build(AActor& Owner, USceneComponent& Root, FPlate& Output, FOptions Options)
{
    Output.Reset(Owner);
    return FBuild(Owner, Root, Output).Run(Options);
}
}
