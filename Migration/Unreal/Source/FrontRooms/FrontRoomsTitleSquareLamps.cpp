#include "FrontRoomsTitleSquareLamps.h"
#include "FrontRoomsSquareLamps.h"

#include "Dom/JsonObject.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsTitleSquareLamps
{
    namespace
    {
        using FObject = TSharedPtr<FJsonObject>;
        using FValues = TArray<TSharedPtr<FJsonValue>>;

        constexpr TCHAR LongKit[] = TEXT("Troffer_L03");
        constexpr TCHAR SquareKit[] = TEXT("Troffer_L11");
        constexpr float PairSpotDegrees = 2.f * FrontRoomsSquareLamps::OuterDegrees;

        int32 Id(const FJsonObject& Object, const TCHAR* Key)
        {
            int32 Out = INDEX_NONE;
            Object.TryGetNumberField(Key, Out);
            return Out;
        }

        FValues Rows(const FJsonObject& Object, const TCHAR* Key)
        {
            const FValues* Out = nullptr;
            return Object.TryGetArrayField(Key, Out) ? *Out : FValues();
        }

        FObject Copy(const FObject& Source) { return MakeShared<FJsonObject>(*Source); }

        FValues Remap(const FValues& Numbers, const TMap<int32, int32>& Changed)
        {
            FValues Out;
            for (const auto& Value : Numbers)
            {
                const int32 Old = static_cast<int32>(Value->AsNumber());
                Out.Add(MakeShared<FJsonValueNumber>(Changed.Contains(Old) ? Changed[Old] : Old));
            }
            return Out;
        }

        void MoveNorth(FJsonObject& Node, double Cm)
        {
            const FObject* Position = nullptr;
            const FObject Moved = Node.TryGetObjectField(TEXT("position"), Position) ? Copy(*Position) : MakeShared<FJsonObject>();
            double North = 0.;
            Moved->TryGetNumberField(TEXT("z"), North);
            Moved->SetNumberField(TEXT("z"), North + Cm * .01);
            Node.SetObjectField(TEXT("position"), Moved);
        }

        struct FKitSwap
        {
            TMap<int32, int32> Meshes, Materials;

            void Apply(FJsonObject& Node) const
            {
                if (const int32* Mesh = Meshes.Find(Id(Node, TEXT("mesh")))) Node.SetNumberField(TEXT("mesh"), *Mesh);
                Node.SetArrayField(TEXT("materials"), Remap(Rows(Node, TEXT("materials")), Materials));
            }
        };

        /** The room lights each pair by one spot, which its light function shapes. The tight shadow lamps stay one plain spot. */
        void MarkSpot(FJsonObject& Node)
        {
            const FObject* Light = nullptr;
            double Angle = 0.;
            if (!Node.TryGetObjectField(TEXT("light"), Light) || !(*Light)->TryGetNumberField(TEXT("spotAngle"), Angle) ||
                !FMath::IsNearlyEqual(Angle, PairSpotDegrees, .01)) return;
            const FObject Marked = Copy(*Light);
            Marked->SetBoolField(PairField, true);
            Node.SetObjectField(TEXT("light"), Marked);
        }
    }

    void Rehang(FJsonObject& Family, TArray<FString>& Meshes, TArray<FString>& Materials)
    {
        const int32 LongLens = Meshes.IndexOfByPredicate([](const FString& Path) { return Path.EndsWith(FString(LongKit) + TEXT("_Lens")); });
        FValues Nodes = Rows(Family, TEXT("nodes"));
        TSet<int32> Frames;
        for (const auto& Entry : Nodes)
            if (const auto Node = Entry->AsObject(); LongLens != INDEX_NONE && Id(*Node, TEXT("mesh")) == LongLens)
                Frames.Add(Id(*Node, TEXT("parent")));
        if (Frames.IsEmpty()) return;

        FKitSwap Swap;
        for (int32 Mesh = 0, Count = Meshes.Num(); Mesh < Count; ++Mesh)
            if (Meshes[Mesh].Contains(LongKit)) Swap.Meshes.Add(Mesh, Meshes.AddUnique(Meshes[Mesh].Replace(LongKit, SquareKit)));
        // Names only: the catalog is also read on a worker, which must not touch assets.
        const int32 LensMaterial = Materials.AddUnique(TEXT("/Game/FrontRooms/UnityImported/Materials/M_Troffer_L11_Lens.M_Troffer_L11_Lens"));
        const int32 SoilMaterial = Materials.AddUnique(TEXT("/Game/FrontRooms/UnityImported/LampEffects/M_Troffer_L11_Soil.M_Troffer_L11_Soil"));

        // A frame hangs lens, housing, soil and light. Its parts move to the southern lamp and are repeated for the northern one.
        TMap<int32, int32> Northern;
        for (int32 At = 0, Count = Nodes.Num(); At < Count; ++At)
        {
            const FObject Node = Copy(Nodes[At]->AsObject());
            const int32 Parent = Id(*Node, TEXT("parent"));
            const bool bPart = Frames.Contains(Parent);
            const int32* NorthParent = Northern.Find(Parent);
            bool bLight = false;
            Node->TryGetBoolField(TEXT("hasLight"), bLight);
            if (Frames.Contains(At)) MoveNorth(*Node, FrontRoomsSquareLamps::FromTrofferCm);
            else if (bPart && bLight) MarkSpot(*Node);
            else if (bPart || NorthParent)
            {
                const auto SourceMaterials = Rows(*Node, TEXT("materials"));
                const int32 Mesh = Id(*Node, TEXT("mesh"));
                Swap.Materials.Reset();
                if (Meshes.IsValidIndex(Mesh) && SourceMaterials.Num() == 1)
                {
                    const int32 Old = static_cast<int32>(SourceMaterials[0]->AsNumber());
                    if (Meshes[Mesh].EndsWith(TEXT("_Lens"))) Swap.Materials.Add(Old, LensMaterial);
                    else if (Meshes[Mesh].EndsWith(TEXT("_Soil"))) Swap.Materials.Add(Old, SoilMaterial);
                }
                Swap.Apply(*Node);
                const FObject North = Copy(Node);
                if (NorthParent) North->SetNumberField(TEXT("parent"), *NorthParent);
                else
                {
                    MoveNorth(*Node, -FrontRoomsSquareLamps::HalfOffsetCm);
                    MoveNorth(*North, FrontRoomsSquareLamps::HalfOffsetCm);
                }
                Northern.Add(At, Nodes.Add(MakeShared<FJsonValueObject>(North)));
            }
            else continue;
            Nodes[At] = MakeShared<FJsonValueObject>(Node);
        }

        FValues Lamps = Rows(Family, TEXT("lamps"));
        for (auto& Entry : Lamps)
        {
            const FObject Row = Copy(Entry->AsObject());
            const int32* North = Northern.Find(Id(*Row, TEXT("lens")));
            if (!North) continue;
            Row->SetNumberField(TEXT("second"), *North);
            Row->SetBoolField(PairField, true);
            Entry = MakeShared<FJsonValueObject>(Row);
        }

        FValues Lods = Rows(Family, TEXT("lods"));
        for (int32 At = 0, Count = Lods.Num(); At < Count; ++At)
        {
            const FObject Row = Lods[At]->AsObject();
            const int32* North = Northern.Find(Id(*Row, TEXT("node")));
            if (!North) continue;
            const FObject Group = Copy(Row);
            Group->SetNumberField(TEXT("node"), *North);
            FValues Levels;
            for (const auto& Level : Rows(*Row, TEXT("levels")))
            {
                const FObject Detail = Copy(Level->AsObject());
                Detail->SetArrayField(TEXT("renderers"), Remap(Rows(*Detail, TEXT("renderers")), Northern));
                Levels.Add(MakeShared<FJsonValueObject>(Detail));
            }
            Group->SetArrayField(TEXT("levels"), Levels);
            Lods.Add(MakeShared<FJsonValueObject>(Group));
        }

        Family.SetArrayField(TEXT("nodes"), Nodes);
        Family.SetArrayField(TEXT("lamps"), Lamps);
        Family.SetArrayField(TEXT("lods"), Lods);
        // Both lenses follow the lamp.
        Family.SetNumberField(TEXT("secondDrive"), 1);
    }
}
