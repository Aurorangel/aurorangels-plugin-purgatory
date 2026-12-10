#include "pch.h"

#include "blocklist.h"
#include "text.h"

namespace learnallenchants::blocklist
{
    namespace
    {
        // relative to the game folder (mo2 resolves it through its virtual file system).
        constexpr auto file_path = "Data/SKSE/Plugins/learnallenchants_blocklist.txt";

        std::vector<std::string> g_plugins;     // lowercase plugin file names
        std::vector<std::string> g_name_parts;  // lowercase text to look for inside names
        std::vector<std::pair<std::string, std::uint32_t>> g_forms;  // (lowercase plugin, local form id)
    }

    void load()
    {
        g_plugins.clear();
        g_forms.clear();
        g_name_parts = { "fx", "not user facing", "wings" };  // built-in rules

        std::ifstream in(file_path);
        if (!in) {
            SKSE::log::info("no blocklist file at '{}', using the built-in rules only.", file_path);
            return;
        }

        std::string line;
        while (std::getline(in, line)) {
            if (const auto hash = line.find('#'); hash != std::string::npos) {
                line.erase(hash);
            }

            const auto colon = line.find(':');
            if (colon == std::string::npos) {
                continue;
            }

            const auto kind = text::to_lower(text::trim(line.substr(0, colon)));
            const auto value = text::to_lower(text::trim(line.substr(colon + 1)));
            if (value.empty()) {
                continue;
            }

            if (kind == "plugin") {
                g_plugins.push_back(value);
            } else if (kind == "name") {
                g_name_parts.push_back(value);
            } else if (kind == "exclude") {
                const auto bar = value.find('|');
                if (bar == std::string::npos) {
                    continue;
                }
                try {
                    const auto id = static_cast<std::uint32_t>(std::stoul(text::trim(value.substr(bar + 1)), nullptr, 16));
                    g_forms.emplace_back(text::trim(value.substr(0, bar)), id);
                } catch (...) {
                    SKSE::log::warn("blocklist: bad form id in line '{}', ignored.", line);
                }
            }
        }

        SKSE::log::info("blocklist loaded: {} plugins, {} name rules, {} single forms.",
            g_plugins.size(), g_name_parts.size(), g_forms.size());
    }

    bool blocks_form(const std::string& a_lower_file, std::uint32_t a_local_id)
    {
        if (std::ranges::find(g_plugins, a_lower_file) != g_plugins.end()) {
            return true;
        }
        return std::ranges::any_of(g_forms, [&](const auto& a_form) {
            return a_form.first == a_lower_file && a_form.second == a_local_id;
        });
    }

    bool blocks_name(const std::string& a_lower_name)
    {
        return std::ranges::any_of(g_name_parts, [&](const std::string& a_part) {
            return a_lower_name.find(a_part) != std::string::npos;
        });
    }
}
