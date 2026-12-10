#pragma once

// the clean poison hotkey: listens to the keyboard during gameplay, and captures a new key
// when the menu asks for one.

namespace infinitepoison::hotkey
{
    // starts listening to the keyboard. call on kInputLoaded.
    void register_listener();

    // which bind the menu is waiting a key for.
    enum class capture_target
    {
        none,
        clear_key,
        modifier_key,
    };

    // the next key pressed is saved into a_target (esc cancels).
    void start_capture(capture_target a_target);
    void cancel_capture();
    capture_target get_capture();

    // input seen while the skse menu framework menu is open. returns true when the key was
    // used for a capture, so the menu does not also react to it.
    bool on_menu_input(RE::InputEvent* a_event);

    // message from the last capture ("that key is already the modifier."), or empty.
    std::string last_capture_message();

    // readable name of a directx scan code ("left ctrl", "up arrow", "empty" for 0).
    std::string key_name(std::uint32_t a_key);
}
