#pragma once

#include "FrontRoomsRunStudyLength.hpp"

#include <cstdint>
#include <optional>

namespace frontrooms::migration::run_study
{
    enum class Treatment { Today=1, FarShore, LightLeaves, LookBack, DreamRun };

    struct Preferences
    {
        Treatment treatment=Treatment::Today;
        int leavesRow=0,look=2;
        bool farGate=true,tailAtStep=false,gentleBelt=false,phoneStrips=false,livingSide=false;
        bool bodyT2=true,tube=true,doorEntrance=false;
        LengthVariant variant=LengthVariant::Recede42;

        // Older travel states used one bit for the two receding lengths.
        // Carry the complete original length choice in the same session memory.
        constexpr std::uint32_t Pack() const
        {
            return (4u<<16) | (std::uint32_t(doorEntrance)<<29) | (std::uint32_t(!bodyT2)<<24) | (std::uint32_t(!tube)<<25) |
                (std::uint32_t(variant)<<26) | static_cast<std::uint32_t>(treatment) | (std::uint32_t(leavesRow)<<3) |
                (std::uint32_t(look)<<8) | (std::uint32_t(!farGate)<<11) |
                (std::uint32_t(tailAtStep)<<12) | (std::uint32_t(gentleBelt)<<13) |
                (std::uint32_t(phoneStrips)<<14) | (std::uint32_t(livingSide)<<15);
        }

        static constexpr std::optional<Preferences> Unpack(std::uint32_t value)
        {
            const auto treatment=value&7u;
            const auto row=(value>>3)&31u;
            const auto version=(value>>16)&255u;
            const auto length=(value>>26)&7u;
            if (version<1u || version>4u || treatment<1u || treatment>5u || row>=25u ||
                (version==1u && value>>24) || (version==2u && value>>26) || (version==3u && value>>29) ||
                value>>30 || (version>=3u && length>=Lengths.size())) return std::nullopt;
            const auto variant=version>=3u?static_cast<LengthVariant>(length):
                (value&(1u<<10))!=0?LengthVariant::Recede36:LengthVariant::Recede42;
            return Preferences{static_cast<Treatment>(treatment),static_cast<int>(row),static_cast<int>((value>>8)&3u),
                (value&(1u<<11))==0, (value&(1u<<12))!=0, (value&(1u<<13))!=0, (value&(1u<<14))!=0,
                (value&(1u<<15))!=0, (value&(1u<<24))==0, (value&(1u<<25))==0, (value&(1u<<29))!=0, variant};
        }
    };

    constexpr Treatment NextTreatment(Treatment current,bool reverse)
    {
        constexpr int Count=static_cast<int>(Treatment::DreamRun);
        const int index=static_cast<int>(current)-1;
        return static_cast<Treatment>((index+(reverse?Count-1:1))%Count+1);
    }
}
