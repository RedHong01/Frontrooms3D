#include "FrontRoomsFurniturePileRuntime.h"
#include "FrontRoomsPropForms.h"

#include "../../../UnrealCore/FrontRoomsRoomFurnishing.hpp"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#include "Tasks/Task.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/StrongObjectPtr.h"

namespace FrontRoomsFurniturePileRuntime
{
    namespace
    {
        using namespace frontrooms::migration;
        using FObject = TSharedPtr<FJsonObject>;
        using FValues = TArray<TSharedPtr<FJsonValue>>;
        constexpr double CmPerMetre = 100.0;

        const FValues& List(const FObject& Object, const TCHAR* Key)
        {
            static const FValues Empty;
            const FValues* Out = nullptr;
            return Object && Object->TryGetArrayField(Key, Out) ? *Out : Empty;
        }

        FObject Object(const FObject& Source, const TCHAR* Key)
        {
            const FObject* Out = nullptr;
            return Source && Source->TryGetObjectField(Key, Out) ? *Out : FObject();
        }

        FString Text(const FObject& Source, const TCHAR* Key)
        {
            FString Out;
            if (Source) Source->TryGetStringField(Key, Out);
            return Out;
        }

        double Number(const FObject& Source, const TCHAR* Key, double Default = 0.0)
        {
            double Out;
            return Source && Source->TryGetNumberField(Key, Out) && FMath::IsFinite(Out) ? Out : Default;
        }

        bool Flag(const FObject& Source, const TCHAR* Key)
        {
            bool Out;
            return Source && Source->TryGetBoolField(Key, Out) && Out;
        }

        PileVector Vector(const FObject& Source)
        {
            return {static_cast<float>(Number(Source, TEXT("x"))), static_cast<float>(Number(Source, TEXT("y"))),
                static_cast<float>(Number(Source, TEXT("z")))};
        }

        FVector ToUnreal(PileVector P)
        {
            return FVector(P.z, P.x, P.y) * CmPerMetre;
        }

        PileClass Category(const FString& Text)
        {
            static const TMap<FString, PileClass> Classes = {
                {TEXT("Seat"), PileClass::Seat}, {TEXT("Table"), PileClass::Table}, {TEXT("Case"), PileClass::Case},
                {TEXT("Soft"), PileClass::Soft}, {TEXT("Tall"), PileClass::Tall}, {TEXT("Screen"), PileClass::Screen},
                {TEXT("Crate"), PileClass::Crate}, {TEXT("Small"), PileClass::Small}
            };
            if (const auto* Match = Classes.Find(Text)) return *Match;
            return PileClass::Other;
        }

        bool ReadKit(const FObject& Row, PileKit& Kit, TArray<FSourceBox>& Collision)
        {
            const FString Name = Text(Row, TEXT("kit"));
            const FString Source = Text(Row, TEXT("modelSource"));
            const auto Minimum = Object(Row, TEXT("min")), Maximum = Object(Row, TEXT("max"));
            if (Name.IsEmpty() || !Source.StartsWith(TEXT("Assets/Resources/Props/Models/")) || !Minimum || !Maximum) return false;
            Kit.name = TCHAR_TO_UTF8(*Name);
            Kit.sourceModel = TCHAR_TO_UTF8(*Source);
            Kit.minimum = Vector(Minimum);
            Kit.maximum = Vector(Maximum);
            if (Kit.maximum.x < Kit.minimum.x || Kit.maximum.y < Kit.minimum.y || Kit.maximum.z < Kit.minimum.z) return false;
            Kit.category = Category(Text(Row, TEXT("className")));
            Kit.mass = static_cast<int32>(Number(Row, TEXT("mass"), -1));
            Kit.tolerance = static_cast<float>(Number(Row, TEXT("tolerance")));
            Kit.officePalette = Text(Row, TEXT("palette")) == TEXT("office90s");
            Kit.officeOnly = Flag(Row, TEXT("officeOnly"));
            Kit.topper = Flag(Row, TEXT("topper"));
            Kit.walkthrough = Flag(Row, TEXT("walkthrough"));
            if (Kit.category == PileClass::Other || Kit.mass < 0 || Kit.mass > 3 || Kit.tolerance <= 0) return false;
            for (const auto& Data : List(Row, TEXT("states")))
            {
                const auto State = Data->AsNumber();
                if (State < 0 || State > 5 || State != FMath::FloorToDouble(State)) return false;
                Kit.states.push_back(static_cast<PileRest>(static_cast<uint8>(State)));
            }
            if (Kit.states.empty()) return false;

            for (const auto& Data : List(Row, TEXT("supports")))
            {
                const auto Support = Data->AsObject();
                const auto& Centre = List(Support, TEXT("centre"));
                const auto& Size = List(Support, TEXT("size"));
                if (Centre.Num() < 3 || Size.Num() < 2) continue;
                Kit.supports.push_back({{static_cast<float>(Centre[0]->AsNumber()), static_cast<float>(Centre[1]->AsNumber()),
                    static_cast<float>(Centre[2]->AsNumber())}, static_cast<float>(Size[0]->AsNumber()), static_cast<float>(Size[1]->AsNumber())});
            }

            for (const auto& Data : List(Row, TEXT("colliders")))
            {
                const auto Box = Data->AsObject();
                const auto& Centre = List(Box, TEXT("centre"));
                const auto& Size = List(Box, TEXT("size"));
                if (Centre.Num() < 3 || Size.Num() < 3) return false;
                Collision.Add({FVector(Centre[2]->AsNumber(), Centre[0]->AsNumber(), Centre[1]->AsNumber()) * CmPerMetre,
                    FVector(Size[2]->AsNumber(), Size[0]->AsNumber(), Size[1]->AsNumber()) * CmPerMetre});
            }
            const bool bBlocks = Kit.category != PileClass::Small && (Kit.maximum - Kit.minimum).Length() > .5f && !Kit.walkthrough;
            return bBlocks == Flag(Row, TEXT("blocks"));
        }

        bool ExactCollision(UStaticMesh& Mesh, const TArray<FSourceBox>& Expected)
        {
            const UBodySetup* Body = Mesh.GetBodySetup();
            if (!Body || Body->AggGeom.BoxElems.Num() != Expected.Num()) return false;
            constexpr double ToleranceCm = .1;
            for (int32 Index = 0; Index < Expected.Num(); ++Index)
            {
                const FKBoxElem& Shape = Body->AggGeom.BoxElems[Index];
                if (!Shape.Center.Equals(Expected[Index].CentreCm, ToleranceCm) || !Shape.Rotation.IsNearlyZero() ||
                    !FVector(Shape.X, Shape.Y, Shape.Z).Equals(Expected[Index].SizeCm, ToleranceCm)) return false;
            }
            return true;
        }

        /** Tools/UnrealMigration/gen_pile_shapes.py writes them, in the order of the catalog. */
        bool ReadShapes(const std::vector<PileKit>& Kits, std::vector<PileShape>& Out)
        {
            TArray<uint8> Bytes;
            if (!FFileHelper::LoadFileToArray(Bytes, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/furniture-pile-shapes.bin")))) return false;
            FMemoryReader In(Bytes);
            uint32 Magic = 0, Version = 0, Count = 0;
            In << Magic << Version << Count;
            if (Magic != 0x53505246u || Version != 2 || Count != Kits.size()) return false;
            Out.reserve(Count);
            for (const PileKit& Kit : Kits)
            {
                uint32 Length = 0, Points = 0;
                In << Length;
                if (In.IsError() || Length > 200) return false;
                std::string Name(Length, '\0');
                In.Serialize(Name.data(), Length);
                In << Points;
                struct FPacked { int16 At[3]; int8 Out[4]; };
                static_assert(sizeof(FPacked) == 10);
                if (In.IsError() || Name != Kit.name || Points == 0 || int64(Points) * int64(sizeof(FPacked)) > In.TotalSize() - In.Tell()) return false;
                TArray<FPacked> Packed;
                Packed.SetNumUninitialized(Points);
                In.Serialize(Packed.GetData(), int64(Points) * sizeof(FPacked));
                PileShape& Shape = Out.emplace_back();
                Shape.points.reserve(Points);
                for (const FPacked& Point : Packed)
                    Shape.points.push_back({{Point.At[0] * .001f, Point.At[1] * .001f, Point.At[2] * .001f}, {Point.Out[0] * .01f, Point.Out[1] * .01f, Point.Out[2] * .01f}});
            }
            return !In.IsError();
        }
    }

    TSharedPtr<FCatalog> FCatalog::Load(FString& Error)
    {
        Error.Reset();
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/furniture-pile-catalog.json");
        FString Json;
        FObject Document;
        if (!FFileHelper::LoadFileToString(Json, *Path) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Document) ||
            Text(Document, TEXT("schema")) != TEXT("frontrooms.unreal.furniture-pile") ||
            Number(Document, TEXT("version")) != 1.0)
        {
            Error = FString::Printf(TEXT("Could not read the authored furniture pile catalog %s."), *Path);
            return nullptr;
        }

        auto Out = MakeShared<FCatalog>();
        const auto& Pieces = List(Document, TEXT("pieces"));
        Out->Kits.reserve(Pieces.Num());
        for (const auto& Asset : Pieces)
        {
            const auto Row = Asset->AsObject();
            const FString Mesh = Text(Row, TEXT("mesh"));
            PileKit Kit;
            TArray<FSourceBox> Boxes;
            if (!ReadKit(Row, Kit, Boxes) || !Mesh.StartsWith(TEXT("/Game/FrontRooms/UnityImported/Props/")) ||
                !FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(Mesh)) ||
                (!Out->Kits.empty() && Out->Kits.back().name >= Kit.name))
            {
                Error = FString::Printf(TEXT("Furniture pile catalog has an invalid kit or package for %s."), *Text(Row, TEXT("kit")));
                return nullptr;
            }
            Out->Kits.push_back(MoveTemp(Kit));
            Out->Meshes.Add(FSoftObjectPath(Mesh));
            Out->Collision.Add(MoveTemp(Boxes));
        }
        if (Out->Kits.empty())
        {
            Error = TEXT("Furniture pile catalog contains no source kits.");
            return nullptr;
        }
        if (!ReadShapes(Out->Kits, Out->Shapes))
        {
            Error = TEXT("furniture-pile-shapes.bin is missing or belongs to another catalog (Tools/UnrealMigration/gen_pile_shapes.py).");
            return nullptr;
        }
        return Out;
    }

    FurniturePilePlan FCatalog::Plan(float Radius, float Ceiling, int32 Seed) const { return SolveFurniturePile(Kits, Radius, Ceiling, Seed); }

    FurniturePilePlan FCatalog::Settled(float Radius, float Ceiling, int32 Seed, std::vector<PileSettled>* Report) const
    {
        FurniturePilePlan Result = Plan(Radius, Ceiling, Seed);
        auto Said = SettleFurniturePile(Kits, Shapes, Radius, Result);
        if (Report) *Report = MoveTemp(Said);
        return Result;
    }

    const FCatalog* FCatalog::Shared()
    {
        static const auto Loaded = []()
        {
            FString Error;
            auto Catalog = Load(Error);
            if (!Catalog) UE_LOG(LogTemp, Warning, TEXT("%s"), *Error);
            return Catalog;
        }();
        return Loaded.Get();
    }

    bool Build(AActor& Owner, USceneComponent& Root, const FCatalog& Catalog,
        const RoomFurnishingPlan& Furnishing, const FVector& ChunkOffset,
        TArray<TObjectPtr<UStaticMeshComponent>>& Components, FString& Error)
    {
        const FFrontRoomsStreamClock Whole;
        auto Work = BuildInSteps(Owner, Root, Catalog, Furnishing, ChunkOffset, Components, Error, Whole);
        while (!Work.Advance()) {}
        return Error.IsEmpty();
    }

    FFrontRoomsStreamWork BuildInSteps(AActor& Owner, USceneComponent& Root, const FCatalog& Catalog,
        const RoomFurnishingPlan& Furnishing, FVector ChunkOffset,
        TArray<TObjectPtr<UStaticMeshComponent>>& Components, FString& Error, const FFrontRoomsStreamClock& Clock)
    {
        Error.Reset();
        if (Furnishing.kind != RoomFillKind::Pile || !Furnishing.pile) co_return;
        FFrontRoomsStreamSteps Steps("PilePlan");
        const auto& Site = *Furnishing.pile;
        // What lies where follows from the plan alone, so it may be worked out beside the game.
        auto Settling = UE::Tasks::Launch(TEXT("FrontRoomsFurniturePile"), [Shared = Catalog.AsShared(), Radius = Site.radius, Ceiling = Furnishing.ceiling, Seed = Furnishing.seed]
        {
            return Shared->Settled(Radius, Ceiling, Seed);
        });
        // That takes a few frames. Should it ever take many, the room does not wait any longer but has it finished now.
        constexpr int32 Patience = 40;
        for (int32 Turn = 0; !Settling.IsCompleted(); ++Turn)
        {
            if (Clock.Deadline == MAX_dbl || Turn >= Patience) Settling.Wait();
            else co_await Clock.Stop(Steps);
        }
        const FurniturePilePlan Plan = Settling.GetResult();
        const FVector Origin = ChunkOffset + ToUnreal({Site.x, 0.f, Site.z});
        TMap<int32, TStrongObjectPtr<UStaticMesh>> Loaded;
        for (const auto& Piece : Plan.placements)
        {
            const int32 Index = static_cast<int32>(Piece.kit);
            if (Loaded.Contains(Index)) continue;
            auto* Mesh = Cast<UStaticMesh>(Catalog.Meshes[Index].TryLoad());
            const auto& Boxes = Catalog.Collision[Index];
            if (!Mesh || (Piece.blocks && !Boxes.IsEmpty() && !ExactCollision(*Mesh, Boxes)))
            {
                Error = FString::Printf(TEXT("Furniture pile kit %s lacks its authored mesh or box collision."), *Catalog.Meshes[Index].ToString());
                co_return;
            }
            FrontRoomsPropForms::Warm(Mesh);
            Loaded.Emplace(Index, Mesh);
        }

        Steps.Next("PileMount");
        for (const auto& Piece : Plan.placements)
        {
            co_await Clock.Pause(Steps);
            const int32 Index = static_cast<int32>(Piece.kit);
            const auto Q = Piece.rotation;
            auto* Component = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Component->SetupAttachment(&Root);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetRelativeLocation(Origin + ToUnreal(Piece.localPosition));
            Component->SetRelativeRotation(FQuat(Q.z, Q.x, Q.y, Q.w).GetNormalized());
            Component->SetStaticMesh(FrontRoomsPropForms::At(Loaded.FindChecked(Index).Get(), FrontRoomsPropForms::InMap(Root, Component->GetRelativeLocation())));
            Component->SetCollisionProfileName(Piece.blocks && !Catalog.Collision[Index].IsEmpty() ?
                UCollisionProfile::BlockAllDynamic_ProfileName : UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->RegisterComponent();
            Components.Add(Component);
        }
    }
}
