#pragma once

#include <array>
#include <map>
#include <string>
#include <vector>

namespace CCCM
{
    struct Checkpoint
    {
        std::string name;

        std::array<double, 3> position{ 0.0, 0.0, 0.0 };

        // I'll figure out rotation later
        std::array<double, 3> rotation{ 0.0, 0.0, 0.0 };
    };

    struct Segment
    {
        std::string from;
        std::string to;

        double duration{ 1.0 };
        std::string trackingTarget{ "none" };
        bool smoothing{ false };
    };

    struct Route
    {
        std::string name;
        std::map<std::string, Checkpoint> checkpoints;
        std::vector<Segment> segments;
    };
}
