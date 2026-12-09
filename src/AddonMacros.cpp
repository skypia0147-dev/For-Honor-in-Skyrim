#include "AddonMacros.h"

#include <SimpleIni.h>

namespace FHIS::AddonMacros {
    namespace {
        // name -> macro. A node map: the pointers Find hands out stay valid.
        std::map<std::string, Macro, std::less<>> g_macros;

        std::string_view Trim(std::string_view a_text)
        {
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.front()))) a_text.remove_prefix(1);
            while (!a_text.empty() && std::isspace(static_cast<unsigned char>(a_text.back()))) a_text.remove_suffix(1);
            return a_text;
        }

        std::vector<std::string_view> Split(std::string_view a_text, char a_by)
        {
            std::vector<std::string_view> out;
            for (std::size_t at = 0; at <= a_text.size();) {
                const auto end = (std::min)(a_text.find(a_by, at), a_text.size());
                out.push_back(Trim(a_text.substr(at, end - at)));
                at = end + 1;
            }
            return out;
        }

        // "kyoshin.esp:81A" -> the spell's full FormID, or 0 with the reason in a_why.
        RE::FormID Spell(std::string_view a_entry, std::string& a_why)
        {
            const auto colon = a_entry.rfind(':');
            if (colon == std::string_view::npos) {
                a_why = "a spell is plugin:form";
                return 0;
            }
            const std::string plugin(Trim(a_entry.substr(0, colon)));
            const std::string form(Trim(a_entry.substr(colon + 1)));
            RE::FormID local = 0;
            const auto res = std::from_chars(form.data(), form.data() + form.size(), local, 16);
            if (res.ec != std::errc{} || res.ptr != form.data() + form.size() || local == 0 || local > 0xFFFFFF) {
                a_why = "form '" + form + "' is not a hexadecimal FormID";
                return 0;
            }
            auto* data = RE::TESDataHandler::GetSingleton();
            if (!data || !data->LookupModByName(plugin)) {
                a_why = "plugin '" + plugin + "' is not loaded";
                return 0;
            }
            auto* spell = data->LookupForm<RE::SpellItem>(local, plugin);
            if (!spell) {
                a_why = plugin + ":" + form + " is not a spell";
                return 0;
            }
            return spell->GetFormID();
        }

        // "50" or "all" (-1).
        bool Amount(std::string_view a_text, float& a_out)
        {
            if (a_text == "all") {
                a_out = -1.0F;
                return true;
            }
            const std::string text(a_text);
            char*             end = nullptr;
            const float       v = std::strtof(text.c_str(), &end);
            if (text.empty() || *end != '\0' || !std::isfinite(v) || v < 0.0F) return false;
            a_out = v;
            return true;
        }

        void Line(const std::string& a_file, const char* a_name, const char* a_value)
        {
            Macro m;
            m.name = std::string(Trim(a_name));
            m.file = a_file;
            const auto parts = Split(a_value ? a_value : "", '|');
            const auto fail = [&](const std::string& a_why) {
                logger::warn("[AddonMacros] {}: ${} skipped: {}", a_file, m.name, a_why);
            };
            if (m.name.empty() || parts.size() < 2 || parts.size() > 3) return fail("write name = kind | spells [| costs]");
            if (parts[0] == "aimed")
                m.kind = Kind::kAimed;
            else if (parts[0] == "parry")
                m.kind = Kind::kParry;
            else
                return fail("kind is aimed or parry, not '" + std::string(parts[0]) + "'");
            for (const auto entry : Split(parts[1], ',')) {
                std::string why;
                const auto  id = Spell(entry, why);
                if (!id) return fail(why);
                m.spells.push_back(id);
            }
            if (m.spells.empty()) return fail("no spell");
            if (parts.size() == 3)
                for (const auto option : Split(parts[2], ',')) {
                    const auto eq = option.find('=');
                    const auto key = Trim(option.substr(0, eq));
                    float*     into = key == "stamina" ? &m.stamina : key == "magicka" ? &m.magicka : nullptr;
                    if (!into || eq == std::string_view::npos || !Amount(Trim(option.substr(eq + 1)), *into))
                        return fail("options are stamina=N|all and magicka=N|all");
                }
            if (m.kind == Kind::kParry && (m.spells.size() != 1 || m.stamina != 0.0F || m.magicka != 0.0F))
                return fail("a parry takes one spell and no cost");
            std::string spells;
            for (const auto id : m.spells) spells += fmt::format(" {:08X}", id);
            logger::info("[AddonMacros] {}: ${} {} spells{} stamina {} magicka {}", a_file, m.name,
                m.kind == Kind::kParry ? "parry" : "aimed", spells, m.stamina, m.magicka);
            if (g_macros.contains(m.name)) logger::warn("[AddonMacros] ${} defined again in {}: the last one wins", m.name, a_file);
            g_macros.insert_or_assign(m.name, std::move(m));
        }
    }

    void Load()
    {
        g_macros.clear();
        const std::filesystem::path folder(L"Data\\SKSE\\Plugins\\ForHonorInSkyrim");
        std::error_code             ec;
        if (!std::filesystem::is_directory(folder, ec)) {
            logger::info("[AddonMacros] no add-on macros (no {} folder)", "Data\\SKSE\\Plugins\\ForHonorInSkyrim");
            return;
        }
        std::vector<std::filesystem::path> files;
        for (const auto& e : std::filesystem::directory_iterator(folder, ec))
            if (e.is_regular_file(ec) && _wcsicmp(e.path().extension().c_str(), L".ini") == 0) files.push_back(e.path());
        std::sort(files.begin(), files.end());
        for (const auto& path : files) {
            // Not path::string(): it throws on a name the ANSI code page cannot hold.
            const auto  utf8 = path.filename().u8string();
            std::string file(utf8.begin(), utf8.end());
            CSimpleIniA ini;
            ini.SetUnicode();
            if (ini.LoadFile(path.c_str()) < 0) {
                logger::warn("[AddonMacros] {}: not read", file);
                continue;
            }
            CSimpleIniA::TNamesDepend keys;
            ini.GetAllKeys("Macros", keys);
            keys.sort(CSimpleIniA::Entry::LoadOrder());
            logger::info("[AddonMacros] {}: {} lines", file, keys.size());
            for (const auto& k : keys) Line(file, k.pItem, ini.GetValue("Macros", k.pItem, ""));
        }
        logger::info("[AddonMacros] {} add-on macros from {} files", g_macros.size(), files.size());
    }

    const Macro* Find(std::string_view a_name)
    {
        const auto it = g_macros.find(a_name);
        return it == g_macros.end() ? nullptr : &it->second;
    }
}
