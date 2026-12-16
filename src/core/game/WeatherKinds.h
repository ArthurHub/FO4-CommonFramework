#pragma once

#include <cstdint>
#include <string_view>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    /**
     * What a weather is to a player, as getWeatherKind() tells it. Other has those flagged as snow alone too, as
     * the Glowing Sea's are.
     */
    enum class WeatherKind : std::uint8_t
    {
        Clear,
        Rain,
        Fog,
        Storm,
        Cloudy,
        Other,
    };

    // the game's classification of a weather, flags of its record; 0x08 is snow
    inline constexpr std::uint8_t WEATHER_PLEASANT = 0x01;
    inline constexpr std::uint8_t WEATHER_CLOUDY = 0x02;
    inline constexpr std::uint8_t WEATHER_RAINY = 0x04;

    // the farthest a weather's day fog may reach, in game units, for it to be a fog: the foggy weathers' end at 8,500 to
    // 14,000, the misty ones' at 38,000 and further, a clear one's at 100,000 and further
    inline constexpr float WEATHER_FOG_FAR_MAX = 15000.0f;

    WeatherKind getWeatherKind(std::string_view editorId, std::uint8_t classification, float dayFogFar);
}
