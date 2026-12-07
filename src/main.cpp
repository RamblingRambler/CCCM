#include "PCH.h"
#include "PapyrusAPI.h"

SKSEPluginLoad(const SKSE::LoadInterface* skse)
{
    SKSE::Init(skse);

    const auto logDirectory = SKSE::log::log_directory();
    if (!logDirectory) {
        return false;
    }

    SKSE::log::info("CCCM loaded successfully.");

    CCCM::InitializeRouteManager();

    const auto papyrus = SKSE::GetPapyrusInterface();

    if (!papyrus) {
        SKSE::log::error("CCCM: Papyrus interface unavailable.");
        return true;
    }

    if (!papyrus->Register(CCCM::RegisterPapyrusFunctions)) {
        SKSE::log::error(
            "CCCM: Failed to register Papyrus callback.");
        return true;
    }

    SKSE::log::info(
        "CCCM: Papyrus registration callback installed.");

    return true;
}
