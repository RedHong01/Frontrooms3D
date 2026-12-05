#include "FrontRoomsPoolRouteStandIns.h"

#include "FrontRoomsPoolRouteMaterials.h"
#include "FrontRoomsPoolRoutePlan.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsPoolRouteStandIns
{
    namespace
    {
        using UE::Geometry::FDynamicMesh3;
        using FrontRoomsPoolRoute::FStandIn;
        namespace Pool = frontrooms::migration::pool;

        constexpr double Centimetres = 100.;
        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/PoolRoute/Materials/");
        constexpr TCHAR Imports[] = TEXT("/Game/FrontRooms/UnityImported/Materials/");

        struct FSwatch
        {
            const TCHAR* Name;
            FLinearColor Color;
            float Smoothness;
            bool bEmissive = false;
        };

        // These are FrontRoomsPoolStandIns' own local swatches. The last three finishes resolve authored assets.
        const FSwatch Swatches[] = {
            {TEXT("M_RouteKitGray"), FLinearColor(.62f, .64f, .65f), .3f},
            {TEXT("M_RouteKitDark"), FLinearColor(.08f, .09f, .10f), .3f},
            {TEXT("M_RouteKitSign"), FLinearColor(.16f, .17f, .18f), .3f},
            {TEXT("M_RouteKitLocker"), FLinearColor(.72f, .75f, .76f), .45f},
            {TEXT("M_RouteKitChair"), FLinearColor(.92f, .92f, .90f), .5f},
            {TEXT("M_RouteKitTeal"), FLinearColor(.16f, .44f, .46f), .45f},
            {TEXT("M_RouteKitRose"), FLinearColor(.74f, .48f, .54f), .45f},
            {TEXT("M_RouteKitCourtRed"), FLinearColor(.60f, .12f, .10f), .3f},
            {TEXT("M_RouteKitDesk"), FLinearColor(.55f, .52f, .48f), .3f},
            {TEXT("M_RouteKitTowel"), FLinearColor(.95f, .95f, .93f), .1f},
            {TEXT("M_RouteKitBoard"), FLinearColor(.88f, .88f, .84f), .2f},
            {TEXT("M_RouteKitPaint"), FLinearColor(.90f, .91f, .89f), .2f},
            {TEXT("M_RouteKitTube"), FLinearColor(.20f, .55f, .60f), .6f},
            {TEXT("M_RouteKitGrout"), FLinearColor(.70f, .74f, .75f), .3f},
            {TEXT("M_RouteKitGlassBlock"), FLinearColor(1.35f, 1.5f, 1.55f), 0.f, true},
            {TEXT("M_RouteKitWindow"), FLinearColor(.30f, 1.35f, 1.45f), 0.f, true},
            {TEXT("M_RouteKitSoffitLens"), FLinearColor(1.5f, 1.55f, 1.55f), 0.f, true}
        };
        static_assert(UE_ARRAY_COUNT(Swatches) == static_cast<uint8>(EFinish::Steel));

        UMaterialInterface* LoadMaterial(const TCHAR* Base, const TCHAR* NameOfMaterial)
        {
            const FString Path = FString::Printf(TEXT("%s%s.%s"), Base, NameOfMaterial, NameOfMaterial);
            return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        FVector UnrealAxes(FVector Unity)
        {
            return FVector(Unity.Z, Unity.X, Unity.Y);
        }

        // These axes are expressed in Unity kit space; FVector's conventional Z is irrelevant until WorldPosition.
        const FVector Right(1., 0., 0.);
        const FVector Up(0., 1., 0.);
        const FVector Front(0., 0., 1.);

        class FKit
        {
        public:
            FKit(const FStandIn& Placement, const FrontRoomsPoolRoute::FRoom& Room,
                 TFunctionRef<float(float X, float Z)> InFloorAt, FDynamicMesh3& InOpaque, FDynamicMesh3& InEmissive,
                 TFunctionRef<int32(EFinish)> InMaterialSlot)
                : FloorAt(InFloorAt), Opaque(InOpaque), Emissive(InEmissive), MaterialSlot(InMaterialSlot),
                  bBlocks(Placement.bCollider)
            {
                FMath::SinCos(&Sine, &Cosine, FMath::DegreesToRadians(static_cast<double>(Placement.Yaw)));
                Origin = Placement.Position + FVector(Room.Origin.X * Pool::CellMeters, 0., Room.Origin.Y * Pool::CellMeters);
                const FVector Behind = Origin + Rotate(-Front * .05);
                Origin.Y += Placement.bFromBase ? Room.BaseY : FloorHeight(Behind);
            }

            void Box(FVector Center, FVector Size, EFinish Finish, bool bSolid = true)
            {
                const FVector H = Size * .5;
                BoxFace(Center + Right * H.X, Right, Up, Front, H.Y, H.Z, Finish);
                BoxFace(Center - Right * H.X, -Right, Front, Up, H.Z, H.Y, Finish);
                BoxFace(Center + Up * H.Y, Up, Front, Right, H.Z, H.X, Finish);
                BoxFace(Center - Up * H.Y, -Up, Right, Front, H.X, H.Z, Finish);
                BoxFace(Center + Front * H.Z, Front, Right, Up, H.X, H.Y, Finish);
                BoxFace(Center - Front * H.Z, -Front, Up, Right, H.Y, H.X, Finish);
                if (bBlocks && bSolid)
                    for (int32 Corner = 0; Corner < 8; ++Corner)
                    {
                        const FVector Offset(Corner & 1 ? H.X : -H.X, Corner & 2 ? H.Y : -H.Y, Corner & 4 ? H.Z : -H.Z);
                        Bounds += WorldPosition(Center + Offset);
                    }
            }

            void Bar(FVector A, FVector B, double Width, EFinish Finish, bool bSolid = false)
            {
                const FVector Delta = B - A;
                const double Distance = Delta.Length();
                if (Distance < 1.e-4) return;
                FVector U, V;
                PlaneAxes(Delta / Distance, U, V);
                U *= Width * .5;
                V *= Width * .5;
                const FVector Ring[] = {U + V, U - V, -U - V, -U + V};
                for (int32 Index = 0; Index < 4; ++Index)
                {
                    const FVector R0 = Ring[Index], R1 = Ring[(Index + 1) % 4];
                    const FVector Positions[] = {A + R0, B + R0, B + R1, A + R1};
                    Face(Positions, (R0 + R1).GetSafeNormal(), Finish);
                }
                if (bBlocks && bSolid)
                    for (const FVector End : {A, B})
                    {
                        const FVector P = WorldPosition(End);
                        const FVector Half(Width * Centimetres * .5);
                        Bounds += P - Half;
                        Bounds += P + Half;
                    }
            }

            void Disc(FVector Center, FVector Facing, double Radius, EFinish Finish, int32 Segments)
            {
                FVector U, V;
                PlaneAxes(Facing, U, V);
                TArray<FVector, TInlineAllocator<32>> Points;
                Points.Add(Center);
                for (int32 Index = 0; Index <= Segments; ++Index)
                {
                    const double Angle = UE_DOUBLE_TWO_PI * Index / Segments;
                    Points.Add(Center + (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * Radius);
                }
                Face(Points, Facing, Finish);
            }

            void Ring(FVector Center, FVector Facing, double Radius, double Width, EFinish Finish, int32 Segments)
            {
                FVector U, V;
                PlaneAxes(Facing, U, V);
                const auto Point = [&](int32 Index)
                {
                    const double Angle = UE_DOUBLE_TWO_PI * Index / Segments;
                    return Center + (U * FMath::Cos(Angle) + V * FMath::Sin(Angle)) * Radius;
                };
                for (int32 Index = 0; Index < Segments; ++Index)
                    Bar(Point(Index), Point(Index + 1), Width, Finish);
            }

            void PipeRail(float Length)
            {
                constexpr float Interval = .84f;
                constexpr float Height = .90f;
                const int32 Count = FMath::Max(1, FMath::CeilToInt(Length / Interval));
                const auto Top = [&](float Distance)
                {
                    const float Floor = FloorHeight(Origin + Rotate(FVector(-Distance, 0., 0.)));
                    return FVector(-Distance, Floor + Height - Origin.Y, 0.);
                };
                FVector Previous = Top(0.f);
                for (int32 Index = 0; Index <= Count; ++Index)
                {
                    const float Distance = FMath::Min(Length, Index * Interval);
                    const FVector Point = Top(Distance);
                    Bar(Point - Up * Height, Point, .03, EFinish::Steel);
                    if (Index > 0) Bar(Previous, Point, .022, EFinish::Steel);
                    Previous = Point;
                    if (Distance >= Length) break;
                }
            }

            FBox Bounds{ForceInit};

        private:
            double Sine = 0., Cosine = 1.;
            FVector Origin = FVector::ZeroVector;
            TFunctionRef<float(float X, float Z)> FloorAt;
            FDynamicMesh3& Opaque;
            FDynamicMesh3& Emissive;
            TFunctionRef<int32(EFinish)> MaterialSlot;
            bool bBlocks = false;

            FVector Rotate(FVector P) const
            {
                return FVector(Cosine * P.X + Sine * P.Z, P.Y, -Sine * P.X + Cosine * P.Z);
            }

            FVector WorldPosition(FVector Local) const
            {
                return UnrealAxes(Origin + Rotate(Local)) * Centimetres;
            }

            float FloorHeight(FVector Unity) const
            {
                return FloorAt(static_cast<float>(Unity.X), static_cast<float>(Unity.Z));
            }

            static void PlaneAxes(FVector Axis, FVector& U, FVector& V)
            {
                const FVector Side = FMath::Abs(Axis.Y) > .9 ? Right : Up;
                U = FVector::CrossProduct(Axis, Side).GetSafeNormal();
                V = FVector::CrossProduct(Axis, U).GetSafeNormal();
            }

            void BoxFace(FVector Center, FVector Normal, FVector U, FVector V, double Width, double Height, EFinish Finish)
            {
                U *= Width;
                V *= Height;
                const FVector Corners[] = {Center - U - V, Center + U - V, Center + U + V, Center - U + V};
                Face(Corners, Normal, Finish);
            }

            void Face(TConstArrayView<FVector> Positions, FVector Facing, EFinish Finish)
            {
                const int32 Slot = MaterialSlot(Finish);
                if (Slot == INDEX_NONE) return;
                const uint8 Index = static_cast<uint8>(Finish);
                const bool bGlow = Index < UE_ARRAY_COUNT(Swatches) && Swatches[Index].bEmissive;
                FDynamicMesh3& Mesh = bGlow ? Emissive : Opaque;
                if (!Mesh.HasAttributes()) Mesh.EnableAttributes();
                auto& Attributes = *Mesh.Attributes();
                if (!Attributes.HasMaterialID()) Attributes.EnableMaterialID();
                auto& UV = *Attributes.PrimaryUV();
                auto& Normals = *Attributes.PrimaryNormals();

                struct FVertex { int32 Position, UV, Normal; };
                TArray<FVertex, TInlineAllocator<32>> Vertices;
                const FVector UnityNormal = Rotate(Facing);
                const FVector3f Normal(UnrealAxes(UnityNormal));
                const FVector Axis = UnityNormal.GetAbs();
                for (const auto& Local : Positions)
                {
                    const FVector P = Origin + Rotate(Local);
                    const FVector2f Planar = Axis.X >= Axis.Y && Axis.X >= Axis.Z ? FVector2f(P.Z, P.Y)
                                            : Axis.Y >= Axis.Z ? FVector2f(P.X, P.Z) : FVector2f(P.X, P.Y);
                    Vertices.Add({Mesh.AppendVertex(UnrealAxes(P) * Centimetres), UV.AppendElement(Planar),
                                  Normals.AppendElement(Normal)});
                }
                for (int32 Corner = 1; Corner + 1 < Positions.Num(); ++Corner)
                {
                    int32 B = Corner, C = Corner + 1;
                    // The coordinate permutation keeps the sign, and Unreal's visible indices run opposite the cross.
                    if (FVector::DotProduct(FVector::CrossProduct(Positions[B] - Positions[0], Positions[C] - Positions[0]), Facing) >= 0.)
                        Swap(B, C);
                    const auto& A = Vertices[0];
                    const auto& RightCorner = Vertices[B];
                    const auto& LeftCorner = Vertices[C];
                    const int32 Triangle = Mesh.AppendTriangle(A.Position, RightCorner.Position, LeftCorner.Position);
                    if (Triangle < 0) continue;
                    UV.SetTriangle(Triangle, {A.UV, RightCorner.UV, LeftCorner.UV});
                    Normals.SetTriangle(Triangle, {A.Normal, RightCorner.Normal, LeftCorner.Normal});
                    Attributes.GetMaterialID()->SetScalarValue(Triangle, Slot);
                }
            }
        };

        void GlassBlockGrout(FKit& Kit, float Length, float Height, float HalfDepth)
        {
            constexpr float Pitch = .20f;
            const float Outside = HalfDepth + .002f;
            for (float X = -Length * .5f + Pitch; X < Length * .5f - .01f; X += Pitch)
                for (const float Z : {Outside, -Outside})
                    Kit.Box(FVector(X, Height * .5f, Z), FVector(.012, Height, .003), EFinish::Grout, false);
            for (float Y = Pitch; Y < Height - .01f; Y += Pitch)
                for (const float Z : {Outside, -Outside})
                    Kit.Box(FVector(0., Y, Z), FVector(Length, .012, .003), EFinish::Grout, false);
        }

        void Describe(FKit& Kit, const FStandIn& Placement)
        {
            using enum EFinish;
            const auto Length = [&](float Fallback) { return Placement.Length > 0.f ? Placement.Length : Fallback; };
            const FString& Tag = Placement.Kit;
            if (Tag == TEXT("Kit_TowelDesk"))
            {
                const float L = Length(3.f);
                Kit.Box(FVector(0., .5, 0.), FVector(L, 1., .6), Wood);
                Kit.Box(FVector(0., 1.02, .03), FVector(L + .1, .04, .66), Board);
                for (double Side : {-1., 1.})
                    Kit.Box(FVector(Side * L * .27, 1.17, 0.), FVector(.4, .26, .32), Towel, false);
            }
            else if (Tag == TEXT("Kit_SignBlank"))
                Kit.Box(FVector::ZeroVector, FVector(Length(1.2f), .4, .05), Sign, false);
            else if (Tag == TEXT("Kit_LockerBank"))
            {
                const float L = Length(3.4f);
                Kit.Box(FVector(0., .05, -.02), FVector(L, .1, .36), Dark);
                Kit.Box(FVector(0., 1.015, 0.), FVector(L, 1.83, .4), Locker);
                for (float X = -L * .5f + .3f; X < L * .5f - .01f; X += .3f)
                    Kit.Box(FVector(X, 1., .2025), FVector(.01, 1.7, .005), Dark, false);
                Kit.Box(FVector(0., 1., .2025), FVector(L - .04, .008, .005), Dark, false);
            }
            else if (Tag == TEXT("Kit_LockerBench"))
            {
                const float L = Length(3.4f);
                Kit.Box(FVector(0., .45, 0.), FVector(L, .05, .35), Wood);
                for (double Side : {-1., 1.})
                    Kit.Box(FVector(Side * (L * .5 - .3), .21, 0.), FVector(.06, .42, .3), Steel);
            }
            else if (Tag == TEXT("Kit_ShowerSet"))
            {
                Kit.Bar(FVector(0., 1., -.12), FVector(0., 2.08, -.12), .03, Steel);
                Kit.Bar(FVector(0., 2.08, -.12), FVector(0., 2.08, .2), .03, Steel);
                Kit.Disc(FVector(0., 2.04, .22), -Up, .08, Steel, 14);
                Kit.Box(FVector(0., 1.1, -.10), FVector(.12, .12, .06), Steel, false);
            }
            else if (Tag == TEXT("Kit_GlassBlockHalfWall") || Tag == TEXT("Kit_GlassBlockWall"))
            {
                const bool bHalf = Tag == TEXT("Kit_GlassBlockHalfWall");
                const float L = Length(bHalf ? 2.9f : 3.4f);
                const float H = bHalf ? 1.5f : 2.6f;
                const float D = bHalf ? .10f : .05f;
                Kit.Box(FVector(0., H * .5, 0.), FVector(L, H, D), GlassBlock);
                if (bHalf) Kit.Box(FVector(0., 1.52, 0.), FVector(L + .02, .04, .14), Tile, false);
                GlassBlockGrout(Kit, L, H, D * .5f);
            }
            else if (Tag == TEXT("Kit_FloorDrain"))
                Kit.Box(FVector(0., .002, 0.), FVector(.2, .004, .2), Dark, false);
            else if (Tag == TEXT("Kit_MainDrainGrate"))
            {
                Kit.Box(FVector(0., .002, 0.), FVector(.5, .004, .5), Dark, false);
                for (float X = -.20f; X <= .21f; X += .10f)
                    Kit.Box(FVector(X, .005, 0.), FVector(.02, .004, .48), Steel, false);
            }
            else if (Tag == TEXT("Kit_PoolLadder"))
            {
                for (double X : {-.25, .25})
                {
                    Kit.Bar(FVector(X, 0., -.35), FVector(X, .9, -.35), .04, Steel, true);
                    Kit.Bar(FVector(X, .9, -.35), FVector(X, .9, .12), .04, Steel);
                    Kit.Bar(FVector(X, .9, .12), FVector(X, -1.2, .12), .04, Steel);
                }
                for (int32 Rung = 0; Rung < 4; ++Rung)
                    Kit.Box(FVector(0., -.25 - Rung * .27, .12), FVector(.5, .03, .08), Steel, false);
            }
            else if (Tag == TEXT("Kit_GuardChair"))
            {
                for (double X : {-.3, .3})
                    for (double Z : {-.3, .3})
                        Kit.Box(FVector(X, .875, Z), FVector(.05, 1.75, .05), Chair);
                Kit.Box(FVector(0., 1.775, 0.), FVector(.68, .05, .66), Chair);
                Kit.Box(FVector(0., 2.1, -.3), FVector(.68, .6, .05), Chair);
                for (int32 Step = 1; Step <= 3; ++Step)
                    Kit.Box(FVector(0., Step * .44, .3), FVector(.6, .04, .08), Chair, false);
            }
            else if (Tag == TEXT("Kit_RingBuoy"))
                Kit.Ring(FVector(0., 0., .06), Front, .29, .10, Rose, 8);
            else if (Tag == TEXT("Kit_RulesBoard"))
            {
                Kit.Box(FVector::ZeroVector, FVector(1.2, .9, .04), Sign, false);
                Kit.Box(FVector(0., 0., .025), FVector(.95, .7, .01), Board, false);
            }
            else if (Tag == TEXT("Kit_PaceClock"))
            {
                Kit.Disc(FVector(0., 0., .03), Front, .4, Board, 28);
                Kit.Ring(FVector(0., 0., .03), Front, .4, .04, Dark, 20);
                Kit.Box(FVector(0., .12, .04), FVector(.02, .26, .01), Dark, false);
                Kit.Box(FVector(.1, 0., .045), FVector(.2, .015, .01), CourtRed, false);
            }
            else if (Tag == TEXT("Kit_DepthMark"))
                Kit.Box(FVector(0., .002, 0.), FVector(.3, .004, .2), Dark, false);
            else if (Tag == TEXT("Kit_ObsWindow"))
            {
                Kit.Box(FVector(0., .5, .02), FVector(1., .08, .04), Steel, false);
                Kit.Box(FVector(0., -.15, .02), FVector(1., .08, .04), Steel, false);
                for (double X : {-.46, .46})
                    Kit.Box(FVector(X, .175, .02), FVector(.08, .70, .04), Steel, false);
                Kit.Box(FVector(0., .175, .01), FVector(.84, .56, .01), Window, false);
            }
            else if (Tag == TEXT("Kit_Soffit"))
            {
                const float L = Length(15.f);
                Kit.Box(FVector(0., .125, 0.), FVector(L, .25, 3.), Paint, false);
                Kit.Box(FVector(0., -.002, 0.), FVector(L - .02, .004, 2.98), LobbyCeiling, false);
                for (double X : {-3., 3.})
                    Kit.Box(FVector(X, -.012, 0.), FVector(.6, .02, 1.2), SoffitLens, false);
            }
            else if (Tag == TEXT("Kit_Beam"))
                Kit.Box(FVector(0., .25, 0.), FVector(Length(15.f), .5, .5), Paint, false);
            else if (Tag == TEXT("Kit_PipeRail"))
                Kit.PipeRail(Length(6.f));
            else if (Tag == TEXT("Kit_GateBars"))
            {
                for (int32 Bar = 0; Bar < 7; ++Bar)
                {
                    const double X = -1.25 + Bar * .1;
                    Kit.Bar(FVector(X, 0., -.05), FVector(X, 2.08, -.05), .028, Steel);
                }
                for (double Y : {.1, 1.04, 2.})
                    Kit.Box(FVector(-.95, Y, -.05), FVector(.66, .04, .03), Steel, false);
            }
            else if (Tag == TEXT("Kit_PipeRun"))
            {
                const float L = Length(6.f);
                Kit.Bar(FVector(-L * .5, 0., 0.), FVector(L * .5, 0., 0.), .14, Steel);
                for (float X = -L * .5f + .5f; X < L * .5f; X += 2.5f)
                    Kit.Box(FVector(X, .1, 0.), FVector(.04, .2, .16), Dark, false);
            }
            else if (Tag == TEXT("Kit_Oculus"))
            {
                Kit.Ring(FVector(0., 0., .02), Front, .66, .12, Teal, 24);
                Kit.Disc(FVector(0., 0., .01), Front, .60, GlassBlock, 28);
            }
            else if (Tag == TEXT("Kit_SlideTube"))
            {
                Kit.Bar(FVector(0., 0., -.2), FVector(0., 0., 1.4), 1., Tube);
                Kit.Bar(FVector(0., 0., 1.4), FVector(0., -1.6, 3.2), 1., Tube);
                Kit.Disc(FVector(0., -1.62, 3.72), FVector(0., -.5, .85).GetSafeNormal(), .45, Dark, 20);
            }
            else if (Tag == TEXT("Kit_CourtLines"))
            {
                constexpr double W = 5., D = 11., Pitch = .05;
                for (double Side : {-1., 1.})
                {
                    Kit.Box(FVector(0., .002, Side * D * .5), FVector(W, .003, Pitch), CourtRed, false);
                    Kit.Box(FVector(Side * W * .5, .002, 0.), FVector(Pitch, .003, D), CourtRed, false);
                }
                Kit.Box(FVector(0., .002, 0.), FVector(W, .003, Pitch), CourtRed, false);
            }
            else
            {
                static TSet<FString> Warned;
                if (!Warned.Contains(Tag))
                {
                    Warned.Add(Tag);
                    UE_LOG(LogTemp, Warning, TEXT("Pool route has an unknown authored stand-in '%s'."), *Tag);
                }
                Kit.Box(FVector(0., .25, 0.), FVector(.5), Gray);
            }
        }

#if WITH_EDITOR
        bool GenerateSwatch(const FSwatch& Swatch)
        {
            const FString PackageName = FString(Folder) + Swatch.Name;
            auto* Package = CreatePackage(*PackageName);
            auto* Material = Cast<UMaterial>(LoadMaterial(Folder, Swatch.Name));
            const bool bNew = !Material;
            if (bNew) Material = NewObject<UMaterial>(Package, FName(Swatch.Name), RF_Public | RF_Standalone | RF_Transactional);
            Material->PreEditChange(nullptr);
            Material->GetExpressionCollection().Empty();
            Material->MaterialDomain = MD_Surface;
            Material->BlendMode = BLEND_Opaque;
            Material->SetShadingModel(Swatch.bEmissive ? MSM_Unlit : MSM_DefaultLit);

            auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Material);
            Color->Material = Material;
            Color->Constant = Swatch.Color;
            Material->GetExpressionCollection().AddExpression(Color);

            auto& Graph = *Material->GetEditorOnlyData();
            if (Swatch.bEmissive)
                Graph.EmissiveColor.Connect(0, Color);
            else
            {
                Graph.BaseColor.Connect(0, Color);
                auto* Roughness = NewObject<UMaterialExpressionConstant>(Material);
                Roughness->Material = Material;
                Roughness->R = 1.f - Swatch.Smoothness;
                Material->GetExpressionCollection().AddExpression(Roughness);
                Graph.Roughness.Connect(0, Roughness);
            }
            Material->PostEditChange();

            if (bNew) FAssetRegistryModule::AssetCreated(Material);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(Package, Material, *Filename, Args);
        }
#endif
    }

    UMaterialInterface* Load(EFinish Finish)
    {
        const auto Index = static_cast<uint8>(Finish);
        if (Index < UE_ARRAY_COUNT(Swatches)) return LoadMaterial(Folder, Swatches[Index].Name);
        switch (Finish)
        {
            case EFinish::Steel: return LoadMaterial(Imports, TEXT("M_Prop_StainlessSatin"));
            case EFinish::Tile: return FrontRoomsPoolRouteMaterials::Load(FrontRoomsPoolRouteMaterials::EFinish::Field);
            case EFinish::LobbyCeiling: return LoadMaterial(Imports, TEXT("M_L0_Ceiling"));
            default: return nullptr;
        }
    }

    void AppendRoom(const FrontRoomsPoolRoute::FRoom& Room, TFunctionRef<float(float X, float Z)> FloorAt,
                    FDynamicMesh3& Opaque, FDynamicMesh3& Emissive, TArray<FBox>& Collision,
                    TFunctionRef<int32(EFinish)> MaterialSlot)
    {
        for (const FStandIn& Placement : Room.StandIns)
        {
            FKit Kit(Placement, Room, FloorAt, Opaque, Emissive, MaterialSlot);
            Describe(Kit, Placement);
            if (Kit.Bounds.IsValid) Collision.Add(Kit.Bounds);
        }
    }

#if WITH_EDITOR
    bool Generate()
    {
        bool bSuccess = true;
        for (const FSwatch& Swatch : Swatches) bSuccess &= GenerateSwatch(Swatch);
        return bSuccess && Load(EFinish::Steel) && Load(EFinish::Tile) && Load(EFinish::LobbyCeiling);
    }
#endif
}
