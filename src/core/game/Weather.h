#pragma once

#include <optional>

#include "WeatherKinds.h"

// The weather: what the sky shows, setting it, and holding it. Game thread only, but for what a record is.
namespace f4cf::game
{
    /**
     * The weather the sky shows. While one blends into another, `current` is the one coming in, `blended` how far it has
     * come, 0 to 1, and `blendingFrom` the one it replaces; `next` is the one the game brings in after that blend, null
     * for none.
     */
    struct SkyWeather
    {
        RE::TESWeather* current = nullptr;
        float blended = 1.0f;
        RE::TESWeather* blendingFrom = nullptr;
        RE::TESWeather* next = nullptr;
    };

    std::optional<SkyWeather> getSkyWeather();
    bool setWeather(RE::TESWeather& weather, bool blend = false);
    bool holdWeather(RE::TESWeather& weather);

    WeatherKind getWeatherKind(const RE::TESWeather& weather);
}
