#pragma once

#include <array>
#include "FrontRoomsTitleStream.hpp"
#include "FrontRoomsWallFixturePlan.hpp"

namespace frontrooms::title_wall_fixtures
{
    inline constexpr int LocalSeed(int InitialSequence) { return 7919 * InitialSequence + 104729; }

    // FrontRoomsRoomStream.StreamFaces. Coordinates are Unity room-local metres.
    inline std::array<wallfixture::WallFace, 10> StreamFaces(bool office)
    {
        using namespace wallfixture;
        constexpr float width = migration::TitleStream::Width;
        constexpr float length = migration::TitleStream::Length;
        constexpr float height = migration::TitleStream::Height;
        constexpr float inner = width * .5f - .26f * .5f;
        constexpr float doorHalf = 2.4f * .5f;
        constexpr float endZ = length - .04f * .5f - .002f;
        constexpr float sideSpan = 3.f;
        std::array<WallFace, 10> faces;
        const auto theme = office ? ZoneTheme::Office : ZoneTheme::Level0;
        int index = 0;
        for (int side = 0; side < 2; ++side)
        {
            const float sign = side == 0 ? -1.f : 1.f;
            for (int k = 0; k < 4; ++k)
            {
                auto& face = faces[index];
                face.start = {sign * inner, 0.f, k * sideSpan};
                face.direction = {0.f, 0.f, 1.f};
                face.length = sideSpan;
                face.normal = {-sign, 0.f, 0.f};
                face.edgeId = index++;
                face.cell = {side == 0 ? -1 : 1, k};
                face.room = 0;
                face.theme = theme;
                face.ceiling = height;
                face.baseTop = .26f;
            }
        }
        for (int side = 0; side < 2; ++side)
        {
            auto& face = faces[index];
            face.start = {side == 0 ? -inner : doorHalf, 0.f, endZ};
            face.direction = {1.f, 0.f, 0.f};
            face.length = inner - doorHalf;
            face.normal = {0.f, 0.f, -1.f};
            face.edgeId = index++;
            face.cell = {side, 4};
            face.room = 0;
            face.theme = theme;
            face.ceiling = height;
            face.baseTop = .26f;
        }
        return faces;
    }
}
