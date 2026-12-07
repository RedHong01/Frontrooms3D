#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace frontrooms::migration::run_recede::grit
{
    inline constexpr int Capacity = 4096;
    inline constexpr float Life = 2.6f;
    inline constexpr float PerMetre = 70.f;

    // Unity source axes and metres. Transform once at emission, never with the moving wall.
    struct Vec
    {
        float x = 0.f, y = 0.f, z = 0.f;
        Vec operator+(Vec b) const { return {x+b.x, y+b.y, z+b.z}; }
        Vec operator-(Vec b) const { return {x-b.x, y-b.y, z-b.z}; }
        Vec operator*(float c) const { return {x*c, y*c, z*c}; }
    };

    struct Frame
    {
        Vec origin, right{1,0,0}, up{0,1,0}, forward{0,0,1};
        Vec Direction(Vec v) const { return right*v.x + up*v.y + forward*v.z; }
        Vec Point(Vec v) const { return origin + Direction(v); }
    };

    struct Span { float left, right; };
    inline constexpr std::array<Span, 4> SillSpans{{{-1.10f,-.84f},{-.36f,-.14f},{.14f,.47f},{.63f,1.10f}}};
    inline constexpr float SillBed = 2.88f - .02f;

    struct Grain { Vec p0; float t0; Vec v0; std::uint32_t packed; };
    static_assert(sizeof(Grain) == 32);

    struct Write
    {
        int destination = 0;
        std::span<const Grain> grains;
    };

    inline std::uint32_t Hash(std::uint32_t x)
    {
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        return x ^ (x >> 16);
    }

    inline float Hash01(std::uint32_t x) { return static_cast<float>(Hash(x) & 0xffffffu) / 16777216.f; }

    // Mathf.RoundToInt ties to even, including when n or m is exactly halfway.
    inline int RoundPositive(float x)
    {
        const int whole = static_cast<int>(x);
        const float fraction = x - static_cast<float>(whole);
        return whole + static_cast<int>(fraction > .5f || (fraction == .5f && (whole & 1)));
    }

    class Emitter
    {
    public:
        void SetClock(float seconds) { clock = seconds; }
        float Clock() const { return clock; }
        float Floor() const { return floor; }
        int Emitted() const { return emitted; }
        int Alive() const { return clock-lastEmit <= Life+.05f ? live : 0; }

        // Consume or copy the writes before the next call. Rendering owns the persistent GPU ring.
        std::array<Write, 2> Emit(const Frame& frame, std::span<const Span> spans, float bed,
                                 float height, float now, Vec velocity = {})
        {
            constexpr std::array<std::uint32_t, 8> palette{
                0x9eacb2u, 0x93a0a6u, 0x8b9498u, 0x81898cu,
                0x747b7eu, 0xb0babeu, 0xbac8ccu, 0x727e76u};
            staging.clear();
            floor = frame.origin.y;
            const auto add = [&](Vec local)
            {
                const std::uint32_t id = serial++ * 7u;
                // Unity consumes all serials even when a course has more grains than the buffer.
                if (staging.size() == Capacity) return;
                const Vec jitter = Vec{Hash01(id+1u)-.5f, Hash01(id+2u)*.3f, -Hash01(id+3u)*.5f} * .35f;
                const auto color = palette[static_cast<unsigned>(Hash01(id+4u)*8.f)];
                const float r = Hash01(id+5u);
                const auto size = static_cast<std::uint32_t>(r < .45f ? r/.45f*92.f : 92.f+(r-.45f)/.55f*163.f);
                staging.push_back({
                    frame.Point(local+Vec{0,-.004f,0}), now+Hash01(id+6u)*.12f,
                    velocity*.5f+frame.Direction(jitter), color|(size<<24)
                });
            };
            for (const Span span : spans)
            {
                const int n = std::max(2, RoundPositive(std::max(0.f, span.right-span.left)*PerMetre));
                for (int i=0; i<n; ++i)
                {
                    const float u = (static_cast<float>(i)+Hash01(serial+static_cast<unsigned>(i)*3u))/static_cast<float>(n);
                    add({span.left+(span.right-span.left)*u, bed, i%3 == 2 ? .082f : -.082f});
                }
                const int m = std::max(1, RoundPositive(height*PerMetre*.6f));
                for (const float edge : {span.left, span.right})
                    for (int i=0; i<m; ++i)
                        add({edge, bed+height*(static_cast<float>(i)+.5f)/static_cast<float>(m), -.082f});
            }

            const int count = static_cast<int>(staging.size());
            if (!count) return {};
            const int start = ring;
            const int first = std::min(count, Capacity-start);
            ring = (start+count)%Capacity;
            live = std::min(Capacity, live+count);
            lastEmit = now;
            emitted += count;
            const std::span<const Grain> grains{staging};
            return {{{start, grains.first(first)}, {0, grains.subspan(first)}}};
        }

    private:
        std::vector<Grain> staging;
        int ring = 0, live = 0, emitted = 0;
        std::uint32_t serial = 0;
        float clock = 0.f, lastEmit = -99.f, floor = 0.f;
    };

    struct Sample { Vec position, velocity; float diameter, fade; bool drawable; };

    // Shader's analytic trajectory and 4-iteration floor solve in source metres.
    inline Sample Evaluate(Grain grain, float clock, float floor)
    {
        const float age = clock-grain.t0;
        const float diameter = .0001f*std::exp(static_cast<float>(grain.packed>>24)/255.f*2.9957f);
        const float terminal = std::min(.7f*std::pow(diameter/.0001f,.83f),9.f);
        const float drag = 9.81f/terminal;
        const Vec vt{0,-terminal,0};
        const auto fall = [&](float time, Vec& point, Vec& velocity)
        {
            const float decay = std::exp(-drag*time);
            point = grain.p0+vt*time+(grain.v0-vt)*((1.f-decay)/drag);
            velocity = vt+(grain.v0-vt)*decay;
        };
        float t = std::max(age,0.f);
        Sample out{{},{},diameter,0,age >= 0.f && age < Life};
        fall(t,out.position,out.velocity);
        const float rest = floor+diameter*.5f;
        if (out.position.y < rest)
        {
            for (int i=0; i<4; ++i)
            {
                fall(t,out.position,out.velocity);
                t = std::max(0.f,t-(out.position.y-rest)/std::min(out.velocity.y,-.05f));
            }
            fall(t,out.position,out.velocity);
            out.position.y = rest;
            out.velocity = {};
        }
        const float a = std::clamp((age-(Life-.9f))/.9f,0.f,1.f);
        out.fade = 1.f-a*a*(3.f-2.f*a);
        return out;
    }
}
