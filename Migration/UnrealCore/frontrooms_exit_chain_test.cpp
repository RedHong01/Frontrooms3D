#include "FrontRoomsExitChainGeometry.hpp"

#include <cassert>
#include <cmath>
#include <cstdio>
#include <vector>

namespace Chain = frontrooms::migration::exitChain;

int main()
{
    const auto line = Chain::MakeLockedLine();
    const auto locked = Chain::LockedLinks(line);
    const auto released = Chain::ReleasedLinks(locked.size());
    assert(line.raw.size() == 47 && line.staple == 6 && line.wrapStart == 18 && line.wrapEnd == 42);
    assert(locked.size() == 35 && released.size() == 35);
    assert(Chain::Length(line.raw[line.staple] - Chain::StapleApex) < 1.e-7f);
    assert(Chain::Length(released[1].centre - Chain::StapleApex) < 1.e-7f);
    assert(std::abs(released.back().centre.y - .0175f) < 1.e-7f);
    assert(std::abs(released.back().centre.z - 1.4190468f) < 1.e-7f);

    const auto shut = Chain::LockedBody();
    const auto shutShackle = Chain::Shackle(0.f, 0.f);
    const auto heel = Chain::BowPin(shut, shutShackle, Chain::HeelPin);
    const auto toe = Chain::BowPin(shut, shutShackle, Chain::ToePin);
    assert(Chain::Length(locked.front().centre - heel.centre) < 1.e-7f);
    assert(Chain::Length(locked.back().centre - toe.centre) < 1.e-7f);
    const auto keyway = shut.Point(Chain::PlugPoint);
    assert(std::abs(keyway.y - .892252f) < 1.e-5f);
    const auto open = Chain::Shackle(Chain::PopTravel, Chain::Swivel);
    assert(std::abs(open.position.y - .011f) < 1.e-7f);
    assert(Chain::Rotate(open.rotation, Chain::Right).z > .93f);

    for (const auto* links : {&locked, &released})
    {
        for (const auto& link : *links)
        {
            assert(std::abs(Chain::Length(link.tangent) - 1.f) < 1.e-5f);
            assert(std::abs(Chain::Length(link.width) - 1.f) < 1.e-5f);
            assert(std::abs(Chain::Dot(link.tangent, link.width)) < 1.e-5f);
        }
        for (const auto detail : Chain::Details)
        {
            std::vector<Chain::Vertex> vertices;
            int triangles = 0;
            Chain::Mesh(*links, detail, [&](const auto& vertex) { vertices.push_back(vertex); },
                [&](int a, int b, int c)
                {
                    const auto& v0 = vertices[a];
                    const auto& v1 = vertices[b];
                    const auto& v2 = vertices[c];
                    const auto cross = Chain::Cross(v1.position - v0.position, v2.position - v0.position);
                    assert(Chain::Dot(cross, v0.normal + v1.normal + v2.normal) > 0.f);
                    ++triangles;
                });
            assert(vertices.size() == links->size() * (detail.along + 1) * (detail.sides + 1));
            assert(triangles == static_cast<int>(links->size()) * detail.along * detail.sides * 2);
        }
    }
    std::printf("35 links in both authored states; locked centreline %.6f m; 5040/2240/1260 triangles per state.\n", line.length);
}
