#include "pch.h"

#include "hotkey.h"
#include "poison.h"
#include "settings.h"

namespace infinitepoison::hotkey
{
    namespace
    {
        constexpr std::uint32_t escape_key = 1;

        // which keyboard keys are held right now, by scan code. updated by every key event,
        // so the modifier check does not depend on the order of events.
        std::array<std::atomic_bool, 256> g_held{};

        std::atomic<capture_target> g_capture{ capture_target::none };

        std::mutex  g_message_lock;
        std::string g_capture_message;

        void set_capture_message(std::string a_text)
        {
            std::scoped_lock lock{ g_message_lock };
            g_capture_message = std::move(a_text);
        }

        // calls a_fn(scan code, button) for each keyboard key event in the list.
        template <class F>
        void for_each_key(RE::InputEvent* a_event, F&& a_fn)
        {
            for (auto* event = a_event; event; event = event->next) {
                if (event->GetEventType() != RE::INPUT_EVENT_TYPE::kButton || event->GetDevice() != RE::INPUT_DEVICE::kKeyboard) {
                    continue;
                }
                auto* button = event->AsButtonEvent();
                if (!button) {
                    continue;
                }
                const auto key = button->GetIDCode();
                if (key < g_held.size()) {
                    g_held[key] = button->IsPressed();
                }
                a_fn(key, *button);
            }
        }

        // saves a captured key into the bind the menu asked for.
        void finish_capture(std::uint32_t a_key)
        {
            const auto target = g_capture.exchange(capture_target::none);
            if (target == capture_target::none) {
                return;
            }
            if (a_key == escape_key) {
                set_capture_message("");
                return;  // esc only cancels
            }

            // the hotkey and the modifier must be different keys.
            if (target == capture_target::clear_key) {
                if (a_key == settings::get_modifier_key()) {
                    set_capture_message(std::format("{} is already the modifier.", key_name(a_key)));
                    return;
                }
                settings::set_clear_key(a_key);
            } else {
                if (a_key == settings::get_clear_key()) {
                    set_capture_message(std::format("{} is already the hotkey.", key_name(a_key)));
                    return;
                }
                settings::set_modifier_key(a_key);
            }
            set_capture_message("");
            settings::save();  // auto save
        }

        // keyboard during gameplay.
        class input_sink final : public RE::BSTEventSink<RE::InputEvent*>
        {
        public:
            static input_sink* get()
            {
                static input_sink singleton;
                return std::addressof(singleton);
            }

            RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_events, RE::BSTEventSource<RE::InputEvent*>*) override
            {
                if (!a_events) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                const auto clear_key = settings::get_clear_key();
                const auto modifier_key = settings::get_modifier_key();
                bool       clear_pressed = false;

                for_each_key(*a_events, [&](std::uint32_t a_key, const RE::ButtonEvent& a_button) {
                    if (clear_key != 0 && a_key == clear_key && a_button.IsDown()) {
                        clear_pressed = true;
                    }
                });

                if (!clear_pressed || g_capture != capture_target::none) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (modifier_key != 0 && !(modifier_key < g_held.size() && g_held[modifier_key])) {
                    return RE::BSEventNotifyControl::kContinue;
                }

                // not while the game is paused (console, menus), so typing never cleans the poison.
                auto* ui = RE::UI::GetSingleton();
                if (ui && !ui->GameIsPaused()) {
                    poison::request_clean();
                }
                return RE::BSEventNotifyControl::kContinue;
            }

        private:
            input_sink() = default;
        };
    }

    void register_listener()
    {
        if (auto* input = RE::BSInputDeviceManager::GetSingleton()) {
            input->AddEventSink(input_sink::get());
            SKSE::log::info("hotkey listener registered.");
        } else {
            SKSE::log::error("input manager not found: the hotkey will not work.");
        }
    }

    void start_capture(capture_target a_target)
    {
        set_capture_message("");
        g_capture = a_target;
    }

    void cancel_capture()
    {
        g_capture = capture_target::none;
    }

    capture_target get_capture()
    {
        return g_capture.load();
    }

    bool on_menu_input(RE::InputEvent* a_event)
    {
        bool used = false;
        for_each_key(a_event, [&](std::uint32_t a_key, const RE::ButtonEvent& a_button) {
            if (g_capture != capture_target::none && a_button.IsDown()) {
                finish_capture(a_key);
                used = true;
            }
        });
        return used;
    }

    std::string last_capture_message()
    {
        std::scoped_lock lock{ g_message_lock };
        return g_capture_message;
    }

    std::string key_name(std::uint32_t a_key)
    {
        // names of the directx scan codes. keys not listed show their number.
        switch (a_key) {
        case 0: return "empty";
        case 1: return "esc";
        case 2: return "1";
        case 3: return "2";
        case 4: return "3";
        case 5: return "4";
        case 6: return "5";
        case 7: return "6";
        case 8: return "7";
        case 9: return "8";
        case 10: return "9";
        case 11: return "0";
        case 12: return "minus";
        case 13: return "equals";
        case 14: return "backspace";
        case 15: return "tab";
        case 16: return "q";
        case 17: return "w";
        case 18: return "e";
        case 19: return "r";
        case 20: return "t";
        case 21: return "y";
        case 22: return "u";
        case 23: return "i";
        case 24: return "o";
        case 25: return "p";
        case 26: return "left bracket";
        case 27: return "right bracket";
        case 28: return "enter";
        case 29: return "left ctrl";
        case 30: return "a";
        case 31: return "s";
        case 32: return "d";
        case 33: return "f";
        case 34: return "g";
        case 35: return "h";
        case 36: return "j";
        case 37: return "k";
        case 38: return "l";
        case 39: return "semicolon";
        case 40: return "apostrophe";
        case 41: return "tilde";
        case 42: return "left shift";
        case 43: return "backslash";
        case 44: return "z";
        case 45: return "x";
        case 46: return "c";
        case 47: return "v";
        case 48: return "b";
        case 49: return "n";
        case 50: return "m";
        case 51: return "comma";
        case 52: return "period";
        case 53: return "slash";
        case 54: return "right shift";
        case 55: return "numpad *";
        case 56: return "left alt";
        case 57: return "space";
        case 58: return "caps lock";
        case 59: return "f1";
        case 60: return "f2";
        case 61: return "f3";
        case 62: return "f4";
        case 63: return "f5";
        case 64: return "f6";
        case 65: return "f7";
        case 66: return "f8";
        case 67: return "f9";
        case 68: return "f10";
        case 69: return "num lock";
        case 70: return "scroll lock";
        case 71: return "numpad 7";
        case 72: return "numpad 8";
        case 73: return "numpad 9";
        case 74: return "numpad -";
        case 75: return "numpad 4";
        case 76: return "numpad 5";
        case 77: return "numpad 6";
        case 78: return "numpad +";
        case 79: return "numpad 1";
        case 80: return "numpad 2";
        case 81: return "numpad 3";
        case 82: return "numpad 0";
        case 83: return "numpad .";
        case 87: return "f11";
        case 88: return "f12";
        case 156: return "numpad enter";
        case 157: return "right ctrl";
        case 181: return "numpad /";
        case 183: return "print screen";
        case 184: return "right alt";
        case 197: return "pause";
        case 199: return "home";
        case 200: return "up arrow";
        case 201: return "page up";
        case 203: return "left arrow";
        case 205: return "right arrow";
        case 207: return "end";
        case 208: return "down arrow";
        case 209: return "page down";
        case 210: return "insert";
        case 211: return "delete";
        default: return std::format("key {}", a_key);
        }
    }
}
