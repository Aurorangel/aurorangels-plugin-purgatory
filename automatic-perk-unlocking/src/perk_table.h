#pragma once

// perk table of automatic perk unlocking.
// copied from the APU_ManagerScript properties inside "APU_Automatic Perk Unlocking.esp"
// (original mod by Xander9009). same order as the original.
// each line: the perk's form id in Skyrim.esm and the skill level that unlocks it.

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

namespace apu
{
    // a perk and the minimum skill level needed to get it.
    struct perk_entry
    {
        RE::FormID    form_id;
        std::int32_t  level;
    };

    // a skill tree: name (same as in the original mcm, in lowercase), actor value and perk list.
    struct skill_tree
    {
        std::string_view           name;
        RE::ActorValue             actor_value;
        std::span<const perk_entry> perks;
    };

    namespace tables
    {
        inline constexpr std::array<perk_entry, 15> alchemy{ {
            { 0x000be127, 0 },
            { 0x000c07ca, 20 },
            { 0x000c07cb, 40 },
            { 0x000c07cc, 60 },
            { 0x000c07cd, 80 },
            { 0x00058215, 20 },
            { 0x00058216, 30 },
            { 0x00058217, 30 },
            { 0x00058218, 50 },
            { 0x00105f2a, 70 },
            { 0x00105f2b, 90 },
            { 0x00105f2f, 60 },
            { 0x00105f2e, 70 },
            { 0x00105f2c, 80 },
            { 0x0005821d, 100 },
        } };

        inline constexpr std::array<perk_entry, 14> alteration{ {
            { 0x000f2ca6, 0 },
            { 0x000153cd, 20 },
            { 0x000c44b7, 25 },
            { 0x00053128, 30 },
            { 0x00053129, 50 },
            { 0x0005312a, 70 },
            { 0x000d7999, 30 },
            { 0x000d799a, 50 },
            { 0x000d799b, 70 },
            { 0x000c44b8, 50 },
            { 0x000581fc, 70 },
            { 0x000c44b9, 75 },
            { 0x000c44ba, 100 },
            { 0x000581f7, 100 },
        } };

        inline constexpr std::array<perk_entry, 13> block{ {
            { 0x000bccae, 0 },
            { 0x00079355, 20 },
            { 0x00079356, 40 },
            { 0x00079357, 60 },
            { 0x00079358, 80 },
            { 0x00058f67, 30 },
            { 0x000d8c33, 30 },
            { 0x00058f68, 30 },
            { 0x0005f594, 50 },
            { 0x00058f69, 50 },
            { 0x00058f66, 70 },
            { 0x00106253, 70 },
            { 0x00058f6a, 100 },
        } };

        inline constexpr std::array<perk_entry, 16> conjuration{ {
            { 0x000f2ca7, 0 },
            { 0x000640b3, 20 },
            { 0x000153ce, 20 },
            { 0x000c44bb, 25 },
            { 0x00105f30, 30 },
            { 0x00105f31, 70 },
            { 0x000d799e, 30 },
            { 0x000581dd, 40 },
            { 0x000cb419, 40 },
            { 0x000c44bc, 50 },
            { 0x000d799c, 50 },
            { 0x000c44bd, 75 },
            { 0x000581de, 70 },
            { 0x000cb41a, 80 },
            { 0x000c44be, 100 },
            { 0x000d5f1c, 100 },
        } };

        inline constexpr std::array<perk_entry, 17> destruction{ {
            { 0x000f2ca8, 0 },
            { 0x000153cf, 20 },
            { 0x000c44bf, 25 },
            { 0x00058200, 30 },
            { 0x0010fcfa, 60 },
            { 0x000581ea, 30 },
            { 0x0010fcf9, 60 },
            { 0x000581e7, 30 },
            { 0x0010fcf8, 60 },
            { 0x000153d2, 40 },
            { 0x00105f32, 40 },
            { 0x000c44c0, 50 },
            { 0x000f392e, 50 },
            { 0x000f3933, 60 },
            { 0x000f3f0e, 70 },
            { 0x000c44c1, 75 },
            { 0x000c44c2, 100 },
        } };

        inline constexpr std::array<perk_entry, 13> enchanting{ {
            { 0x000bee97, 0 },
            { 0x000c367c, 20 },
            { 0x000c367d, 40 },
            { 0x000c367e, 60 },
            { 0x000c367f, 80 },
            { 0x00058f7c, 20 },
            { 0x00058f7e, 50 },
            { 0x00058f80, 30 },
            { 0x00058f7d, 70 },
            { 0x00058f81, 40 },
            { 0x00108a44, 40 },
            { 0x00058f82, 50 },
            { 0x00058f7f, 100 },
        } };

        inline constexpr std::array<perk_entry, 12> heavy_armor{ {
            { 0x000bcd2a, 0 },
            { 0x0007935e, 20 },
            { 0x00079361, 40 },
            { 0x00079362, 60 },
            { 0x00079374, 80 },
            { 0x00058f6f, 30 },
            { 0x00058f6e, 30 },
            { 0x00058f6c, 50 },
            { 0x000bcd2b, 50 },
            { 0x00107832, 70 },
            { 0x00058f6d, 70 },
            { 0x00105f33, 100 },
        } };

        inline constexpr std::array<perk_entry, 13> illusion{ {
            { 0x000f2ca9, 0 },
            { 0x000153d0, 20 },
            { 0x000581e1, 20 },
            { 0x000c44c3, 25 },
            { 0x00059b77, 30 },
            { 0x000581e2, 40 },
            { 0x000c44c4, 50 },
            { 0x00059b78, 50 },
            { 0x000581fd, 50 },
            { 0x000c44b5, 70 },
            { 0x000c44c5, 75 },
            { 0x00059b76, 90 },
            { 0x000c44c6, 100 },
        } };

        inline constexpr std::array<perk_entry, 10> light_armor{ {
            { 0x000be123, 0 },
            { 0x00079376, 20 },
            { 0x00079389, 40 },
            { 0x00079391, 60 },
            { 0x00079392, 80 },
            { 0x00051b1b, 30 },
            { 0x00051b1c, 50 },
            { 0x00105f22, 60 },
            { 0x00051b17, 70 },
            { 0x00107831, 100 },
        } };

        inline constexpr std::array<perk_entry, 11> lockpicking{ {
            { 0x000f392a, 0 },
            { 0x00106259, 25 },
            { 0x000be125, 40 },
            { 0x00107830, 50 },
            { 0x000c3680, 50 },
            { 0x0005820a, 60 },
            { 0x00105f26, 70 },
            { 0x000c3681, 75 },
            { 0x00058208, 80 },
            { 0x00058209, 100 },
            { 0x000c3682, 100 },
        } };

        inline constexpr std::array<perk_entry, 16> marksman{ {
            { 0x000babed, 0 },
            { 0x0007934a, 20 },
            { 0x0007934b, 40 },
            { 0x0007934d, 60 },
            { 0x00079354, 80 },
            { 0x00058f61, 30 },
            { 0x00105f1c, 30 },
            { 0x00105f1e, 60 },
            { 0x00105f1f, 90 },
            { 0x00103ada, 40 },
            { 0x00103adb, 60 },
            { 0x00058f62, 50 },
            { 0x00051b12, 50 },
            { 0x00058f63, 60 },
            { 0x00105f19, 70 },
            { 0x00058f64, 100 },
        } };

        inline constexpr std::array<perk_entry, 21> one_handed{ {
            { 0x000babe4, 0 },
            { 0x00079343, 20 },
            { 0x00079342, 40 },
            { 0x00079344, 60 },
            { 0x00079345, 80 },
            { 0x00106256, 30 },
            { 0x00106257, 50 },
            { 0x00052d50, 20 },
            { 0x0005f56f, 30 },
            { 0x000c1e90, 60 },
            { 0x000c1e91, 90 },
            { 0x0005f592, 30 },
            { 0x000c1e92, 60 },
            { 0x000c1e93, 90 },
            { 0x0003fffa, 30 },
            { 0x000c3678, 60 },
            { 0x000c3679, 90 },
            { 0x000cb406, 50 },
            { 0x0003af81, 50 },
            { 0x00106258, 70 },
            { 0x0003afa6, 100 },
        } };

        inline constexpr std::array<perk_entry, 12> pickpocket{ {
            { 0x000be124, 0 },
            { 0x00018e6a, 20 },
            { 0x00018e6b, 40 },
            { 0x00018e6c, 60 },
            { 0x00018e6d, 80 },
            { 0x00058202, 30 },
            { 0x00058204, 40 },
            { 0x00105f28, 40 },
            { 0x00096590, 50 },
            { 0x000d79a0, 60 },
            { 0x00058201, 70 },
            { 0x00058205, 100 },
        } };

        inline constexpr std::array<perk_entry, 13> restoration{ {
            { 0x000f2caa, 0 },
            { 0x000153d1, 20 },
            { 0x000581f8, 20 },
            { 0x000c44c7, 25 },
            { 0x000581f4, 30 },
            { 0x000581f5, 50 },
            { 0x000581f9, 40 },
            { 0x000c44c8, 50 },
            { 0x00068bcc, 60 },
            { 0x000581e4, 70 },
            { 0x000a3f64, 90 },
            { 0x000c44c9, 75 },
            { 0x000c44ca, 100 },
        } };

        inline constexpr std::array<perk_entry, 10> smithing{ {
            { 0x000cb40d, 0 },
            { 0x000cb40e, 30 },
            { 0x000cb40f, 30 },
            { 0x000cb410, 50 },
            { 0x0005218e, 60 },
            { 0x000cb412, 80 },
            { 0x000cb414, 50 },
            { 0x000cb413, 90 },
            { 0x00052190, 100 },
            { 0x000cb411, 70 },
        } };

        inline constexpr std::array<perk_entry, 13> sneak{ {
            { 0x000be126, 0 },
            { 0x000c07c6, 20 },
            { 0x000c07c7, 40 },
            { 0x000c07c8, 60 },
            { 0x000c07c9, 80 },
            { 0x00058210, 30 },
            { 0x00058213, 30 },
            { 0x001036f0, 40 },
            { 0x0005820c, 40 },
            { 0x00058211, 50 },
            { 0x00105f23, 50 },
            { 0x00105f24, 70 },
            { 0x00058214, 100 },
        } };

        inline constexpr std::array<perk_entry, 13> speechcraft{ {
            { 0x000be128, 0 },
            { 0x000c07ce, 20 },
            { 0x000c07cf, 40 },
            { 0x000c07d0, 60 },
            { 0x000c07d1, 80 },
            { 0x00058f72, 30 },
            { 0x00058f75, 30 },
            { 0x001090a2, 50 },
            { 0x00058f7a, 50 },
            { 0x00105f29, 70 },
            { 0x00058f7b, 70 },
            { 0x00058f79, 90 },
            { 0x001090a5, 100 },
        } };

        inline constexpr std::array<perk_entry, 19> two_handed{ {
            { 0x000babe8, 0 },
            { 0x00079346, 20 },
            { 0x00079347, 40 },
            { 0x00079348, 60 },
            { 0x00079349, 80 },
            { 0x0003af84, 30 },
            { 0x000c1e96, 60 },
            { 0x000c1e97, 90 },
            { 0x00052d51, 20 },
            { 0x0003af83, 30 },
            { 0x000c1e94, 60 },
            { 0x000c1e95, 90 },
            { 0x000c5c05, 30 },
            { 0x000c5c06, 60 },
            { 0x000c5c07, 90 },
            { 0x00052d52, 50 },
            { 0x000cb407, 50 },
            { 0x0003af9e, 70 },
            { 0x0003afa7, 100 },
        } };

    }

    // the 18 trees, in the same order the original script processed them.
    inline constexpr std::array<skill_tree, 18> skill_trees{ {
        { "alchemy"sv, RE::ActorValue::kAlchemy, tables::alchemy },
        { "alteration"sv, RE::ActorValue::kAlteration, tables::alteration },
        { "block"sv, RE::ActorValue::kBlock, tables::block },
        { "conjuration"sv, RE::ActorValue::kConjuration, tables::conjuration },
        { "destruction"sv, RE::ActorValue::kDestruction, tables::destruction },
        { "enchanting"sv, RE::ActorValue::kEnchanting, tables::enchanting },
        { "heavyarmor"sv, RE::ActorValue::kHeavyArmor, tables::heavy_armor },
        { "illusion"sv, RE::ActorValue::kIllusion, tables::illusion },
        { "lightarmor"sv, RE::ActorValue::kLightArmor, tables::light_armor },
        { "lockpicking"sv, RE::ActorValue::kLockpicking, tables::lockpicking },
        { "marksman"sv, RE::ActorValue::kArchery, tables::marksman },
        { "onehanded"sv, RE::ActorValue::kOneHanded, tables::one_handed },
        { "pickpocket"sv, RE::ActorValue::kPickpocket, tables::pickpocket },
        { "restoration"sv, RE::ActorValue::kRestoration, tables::restoration },
        { "smithing"sv, RE::ActorValue::kSmithing, tables::smithing },
        { "sneak"sv, RE::ActorValue::kSneak, tables::sneak },
        { "speechcraft"sv, RE::ActorValue::kSpeech, tables::speechcraft },
        { "twohanded"sv, RE::ActorValue::kTwoHanded, tables::two_handed },
    } };
}
