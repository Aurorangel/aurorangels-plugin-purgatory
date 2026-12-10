#pragma once

// settings menu in skse menu framework (replaces the old mcm).

namespace apu::menu
{
    // registers the menu. call on kPostLoad (every skse plugin is loaded by then).
    void register_menu();
}
