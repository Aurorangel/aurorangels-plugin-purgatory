#include "pch.h"

#include "date.h"
#include "eclipse.h"
#include "events.h"
#include "missives.h"
#include "moons.h"
#include "notes.h"
#include "settings.h"
#include "waiter.h"
#include "window.h"

// SKSE Menu Framework header (by Thiago099), from shared/include. it includes windows.h,
// so it comes after commonlib.
#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include "SKSEMenuFramework.h"

namespace cwm::window
{
    namespace
    {
        using ImGuiMCP::ImU32;
        using ImGuiMCP::ImVec2;
        using ImGuiMCP::ImVec4;
        namespace draw = ImGuiMCP::ImDrawListManager;

        constexpr float pi = 3.14159265f;

        // sizes
        constexpr float cell_w = 84.0f;
        constexpr float cell_h = 88.0f;
        constexpr float masser_r = 17.0f;
        constexpr float secunda_r = 10.0f;
        constexpr float clock_r = 70.0f;
        constexpr float right_w = 260.0f;  // width of the wait / clock column
        // size of the pin and info icons (1.0 = normal text size). change this number to resize them.
        constexpr float icon_scale = 0.75f;
        // background of the calendar window: 0.0 = see-through, 1.0 = solid. change it to taste.
        constexpr float window_alpha = 0.95f;
        // background of the missives box over the world map, same scale.
        constexpr float map_box_alpha = 0.75f;
        constexpr int   one_day = date::minutes_per_day;

        // colors (the rest comes from the skse menu framework theme)
        constexpr ImVec4 color_now{ 1.00f, 1.00f, 1.00f, 1.0f };     // clock: current time (white)
        constexpr ImVec4 color_target{ 0.95f, 0.80f, 0.35f, 1.0f };  // clock: target time (yellow), today
        constexpr ImVec4 color_deadline{ 0.95f, 0.38f, 0.32f, 1.0f };
        constexpr ImVec4 color_note{ 0.55f, 0.80f, 1.00f, 1.0f };
        constexpr ImVec4 color_reminder{ 0.65f, 0.90f, 0.55f, 1.0f };
        constexpr ImVec4 color_alarm{ 1.00f, 0.60f, 0.25f, 1.0f };
        constexpr ImVec4 color_event{ 0.80f, 0.65f, 1.00f, 1.0f };
        // day background: red = a solar eclipse, gold = a solar eclipse on a day of lunar alignment too
        constexpr ImVec4 color_eclipse{ 0.90f, 0.22f, 0.20f, 0.32f };
        constexpr ImVec4 color_eclipse_alignment{ 1.00f, 0.82f, 0.25f, 0.38f };
        constexpr ImVec4 color_alignment{ 0.90f, 0.45f, 0.65f, 0.22f };  // pink tint
        constexpr ImVec4 color_horizon{ 0.45f, 0.45f, 0.45f, 0.35f };    // moon below the horizon
        constexpr ImVec4 color_masser{ 0.93f, 0.83f, 0.78f, 1.0f };     // masser is a little red
        constexpr ImVec4 color_secunda{ 0.88f, 0.89f, 0.93f, 1.0f };
        constexpr ImVec4 color_moon_dark{ 0.10f, 0.10f, 0.12f, 1.0f };

        SKSEMenuFramework::Model::WindowInterface* g_window = nullptr;
        SKSEMenuFramework::Model::HudElement*      g_hud = nullptr;
        std::atomic_bool                           g_sleeping{ false };
        std::atomic_bool                           g_reset_ui{ true };
        std::atomic_bool                           g_game_loaded{ false };

        // what the player picked in the window (render thread only)
        struct Ui
        {
            int        view_year{ 201 };
            int        view_month{ 0 };
            date::Date selected;
            char       hh[4]{};  // up to 999 hours from now
            char       mm[3]{};
            bool       confirm_long{ false };  // "yes, skip more than a day"
            double     confirmed_target{ 0.0 };
            char       note_text[256]{};
            int        note_kind{ 0 };
            char       note_hh[3]{};
            char       note_mm[3]{};
            int        frames_open{ 0 };
            float      content_right{ 0.0f };  // right edge of the content, from the last frame
        };
        Ui g_ui;

        ImVec2 add(ImVec2 a, ImVec2 b) { return { a.x + b.x, a.y + b.y }; }
        ImU32  u32(const ImVec4& a_color) { return ImGuiMCP::ColorConvertFloat4ToU32(a_color); }

        int minute_of(double a_absolute) { return static_cast<int>(std::fmod(a_absolute, one_day)); }

        const ImVec4& kind_color(notes::Kind a_kind)
        {
            switch (a_kind) {
            case notes::Kind::kReminder:
                return color_reminder;
            case notes::Kind::kAlarm:
                return color_alarm;
            default:
                return color_note;
            }
        }

        // reads a number box (digits only).
        template <std::size_t N>
        int read_box(const char (&a_box)[N], int a_max)
        {
            int value = 0;
            for (const char c : a_box) {
                if (c >= '0' && c <= '9') {
                    value = value * 10 + (c - '0');
                } else if (c == '\0') {
                    break;
                }
            }
            return std::clamp(value, 0, a_max);
        }

        template <std::size_t N>
        void write_box(char (&a_box)[N], int a_value)
        {
            const auto text = std::format("{:02}", a_value);
            std::size_t i = 0;
            for (; i < text.size() && i + 1 < N; ++i) {
                a_box[i] = text[i];
            }
            a_box[i] = '\0';
        }

        // hh : mm boxes. returns the minute of the day (more than a day if the hour box allows it).
        // a_edited is set when the player finished typing in one of them.
        template <std::size_t H>
        int time_boxes(const char* a_id, char (&a_hh)[H], char (&a_mm)[3], bool* a_edited = nullptr)
        {
            constexpr int max_hour = H > 3 ? 999 : 23;
            const int flags = ImGuiMCP::ImGuiInputTextFlags_CharsDecimal | ImGuiMCP::ImGuiInputTextFlags_AutoSelectAll;
            ImGuiMCP::PushID(a_id);
            ImGuiMCP::SetNextItemWidth(H > 3 ? 44.0f : 34.0f);
            ImGuiMCP::InputText("##hh", a_hh, sizeof(a_hh), flags);
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                write_box(a_hh, read_box(a_hh, max_hour));
                if (a_edited) {
                    *a_edited = true;
                }
            }
            ImGuiMCP::SameLine(0.0f, 4.0f);
            ImGuiMCP::Text("%s", ":");
            ImGuiMCP::SameLine(0.0f, 4.0f);
            ImGuiMCP::SetNextItemWidth(34.0f);
            ImGuiMCP::InputText("##mm", a_mm, sizeof(a_mm), flags);
            if (ImGuiMCP::IsItemDeactivatedAfterEdit()) {
                if (a_edited) {
                    *a_edited = true;  // minutes above 59 are carried over by the caller
                } else {
                    write_box(a_mm, read_box(a_mm, 59));
                }
            }
            ImGuiMCP::PopID();
            return read_box(a_hh, max_hour) * 60 + read_box(a_mm, a_edited ? 99 : 59);
        }

        // ---------- drawing ----------

        // an analog clock: white hands = now, yellow hands = the time you'll wake up.
        void draw_clock(float a_radius, int a_minute, int a_target)
        {
            auto*        list = ImGuiMCP::GetWindowDrawList();
            const ImVec2 origin = ImGuiMCP::GetCursorScreenPos();
            const ImVec2 center = add(origin, { a_radius, a_radius });
            const ImU32  face = ImGuiMCP::GetColorU32(ImGuiMCP::ImGuiCol_FrameBg, 1.0f);
            const ImU32  ink = ImGuiMCP::GetColorU32(ImGuiMCP::ImGuiCol_Text, 1.0f);

            draw::AddCircleFilled(list, center, a_radius, face, 48);
            draw::AddCircle(list, center, a_radius, ink, 48, 2.0f);
            for (int i = 0; i < 12; ++i) {
                const float angle = i / 12.0f * 2.0f * pi - pi / 2.0f;
                const float inner = i % 3 == 0 ? 0.78f : 0.86f;
                draw::AddLine(list, add(center, { std::cos(angle) * a_radius * inner, std::sin(angle) * a_radius * inner }),
                    add(center, { std::cos(angle) * a_radius * 0.95f, std::sin(angle) * a_radius * 0.95f }), ink, 2.0f);
            }

            auto hands = [&](int a_time, ImU32 a_color, float a_width) {
                const float hours = std::fmod(a_time / 60.0f, 12.0f);
                const float minutes = static_cast<float>(a_time % 60);
                const float hour_angle = hours / 12.0f * 2.0f * pi - pi / 2.0f;
                const float minute_angle = minutes / 60.0f * 2.0f * pi - pi / 2.0f;
                draw::AddLine(list, center, add(center, { std::cos(hour_angle) * a_radius * 0.5f, std::sin(hour_angle) * a_radius * 0.5f }), a_color, a_width * 2.0f);
                draw::AddLine(list, center, add(center, { std::cos(minute_angle) * a_radius * 0.8f, std::sin(minute_angle) * a_radius * 0.8f }), a_color, a_width);
            };
            if (a_target >= 0) {
                hands(a_target, u32(color_target), 1.5f);
            }
            hands(a_minute, u32(color_now), 2.0f);
            draw::AddCircleFilled(list, center, 3.0f, u32(color_now), 12);

            ImGuiMCP::Dummy({ a_radius * 2.0f, a_radius * 2.0f });
        }

        // a moon in its phase, like the moon textures moon mod uses:
        //   new: dark. first / last quarter: a quarter lit. half moon: half lit. three quarters: three quarters lit. full: all lit.
        //   waxing (growing) = lit on the right. waning (shrinking) = lit on the left.
        // the lit part is drawn in thin strips between the moon's edge and the curved line between
        // day and night on it (the terminator).
        void draw_moon(ImGuiMCP::ImDrawList* a_list, ImVec2 a_center, float a_radius, moons::Phase a_phase, const ImVec4& a_light)
        {
            const ImU32 light = u32(a_light);
            const ImU32 dark = u32(color_moon_dark);
            const ImU32 rim = u32(ImVec4{ a_light.x, a_light.y, a_light.z, 0.55f });
            constexpr int segments = 48;
            draw::AddCircleFilled(a_list, a_center, a_radius, dark, segments);

            const float lit = moons::lit_fraction(a_phase);  // 0 to 1
            if (lit > 0.0f) {
                // terminator: x = edge * half width. edge 1 = nothing lit, 0 = half, -1 = all lit.
                const float edge = 1.0f - 2.0f * lit;
                const bool  right = moons::waxing(a_phase) || a_phase == moons::Phase::kFull;
                constexpr int strips = 40;
                auto          row = [&](int a_i, float& a_y, float& a_left, float& a_right) {
                    const float angle = pi * a_i / strips;  // top to bottom, rounder near the poles
                    a_y = -a_radius * std::cos(angle);
                    const float half = a_radius * std::sin(angle);
                    if (right) {
                        a_left = edge * half;
                        a_right = half;
                    } else {
                        a_left = -half;
                        a_right = -edge * half;
                    }
                };
                for (int i = 0; i < strips; ++i) {
                    float y0, l0, r0, y1, l1, r1;
                    row(i, y0, l0, r0);
                    row(i + 1, y1, l1, r1);
                    draw::AddQuadFilled(a_list, add(a_center, { l0, y0 }), add(a_center, { r0, y0 }),
                        add(a_center, { r1, y1 }), add(a_center, { l1, y1 }), light);
                }
            }
            // thin rim so the dark side still shows its round shape
            draw::AddCircle(a_list, a_center, a_radius, rim, segments, 1.0f);
        }

        // the moons inside a day box. a grey square behind a moon = below the horizon that night.
        void draw_moons(ImVec2 a_min, ImVec2 a_max, const moons::Night& a_night)
        {
            auto*        list = ImGuiMCP::GetWindowDrawList();
            const ImVec2 masser{ a_min.x + 6.0f + masser_r, a_min.y + 18.0f + masser_r };
            const ImVec2 secunda{ a_max.x - 6.0f - secunda_r, a_max.y - 6.0f - secunda_r };

            if (!a_night.masser.visible) {
                draw::AddRectFilled(list, { masser.x - masser_r - 3.0f, masser.y - masser_r - 3.0f },
                    { masser.x + masser_r + 3.0f, masser.y + masser_r + 3.0f }, u32(color_horizon), 3.0f, 0);
            }
            if (!a_night.secunda.visible) {
                draw::AddRectFilled(list, { secunda.x - secunda_r - 3.0f, secunda.y - secunda_r - 3.0f },
                    { secunda.x + secunda_r + 3.0f, secunda.y + secunda_r + 3.0f }, u32(color_horizon), 3.0f, 0);
            }
            draw_moon(list, masser, masser_r, a_night.masser.phase, color_masser);
            draw_moon(list, secunda, secunda_r, a_night.secunda.phase, color_secunda);
        }

        // ---------- calendar ----------

        void draw_header(const date::Now& a_now)
        {
            auto& ui = g_ui;

            if (ImGuiMCP::SmallButton("<<")) {
                --ui.view_year;
            }
            ImGuiMCP::SetItemTooltip("one year back");
            ImGuiMCP::SameLine();
            if (ImGuiMCP::ArrowButton("##prev", ImGuiMCP::ImGuiDir_Left)) {
                if (--ui.view_month < 0) {
                    ui.view_month = 11;
                    --ui.view_year;
                }
            }
            ImGuiMCP::SameLine();
            const std::string title = std::format("{}, 4e {}", date::month_name(ui.view_month), ui.view_year);
            ImGuiMCP::Text("%s", title.c_str());
            ImGuiMCP::SameLine();
            if (ImGuiMCP::ArrowButton("##next", ImGuiMCP::ImGuiDir_Right)) {
                if (++ui.view_month > 11) {
                    ui.view_month = 0;
                    ++ui.view_year;
                }
            }
            ImGuiMCP::SameLine();
            if (ImGuiMCP::SmallButton(">>")) {
                ++ui.view_year;
            }
            ImGuiMCP::SetItemTooltip("one year ahead");
            ImGuiMCP::SameLine();
            if (ImGuiMCP::SmallButton("today")) {
                ui.view_year = a_now.date.year;
                ui.view_month = a_now.date.month;
                ui.selected = a_now.date;
            }
            ImGuiMCP::SameLine();
            ImGuiMCP::TextDisabled("season: %s", events::season(ui.view_month));
        }

        void draw_calendar(const date::Now& a_now)
        {
            auto&     ui = g_ui;
            const int today = date::to_index(a_now.date);

            draw_header(a_now);

            const int flags = ImGuiMCP::ImGuiTableFlags_SizingFixedSame | ImGuiMCP::ImGuiTableFlags_NoHostExtendX;
            if (!ImGuiMCP::BeginTable("##days", date::days_per_week, flags)) {
                return;
            }
            for (int i = 0; i < date::days_per_week; ++i) {
                ImGuiMCP::TableSetupColumn(date::weekday_name(i), ImGuiMCP::ImGuiTableColumnFlags_WidthFixed, cell_w);
            }
            ImGuiMCP::TableHeadersRow();

            const date::Date first{ ui.view_year, ui.view_month, 1 };
            const int        offset = date::weekday(first, a_now);
            ImGuiMCP::TableNextRow();
            for (int i = 0; i < offset; ++i) {
                ImGuiMCP::TableNextColumn();
            }

            const bool show_deadlines = settings::missives_calendar();
            for (int d = 1; d <= date::days_in_month(ui.view_month); ++d) {
                ImGuiMCP::TableNextColumn();
                const date::Date day{ ui.view_year, ui.view_month, d };
                const int        index = date::to_index(day);
                const bool       past = index < today;
                const bool       selected = day == ui.selected;
                const int        note_count = notes::count_on_day(index);
                const auto       deadlines = show_deadlines ? missives::deadlines_on_day(index) : std::vector<missives::Deadline>{};
                const auto       day_events = events::on_day(ui.view_year, ui.view_month, d);
                const auto       night = moons::night(index);
                const auto       solar = eclipse::on_day(index);  // from eclipse sky, if installed

                // the box (past days can be opened to read their notes, but not waited to)
                int pushed = 0;
                if (selected) {
                    ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_Button, ImGuiMCP::GetColorU32(ImGuiMCP::ImGuiCol_ButtonActive, 1.0f));
                    ++pushed;
                }
                const std::string id = std::format("##day{}", d);
                if (ImGuiMCP::Button(id.c_str(), { cell_w, cell_h })) {
                    ui.selected = day;
                }
                if (pushed) {
                    ImGuiMCP::PopStyleColor(pushed);
                }
                const ImVec2 min = ImGuiMCP::GetItemRectMin();
                const ImVec2 max = ImGuiMCP::GetItemRectMax();
                auto*        list = ImGuiMCP::GetWindowDrawList();

                if (solar) {
                    const bool both = night.valid && night.alignment;
                    draw::AddRectFilled(list, min, max, u32(both ? color_eclipse_alignment : color_eclipse), 4.0f, 0);
                } else if (night.valid && night.alignment) {
                    draw::AddRectFilled(list, min, max, u32(color_alignment), 4.0f, 0);
                }

                // day number, top right. yellow = today, dim = past.
                const std::string number = std::to_string(d);
                const ImVec2      size = ImGuiMCP::CalcTextSize(number.c_str());
                ImVec4            number_color = ImGuiMCP::GetStyle()->Colors[ImGuiMCP::ImGuiCol_Text];
                if (index == today) {
                    number_color = color_target;
                } else if (past) {
                    number_color = ImGuiMCP::GetStyle()->Colors[ImGuiMCP::ImGuiCol_TextDisabled];
                }
                draw::AddText(list, { max.x - size.x - 6.0f, min.y + 3.0f }, u32(number_color), number.c_str());

                // little dots, top left: blue = notes, red = missives deadline, purple = event
                float dot_x = min.x + 8.0f;
                auto  dot = [&](const ImVec4& a_color) {
                    draw::AddCircleFilled(list, { dot_x, min.y + 9.0f }, 3.5f, u32(a_color), 12);
                    dot_x += 10.0f;
                };
                if (note_count > 0) {
                    dot(color_note);
                }
                if (!deadlines.empty()) {
                    dot(color_deadline);
                }
                if (!day_events.empty()) {
                    dot(color_event);
                }

                if (night.valid) {
                    draw_moons(min, max, night);
                }

                if (ImGuiMCP::IsItemHovered()) {
                    std::string tip = date::format_date(day, a_now);
                    if (night.valid) {
                        tip += std::format("\nmasser: {} ({})\nsecunda: {} ({})", moons::phase_name(night.masser.phase),
                            night.masser.sky, moons::phase_name(night.secunda.phase), night.secunda.sky);
                        if (night.alignment) {
                            tip += "\nlunar alignment";
                        }
                    }
                    if (solar) {
                        tip += "\n" + eclipse::describe(*solar);
                    }
                    for (const auto& event : day_events) {
                        tip += "\n" + event.name;
                    }
                    for (const auto& deadline : deadlines) {
                        tip += "\ndeadline: " + deadline.quest;
                    }
                    for (const auto& note : notes::on_day(index)) {
                        tip += std::format("\n{}: {}", notes::kind_name(note.kind), note.text);
                    }
                    ImGuiMCP::SetTooltip("%s", tip.c_str());
                }
            }
            ImGuiMCP::EndTable();
        }

        // a square button the size of a normal button, with a smaller font awesome icon drawn in
        // its middle. only the icon shrinks (icon_scale), the button keeps its size.
        bool icon_button(const char* a_id, unsigned int a_codepoint, const ImVec4& a_color)
        {
            const float size = ImGuiMCP::GetFrameHeight();
            ImGuiMCP::PushStyleColor(ImGuiMCP::ImGuiCol_Button, ImVec4{ 0, 0, 0, 0 });
            const bool clicked = ImGuiMCP::Button(a_id, { size, size });
            ImGuiMCP::PopStyleColor(1);

            const ImVec2      min = ImGuiMCP::GetItemRectMin();
            const std::string icon = FontAwesome::UnicodeToUtf8(a_codepoint);
            FontAwesome::PushSolid();
            auto*        font = ImGuiMCP::GetFont();
            const float  font_size = ImGuiMCP::GetFontSize() * icon_scale;
            const ImVec2 full = ImGuiMCP::CalcTextSize(icon.c_str());
            const auto*  glyph = font ? ImGuiMCP::ImFontManger::FindGlyph(font, static_cast<ImGuiMCP::ImWchar>(a_codepoint)) : nullptr;
            FontAwesome::Pop();

            // center the drawn shape of the icon (not its text line, which has empty space under
            // the shape and makes small icons sit too high).
            const ImVec2 center{ min.x + size * 0.5f, min.y + size * 0.5f };
            ImVec2       at{ center.x - full.x * icon_scale * 0.5f, center.y - full.y * icon_scale * 0.5f };
            if (glyph && font->FontSize > 0.0f) {
                const float scale = font_size / font->FontSize;
                at = { center.x - (glyph->X0 + glyph->X1) * 0.5f * scale, center.y - (glyph->Y0 + glyph->Y1) * 0.5f * scale };
            }
            draw::AddText(ImGuiMCP::GetWindowDrawList(), font, font_size, at, u32(a_color), icon.c_str());
            return clicked;
        }

        // the "i" next to the pin: what everything means, shown after the mouse rests on it.
        void draw_info()
        {
            const auto&       ui = g_ui;
            ImGuiMCP::SameLine();
            icon_button("##info", 0xf05a, ImGuiMCP::GetStyle()->Colors[ImGuiMCP::ImGuiCol_Text]);  // circle with an i

            // half a second of hovering before it opens, so it doesn't pop up by accident.
            static float hovered_for = 0.0f;
            if (!ImGuiMCP::IsItemHovered()) {
                hovered_for = 0.0f;
                return;
            }
            hovered_for += ImGuiMCP::GetIO()->DeltaTime;
            if (hovered_for < 0.5f || !ImGuiMCP::BeginTooltip()) {
                return;
            }
            ImGuiMCP::PushTextWrapPos(420.0f);

            ImGuiMCP::SeparatorText("clock");
            ImGuiMCP::TextColored(color_now, "%s", "white: now");
            ImGuiMCP::TextColored(color_target, "%s", "yellow: when the wait ends");

            ImGuiMCP::SeparatorText("dots on a day");
            ImGuiMCP::TextColored(color_note, "%s", "blue: your notes, reminders and alarms");
            ImGuiMCP::TextColored(color_deadline, "%s", "red: a missives delivery deadline");
            ImGuiMCP::TextColored(color_event, "%s", "purple: a holiday or lore event");
            if (eclipse::installed()) {
                ImGuiMCP::TextColored(ImVec4{ 0.95f, 0.30f, 0.27f, 1.0f }, "%s", "red day: a solar eclipse (from eclipse sky)");
                ImGuiMCP::TextColored(ImVec4{ 1.00f, 0.82f, 0.25f, 1.0f }, "%s", "gold day: a solar eclipse and a lunar alignment");
            }
            ImGuiMCP::TextColored(color_target, "%s", "yellow number: today");

            ImGuiMCP::SeparatorText("moons");
            if (!moons::moon_mod_loaded()) {
                ImGuiMCP::TextColored(color_deadline, "%s", "moon mod is not installed: moon phases are hidden.");
            } else {
                ImGuiMCP::TextWrapped("%s", "big moon: masser. small moon: secunda. a grey square behind a moon: it stays below the horizon the whole night. rest the mouse on a day to see when each moon is up.");
                ImGuiMCP::TextWrapped("%s", "pink day: lunar alignment, both moons in the same phase.");
                ImGuiMCP::Spacing();
                ImGuiMCP::TextWrapped("%s", "phases (waxing = growing, lit on the right; waning = shrinking, lit on the left):");
                constexpr float legend_r = 9.0f;
                for (int p = 0; p < 8; ++p) {
                    const auto   phase = static_cast<moons::Phase>(p);
                    const ImVec2 at = ImGuiMCP::GetCursorScreenPos();
                    draw_moon(ImGuiMCP::GetWindowDrawList(), { at.x + legend_r + 2.0f, at.y + legend_r + 1.0f }, legend_r, phase, color_masser);
                    ImGuiMCP::Dummy({ legend_r * 2.0f + 4.0f, legend_r * 2.0f + 2.0f });
                    ImGuiMCP::SameLine();
                    ImGuiMCP::AlignTextToFramePadding();
                    ImGuiMCP::Text("%s: %s", moons::phase_name(phase), moons::phase_hint(phase));
                }
                std::string alignments;
                for (int d = 1; d <= date::days_in_month(ui.view_month); ++d) {
                    const auto night = moons::night(date::to_index({ ui.view_year, ui.view_month, d }));
                    if (night.valid && night.alignment) {
                        alignments += std::format("{}{} ({})", alignments.empty() ? "" : ", ", date::ordinal(d), moons::phase_name(night.masser.phase));
                    }
                }
                if (!alignments.empty()) {
                    ImGuiMCP::TextWrapped("alignments in %s: %s", date::month_name(ui.view_month), alignments.c_str());
                }
            }

            ImGuiMCP::SeparatorText("wait until");
            ImGuiMCP::TextWrapped("%s", "pick a day and type the time. an hour above 23 counts as hours from now: 48 = two days from now, same time.");

            ImGuiMCP::PopTextWrapPos();
            ImGuiMCP::EndTooltip();
        }

        // ---------- wait ----------

        // returns the target time (absolute minutes), or 0 when the wait can't start.
        double draw_wait(const date::Now& a_now, double a_now_minutes)
        {
            auto&      ui = g_ui;
            const bool sleeping = g_sleeping.load();

            ImGuiMCP::SeparatorText(sleeping ? "sleep until" : "wait until");
            const std::string day = date::format_date(ui.selected, a_now);
            ImGuiMCP::TextWrapped("%s", day.c_str());
            bool         edited = false;
            const int    hours = read_box(ui.hh, 999);
            const int    minute = time_boxes("wait", ui.hh, ui.mm, &edited);
            double       target = date::to_minutes(ui.selected, minute);
            if (hours > 23) {
                // an hour above 23 means "hours from now": 48 at 21:00 on the 13th = 21:00 on the 15th.
                target = std::floor(a_now_minutes) + minute;
            }
            if (edited) {
                // show it as a normal date and time: move the selected day and fix the boxes.
                const auto day = static_cast<int>(target / one_day);
                const int  of_day = static_cast<int>(target) - day * one_day;
                ui.selected = date::from_index(day);
                ui.view_year = ui.selected.year;
                ui.view_month = ui.selected.month;
                write_box(ui.hh, of_day / 60);
                write_box(ui.mm, of_day % 60);
                target = date::to_minutes(ui.selected, of_day);
            }

            if (target <= a_now_minutes + 0.5) {
                ImGuiMCP::TextColored(color_deadline, "%s", "that time has passed. pick a later time or another day.");
                return 0.0;
            }

            const std::string span = date::format_span(target - a_now_minutes);
            ImGuiMCP::TextWrapped("%s %s", sleeping ? "you will sleep for" : "you will wait for", span.c_str());

            // more than a day: ask first, so nobody skips a deadline by clicking the wrong day.
            if (target - a_now_minutes > one_day) {
                if (ui.confirmed_target != target) {
                    ui.confirm_long = false;
                    ui.confirmed_target = target;
                }
                ImGuiMCP::TextColored(color_alarm, "%s", "this skips more than a day.");
                std::string missed;
                for (const auto& deadline : missives::deadlines()) {
                    if (deadline.time > a_now_minutes && deadline.time < target) {
                        missed += std::format("\n- {}", deadline.quest);
                    }
                }
                if (!missed.empty()) {
                    ImGuiMCP::TextColored(color_deadline, "deadlines you will miss:%s", missed.c_str());
                }
                ImGuiMCP::Checkbox("yes, skip it", &ui.confirm_long);
                if (!ui.confirm_long) {
                    return 0.0;
                }
            }
            return target;
        }

        // ---------- the day panel (notes, events, deadlines) ----------

        void draw_day_panel(const date::Now& a_now)
        {
            auto&             ui = g_ui;
            const int         index = date::to_index(ui.selected);
            const bool        past = index < date::to_index(a_now.date);
            const std::string header = date::format_date(ui.selected, a_now);
            ImGuiMCP::SeparatorText(header.c_str());

            bool empty = true;
            for (const auto& event : events::on_day(ui.selected.year, ui.selected.month, ui.selected.day)) {
                empty = false;
                ImGuiMCP::TextColored(color_event, "%s:", event.name.c_str());
                ImGuiMCP::SameLine();
                ImGuiMCP::TextWrapped("%s", event.about.c_str());
            }

            if (settings::missives_calendar()) {
                for (const auto& deadline : missives::deadlines_on_day(index)) {
                    empty = false;
                    std::string       who = deadline.recipient.empty() ? "" : " to " + deadline.recipient;
                    if (!deadline.place.empty()) {
                        who += " (" + deadline.place + ")";
                    }
                    ImGuiMCP::TextColored(color_deadline, "last day, deliver by midnight: %s%s", deadline.quest.c_str(), who.c_str());
                }
            }

            for (const auto& note : notes::on_day(index)) {
                empty = false;
                ImGuiMCP::PushID(static_cast<int>(note.id));
                if (ImGuiMCP::SmallButton("x")) {
                    notes::remove(note.id);
                }
                ImGuiMCP::SetItemTooltip("delete");
                ImGuiMCP::SameLine();
                if (note.kind == notes::Kind::kNote) {
                    ImGuiMCP::TextColored(kind_color(note.kind), "%s", "note:");
                } else {
                    const std::string clock = date::format_clock(note.minute);
                    ImGuiMCP::TextColored(kind_color(note.kind), "%s %s%s", notes::kind_name(note.kind), clock.c_str(),
                        note.fired ? " (done)" : "");
                }
                ImGuiMCP::SameLine();
                ImGuiMCP::TextWrapped("%s", note.text.c_str());
                ImGuiMCP::PopID();
            }
            if (empty) {
                ImGuiMCP::TextDisabled("%s", "nothing on this day.");
            }

            // new note. reminders and alarms only on today or later.
            ImGuiMCP::Spacing();
            ImGuiMCP::SetNextItemWidth(300.0f);
            ImGuiMCP::InputText("##text", ui.note_text, sizeof(ui.note_text));
            ImGuiMCP::SameLine();
            ImGuiMCP::SetNextItemWidth(110.0f);
            if (past) {
                ui.note_kind = 0;
            }
            ImGuiMCP::BeginDisabled(past);
            ImGuiMCP::Combo("##kind", &ui.note_kind, "note\0reminder\0alarm\0");
            ImGuiMCP::EndDisabled();
            ImGuiMCP::SetItemTooltip("note: just text.\nreminder: a message at that time.\nalarm: a message, and it pauses waiting or sleeping at that time.");

            bool time_ok = true;
            int  minute = -1;
            if (ui.note_kind != 0) {
                ImGuiMCP::SameLine();
                minute = time_boxes("note", ui.note_hh, ui.note_mm);
                time_ok = date::to_minutes(ui.selected, minute) > date::now_minutes();
            }
            ImGuiMCP::SameLine();
            ImGuiMCP::BeginDisabled(ui.note_text[0] == '\0' || !time_ok);
            if (ImGuiMCP::Button("add")) {
                notes::add(index, minute, static_cast<notes::Kind>(ui.note_kind), ui.note_text);
                ui.note_text[0] = '\0';
            }
            ImGuiMCP::EndDisabled();
            if (!time_ok) {
                ImGuiMCP::TextColored(color_deadline, "%s", "that time has passed.");
            }
        }

        // ---------- window ----------

        void reset_ui(const date::Now& a_now)
        {
            auto& ui = g_ui;
            ui.view_year = a_now.date.year;
            ui.view_month = a_now.date.month;
            ui.selected = a_now.date;
            int next_hour = static_cast<int>(a_now.hour) + 1;
            if (next_hour >= 24) {  // past 23:00: start on tomorrow
                next_hour = 0;
                ui.selected = date::from_index(date::to_index(a_now.date) + 1);
                ui.view_year = ui.selected.year;
                ui.view_month = ui.selected.month;
            }
            write_box(ui.hh, next_hour);
            write_box(ui.mm, 0);
            write_box(ui.note_hh, next_hour);
            write_box(ui.note_mm, 0);
            ui.note_text[0] = '\0';
            ui.note_kind = 0;
            ui.confirm_long = false;
            ui.confirmed_target = 0.0;
            ui.frames_open = 0;
        }

        // window position: pinned = always in the middle of the screen. unpinned = free to drag
        // (starts in the middle). the first frames re-center because the size is only known
        // after the window was drawn once.
        void place_window()
        {
            auto*        viewport = ImGuiMCP::GetMainViewport();
            const ImVec2 center = add(viewport->Pos, { viewport->Size.x * 0.5f, viewport->Size.y * 0.5f });
            if (settings::window_pinned() || g_ui.frames_open < 3) {
                ImGuiMCP::SetNextWindowPos(center, ImGuiMCP::ImGuiCond_Always, { 0.5f, 0.5f });
            }
            ++g_ui.frames_open;
        }

        // the pin, top right: locks / unlocks dragging the window.
        void draw_pin()
        {
            const bool pinned = settings::window_pinned();
            ImGuiMCP::SameLine();
            // right edge of the content (not of the window), so the window never grows to fit the pin.
            if (g_ui.content_right > 60.0f) {
                ImGuiMCP::SetCursorPosX(g_ui.content_right - 2.0f * ImGuiMCP::GetFrameHeight() - 8.0f);
            }
            const auto& colors = ImGuiMCP::GetStyle()->Colors;
            const bool  clicked = icon_button("##pin", 0xf08d,  // thumbtack
                 pinned ? colors[ImGuiMCP::ImGuiCol_Text] : colors[ImGuiMCP::ImGuiCol_TextDisabled]);
            ImGuiMCP::SetItemTooltip(pinned ? "locked in the middle. click to drag the window freely." : "free to drag. click to lock it in the middle.");
            if (clicked) {
                settings::set_window_pinned(!pinned);
                settings::save();
            }
        }

        void __stdcall render()
        {
            date::Now now;
            if (!date::read_now(now)) {
                return;
            }
            if (g_reset_ui.exchange(false)) {
                reset_ui(now);
            }
            const double now_minutes = date::now_minutes();
            const auto   state = waiter::state();
            const bool   sleeping = g_sleeping.load();

            if (state == waiter::State::kFinished) {
                close();
                return;
            }

            place_window();
            int flags = ImGuiMCP::ImGuiWindowFlags_NoTitleBar | ImGuiMCP::ImGuiWindowFlags_NoCollapse |
                        ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize | ImGuiMCP::ImGuiWindowFlags_NoSavedSettings;
            if (settings::window_pinned()) {
                flags |= ImGuiMCP::ImGuiWindowFlags_NoMove;
            }
            ImGuiMCP::SetNextWindowBgAlpha(window_alpha);
            ImGuiMCP::Begin("calendar##cwm", nullptr, flags);

            const std::string today = date::format_date(now.date, now);
            const std::string clock = date::format_clock(static_cast<int>(now.hour * 60.0));

            if (state == waiter::State::kRunning) {
                // waiting: the clock moving, everything centered in a fixed width.
                waiter::frame();
                constexpr float width = 320.0f;
                constexpr float radius = 90.0f;
                const float     left_x = ImGuiMCP::GetCursorPosX();
                auto            centered = [&](const std::string& a_text, const ImVec4* a_color = nullptr) {
                    ImGuiMCP::SetCursorPosX(left_x + (std::max)(0.0f, (width - ImGuiMCP::CalcTextSize(a_text.c_str()).x) * 0.5f));
                    if (a_color) {
                        ImGuiMCP::TextColored(*a_color, "%s", a_text.c_str());
                    } else {
                        ImGuiMCP::Text("%s", a_text.c_str());
                    }
                };
                ImGuiMCP::Dummy({ width, 0.0f });
                centered(sleeping ? "sleeping..." : "waiting...");
                centered(std::format("{}, {}", today, clock));
                ImGuiMCP::Spacing();
                ImGuiMCP::SetCursorPosX(left_x + (width - radius * 2.0f) * 0.5f);
                draw_clock(radius, static_cast<int>(now.hour * 60.0), minute_of(waiter::target()));
                ImGuiMCP::Spacing();
                centered(date::format_span(waiter::target() - now_minutes) + " left");
                ImGuiMCP::Spacing();
                ImGuiMCP::SetCursorPosX(left_x + (width - 110.0f) * 0.5f);
                // the button, or esc / T (the wait key) / gamepad B, stops the wait.
                const bool key = ImGuiMCP::IsKeyPressed(ImGuiMCP::ImGuiKey_Escape, false) ||
                                 ImGuiMCP::IsKeyPressed(ImGuiMCP::ImGuiKey_T, false) ||
                                 ImGuiMCP::IsKeyPressed(ImGuiMCP::ImGuiKey_GamepadFaceRight, false);
                if (ImGuiMCP::Button("cancel", { 110.0f, 0.0f }) || key) {
                    waiter::cancel();
                }
                ImGuiMCP::SetItemTooltip("stop here (or press esc / T). the time already passed stays passed.");
                ImGuiMCP::End();
                return;
            }

            // title row: today and the pin
            ImGuiMCP::Text("%s, %s", today.c_str(), clock.c_str());
            draw_pin();
            draw_info();

            if (state == waiter::State::kStoppedByAlarm) {
                const std::string text = waiter::alarm_text();
                ImGuiMCP::TextColored(color_alarm, "%s paused by an alarm: %s", sleeping ? "sleep" : "wait", text.c_str());
                if (ImGuiMCP::Button(sleeping ? "keep sleeping" : "keep waiting")) {
                    waiter::resume();
                }
                ImGuiMCP::SameLine();
                if (ImGuiMCP::Button("stop here")) {
                    waiter::reset();
                }
            }
            ImGuiMCP::Separator();

            // calendar on the left, clock and wait on the right
            ImGuiMCP::BeginGroup();
            draw_calendar(now);
            if (!moons::moon_mod_loaded()) {
                ImGuiMCP::TextColored(color_deadline, "%s", "moon mod is not installed: moon phases are hidden.");
            }
            ImGuiMCP::EndGroup();
            ImGuiMCP::SameLine(0.0f, 24.0f);
            ImGuiMCP::BeginGroup();
            const float column_x = ImGuiMCP::GetCursorPosX();
            ImGuiMCP::Dummy({ right_w, 0.0f });  // keeps the column at least this wide
            ImGuiMCP::PushItemWidth(right_w);
            const double target = draw_wait(now, now_minutes);
            ImGuiMCP::PopItemWidth();
            ImGuiMCP::Spacing();
            // the clock in the middle of its column
            ImGuiMCP::SetCursorPosX(column_x + (right_w - clock_r * 2.0f) * 0.5f);
            draw_clock(clock_r, static_cast<int>(now.hour * 60.0), target > 0.0 ? minute_of(target) : -1);
            ImGuiMCP::Spacing();
            ImGuiMCP::BeginDisabled(target <= 0.0 || state == waiter::State::kStoppedByAlarm);
            ImGuiMCP::SetCursorPosX(column_x + (right_w - 228.0f) * 0.5f);
            if (ImGuiMCP::Button(sleeping ? "sleep" : "wait", { 110.0f, 0.0f })) {
                waiter::begin(target, sleeping);
            }
            ImGuiMCP::EndDisabled();
            ImGuiMCP::SameLine();
            const bool close_clicked = ImGuiMCP::Button("close", { 110.0f, 0.0f });
            ImGuiMCP::EndGroup();
            g_ui.content_right = ImGuiMCP::GetItemRectMax().x - ImGuiMCP::GetWindowPos().x;

            draw_day_panel(now);

            const bool escape = ImGuiMCP::IsKeyPressed(ImGuiMCP::ImGuiKey_Escape, false);
            ImGuiMCP::End();
            if (close_clicked || escape) {
                close();
            }
        }

        // runs every frame: reminders / alarms during normal play, and the missives box on the map.
        void __stdcall hud()
        {
            if (!g_game_loaded) {
                return;
            }
            if (waiter::state() == waiter::State::kIdle) {
                notes::check_due(date::now_minutes());
                notes::take_fired_alarms();  // not waiting: the message is enough
            }

            if (!settings::missives_map_box()) {
                return;
            }
            auto* ui = RE::UI::GetSingleton();
            if (!ui || !ui->IsMenuOpen(RE::MapMenu::MENU_NAME)) {
                return;
            }
            const auto deadlines = missives::deadlines();
            if (deadlines.empty()) {
                return;
            }
            date::Now now;
            if (!date::read_now(now)) {
                return;
            }
            const double now_minutes = date::now_minutes();

            auto* viewport = ImGuiMCP::GetMainViewport();
            ImGuiMCP::SetNextWindowPos(add(viewport->Pos, { viewport->Size.x - 30.0f, 90.0f }), ImGuiMCP::ImGuiCond_Always, { 1.0f, 0.0f });
            ImGuiMCP::SetNextWindowBgAlpha(map_box_alpha);
            const int flags = ImGuiMCP::ImGuiWindowFlags_NoDecoration | ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize |
                              ImGuiMCP::ImGuiWindowFlags_NoSavedSettings | ImGuiMCP::ImGuiWindowFlags_NoFocusOnAppearing |
                              ImGuiMCP::ImGuiWindowFlags_NoNav | ImGuiMCP::ImGuiWindowFlags_NoInputs;
            if (ImGuiMCP::Begin("##cwm_map", nullptr, flags)) {
                ImGuiMCP::TextColored(color_deadline, "%s", "missives deadlines");
                for (const auto& deadline : deadlines) {
                    ImGuiMCP::Separator();
                    ImGuiMCP::Text("%s", deadline.quest.c_str());
                    if (!deadline.recipient.empty()) {
                        const std::string where = deadline.place.empty() ? deadline.recipient : deadline.recipient + ", " + deadline.place;
                        ImGuiMCP::TextDisabled("%s", where.c_str());
                    }
                    const auto        day = date::from_index(deadline.last_day());
                    const std::string when = date::format_date(day, now);
                    if (deadline.time > now_minutes) {
                        const std::string left = date::format_span(deadline.time - now_minutes);
                        ImGuiMCP::Text("%s left (%s)", left.c_str(), when.c_str());
                    } else {
                        ImGuiMCP::TextColored(color_deadline, "%s", "late!");
                    }
                }
            }
            ImGuiMCP::End();
        }
    }

    bool init()
    {
        // checks whether the framework is loaded in memory (IsInstalled() looks for the file
        // through a relative path and can be wrong under mo2).
        if (!GetMenuFrameworkModule()) {
            SKSE::log::warn("skse menu framework is not loaded. the vanilla wait menu stays.");
            return false;
        }
        g_window = SKSEMenuFramework::AddWindow(render, true);
        g_hud = SKSEMenuFramework::AddHudElement(hud);
        return g_window != nullptr;
    }

    bool available() { return g_window != nullptr; }

    void open(bool a_sleeping)
    {
        if (!g_window) {
            return;
        }
        // everything is read again from its file each time the calendar opens.
        notes::load_file();
        events::load();
        if (settings::missives_calendar() || settings::missives_map_box()) {
            missives::refresh();
        }
        g_sleeping = a_sleeping;
        g_reset_ui = true;
        waiter::reset();
        g_window->IsOpen = true;
    }

    void close()
    {
        if (!g_window) {
            return;
        }
        g_window->IsOpen = false;
        waiter::reset();
        // the vanilla menu stays open (hidden) under the calendar: close it too.
        SKSE::GetTaskInterface()->AddTask([]() {
            auto* ui = RE::UI::GetSingleton();
            if (ui && ui->IsMenuOpen(RE::SleepWaitMenu::MENU_NAME)) {
                RE::UIMessageQueue::GetSingleton()->AddMessage(RE::SleepWaitMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide, nullptr);
            }
        });
    }

    bool is_open() { return g_window && g_window->IsOpen.load(); }

    void set_game_loaded(bool a_loaded) { g_game_loaded = a_loaded; }
}
