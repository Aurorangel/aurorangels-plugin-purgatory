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
            if (s.force_order && frame++ % 120 == 0) {
                ensure_order(a_sky);
            }

            const auto&  origin = a_sky->root->world.translate;
            auto*        sun = a_sky->sun;
            Dir          sun_dir{};
            Dir          masser_dir{};
            Dir          secunda_dir{};
            const bool   have_dirs = direction(sun->sunBaseNode.get(), origin, sun_dir) &&
                                     direction(a_sky->masser->moonNode.get(), origin, masser_dir) &&
                                     direction(a_sky->secunda->moonNode.get(), origin, secunda_dir);
            if (!have_dirs) {
                return;
            }

            const double sun_r = apparent_radius(sun->sunBase.get(), origin, s.sun_disc);
            const double masser_r = apparent_radius(a_sky->masser->moonMesh.get(), origin, s.moon_disc);
            const double secunda_r = apparent_radius(a_sky->secunda->moonMesh.get(), origin, s.moon_disc);
            if (sun_r > 0.0 && masser_r > 0.0 && secunda_r > 0.0) {
                predict::set_live_radius(static_cast<float>(sun_r), static_cast<float>(masser_r), static_cast<float>(secunda_r));
            }
            const double rs = sun_r > 0.0 ? sun_r : s.sun_radius;
            const double rma = masser_r > 0.0 ? masser_r : s.masser_radius;
            const double rse = secunda_r > 0.0 ? secunda_r : s.secunda_radius;

            const double dm = angle_between(sun_dir, masser_dir);
            const double ds = angle_between(sun_dir, secunda_dir);

            double cover = 0.0;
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

            // daylight: dim with the covered part (or give the original back).
            const float factor = s.dim ? static_cast<float>(1.0 - cover * s.dim_strength) : 1.0f;
            dim_light(sun->light.get(), g_sun_light, factor);
            dim_light(sun->cloudLight.get(), g_cloud_light, factor);
            sun->glareScale = g_glare.apply(sun->glareScale, factor);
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
