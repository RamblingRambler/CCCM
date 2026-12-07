#include "PCH.h"
#include "PapyrusAPI.h"
#include "RouteManager.h"

namespace
{
    CCCM::RouteManager g_routeManager;
    bool g_routeManagerReady = false;

    std::string PapyrusList(RE::StaticFunctionTag*)
    {
        if (!g_routeManagerReady) {
            return "CCCM: Route manager is not initialized.";
        }

        std::vector<std::string> errors;
        const auto routes = g_routeManager.listRoutes(errors);

        std::ostringstream output;

        if (routes.empty()) {
            output << "CCCM: No valid routes found.";
        } else {
            output << "CCCM routes (" << routes.size() << "):";

            for (const auto& route : routes) {
                output << "\n" << route.name
                       << " - "
                       << (route.complete ? "Complete" : "Incomplete")
                       << " (" << route.checkpointCount
                       << (route.checkpointCount == 1
                               ? " checkpoint)"
                               : " checkpoints)");
            }
        }

        for (const auto& error : errors) {
            SKSE::log::warn("CCCM: Route listing: {}", error);
        }

        return output.str();
    }
}

namespace CCCM
{
    bool RegisterPapyrusFunctions(
        RE::BSScript::IVirtualMachine* vm)
    {
        if (!vm) {
            return false;
        }

        vm->RegisterFunction(
            "List",
            "CCCMBridge",
            PapyrusList);

        SKSE::log::info("CCCM: Registered Papyrus function List.");
        return true;
    }

    bool InitializeRouteManager()
    {
        std::string error;

        if (!g_routeManager.initialize(error)) {
            SKSE::log::error(
                "CCCM: Route manager initialization failed: {}",
                error);
            g_routeManagerReady = false;
            return false;
        }

        g_routeManagerReady = true;
        SKSE::log::info("CCCM: Route manager initialized.");
        return true;
    }
}
