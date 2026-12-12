#include "pch.h"

#include "date.h"
#include "events.h"

namespace cwm::events
{
    namespace
    {
        std::mutex         g_lock;
        std::vector<Event> g_events;

        std::string trim(std::string a_text)
        {
            // files saved as "utf-8 with bom" start with 3 extra bytes: drop them.
            if (a_text.starts_with("\xEF\xBB\xBF")) {
                a_text.erase(0, 3);
            }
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

        int month_from_name(const std::string& a_name)
        {
            for (int m = 0; m < date::months_per_year; ++m) {
                if (a_name == date::month_name(m)) {
                    return m;
                }
            }
            return -1;
        }

        std::vector<std::string> split(const std::string& a_text, char a_separator)
        {
            std::vector<std::string> parts;
            std::size_t              start = 0;
            while (true) {
                const auto at = a_text.find(a_separator, start);
                parts.push_back(trim(a_text.substr(start, at == std::string::npos ? std::string::npos : at - start)));
                if (at == std::string::npos) {
                    break;
                }
                start = at + 1;
            }
            return parts;
        }
    }

    void load()
    {
        std::vector<Event> found;
        std::ifstream      file(std::filesystem::path(L"Data/SKSE/Plugins/calendarwaitmenu_events.ini"));
        if (!file) {
            SKSE::log::warn("calendarwaitmenu_events.ini not found: no events on the calendar.");
        }

        int         month = -1;
        std::string line;
        while (file && std::getline(file, line)) {
            line = trim(line);
            if (line.empty() || line[0] == ';' || line[0] == '#') {
                continue;
            }
            if (line.front() == '[' && line.back() == ']') {
                month = month_from_name(lower(trim(line.substr(1, line.size() - 2))));
                continue;
            }
            const auto equals = line.find('=');
            if (month < 0 || equals == std::string::npos) {
                continue;
            }
            const auto parts = split(line.substr(equals + 1), '|');
            Event      event;
            event.month = month;
            try {
                event.day = std::stoi(trim(line.substr(0, equals)));
                if (parts.size() > 2 && !parts[2].empty()) {
                    event.year = std::stoi(parts[2]);
                }
            } catch (...) {
                continue;
            }
            if (event.day < 1 || event.day > date::days_in_month(month) || parts.empty() || parts[0].empty()) {
                continue;
            }
            event.name = parts[0];
            event.about = parts.size() > 1 ? parts[1] : std::string{};
            found.push_back(std::move(event));
        }

        std::scoped_lock lock(g_lock);
        g_events = std::move(found);
    }

    std::vector<Event> on_day(int a_year, int a_month, int a_day)
    {
        std::vector<Event> out;
        std::scoped_lock   lock(g_lock);
        for (const auto& event : g_events) {
            if (event.month == a_month && event.day == a_day && (event.year == 0 || event.year == a_year)) {
                out.push_back(event);
            }
        }
        return out;
    }

    const char* season(int a_month)
    {
        switch (a_month) {
        case 11:
        case 0:
        case 1:
            return "winter";
        case 2:
        case 3:
        case 4:
            return "spring";
        case 5:
        case 6:
        case 7:
            return "summer";
        default:
            return "autumn";
        }
    }
}
