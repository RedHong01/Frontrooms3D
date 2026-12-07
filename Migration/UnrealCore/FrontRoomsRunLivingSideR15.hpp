#pragma once

#include "FrontRoomsRunLightLeavesSideArt.hpp"

namespace frontrooms::migration::run_recede::light_leaves::living::r15
{
    struct FAuthoredFixture
    {
        int mesh,flags,queue;
        Point translation;
        body::Rotation rotation;
        Point scale;
    };

    struct FGeneratedFixture
    {
        Point min,max,center,size;
        int flags,queue;
    };

    #include "FrontRoomsRunLivingSideR15Data.inl"

    inline Bounds Properties(int flags,int queue)
    {
        Bounds result{};
        result.longShell=(flags&1)!=0;
        result.head=(flags&2)!=0;
        result.originalBlocks=(flags&4)!=0;
        result.band=(flags&8)!=0;
        result.ownedByTreatment=(flags&16)!=0;
        result.hasMaterial=(flags&32)!=0;
        result.enabled=(flags&64)!=0;
        result.queue=queue;
        return result;
    }

    inline std::vector<Bounds> Fixtures()
    {
        std::vector<Bounds> result;
        result.reserve(std::size(FixtureOrder));
        for(int index:FixtureOrder)
        {
            if(index>=0)
            {
                const auto& src=AuthoredFixtures[index];
                result.push_back(OriginalFbxRendererBounds(FixtureMeshes[src.mesh],src.translation,src.rotation,
                    src.scale,Properties(src.flags,src.queue)));
            }
            else
            {
                const auto& src=GeneratedFixtures[-1-index];
                auto b=Properties(src.flags,src.queue);
                b.min=src.min;
                b.max=src.max;
                b.center=src.center;
                b.size=src.size;
                result.push_back(b);
            }
        }
        return result;
    }
}
