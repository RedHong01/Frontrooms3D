#pragma once

#include <cstdint>
#include <initializer_list>

namespace frontrooms::migration::run_study
{
    struct FrameChoices
    {
        int look=2;
        bool bodyT2=true,tube=true;
        int pendingLook=-1,pendingBody=-1,pendingTube=-1;
        bool doorEntrance=false;
        int pendingDoor=-1;

        constexpr int EffectiveLook() const { return tube?look:0; }
        constexpr int SelectedLook() const { return pendingLook<0?look:pendingLook; }
        constexpr bool SelectedBody() const { return pendingBody<0?bodyT2:pendingBody==1; }
        constexpr bool SelectedTube() const { return pendingTube<0?tube:pendingTube==1; }

        constexpr void PressB(bool armed) { Set(bodyT2,pendingBody,!SelectedBody(),armed); }
        constexpr void PressH(bool armed) { Set(tube,pendingTube,!SelectedTube(),armed); }
        constexpr void PressL(bool armed)
        {
            const int next=(SelectedLook()+1)%4;
            if (armed) { look=next; pendingLook=-1; }
            else pendingLook=next;
            if (next!=0 && !SelectedTube()) Set(tube,pendingTube,true,armed);
        }

        constexpr bool SelectedDoor() const { return pendingDoor<0?doorEntrance:pendingDoor==1; }

        constexpr bool PressO(bool armed,bool receding)
        {
            if (receding) return false;
            Set(doorEntrance,pendingDoor,!SelectedDoor(),armed);
            return armed;
        }

        constexpr bool Rearm(bool receding=false)
        {
            const bool applyDoor=pendingDoor>=0 || (receding && doorEntrance);
            look=SelectedLook();
            bodyT2=SelectedBody();
            tube=SelectedTube();
            doorEntrance=!receding && SelectedDoor();
            pendingLook=pendingBody=pendingTube=pendingDoor=-1;
            return applyDoor;
        }

    private:
        static constexpr void Set(bool& current,int& pending,bool value,bool armed)
        {
            if (armed) { current=value; pending=-1; }
            else pending=value?1:0;
        }
    };

    enum class FrameKey : std::uint8_t
    {
        Look,Row,Alarm,Reduce,Length,Body,Reset,Entrance,Tube,Treatment,
        RepeatStop,PreviousStop,NextStop
    };

    constexpr std::uint16_t KeyFlag(FrameKey key)
    {
        return static_cast<std::uint16_t>(1u<<static_cast<unsigned>(key));
    }

    template<class Send>
    constexpr void ApplyFrameKeys(std::uint16_t flags,Send send)
    {
        // R and the brackets return early from the gallery's Keys(), but SP7 handles X in Tick().
        for (const auto key : {FrameKey::RepeatStop,FrameKey::PreviousStop,FrameKey::NextStop})
            if (flags&KeyFlag(key))
            {
                send(key);
                if (flags&KeyFlag(FrameKey::Treatment)) send(FrameKey::Treatment);
                return;
            }
        for (const auto key : {FrameKey::Look,FrameKey::Row,FrameKey::Alarm,FrameKey::Reduce,
            FrameKey::Length,FrameKey::Body,FrameKey::Reset,FrameKey::Entrance,FrameKey::Tube,FrameKey::Treatment})
            if (flags&KeyFlag(key)) send(key);
    }
}
