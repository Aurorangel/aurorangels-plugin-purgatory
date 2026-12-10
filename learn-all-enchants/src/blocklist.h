#pragma once

// optional blocklist: Data/SKSE/Plugins/learnallenchants_blocklist.txt
//
// one rule per line, "#" starts a comment:
//   plugin: SomeMod.esp              -> skip every enchantment from this plugin
//   name: shock                      -> skip enchantments whose name contains this text
//   exclude: SomeMod.esp|00123456    -> skip one enchantment (plugin + local form id, hex)
//
// built-in name rules (always on): "fx", "not user facing", "wings".

namespace learnallenchants::blocklist
{
    // re-reads the file. called on every scan, so edits apply without restarting the game.
    void load();

    // true if the enchantment matches a plugin or single-form rule.
    // a_lower_file: lowercase plugin name. a_local_id: form id without the load order index.
    bool blocks_form(const std::string& a_lower_file, std::uint32_t a_local_id);

    // true if the lowercase name contains one of the name rules.
    bool blocks_name(const std::string& a_lower_name);
}
