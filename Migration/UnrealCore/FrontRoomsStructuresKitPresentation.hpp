#pragma once

#include "FrontRoomsStructuresKitRow.hpp"

namespace frontrooms::migration::kit_presentation
{
    namespace Row=kit_row;
    using Row::Point;
    using Row::Hall;

    enum class Finish { Ink, Light, Accent };

    struct Mark
    {
        Point min,max;
        Finish finish;
    };

    template<class Emit>
    void Units(Hall hall,Emit&& out)
    {
        const auto z=Row::HallZ(hall);
        const bool tile=Row::IsTiled(hall);
        const float clear=tile?.19f:0.f, shift=tile?.12f:0.f;
        for (int i=1;i<5;++i)
        {
            const float f=.6f*i;
            out(Mark{{f-.006f,.0005f,z+clear},{f+.006f,.0035f,z+3.f},Finish::Ink});
            out(Mark{{clear,.0005f,z+f-.006f},{3.f,.0035f,z+f+.006f},Finish::Ink});
        }
        const int steps=static_cast<int>(std::round(-Row::BelowY(hall)/Row::PlinthStep));
        for (int i=0;i<steps;++i)
        {
            const auto finish=i%2==0?Finish::Ink:Finish::Light;
            out(Mark{{.10f+shift,i*Row::PlinthStep,z+2.82f},{.18f+shift,(i+1)*Row::PlinthStep,z+2.9f},finish});
        }
        out(Mark{{.08f+shift,steps*Row::PlinthStep-.01f,z+2.80f},
            {.20f+shift,steps*Row::PlinthStep+.01f,z+2.92f},Finish::Accent});
    }
}
