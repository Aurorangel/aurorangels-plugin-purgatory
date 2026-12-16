#include "pch.h"

#include "settings.h"
#include "sunpath.h"

namespace es::sunpath
{
    namespace
    {
        std::string slurp(const std::filesystem::path& a_path)
        {
            std::ifstream file(a_path, std::ios::binary);
            if (!file) {
                return {};
            }
            return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
        }

        // the text after `"key":` up to the next comma, brace or line end, without quotes.
        std::optional<std::string> value_of(const std::string& a_json, const std::string& a_key)
        {
            const auto key = a_json.find(std::format("\"{}\"", a_key));
            if (key == std::string::npos) {
                return std::nullopt;
            }
            const auto colon = a_json.find(':', key);
            if (colon == std::string::npos) {
                return std::nullopt;
            }
            auto start = a_json.find_first_not_of(" \t\r\n", colon + 1);
            if (start == std::string::npos) {
                return std::nullopt;
            }
            if (a_json[start] == '[') {  // first item of a list
                start = a_json.find_first_not_of(" \t\r\n", start + 1);
                if (start == std::string::npos) {
                    return std::nullopt;
                }
            }
            if (a_json[start] == '"') {
                const auto end = a_json.find('"', start + 1);
                if (end == std::string::npos) {
                    return std::nullopt;
                }
                return a_json.substr(start + 1, end - start - 1);
            }
            const auto end = a_json.find_first_of(",}]\r\n", start);
            auto       text = a_json.substr(start, end == std::string::npos ? std::string::npos : end - start);
            while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back()))) {
                text.pop_back();
            }
            return text;
        }

        double number(const std::string& a_json, const std::string& a_key, double a_default)
        {
            if (const auto text = value_of(a_json, a_key)) {
                try {
                    return std::stod(*text);
                } catch (...) {
                }
            }
            return a_default;
        }

        bool flag(const std::string& a_json, const std::string& a_key, bool a_default)
        {
            if (const auto text = value_of(a_json, a_key)) {
                return *text == "true" || *text == "1";
            }
            return a_default;
        }

        // a community shaders feature file (SkySync.json, PhysicalSky.json...) of the active preset
        // pack, or of the baseline pack. empty if community shaders or the file is not there.
        std::string find_feature_file(const std::string& a_file, std::string& a_path)
        {
            const std::filesystem::path root(L"Data/SKSE/Plugins/CommunityShaders");
            const auto settings_text = slurp(root / L"SettingsUser.json");
            if (settings_text.empty()) {
                return {};
            }
            const auto active = value_of(settings_text, "activePackId").value_or("");
            const auto baseline = value_of(settings_text, "baselinePackIds").value_or("");
            std::vector<std::filesystem::path> candidates;
            if (!active.empty()) {
                candidates.push_back(root / "Presets" / active / a_file);
                candidates.push_back(root / "Presets" / active / "Baseline" / a_file);
            }
            if (!baseline.empty()) {
                candidates.push_back(root / "Presets" / baseline / "Baseline" / a_file);
            }
            candidates.push_back(root / a_file);
            for (const auto& path : candidates) {
                auto text = slurp(path);
                if (!text.empty()) {
                    a_path = path.string();
                    return text;
                }
            }
            return {};
        }
    }

    Sizes read_sizes()
    {
        Sizes sizes;
        std::string path;
        const auto  text = find_feature_file("PhysicalSky.json", path);
        if (text.empty() || !flag(text, "enabled", true)) {
            return sizes;
        }
        constexpr double to_degrees = 180.0 / 3.14159265358979323846;
        // sun: only when physical sky draws its own sun.
        if (flag(text, "proceduralSun", false)) {
            sizes.sun = number(text, "sunDiskRad", 0.0) * to_degrees;
        }
        sizes.masser = number(text, "masserDiskRad", 0.0) * to_degrees;
        sizes.secunda = number(text, "secundaDiskRad", 0.0) * to_degrees;
        sizes.text = std::format("community shaders physical sky: sun {:.2f}, masser {:.2f}, secunda {:.2f} degrees ({})", sizes.sun, sizes.masser, sizes.secunda, path);
        return sizes;
    }

    Result read()
    {
        Result result;
        std::string path;
        const auto  text = find_feature_file("SkySync.json", path);
        if (text.empty()) {
            return result;  // no community shaders (or no sky sync file): vanilla sun
        }
        if (!flag(text, "Enabled", true) || !flag(text, "UseAlternateSunPath", false)) {
            result.text = "sky sync file: alternate sun path off";
            return result;
        }
        // sky sync's SunPath: 0 southern, 1 northern, 2 vanilla, 3 custom (see its SkySync.h).
        const int    path_id = static_cast<int>(number(text, "SunPath", 0.0));
        const double custom = number(text, "CustomAngle", -35.0);
        result.alternate = true;
        result.angle = path_id == 0 ? 55.0 : path_id == 1 ? 125.0 : path_id == 2 ? 95.0 : 90.0 + custom;
        const double lean_south = 90.0 - result.angle;  // positive = leans south
        result.text = std::format("sky sync file: alternate sun path {} (leans {:.0f} degrees {})", path_id == 0 ? "southern" : path_id == 1 ? "northern" : path_id == 2 ? "vanilla" : "custom",
            std::abs(lean_south), lean_south >= 0.0 ? "south" : "north");
        return result;
    }
}
