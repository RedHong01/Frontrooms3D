#include "FrontRoomsLandingPlacardAtlas.h"

#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TextureResource.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/StrongObjectPtr.h"

#if WITH_EDITOR
#include "TextureCompiler.h"
#endif

namespace FrontRoomsLandingPlacardAtlas
{
namespace
{
    struct FRectangle
    {
        int32 Atlas = 0;
        FIntPoint From;
        FIntPoint To;
        FIntPoint Size;
    };

    struct FAtlasPlan
    {
        FIntPoint Size;
        TArray<FString> AtlasObjects;
        TArray<FRectangle> Copies;
        FString TailObject;
        int32 TailMip = 0;
        bool bSRGB = false;
    };

    const TSharedPtr<FJsonObject>& LoadPlans()
    {
        static TSharedPtr<FJsonObject> Locales;
        if (Locales.IsValid()) return Locales;
        FString Text;
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/LandingPlacards/atlas-plans.json");
        TSharedPtr<FJsonObject> Root;
        FString Schema;
        if (FFileHelper::LoadFileToString(Text, *Path) &&
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) && Root.IsValid() &&
            Root->TryGetStringField(TEXT("schema"), Schema) && Schema == TEXT("frontrooms.unity.landing-atlas-plans/1"))
        {
            const TSharedPtr<FJsonObject>* Field = nullptr;
            if (Root->TryGetObjectField(TEXT("locales"), Field)) Locales = *Field;
        }
        return Locales;
    }

    bool ReadIntegers(TConstArrayView<TSharedPtr<FJsonValue>> Values, TArrayView<int32> Into)
    {
        if (Values.Num() != Into.Num()) return false;
        for (int32 Index = 0; Index < Values.Num(); ++Index)
        {
            double Value = 0.;
            if (!Values[Index]->TryGetNumber(Value) || !FMath::IsFinite(Value) || Value < 0. || Value > 4096. ||
                FMath::FloorToDouble(Value) != Value) return false;
            Into[Index] = static_cast<int32>(Value);
        }
        return true;
    }

    bool ReadPlan(const FString& Language, const FString& Entry, FAtlasPlan& Plan)
    {
        const auto& Locales = LoadPlans();
        const TSharedPtr<FJsonObject>* Locale = nullptr;
        const TSharedPtr<FJsonObject>* Data = nullptr;
        if (!Locales.IsValid() || !Locales->TryGetObjectField(Language, Locale) || !*Locale ||
            !(*Locale)->TryGetObjectField(Entry, Data) || !*Data) return false;

        const TArray<TSharedPtr<FJsonValue>>* RawSize = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Atlases = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Copies = nullptr;
        int32 Size[2] = {};
        if (!(*Data)->TryGetArrayField(TEXT("size"), RawSize) || !ReadIntegers(*RawSize, Size) ||
            !FMath::IsPowerOfTwo(Size[0]) || !FMath::IsPowerOfTwo(Size[1]) ||
            !(*Data)->TryGetBoolField(TEXT("sRGB"), Plan.bSRGB) ||
            !(*Data)->TryGetArrayField(TEXT("atlasObjects"), Atlases) || Atlases->IsEmpty() || Atlases->Num() > 16 ||
            !(*Data)->TryGetArrayField(TEXT("copiesTopLeft"), Copies) || Copies->IsEmpty() || Copies->Num() > 512)
            return false;
        Plan.Size = {Size[0], Size[1]};
        for (const auto& Atlas : *Atlases)
        {
            FString Object;
            if (!Atlas->TryGetString(Object) || !Object.StartsWith(TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/")))
                return false;
            Plan.AtlasObjects.Add(MoveTemp(Object));
        }
        for (const auto& Copy : *Copies)
        {
            const TArray<TSharedPtr<FJsonValue>>* Array = nullptr;
            int32 V[7] = {};
            if (!Copy->TryGetArray(Array) || !ReadIntegers(*Array, V) || !Plan.AtlasObjects.IsValidIndex(V[0]) ||
                V[3] <= 0 || V[4] <= 0 || V[5] + V[3] > Plan.Size.X || V[6] + V[4] > Plan.Size.Y)
                return false;
            Plan.Copies.Add({V[0], {V[1], V[2]}, {V[5], V[6]}, {V[3], V[4]}});
        }
        if ((*Data)->TryGetStringField(TEXT("tailObject"), Plan.TailObject) &&
            ((*Data)->TryGetNumberField(TEXT("tailMip"), Plan.TailMip) == false ||
                Plan.TailMip <= 0 || Plan.TailMip >= 13 ||
                !Plan.TailObject.StartsWith(TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/"))))
        {
            Plan.TailMip = 0;
            Plan.TailObject.Reset();
        }
        return true;
    }

    void WaitForTexture(UTexture2D& Texture)
    {
#if WITH_EDITOR
        if (Texture.IsCompiling()) FTextureCompilingManager::Get().FinishCompilation({&Texture});
#endif
        Texture.WaitForPendingInitOrStreaming();
        // A one-shot request for the already-authored mips. Do not pin residency or mutate source pixels/settings.
        if (Texture.IsStreamable() && !Texture.IsFullyStreamedIn() && Texture.RenderResourceSupportsStreaming())
        {
            Texture.StreamIn(Texture.GetStreamableResourceState().MaxNumLODs, true);
            Texture.WaitForPendingInitOrStreaming();
        }
    }

    UTexture2D* LoadInput(const FString& Object, const UTexture2D& Base)
    {
        auto* Texture = Cast<UTexture2D>(FSoftObjectPath(Object).TryLoad());
        if (!Texture) return nullptr;
        WaitForTexture(*Texture);
        return Texture->GetPixelFormat() == Base.GetPixelFormat() && Texture->SRGB == Base.SRGB ? Texture : nullptr;
    }

    UTexture2D* CreateOutput(AActor& Owner, const UTexture2D& Base, FIntPoint Size, int32 NumMips)
    {
        const EPixelFormat Format = Base.GetPixelFormat();
        const FPixelFormatInfo& Layout = GPixelFormats[Format];
        if (!Layout.Supported || Layout.BlockSizeX == 0 || Layout.BlockSizeY == 0 || Layout.BlockBytes == 0) return nullptr;
        auto* Result = NewObject<UTexture2D>(&Owner, NAME_None, RF_Transient);
        auto* TextureData = new FTexturePlatformData();
        TextureData->PixelFormat = Format;
        TextureData->SizeX = Size.X;
        TextureData->SizeY = Size.Y;
        TextureData->SetNumSlices(1);
        for (int32 Mip = 0; Mip < NumMips; ++Mip)
        {
            const uint32 Width = FMath::Max(1, Size.X >> Mip);
            const uint32 Height = FMath::Max(1, Size.Y >> Mip);
            const uint64 Bytes = uint64(FMath::DivideAndRoundUp(Width, uint32(Layout.BlockSizeX))) *
                FMath::DivideAndRoundUp(Height, uint32(Layout.BlockSizeY)) * Layout.BlockBytes;
            auto* Face = new FTexture2DMipMap(Width, Height, 1);
            TextureData->Mips.Add(Face);
            Face->BulkData.Lock(LOCK_READ_WRITE);
            FMemory::Memzero(Face->BulkData.Realloc(Bytes), Bytes);
            Face->BulkData.Unlock();
        }
        Result->SetPlatformData(TextureData);
        Result->SRGB = Base.SRGB;
        Result->Filter = Base.Filter;
        Result->AddressX = Base.AddressX;
        Result->AddressY = Base.AddressY;
        Result->NeverStream = true;
        Result->bNotOfflineProcessed = true;
        Result->UpdateResource();
        return Result;
    }

    FRHITexture* TextureRHI(const UTexture2D& Texture)
    {
        const auto* Resource = Texture.GetResource();
        return Resource ? Resource->GetTexture2DRHI() : nullptr;
    }

    bool SameSurface(const FRHITexture& Source, const FRHITexture& Destination)
    {
        return Source.GetDesc().Format == Destination.GetDesc().Format &&
            EnumHasAnyFlags(Source.GetDesc().Flags, TexCreate_SRGB) == EnumHasAnyFlags(Destination.GetDesc().Flags, TexCreate_SRGB);
    }

    int32 PatchLevels(const FAtlasPlan& Plan, TConstArrayView<FRHITexture*> Atlases, const FRHITexture& Destination)
    {
        const auto& Description = Destination.GetDesc();
        const FPixelFormatInfo& Layout = GPixelFormats[Description.Format];
        int32 Levels = Description.NumMips;
        for (const FRectangle& Rectangle : Plan.Copies)
        {
            const FRHITexture* Atlas = Atlases[Rectangle.Atlas];
            if (!Atlas || !SameSurface(*Atlas, Destination)) return 0;
            const auto& Source = Atlas->GetDesc();
            const FIntPoint SourceSize = Source.Extent;
            if (Rectangle.From.X + Rectangle.Size.X > SourceSize.X || Rectangle.From.Y + Rectangle.Size.Y > SourceSize.Y)
                return 0;
            int32 Here = 0;
            for (; Here < Levels && Here < Source.NumMips; ++Here)
            {
                const int32 BlockX = Layout.BlockSizeX << Here;
                const int32 BlockY = Layout.BlockSizeY << Here;
                if (Rectangle.From.X % BlockX || Rectangle.To.X % BlockX || Rectangle.Size.X % BlockX ||
                    Rectangle.From.Y % BlockY || Rectangle.To.Y % BlockY || Rectangle.Size.Y % BlockY)
                    break;
            }
            Levels = Here;
        }
        return Levels;
    }

    bool RenderCopy(FRHICommandListImmediate& Commands, UTexture2D& Base, UTexture2D& Output,
        TConstArrayView<UTexture2D*> Inputs, UTexture2D* Tail, const FAtlasPlan& Plan)
    {
        auto* Source = TextureRHI(Base);
        auto* Destination = TextureRHI(Output);
        if (!Source || !Destination || !SameSurface(*Source, *Destination)) return false;
        const auto& Description = Destination->GetDesc();
        if (Description.Extent != Plan.Size || Source->GetDesc().Extent != Plan.Size ||
            Source->GetDesc().NumMips != Description.NumMips) return false;
        TArray<FRHITexture*, TInlineAllocator<8>> Atlases;
        for (const UTexture2D* Input : Inputs)
        {
            FRHITexture* RHI = TextureRHI(*Input);
            if (!RHI || RHI->GetDesc().Extent != FIntPoint(Input->GetSizeX(), Input->GetSizeY())) return false;
            Atlases.Add(RHI);
        }
        const int32 Levels = PatchLevels(Plan, Atlases, *Destination);
        if (Levels == 0) return false;
        FRDGBuilder Graph(Commands);
        auto* Dst = RegisterExternalTexture(Graph, Destination, TEXT("LandingPlacardLocalized"));
        auto* Src = RegisterExternalTexture(Graph, Source, TEXT("LandingPlacardEnglish"));
        FRHICopyTextureInfo Full;
        Full.NumMips = Description.NumMips;
        AddCopyTexturePass(Graph, Src, Dst, Full);
        TArray<FRDGTextureRef, TInlineAllocator<8>> AtlasViews;
        for (auto* Atlas : Atlases)
            AtlasViews.Add(RegisterExternalTexture(Graph, Atlas, TEXT("LandingPlacardPatchAtlas")));
        for (const FRectangle& Rectangle : Plan.Copies)
        {
            for (int32 Mip = 0; Mip < Levels; ++Mip)
            {
                FRHICopyTextureInfo Copy;
                Copy.Size = {Rectangle.Size.X >> Mip, Rectangle.Size.Y >> Mip, 1};
                Copy.SourcePosition = {Rectangle.From.X >> Mip, Rectangle.From.Y >> Mip, 0};
                Copy.DestPosition = {Rectangle.To.X >> Mip, Rectangle.To.Y >> Mip, 0};
                Copy.SourceMipIndex = Mip;
                Copy.DestMipIndex = Mip;
                AddCopyTexturePass(Graph, AtlasViews[Rectangle.Atlas], Dst, Copy);
            }
        }
        if (FRHITexture* TailRHI = Tail ? TextureRHI(*Tail) : nullptr; TailRHI && SameSurface(*TailRHI, *Destination))
        {
            const int32 TailLevels = Description.NumMips - Plan.TailMip;
            const FIntPoint TailSize(Plan.Size.X >> Plan.TailMip, Plan.Size.Y >> Plan.TailMip);
            if (TailLevels > 0 && TailRHI->GetDesc().Extent == TailSize && TailRHI->GetDesc().NumMips >= TailLevels)
            {
                FRHICopyTextureInfo Copy;
                Copy.DestMipIndex = Plan.TailMip;
                Copy.NumMips = TailLevels;
                AddCopyTexturePass(Graph, RegisterExternalTexture(Graph, TailRHI, TEXT("LandingPlacardPatchTail")), Dst, Copy);
            }
        }
        Graph.SetTextureAccessFinal(Dst, ERHIAccess::SRVMask);
        Graph.Execute();
        return true;
    }
}

UTexture* Compose(AActor& Owner, UTexture2D& Base, FStringView Language, const FString& Entry)
{
    if (Language.IsEmpty() || Language == TEXT("en") || !IsInGameThread() || !FApp::CanEverRender()) return &Base;
    FAtlasPlan Plan;
    if (!ReadPlan(FString(Language), Entry, Plan)) return &Base;
    WaitForTexture(Base);
    const int32 NumMips = Base.GetNumMips();
    if (FIntPoint(Base.GetSizeX(), Base.GetSizeY()) != Plan.Size || NumMips <= 0 || NumMips > 13 ||
        Base.IsCurrentlyVirtualTextured() || Base.SRGB != Plan.bSRGB || Base.GetPixelFormat() == PF_Unknown)
        return &Base;

    TArray<TStrongObjectPtr<UTexture2D>, TInlineAllocator<8>> KeepAlive;
    TArray<UTexture2D*> Inputs;
    for (const FString& Object : Plan.AtlasObjects)
    {
        UTexture2D* Input = LoadInput(Object, Base);
        if (!Input || Input->IsCurrentlyVirtualTextured()) return &Base;
        KeepAlive.Emplace(Input);
        Inputs.Add(Input);
    }
    UTexture2D* Tail = Plan.TailObject.IsEmpty() ? nullptr : LoadInput(Plan.TailObject, Base);
    if (Tail && (Tail->IsCurrentlyVirtualTextured() || Plan.TailMip >= NumMips)) Tail = nullptr;
    if (Tail) KeepAlive.Emplace(Tail);

    TStrongObjectPtr<UTexture2D> Output(CreateOutput(Owner, Base, Plan.Size, NumMips));
    if (!Output.IsValid()) return &Base;
    TAtomic<bool> bCopied {false};
    // The caller gets a completed texture or Base. A later view cannot observe an unfilled atlas.
    ENQUEUE_RENDER_COMMAND(ComposeLandingPlacardAtlas)(
        [&Base, Result = Output.Get(), Inputs = MoveTemp(Inputs), Tail, Plan = MoveTemp(Plan), &bCopied]
        (FRHICommandListImmediate& Commands)
        {
            bCopied.Store(RenderCopy(Commands, Base, *Result, Inputs, Tail, Plan));
        });
    FlushRenderingCommands();
    return bCopied.Load() ? Output.Get() : &Base;
}
}
