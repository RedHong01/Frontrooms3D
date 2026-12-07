#include "FrontRoomsStairExitPlateVisual.h"

#include "Async/Async.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStairDoorPlates.h"
#include "FrontRoomsStairExitPlateData.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "ImageCore.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Modules/ModuleManager.h"

namespace FrontRoomsStairExitPlateVisual
{
    namespace Ink = frontrooms::migration::stair_exit_plate;
    namespace
    {
        constexpr TCHAR MasterPath[] =
            TEXT("/Game/FrontRooms/UnityImported/StairPlates/M_StairDoorPlate.M_StairDoorPlate");
        const FName Parameters[]{TEXT("PlateAlbedo"), TEXT("PlateNormal"), TEXT("PlateMask")};

        struct FKey
        {
            FString Language;
            int32 Floor;
            bool operator==(const FKey&) const = default;
            friend uint32 GetTypeHash(const FKey& Key) { return HashCombine(GetTypeHash(Key.Language), GetTypeHash(Key.Floor)); }
        };

        struct FBinding
        {
            TWeakObjectPtr<UStaticMeshComponent> Part;
            int32 Floor;
            FString AppliedLanguage;
        };

        struct FMips
        {
            TArray<FImage> Images;
            bool bSRGB = false;
        };

        struct FPrepared
        {
            TStaticArray<FMips, 3> Textures;
            FString Error;
        };

        struct FJob
        {
            FKey Key;
            TFuture<FPrepared> Future;
        };

        FMips PrepareMips(const std::vector<Ink::Rgba>& Pixels, int32 Width, int32 Height, int32 Channel)
        {
            const bool bSRGB = Channel == 0;
            const EGammaSpace Gamma = bSRGB ? EGammaSpace::sRGB : EGammaSpace::Linear;
            FMips Result{{}, bSRGB};
            FImage& Base = Result.Images.Emplace_GetRef(Width, Height, ERawImageFormat::BGRA8, Gamma);
            const auto Destination = Base.AsBGRA8();
            for (int32 Y = 0; Y < Height; ++Y)
                for (int32 X = 0; X < Width; ++X)
                {
                    const auto& P = Pixels[static_cast<std::size_t>(Height - Y - 1) * Width + X];
                    // Unity authored +V upward. Unreal normal textures use the opposite green convention.
                    Destination[Y * Width + X] = FColor(P[0], Channel == 1 ? 255 - P[1] : P[1], P[2], P[3]);
                }
            while (Width > 1 || Height > 1)
            {
                Width = FMath::Max(1, Width / 2);
                Height = FMath::Max(1, Height / 2);
                FImage Smaller;
                FImageCore::ResizeImageAllocDest(Result.Images.Last(), Smaller, Width, Height, FImageCore::EResizeImageFilter::Box);
                Result.Images.Add(MoveTemp(Smaller));
            }
            return Result;
        }

        FPrepared Prepare(const FKey& Key, const FString& Root)
        {
            FPrepared Result;
            const auto Source = FrontRoomsStairExitPlateData::FSource::Load(Root, Key.Language, Result.Error);
            if (!Source) return Result;
#if PLATFORM_ANDROID || PLATFORM_IOS
            constexpr int32 BoxFilter = 4;
#else
            constexpr int32 BoxFilter = 2;
#endif
            const auto Maps = Ink::Bake(Source->Slot, Source->View(), Key.Floor, BoxFilter);
            if (!Maps)
            {
                Result.Error = TEXT("Authored EXIT glyph layout or original plate channels rejected.");
                return Result;
            }
            Result.Textures[0] = PrepareMips(Maps->albedo, Maps->width, Maps->height, 0);
            Result.Textures[1] = PrepareMips(Maps->normal, Maps->width, Maps->height, 1);
            Result.Textures[2] = PrepareMips(Maps->mask, Maps->width, Maps->height, 2);
            return Result;
        }

        UTexture2D* Upload(const FMips& Input, int32 Channel)
        {
            if (Input.Images.IsEmpty()) return nullptr;
            const FImage& Base = Input.Images[0];
            auto* Texture = UTexture2D::CreateTransient(Base.SizeX, Base.SizeY, PF_B8G8R8A8);
            if (!Texture) return nullptr;
            Texture->SRGB = Input.bSRGB;
            Texture->CompressionSettings = Channel == 1 ? TC_Normalmap : Channel == 2 ? TC_Masks : TC_Default;
            Texture->Filter = TF_Trilinear;
            Texture->AddressX = TA_Clamp;
            Texture->AddressY = TA_Clamp;
            Texture->NeverStream = true;
            auto& Mips = Texture->GetPlatformData()->Mips;
            for (int32 MipIndex = 0; MipIndex < Input.Images.Num(); ++MipIndex)
            {
                const auto& Mip = Input.Images[MipIndex];
                if (MipIndex > 0) Mips.Add(new FTexture2DMipMap(Mip.SizeX, Mip.SizeY, 1));
                auto& Bulk = Mips[MipIndex].BulkData;
                Bulk.Lock(LOCK_READ_WRITE);
                void* Data = Bulk.Realloc(Mip.RawData.Num());
                FMemory::Memcpy(Data, Mip.RawData.GetData(), Mip.RawData.Num());
                Bulk.Unlock();
            }
            Texture->UpdateResource();
            return Texture;
        }

        UMaterialInterface* Master()
        {
            static TWeakObjectPtr<UMaterialInterface> Shared;
            if (!Shared.IsValid())
                Shared = FrontRoomsSurfaceBinding::PrepareForDraw(
                    LoadObject<UMaterialInterface>(nullptr, MasterPath, nullptr, LOAD_NoWarn));
            return Shared.Get();
        }

        UMaterialInstanceDynamic* Material(const FPrepared& Prepared)
        {
            auto* Base = Master();
            if (!Base) return nullptr;
            auto* Instance = UMaterialInstanceDynamic::Create(Base, GetTransientPackage());
            if (!Instance) return nullptr;
            for (int32 Channel = 0; Channel != static_cast<int32>(UE_ARRAY_COUNT(Parameters)); ++Channel)
            {
                UTexture2D* Texture = Upload(Prepared.Textures[Channel], Channel);
                if (!Texture) return nullptr;
                Instance->SetTextureParameterValue(Parameters[Channel], Texture);
            }
            return Instance;
        }

        class FPlateQueue
        {
        public:
            void Attach(UStaticMeshComponent& Part, int32 Floor)
            {
                Bindings.Add({&Part, Floor, {}});
                if (!Ticker.IsValid())
                    Ticker = FTSTicker::GetCoreTicker().AddTicker(
                        FTickerDelegate::CreateRaw(this, &FPlateQueue::Update), .05f);
            }
        private:
            bool Update(float)
            {
                Bindings.RemoveAll([](const FBinding& Binding) { return !Binding.Part.IsValid(); });
                const FString Language = FrontRoomsPhoneText::Language();
                if (Pending && Pending->Future.IsReady())
                {
                    const FKey Key = Pending->Key;
                    const auto Ready = Pending->Future.Get();
                    Pending.Reset();
                    if (Key.Language == Language && Bindings.ContainsByPredicate([&](const FBinding& Binding)
                        { return Binding.Floor == Key.Floor; }))
                    {
                        auto* MID = Ready.Error.IsEmpty() ? Material(Ready) : nullptr;
                        if (!MID)
                        {
                            Failed.Add(Key);
                            UE_LOG(LogTemp, Warning, TEXT("Could not create original stair EXIT plate for floor %d, %s. %s"),
                                Key.Floor, *Key.Language, *Ready.Error);
                        }
                        else
                        {
                            for (auto& Binding : Bindings)
                                if (Binding.Floor == Key.Floor) Apply(Binding, *MID, Language);
                        }
                    }
                }

                // Only live plate MID references keep their textures. Newly streamed parts reuse one on the same floor.
                for (auto& Binding : Bindings)
                {
                    if (Binding.AppliedLanguage == Language) continue;
                    const auto* Donor = Bindings.FindByPredicate([&](const FBinding& Other)
                        { return Other.Floor == Binding.Floor && Other.AppliedLanguage == Language; });
                    if (Donor)
                        if (auto* MID = Cast<UMaterialInstanceDynamic>(Donor->Part->GetMaterial(0)))
                        {
                            Apply(Binding, *MID, Language);
                            continue;
                        }

                    FKey Key{Language, Binding.Floor};
                    if (!Pending && !Failed.Contains(Key))
                    {
                        // Initialize the stock PNG reader on the game thread before decoding on a worker.
                        FModuleManager::Get().LoadModule(TEXT("ImageWrapper"));
                        const FString Root = FrontRoomsStairExitPlateData::DefaultRoot();
                        Pending.Emplace(FJob{Key, Async(EAsyncExecution::ThreadPool, [Key, Root]{ return Prepare(Key, Root); })});
                    }
                }
                if (Bindings.IsEmpty() && !Pending)
                {
                    Failed.Reset();
                    Ticker.Reset();
                    return false;
                }
                return true;
            }

            static void Apply(FBinding& Binding, UMaterialInstanceDynamic& MID, const FString& Language)
            {
                if (auto* Part = Binding.Part.Get())
                {
                    Part->SetMaterial(0, &MID);
                    Part->SetVisibility(true);
                    Binding.AppliedLanguage = Language;
                }
            }

            TArray<FBinding> Bindings;
            TOptional<FJob> Pending;
            TSet<FKey> Failed;
            FTSTicker::FDelegateHandle Ticker;
        };

        FPlateQueue& Queue()
        {
            static FPlateQueue Plates;
            return Plates;
        }
    }

    UStaticMeshComponent* Mount(AActor& Owner, USceneComponent& Anchor, const FTransform& Pose,
        int32 DepartingFloor, bool bShown)
    {
        auto* Base = Master();
        auto* Mesh = Base ? FrontRoomsStairDoorPlates::ExitPlateSlab(*Base) : nullptr;
        if (!Mesh) return nullptr;
        auto* Part = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Anchor);
        Part->SetRelativeTransform(Pose);
        Part->ComponentTags.Add(Tag);
        Part->SetStaticMesh(Mesh);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->SetLightingChannels(false, true, false);
        Part->SetVisibility(false); // Never draw the master material's different fixed words while the first bake arrives.
        SetShown(Part, bShown);
        Part->RegisterComponent();
        Queue().Attach(*Part, DepartingFloor);
        return Part;
    }

    void SetShown(UStaticMeshComponent* Plate, bool bShown)
    {
        if (Plate) Plate->SetHiddenInGame(!bShown);
    }
}
