#include "FrontRoomsRunFarShoreScene.h"
#include "Camera/CameraComponent.h"
#include "FrontRoomsStructuresWalker.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "FrontRoomsAuthoredReflection.h"
#include "Engine/World.h"
#include "FrontRoomsRunRecedeArt.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "../../../UnrealCore/FrontRoomsRunEndFarShoreCatalog.hpp"

namespace FrontRoomsRunFarShore
{
    namespace
    {
        FVector Cm(Source::Point P) { return FVector(P.z,P.x,P.y)*100.; }

        Source::Point Metres(FVector P)
        {
            return {static_cast<float>(P.Y / 100.),static_cast<float>(P.Z / 100.),static_cast<float>(P.X / 100.)};
        }

        UMaterialInterface* Surface(const TCHAR* Name)
        {
            const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Name,Name);
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
        }

        template<class T> T& Attach(AActor& Owner,USceneComponent& Parent,const FName Name,
                                    TArray<TWeakObjectPtr<USceneComponent>>& Owned)
        {
            auto* Part=NewObject<T>(&Owner,MakeUniqueObjectName(&Owner,T::StaticClass(),Name),RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetupAttachment(&Parent);
            Owned.Add(Part);
            return *Part;
        }

        struct FDrawMesh
        {
            UE::Geometry::FDynamicMesh3 Mesh;
            TArray<UMaterialInterface*> Materials;
            const FVector Datum;
            const bool bUseAuthoredDatum;

            explicit FDrawMesh(const FVector& InDatum,bool bExact=false)
                : Datum(InDatum),bUseAuthoredDatum(bExact)
            {
                Mesh.EnableAttributes();
                Mesh.Attributes()->EnableMaterialID();
            }

            void Quad(FVector A,FVector B,FVector C,FVector D,FVector Normal,UMaterialInterface& Material)
            {
                // Runtime mesh winding is opposite the geometric cross. UVs keep
                // the source metres at the rest position for a moving-local material.
                if (FVector::DotProduct(FVector::CrossProduct(B-A,C-A),Normal)>0.) Swap(B,D);
                FVector T=FVector::RightVector;
                if (FMath::Abs(Normal.Y)>.5) T=Normal.Y>0.?-FVector::ForwardVector:FVector::ForwardVector;
                if (Normal.X<-.5) T=-FVector::RightVector;
                const FVector Bitangent=FVector::CrossProduct(Normal,T);
                auto& Attr=*Mesh.Attributes();
                int32 P[4],UV[4],N[4];
                const FVector Points[]={A,B,C,D};
                for (int32 I=0;I<4;++I)
                {
                    P[I]=Mesh.AppendVertex(Points[I]);
                    const FVector At=(Points[I]+Datum)/100.;
                    if (bUseAuthoredDatum)
                    {
                        const auto Uv=Source::RestUv(Metres(Points[I]),Metres(Normal));
                        UV[I]=Attr.PrimaryUV()->AppendElement(FVector2f(Uv.u,1.f-Uv.v));
                    }
                    else UV[I]=Attr.PrimaryUV()->AppendElement(FVector2f(
                        FVector::DotProduct(At,T),1.-FVector::DotProduct(At,Bitangent)));
                    N[I]=Attr.PrimaryNormals()->AppendElement(FVector3f(Normal));
                }
                const int32 Slot=Materials.AddUnique(&Material);
                for (int32 I=1;I<=2;++I)
                {
                    const int32 Tri=Mesh.AppendTriangle(P[0],P[I],P[I+1]);
                    if (Tri<0) continue;
                    Attr.PrimaryUV()->SetTriangle(Tri,{UV[0],UV[I],UV[I+1]});
                    Attr.PrimaryNormals()->SetTriangle(Tri,{N[0],N[I],N[I+1]});
                    Attr.GetMaterialID()->SetScalarValue(Tri,Slot);
                }
            }

            void Box(const FBox& Bounds,UMaterialInterface& Material)
            {
                const FVector A=Bounds.Min,B=Bounds.Max;
                if ((B-A).GetMin()<.01) return;
                const FVector P000(A.X,A.Y,A.Z),P100(B.X,A.Y,A.Z),P110(B.X,B.Y,A.Z),P010(A.X,B.Y,A.Z);
                const FVector P001(A.X,A.Y,B.Z),P101(B.X,A.Y,B.Z),P111(B.X,B.Y,B.Z),P011(A.X,B.Y,B.Z);
                Quad(P001,P101,P111,P011,FVector::UpVector,Material);
                Quad(P000,P100,P110,P010,FVector::DownVector,Material);
                Quad(P100,P101,P111,P110,FVector::ForwardVector,Material);
                Quad(P000,P001,P011,P010,FVector::BackwardVector,Material);
                Quad(P010,P011,P111,P110,FVector::RightVector,Material);
                Quad(P000,P001,P101,P100,FVector::LeftVector,Material);
            }

            void Add(const Source::Piece& Piece,UMaterialInterface& Material)
            {
                const auto& V=Piece.vertices;
                if (Piece.shape==Source::Shape::Box) Box(FBox(Cm(V[0]),Cm(V[1])),Material);
                else Quad(Cm(V[0]),Cm(V[1]),Cm(V[2]),Cm(V[3]),Cm(Piece.normal).GetSafeNormal(),Material);
            }

            void Commit(AActor& Owner,USceneComponent& Parent,const TCHAR* Name,bool bShadows,
                        TArray<TWeakObjectPtr<USceneComponent>>& Owned)
            {
                if (Mesh.TriangleCount()==0) return;
                auto& Draw=Attach<UDynamicMeshComponent>(Owner,Parent,FName(Name),Owned);
                Draw.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                Draw.SetGenerateOverlapEvents(false);
                Draw.SetCanEverAffectNavigation(false);
                Draw.SetCastShadow(bShadows);
                Draw.ConfigureMaterialSet(Materials);
                Draw.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
                Draw.SetMesh(MoveTemp(Mesh));
                Draw.RegisterComponent();
            }
        };

        UStaticMeshComponent& RenderBox(AActor& Owner,USceneComponent& Parent,UStaticMesh& Cube,UMaterialInterface& Material,
            const TCHAR* Name,Source::Point A,Source::Point B,bool bShadows,TArray<TWeakObjectPtr<USceneComponent>>& Owned)
        {
            auto& Draw=Attach<UStaticMeshComponent>(Owner,Parent,FName(Name),Owned);
            Draw.SetStaticMesh(&Cube);
            Draw.SetMaterial(0,&Material);
            Draw.SetRelativeLocation((Cm(A)+Cm(B))*.5);
            Draw.SetRelativeScale3D((Cm(B)-Cm(A))/100.);
            Draw.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Draw.SetCanEverAffectNavigation(false);
            Draw.SetCastShadow(bShadows);
            Draw.RegisterComponent();
            return Draw;
        }

        UBoxComponent& PhysicsBox(AActor& Owner,USceneComponent& Parent,const TCHAR* Name,Source::Point A,Source::Point B,
                                  TArray<TWeakObjectPtr<USceneComponent>>& Owned)
        {
            auto& Box=Attach<UBoxComponent>(Owner,Parent,FName(Name),Owned);
            Box.SetRelativeLocation((Cm(A)+Cm(B))*.5);
            Box.SetBoxExtent((Cm(B)-Cm(A))*.5);
            Box.SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
            Box.SetGenerateOverlapEvents(false);
            Box.SetCanEverAffectNavigation(false);
            Box.RegisterComponent();
            return Box;
        }
    }

    FState::FSnapshot::FSnapshot(USceneComponent& Source)
        : Component(&Source),Parent(Source.GetAttachParent()),Relative(Source.GetRelativeTransform()),
          Socket(Source.GetAttachSocketName()),bVisible(Source.GetVisibleFlag())
    {}

    void FState::FSnapshot::Restore() const
    {
        if (auto* Part=Component.Get())
        {
            if (auto* OriginalParent=Parent.Get())
            {
                if (Part->GetAttachParent()!=OriginalParent || Part->GetAttachSocketName()!=Socket)
                    Part->AttachToComponent(OriginalParent,FAttachmentTransformRules::KeepRelativeTransform,Socket);
            }
            Part->SetRelativeTransform(Relative,false,nullptr,ETeleportType::TeleportPhysics);
            Part->SetVisibility(bVisible);
        }
    }

    USceneComponent& BuildFireFrame(AActor& Owner,USceneComponent& Root,UStaticMesh& Cube,FName Name,float Z,
        UMaterialInterface& Upper,UMaterialInterface& Lower,UMaterialInterface& Bronze,UMaterialInterface& Enamel,
        UMaterialInterface& Stainless,TArray<TWeakObjectPtr<USceneComponent>>& Owned,
        TArray<TWeakObjectPtr<UPrimitiveComponent>>* CarriedSolids)
    {
        auto& Frame=Attach<USceneComponent>(Owner,Root,Name,Owned);
        Frame.RegisterComponent();
        const auto Box=[&](const TCHAR* Name,Source::Point A,Source::Point B,
                            UMaterialInterface& Material,bool bSolid,bool bShadows=true)
        {
            RenderBox(Owner,Frame,Cube,Material,Name,A,B,bShadows,Owned);
            if (bSolid)
            {
                auto& Solid=PhysicsBox(Owner,Frame,Name,A,B,Owned);
                if (CarriedSolids) CarriedSolids->Add(&Solid);
            }
        };
        Box(TEXT("SP7FDWestJamb"),{-1.42f,0.f,Z-.08f},{-1.f,2.9f,Z+.08f},Upper,true);
        Box(TEXT("SP7FDEastJamb"),{1.f,0.f,Z-.08f},{1.42f,2.9f,Z+.08f},Upper,true);
        Box(TEXT("SP7FDHeader"),{-1.f,2.1f,Z-.08f},{1.f,2.9f,Z+.08f},Upper,true);
        for (const float Face : {-.082f,.082f})
        {
            Box(TEXT("SP7FDWestBand"),{-1.42f,0.f,Z+Face-.001f},{-1.06f,1.2f,Z+Face+.001f},Lower,false);
            Box(TEXT("SP7FDEastBand"),{1.06f,0.f,Z+Face-.001f},{1.42f,1.2f,Z+Face+.001f},Lower,false);
        }
        Box(TEXT("SP7FDWestBronze"),{-1.06f,0.f,Z-.1f},{-.996f,2.16f,Z+.1f},Bronze,false);
        Box(TEXT("SP7FDEastBronze"),{.996f,0.f,Z-.1f},{1.06f,2.16f,Z+.1f},Bronze,false);
        Box(TEXT("SP7FDTransom"),{-1.06f,2.096f,Z-.1f},{1.06f,2.16f,Z+.1f},Bronze,false);
        Box(TEXT("SP7FDWestOpenLeaf"),{-1.045f,0.f,Z-1.08f},{-1.f,2.08f,Z-.1f},Enamel,true,false);
        Box(TEXT("SP7FDEastOpenLeaf"),{1.f,0.f,Z-1.08f},{1.045f,2.08f,Z-.1f},Enamel,true,false);
        for (const float Sign : {-1.f,1.f})
        {
            const float Magnet=Sign*1.385f,Post=Sign*1.35f,Leaf=Sign*1.045f;
            Box(TEXT("SP7FDHoldOpenMagnet"),{Magnet-.035f,1.86f,Z-.99f},{Magnet+.035f,1.94f,Z-.91f},Stainless,false);
            Box(TEXT("SP7FDHoldOpenPost"),{Post-.015f,1.885f,Z-.965f},{Post+.015f,1.915f,Z-.935f},Stainless,false);
            Box(TEXT("SP7FDHoldOpenArm"),{FMath::Min(Post,Leaf),1.885f,Z-.965f},
                {FMath::Max(Post,Leaf),1.915f,Z-.935f},Stainless,false);
        }
        return Frame;
    }

    bool FState::Build(AActor& Owner,USceneComponent& Root,run_recede_art::FAssembly& Assembly,
        UStaticMesh& Cube,UBoxComponent& InGoal,Source::Range InLength,
        TConstArrayView<FLining> Lining,TConstArrayView<USceneComponent*> CellObjects)
    {
        if (bBuilt) return true;
        auto* HeadNode=Assembly.HeadRoot();
        if (!HeadNode || Lining.IsEmpty() || CellObjects.IsEmpty()) return false;
        auto* Mortar=Surface(TEXT("RunB_BlockMortar"));
        auto* Block=Surface(TEXT("RunB_BlockCore"));
        auto* Deck=Surface(TEXT("Stair_Slab"));
        auto* Stainless=Surface(TEXT("Prop_StainlessSatin"));
        auto* Galv=Surface(TEXT("RunB_GalvSteel"));
        auto* Chalk=Surface(TEXT("Chalk_Blue"));
        auto* Dark=Surface(TEXT("Prop_SteelBlack"));
        auto* Bronze=Surface(TEXT("Prop_SteelBrown"));
        auto* Enamel=Surface(TEXT("Door_Enamel"));
        auto* Lower=Surface(TEXT("RunB_BlockLower"));
        auto* Upper=Surface(TEXT("RunB_BlockUpper"));
        auto* Rubber=Surface(TEXT("Prop_Rubber"));
        if (!Mortar || !Block || !Deck || !Stainless || !Galv || !Chalk || !Dark ||
            !Bronze || !Enamel || !Lower || !Upper || !Rubber) return false;

        Corridor=&Root;
        Head=HeadNode;
        Goal=&InGoal;
        Length=InLength;
        Cycle.ResetRoom(Length,Source::Cycle::Arrival.z);
        auto& Moving=Attach<USceneComponent>(Owner,Root,TEXT("FarShoreIsland"),Owned);
        Island=&Moving;
        Moving.RegisterComponent();

        struct FFinishPair { UMaterialInterface* Fixed; UMaterialInterface* Moving; };
        TMap<UMaterialInterface*,FFinishPair> Finishes;
        bool bReady=true;
        for (const FLining& Item : Lining)
        {
            auto* Original=Item.Stock?Item.Stock->GetMaterial(0):nullptr;
            if (!Original || !Item.Bounds.IsValid) { Shutdown(); return false; }
            if (Finishes.Contains(Original)) continue;
            FString Asset=Original->GetName();
            if (!Asset.RemoveFromStart(TEXT("M_"))) { bReady=false; break; }
            auto* Fixed=LoadFinish(Asset,TEXT("Fixed"));
            auto* MovingMaterial=LoadFinish(Asset,TEXT("Moving"));
            if (!Fixed || !MovingMaterial) { bReady=false; break; }
            Finishes.Add(Original,{Fixed,MovingMaterial});
        }
        UMaterialInterface* RawFinishes[]={
            LoadFinish(TEXT("RunB_BlockMortar"),TEXT("Raw")),
            LoadFinish(TEXT("RunB_BlockCore"),TEXT("Block0")),
            LoadFinish(TEXT("RunB_BlockCore"),TEXT("Block1")),
            LoadFinish(TEXT("RunB_BlockCore"),TEXT("Block2")),
            LoadFinish(TEXT("RunB_BlockCore"),TEXT("Slab")),
            LoadFinish(TEXT("Stair_Slab"),TEXT("Deck"))};
        for (auto* Finish : RawFinishes) bReady &= Finish!=nullptr;
        const auto RootOrigin=Root.GetComponentLocation();
        const FVector ReferenceWorld=bReady?Cm(Source::SourceSite):RootOrigin;
        const FVector Datum=Root.GetComponentQuat().UnrotateVector(ReferenceWorld);
        const FVector Offset=ReferenceWorld-RootOrigin;
        const auto Instance=[&](UMaterialInterface& Base,bool bMoving) -> UMaterialInterface*
        {
            auto* Material=UMaterialInstanceDynamic::Create(&Base,&Owner);
            Material->SetVectorParameterValue(ProjectOffset,FLinearColor(Offset.X,Offset.Y,Offset.Z,0.f));
            if (bMoving) MovingSurfaces.Add(Material);
            return Material;
        };
        if (bReady)
        {
            for (auto& Entry : Finishes)
            {
                Entry.Value.Fixed=Instance(*Entry.Value.Fixed,false);
                Entry.Value.Moving=Instance(*Entry.Value.Moving,true);
            }
            for (auto*& Finish : RawFinishes) Finish=Instance(*Finish,false);
        }
        FDrawMesh Raw(Datum,bReady), FixedCollar(Datum,bReady), MovingCollar(Datum,bReady);
        UMaterialInterface* Palette[]={Mortar,Block,Block,Block,Block,Deck,Stainless,Galv,Chalk,Dark,Mortar};
        if (bReady) for (int32 I=0;I<UE_ARRAY_COUNT(RawFinishes);++I) Palette[I]=RawFinishes[I];
        for (const Source::Piece& Piece : Source::BuildGeometry())
        {
            auto& Batch=Piece.part==Source::Part::RawShell?Raw:
                Piece.attachment==Source::Attachment::Fixed?FixedCollar:MovingCollar;
            Batch.Add(Piece,*Palette[static_cast<uint8>(Piece.finish)]);
        }
        Raw.Commit(Owner,Root,TEXT("FarShoreRawShell"),true,Owned);
        FixedCollar.Commit(Owner,Root,TEXT("FarShoreFixedCollar"),false,Owned);
        MovingCollar.Commit(Owner,Moving,TEXT("FarShoreMovingCollar"),false,Owned);

        FDrawMesh Near(Datum,bReady), IslandLining(Datum,bReady);
        const double Joint=static_cast<double>(Source::Joint)*100.;
        for (const FLining& Item : Lining)
        {
            UMaterialInterface* Material=Item.Stock?Item.Stock->GetMaterial(0):nullptr;
            if (!Material || !Item.Bounds.IsValid) { Shutdown(); return false; }
            auto* Fixed=bReady?Finishes.FindChecked(Material).Fixed:Material;
            auto* MovingMaterial=bReady?Finishes.FindChecked(Material).Moving:Material;
            const FVector A=Item.Bounds.Min,B=Item.Bounds.Max;
            if (A.X<Joint-.1)
                Near.Box(FBox(A,FVector(FMath::Min(B.X,Joint),B.Y,B.Z)),*Fixed);
            if (B.X>Joint+.1)
                IslandLining.Box(FBox(FVector(Joint,FMath::Max(A.Y,-146.),A.Z),
                    FVector(FMath::Min(B.X,2700.),FMath::Min(B.Y,146.),FMath::Min(B.Z,300.))),*MovingMaterial);
            StockLining.Emplace(*Item.Stock);
        }
        Near.Commit(Owner,Root,TEXT("FarShoreNearLining"),true,Owned);
        IslandLining.Commit(Owner,Moving,TEXT("FarShoreIslandLining"),true,Owned);

        for (const auto& Part : Assembly.GetParts())
        {
            using Kind=run_recede_art::EPart;
            if (Part.Kind==Kind::Track || Part.Kind==Kind::TrackStop || Part.Kind==Kind::FloorSlot || Part.Kind==Kind::MagnetHolder)
                if (auto* Mesh=Part.Mesh.Get()) StockHardware.Emplace(*Mesh);
        }
        for (const float Sign : {-1.f,1.f})
        {
            const float X=Sign*(1.42f-.025f);
            RenderBox(Owner,Moving,Cube,*Stainless,TEXT("FarShoreMovingGoalMagnet"),
                {X-.025f,1.96f,26.80f},{X+.025f,2.08f,26.88f},false,Owned);
            const float Edge=Sign*1.41f;
            auto& Sweep=RenderBox(Owner,*HeadNode,Cube,*Rubber,TEXT("FarShoreSideSweep"),
                {Edge-.01f,0.f,-.03f},{Edge+.01f,2.88f,.03f},false,Owned);
            SideSweeps.Add(&Sweep);
        }
        RenderBox(Owner,*HeadNode,Cube,*Rubber,TEXT("FarShoreTopSweep"),
            {-1.40f,2.88f,-.03f},{1.40f,2.90f,.03f},false,Owned);

        auto& FD1=BuildFireFrame(Owner,Root,Cube,TEXT("FarShoreFD1"),9.f,
            *Upper,*Lower,*Bronze,*Enamel,*Stainless,Owned);
        FireFrames.Add(&FD1);
        auto& FD2=BuildFireFrame(Owner,Root,Cube,TEXT("FarShoreFD2"),18.f,
            *Upper,*Lower,*Bronze,*Enamel,*Stainless,Owned,&FrameSolids);
        FireFrames.Add(&FD2);
        Carried.Emplace(FD2);
        for (USceneComponent* Cell : CellObjects)
        {
            if (!Cell || !Cell->GetAttachParent()) { Shutdown(); return false; }
            Carried.Emplace(*Cell);
        }

        auto& LowBlind=RenderBox(Owner,Root,Cube,*Lower,TEXT("FarShoreBlindLower"),
            {-.5f,0.f,42.12f},{.5f,1.2f,42.24f},true,Owned);
        auto& HighBlind=RenderBox(Owner,Root,Cube,*Upper,TEXT("FarShoreBlindUpper"),
            {-.5f,1.2f,42.12f},{.5f,2.1f,42.24f},true,Owned);
        auto& BlindCollision=PhysicsBox(Owner,Root,TEXT("FarShoreBlindCollision"),
            {-.5f,0.f,42.12f},{.5f,2.1f,42.24f},Owned);
        Blind={&LowBlind,&HighBlind,&BlindCollision};
        RenderBox(Owner,Root,Cube,*Bronze,TEXT("FarShoreHallCasingLeft"),
            {-.56f,0.f,42.26f},{-.5f,2.16f,42.30f},false,Owned);
        RenderBox(Owner,Root,Cube,*Bronze,TEXT("FarShoreHallCasingRight"),
            {.5f,0.f,42.26f},{.56f,2.16f,42.30f},false,Owned);
        RenderBox(Owner,Root,Cube,*Bronze,TEXT("FarShoreHallCasingHead"),
            {-.56f,2.1f,42.26f},{.56f,2.16f,42.30f},false,Owned);
        RenderBox(Owner,Root,Cube,*Stainless,TEXT("FarShoreHallReturnPlate"),
            {2.55f,0.f,49.05f},{3.45f,.02f,49.95f},false,Owned);
        AttachCarried();
        if (!Presentation.Build(Owner,Root))
            UE_LOG(LogTemp, Warning, TEXT("SP7 Far Shore lights require the optional RunFarShoreOpticsOnly material bake."));
        Presentation.Reset(Cycle);
        constexpr TCHAR RootPath[]=TEXT("/Game/FrontRooms/RuntimeMaterials/RunFarShore/");
        const auto Probe=[&](const TCHAR* Name)
        {
            const FString Path=FString(RootPath)+Name+TEXT(".")+Name;
            return LoadObject<UTextureCube>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
        };
        ReflectionLevel0.Reset(Probe(TEXT("T_FarShore_Level0")));
        ReflectionDead.Reset(Probe(TEXT("T_FarShore_DeadLamp")));
        if (ReflectionLevel0.IsValid() && ReflectionDead.IsValid())
        {
#if WITH_EDITOR
            ReflectionLevel0->BlockOnAnyAsyncBuild();
            ReflectionDead->BlockOnAnyAsyncBuild();
#endif
            auto& Volume=Attach<UPostProcessComponent>(Owner,Root,TEXT("FarShoreAuthoredReflection"),Owned);
            if (auto* Material=FrontRoomsAuthoredReflection::Bind(Volume,*ReflectionLevel0.Get(),Source::ReflectionLinear))
            {
                ReflectionMaterial=Material;
                Volume.bUnbound=true;
                Volume.Priority=6.f;
                // This isolated view replaces Lumen's mirror-trace contribution.
                // Exposure and diffuse GI retain the owning map's settings.
                Volume.Settings.bOverride_ReflectionMethod=true;
                Volume.Settings.ReflectionMethod=EReflectionMethod::None;
                Volume.RegisterComponent();
            }
        }
        bBuilt=true;
        Apply();
        return true;
    }

    void FState::AttachCarried()
    {
        for (const FSnapshot& State : StockLining)
            if (auto* Part=State.Component.Get()) Part->SetVisibility(false);
        for (const FSnapshot& State : StockHardware)
            if (auto* Part=State.Component.Get()) Part->SetVisibility(false);
        if (auto* Root=Island.Get())
            for (const FSnapshot& State : Carried)
                if (auto* Part=State.Component.Get())
                    Part->AttachToComponent(Root,FAttachmentTransformRules::KeepWorldTransform);
    }

    void FState::RestoreCarried()
    {
        for (const FSnapshot& State : Carried) State.Restore();
        if (auto* Root=Island.Get()) Root->SetRelativeLocation(FVector::ZeroVector);
        for (const FSnapshot& State : StockLining) State.Restore();
        for (const FSnapshot& State : StockHardware) State.Restore();
    }

    void FState::Apply()
    {
        if (auto* Root=Island.Get()) Root->SetRelativeLocation(Cm({0,0,Cycle.Displacement()}));
        if (auto* Root=Head.Get()) Root->SetRelativeLocation(Cm({0,0,Cycle.HeadLine()}));
        for (auto& Sweep : SideSweeps)
            if (auto* Mesh=Sweep.Get()) Mesh->SetRelativeScale3D(Cycle.UsesNarrowSweeps()?FVector(.05,.012,2.88):FVector(.06,.02,2.88));
        if (auto* Panel=Goal.Get(); Panel && Panel->GetAttachParent())
            Panel->GetAttachParent()->SetRelativeRotation(FRotator(0.,90.+Cycle.GoalYaw(),0.));
        for (auto& Entry : MovingSurfaces)
            if (auto* Material=Entry.Get()) Material->SetScalarParameterValue(MacroScale,Cycle.MovingMacro());
        const bool bClosed=Cycle.BlindClosed();
        for (auto& Part : Blind)
            if (auto* Component=Part.Get())
            {
                if (Component->GetVisibleFlag()!=bClosed) Component->SetVisibility(bClosed);
                if (auto* Box=Cast<UBoxComponent>(Component))
                {
                    const auto Collision=bClosed?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision;
                    if (Box->GetCollisionEnabled()!=Collision) Box->SetCollisionEnabled(Collision);
                }
            }
    }

    bool FState::IsBlindPhysical() const
    {
        for (const auto& Part : Blind)
            if (const auto* Box=Cast<UBoxComponent>(Part.Get()))
                return Box->GetCollisionEnabled()!=ECollisionEnabled::NoCollision;
        return false;
    }

    Source::Point FState::Feet(const APlayerController& Player) const
    {
        const APawn* Pawn=Player.GetPawn();
        if (!Pawn || !Corridor.IsValid()) return Source::Cycle::Arrival;
        const FVector Foot=Pawn->GetActorLocation()-FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
        return Metres(Corridor->GetComponentTransform().InverseTransformPosition(Foot));
    }

    namespace
    {
        void ReadWalkerView(APlayerController& Player,FVector& Eye,FRotator& Rotation)
        {
            if (const auto* Walker=Cast<AFrontRoomsStructuresWalker>(Player.GetPawn()))
                if (auto* Camera=Walker->FrontRoomsCamera.Get())
                {
                    // The camera manager's last rendered view can predate this frame's FD1 crossing.
                    FMinimalViewInfo View;
                    Camera->GetCameraView(0.f,View);
                    Eye=View.Location;
                    Rotation=View.Rotation;
                    return;
                }
            Player.GetPlayerViewPoint(Eye,Rotation);
        }
    }

    void FState::ConfigureAlarm(Source::Look InLook,float NearHead,float FarHead)
    {
        Look=InLook;
        AlarmLighting=Source::IslandAlarm({NearHead,FarHead});
    }

    void FState::UpdateReflection(float CameraZ)
    {
        const auto Selected=Source::ReflectionAt(Cycle.CurrentAlarm(),Cycle.AlarmClock(),Look,CameraZ,Cycle.GapAmbient());
        if (Selected==Reflection) return;
        Reflection=Selected;
        auto* Cube=Selected==Source::Reflection::DeadLamp?ReflectionDead.Get():ReflectionLevel0.Get();
        if (auto* Material=ReflectionMaterial.Get(); Material && Cube)
            FrontRoomsAuthoredReflection::Update(*Material,*Cube,Source::ReflectionLinear);
    }

    void FState::Tick(float Delta,APlayerController& Player,bool bReduce,int32 EffectiveLook)
    {
        if (!bBuilt || !Player.GetPawn() || !Corridor.IsValid()) return;
        FVector Eye;
        FRotator View;
        ReadWalkerView(Player,Eye,View);
        const auto Local=Corridor->GetComponentTransform();
        const double Dot=FVector::DotProduct(Local.InverseTransformVectorNoScale(View.Vector()),FVector::ForwardVector);
        const float Degrees=static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot,-1.,1.))));
        const int32 FrameLook=EffectiveLook==INDEX_NONE?static_cast<int32>(Look):EffectiveLook;
        const auto Events=Cycle.Tick({Delta,Degrees,Feet(Player),FrameLook,bReduce});
        const auto Camera=Metres(Local.InverseTransformPosition(Eye));
        Cycle.SampleAmbient(Camera);
        AlarmLighting.Update({Cycle.CurrentAlarm(),Look,Delta,Cycle.AlarmClock(),Cycle.Displacement(),Cycle.Speed(),
            Cycle.FinalSeatTime(),Cycle.Waiting() || Cycle.HeadMoving(),bReduce});
        UpdateReflection(Camera.z);
        Presentation.Tick(Delta,Cycle,Events,bReduce);
        Apply();
    }

    void FState::PressAlarm()
    {
        if (bBuilt) Cycle.PressAlarm();
    }

    void FState::ToggleGate()
    {
        if (bBuilt) Cycle.ToggleGate();
    }

    bool FState::PawnInsideRestored(const APlayerController& Player,bool bFrameMoved,bool bBlindOpened) const
    {
        const auto* Walker=Cast<ACharacter>(Player.GetPawn());
        const auto* Capsule=Walker?Walker->GetCapsuleComponent():nullptr;
        if (!Capsule || Capsule->GetCollisionEnabled()==ECollisionEnabled::NoCollision) return false;
        const float Radius=FMath::Max(5.f,Capsule->GetScaledCapsuleRadius()-2.f);
        const auto Shape=FCollisionShape::MakeCapsule(Radius,Capsule->GetScaledCapsuleHalfHeight());
        const auto Overlaps=[&](const auto& Weak)
        {
            const auto* Piece=Weak.Get();
            return Piece && Piece->GetCollisionEnabled()!=ECollisionEnabled::NoCollision &&
                Piece->OverlapComponent(Capsule->GetComponentLocation(),Capsule->GetComponentQuat(),Shape);
        };
        return (bFrameMoved && FrameSolids.ContainsByPredicate(Overlaps)) || (bBlindOpened && Blind.ContainsByPredicate(Overlaps));
    }

    void FState::ReturnToEntrance(APlayerController& Player)
    {
        if (APawn* Pawn=Player.GetPawn(); Pawn && Corridor.IsValid())
        {
            if (auto* Walker=Cast<ACharacter>(Pawn)) Walker->GetCharacterMovement()->StopMovementImmediately();
            const auto Pose=Corridor->GetComponentTransform();
            const auto Rotation=Pose.Rotator();
            const FVector Centre=Cm(Source::Cycle::Arrival)+FVector::UpVector*Pawn->GetSimpleCollisionHalfHeight();
            Pawn->SetActorLocationAndRotation(Pose.TransformPosition(Centre),Rotation,false,nullptr,ETeleportType::TeleportPhysics);
            Player.SetControlRotation(Rotation);
            Cycle.Arrived(Source::Cycle::Arrival.z);
        }
    }

    void FState::ResetRoom(APlayerController& Player)
    {
        if (!bBuilt) return;
        const bool bFrameMoved=Cycle.Displacement()!=0.f, bBlindOpened=!Cycle.BlindClosed();
        const float Travel=Feet(Player).z;
        RestoreCarried();
        const bool bReturn=Cycle.ResetRoom(Length,Travel);
        AlarmLighting.Reset();
        UpdateReflection(Travel);
        Presentation.Reset(Cycle);
        AttachCarried();
        Apply();
        if (bReturn || PawnInsideRestored(Player,bFrameMoved,bBlindOpened)) ReturnToEntrance(Player);
    }

    void FState::SeedArrival(const APlayerController& Player)
    {
        if (bBuilt) Cycle.Arrived(Feet(Player).z);
    }

    bool FState::UseGoal(APlayerController& Player)
    {
        if (!bBuilt || !Goal.IsValid() || !Player.GetPawn()) return false;
        FVector Eye;
        FRotator View;
        ReadWalkerView(Player,Eye,View);
        FHitResult Hit;
        UWorld* World=Player.GetWorld();
        if (World && World->LineTraceSingleByChannel(Hit,Eye,Eye+View.Vector()*240.,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(FarShoreGoal),false,Player.GetPawn())) && Hit.GetComponent()==Goal.Get())
        {
            if (Cycle.TryGoal()) Apply();
            return true;
        }
        return false;
    }

    void FState::Shutdown()
    {
        Presentation.Shutdown();
        MovingSurfaces.Reset();
        ReflectionMaterial.Reset();
        ReflectionLevel0.Reset();
        ReflectionDead.Reset();
        Reflection=Source::Reflection::Level0;
        RestoreCarried();
        if (auto* Root=Head.Get()) Root->SetRelativeLocation(Cm({0,0,Source::Rest}));
        if (auto* Panel=Goal.Get(); Panel && Panel->GetAttachParent())
            Panel->GetAttachParent()->SetRelativeRotation(FRotator(0.,90.,0.));
        for (int32 I=Owned.Num()-1;I>=0;--I)
            if (auto* Part=Owned[I].Get()) Part->DestroyComponent();
        Owned.Reset();
        Blind.Reset();
        FrameSolids.Reset();
        SideSweeps.Reset();
        FireFrames.Reset();
        StockLining.Reset();
        StockHardware.Reset();
        Carried.Reset();
        Corridor.Reset();
        Island.Reset();
        Head.Reset();
        Goal.Reset();
        bBuilt=false;
    }
}
