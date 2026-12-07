#include "FrontRoomsPoolPlanarMaterialFrame.h"

#include "FrontRoomsPoolPlanarCapture.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TextureResource.h"
#if WITH_EDITOR
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionSceneDepthWithoutWater.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#endif

namespace FrontRoomsPoolPlanarMaterial
{
    namespace
    {
        constexpr int32 Columns = 12;
        constexpr int32 Rows = 8;
        constexpr uint32 Pitch = Columns * sizeof(FVector4f);
        constexpr uint32 ByteCount = Pitch * Rows;
        const FName AtlasParameter(TEXT("PoolRoutePlanarFrame"));
        const FName CaptureParameters[] = {TEXT("PoolRoutePlanarCapture0"), TEXT("PoolRoutePlanarCapture1")};

        FVector4f ProjectionColumn(const FMatrix& Matrix, int32 Col)
        {
            return FVector4f(static_cast<float>(Matrix.M[0][Col]), static_cast<float>(Matrix.M[1][Col]),
                static_cast<float>(Matrix.M[2][Col]), static_cast<float>(Matrix.M[3][Col]));
        }

        constexpr float CmToMetres = .01f;
        float M(double V) { return static_cast<float>(V) * CmToMetres; }
    }

    FFrame::FFrame() = default;
    FFrame::~FFrame() { Reset(); }

    bool FFrame::Bind(UMaterialInstanceDynamic& Material, UTexture& Blank)
    {
        if (!Atlas.IsValid())
        {
            auto* Texture = UTexture2D::CreateTransient(Columns, Rows, PF_A32B32G32R32F);
            if (!Texture) return false;
            Texture->SRGB = false;
            Texture->Filter = TF_Nearest;
            Texture->AddressX = TA_Clamp;
            Texture->AddressY = TA_Clamp;
            Texture->NeverStream = true;
            Atlas.Reset(Texture);

            auto* Platform = Texture->GetPlatformData();
            if (!Platform || Platform->Mips.Num() != 1) { Atlas.Reset(); return false; }
            auto& Bulk = Platform->Mips[0].BulkData;
            if (Bulk.GetBulkDataSize() != ByteCount) { Atlas.Reset(); return false; }
            void* Mip = Bulk.Lock(LOCK_READ_WRITE);
            if (Mip) FMemory::Memzero(Mip, ByteCount);
            Bulk.Unlock();
            if (!Mip) { Atlas.Reset(); return false; }
            Texture->UpdateResource();
        }
        BlankTexture = &Blank;
        Material.SetTextureParameterValue(AtlasParameter, Atlas.Get());
        for (const auto& Name : CaptureParameters) Material.SetTextureParameterValue(Name, &Blank);
        BoundMaterials.AddUnique(&Material);
        return true;
    }

    bool FFrame::Update(TConstArrayView<FrontRoomsPoolPlanarCapture::FPublishedPlane> Planes,
        TConstArrayView<FrontRoomsPoolPlanarCapture::FWaterSheet> Sheets)
    {
        if (!Atlas.IsValid() || !BlankTexture.IsValid() || BoundMaterials.IsEmpty()) return false;
        if (Planes.IsEmpty() && !bPreviouslyActive) return true;

        // Shader rows: counts, plane metadata, X/Y/W columns, sheet XZ bounds, room min/height and room max.
        TArray<FVector4f, TFixedAllocator<Rows * Columns>> Data;
        Data.Init(FVector4f(0.f, 0.f, 0.f, 0.f), Rows * Columns);
        const auto Texel = [&](int32 Row, int32 Column) -> FVector4f& { return Data[Row * Columns + Column]; };
        UTexture* PlaneTexture[2] = {BlankTexture.Get(), BlankTexture.Get()};
        int32 PlaneCount = 0;
        for (const auto& Plane : Planes)
        {
            if (PlaneCount == UE_ARRAY_COUNT(PlaneTexture)) break;
            if (!IsValid(Plane.Texture) || Plane.ImageSize.X <= 0 || Plane.ImageSize.Y <= 0) continue;
            PlaneTexture[PlaneCount] = Plane.Texture;
            Texel(1, PlaneCount) = FVector4f(static_cast<float>(Plane.HeightMillimetres), static_cast<float>(Plane.ImageSize.X),
                static_cast<float>(Plane.ImageSize.Y), static_cast<float>(FMath::FloorLog2(FMath::Max(Plane.ImageSize.X, Plane.ImageSize.Y))));
            Texel(2, PlaneCount) = ProjectionColumn(Plane.WorldToClip, 0);
            Texel(3, PlaneCount) = ProjectionColumn(Plane.WorldToClip, 1);
            Texel(4, PlaneCount) = ProjectionColumn(Plane.WorldToClip, 3);
            ++PlaneCount;
        }
        int32 SheetCount = 0;
        for (const auto& Sheet : Sheets)
        {
            if (SheetCount == Columns) break;
            if (!Sheet.DrawableBounds.IsValid || !Sheet.RoomBounds.IsValid || !FMath::IsFinite(Sheet.SurfaceZ)) continue;
            const FBox& Draw = Sheet.DrawableBounds;
            const FBox& Room = Sheet.RoomBounds;
            Texel(5, SheetCount) = FVector4f(M(Draw.Min.Y), M(Draw.Min.X), M(Draw.Max.Y), M(Draw.Max.X));
            Texel(6, SheetCount) = FVector4f(M(Room.Min.Y), M(Room.Min.Z), M(Room.Min.X), M(Sheet.SurfaceZ));
            Texel(7, SheetCount) = FVector4f(M(Room.Max.Y), M(Room.Max.Z), M(Room.Max.X), 0.f);
            ++SheetCount;
        }
        Texel(0, 0) = FVector4f(static_cast<float>(PlaneCount), static_cast<float>(SheetCount), 0.f, 0.f);

        auto* Texture = Atlas.Get();
        const auto* Resource = Texture->GetResource();
        if (!Resource || !Resource->GetTexture2DResource() || Texture->IsStreamable()) return false;
        auto* Platform = Texture->GetPlatformData();
        if (!Platform || Platform->Mips.Num() != 1) return false;
        auto& Bulk = Platform->Mips[0].BulkData;
        if (Bulk.GetBulkDataSize() != ByteCount) return false;
        void* Mip = Bulk.Lock(LOCK_READ_WRITE);
        if (Mip) FMemory::Memcpy(Mip, Data.GetData(), ByteCount);
        Bulk.Unlock();
        if (!Mip) return false;

        auto* Upload = new uint8[ByteCount];
        FMemory::Memcpy(Upload, Data.GetData(), ByteCount);
        auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Columns, Rows);
        Texture->UpdateTextureRegions(0, 1, Region, Pitch, sizeof(FVector4f), Upload,
            [](uint8* Pixels, const FUpdateTextureRegion2D* Area)
            {
                delete[] Pixels;
                delete Area;
            });
        for (auto& Weak : BoundMaterials)
        {
            if (auto* Material = Weak.Get())
                for (int32 Slot = 0; Slot < UE_ARRAY_COUNT(CaptureParameters); ++Slot)
                    Material->SetTextureParameterValue(CaptureParameters[Slot], PlaneTexture[Slot]);
        }
        bPreviouslyActive = PlaneCount > 0;
        return true;
    }

    void FFrame::Reset()
    {
        if (UTexture* Blank = BlankTexture.Get())
            for (auto& Weak : BoundMaterials)
                if (auto* Material = Weak.Get())
                {
                    Material->SetTextureParameterValue(AtlasParameter, Blank);
                    for (const auto& Name : CaptureParameters) Material->SetTextureParameterValue(Name, Blank);
                }
        BoundMaterials.Reset();
        BlankTexture.Reset();
        Atlas.Reset();
        bPreviouslyActive = false;
    }
#if WITH_EDITOR
    namespace
    {
        template<class T> T* Node(UMaterial& Material)
        {
            auto* Value = NewObject<T>(&Material);
            Material.GetExpressionCollection().AddExpression(Value);
            return Value;
        }

        void Input(UMaterialExpressionCustom& Expression, const TCHAR* Name, UMaterialExpression& Source, int32 Output = 0)
        {
            auto& Value = Expression.Inputs.AddDefaulted_GetRef();
            Value.InputName = FName(Name);
            Value.Input.Connect(Output, &Source);
        }
    }

    void AddWaterGraph(UMaterial& Material, UMaterialExpression& WorldPositionCm,
        UMaterialExpressionCustom& Ambient, UTexture2D& Blank)
    {
        auto* ReplaceLobe = Node<UMaterialExpressionCustom>(Material);
        ReplaceLobe->Description = TEXT("Registered Scene4 planar reflection lobe");
        ReplaceLobe->OutputType = CMOT_Float3;
        ReplaceLobe->IncludeFilePaths.Add(TEXT("/Project/FrontRoomsPoolPlanarLobe.ush"));
        auto& Coverage = ReplaceLobe->AdditionalOutputs.AddDefaulted_GetRef();
        Coverage.OutputName = TEXT("Coverage");
        Coverage.OutputType = CMOT_Float1;
        ReplaceLobe->RebuildOutputs();
        const auto Texture = [&](const TCHAR* InputName, FName Name)
        {
            auto* Object = Node<UMaterialExpressionTextureObjectParameter>(Material);
            Object->ParameterName = Name;
            Object->Texture = &Blank;
            Object->AutoSetSampleType();
            Input(*ReplaceLobe, InputName, *Object);
        };
        Texture(TEXT("Frame"), AtlasParameter);
        Texture(TEXT("Capture0"), CaptureParameters[0]);
        Texture(TEXT("Capture1"), CaptureParameters[1]);
        Input(*ReplaceLobe, TEXT("PositionCm"), WorldPositionCm);
        Input(*ReplaceLobe, TEXT("Camera"), *Node<UMaterialExpressionCameraVectorWS>(Material));
        Input(*ReplaceLobe, TEXT("WorldNormal"), Ambient);
        Input(*ReplaceLobe, TEXT("SlopeCov"), Ambient, 2);
        Input(*ReplaceLobe, TEXT("SceneBelow"), *Node<UMaterialExpressionSceneDepthWithoutWater>(Material));
        Input(*ReplaceLobe, TEXT("PixelDepthCm"), *Node<UMaterialExpressionPixelDepth>(Material));
        ReplaceLobe->Code = TEXT(R"FRPL(
float3 P = LWCToFloat(PositionCm).yzx * 0.01;
float3 V = normalize(Camera.yzx);
float2 Slope = -WorldNormal.yx / max(WorldNormal.z, 1e-5);
float4 Lobe = FrontRoomsSampleRegisteredPlanar(Frame, Capture0, Capture0Sampler, Capture1, Capture1Sampler,
    P, V, Slope, SlopeCov, 0.012, SceneBelow - PixelDepthCm);
Coverage = Lobe.a;
return Lobe.rgb;
)FRPL");
        auto& Graph = *Material.GetEditorOnlyData();
        Graph.Metallic.Connect(1, ReplaceLobe);
        Graph.EmissiveColor.Connect(0, ReplaceLobe);
    }
#endif

}
