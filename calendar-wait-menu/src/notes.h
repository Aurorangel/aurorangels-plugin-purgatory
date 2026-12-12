#pragma once

// notes, reminders and alarms the player writes on calendar days.
//
// kept in their own file, one per character, outside the save:
//   Data/SKSE/Plugins/calendarwaitmenu/<character id>.txt
// the character id is the one skyrim puts in the save names, so every character has its own
// notes and the saves stay small. the file is read again on every load and every time the
// calendar opens, and written right after every change.
//
// - note: just text on a day.
// - reminder: text on a day at a time. a message shows when that time comes.
// - alarm: like a reminder, and it also stops waiting or sleeping at that time.

namespace cwm::notes
{
    enum class Kind : std::uint8_t
    {
        kNote = 0,
        kReminder = 1,
        kAlarm = 2
    };

    struct Note
    {
        std::uint32_t id{ 0 };
        int           day{ 0 };      // date::to_index
        int           minute{ -1 };  // minute of the day, -1 for plain notes
        Kind          kind{ Kind::kNote };
        bool          fired{ false };  // the reminder / alarm already went off
        std::string   text;
    };

    const char* kind_name(Kind a_kind);  // "note", "reminder", "alarm"

    std::vector<Note> on_day(int a_day);  // sorted by time
    int               count_on_day(int a_day);

    void add(int a_day, int a_minute, Kind a_kind, std::string a_text);
    void remove(std::uint32_t a_id);

    // the next alarm that has not gone off, after a_from and up to a_to (absolute minutes).
    std::optional<double> next_alarm(double a_from, double a_to);

    // fires every reminder / alarm whose time has come (shows its message).
    // alarms that fired are also kept so the waiter can stop and show them.
    // a_quiet_alarms: no message for alarms (the waiter shows its own "paused" message).
    void check_due(double a_now, bool a_quiet_alarms = false);

    // alarm texts that fired since the last call (and forgets them).
    std::vector<std::string> take_fired_alarms();

    // reads the notes file of the character that is loaded now. call after a load / new game
    // and when the calendar opens.
    void load_file();
}
