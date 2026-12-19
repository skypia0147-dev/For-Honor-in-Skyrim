#include "Settings.h"

#include <SimpleIni.h>

#include <cfloat>
#include <fstream>

namespace FHIS::Settings {
    namespace {
        constexpr auto kPath = L"Data\\SKSE\\Plugins\\ForHonorInSkyrim.ini";

        Values g_values;

        constexpr Item kItems[]{
            { &Values::hitStop, "HitStop", "bEnabled", "Hit stop", "Hit stop",
                "The short freeze when you parry a hit or dodge one" },
            { &Values::hitStopFactor, "HitStop", "fFactor", nullptr, "Game speed during the stop",
                "Smaller is a harder freeze", 0.01F, 1.0F, 1.0F, "%.2f" },
            { &Values::hitStopSeconds, "HitStop", "fSeconds", nullptr, "Length of the stop",
                "In real seconds", 0.0F, 1.0F, 1.0F, "%.2f s" },
            { &Values::leftRight, "LeftRight", "bEnabled", "Movesets", "Dodge",
                "Attacking while moving left or right is a dodge attack" },
            { &Values::npcMovesets, "NPC", "bMovesets", nullptr, "NPCs use the movesets",
                "Off: the player only. NPCs then need another MCO moveset, without one they T-pose when they attack" },
            { &Values::dodgeStaminaCost, "Dodge", "fStaminaCost", "Dodge attacks", "Stamina cost",
                "Stamina a dodge attack takes and needs. 0 is no cost", 0.0F,
                FLT_MAX, 100.0F, "%.0f" },
            { &Values::powerAttackGlow, "Effects", "bPowerAttackGlow", "Effects", "Power attack glow",
                "Weapon, body and shield glow on power attacks" },
            { &Values::dust, "Effects", "bDust", nullptr, "Dust", "Dust kicked up by attacks and follow-ups" },
            { &Values::powerAttackSound, "Effects", "bPowerAttackSound", nullptr, "Power attack sound",
                "The sound effect of power attacks" },
            { &Values::debugLog, "Debug", "bDebugLog", "Debug", "Detailed log",
                "Write what the plugin decides to ForHonorInSkyrim.log" },
        };

        std::string Text(const Item& a_item)
        {
            return std::visit(
                [](auto a_member) {
                    if constexpr (std::is_same_v<decltype(a_member), bool Values::*>)
                        return std::string(g_values.*a_member ? "true" : "false");
                    else
                        return std::format("{:.6g}", g_values.*a_member);
                },
                a_item.value);
        }

        void ApplyLogLevel()
        {
            const auto level = g_values.debugLog ? spdlog::level::debug : spdlog::level::info;
            spdlog::set_level(level);
            spdlog::flush_on(level);
        }
    }

    const Values& Get() { return g_values; }

    std::span<const Item> Items() { return kItems; }

    void Load()
    {
        g_values = {};
        CSimpleIniA ini;
        ini.SetUnicode();
        if (ini.LoadFile(kPath) < 0) {
            logger::info("ForHonorInSkyrim.ini not found: defaults");
        } else {
            for (const auto& item : kItems) {
                if (const auto* flag = std::get_if<bool Values::*>(&item.value)) {
                    g_values.**flag = ini.GetBoolValue(item.section, item.key, g_values.**flag);
                } else {
                    auto& number = g_values.*std::get<float Values::*>(item.value);
                    number = std::clamp(
                        static_cast<float>(ini.GetDoubleValue(item.section, item.key, number)), item.min, item.max);
                }
            }
        }
        ApplyLogLevel();
        std::string all;
        for (const auto& item : kItems) all += std::format(" {}.{}={}", item.section, item.key, Text(item));
        logger::info("settings:{}", all);
    }

    void Set(const Item& a_item, std::variant<bool, float> a_value)
    {
        if (const auto* flag = std::get_if<bool Values::*>(&a_item.value))
            g_values.**flag = std::get<bool>(a_value);
        else
            g_values.*std::get<float Values::*>(a_item.value) =
                std::clamp(std::get<float>(a_value), a_item.min, a_item.max);
        ApplyLogLevel();
    }

    void Save()
    {
        // The file's own comments and any line this plugin does not know are kept.
        CSimpleIniA ini;
        ini.SetUnicode();
        std::error_code error;
        if (std::filesystem::exists(kPath, error) && ini.LoadFile(kPath) < 0) {
            logger::error("ForHonorInSkyrim.ini could not be read: not saved");
            return;
        }
        for (const auto& item : kItems) ini.SetValue(item.section, item.key, Text(item).c_str());
        std::string text;
        if (ini.Save(text) < 0) {
            logger::error("ForHonorInSkyrim.ini could not be written: not saved");
            return;
        }
        std::ofstream file(std::filesystem::path(kPath), std::ios::binary | std::ios::trunc);
        file << text;
        file.close();
        if (file)
            logger::info("settings saved to ForHonorInSkyrim.ini");
        else
            logger::error("ForHonorInSkyrim.ini could not be written");
    }
}
