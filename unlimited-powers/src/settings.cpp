#include "pch.h"

#include "settings.h"

// windows.h after commonlib: we use the windows ini functions.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace unlimitedpowers::settings
{
    namespace
    {
        std::atomic_bool   g_all_powers{ false };
        std::vector<entry> g_entries;

        // full path of the ini. the windows ini functions need a full path,
        // otherwise they look for the file in the windows folder.
        const std::wstring& ini_path()
        {
            static const std::wstring path =
                std::filesystem::absolute(L"Data/SKSE/Plugins/unlimitedpowers.ini").wstring();
            return path;
        }

        std::string trim(std::string_view a_text)
        {
            const auto first = a_text.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos) {
                return {};
            }
            const auto last = a_text.find_last_not_of(" \t\r\n");
            return std::string(a_text.substr(first, last - first + 1));
        }

        // "name=plugin|0x1C6620" -> entry. returns false on a bad line.
        bool parse_line(std::string_view a_line, entry& a_out)
        {
            const auto eq = a_line.find('=');
            if (eq == std::string_view::npos) {
                return false;
            }
            a_out.name = trim(a_line.substr(0, eq));
            const auto value = a_line.substr(eq + 1);
            const auto bar = value.find('|');
            if (bar == std::string_view::npos) {
                return false;
            }
            a_out.plugin = trim(value.substr(0, bar));
            const auto id_text = trim(value.substr(bar + 1));
            if (a_out.plugin.empty() || id_text.empty()) {
                return false;
            }
            try {
                // base 16, "0x" is optional. the load order part is dropped.
                a_out.local_id = static_cast<std::uint32_t>(std::stoul(id_text, nullptr, 16)) & 0x00FFFFFF;
            } catch (...) {
                return false;
            }
            return a_out.local_id != 0;
        }

        void read_list()
        {
            g_entries.clear();

            // the section comes back as "line\0line\0\0".
            std::vector<char> buffer(32 * 1024);
            const auto        path = std::filesystem::path(ini_path()).string();
            const auto        size = GetPrivateProfileSectionA("powers", buffer.data(),
                       static_cast<DWORD>(buffer.size()), path.c_str());

            for (const char* line = buffer.data(); line < buffer.data() + size && *line; line += std::strlen(line) + 1) {
                const std::string_view text(line);
                if (text.starts_with(';') || text.starts_with('#')) {
                    continue;
                }
                entry e;
                if (parse_line(text, e)) {
                    g_entries.push_back(std::move(e));
                } else {
                    SKSE::log::warn("ini line skipped (expected \"name=plugin|form id\"): {}", text);
                }
            }
        }
    }

    void load()
    {
        g_all_powers = GetPrivateProfileIntW(L"general", L"allpowers", 0, ini_path().c_str()) != 0;
        read_list();
        SKSE::log::info("settings read: every power {}, {} power(s) listed.", g_all_powers.load(), g_entries.size());
    }

    bool all_powers() { return g_all_powers.load(); }
    void set_all_powers(bool a_on) { g_all_powers = a_on; }

    const std::vector<entry>& entries() { return g_entries; }

    void save()
    {
        const auto text = g_all_powers.load() ? L"1" : L"0";
        if (!WritePrivateProfileStringW(L"general", L"allpowers", text, ini_path().c_str())) {
            SKSE::log::error("could not write unlimitedpowers.ini (error {}).", GetLastError());
            return;
        }
        SKSE::log::info("settings saved: every power {}.", g_all_powers.load());
    }
}
