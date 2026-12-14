#include "AddonMacros.h"
#include "BladeAndBlunt.h"
#include "DodgeSystem.h"
#include "Events.h"
#include "FollowUpLock.h"
#include "Forms.h"
#include "HitResponses.h"
#include "HitStop.h"
#include "Macros.h"
#include "ParrySystem.h"
#include "Settings.h"
#include "StrikeSound.h"

#include <spdlog/sinks/basic_file_sink.h>

namespace {
    void InitializeLog()
    {
        auto folder = SKSE::log::log_directory();
        if (!folder) return;
        const auto path = *folder / L"ForHonorInSkyrim.log";
        // path::string() throws on a user name the ANSI code page cannot hold (a crash at load):
        // such a setup runs without a log file instead.
        try {
            auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(path.string(), true);
            spdlog::set_default_logger(std::make_shared<spdlog::logger>("log", std::move(sink)));
        } catch (const std::exception&) {
            return;
        }
        spdlog::set_level(spdlog::level::info);
        spdlog::flush_on(spdlog::level::info);
    }

    // Everything timed starts over with a game (rule 4-4): nothing of the last session fires into this one.
    void ResetAll()
    {
        FHIS::Events::Reset();
        FHIS::HitStop::Reset();
        FHIS::Macros::Reset();
        FHIS::ParrySystem::Reset();
        FHIS::DodgeSystem::Reset();
        FHIS::HitResponses::Reset();
        FHIS::FollowUpLock::Reset();
        FHIS::StrikeSound::Reset();
    }

    void MessageHandler(SKSE::MessagingInterface::Message* a_message)
    {
        switch (a_message->type) {
        case SKSE::MessagingInterface::kDataLoaded:
            FHIS::Settings::Load();
            FHIS::Forms::Resolve();
            if (FHIS::Forms::Available()) {
                FHIS::AddonMacros::Load();
                FHIS::BladeAndBlunt::Resolve();
                FHIS::Events::InstallAnimationHooks();
                FHIS::Events::InstallUpdateHook();
                FHIS::Events::InstallHitHook();
                FHIS::StrikeSound::InstallHook();
                FHIS::Events::RegisterSinks();
            }
            break;
        case SKSE::MessagingInterface::kPreLoadGame:
            // The time multiplier is global state a load does not reset: given back before the load.
            FHIS::HitStop::Reset();
            break;
        case SKSE::MessagingInterface::kPostLoadGame:
        case SKSE::MessagingInterface::kNewGame:
            ResetAll();
            break;
        default:
            break;
        }
    }
}

SKSEPluginInfo(
    .Version = { 2, 0, 0, 0 },
    .Name = "ForHonorInSkyrim",
    .Author = "Smooth",
    .RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary)

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    InitializeLog();
    SKSE::Init(a_skse);
    logger::info("ForHonorInSkyrim 2.0.0");
    SKSE::GetMessagingInterface()->RegisterListener(MessageHandler);
    return true;
}
