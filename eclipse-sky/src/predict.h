#pragma once

// forecast of solar eclipses, from moon mod's own formulas (no sky objects are read here).
//
// model: the sun and each moon travel along an arc across the sky (0 to 180 degrees from rising
// to setting). the sun's arc comes from the sunrise and sunset hours of the game, the moon's from
// moon mod: angle = fraction((daysPassed + fDaysOffset) * fSpeed * 4) * 360 (the same numbers the
// calendar wait menu uses). when both are at the same point of the arc, the moon is "lateral"
// degrees away from the sun (settings). if that distance is smaller than the two apparent radii
// added, part of the sun is covered. when the paths never get that close, there is no eclipse.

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
    void set_live_radius(float a_sun, float a_masser, float a_secunda);

    void request_rebuild();  // sets a flag. the next sky update (game thread) rebuilds
    bool rebuild_pending();
    void rebuild(RE::Sky* a_sky);

    std::vector<Eclipse> list();  // copy, sorted by day
}

// read by the calendar wait menu (or any other plugin) with GetProcAddress("EclipseSky_GetDay").
// a_days_passed = floor(game days passed). returns true if an eclipse is forecast that day.
struct EclipseSkyEntry
{
    std::int32_t moon;  // 1 = masser, 2 = secunda, 3 = both
    std::int32_t kind;  // 1 partial, 2 annular, 3 total (the strongest of the day)
    float        cover; // 0 to 1
    std::int32_t minute; // minute of the day at the deepest point
};
extern "C" __declspec(dllexport) bool EclipseSky_GetDay(std::int32_t a_days_passed, EclipseSkyEntry* a_out);
