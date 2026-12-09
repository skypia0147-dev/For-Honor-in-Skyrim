#include "Settings.h"

#include <SimpleIni.h>

namespace FHIS::Settings {
    namespace {
        Values g_values;
    }

    const Values& Get() { return g_values; }

    void Load()
    {
        g_values = {};
        CSimpleIniA ini;
        ini.SetUnicode();
        if (ini.LoadFile(L"Data\\SKSE\\Plugins\\ForHonorInSkyrim.ini") < 0) {
            logger::info("ForHonorInSkyrim.ini not found: defaults");
        } else {
            g_values.hitStop = ini.GetBoolValue("HitStop", "bEnabled", g_values.hitStop);
            g_values.hitStopFactor = static_cast<float>(ini.GetDoubleValue("HitStop", "fFactor", g_values.hitStopFactor));
            g_values.hitStopSeconds =
                static_cast<float>(ini.GetDoubleValue("HitStop", "fSeconds", g_values.hitStopSeconds));
            g_values.triggerAngle =
                static_cast<float>(ini.GetDoubleValue("Stagger", "fTriggerAngle", g_values.triggerAngle));
            g_values.debugLog = ini.GetBoolValue("Debug", "bDebugLog", g_values.debugLog);
        }
        g_values.hitStopFactor = std::clamp(g_values.hitStopFactor, 0.01F, 1.0F);
        g_values.hitStopSeconds = std::clamp(g_values.hitStopSeconds, 0.0F, 1.0F);
        g_values.triggerAngle = std::clamp(g_values.triggerAngle, 0.0F, 180.0F);
        spdlog::set_level(g_values.debugLog ? spdlog::level::debug : spdlog::level::info);
        spdlog::flush_on(g_values.debugLog ? spdlog::level::debug : spdlog::level::info);
        logger::info("settings: hit stop {} (factor {}, {} s), trigger angle {}, debug log {}", g_values.hitStop,
            g_values.hitStopFactor, g_values.hitStopSeconds, g_values.triggerAngle, g_values.debugLog);
    }
}
