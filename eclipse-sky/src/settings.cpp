#include "pch.h"

#include "settings.h"

#ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <windows.h>

namespace es::settings
{
    namespace
    {
        constexpr auto path = "Data/SKSE/Plugins/eclipsesky.ini";

        Values g_values;

        float read_float(const char* a_section, const char* a_key, float a_default)
        {
            char buffer[64]{};
            GetPrivateProfileStringA(a_section, a_key, "", buffer, sizeof(buffer), path);
            if (!buffer[0]) {
                return a_default;
            }
            try {
                return std::stof(buffer);
            } catch (...) {
                return a_default;
            }
        }

        bool read_bool(const char* a_section, const char* a_key, bool a_default)
        {
            return read_float(a_section, a_key, a_default ? 1.0f : 0.0f) != 0.0f;
        }

        void write(const char* a_section, const char* a_key, const std::string& a_value)
        {
            WritePrivateProfileStringA(a_section, a_key, a_value.c_str(), path);
        }
    }

    Values& get() { return g_values; }

    void load()
    {
        Values v;
        v.force_order = read_bool("general", "bForceOrder", v.force_order);
        v.dim = read_bool("general", "bDimDaylight", v.dim);
        v.log_live = read_bool("general", "bLogLive", v.log_live);
        v.show_moons = read_bool("general", "bShowMoons", v.show_moons);

        v.sun_radius = (std::max)(0.1f, read_float("sky", "fSunRadius", v.sun_radius));
        v.masser_radius = (std::max)(0.1f, read_float("sky", "fMasserRadius", v.masser_radius));
        v.secunda_radius = (std::max)(0.1f, read_float("sky", "fSecundaRadius", v.secunda_radius));
        v.sun_disc = std::clamp(read_float("sky", "fSunDisc", v.sun_disc), 0.1f, 1.0f);
        v.moon_disc = std::clamp(read_float("sky", "fMoonDisc", v.moon_disc), 0.1f, 1.0f);
        v.masser_tilt = read_float("sky", "fMasserTilt", v.masser_tilt);
        v.secunda_tilt = read_float("sky", "fSecundaTilt", v.secunda_tilt);
        v.sun_mode = std::clamp(static_cast<int>(read_float("sky", "iSunPathMode", static_cast<float>(v.sun_mode))), 0, 4);
        v.sun_custom_angle = std::clamp(read_float("sky", "fSunCustomAngle", v.sun_custom_angle), -90.0f, 90.0f);
        v.moon_horizon = read_float("sky", "fMoonHorizon", v.moon_horizon);
        v.cs_sizes = read_bool("sky", "bCommunityShadersSizes", v.cs_sizes);

        v.days = std::clamp(static_cast<int>(read_float("forecast", "iDays", static_cast<float>(v.days))), 30, 2000);
        g_values = v;
    }

    void save()
    {
        const auto& v = g_values;
        write("general", "bForceOrder", v.force_order ? "1" : "0");
        write("general", "bDimDaylight", v.dim ? "1" : "0");
        write("general", "bLogLive", v.log_live ? "1" : "0");
        write("general", "bShowMoons", v.show_moons ? "1" : "0");
        write("sky", "fSunRadius", std::format("{:.2f}", v.sun_radius));
        write("sky", "fMasserRadius", std::format("{:.2f}", v.masser_radius));
        write("sky", "fSecundaRadius", std::format("{:.2f}", v.secunda_radius));
        write("sky", "fSunDisc", std::format("{:.2f}", v.sun_disc));
        write("sky", "fMoonDisc", std::format("{:.2f}", v.moon_disc));
        write("sky", "fMasserTilt", std::format("{:.2f}", v.masser_tilt));
        write("sky", "fSecundaTilt", std::format("{:.2f}", v.secunda_tilt));
        write("sky", "iSunPathMode", std::to_string(v.sun_mode));
        write("sky", "fSunCustomAngle", std::format("{:.1f}", v.sun_custom_angle));
        write("sky", "fMoonHorizon", std::format("{:.1f}", v.moon_horizon));
        write("sky", "bCommunityShadersSizes", v.cs_sizes ? "1" : "0");
        write("forecast", "iDays", std::to_string(v.days));
    }
}
