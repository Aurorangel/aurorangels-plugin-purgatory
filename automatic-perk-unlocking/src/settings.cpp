#include "pch.h"

#include "settings.h"
#include "perk_table.h"

#include <fstream>
#include <map>
#include <mutex>

namespace apu::settings
{
    namespace
    {
        // current values. std::atomic because the menu runs on another thread (the render thread).
        std::array<std::atomic_bool, skill_trees.size()> g_enabled{};
        std::atomic_int                                   g_perk_points{ 1 };

        constexpr auto skills_section = "skills";
        constexpr auto points_section = "perkpoints";
        constexpr auto points_key = "perkpoints";

        // path of the ini, relative to the game folder (the game's working directory).
        // under mo2 the virtual file system maps it to the mod folder (or overwrite).
        const std::filesystem::path& ini_path()
        {
            static const std::filesystem::path path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/automaticperkunlocking.ini");
            return path;
        }

        std::string key_name(std::string_view a_name)
        {
            return std::string(a_name);  // names are plain ascii
        }

        std::string trim(std::string a_text)
        {
            const auto first = a_text.find_first_not_of(" \t\r\n");
            if (first == std::string::npos) {
                return {};
            }
            const auto last = a_text.find_last_not_of(" \t\r\n");
            return a_text.substr(first, last - first + 1);
        }

        std::string lower(std::string a_text)
        {
            std::ranges::transform(a_text, a_text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            return a_text;
        }

        // whole ini in memory: section -> (key -> value). names are compared in lower case.
        using ini_data = std::map<std::string, std::map<std::string, std::string>>;

        ini_data read_file()
        {
            ini_data data;
            std::ifstream file(ini_path());
            std::string   line;
            std::string   section;
            while (std::getline(file, line)) {
                line = trim(line);
                if (line.empty() || line[0] == ';' || line[0] == '#') {
                    continue;
                }
                if (line.front() == '[' && line.back() == ']') {
                    section = lower(trim(line.substr(1, line.size() - 2)));
                    continue;
                }
                const auto eq = line.find('=');
                if (eq != std::string::npos) {
                    data[section][lower(trim(line.substr(0, eq)))] = trim(line.substr(eq + 1));
                }
            }
            return data;
        }

        // writes the whole file again. returns false if it could not be written.
        bool write_file(const ini_data& a_data)
        {
            std::ofstream file(ini_path(), std::ios::trunc);
            if (!file) {
                return false;
            }
            for (const auto& [section, keys] : a_data) {
                file << '[' << section << "]\n";
                for (const auto& [key, value] : keys) {
                    file << key << " = " << value << '\n';
                }
                file << '\n';
            }
            file.flush();
            return static_cast<bool>(file);
        }

        std::mutex g_write_mutex;

        int read_number(const ini_data& a_data, const char* a_section, const std::string& a_key, int a_default)
        {
            const auto section = a_data.find(a_section);
            if (section == a_data.end()) {
                return a_default;
            }
            const auto key = section->second.find(lower(a_key));
            if (key == section->second.end() || key->second.empty()) {
                return a_default;
            }
            char* end = nullptr;
            const long value = std::strtol(key->second.c_str(), &end, 10);
            return end == key->second.c_str() ? a_default : static_cast<int>(value);
        }

        // reads the file again, changes one key and saves. keeps keys written by older versions.
        void write(const char* a_section, const std::string& a_key, int a_value)
        {
            std::scoped_lock lock(g_write_mutex);
            auto data = read_file();
            data[a_section][lower(a_key)] = std::to_string(a_value);
            if (write_file(data)) {
                SKSE::log::info("saved {} = {} to {}.", a_key, a_value, ini_path().string());
            } else {
                SKSE::log::error("could not write {}.", ini_path().string());
            }
        }
    }

    void load()
    {
        const auto data = read_file();
        SKSE::log::info("reading settings from {} ({} sections found).", ini_path().string(), data.size());
        for (std::size_t i = 0; i < skill_trees.size(); ++i) {
            g_enabled[i] = read_number(data, skills_section, key_name(skill_trees[i].name), 1) != 0;
        }

        // the original slider goes from -1 to 1.
        g_perk_points = std::clamp(read_number(data, points_section, points_key, 1), -1, 1);

        SKSE::log::info("settings read from automaticperkunlocking.ini. perk points = {}.", g_perk_points.load());
    }

    bool is_skill_enabled(std::size_t a_index)
    {
        return a_index < g_enabled.size() && g_enabled[a_index].load();
    }

    void set_skill_enabled(std::size_t a_index, bool a_enabled)
    {
        if (a_index >= g_enabled.size()) {
            return;
        }
        g_enabled[a_index] = a_enabled;
        write(skills_section, key_name(skill_trees[a_index].name), a_enabled ? 1 : 0);
    }

    int get_perk_points()
    {
        return g_perk_points.load();
    }

    void set_perk_points(int a_value)
    {
        g_perk_points = std::clamp(a_value, -1, 1);
        write(points_section, points_key, g_perk_points.load());
    }
}
