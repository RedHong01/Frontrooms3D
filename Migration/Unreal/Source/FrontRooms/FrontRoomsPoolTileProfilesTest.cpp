#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "CoreGlobals.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

namespace
{
    constexpr int32 FrameSize = 640;
    constexpr float ViewWidthCm = 745.f;
    constexpr float ViewDistanceCm = 250.f;

    struct FCase
    {
        const TCHAR* Profile;
        const TCHAR* Data;
        const TCHAR* Mask;
        const TCHAR* NormalSource;
        float HeightMetres;
        bool bClamped;
    };

    const FCase Cases[] = {
        {TEXT("FieldMesh"), TEXT("PoolTile_Field_D"), TEXT("PoolTile_Field_S"), TEXT("PoolTile_Face_F"), 1.2f, false},
        {TEXT("CourseClub"), TEXT("PoolTile_Field_D"), TEXT("PoolTile_Field_S"), TEXT("PoolTile_Face_F"), 1.2f, false},
        {TEXT("Coping"), TEXT("PoolTile_Coping_D"), TEXT("PoolTile_Coping_S"), TEXT("PoolTile_Coping_N"), .34f, true},
        {TEXT("Deck"), TEXT("PoolTile_Deck_D"), TEXT("PoolTile_Deck_S"), TEXT("PoolTile_Deck_N"), 1.2f, false},
        {TEXT("Nosing"), TEXT("PoolTile_Nosing_D"), TEXT("PoolTile_Nosing_S"), TEXT("PoolTile_Nosing_N"), .075f, true}
    };

    float PanelY(int32 Index) { return (Index - 2) * 140.f; }

    void BuildPanel(UDynamicMeshComponent& Component, UMaterialInterface& Material, float HeightMetres)
    {
        using namespace UE::Geometry;
        const double HalfHeight = HeightMetres * 50.;
        FDynamicMesh3 Mesh;
        Mesh.EnableAttributes();
        auto& Attributes = *Mesh.Attributes();
        Attributes.EnableMaterialID();
        auto& UV = *Attributes.PrimaryUV();
        auto& Normals = *Attributes.PrimaryNormals();
        const FVector3d Points[] = {
            {0., -60., -HalfHeight}, {0., -60., HalfHeight}, {0., 60., HalfHeight}, {0., 60., -HalfHeight}
        };
        // UV0 uses metric source coordinates in FBX's inverted-V convention.
        const FVector2f Coordinates[] = {{0.f, 1.f}, {0.f, 1.f - HeightMetres}, {1.2f, 1.f - HeightMetres}, {1.2f, 1.f}};
        int32 Vertices[4], Texels[4], Directions[4];
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Vertices[Index] = Mesh.AppendVertex(Points[Index]);
            Texels[Index] = UV.AppendElement(Coordinates[Index]);
            Directions[Index] = Normals.AppendElement(FVector3f::BackwardVector);
        }
        const int32 Corners[][3] = {{0, 2, 1}, {0, 3, 2}};
        for (const auto& Triangle : Corners)
        {
            const int32 A = Triangle[0], B = Triangle[1], C = Triangle[2];
            const int32 Id = Mesh.AppendTriangle(Vertices[A], Vertices[B], Vertices[C]);
            UV.SetTriangle(Id, {Texels[A], Texels[B], Texels[C]});
            Normals.SetTriangle(Id, {Directions[A], Directions[B], Directions[C]});
            Attributes.GetMaterialID()->SetScalarValue(Id, 0);
        }
        Component.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
        Component.SetMesh(MoveTemp(Mesh));
        Component.ConfigureMaterialSet({&Material});
    }

    class FReadPoolTileProfiles final : public IAutomationLatentCommand
    {
    public:
        FReadPoolTileProfiles(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture)
            : Test(InTest), World(InWorld), Capture(InCapture) {}

        ~FReadPoolTileProfiles() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();
            if (++WarmFrames <= 8) return false;

            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            TArray<FLinearColor> Pixels;
            if (!Test.TestTrue(TEXT("Read the DX12 native pool tile material raster"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == FrameSize * FrameSize))
                return true;
            if (Capture.CaptureSource == SCS_BaseColor)
            {
                BasePixels = MoveTemp(Pixels);
                Capture.CaptureSource = SCS_Normal;
                WarmFrames = 0;
                return false;
            }

            FLinearColor Mean[UE_ARRAY_COUNT(Cases)];
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cases); ++Index)
            {
                const FVector Position(0., PanelY(Index), 0.);
                const double X = .5 + FVector::DotProduct(Position - Capture.GetComponentLocation(), Capture.GetRightVector()) / ViewWidthCm;
                const int32 CentreX = FMath::FloorToInt32(X * FrameSize);
                const int32 CentreY = FrameSize / 2;
                const int32 HalfRows = FMath::Max(1, FMath::FloorToInt32(Cases[Index].HeightMetres * 36.f * FrameSize / ViewWidthCm));
                constexpr int32 HalfColumns = 41;
                int32 Covered = 0;
                int32 Relief = 0;
                FLinearColor Color = FLinearColor::Transparent;
                for (int32 DY = -HalfRows; DY <= HalfRows; ++DY)
                    for (int32 DX = -HalfColumns; DX <= HalfColumns; ++DX)
                    {
                        const int32 PixelIndex = (CentreY + DY) * FrameSize + CentreX + DX;
                        const auto& Normal = Pixels[PixelIndex];
                        if (Normal.R > -.65f) continue;
                        ++Covered;
                        Color += BasePixels[PixelIndex];
                        Relief += Normal.G * Normal.G + Normal.B * Normal.B > .008f * .008f;
                    }
                Mean[Index] = Color / FMath::Max(Covered, 1);
                Test.AddInfo(FString::Printf(
                    TEXT("Pool %s: HDR BaseColor %.5f %.5f %.5f over %d visible pixels, %d non-planar signed normal pixels."),
                    Cases[Index].Profile, Mean[Index].R, Mean[Index].G, Mean[Index].B, Covered, Relief));
                Test.TestTrue(FString::Printf(TEXT("%s covers the real metric panel and retains authored normal variation"), Cases[Index].Profile),
                    Covered >= (2 * HalfRows + 1) * (2 * HalfColumns + 1) * .9f && Relief > 20);
            }
            Test.TestTrue(TEXT("Field Mesh keeps the original creamy glaze"),
                Mean[0].R > .52f && Mean[0].G > .52f && Mean[0].B > .52f);
            Test.TestTrue(TEXT("Course Club uses the original aqua colors on the same packed Field map"),
                Mean[1].G > Mean[1].R * 1.20f && Mean[1].B > Mean[1].R * 1.20f);
            Test.TestTrue(TEXT("Coping and Deck use the light authored palettes over distinct moulded normals"),
                Mean[2].R > .48f && Mean[3].R > .42f);
            Test.TestTrue(TEXT("Nosing keeps its authored dark blue finish at its narrow trim scale"),
                Mean[4].R < .30f && Mean[4].B > Mean[4].R * 1.12f);
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        TArray<FLinearColor> BasePixels;
        int32 WarmFrames = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolTileProfilesTest, "FrontRooms.Materials.PoolTileProfiles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolTileProfilesTest::RunTest(const FString&)
{
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
    {
        AddInfo(TEXT("Pool tile raster verification requires Direct3D 12."));
        return true;
    }

    UMaterial* Materials[UE_ARRAY_COUNT(Cases)]{};
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cases); ++Index)
    {
        const auto& Case = Cases[Index];
        const FString Name = FString::Printf(TEXT("M_Prop_PoolTile_%s"), Case.Profile);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), *Name, *Name);
        auto* Material = LoadObject<UMaterial>(nullptr, *Path);
        if (!TestNotNull(FString::Printf(TEXT("The native %s asset is baked by SurfaceBinding"), *Name), Material) ||
            !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Material))
            return false;

        const auto* Graph = Material->GetEditorOnlyData();
        const auto* Expected = Cast<UMaterialExpressionCustom>(Graph->BaseColor.Expression);
        const bool bTile = Expected && (Expected->Description.Contains(TEXT("pool ceramic")) ||
            Expected->Description.Contains(TEXT("world-planar surface wear")));
        if (!TestTrue(TEXT("A native tile graph drives actual BaseColor, world normal and roughness"),
            bTile && !Material->bTangentSpaceNormal && Graph->Normal.Expression && Graph->Roughness.Expression))
            return false;

        bool bHasData = false;
        bool bHasMask = false;
        bool bSamplerMatches = true;
        bool bHasNormalSource = false;
        for (const UMaterialExpression* Expression : Material->GetExpressions())
        {
            const auto* Packed = Cast<UMaterialExpressionTextureObject>(Expression);
            const auto* Texture = Packed ? Cast<UTexture2D>(Packed->Texture) : nullptr;
            if (!Texture || Texture->SRGB) continue;
            const bool bData = Texture->GetFName() == Case.Data;
            const bool bMask = Texture->GetFName() == Case.Mask;
            const bool bNormalSource = Texture->GetFName() == Case.NormalSource;
            bHasData |= bData;
            bHasMask |= bMask && !Texture->CompressionNoAlpha;
            if (bData || bMask || bNormalSource)
                bSamplerMatches &= Texture->AddressY == (Case.bClamped ? TA_Clamp : TA_Wrap);
            bHasNormalSource |= Texture->GetFName() == Case.NormalSource;
        }
        if (!TestTrue(FString::Printf(TEXT("%s binds its original linear data and correct normal source"), Case.Profile),
            bHasData && bHasMask && bHasNormalSource && bSamplerMatches))
            return false;
        Materials[Index] = Material;
    }

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Pool tile render test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    bool bHandedOff = false;
    ON_SCOPE_EXIT
    {
        if (!bHandedOff)
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Metric pool tile panel owner"), Owner)) return false;
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Cases); ++Index)
    {
        auto* Panel = NewObject<UDynamicMeshComponent>(Owner);
        Owner->AddInstanceComponent(Panel);
        Panel->SetWorldLocation(FVector(0., PanelY(Index), 0.));
        BuildPanel(*Panel, *Materials[Index], Cases[Index].HeightMetres);
        Panel->RegisterComponent();
    }

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetWorldLocationAndRotation(FVector(-ViewDistanceCm, 0., 0.), FRotator::ZeroRotator);
    Capture->FOVAngle = FMath::RadiansToDegrees(2.f * FMath::Atan(ViewWidthCm / (2.f * ViewDistanceCm)));
    Capture->CaptureSource = SCS_BaseColor;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetScreenPercentage(false);
    Capture->ShowFlags.SetPostProcessing(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(FrameSize, FrameSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadPoolTileProfiles>(*this, *World, *Capture));
    bHandedOff = true;
    return true;
}

#endif
