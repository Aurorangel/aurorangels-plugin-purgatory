#include "pch.h"

#include "predict.h"
#include "settings.h"
#include "sky.h"

#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace es::sky
{
    namespace
    {
        constexpr double pi = 3.14159265358979323846;

        bool g_moon_mod = false;
        bool g_cs = false;

        std::mutex g_live_mutex;
        Live       g_live;

        // --- remembering what we wrote, so the dimming never piles up ---
        // the game rewrites some of these values only when they change. if the value we find is the
        // one we wrote, the real (undimmed) value is the one we kept.
        struct Tracked
        {
            float base{ 0.0f };
            float written{ 0.0f };
            bool  has{ false };

            float apply(float a_current, float a_factor)
            {
                if (has && std::abs(a_current - written) < 1e-4f) {
                    a_current = base;
                }
                base = a_current;
                written = a_current * a_factor;
                has = true;
                return written;
            }
        };

        Tracked g_sun_light[3];
        Tracked g_cloud_light[3];
        Tracked g_glare;

        void dim_light(RE::NiDirectionalLight* a_light, Tracked (&a_tracked)[3], float a_factor)
        {
            if (!a_light) {
                return;
            }
            auto& data = a_light->GetLightRuntimeData();
            data.diffuse.red = a_tracked[0].apply(data.diffuse.red, a_factor);
            data.diffuse.green = a_tracked[1].apply(data.diffuse.green, a_factor);
            data.diffuse.blue = a_tracked[2].apply(data.diffuse.blue, a_factor);
        }

        // --- geometry ---
        struct Dir
        {
            double x, y, z;
        };

        bool direction(const RE::NiAVObject* a_object, const RE::NiPoint3& a_origin, Dir& a_dir)
        {
            if (!a_object) {
                return false;
            }
            const auto& p = a_object->world.translate;
            const double x = p.x - a_origin.x;
            const double y = p.y - a_origin.y;
            const double z = p.z - a_origin.z;
            const double length = std::sqrt(x * x + y * y + z * z);
            if (!(length > 1.0)) {
                return false;
            }
            a_dir = { x / length, y / length, z / length };
            return true;
        }

        // the first of the given nodes that has a usable position: some sky setups leave the first one unset.
        bool direction_any(std::initializer_list<const RE::NiAVObject*> a_nodes, const RE::NiPoint3& a_origin, Dir& a_dir)
        {
            for (const auto* node : a_nodes) {
                if (direction(node, a_origin, a_dir)) {
                    return true;
                }
            }
            return false;
        }

        std::string describe_node(const char* a_name, const RE::NiAVObject* a_node, const RE::NiPoint3& a_origin)
        {
            if (!a_node) {
                return std::format("{}: none", a_name);
            }
            const auto& p = a_node->world.translate;
            return std::format("{}: ({:.0f}, {:.0f}, {:.0f}) from the sky centre", a_name, p.x - a_origin.x, p.y - a_origin.y, p.z - a_origin.z);
        }

        // the angle a body has on its circle: 0 = east horizon, 90 = overhead, 180 = west horizon.
        double turn_deg(const Dir& a_dir)
        {
            double a = std::atan2(a_dir.z, a_dir.x) * 180.0 / pi;
            return a < 0.0 ? a + 360.0 : a;
        }

        double angle_between(const Dir& a, const Dir& b)
        {
            const double dot = std::clamp(a.x * b.x + a.y * b.y + a.z * b.z, -1.0, 1.0);
            return std::acos(dot) * 180.0 / pi;
        }

        // apparent radius (degrees) of a sky mesh: its bound radius seen from the camera.
        // returns 0 if the numbers can't be trusted.
        double apparent_radius(const RE::BSTriShape* a_mesh, const RE::NiPoint3& a_origin, double a_disc)
        {
            if (!a_mesh) {
                return 0.0;
            }
            const auto&  c = a_mesh->world.translate;
            const double dx = c.x - a_origin.x;
            const double dy = c.y - a_origin.y;
            const double dz = c.z - a_origin.z;
            const double distance = std::sqrt(dx * dx + dy * dy + dz * dz);
            const double radius = a_mesh->worldBound.radius * a_disc;
            if (!(distance > 1.0) || !(radius > 0.0) || !std::isfinite(radius)) {
                return 0.0;
            }
            return std::atan(radius / distance) * 180.0 / pi;
        }

        // --- drawing order ---
        // the sky draws its children in order, with no depth test: what comes later is drawn on top.
        // we want the sun first, then masser, then secunda (secunda is the closer moon).
        int index_of(RE::NiNode* a_parent, const RE::NiAVObject* a_child)
        {
            if (!a_parent || !a_child) {
                return -1;
            }
            auto& kids = a_parent->GetChildren();
            for (std::uint32_t i = 0; i < kids.size(); ++i) {
                if (kids[i].get() == a_child) {
                    return static_cast<int>(i);
                }
            }
            return -1;
        }

        void swap_children(RE::NiNode* a_parent, int a, int b)
        {
            auto& kids = a_parent->GetChildren();
            std::swap(kids[static_cast<std::uint32_t>(a)], kids[static_cast<std::uint32_t>(b)]);
        }

        bool g_order_logged = false;

        void ensure_order(RE::Sky* a_sky)
        {
            auto* sun_root = a_sky->sun ? a_sky->sun->root.get() : nullptr;
            auto* moons = a_sky->moonsRoot.get();
            auto* sky_root = a_sky->root.get();
            if (!sun_root || !moons || !sky_root) {
                return;
            }

            // 1. the sun before the moons.
            const int sun_index = index_of(sky_root, sun_root);
            const int moons_index = index_of(sky_root, moons);
            if (!g_order_logged) {
                SKSE::log::info("sky root: sun at {}, moons at {} of {} children.", sun_index, moons_index, sky_root->GetChildren().size());
            }
            if (sun_index >= 0 && moons_index >= 0 && moons_index < sun_index) {
                swap_children(sky_root, sun_index, moons_index);
                SKSE::log::info("drawing order: sun moved before the moons.");
            }

            // 2. masser before secunda.
            auto* masser_root = a_sky->masser ? a_sky->masser->root.get() : nullptr;
            auto* secunda_root = a_sky->secunda ? a_sky->secunda->root.get() : nullptr;
            RE::NiNode* parent = nullptr;
            int         masser_index = -1;
            int         secunda_index = -1;
            for (RE::NiNode* candidate : { moons, static_cast<RE::NiNode*>(sky_root) }) {
                masser_index = index_of(candidate, masser_root);
                secunda_index = index_of(candidate, secunda_root);
                if (masser_index >= 0 && secunda_index >= 0) {
                    parent = candidate;
                    break;
                }
            }
            if (!g_order_logged) {
                SKSE::log::info("moons: masser at {}, secunda at {} ({}).", masser_index, secunda_index, parent ? (parent == moons ? "moons root" : "sky root") : "not siblings");
            }
            if (parent && secunda_index < masser_index) {
                swap_children(parent, masser_index, secunda_index);
                SKSE::log::info("drawing order: masser moved before secunda.");
            }
            g_order_logged = true;
        }

        // --- the game's own size settings ---
        // fSunBaseSize (ini, [Weather]) is 425 by default, iMasserSize 90 and iSecundaSize 40. the moons
        // keep theirs in Moon::size. our ini radii are for the defaults, so they follow these.
        void read_size_scale(RE::Sky* a_sky)
        {
            float sun = 1.0f;
            if (auto* ini = RE::INISettingCollection::GetSingleton()) {
                if (auto* setting = ini->GetSetting("fSunBaseSize:Weather"); setting && setting->GetType() == RE::Setting::Type::kFloat && setting->GetFloat() > 0.0f) {
                    sun = setting->GetFloat() / 425.0f;
                }
            }
            const float masser = a_sky->masser->size > 0 ? static_cast<float>(a_sky->masser->size) / 90.0f : 1.0f;
            const float secunda = a_sky->secunda->size > 0 ? static_cast<float>(a_sky->secunda->size) / 40.0f : 1.0f;
            predict::set_size_scale(sun, masser, secunda);
        }

        bool g_radius_logged = false;

        // daylight: the light left is the part of the sun's disc still showing, 1 - (area covered / area of the sun).
        void apply_dim(RE::Sun* a_sun, double a_cover)
        {
            const float factor = settings::get().dim ? static_cast<float>(1.0 - a_cover) : 1.0f;
            dim_light(a_sun->light.get(), g_sun_light, factor);
            dim_light(a_sun->cloudLight.get(), g_cloud_light, factor);
            a_sun->glareScale = g_glare.apply(a_sun->glareScale, factor);

            static bool logged = false;
            if (a_cover > 0.0 && !logged) {
                logged = true;
                if (auto* light = a_sun->light.get()) {
                    const auto& d = light->GetLightRuntimeData().diffuse;
                    SKSE::log::info("dimming the sun light: factor {:.2f}, light now ({:.2f}, {:.2f}, {:.2f}), glare {:.2f}.", factor, d.red, d.green, d.blue, a_sun->glareScale);
                }
            }
        }

        // by day the game fades the moons out. while a moon is on the sun it has to show: full opacity, not culled.
        void show_moon(RE::Moon* a_moon, const char* a_name)
        {
            auto* mesh = a_moon ? a_moon->moonMesh.get() : nullptr;
            if (!mesh) {
                return;
            }
            static bool logged[2] = { false, false };
            const int   index = a_name[0] == 'm' ? 0 : 1;
            auto*       property = mesh->GetGeometryRuntimeData().shaderProperty.get();
            if (!logged[index]) {
                logged[index] = true;
                SKSE::log::info("{} while eclipsing: alpha {:.2f}, mesh culled {}, node culled {}.", a_name, property ? property->alpha : -1.0f,
                    mesh->GetFlags().any(RE::NiAVObject::Flag::kHidden), a_moon->moonNode ? a_moon->moonNode->GetFlags().any(RE::NiAVObject::Flag::kHidden) : false);
            }
            if (property) {
                property->alpha = 1.0f;
            }
            mesh->GetFlags().reset(RE::NiAVObject::Flag::kHidden);
            if (a_moon->moonNode) {
                a_moon->moonNode->GetFlags().reset(RE::NiAVObject::Flag::kHidden);
            }
        }

        // --- per update ---
        void on_update(RE::Moon* a_moon, RE::Sky* a_sky)
        {
            if (!g_moon_mod || !a_sky || !a_sky->sun || !a_sky->masser || !a_sky->secunda || !a_sky->root) {
                return;
            }
            // both moons update every frame: do the work once, after the last one.
            if (a_moon != a_sky->secunda) {
                return;
            }

            const auto& s = settings::get();

            if (predict::rebuild_pending()) {
                predict::rebuild(a_sky);
            }

            static std::uint32_t frame = 0;
            if (frame++ % 120 == 0) {
                read_size_scale(a_sky);
                if (s.force_order) {
                    ensure_order(a_sky);
                }
            }

            const auto&  origin = a_sky->root->world.translate;
            auto*        sun = a_sky->sun;
            Dir          sun_dir{};
            Dir          masser_dir{};
            Dir          secunda_dir{};
            const bool   have_dirs =
                direction_any({ sun->sunBaseNode.get(), sun->sunBase.get(), sun->root.get() }, origin, sun_dir) &&
                direction_any({ a_sky->masser->moonNode.get(), a_sky->masser->moonMesh.get(), a_sky->masser->root.get() }, origin, masser_dir) &&
                direction_any({ a_sky->secunda->moonNode.get(), a_sky->secunda->moonMesh.get(), a_sky->secunda->root.get() }, origin, secunda_dir);

            // a few lines in the log, ten seconds apart: where the game says everything is.
            {
                static int  lines = 0;
                static auto last = std::chrono::steady_clock::now() - 1h;
                const auto  now = std::chrono::steady_clock::now();
                if (lines < 10 && now - last > 15s) {
                    last = now;
                    ++lines;
                    SKSE::log::info("sky centre ({:.0f}, {:.0f}, {:.0f}), directions {}.", origin.x, origin.y, origin.z, have_dirs ? "found" : "NOT found");
                    SKSE::log::info("  {}; {}; {}", describe_node("sun base node", sun->sunBaseNode.get(), origin), describe_node("sun base", sun->sunBase.get(), origin), describe_node("sun root", sun->root.get(), origin));
                    SKSE::log::info("  {}; {}; {}", describe_node("masser node", a_sky->masser->moonNode.get(), origin), describe_node("masser mesh", a_sky->masser->moonMesh.get(), origin), describe_node("masser root", a_sky->masser->root.get(), origin));
                    SKSE::log::info("  {}; {}; {}", describe_node("secunda node", a_sky->secunda->moonNode.get(), origin), describe_node("secunda mesh", a_sky->secunda->moonMesh.get(), origin), describe_node("secunda root", a_sky->secunda->root.get(), origin));
                    if (have_dirs) {
                        SKSE::log::info("  sun elevation {:.1f} degrees, north part {:.2f}, east part {:.2f}.", std::asin(std::clamp(sun_dir.z, -1.0, 1.0)) * 180.0 / pi, sun_dir.y, sun_dir.x);
                        // calibration: the angle each body has on its circle (0 = east horizon, 90 = overhead, 180 = west horizon)
                        const auto turn = [](const Dir& a_dir) { return turn_deg(a_dir); };
                        double days = 0.0;
                        double hour = 0.0;
                        if (auto* calendar = RE::Calendar::GetSingleton()) {
                            days = calendar->GetDaysPassed();
                            hour = calendar->GetHour();
                        }
                        SKSE::log::info("  calibration: days passed {:.4f}, hour {:.2f}; live angle sun {:.1f}, masser {:.1f}, secunda {:.1f}; moon mod formula masser {:.1f}, secunda {:.1f}.",
                            days, hour, turn(sun_dir), turn(masser_dir), turn(secunda_dir), predict::moon_angle_deg(1, days), predict::moon_angle_deg(2, days));
                    }
                }
            }

            // where each path really is, measured: the sun, masser and secunda all turn on circles
            // around the north-south line, each at its own height above (+, north) or below (-, south)
            // the overhead line. that height ("declination") is the north part of the direction.
            // samples to match moon mod's formula to the real angle of each moon (once a second).
            if (have_dirs) {
                static auto last_sample = std::chrono::steady_clock::now() - 1h;
                const auto  now = std::chrono::steady_clock::now();
                if (now - last_sample > 1s) {
                    last_sample = now;
                    if (auto* calendar = RE::Calendar::GetSingleton()) {
                        const double days = calendar->GetDaysPassed();
                        predict::add_moon_sample(1, turn_deg(masser_dir), days);
                        predict::add_moon_sample(2, turn_deg(secunda_dir), days);
                    }
                }
            }
            if (have_dirs) {
                const auto dec = [](const Dir& a_dir) { return std::asin(std::clamp(a_dir.y, -1.0, 1.0)) * 180.0 / pi; };
                // a hand-set sun path is tilted, so its height changes all day: only measure the sun for the vanilla path.
                const bool measure_sun = settings::get().sun_mode <= 1 && sun_dir.z > 0.1;
                predict::set_measured_declinations(measure_sun ? dec(sun_dir) : 999.0, dec(masser_dir), dec(secunda_dir));
            }

            double cover = 0.0;

            if (!g_radius_logged) {
                g_radius_logged = true;
                const auto raw = [&](const char* a_name, const RE::BSTriShape* a_mesh) {
                    if (!a_mesh) {
                        SKSE::log::info("sky mesh {}: missing.", a_name);
                        return;
                    }
                    const auto& c = a_mesh->world.translate;
                    SKSE::log::info("sky mesh {}: bound radius {:.2f}, distance {:.2f}, scale {:.3f}.", a_name, a_mesh->worldBound.radius,
                        std::sqrt((c.x - origin.x) * (c.x - origin.x) + (c.y - origin.y) * (c.y - origin.y) + (c.z - origin.z) * (c.z - origin.z)),
                        a_mesh->world.scale);
                };
                raw("sun", sun->sunBase.get());
                raw("masser", a_sky->masser->moonMesh.get());
                raw("secunda", a_sky->secunda->moonMesh.get());
                SKSE::log::info("moon sizes: masser {}, secunda {}.", a_sky->masser->size, a_sky->secunda->size);
            }

            if (!have_dirs) {
                // still apply the test (menu) so the dimming can be checked on its own.
                apply_dim(sun, std::clamp(static_cast<double>(s.test_cover), 0.0, 1.0));
                return;
            }

            const double sun_r = apparent_radius(sun->sunBase.get(), origin, s.sun_disc);
            const double masser_r = apparent_radius(a_sky->masser->moonMesh.get(), origin, s.moon_disc);
            const double secunda_r = apparent_radius(a_sky->secunda->moonMesh.get(), origin, s.moon_disc);
            // community shaders' size when it is on, else the measured one, else the game's settings.
            const auto size_of = [](int a_which, double a_measured) {
                return predict::has_cs_radius(a_which) ? predict::configured_radius(a_which) : a_measured > 0.0 ? a_measured : predict::configured_radius(a_which);
            };
            const double rs = size_of(0, sun_r);
            const double rma = size_of(1, masser_r);
            const double rse = size_of(2, secunda_r);

            const double dm = angle_between(sun_dir, masser_dir);
            const double ds = angle_between(sun_dir, secunda_dir);

            if (dm < rs + rma || ds < rs + rse) {
                const double a = predict::overlap_fraction(rs, rma, dm);
                const double b = predict::overlap_fraction(rs, rse, ds);
                cover = 1.0 - (1.0 - a) * (1.0 - b);  // two moons on the sun: overlap between them ignored
            }

            {
                std::scoped_lock lock(g_live_mutex);
                g_live = Live{ static_cast<float>(rs), static_cast<float>(dm), static_cast<float>(ds), static_cast<float>(cover), true };
            }

            if (s.log_live && (dm < 20.0 || ds < 20.0)) {
                static auto last = std::chrono::steady_clock::now();
                const auto  now = std::chrono::steady_clock::now();
                if (now - last > 1s) {
                    last = now;
                    SKSE::log::info("live: masser {:.2f} deg (r {:.2f}), secunda {:.2f} deg (r {:.2f}), sun r {:.2f}, cover {:.2f}.", dm, rma, ds, rse, rs, cover);
                }
            }

            if (s.show_moons && (dm < rs + rma + 2.0 || ds < rs + rse + 2.0)) {
                if (dm < rs + rma + 2.0) {
                    show_moon(a_sky->masser, "masser");
                }
                if (ds < rs + rse + 2.0) {
                    show_moon(a_sky->secunda, "secunda");
                }
            }

            apply_dim(sun, (std::max)(cover, static_cast<double>(std::clamp(s.test_cover, 0.0f, 1.0f))));
        }

        struct MoonUpdateHook
        {
            static void thunk(RE::Moon* a_this, RE::Sky* a_sky, float a_arg)
            {
                func(a_this, a_sky, a_arg);
                on_update(a_this, a_sky);
            }
            static inline REL::Relocation<decltype(thunk)> func;
        };
    }

    void install()
    {
        g_moon_mod = GetModuleHandleW(L"po3_MoonMod.dll") != nullptr;
        g_cs = GetModuleHandleW(L"CommunityShaders.dll") != nullptr;
        if (!g_moon_mod) {
            SKSE::log::error("moon mod (po3_MoonMod.dll) is not loaded: eclipse sky needs it and stays off.");
            return;
        }
        SKSE::log::info("moon mod found. community shaders: {}.", g_cs ? "found" : "not found");

        REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_Moon[0] };
        MoonUpdateHook::func = vtable.write_vfunc(0x3, MoonUpdateHook::thunk);
        SKSE::log::info("moon update hooked.");
    }

    bool moon_mod_loaded() { return g_moon_mod; }
    bool community_shaders_loaded() { return g_cs; }

    Live live()
    {
        std::scoped_lock lock(g_live_mutex);
        return g_live;
    }
}
