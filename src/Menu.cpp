#include "Menu.h"

#include "Forms.h"
#include "Settings.h"

namespace FHIS::Menu {
    namespace {
        // The framework's exports (3.x): its own AddSectionItem, and Dear ImGui under cimgui's names.
        struct Api {
            void (*AddSectionItem)(const char* path, void (*render)());
            void (*SeparatorText)(const char* label);
            bool (*Checkbox)(const char* label, bool* value);
            bool (*SliderFloat)(const char* label, float* value, float min, float max, const char* format, int flags);
            bool (*IsItemDeactivatedAfterEdit)();
            bool (*IsItemHovered)(int flags);
            void (*SetTooltip)(const char* format, ...);
            void (*PushID)(int id);
            void (*PopID)();

            bool Load()
            {
                const auto module = ::GetModuleHandleW(L"SKSEMenuFramework.dll");
                if (!module) return false;
                const auto find = [&](auto& a_function, const char* a_name) {
                    a_function = reinterpret_cast<std::remove_reference_t<decltype(a_function)>>(
                        reinterpret_cast<void*>(::GetProcAddress(module, a_name)));
                    if (!a_function) logger::warn("[Menu] SKSE Menu Framework has no {}: no settings page", a_name);
                    return a_function != nullptr;
                };
                return find(AddSectionItem, "AddSectionItem") && find(SeparatorText, "igSeparatorText") &&
                       find(Checkbox, "igCheckbox") && find(SliderFloat, "igSliderFloat") &&
                       find(IsItemDeactivatedAfterEdit, "igIsItemDeactivatedAfterEdit") &&
                       find(IsItemHovered, "igIsItemHovered") && find(SetTooltip, "igSetTooltip") &&
                       find(PushID, "igPushID_Int") && find(PopID, "igPopID");
            }
        };
        Api g_api{};

        constexpr int kAlwaysClamp = 1 << 4;  // ImGuiSliderFlags_AlwaysClamp: a typed number keeps to the range

        // The page is drawn on the render thread: a change is applied, and the file written, on the main thread.
        void Change(const Settings::Item& a_item, std::variant<bool, float> a_value)
        {
            SKSE::GetTaskInterface()->AddTask([&a_item, a_value] {
                Settings::Set(a_item, a_value);
                Forms::ApplySettings();
            });
        }
        void Save() { SKSE::GetTaskInterface()->AddTask([] { Settings::Save(); }); }

        void Render()
        {
            const auto values = Settings::Get();
            int        id = 0;
            for (const auto& item : Settings::Items()) {
                if (item.group) g_api.SeparatorText(item.group);
                g_api.PushID(id++);
                if (const auto* flag = std::get_if<bool Settings::Values::*>(&item.value)) {
                    bool on = values.**flag;
                    if (g_api.Checkbox(item.label, &on)) {
                        Change(item, on);
                        Save();
                    }
                } else {
                    float number = values.*std::get<float Settings::Values::*>(item.value);
                    if (g_api.SliderFloat(item.label, &number, item.min, item.sliderMax, item.format, kAlwaysClamp))
                        Change(item, number);
                    if (g_api.IsItemDeactivatedAfterEdit()) Save();
                }
                if (g_api.IsItemHovered(0)) g_api.SetTooltip("%s", item.help);
                g_api.PopID();
            }
        }
    }

    void Register()
    {
        if (!g_api.Load()) return;
        g_api.AddSectionItem("For Honor in Skyrim/Settings", Render);
        logger::info("[Menu] settings page added to SKSE Menu Framework");
    }
}
