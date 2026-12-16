#pragma once

// solar eclipses, read from eclipse sky (eclipsesky.dll) if it is installed. this plugin never
// needs it: without eclipse sky the calendar simply shows no eclipses. eclipse sky forecasts them
// and answers through its exported function EclipseSky_GetRange (found at run time, no link).

namespace cwm::eclipse
{
    struct Info
    {
        bool  masser{ false };
        bool  secunda{ false };
        int   kind{ 1 };         // 1 partial, 2 annular, 3 total
        float cover{ 0.0f };     // 0 to 1 of the sun
        int   minute{ 0 };       // minute of the calendar day at the deepest point
    };

    bool installed();  // eclipse sky is loaded

    // the strongest eclipse of a calendar day (date::to_index), if one is forecast.
    std::optional<Info> on_day(int a_index);

    std::string describe(const Info& a_info);  // "total eclipse of masser at 13:20 (100% of the sun)"
}
