#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace frontrooms::migration::air
{
    inline constexpr double Pi = 3.14159265358979323846;
    inline constexpr double SigmaS = .003;
    inline constexpr double Albedo = .9;
    inline constexpr double MaxPath = 40.;
    inline constexpr double Forward = .6, Back = -.15, ForwardShare = .85;
    inline constexpr double AnalyticLampScale = 2. * Pi;
    // The map lamp's 81 degree cone at FrontRoomsPhotometry's 2.984 candela per Unity unit.
    inline constexpr double UnityUnitPerLumen = 1. / (2.984 * 2. * Pi * (1. - .15643446504023087));
    inline constexpr std::array<double, 3> Ambient{.0643100068, .0540783554, .0274384823};

    inline double RayEnd(double SurfaceDistance)
    {
        return std::clamp(SurfaceDistance, 0., MaxPath);
    }

    inline double Transmittance(double SurfaceDistance)
    {
        return std::exp(-SigmaS / Albedo * RayEnd(SurfaceDistance));
    }

    inline double AmbientPath(double SurfaceDistance)
    {
        return Albedo * (1. - Transmittance(SurfaceDistance));
    }

    inline double HG(double cosine, double g)
    {
        const double den = std::max(1. + g * g - 2. * g * cosine, .0001);
        return (1. - g * g) / (4. * Pi * den * std::sqrt(den));
    }

    inline double Phase(double cosine)
    {
        return ForwardShare * HG(cosine, Forward) + (1. - ForwardShare) * HG(cosine, Back);
    }

    inline double LensIntegral(double lo, double hi, double nearest, double height)
    {
        return (std::atan((hi - nearest) / height) - std::atan((lo - nearest) / height)) / height;
    }

    inline double ApertureVisibility(double wall, double opening, double head, double sill,
        double horizontalDistance, double lightHeight, double sampleHeight)
    {
        const auto Smooth = [](double lo, double hi, double value)
        {
            const double u = std::clamp((value - lo) / (hi - lo), 0., 1.);
            return u * u * (3. - 2. * u);
        };
        double visibility = 1. - Smooth(wall - .05, wall + .10, horizontalDistance);
        if (horizontalDistance > opening)
        {
            const double crossing = lightHeight + (sampleHeight - lightHeight) * (opening / horizontalDistance);
            visibility *= Smooth(sill - .06, sill + .06, crossing) * (1. - Smooth(head - .06, head + .06, crossing));
        }
        return visibility;
    }
}
