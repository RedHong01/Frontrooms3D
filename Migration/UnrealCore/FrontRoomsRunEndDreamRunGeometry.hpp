#pragma once

#include "FrontRoomsRunEndDreamRun.hpp"

#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace frontrooms::migration::dream_run {

enum class Floor { Field, Lane, Accent, Galv };
struct Band {
    float west, east;
    Floor finish;
};

// SP7 1x14 dress reconstructed by the original pinned VCT builder.
inline constexpr float SiteX=1921.5f, SiteZ=-768.f;
inline constexpr float FloorStart=.15002441f, FloorEnd=41.849976f;
inline constexpr Band AuthoredBands[]={
    {-1.2700195f,-.5998535f,Floor::Field},
    {-.5999756f,-.29992676f,Floor::Accent},
    {-.29992676f,.3001709f,Floor::Lane},
    {.30004883f,.60009766f,Floor::Accent},
    {.60009766f,1.2700195f,Floor::Field},
};

struct PalletVertex {
    std::array<float, 3> point{}, normal{};
    std::array<float, 2> uv{};
};

struct Quad {
    std::uint32_t first;
    Floor material;
};

constexpr int PalletSlots = 59;

inline float Repeat(float x, float period) {
    return std::clamp(x - std::floor(x / period) * period, 0.f, period);
}

class Pallets {
public:
    void Build(std::span<const Band> bands, float siteX, float siteZ) {
        bands_.assign(bands.begin(), bands.end());
        if (bands_.empty()) {
            vertices_.clear();
            quads_.clear();
            return;
        }
        left_ = bands_.front().west + SkirtGap;
        right_ = bands_.back().east - SkirtGap;
        phaseX_ = Repeat(siteX, TextureRepeat);
        phaseZ_ = Repeat(siteZ, TextureRepeat);
        for (auto& band : bands_) {
            band.west = std::max(band.west, left_);
            band.east = std::min(band.east, right_);
        }
        const auto per = static_cast<std::uint32_t>(bands_.size()) * 12 + 8;
        vertices_.assign(PalletSlots * per, {});
        quads_.clear();
        quads_.reserve(vertices_.size() / 4);
        constexpr float diagonal = .70710677f;
        for (int slot = 0; slot < PalletSlots; ++slot) {
            std::uint32_t offset = slot * per;
            for (const auto& band : bands_) {
                AddQuad(offset, band.finish, {0.f, 1.f, 0.f});
                AddQuad(offset + 4, band.finish, {0.f, diagonal, -diagonal});
                AddQuad(offset + 8, band.finish, {0.f, diagonal, diagonal});
                offset += 12;
            }
            AddQuad(offset, Floor::Galv, {0.f, 0.f, -1.f});
            AddQuad(offset + 4, Floor::Galv, {0.f, 0.f, 1.f});
        }
        Collapse(0, vertices_.size());
    }

    void Update(const Cycle& cycle, float clock, bool reduced) {
        if (vertices_.empty()) return;
        const float bevel = reduced ? ReducedBevel : Bevel;
        const float phase = Repeat(cycle.Travel() + phaseZ_, TextureRepeat);
        const float first = Near - Repeat(Near + phase, Pitch);
        const auto per = bands_.size() * 12 + 8;
        for (int slot = 0; slot < PalletSlots; ++slot) {
            const float start = first + static_cast<float>(slot) * Pitch;
            const float end = start + Pitch;
            auto offset = slot * per;
            if (end <= Near + 1.e-4f || start >= Far - 1.e-4f) {
                Collapse(offset, per);
                continue;
            }
            const float top = cycle.BaseHeight() + cycle.PalletLift(start + Pitch * .5f, clock);
            const float clipStart = std::max(start, Near);
            const float clipEnd = std::min(end, Far);
            for (const auto& band : bands_) {
                const float flatStart = std::max(clipStart, start + bevel);
                const float flatEnd = std::min(clipEnd, end - bevel);
                if (flatEnd > flatStart + 1.e-5f) Slope(offset, band, flatStart, top, flatEnd, top, phase);
                else Collapse(offset, 4);

                const float frontStart = std::max(clipStart, start);
                const float frontEnd = std::min(clipEnd, start + bevel);
                if (frontEnd > frontStart + 1.e-5f) {
                    Slope(offset + 4, band, frontStart, top - bevel + (frontStart - start),
                        frontEnd, top - bevel + (frontEnd - start), phase);
                } else Collapse(offset + 4, 4);

                const float backStart = std::max(clipStart, end - bevel);
                const float backEnd = std::min(clipEnd, end);
                if (backEnd > backStart + 1.e-5f) {
                    Slope(offset + 8, band, backStart, top - (backStart - end + bevel),
                        backEnd, top - (backEnd - end + bevel), phase);
                } else Collapse(offset + 8, 4);
                offset += 12;
            }
            if (start >= Near - 1.e-5f) End(offset, start, top - bevel, true);
            else Collapse(offset, 4);
            if (end <= Far + 1.e-5f) End(offset + 4, end, top - bevel, false);
            else Collapse(offset + 4, 4);
        }
    }

    std::span<const PalletVertex> Vertices() const { return vertices_; }
    std::span<const Quad> Quads() const { return quads_; }

private:
    void AddQuad(std::uint32_t offset, Floor material, std::array<float, 3> normal) {
        quads_.push_back({offset, material});
        for (std::uint32_t i = 0; i < 4; ++i) vertices_[offset + i].normal = normal;
    }

    void Slope(std::size_t index, const Band& band, float za, float ya, float zb, float yb, float phase) {
        const float u = band.west + phaseX_, v = band.east + phaseX_;
        const float a = -(za + phase), b = -(zb + phase);
        vertices_[index].point = {band.west, ya, za};
        vertices_[index + 1].point = {band.west, yb, zb};
        vertices_[index + 2].point = {band.east, yb, zb};
        vertices_[index + 3].point = {band.east, ya, za};
        vertices_[index].uv = {u, a};
        vertices_[index + 1].uv = {u, b};
        vertices_[index + 2].uv = {v, b};
        vertices_[index + 3].uv = {v, a};
    }

    void End(std::size_t i, float z, float top, bool south) {
        vertices_[i].point = {left_, PalletBottom, z};
        if (south) {
            vertices_[i + 1].point = {left_, top, z};
            vertices_[i + 2].point = {right_, top, z};
            vertices_[i + 3].point = {right_, PalletBottom, z};
        } else {
            vertices_[i + 1].point = {right_, PalletBottom, z};
            vertices_[i + 2].point = {right_, top, z};
            vertices_[i + 3].point = {left_, top, z};
        }
    }

    void Collapse(std::size_t offset, std::size_t count) {
        for (std::size_t i = offset; i < offset + count; ++i) vertices_[i].point = {0.f, -.05f, Near};
    }

    std::vector<Band> bands_;
    std::vector<PalletVertex> vertices_;
    std::vector<Quad> quads_;
    float left_ = 0.f, right_ = 0.f, phaseX_ = 0.f, phaseZ_ = 0.f;
};

}
