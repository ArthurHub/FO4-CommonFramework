#include <catch2/catch_test_macros.hpp>

#include "core/game/WeatherKinds.h"

using namespace f4cf::game;

TEST_CASE("WeatherKinds: a storm by its editor ID in any case, whatever its flags and fog")
{
    CHECK(getWeatherKind("CommonwealthGSRadstorm", 0x18, 50000.0f) == WeatherKind::Storm);
    CHECK(getWeatherKind("DLC03_RadStorm", 0x18, 7000.0f) == WeatherKind::Storm);
    CHECK(getWeatherKind("NAC_Thunderstorm", 0xD4, 90000.0f) == WeatherKind::Storm);
}

TEST_CASE("WeatherKinds: a fog by its day fog's reach, up to the limit, before its flags")
{
    CHECK(getWeatherKind("CommonwealthFoggy", WEATHER_CLOUDY, 10000.0f) == WeatherKind::Fog);
    CHECK(getWeatherKind("CommonwealthGSFoggy", 0x08, 8500.0f) == WeatherKind::Fog);
    CHECK(getWeatherKind("Edge", WEATHER_PLEASANT, WEATHER_FOG_FAR_MAX) == WeatherKind::Fog);
    CHECK(getWeatherKind("CommonwealthMisty", WEATHER_CLOUDY, 80000.0f) == WeatherKind::Cloudy);
    // a weather with no fog distance is not a fog
    CHECK(getWeatherKind("NoFog", WEATHER_PLEASANT, 0.0f) == WeatherKind::Clear);
}

TEST_CASE("WeatherKinds: the game's flags, rainy before cloudy before pleasant, and Other for none or snow alone")
{
    CHECK(getWeatherKind("CommonwealthMistyRainy", 0xC6, 38000.0f) == WeatherKind::Rain);
    CHECK(getWeatherKind("CommonwealthRain", 0xC4, 100000.0f) == WeatherKind::Rain);
    CHECK(getWeatherKind("CommonwealthOvercast", WEATHER_CLOUDY, 150000.0f) == WeatherKind::Cloudy);
    CHECK(getWeatherKind("CommonwealthClear", WEATHER_PLEASANT, 100000.0f) == WeatherKind::Clear);
    CHECK(getWeatherKind("Snowy", 0x08, 100000.0f) == WeatherKind::Other);
    CHECK(getWeatherKind("", 0x40, 100000.0f) == WeatherKind::Other);
}
