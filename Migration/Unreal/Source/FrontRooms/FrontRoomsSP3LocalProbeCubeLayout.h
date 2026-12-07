#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace frontrooms::migration::sp3_cube_array
{
    inline constexpr int Faces=6, BytesPerTexel=4*sizeof(float);

    struct Mip
    {
        int index,side;
        std::size_t cubeOffset,arrayOffset,bytesPerCube;
    };

    // Both the oriented inputs and FTextureSource store each full mip contiguously.
    // Within an output mip, one cube occupies six consecutive DirectX face slices.
    template <class Visitor>
    bool VisitMips(int edge,int cubes,Visitor&& visit)
    {
        std::size_t cubeOffset=0;
        int index=0;
        for (int side=edge; side>0; side>>=1)
        {
            const auto bytes=static_cast<std::size_t>(side)*side*Faces*BytesPerTexel;
            if (!visit(Mip{index++,side,cubeOffset,cubeOffset*cubes,bytes})) return false;
            cubeOffset+=bytes;
        }
        return true;
    }

    template <class GetCube>
    void PackMip(std::uint8_t* dest,const Mip& mip,int cubes,GetCube&& source)
    {
        for (int cube=0;cube<cubes;++cube)
            std::memcpy(dest+cube*mip.bytesPerCube,source(cube)+mip.cubeOffset,mip.bytesPerCube);
    }
}
