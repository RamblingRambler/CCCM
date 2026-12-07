#include "PCH.h"
#include "RouteManager.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <system_error>
#include <unordered_set>

namespace CCCM
{
    using json = nlohmann::json;

    namespace
    {
        json checkpointToJson(const Checkpoint& checkpoint)
        {
            return json{
                { "Position", checkpoint.position },
                { "Rotation", checkpoint.rotation }
            };
        }

        Checkpoint checkpointFromJson(
            const std::string& name,
            const json& data)
        {
            Checkpoint checkpoint;
            checkpoint.name = name;

            checkpoint.position =
                data.at("Position").get<std::array<double, 3>>();

            checkpoint.rotation =
                data.at("Rotation").get<std::array<double, 3>>();

            return checkpoint;
        }

        json segmentToJson(const Segment& segment)
        {
            return json{
                { "From", segment.from },
                { "To", segment.to },
                { "Duration", segment.duration },
                { "TrackingTarget", segment.trackingTarget },
                { "Smoothing", segment.smoothing }
            };
        }

        Segment segmentFromJson(const json& data)
        {
            Segment segment;

            segment.from = data.at("From").get<std::string>();
            segment.to = data.at("To").get<std::string>();

            segment.duration = data.value("Duration", 1.0);
            segment.trackingTarget =
                data.value("TrackingTarget", std::string("none"));
            segment.smoothing = data.value("Smoothing", false);

            return segment;
        }

        json routeToJson(const Route& route)
        {
            json checkpoints = json::object();
            json segments = json::array();

            for (const auto& [name, checkpoint] : route.checkpoints) {
                checkpoints[name] = checkpointToJson(checkpoint);
            }

            for (const auto& segment : route.segments) {
                segments.push_back(segmentToJson(segment));
            }

            return json{
                { "Name", route.name },
                { "Checkpoints", checkpoints },
                { "Segments", segments }
            };
        }

        Route routeFromJson(const json& data)
        {
            Route route;
            route.name = data.at("Name").get<std::string>();

            const auto& checkpoints = data.at("Checkpoints");

            for (auto it = checkpoints.begin();
                 it != checkpoints.end(); ++it) {
                route.checkpoints.emplace(
                    it.key(),
                    checkpointFromJson(it.key(), it.value()));
            }

            if (data.contains("Segments")) {
                for (const auto& item : data.at("Segments")) {
                    route.segments.push_back(segmentFromJson(item));
                }
            }

            return route;
        }

        bool isFiniteVector(const std::array<double, 3>& values)
        {
            return std::all_of(
                values.begin(),
                values.end(),
                [](double value) {
                    return std::isfinite(value);
                });
        }
    }

    RouteManager::RouteManager(std::filesystem::path directory) :
        directory_(std::move(directory))
    {}

    bool RouteManager::initialize(std::string& error) const
    {
        std::error_code ec;

        std::filesystem::create_directories(directory_, ec);

        if (ec) {
            error = "Could not create route directory: " + ec.message();
            return false;
        }

        if (!std::filesystem::is_directory(directory_, ec) || ec) {
            error = "Route path is not a valid directory.";
            return false;
        }

        return true;
    }

    bool RouteManager::isValidCheckpointName(const std::string& name)
    {
        if (name == "start" || name == "end") {
            return true;
        }

        if (name.size() != 2 ||
            !std::isdigit(static_cast<unsigned char>(name[0])) ||
            !std::isdigit(static_cast<unsigned char>(name[1]))) {
            return false;
        }

        const int number =
            (name[0] - '0') * 10 + (name[1] - '0');

        return number >= 1 && number <= 98;
    }

    bool RouteManager::isComplete(const Route& route)
    {
        return route.checkpoints.contains("start") &&
               route.checkpoints.contains("end");
    }

    bool RouteManager::validateRoute(
        const Route& route,
        std::string& error)
    {
        if (route.name.empty()) {
            error = "Route name cannot be empty.";
            return false;
        }

        for (const auto& [name, checkpoint] : route.checkpoints) {
            if (!isValidCheckpointName(name)) {
                error = "Invalid checkpoint name: " + name;
                return false;
            }

            if (checkpoint.name != name) {
                error = "Checkpoint key and checkpoint name do not match: "
                    + name;
                return false;
            }

            if (!isFiniteVector(checkpoint.position) ||
                !isFiniteVector(checkpoint.rotation)) {
                error = "Checkpoint contains a non-finite coordinate or angle: "
                    + name;
                return false;
            }
        }

        std::unordered_set<std::string> segmentPairs;

        for (const auto& segment : route.segments) {
            if (!route.checkpoints.contains(segment.from) ||
                !route.checkpoints.contains(segment.to)) {
                error = "Segment references a checkpoint that does not exist: "
                    + segment.from + " -> " + segment.to;
                return false;
            }

            if (segment.from == segment.to) {
                error = "A segment cannot lead from a checkpoint to itself.";
                return false;
            }

            if (!std::isfinite(segment.duration) ||
                segment.duration <= 0.0) {
                error = "Segment duration must be finite and greater than zero.";
                return false;
            }

            if (segment.trackingTarget.empty()) {
                error = "Tracking target cannot be empty; use 'none' instead.";
                return false;
            }

            const std::string pairKey =
                segment.from + "\n" + segment.to;

            if (!segmentPairs.insert(pairKey).second) {
                error = "Duplicate segment: " +
                    segment.from + " -> " + segment.to;
                return false;
            }
        }

        return true;
    }

    bool RouteManager::getRoutePath(
        const std::string& name,
        std::filesystem::path& path,
        std::string& error) const
    {
        if (name.empty() || name == "." || name == "..") {
            error = "Invalid route name.";
            return false;
        }

        // Restrict route names to safe filename characters.
        // Spaces, hyphens, underscores, and parentheses are allowed.
        for (const unsigned char ch : name) {
            if (!std::isalnum(ch) &&
                ch != ' ' && ch != '-' &&
                ch != '_' && ch != '(' && ch != ')') {
                error = "Route names may contain only letters, numbers, "
                    "spaces, hyphens, underscores, and parentheses.";
                return false;
            }
        }

        path = directory_ / (name + ".json");
        return true;
    }

    bool RouteManager::saveRoute(
        const Route& route,
        std::string& error) const
    {
        if (!validateRoute(route, error)) {
            return false;
        }

        std::filesystem::path path;

        if (!getRoutePath(route.name, path, error)) {
            return false;
        }

        if (!initialize(error)) {
            return false;
        }

        try {
            const auto temporaryPath =
                std::filesystem::path(path.string() + ".tmp");

            {
                std::ofstream file(
                    temporaryPath,
                    std::ios::out | std::ios::trunc);

                if (!file) {
                    error = "Could not open temporary route file for writing.";
                    return false;
                }

                file << routeToJson(route).dump(4) << '\n';

                if (!file) {
                    error = "Failed while writing route JSON.";
                    file.close();

                    std::error_code ignored;
                    std::filesystem::remove(temporaryPath, ignored);
                    return false;
                }
            }

            std::error_code ec;
            std::filesystem::rename(temporaryPath, path, ec);

            if (ec) {
                // Windows generally cannot rename over an existing file.
                // Use a replacement fallback for repeated saves.
                std::error_code removeError;
                std::filesystem::remove(path, removeError);

                ec.clear();
                std::filesystem::rename(temporaryPath, path, ec);
            }

            if (ec) {
                error = "Could not finalize route file: " + ec.message();

                std::error_code ignored;
                std::filesystem::remove(temporaryPath, ignored);
                return false;
            }

            return true;
        }
        catch (const std::exception& e) {
            error = std::string("JSON save failed: ") + e.what();
            return false;
        }
    }

    bool RouteManager::loadRoute(
        const std::string& name,
        Route& route,
        std::string& error) const
    {
        std::filesystem::path path;

        if (!getRoutePath(name, path, error)) {
            return false;
        }

        try {
            std::ifstream file(path);

            if (!file) {
                error = "Route file could not be opened: " + path.string();
                return false;
            }

            json data;
            file >> data;

            Route loaded = routeFromJson(data);

            if (loaded.name != name) {
                error = "Route name inside the file does not match its filename.";
                return false;
            }

            if (!validateRoute(loaded, error)) {
                return false;
            }

            route = std::move(loaded);
            return true;
        }
        catch (const std::exception& e) {
            error = std::string("JSON load failed: ") + e.what();
            return false;
        }
    }

    bool RouteManager::deleteRoute(
        const std::string& name,
        std::string& error) const
    {
        std::filesystem::path path;

        if (!getRoutePath(name, path, error)) {
            return false;
        }

        std::error_code ec;
        const bool removed = std::filesystem::remove(path, ec);

        if (ec) {
            error = "Could not delete route: " + ec.message();
            return false;
        }

        if (!removed) {
            error = "Route does not exist: " + name;
            return false;
        }

        return true;
    }

    std::vector<RouteSummary> RouteManager::listRoutes(
        std::vector<std::string>& errors) const
    {
        std::vector<RouteSummary> result;
        std::error_code ec;

        if (!std::filesystem::exists(directory_, ec)) {
            return result;
        }

        if (ec) {
            errors.push_back("Could not inspect route directory: " + ec.message());
            return result;
        }

        std::filesystem::directory_iterator it(directory_, ec);
        const std::filesystem::directory_iterator end;

        if (ec) {
            errors.push_back("Could not enumerate routes: " + ec.message());
            return result;
        }

        for (; it != end; it.increment(ec)) {
            if (ec) {
                errors.push_back("Directory enumeration failed: " + ec.message());
                break;
            }

            if (!it->is_regular_file(ec) || ec) {
                ec.clear();
                continue;
            }

            if (it->path().extension() != ".json") {
                continue;
            }

            const std::string name = it->path().stem().string();

            Route route;
            std::string error;

            if (!loadRoute(name, route, error)) {
                errors.push_back(name + ": " + error);
                continue;
            }

            result.push_back(RouteSummary{
                route.name,
                route.checkpoints.size(),
                isComplete(route)
            });
        }

        std::sort(
            result.begin(),
            result.end(),
            [](const RouteSummary& a, const RouteSummary& b) {
                return a.name < b.name;
            });

        return result;
    }
}
