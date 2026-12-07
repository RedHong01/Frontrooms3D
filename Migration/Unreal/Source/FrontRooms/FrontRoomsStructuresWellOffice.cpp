#include "FrontRoomsStructuresWellOffice.h"

#include "FrontRoomsOfficeDressingRuntime.h"

namespace FrontRoomsStructuresWellOffice
{
    namespace
    {
        namespace Source=frontrooms::migration;
        using FRect=Source::RoomFurnishingRect;

        constexpr FRect Rect(float East,float North,float Width,float Depth)
        {
            return {East,North,East+Width,North+Depth};
        }

        int32 Dress(AActor& Owner,USceneComponent& Root,int32 Seed,FRect Floor,std::initializer_list<FRect> Clear)
        {
            Source::RoomFurnishingPlan Plan;
            Plan.eligible=true;
            Plan.kind=Source::RoomFillKind::Office;
            Plan.seed=Seed;
            Plan.ceiling=2.9f;
            Plan.floor=Floor;
            Plan.keepClear.assign(Clear);
            TArray<TObjectPtr<UStaticMeshComponent>> Furnishings;
            AddFrontRoomsOfficeDressing(Owner,Root,FVector(0.,0.,1290.),Plan,Furnishings);
            return Furnishings.Num();
        }
    }

    bool Build(AActor& Owner,USceneComponent& Root,FCounts& Out)
    {
        // FrontRoomsStructuresWell.DressOffices places both rooms at F2 and gives the source kit no columns.
        Out.East=Dress(Owner,Root,2041,Rect(15.08f,3.08f,5.84f,17.84f),
            {Rect(15.08f,12.4f,5.84f,2.2f),Rect(18.9f,9.2f,2.f,2.6f),
             Rect(15.08f,3.8f,1.4f,1.4f),Rect(15.08f,18.8f,1.6f,1.6f)});
        Out.South=Dress(Owner,Root,2042,Rect(6.08f,3.08f,8.84f,5.84f),
            {Rect(13.4f,3.8f,1.5f,1.4f)});
        return Out.East>0 && Out.South>0;
    }
}
