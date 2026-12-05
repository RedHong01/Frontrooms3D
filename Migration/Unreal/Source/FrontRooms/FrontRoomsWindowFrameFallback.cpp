#include "FrontRoomsWindowFrameFallback.h"
#include "FrontRoomsRuntimeMesh.h"

#include "Engine/StaticMesh.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"

namespace
{
    constexpr float LiningX = .6995f, LiningSill = .3505f, LiningHead = 1.9995f;
    constexpr float StopX = .6835f, StopSill = .3665f, StopHead = 1.9835f, StopZIn = .006f, StopZOut = .022f;
    constexpr float StopBand = LiningX - StopX, GlassHalfZ = .003f;
    constexpr float FaceOuterX = .775f, WallFaceZ = .080f, CasingZ = .105f, CasingInnerZ = .1005f;

    enum class ESection : uint8 { Frame, Glazing };

    FVector3f InUnreal(FVector3f Source) { return {Source.Z, Source.X, Source.Y}; }

    float SignedArea(TConstArrayView<FVector2f> Profile)
    {
        float Area = 0.f;
        for (int32 I = 0; I < Profile.Num(); ++I)
        {
            const auto A = Profile[I], B = Profile[(I + 1) % Profile.Num()];
            Area += A.X * B.Y - B.X * A.Y;
        }
        return Area * .5f;
    }

    FVector2f Outward(FVector2f A, FVector2f B, float Area)
    {
        const auto Delta = B - A;
        return (Area > 0.f ? FVector2f(Delta.Y, -Delta.X) : FVector2f(-Delta.Y, Delta.X)).GetSafeNormal();
    }

    TArray<FVector2f> OnFace(float Side, TArray<FVector2f> Profile)
    {
        for (auto& Point : Profile) Point.Y *= Side;
        return Profile;
    }

    class FWindowFrameMesh
    {
    public:
        explicit FWindowFrameMesh(FName FrameSlot, FName GlazingSlot) : Attributes(Description)
        {
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
            Groups[0] = Description.CreatePolygonGroup();
            Groups[1] = Description.CreatePolygonGroup();
            Attributes.GetPolygonGroupMaterialSlotNames()[Groups[0]] = FrameSlot;
            Attributes.GetPolygonGroupMaterialSlotNames()[Groups[1]] = GlazingSlot;
        }

        void Ring(TConstArrayView<FVector2f> Profile, float InnerX, float Y0, float Y1, bool bSill,
            ESection Section, float SillScale = 1.f)
        {
            const float Area = SignedArea(Profile);
            const auto Corner = [&](int32 C, FVector2f Point)
            {
                const float X = C < 2 ? -InnerX - Point.X : InnerX + Point.X;
                const bool bHead = C == 1 || C == 2;
                const float Y = bHead ? Y1 + Point.X : bSill ? Y0 - Point.X * SillScale : Y0;
                return FVector3f(X, Y, Point.Y);
            };
            const FVector3f Sides[] = {{-1, 0, 0}, {0, 1, 0}, {1, 0, 0}, {0, -1, 0}};
            for (int32 Side = 0; Side < (bSill ? 4 : 3); ++Side)
            {
                const int32 End = (Side + 1) % 4;
                float V = 0.f;
                for (int32 I = 0; I < Profile.Num(); ++I)
                {
                    const auto P = Profile[I], Q = Profile[(I + 1) % Profile.Num()];
                    const float Length = (Q - P).Size();
                    const auto O = Outward(P, Q, Area);
                    const FVector3f Points[] = {Corner(Side, P), Corner(End, P), Corner(End, Q), Corner(Side, Q)};
                    const auto R = [Side](FVector3f Point) { return Side % 2 == 0 ? Point.Y : Point.X; };
                    const FVector2f UV[] = {{R(Points[0]), V}, {R(Points[1]), V},
                        {R(Points[2]), V + Length}, {R(Points[3]), V + Length}};
                    Polygon(Points, UV, Sides[Side] * O.X + FVector3f(0, 0, O.Y), Section);
                    V += Length;
                }
            }
            if (bSill) return;
            for (const int32 C : {0, 3})
                for (int32 I = 1; I + 1 < Profile.Num(); ++I)
                {
                    const FVector3f Points[] = {Corner(C, Profile[0]), Corner(C, Profile[I]), Corner(C, Profile[I + 1])};
                    const FVector2f UV[] = {{Points[0].X, Points[0].Z}, {Points[1].X, Points[1].Z}, {Points[2].X, Points[2].Z}};
                    Polygon(Points, UV, FVector3f(0, -1, 0), Section);
                }
        }

        void Stool()
        {
            constexpr float Radius = (LiningSill - .3255f) * .5f;
            constexpr float CentreY = LiningSill - Radius;
            constexpr float HalfDepth = .121f, HalfWidth = .800f;
            TArray<FVector2f> Profile;
            for (const float Sign : {1.f, -1.f})
                for (int32 I = 0; I <= 12; ++I)
                {
                    const float Angle = -Sign * UE_PI * .5f + UE_PI * I / 12;
                    Profile.Emplace(Sign * (HalfDepth - Radius) + Radius * FMath::Cos(Angle),
                        CentreY + Radius * FMath::Sin(Angle));
                }
            const float Area = SignedArea(Profile);
            float V = 0.f;
            for (int32 I = 0; I < Profile.Num(); ++I)
            {
                const auto P = Profile[I], Q = Profile[(I + 1) % Profile.Num()];
                const float Length = (Q - P).Size();
                const auto O = Outward(P, Q, Area);
                const FVector3f Points[] = {{-HalfWidth, P.Y, P.X}, {HalfWidth, P.Y, P.X},
                    {HalfWidth, Q.Y, Q.X}, {-HalfWidth, Q.Y, Q.X}};
                const FVector2f UV[] = {{-HalfWidth, V}, {HalfWidth, V}, {HalfWidth, V + Length}, {-HalfWidth, V + Length}};
                Polygon(Points, UV, FVector3f(0, O.Y, O.X), ESection::Frame);
                V += Length;
            }
            for (const float X : {-HalfWidth, HalfWidth})
                for (int32 I = 1; I + 1 < Profile.Num(); ++I)
                {
                    const FVector2f UV[] = {Profile[0], Profile[I], Profile[I + 1]};
                    const FVector3f Points[] = {{X, UV[0].Y, UV[0].X}, {X, UV[1].Y, UV[1].X}, {X, UV[2].Y, UV[2].X}};
                    Polygon(Points, UV, FVector3f(FMath::Sign(X), 0, 0), ESection::Frame);
                }
        }

        void Apron(float Z0, float Z1)
        {
            constexpr float X0 = -FaceOuterX, X1 = FaceOuterX, Y0 = .250f, Y1 = .3255f;
            const FVector3f Points[] = {{X0,Y0,Z0}, {X1,Y0,Z0}, {X1,Y1,Z0}, {X0,Y1,Z0},
                {X0,Y0,Z1}, {X1,Y0,Z1}, {X1,Y1,Z1}, {X0,Y1,Z1}};
            constexpr int32 Faces[][4] = {{4,5,6,7}, {0,1,2,3}, {3,2,6,7}, {0,1,5,4}, {0,3,7,4}, {1,2,6,5}};
            const FVector3f Directions[] = {{0,0,1}, {0,0,-1}, {0,1,0}, {0,-1,0}, {-1,0,0}, {1,0,0}};
            for (int32 Face = 0; Face < 6; ++Face)
            {
                FVector3f Corners[4];
                FVector2f UV[4];
                for (int32 I = 0; I < 4; ++I)
                {
                    const auto P = Points[Faces[Face][I]];
                    Corners[I] = P;
                    UV[I] = Face < 2 ? FVector2f(P.X, P.Y) : Face < 4 ? FVector2f(P.X, P.Z) : FVector2f(P.Z, P.Y);
                }
                Polygon(Corners, UV, Directions[Face], ESection::Frame);
            }
        }

        void Screw(FVector3f Centre)
        {
            constexpr float Radius = .0035f, Height = .0015f;
            const FVector3f Face(0, 0, 1);
            const FVector2f UV[4]{};
            for (int32 I = 0; I < 8; ++I)
            {
                const float A = 2.f * UE_PI * I / 8, B = 2.f * UE_PI * (I + 1) / 8;
                const FVector3f D0(FMath::Cos(A), FMath::Sin(A), 0), D1(FMath::Cos(B), FMath::Sin(B), 0);
                const auto Middle = (D0 + D1).GetSafeNormal();
                const auto Peak0 = Centre + D0 * (Radius * .62f) + Face * (Height * .7f);
                const auto Peak1 = Centre + D1 * (Radius * .62f) + Face * (Height * .7f);
                const FVector3f Band[] = {Centre + D0 * Radius, Centre + D1 * Radius, Peak1, Peak0};
                const FVector3f Cap[] = {Peak0, Peak1, Centre + Face * Height};
                Polygon(Band, UV, Middle * .6f + Face * .8f, ESection::Frame);
                Polygon(Cap, MakeArrayView(UV, 3), Middle * .2f + Face, ESection::Frame);
            }
        }

        UStaticMesh* Finish(UObject* Outer, TArray<FStaticMaterial> Materials)
        {
            auto* Mesh = NewObject<UStaticMesh>(Outer, NAME_None, RF_Transient);
            Mesh->SetStaticMaterials(MoveTemp(Materials));
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bFastBuild = true;
            Params.bCommitMeshDescription = false;
            Params.bMarkPackageDirty = false;
            FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, {&Description});
            if (!Mesh->BuildFromMeshDescriptions({&Description}, Params)) return nullptr;
            auto* Body = Mesh->GetBodySetup();
            Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
            Body->bNeverNeedsCookedCollisionData = true;
            return Mesh;
        }

    private:
        FMeshDescription Description;
        FStaticMeshAttributes Attributes;
        FPolygonGroupID Groups[2];

        void Polygon(TConstArrayView<FVector3f> Vertices, TConstArrayView<FVector2f> UV, FVector3f Outside, ESection Section)
        {
            const auto Edge1 = Vertices[1] - Vertices[0], Edge2 = Vertices[2] - Vertices[0];
            auto Normal = FVector3f::CrossProduct(Edge1, Edge2);
            if (Normal.SizeSquared() < 1.e-16f && Vertices.Num() == 4)
                Normal = FVector3f::CrossProduct(Edge2, Vertices[3] - Vertices[0]);
            if (Normal.SizeSquared() < 1.e-16f) return;
            const bool bReversed = FVector3f::DotProduct(Normal, Outside) < 0.f;
            Normal = Normal.GetSafeNormal(1.e-16f) * (bReversed ? -1.f : 1.f);
            const FVector2f D1 = UV[1] - UV[0], D2 = UV[2] - UV[0];
            const float Det = D1.X * D2.Y - D1.Y * D2.X;
            FVector3f Tangent = FMath::Abs(Det) > 1.e-12f ? (Edge1 * D2.Y - Edge2 * D1.Y) / Det : Edge1;
            Tangent = (Tangent - Normal * FVector3f::DotProduct(Tangent, Normal)).GetSafeNormal(1.e-16f);
            const auto Bitangent = FMath::Abs(Det) > 1.e-12f ? (Edge2 * D1.X - Edge1 * D2.X) / Det : FVector3f::CrossProduct(Normal, Tangent);
            const float Sign = FVector3f::DotProduct(FVector3f::CrossProduct(Normal, Tangent), Bitangent) < 0.f ? -1.f : 1.f;
            FVertexInstanceID Corners[4];
            for (int32 I = 0; I < Vertices.Num(); ++I)
            {
                const auto Vertex = Description.CreateVertex();
                Corners[I] = Description.CreateVertexInstance(Vertex);
                Attributes.GetVertexPositions()[Vertex] = InUnreal(Vertices[I]) * 100.f;
                Attributes.GetVertexInstanceNormals()[Corners[I]] = InUnreal(Normal);
                Attributes.GetVertexInstanceTangents()[Corners[I]] = InUnreal(Tangent);
                Attributes.GetVertexInstanceBinormalSigns()[Corners[I]] = Sign;
                Attributes.GetVertexInstanceUVs().Set(Corners[I], 0, UV[I]);
            }
            for (int32 I = 1; I + 1 < Vertices.Num(); ++I)
            {
                const FVertexInstanceID Triangle[] = {Corners[0], Corners[bReversed ? I : I + 1], Corners[bReversed ? I + 1 : I]};
                Description.CreateTriangle(Groups[static_cast<uint8>(Section)], Triangle);
            }
        }
    };
}

UStaticMesh* BuildFrontRoomsWindowFrameFallback(UObject* Outer, bool bOffice,
    UMaterialInterface* FrameMaterial, UMaterialInterface* GlazingMaterial)
{
    const FName FrameSlot(bOffice ? TEXT("Prop_SteelBrown") : TEXT("Prop_WoodWalnut"));
    const FName GlazingSlot(TEXT("Prop_Rubber"));
    FWindowFrameMesh Frame(FrameSlot, GlazingSlot);
    const float Bevel = bOffice ? .0015f : .003f;
    const float Band = FaceOuterX - LiningX;
    if (bOffice)
    {
        constexpr float T = .0015f;
        const FVector2f Fold[] = {{0, -CasingZ}, {0, CasingZ}, {Band, CasingZ}, {Band, WallFaceZ},
            {Band - T, WallFaceZ}, {Band - T, CasingZ - T}, {T, CasingZ - T}, {T, -CasingZ + T},
            {Band - T, -CasingZ + T}, {Band - T, -WallFaceZ}, {Band, -WallFaceZ}, {Band, -CasingZ}};
        Frame.Ring(Fold, LiningX, LiningSill, LiningHead, true, ESection::Frame, (LiningSill - .2745f) / Band);
        for (int32 I = 0; I < 8; ++I)
        {
            const float Y = .4175f + .2164f * I, X = StopX + StopBand * .5f;
            Frame.Screw({-X, Y, StopZOut});
            Frame.Screw({X, Y, StopZOut});
        }
        for (int32 I = 0; I < 7; ++I)
        {
            const float X = -.6325f + .2108f * I;
            Frame.Screw({X, StopHead + StopBand * .5f, StopZOut});
            Frame.Screw({X, StopSill - StopBand * .5f, StopZOut});
        }
    }
    else
    {
        const FVector2f Liner[] = {{0, -WallFaceZ}, {0, WallFaceZ}, {.019f, WallFaceZ}, {.019f, -WallFaceZ}};
        Frame.Ring(Liner, LiningX, LiningSill, LiningHead, false, ESection::Frame);
        for (const float Side : {1.f, -1.f})
        {
            Frame.Ring(OnFace(Side, {{0, WallFaceZ}, {0, CasingInnerZ}, {.0505f, CasingZ},
                {Band, CasingZ}, {Band, WallFaceZ}}), LiningX, LiningSill, LiningHead, false, ESection::Frame);
            Frame.Apron(Side > 0.f ? WallFaceZ : -CasingZ, Side > 0.f ? CasingZ : -WallFaceZ);
        }
        Frame.Stool();
    }

    for (const float Side : {1.f, -1.f})
    {
        Frame.Ring(OnFace(Side, {{0, StopZIn}, {0, StopZOut - Bevel}, {Bevel, StopZOut},
            {StopBand, StopZOut}, {StopBand, StopZIn}}), StopX, StopSill, StopHead, true, ESection::Frame);
        Frame.Ring(OnFace(Side, {{0, GlassHalfZ}, {0, StopZIn}, {.010f, StopZIn}, {.010f, GlassHalfZ}}),
            StopX, StopSill, StopHead, true, ESection::Glazing);
    }
    TArray<FStaticMaterial> Materials{{FrameMaterial, FrameSlot}, {GlazingMaterial, GlazingSlot}};
#if WITH_EDITORONLY_DATA
    Materials[0].ImportedMaterialSlotName = FrameSlot;
    Materials[1].ImportedMaterialSlotName = GlazingSlot;
#endif
    return Frame.Finish(Outer, MoveTemp(Materials));
}

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshResources.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowFrameFallbackTest, "FrontRooms.Windows.FrameFallback",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWindowFrameFallbackTest::RunTest(const FString& Parameters)
{
    // The reference mesh counts and extents come from executing Unity's
    // unmodified BuildWood and BuildSteel geometry routines.
    struct FExpected
    {
        bool bOffice;
        int32 Vertices;
        uint32 FrameTriangles;
        FVector Min, Max;
    };
    const FExpected Cases[] = {
        {false, 800, 304, {-12.1, -80.0, 25.0}, {12.1, 80.0, 207.5}},
        {true, 2160, 896, {-10.5, -77.5, 27.45}, {10.5, 77.5, 207.5}}
    };
    auto* FrameMaterial = UMaterial::GetDefaultMaterial(MD_Surface);
    auto* Glazing = UMaterialInstanceDynamic::Create(FrameMaterial, GetTransientPackage());
    for (const auto& Case : Cases)
    {
        const TCHAR* Label = Case.bOffice ? TEXT("Pressed steel") : TEXT("Walnut");
        auto* Mesh = BuildFrontRoomsWindowFrameFallback(GetTransientPackage(), Case.bOffice, FrameMaterial, Glazing);
        if (!TestNotNull(Label, Mesh)) continue;
        const FBox Box = Mesh->GetBounds().GetBox();
        TestTrue(FString::Printf(TEXT("%s source outer extent in UE axes"), Label),
            Box.Min.Equals(Case.Min, .02) && Box.Max.Equals(Case.Max, .02));
        if (!TestTrue(TEXT("Render LOD built"), Mesh->GetRenderData() && Mesh->GetRenderData()->LODResources.Num() == 1))
            continue;
        const auto& Lod = Mesh->GetRenderData()->LODResources[0];
        TestEqual(TEXT("Original authored flat-shaded vertices"), Lod.GetNumVertices(), uint32(Case.Vertices));
        uint32 PerMaterial[2]{};
        for (const auto& Section : Lod.Sections)
            if (Section.MaterialIndex == 0 || Section.MaterialIndex == 1) PerMaterial[Section.MaterialIndex] += Section.NumTriangles;
        TestEqual(TEXT("Source frame triangles"), PerMaterial[0], Case.FrameTriangles);
        TestEqual(TEXT("Source glazing triangles"), PerMaterial[1], 64u);
        TestTrue(TEXT("Separate casing and glazing slots preserve the selected materials"),
            Mesh->GetMaterial(0) == FrameMaterial && Mesh->GetMaterial(1) == Glazing);
        TestTrue(TEXT("The fallback is render-only, preserving original gameplay collision"),
            Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData && Mesh->GetBodySetup()->AggGeom.GetElementCount() == 0);
    }
    return true;
}
#endif
