#pragma once

#include "Route.h"

#include <filesystem>
#include <string>
#include <vector>

namespace CCCM
{
    struct RouteSummary
    {
        std::string name;
        std::size_t checkpointCount{ 0 };
        bool complete{ false };
    };

    class RouteManager
    {
    public:
        explicit RouteManager(
            std::filesystem::path directory =
                std::filesystem::path("Data") /
                "SKSE" /
                "Plugins" /
                "CCCM Routes");

        bool initialize(std::string& error) const;

        bool saveRoute(const Route& route, std::string& error) const;

        bool loadRoute(
            const std::string& name,
            Route& route,
            std::string& error) const;

        bool deleteRoute(
            const std::string& name,
            std::string& error) const;

        std::vector<RouteSummary> listRoutes(
            std::vector<std::string>& errors) const;

        static bool isComplete(const Route& route);

        static bool isValidCheckpointName(const std::string& name);

    private:
        std::filesystem::path directory_;

        bool getRoutePath(
            const std::string& name,
            std::filesystem::path& path,
            std::string& error) const;

        static bool validateRoute(
            const Route& route,
            std::string& error);
    };
}
