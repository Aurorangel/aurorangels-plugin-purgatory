#pragma once

// settings page in skse menu framework.

namespace cwm::menu
{
    // registers the page. call on kPostLoad (every skse plugin is loaded by then).
    void register_menu();
}
