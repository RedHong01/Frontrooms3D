#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStationBusinessHoursArt.h"
#include "FrontRoomsStationEnvironment.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "UDynamicMesh.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationRoomTrimTest, "FrontRooms.Station.RoomTrim",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationRoomTrimTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create the real station assembly test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Station assembly actor"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FFrontRoomsStationEnvironmentData Data;
    FFrontRoomsStationEnvironment Station;
    FString Error;
    if (!TestTrue(TEXT("The real upper station mounts with its original materials"),
        FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Data, Error) &&
        BuildFrontRoomsStationEnvironment(*Owner, *Root, Data, FIntPoint(5, -7), Station)))
    {
        if (!Error.IsEmpty()) AddError(Error);
        return false;
    }
    ON_SCOPE_EXIT { DestroyFrontRoomsStationEnvironment(*Owner, Station); };

    struct FPart
    {
        const TCHAR* Tag;
        const TCHAR* Material;
        int32 Vertices;
        int32 Triangles;
        bool bShadows;
    };
    struct FEntrancePart
    {
        const TCHAR* Tag;
        const TCHAR* Material;
        FVector Center;
        FVector Size;
    };
    const FEntrancePart Entrance[] {
        {TEXT("FrontRooms.Station.StaticEntranceLeaf"), TEXT("M_Door_Veneer"), {-2089.5, 2190., 131.}, {5., 112., 262.}},
        {TEXT("FrontRooms.Station.StaticEntranceJamb"), TEXT("M_Cove_Base"), {-2091., 2126.5, 133.}, {2., 7., 266.}},
        {TEXT("FrontRooms.Station.StaticEntranceLeaf"), TEXT("M_Door_Veneer"), {-2089.5, 2310., 131.}, {5., 112., 262.}},
        {TEXT("FrontRooms.Station.StaticEntranceJamb"), TEXT("M_Cove_Base"), {-2091., 2373.5, 133.}, {2., 7., 266.}},
        {TEXT("FrontRooms.Station.StaticEntranceHead"), TEXT("M_Cove_Base"), {-2091., 2250., 269.5}, {2., 254., 7.}}
    };
    for (const auto& Weak : Station.Components)
        if (const auto* Component = Weak.Get())
            for (const auto& Source : Entrance)
                TestFalse(TEXT("Independent station preview retains its original geometry"),
                    Component->ComponentHasTag(FName(Source.Tag)));

    constexpr FPart Expected[] {
        {TEXT("FrontRooms.Station.CrashRail"), TEXT("M_Station_CrashRail"), 396, 162, true},
        {TEXT("FrontRooms.Station.Base"), TEXT("M_Station_Base"), 306, 126, false},
        {TEXT("FrontRooms.Station.FloorBorder"), TEXT("M_Station_FloorBorder"), 28, 14, false}
    };
    for (const auto& Source : Expected)
    {
        UDynamicMeshComponent* Trim = nullptr;
        int32 Instances = 0;
        for (const auto& Weak : Station.Components)
            if (auto* Part = Cast<UDynamicMeshComponent>(Weak.Get()); Part && Part->ComponentHasTag(FName(Source.Tag)))
            {
                Trim = Part;
                ++Instances;
            }
        if (!TestTrue(*FString::Printf(TEXT("Exactly one native render batch for %s"), Source.Tag), Instances == 1 && Trim)) continue;
        const auto& Mesh = Trim->GetDynamicMesh()->GetMeshRef();
        const auto* Material = Trim->GetMaterial(0);
        TestTrue(TEXT("The exact original trim surface is assigned to the actual primitive"),
            Trim->IsRegistered() && Material && Material->GetFName() == FName(Source.Material));
        TestEqual(TEXT("Original mesh vertex count"), Mesh.VertexCount(), Source.Vertices);
        TestEqual(TEXT("Original mesh triangle count"), Mesh.TriangleCount(), Source.Triangles);
        TestTrue(TEXT("The rail alone casts shadows; all three parts are render-only"),
            Trim->CastShadow == Source.bShadows && Trim->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
            !Trim->GetGenerateOverlapEvents());
        const auto* Attributes = Mesh.Attributes();
        if (!TestTrue(TEXT("Use original planar metre UVs and preserved normals"),
            Attributes && Attributes->PrimaryUV() && Attributes->PrimaryNormals())) continue;
        const auto* UV = Attributes->PrimaryUV();
        const auto* Normals = Attributes->PrimaryNormals();
        for (const int32 Triangle : Mesh.TriangleIndicesItr())
        {
            const auto Corners = Mesh.GetTriangle(Triangle);
            const auto Overlay = Normals->GetTriangle(Triangle);
            const FVector Face = FVector::CrossProduct(Mesh.GetVertex(Corners.B) - Mesh.GetVertex(Corners.A),
                Mesh.GetVertex(Corners.C) - Mesh.GetVertex(Corners.A));
            TestTrue(TEXT("Source-facing normal and native raster winding agree"),
                (Face | FVector(Normals->GetElement(Overlay.A))) < 0.);
        }

        if (FCString::Strcmp(Source.Material, TEXT("M_Station_FloorBorder")) == 0)
        {
            TestTrue(TEXT("The floor band follows the mapped southern data wall and sits above the field"),
                Mesh.GetVertex(0).Equals(FVector(-2092., 1508., .4), .003) &&
                Mesh.GetVertex(1).Equals(FVector(-2061.5, 1508., .4), .003));
            const FVector2f OriginUV = UV->GetElement(0);
            TestTrue(TEXT("The border UV uses its signed map coordinates with the native V convention"),
                OriginUV.Equals(FVector2f(15.08f, 21.92f), .0001f));
            TestTrue(TEXT("Every vertex of the VCT border lies four millimetres above the hall field"),
                FMath::IsNearlyEqual(Mesh.GetBounds().Min.Z, .4, .0001) &&
                FMath::IsNearlyEqual(Mesh.GetBounds().Max.Z, .4, .0001));
        }
    }
    if (!TestTrue(TEXT("Explicitly build the authored borrowed-strip phase"),
        BuildFrontRoomsStationEnvironment(*Owner, *Root, Data, FIntPoint(5, -7), Station, true) &&
        Station.RoomTrim.IsLinerActive())) return false;

    TArray<UStaticMeshComponent*> Panels;
    TArray<UStaticMeshComponent*> MountedEntrance;
    UDynamicMeshComponent* DataBorder = nullptr;
    UDynamicMeshComponent* StartBorder = nullptr;
    for (const auto& Weak : Station.Components)
    {
        auto* Part = Weak.Get();
        if (!Part) continue;
        if (Part->ComponentHasTag(TEXT("FrontRooms.Station.SouthLiner")))
        {
            if (auto* Panel = Cast<UStaticMeshComponent>(Part)) Panels.Add(Panel);
        }
        if (auto* Mesh = Cast<UStaticMeshComponent>(Part); Mesh &&
            (Mesh->ComponentHasTag(TEXT("FrontRooms.Station.StaticEntranceLeaf")) ||
             Mesh->ComponentHasTag(TEXT("FrontRooms.Station.StaticEntranceJamb")) ||
             Mesh->ComponentHasTag(TEXT("FrontRooms.Station.StaticEntranceHead"))))
            MountedEntrance.Add(Mesh);
        if (Part->ComponentHasTag(TEXT("FrontRooms.Station.FloorBorder")))
        {
            auto* Band = Cast<UDynamicMeshComponent>(Part);
            if (Part->IsVisible()) StartBorder = Band;
            else DataBorder = Band;
        }
    }
    if (!TestTrue(TEXT("Start with the two liner panels and the matching thin-face trim only"),
        Panels.Num() == 2 && StartBorder && DataBorder)) return false;
    Panels.Sort([](const UStaticMeshComponent& A, const UStaticMeshComponent& B)
    {
        return A.GetComponentLocation().Y < B.GetComponentLocation().Y;
    });
    for (const auto* Lining : Panels)
    {
        const FBox Bounds = Lining->Bounds.GetBox();
        TestTrue(TEXT("The authored liner is a render-only 4 mm wall finish in front of the structural facade"),
            Lining->IsVisible() && Lining->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
            !Lining->CastShadow && !Lining->GetGenerateOverlapEvents() &&
            FMath::IsNearlyEqual(Bounds.Min.X, -2098., .003) &&
            FMath::IsNearlyEqual(Bounds.Max.X, -2097.6, .003) &&
            FMath::IsNearlyEqual(Bounds.Min.Z, 0., .003) && FMath::IsNearlyEqual(Bounds.Max.Z, 290., .003) &&
            Lining->GetMaterial(0) && Lining->GetMaterial(0)->GetFName() == TEXT("M_Station_Wall"));
    }
    TestTrue(TEXT("The two original panels stop at each side of the 2.4 m doorway"),
        FMath::IsNearlyEqual(Panels[0]->Bounds.GetBox().Min.Y, 1508., .003) &&
        FMath::IsNearlyEqual(Panels[0]->Bounds.GetBox().Max.Y, 2130., .003) &&
        FMath::IsNearlyEqual(Panels[1]->Bounds.GetBox().Min.Y, 2370., .003) &&
        FMath::IsNearlyEqual(Panels[1]->Bounds.GetBox().Max.Y, 2692., .003));
    TestTrue(TEXT("The original south edge of each trim corresponds to its own wall face"),
        FMath::IsNearlyEqual(StartBorder->GetDynamicMesh()->GetMeshRef().GetVertex(0).X, -2097.6, .003) &&
        FMath::IsNearlyEqual(DataBorder->GetDynamicMesh()->GetMeshRef().GetVertex(0).X, -2092., .003));

    TestEqual(TEXT("The returned entrance owns five actual static render components"), MountedEntrance.Num(), static_cast<int32>(UE_ARRAY_COUNT(Entrance)));
    for (const auto& Source : Entrance)
    {
        const auto* Match = MountedEntrance.FindByPredicate([&Source](const UStaticMeshComponent* Mesh)
        {
            return Mesh->ComponentHasTag(FName(Source.Tag)) && Mesh->GetComponentLocation().Equals(Source.Center, .003);
        });
        if (!TestTrue(TEXT("Each original leaf, jamb and header mounts at its authored coordinate"), Match != nullptr)) continue;
        const auto* Part = *Match;
        TestTrue(TEXT("Original size and material on the mounted entrance geometry, hidden and render-only during title"),
            Part->IsRegistered() && !Part->IsVisible() && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
            !Part->CastShadow && !Part->GetGenerateOverlapEvents() && Part->Bounds.GetBox().GetSize().Equals(Source.Size, .003) &&
            Part->GetMaterial(0) && Part->GetMaterial(0)->GetFName() == FName(Source.Material));
    }

    Station.RoomTrim.ReturnToDataWall();
    Station.RoomTrim.ReturnToDataWall();
    TestTrue(TEXT("One idempotent return swaps the panels and their trim to the real data-wall phase"),
        !Station.RoomTrim.IsLinerActive() && !StartBorder->IsVisible() && DataBorder->IsVisible() &&
        !Panels[0]->IsVisible() && !Panels[1]->IsVisible());
    for (const auto* Part : MountedEntrance)
        TestTrue(TEXT("The source panels appear only when the dressed entrance is absent, with no collider"),
            Part->IsVisible() != Station.RoomTrim.GetEntranceDress().IsMounted() &&
            Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);

    // With the gallery's window in the west or the east wall, two cells north of that wall's south end.
    for (const bool bWest : {true, false})
    {
        const FIntPoint Glass(bWest ? 5 : 5 + Data.Catalog.Modules.front().width - 1, -7 + 2);
        const double Middle = (Glass.Y + .5) * 300., Face = bWest ? 1508. : (Glass.X + 1) * 300. - 8.;
        if (!TestTrue(TEXT("The station mounts with a window beside it"),
            BuildFrontRoomsStationEnvironment(*Owner, *Root, Data, FIntPoint(5, -7), Station, false, Glass))) return false;
        for (const auto& Weak : Station.Components)
        {
            auto* Part = Cast<UDynamicMeshComponent>(Weak.Get());
            const bool bRail = Part && Part->ComponentHasTag(TEXT("FrontRooms.Station.CrashRail"));
            if (!bRail && !(Part && Part->ComponentHasTag(TEXT("FrontRooms.Station.Base")))) continue;
            const auto& Mesh = Part->GetDynamicMesh()->GetMeshRef();
            double South = -DBL_MAX, North = DBL_MAX;
            int32 Across = 0;
            for (const int32 Triangle : Mesh.TriangleIndicesItr())
            {
                const auto Box = Mesh.GetTriBounds(Triangle);
                if (FMath::Abs(Box.Center().Y - Face) > 5.) continue;
                Across += Box.Min.X < Middle && Box.Max.X > Middle;
                if (Box.Max.X < Middle) South = FMath::Max(South, Box.Max.X);
                if (Box.Min.X > Middle) North = FMath::Min(North, Box.Min.X);
            }
            if (bRail)
                TestTrue(TEXT("The rail stops at the window's casing on both sides"), !Across &&
                    FMath::IsNearlyEqual(South, Middle - 77.5, .01) && FMath::IsNearlyEqual(North, Middle + 77.5, .01));
            else
                TestTrue(TEXT("The base runs on below the window's sill"), Across > 0);
        }
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationEntranceDressTest, "FrontRooms.Station.EntranceDress",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationEntranceDressTest::RunTest(const FString&)
{
    const bool bCheckBusinessHours = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestBusinessHoursArt"));
    const FString Language = bCheckBusinessHours ? FrontRoomsPhoneText::Language() : FString(TEXT("en"));
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Station entrance test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Station actor"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FFrontRoomsStationEnvironmentData Data;
    FFrontRoomsStationEnvironment Station;
    FString Error;
    if (!TestTrue(TEXT("Mount the original Unity D-3 plus-face entrance and engraved plates"),
        FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Data, Error) &&
        BuildFrontRoomsStationEnvironment(*Owner, *Root, Data, FIntPoint(5, -7), Station, true) &&
        Station.RoomTrim.GetEntranceDress().IsMounted()))
    {
        if (!Error.IsEmpty()) AddError(Error);
        return false;
    }
    ON_SCOPE_EXIT { DestroyFrontRoomsStationEnvironment(*Owner, Station); };

    auto& Dress = Station.RoomTrim.GetEntranceDress();
    UStaticMeshComponent* StartPlate = nullptr;
    UStaticMeshComponent* DataPlate = nullptr;
    int32 LinerPlates = 0, DataPlates = 0;
    TArray<UStaticMeshComponent*> Door;
    for (const auto& Entry : Station.Components)
        if (auto* Mesh = Cast<UStaticMeshComponent>(Entry.Get()))
        {
            if (Mesh->ComponentHasTag(TEXT("FrontRooms.Station.BusinessHoursLiner")))
            {
                StartPlate = Mesh;
                ++LinerPlates;
            }
            if (Mesh->ComponentHasTag(TEXT("FrontRooms.Station.BusinessHoursData")))
            {
                DataPlate = Mesh;
                ++DataPlates;
            }
            if (Mesh->ComponentHasTag(TEXT("FrontRooms.Station.EntranceDress"))) Door.Add(Mesh);
        }
    if (!TestTrue(TEXT("One liner plate, one formal plate and 32 original door render meshes"),
        LinerPlates == 1 && DataPlates == 1 && StartPlate && DataPlate && Door.Num() == 32))
        return false;
    const FString ExpectedPrint = FrontRoomsStationBusinessHoursArt::MaterialPath(Language).ToString();
    TestTrue(TEXT("The original rounded 1.6 mm plate and business-hours print are shared across both mounts"),
        StartPlate->GetStaticMesh() == DataPlate->GetStaticMesh() && StartPlate->GetMaterial(0) == DataPlate->GetMaterial(0) &&
        StartPlate->GetMaterial(0) && StartPlate->GetMaterial(0)->GetPathName() == ExpectedPrint &&
        StartPlate->Bounds.GetBox().GetSize().Equals(FVector(.16, 45.72, 15.24), .005));

    const auto CheckPrint = [this](const UStaticMeshComponent& Plate, const TCHAR* Mount, FStringView Locale)
    {
        const auto* Interface = Plate.GetMaterial(0);
        const auto* Material = Interface ? Interface->GetMaterial() : nullptr;
        const FString Context = FString::Printf(TEXT("%s business-hours plate (%s)"), Mount, *FString(Locale));
        if (!TestTrue(Context + TEXT(" is attached and draws the selected native material"),
            Plate.IsRegistered() && Plate.GetAttachParent() && Plate.GetNumMaterials() == 1 && Material &&
            Interface->GetPathName() == FrontRoomsStationBusinessHoursArt::MaterialPath(Locale).ToString()))
            return false;

        constexpr const TCHAR* Names[] = {
            TEXT("Prop_PlateBusinessHours_A"), TEXT("Prop_PlateBusinessHours_N"), TEXT("Prop_PlateBusinessHours_S")
        };
        constexpr TextureCompressionSettings Compression[] = {TC_Default, TC_Normalmap, TC_Masks};
        bool bMatches = true;
        for (int32 Channel = 0; Channel < UE_ARRAY_COUNT(Names); ++Channel)
        {
            const FString Path = FrontRoomsStationBusinessHoursArt::TexturePath(Locale, Channel).ToString();
            const UMaterialExpressionTextureSample* Sample = nullptr;
            int32 Count = 0;
            for (const UMaterialExpression* Expression : Material->GetExpressions())
            {
                const auto* Node = Cast<UMaterialExpressionTextureSample>(Expression);
                if (!Node || !Node->Texture || Node->Texture->GetPathName() != Path) continue;
                Sample = Node;
                ++Count;
            }
            const auto* Texture = Sample ? Cast<UTexture2D>(Sample->Texture.Get()) : nullptr;
            bMatches &= TestTrue(FString::Printf(TEXT("%s uses the original %s sample and sampling policy"), *Context, Names[Channel]),
                Count == 1 && Texture && Texture->GetName() == Names[Channel] && Texture->SRGB == (Channel == 0) &&
                Texture->CompressionSettings == Compression[Channel] && Texture->NeverStream &&
                Texture->MipGenSettings != TMGS_NoMipmaps && !Sample->TextureObject.Expression &&
                Sample->SamplerType == MaterialExpressionUtils::GetSamplerTypeForTexture(Texture));
        }
        return bMatches;
    };

    const auto CheckMountedPrints = [&](FStringView Locale)
    {
        const bool bLiner = CheckPrint(*StartPlate, TEXT("Liner"), Locale);
        const bool bData = CheckPrint(*DataPlate, TEXT("Data"), Locale);
        return bLiner && bData;
    };
    if (bCheckBusinessHours && !CheckMountedPrints(Language)) return false;
    TestTrue(TEXT("The original plate mounts 75 mm west of the doorway and advances exactly 56 mm to the real wall"),
        StartPlate->GetComponentLocation().Equals(FVector(-2097.6, 2099.64, 152.5), .005) &&
        DataPlate->GetComponentLocation().Equals(FVector(-2092., 2099.64, 152.5), .005));
    TestTrue(TEXT("Only the liner plate shows during the borrowed title strip"), StartPlate->IsVisible() && !DataPlate->IsVisible());
    for (const auto* Part : Door)
        TestTrue(TEXT("Every detailed door part is registered, hidden and has no physical collision before the handoff"),
            Part->IsRegistered() && !Part->IsVisible() && Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision);

    const auto Leaves = Dress.GetLockedLeaves();
    if (!TestEqual(TEXT("Two source USE anchors are exposed independently of structural wall collision"), Leaves.Num(), 2))
        return false;
    USceneComponent* Carriers[2]{};
    FTransform Homes[2];
    for (int32 At = 0; At < Leaves.Num(); ++At)
    {
        const auto& Leaf = Leaves[At];
        if (!TestTrue(TEXT("Each locked-leaf pose retains its original query depth and push plate lock point"),
            Leaf.Frame.IsValid() && Leaf.LockPoint.IsValid() && Leaf.Frame->GetAttachParent() &&
            Leaf.HalfExtent.Equals(FVector(59.775, 5.025, 131.95), .004))) return false;
        Carriers[At] = Leaf.Frame->GetAttachParent();
        Homes[At] = Carriers[At]->GetRelativeTransform();
    }
    TestFalse(TEXT("While the borrowed title is active, the hidden returned pair cannot rattle"),
        Dress.StartLockedRattle(0, FVector(-2040., 2250., 150.)));

    Station.RoomTrim.ReturnToDataWall();
    const auto VisibleParts = [&Door]
    {
        return Door.FilterByPredicate([](const UStaticMeshComponent* Mesh) { return Mesh->IsVisible(); }).Num();
    };
    Dress.SelectDetail(FVector(-2040., 2250., 150.), 76.);
    TestTrue(TEXT("After handoff the authored near door and formal plate render, with one mesh per source LOD group"),
        !StartPlate->IsVisible() && DataPlate->IsVisible() && VisibleParts() == 18);
    if (bCheckBusinessHours)
    {
        if (!CheckPrint(*DataPlate, TEXT("Visible Data after handoff"), Language)) return false;
        if (Language != TEXT("en"))
        {
            const auto* OriginalLinerParent = StartPlate->GetAttachParent();
            const auto* OriginalDataParent = DataPlate->GetAttachParent();
            const auto* OriginalMesh = DataPlate->GetStaticMesh().Get();
            Dress.RefreshBusinessHours(TEXTVIEW("en"));
            if (!CheckMountedPrints(TEXTVIEW("en"))) return false;
            Dress.RefreshBusinessHours(Language);
            if (!CheckMountedPrints(Language)) return false;
            TestTrue(TEXT("Language changes keep the same attached original meshes and the formal plane visible"),
                StartPlate->GetAttachParent() == OriginalLinerParent && DataPlate->GetAttachParent() == OriginalDataParent &&
                StartPlate->GetStaticMesh() == OriginalMesh && DataPlate->GetStaticMesh() == OriginalMesh &&
                !StartPlate->IsVisible() && DataPlate->IsVisible());
        }
    }
    Dress.SelectDetail(FVector(8000., 2250., 150.), 76.);
    TestEqual(TEXT("At distance four LOD groups cull and the three casing groups retain one level each"), VisibleParts(), 14);

    const auto ExpectMotion = [&](int32 Index, double Cm, double Degrees)
    {
        const FTransform Current = Carriers[Index]->GetRelativeTransform();
        const FVector Offset = Homes[Index].InverseTransformVectorNoScale(Current.GetLocation() - Homes[Index].GetLocation());
        const FQuat Turn = Homes[Index].GetRotation().Inverse() * Current.GetRotation();
        TestTrue(TEXT("The original carrier draws outward and swivels around its own hinge"),
            Offset.Equals(FVector(Cm, 0., 0.), .0003) &&
            Turn.Equals(FQuat(FVector::UpVector, FMath::DegreesToRadians(Degrees)), 1.e-6) &&
            Current.GetScale3D().Equals(Homes[Index].GetScale3D(), 1.e-6));
    };
    TestFalse(TEXT("The locked pair rejects unknown leaf indices"), Dress.StartLockedRattle(2, FVector::ZeroVector));
    TestTrue(TEXT("Both directions use the fixed room-facing pull and independent authored carrier poses"),
        Dress.StartLockedRattle(0, FVector(-2040., 2250., 150.)) &&
        Dress.StartLockedRattle(1, FVector(-2200., 2250., 150.)));
    Dress.TickLockedRattles(.05f);
    ExpectMotion(0, 0., 0.);
    ExpectMotion(1, 0., 0.);
    Dress.TickLockedRattles(.012f);
    ExpectMotion(0, .2, .3);
    ExpectMotion(1, .2, -.3);
    Dress.TickLockedRattles(.05f);
    ExpectMotion(0, 0., 0.);
    ExpectMotion(1, 0., 0.);
    Dress.TickLockedRattles(.06f);
    ExpectMotion(0, .2, .3);
    ExpectMotion(1, .2, -.3);

    TestTrue(TEXT("An in-progress repeat restarts its clock while holding its first home"),
        Dress.StartLockedRattle(0, FVector(-2040., 2250., 150.)));
    ExpectMotion(0, .2, .3);
    Dress.TickLockedRattles(.062f);
    ExpectMotion(0, .2, .3);
    ExpectMotion(1, 0., 0.);
    Dress.TickLockedRattles(.337f);
    TestTrue(TEXT("The independent repeat remains active until its own .40-second settle"),
        Dress.IsLockedRattling(0) && !Dress.IsLockedRattling(1));
    Dress.TickLockedRattles(.002f);
    TestTrue(TEXT("Both leaves settle exactly into their authored home without creating a new collider"),
        !Dress.IsLockedRattling(0) && !Dress.IsLockedRattling(1) &&
        Carriers[0]->GetRelativeTransform().Equals(Homes[0], 1.e-10) &&
        Carriers[1]->GetRelativeTransform().Equals(Homes[1], 1.e-10));
    return true;
}


#endif
