#pragma once

// forecast of solar eclipses, from moon mod's own formulas (no sky objects are read here).
//
// model, in 3D (x east, y north, z up):
// - each moon turns on a fixed circle around the north-south line, at a fixed height ("declination",
//   measured in the sky: masser about -10, secunda about -25 with moon mod's default settings). its angle
//   on the circle comes from moon mod's formula, angle = fraction((daysPassed + fDaysOffset) * fSpeed * 4) * 360,
//   matched to the real sky (sign and offset) by a few samples.
// - the sun is either on a circle too (vanilla) or on sky sync's alternate great circle (see sunpath.h).
//   its angle comes from sunrise and sunset hours.
// - the angle between the sun and a moon is checked every 5 minutes of daytime. if it is smaller than
//   the two apparent radii added, part of the sun is covered. when the paths never get that close
//   (the circles are too far apart), there is no eclipse.

namespace es::predict
{
    enum class Kind : std::int32_t { kNone = 0, kPartial = 1, kAnnular = 2, kTotal = 3 };

    struct Eclipse
    {
        std::int32_t day{};     // floor(game days passed)
        std::int32_t minute{};  // minute of that day, at the deepest point
        bool         masser{};  // false = secunda
        Kind         kind{};
        float        cover{};   // 0 to 1 of the sun's disc
    };

    // fraction (0 to 1) of the sun's disc hidden by a moon. radii and distance in degrees.
    double overlap_fraction(double a_sun_radius, double a_moon_radius, double a_distance);
    Kind   kind_of(double a_sun_radius, double a_moon_radius, double a_distance);

    // live sizes read from the sky (degrees). they replace the ini sizes when valid.
    void set_live_radius(float a_sun, float a_masser, float a_secunda);  // (not used by the forecast any more: the sun mesh includes its glare)

    // the game's own size settings against their defaults (fSunBaseSize / 425, iMasserSize / 90,
    // iSecundaSize / 40). the ini radii are multiplied by these.
    void set_size_scale(float a_sun, float a_masser, float a_secunda);

    float size_scale(int a_which);  // 0 sun, 1 masser, 2 secunda

    // the radius (degrees) the forecast uses for 0 sun, 1 masser, 2 secunda, unless a live
    // measurement is better: community shaders' size (if used), else the ini radius times the game's size setting.
    double configured_radius(int a_which);
    std::string size_text();
    bool has_cs_radius(int a_which);

    // where the paths really are, measured from the sky nodes: the height (declination, degrees,
    // + north, - south) of the circle each body turns on. a_sun = 999 when the sun is too low to
    // measure. these win over the community shaders file and the ini, which show what was saved.
    void set_measured_declinations(double a_sun, double a_masser, double a_secunda);

    // moon mod's formula angle for a moon (1 masser, 2 secunda), for the calibration log.
    double moon_angle_deg(int a_which, double a_days_passed);

    // a sample for the moons' calibration: where a moon really is on its circle (degrees, 0 = east
    // horizon, 90 = overhead, 180 = west horizon) at that moment. a few samples are enough to
    // match moon mod's formula to the sky (offset and direction).
    void add_moon_sample(int a_which, double a_live_angle, double a_days_passed);
    std::string moon_calibration_text();

    std::string sun_path_text();  // what the forecast is using for the sun's path

    void request_rebuild();  // sets a flag. the next sky update (game thread) rebuilds
    bool rebuild_pending();  // a rebuild was asked for and the last one is more than 3 seconds old
    void rebuild(RE::Sky* a_sky);

    std::vector<Eclipse> list();  // copy, sorted by day
    void for_each(const std::function<void(const Eclipse&)>& a_visit);  // no copy
}

// read by the calendar wait menu (or any other plugin) with GetProcAddress("EclipseSky_GetRange").
// returns true if an eclipse is forecast in the range.
struct EclipseSkyEntry
{
    std::int32_t moon;       // 1 = masser, 2 = secunda, 3 = both
    std::int32_t kind;       // 1 partial, 2 annular, 3 total (the strongest in the range)
    float        cover;      // 0 to 1
    std::int32_t reserved;   // 0
    double       peak_days;  // game days passed at the deepest point (fraction included)
};
// the strongest eclipse whose deepest point is in [a_from, a_to) game days passed.
extern "C" __declspec(dllexport) bool EclipseSky_GetRange(double a_from_days, double a_to_days, EclipseSkyEntry* a_out);
