#pragma once

#include <algorithm>
#include <array>
#include <cmath>

// The caught screen on desktop: the frame the player was seeing turns out to be the picture of an old television, and the camera backs
// away from it into a dark room. These are the numbers of the films the owner approved (Unity's FrontRoomsCaughtTvPlan, ...Stage,
// ...Words and ...Return): three sets, one slow move each, what the tube does when, the staircase of the words, and the way back through
// the channels into the next run. Metres in the room's own axes: x to the viewer's left, y up, z out of the glass. Seconds on the
// director's clock, which starts on the frame the copy covers the screen.
namespace frontrooms::migration::caughtTv
{
    enum class Set { Cart, Station, Office };

    struct Point { float x = 0.f, y = 0.f, z = 0.f; };

    inline float Clamp01(float value) { return std::clamp(value, 0.f, 1.f); }
    inline float Lerp(float from, float to, float share) { return from + (to - from) * share; }

    inline float Smoother(float t)
    {
        t = Clamp01(t);
        return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
    }

    struct Cue
    {
        float at = 0.f, seconds = 1.f;
        float Read(float t) const { return Smoother((t - at) / seconds); }
    };

    struct Plan
    {
        Set set = Set::Cart;
        float wordsAt = 4.25f;

        // The room: its floor at 0, the wall behind the set at wallZ.
        float wallZ = -.95f;
        bool ceiling = false;

        // The set, and its glass in the set's own axes: the middle's height, the rim's plane, half its size, how far the middle swells (by
        // the bow of its sides and of its top), how far forward of the rim the bezel's inner edge stands; the bezel's opening, half its size.
        Point tv;
        float tiltDegrees = 0.f;
        float faceY = .284f, faceZ = .206f, halfW = .2255f, halfH = .171f, sagX = .019f, sagY = .011f, recess = .018f;
        float openX = .2225f, openY = .168f;

        // The move. Sizes are the glass's height in heights of a 16:9 frame: the first frame's (and its one in a narrower window), the
        // dolly's end; then a creep. The sideways part starts a little later, on its own ease. endX, endY: where the glass's middle ends, in
        // frame heights from the frame's middle (right, up). The angles: how far the camera has gone round the set by then (right, up).
        float first = 1.42f, firstNarrow = 1.6f, last = .46f;
        float dollyAt = .95f, dolly = 4.8f, creep = .012f, arcFrom = .10f;
        float endX = -.34f, endY = .02f, azimuthDegrees = 14.f, elevationDegrees = 7.f;

        Cue bulge{.35f, 2.2f}, grey{.20f, 2.f}, falloff{.30f, 2.2f}, reflection{.50f, 2.4f}, edge{.30f, .9f}, stripes{.9f, 1.3f}, snow{.8f, 2.f};
        Cue signal{3.2f, 3.4f}, hum{3.f, 3.f};
        float signalEnd = .75f;

        // How much of each, in the root of the light; the raster's corner, bow and dark margin in half heights of the glass.
        float greyLevel = .13f, falloffLevel = .20f, reflectionLevel = 1.2f, rimLevel = .30f, corner = .20f, bow = .030f, margin = .050f;
        float snowLevel = .05f, humLevel = .02f, lost = .20f;

        // The screen's light and the room's lamps, against the cart's set.
        float screen = 1.f, lamp = 1.f;

        float FaceAspect() const { return halfW / halfH; }
    };

    // The camera's vertical field in a 16:9 frame and a wider one.
    inline constexpr float FieldDegrees = 38.f;
    inline float HalfFieldTangent() { return std::tan(FieldDegrees * .5f * 3.14159265f / 180.f); }

    inline Plan PlanFor(Set set)
    {
        Plan p;
        p.set = set;
        if (set == Set::Station)
        {
            // The reception's set on its wall bracket, seen from below. Its back bottom edge sits on the bracket's hinge.
            p.wordsAt = 5.4f;
            p.wallZ = 0.f;
            p.ceiling = true;
            p.tiltDegrees = 20.f;
            constexpr float Back = -.241f;
            const float tilt = p.tiltDegrees * 3.14159265f / 180.f;
            p.tv = {0.f, 2.36f + std::sin(tilt) * Back, .05f - std::cos(tilt) * Back};
            p.faceZ = .218f; p.sagX = .014f; p.sagY = .008f; p.recess = .006f;
            p.last = .36f; p.dollyAt = 1.05f; p.dolly = 5.3f; p.creep = .010f;
            p.endX = -.05f; p.endY = .15f; p.azimuthDegrees = -9.f; p.elevationDegrees = -10.f;
            p.signal = {2.6f, 3.6f}; p.signalEnd = .40f; p.reflectionLevel = .8f; p.screen = .70f;
        }
        else if (set == Set::Office)
        {
            // A desk monitor, a short pull, the words on its glass.
            p.wordsAt = 3.1f;
            p.wallZ = -1.05f;
            p.tv = {0.f, .741f, 0.f};
            p.faceY = .248f; p.faceZ = .186f; p.halfW = .149f; p.halfH = .113f; p.sagX = .011f; p.sagY = .006f; p.recess = .007f;
            p.openX = .150f; p.openY = .114f;
            p.last = .72f; p.dollyAt = .85f; p.dolly = 3.4f; p.creep = .008f;
            p.endX = 0.f; p.endY = .03f; p.azimuthDegrees = 7.f; p.elevationDegrees = 5.f;
            p.signal = {1.5f, 2.2f}; p.signalEnd = .22f; p.corner = .16f; p.screen = .30f; p.lamp = .50f;
        }
        else p.tv = {0.f, 1.0682f, 0.f};
        return p;
    }

    // How many times taller than a 16:9 frame the camera sees in this shape. The cart and the station keep 16:9's width in a narrower
    // window; the monitor keeps its height, so that its type stays large.
    inline float Taller(const Plan& p, float aspect)
    {
        return p.set == Set::Office ? 1.f : std::max(1.f, 16.f / 9.f / aspect);
    }

    // The glass's height in the first frame, in heights of that frame: in every shape the raster's edge lies outside it, and what shows is
    // the game's own picture.
    inline float First(const Plan& p, float aspect)
    {
        const float wide = aspect * 9.f / 16.f;
        if (wide > .999f) return p.first * wide;
        return p.set == Set::Office ? p.first : std::max(1.11f, p.firstNarrow * wide);
    }

    // A frame narrower than the glass: the wide picture must be taller still, or the glass's sides would have none.
    inline float Spare(const Plan& p, float aspect) { return std::max(1.f, p.FaceAspect() / aspect); }

    // The wide picture the glass needs, from a game camera whose half field has this tangent.
    inline float WideTangent(const Plan& p, float aspect, float gameTangent) { return gameTangent * First(p, aspect) * Spare(p, aspect); }

    // A time past every cue: the framing the move ends in.
    inline constexpr float Settled = 60.f;

    // The camera at one moment: the glass's height in heights of a 16:9 frame, and how much of the sideways part it has done.
    struct Framing { float size = 1.f, arc = 0.f; };

    // The camera's distance eases in and out (the size on the screen is one over it): slow to start, quickest while the rim and the set
    // come in, long and soft to land. Then a creep that dies out over about ten seconds: words on a glass must not shrink for ever.
    inline float SizeAt(const Plan& p, float aspect, float t)
    {
        const float from = First(p, aspect) * Taller(p, aspect);
        const float u = Clamp01((t - p.dollyAt) / p.dolly);
        const float rest = std::max(0.f, t - p.dollyAt - p.dolly * .8f);
        constexpr float CreepEnd = 10.f;
        const float crept = p.creep * CreepEnd * (1.f - std::exp(-rest * rest / (rest + 1.f) / CreepEnd));
        return from / (1.f + (from / p.last - 1.f) * u * u * (3.f - 2.f * u)) * std::exp(-crept);
    }

    inline float ArcAt(const Plan& p, float t) { return Smoother(((t - p.dollyAt) / p.dolly - p.arcFrom) / (1.f - p.arcFrom)); }

    // Reduced motion: the end of the move at once, without its creep.
    inline Framing FramingAt(const Plan& p, float aspect, float t, bool still)
    {
        return still ? Framing{p.last, 1.f} : Framing{SizeAt(p, aspect, t), ArcAt(p, t)};
    }

    // Where the camera stands and looks, round the set's own axes.
    struct Pose
    {
        Point eye;                    // from the glass's middle, in the set's axes
        float turnRight = 0.f;        // then the look, turned so that the glass ends where the words leave it room (radians)
        float turnUp = 0.f;
        float fieldTangent = 0.f;     // half the vertical field
    };

    inline Pose PoseOf(const Plan& p, float aspect, Framing framing)
    {
        const float tangent = HalfFieldTangent();
        const float distance = p.halfH / (tangent * framing.size);
        const float azimuth = p.azimuthDegrees * framing.arc * 3.14159265f / 180.f, elevation = p.elevationDegrees * framing.arc * 3.14159265f / 180.f;
        Pose pose;
        // Up by the elevation, then round to the viewer's right, which is -x.
        pose.eye = {-std::sin(azimuth) * std::cos(elevation) * distance, std::sin(elevation) * distance, std::cos(azimuth) * std::cos(elevation) * distance};
        pose.turnRight = std::atan(-p.endX * framing.arc * 2.f * tangent);
        pose.turnUp = -std::atan(p.endY * framing.arc * 2.f * tangent);
        pose.fieldTangent = tangent * Taller(p, aspect);
        return pose;
    }

    // What the warning had already made of the picture when the catch came: how far it was a tube (0 when nothing had).
    struct Approach { float tube = 0.f; bool snowing = false; };

    // The tube at one moment, 0 to 1 of the plan's levels.
    struct Tube
    {
        float swell = 0.f, grey = 0.f, falloff = 0.f, reflection = 0.f, edge = 0.f, signal = 1.f;
        float snow = 0.f, hum = 0.f, worn = 0.f;   // the picture's faults; none of them with the flashing reduced
        float colour = 0.f;
    };

    inline Tube TubeAt(const Plan& p, float t, const Approach& before, bool steady)
    {
        Tube tube;
        tube.swell = Lerp(before.tube, 1.f, p.bulge.Read(t));
        tube.grey = Lerp(before.tube, 1.f, p.grey.Read(t));
        tube.falloff = p.falloff.Read(t);
        tube.reflection = p.reflection.Read(t);
        tube.edge = p.edge.Read(t);
        tube.signal = Lerp(1.f, p.signalEnd, p.signal.Read(t));
        const float eased = before.snowing ? 1.f : Smoother(t / .5f);   // the frame before the catch had none
        tube.worn = eased;
        tube.snow = steady ? 0.f : eased;
        tube.hum = steady ? 0.f : p.hum.Read(t);
        return tube;
    }

    // The light of the screen on what stands round it, and the room's own lamps, in the source's units. It follows the picture's slow level,
    // never its snow. The room comes up as the camera backs off, so that no edge pops; its lamp is always there.
    struct Lights { float screen = 0.f, bezel = 0.f, lamp = 0.f, back = 0.f; };

    inline Lights LightsAt(const Plan& p, float aspect, float size, float grey, float glow = 1.f)
    {
        const float from = First(p, aspect) * Taller(p, aspect);
        const float move = std::log(from / size) / std::log(from / p.last);
        const float lit = p.screen * Lerp(.75f, 1.f, grey) * Lerp(.55f, 1.f, Smoother(move * 1.4f)) * glow;
        const float room = p.lamp * Lerp(.30f, 1.f, Smoother(move * 1.25f));
        return {.42f * lit, .060f * lit, .95f * room, .70f * room};
    }

    // From the copy of the game's picture to the stage's.
    inline constexpr float MixAt = .14f, MixSeconds = .45f, StillMixSeconds = .5f;
    inline float MixOf(float t, bool still) { return still ? Smoother(t / StillMixSeconds) : Smoother((t - MixAt) / MixSeconds); }

    // The words. Each row is a card: they come down a staircase one after another from the right, and leave as they came.
    namespace words
    {
        inline constexpr float DealAt = .04f, DealStep = .13f, DealStepLeast = .09f, DealSpread = 1.9f, DealFrom = 28.f, DealX = .34f, DealSeen = .24f;
        inline constexpr float StillAt = .6f, StillSeconds = .10f;

        struct Card { float x = 0.f, seen = 0.f; };   // units right of its place, and what the eye sees of it

        inline float OutCubic(float u) { u = 1.f - Clamp01(u); return 1.f - u * u * u; }

        // Seconds from the start of the picture to the first card.
        inline float StartOf(const Plan& p, bool still) { return still ? StillAt : p.wordsAt; }

        inline Card Dealt(int index, int count, float t, bool still)
        {
            if (still) return {0.f, OutCubic(t / StillSeconds)};
            const float step = std::clamp(DealSpread / float(std::max(1, count - 1)), DealStepLeast, DealStep);
            const float u = t - DealAt - float(index) * step;
            const float left = 1.f - Clamp01(u / DealX);
            return {DealFrom * left * left * left * left, OutCubic(u / DealSeen)};
        }

        // Seconds after TRY AGAIN: the last card first.
        inline Card Undealt(const Card& from, int index, int count, float r)
        {
            constexpr float Step = .028f, Slide = .17f;
            const float u = Clamp01((r - float(count - 1 - index) * Step) / Slide);
            return {from.x + DealFrom * u * u * u, from.seen * (1.f - u * u)};
        }

        // The hairline over the sentence answers its card as that lands.
        inline float Hairline(int index, int count, float t, bool still)
        {
            constexpr float Rest = .07f, At = .18f, Seconds = .36f, Rise = .30f;
            if (still) return Rest;
            const float step = std::clamp(DealSpread / float(std::max(1, count - 1)), DealStepLeast, DealStep);
            const float u = t - DealAt - float(index) * step;
            const float d = u < At ? 0.f : 1.f - Clamp01((u - At) / Seconds);
            return 1.f - (1.f - Rest) * (1.f - Rise * d * d);
        }
    }

    // The way back, seconds after TRY AGAIN: the set goes through its channels, 04 an empty office, 61 the furniture sale of the game's own
    // station, a plain cut to that station's ident, under which the next run loads, then 00: the new run's first room. The camera goes back onto
    // the glass, the tube flattens, the colour comes last, and the game's own picture has the screen.
    namespace back
    {
        enum class Channel { Catch, Office, Sale, Ident, Room };
        inline constexpr float OfficeAt = .10f, SaleAt = .70f, IdentAt = 1.35f, Change = 4.f / 30.f, AskAt = IdentAt + .07f;
        inline constexpr float Settle = .35f, Rest = .30f, Push = 2.1f, Over = .30f, Hurry = 3.5f;
        inline constexpr int SettleFrames = 5;
        // No new run in this time, or the room not the player's this long after it came: the way back ends where it is.
        inline constexpr float Patience = 20.f, Longest = 8.f;

        // The pictures' levels, evened so that a change of channel is no flash; the set's light on its room follows them.
        inline constexpr std::array<float, 5> Gains{1.f, 1.35f, .42f, 1.45f, 1.f}, Glows{1.f, .95f, 1.05f, .70f, 1.05f};

        // room = when the new run's room came on, below 0 before.
        inline Channel ShownAt(float r, float room)
        {
            return room >= 0.f ? Channel::Room : r >= IdentAt ? Channel::Ident : r >= SaleAt ? Channel::Sale : r >= OfficeAt ? Channel::Office : Channel::Catch;
        }

        inline float BeginOf(Channel shown, float room)
        {
            return shown == Channel::Room ? room : shown == Channel::Ident ? IdentAt : shown == Channel::Sale ? SaleAt : OfficeAt;
        }

        inline float PushOf(float r, float room) { return room < 0.f ? 0.f : Clamp01((r - room - Change - Rest) / Push); }

        struct Look
        {
            Channel shown = Channel::Catch, before = Channel::Catch;
            float change = -1.f;          // 0 to 1 through a change of channel, below 0 none
            float roll = 0.f;             // how far the new picture still rolls, of its height
            float number = 0.f;           // how much of the channel's number shows
        };

        // The station goes from its sale to its ident by a plain cut; with the flashing reduced every change is one.
        inline Look LookAt(float r, float room, bool steady)
        {
            Look look;
            look.shown = ShownAt(r, room);
            look.before = look.shown == Channel::Catch ? Channel::Catch : Channel(int(look.shown) - 1);
            const float t = r - BeginOf(look.shown, room);
            const bool changes = look.shown != Channel::Ident && look.shown != Channel::Catch && !steady;
            if (changes && t < Change - .001f) look.change = Clamp01(t / Change);
            const float rolls = 1.f - Clamp01((t - Change * .5f) / .24f);
            if (changes && t >= Change * .5f) look.roll = .20f * rolls * rolls;
            const float on = look.shown == Channel::Ident ? r - SaleAt : t;
            if (look.shown != Channel::Catch && on >= .10f)
                look.number = 1.f - Clamp01((on - (look.shown == Channel::Room ? .75f : 1.15f)) / .25f);
            return look;
        }

        inline int NumberOf(Channel shown) { return shown == Channel::Office ? 4 : shown == Channel::Room ? 0 : 61; }

        // held = the director's clock where TRY AGAIN stopped the camera; it eases out of whatever move it was in.
        inline float HeldAt(float held, float r) { return held + .35f * (1.f - std::exp(-r / .35f)); }

        // push = 0 to 1 of the time back onto the glass: the sideways part first, so that it comes in straight.
        inline Framing FramingAt(const Plan& p, float aspect, float held, float push, bool still)
        {
            const Framing start = caughtTv::FramingAt(p, aspect, held, still);
            const float from = First(p, aspect) * Taller(p, aspect);
            const float share = push * push * (3.f - 2.f * push);
            return {1.f / Lerp(1.f / start.size, 1.f / from, share), start.arc * (1.f - Smoother(push / (1.f - p.arcFrom)))};
        }

        // What the catch laid on goes in reverse: the mirror and the falloff first, then the swell, the glass's grey and the snow, the colour last.
        inline Tube TubeAt(const Plan& p, float held, float push, const Look& look, bool steady)
        {
            const auto cue = [push](float at, float seconds) { return Smoother((push - at) / seconds); };
            Tube tube;
            tube.swell = 1.f - cue(.48f, .52f);
            tube.grey = 1.f - cue(.50f, .50f);
            tube.worn = 1.f - cue(.50f, .48f);
            tube.snow = tube.hum = steady ? 0.f : tube.worn;
            tube.falloff = 1.f - cue(.35f, .55f);
            tube.reflection = 1.f - cue(.25f, .55f);
            tube.edge = 1.f;
            tube.colour = cue(.44f, .50f);
            // The catch's own picture had sunk by the time of the press; every channel after it comes in whole.
            tube.signal = look.shown == Channel::Catch ? Lerp(1.f, p.signalEnd, p.signal.Read(held)) : 1.f;
            return tube;
        }
    }
}
