#include "pch.h"

#include "date.h"
#include "notes.h"
#include "settings.h"

namespace cwm::notes
{
    namespace
    {
        std::mutex               g_lock;
        std::vector<Note>        g_notes;
        std::uint32_t            g_next_id{ 1 };
        std::vector<std::string> g_fired_alarms;
        std::filesystem::path    g_path;  // notes file of the loaded character

        // one file per character, named by the id skyrim puts in the save names.
        std::filesystem::path file_path()
        {
            auto* saves = RE::BGSSaveLoadManager::GetSingleton();
            const std::uint32_t id = saves ? saves->currentCharacterID : 0;
            if (id == 0) {
                return {};
            }
            return std::filesystem::path(L"Data/SKSE/Plugins/calendarwaitmenu") / std::format("{:08X}.txt", id);
        }

        // text is kept on one line: tabs, new lines and backslashes are escaped.
        std::string escape(const std::string& a_text)
        {
            std::string out;
            for (const char c : a_text) {
                switch (c) {
                case '\\':
                    out += "\\\\";
                    break;
                case '\t':
                    out += "\\t";
                    break;
                case '\n':
                    out += "\\n";
                    break;
                case '\r':
                    break;
                default:
                    out += c;
                }
            }
            return out;
        }

        std::string unescape(const std::string& a_text)
        {
            std::string out;
            for (std::size_t i = 0; i < a_text.size(); ++i) {
                if (a_text[i] == '\\' && i + 1 < a_text.size()) {
                    const char next = a_text[++i];
                    out += next == 't' ? '\t' : next == 'n' ? '\n' : next;
                } else if (a_text[i] != '\r') {
                    out += a_text[i];
                }
            }
            return out;
        }

        // writes the whole file again (it is small). g_lock must be held.
        void write_file()
        {
            if (g_path.empty()) {
                g_path = file_path();
                if (g_path.empty()) {
                    SKSE::log::warn("no character id yet: notes are not written to a file.");
                    return;
                }
            }
            std::error_code error;
            std::filesystem::create_directories(g_path.parent_path(), error);
            std::ofstream file(g_path, std::ios::trunc);
            if (!file) {
                SKSE::log::error("could not write {}.", g_path.string());
                return;
            }
            file << "# calendar wait menu notes. one per line: id, day, minute, kind (0 note, 1 reminder, 2 alarm), fired, text\n";
            for (const auto& note : g_notes) {
                file << note.id << '\t' << note.day << '\t' << note.minute << '\t' << static_cast<int>(note.kind) << '\t'
                     << (note.fired ? 1 : 0) << '\t' << escape(note.text) << '\n';
            }
        }

        double time_of(const Note& a_note) { return date::to_minutes(date::from_index(a_note.day), a_note.minute); }

        bool timed(const Note& a_note) { return a_note.kind != Kind::kNote && a_note.minute >= 0; }

        // hud messages must be sent from the game's main thread.
        void show_message(std::string a_text)
        {
            if (!settings::notifications()) {
                return;
            }
            SKSE::GetTaskInterface()->AddTask([text = std::move(a_text)]() {
                RE::SendHUDMessage::ShowHUDMessage(text.c_str());
            });
        }
    }

    const char* kind_name(Kind a_kind)
    {
        switch (a_kind) {
        case Kind::kReminder:
            return "reminder";
        case Kind::kAlarm:
            return "alarm";
        default:
            return "note";
        }
    }

    std::vector<Note> on_day(int a_day)
    {
        std::vector<Note> out;
        {
            std::scoped_lock lock(g_lock);
            for (const auto& note : g_notes) {
                if (note.day == a_day) {
                    out.push_back(note);
                }
            }
        }
        std::ranges::stable_sort(out, {}, &Note::minute);
        return out;
    }

    int count_on_day(int a_day)
    {
        std::scoped_lock lock(g_lock);
        return static_cast<int>(std::ranges::count(g_notes, a_day, &Note::day));
    }

    void add(int a_day, int a_minute, Kind a_kind, std::string a_text)
    {
        std::scoped_lock lock(g_lock);
        Note note;
        note.id = g_next_id++;
        note.day = a_day;
        note.kind = a_kind;
        note.minute = a_kind == Kind::kNote ? -1 : std::clamp(a_minute, 0, date::minutes_per_day - 1);
        note.text = std::move(a_text);
        g_notes.push_back(std::move(note));
        write_file();
    }

    void remove(std::uint32_t a_id)
    {
        std::scoped_lock lock(g_lock);
        std::erase_if(g_notes, [&](const Note& a_note) { return a_note.id == a_id; });
        write_file();
    }

    std::optional<double> next_alarm(double a_from, double a_to)
    {
        std::scoped_lock      lock(g_lock);
        std::optional<double> best;
        for (const auto& note : g_notes) {
            if (note.kind != Kind::kAlarm || note.fired || !timed(note)) {
                continue;
            }
            const double time = time_of(note);
            if (time > a_from && time <= a_to && (!best || time < *best)) {
                best = time;
            }
        }
        return best;
    }

    void check_due(double a_now, bool a_quiet_alarms)
    {
        if (a_now <= 0.0) {
            return;  // no game loaded
        }
        std::vector<std::string> messages;
        {
            std::scoped_lock lock(g_lock);
            bool             changed = false;
            for (auto& note : g_notes) {
                if (note.fired || !timed(note) || time_of(note) > a_now + 0.01) {
                    continue;
                }
                note.fired = true;
                changed = true;
                if (note.kind != Kind::kAlarm || !a_quiet_alarms) {
                    messages.push_back(std::format("{}: {}", kind_name(note.kind), note.text));
                }
                if (note.kind == Kind::kAlarm) {
                    g_fired_alarms.push_back(note.text);
                }
            }
            if (changed) {
                write_file();
            }
        }
        for (auto& message : messages) {
            show_message(std::move(message));
        }
    }

    std::vector<std::string> take_fired_alarms()
    {
        std::scoped_lock lock(g_lock);
        return std::exchange(g_fired_alarms, {});
    }

    void load_file()
    {
        const auto path = file_path();
        std::scoped_lock lock(g_lock);
        g_notes.clear();
        g_fired_alarms.clear();
        g_next_id = 1;
        g_path = path;
        if (path.empty()) {
            return;
        }

        std::ifstream file(path);
        if (!file) {
            return;  // no notes yet
        }
        // a save from before some notes were written can be loaded: alarms and reminders that
        // are still ahead of the game clock go back to "not fired".
        const double now = date::now_minutes();
        std::string  line;
        while (std::getline(file, line)) {
            if (line.empty() || line[0] == '#') {
                continue;
            }
            std::vector<std::string> fields;
            std::size_t              start = 0;
            for (int i = 0; i < 5; ++i) {
                const auto tab = line.find('\t', start);
                if (tab == std::string::npos) {
                    break;
                }
                fields.push_back(line.substr(start, tab - start));
                start = tab + 1;
            }
            if (fields.size() != 5) {
                continue;
            }
            Note note;
            try {
                note.id = static_cast<std::uint32_t>(std::stoul(fields[0]));
                note.day = std::stoi(fields[1]);
                note.minute = std::stoi(fields[2]);
                note.kind = static_cast<Kind>(std::clamp(std::stoi(fields[3]), 0, 2));
                note.fired = fields[4] == "1";
            } catch (...) {
                continue;
            }
            note.text = unescape(line.substr(start));
            if (note.fired && timed(note) && time_of(note) > now) {
                note.fired = false;
            }
            g_next_id = (std::max)(g_next_id, note.id + 1);
            g_notes.push_back(std::move(note));
        }
        SKSE::log::info("{} calendar notes read from {}.", g_notes.size(), path.filename().string());
    }
}
