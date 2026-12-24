#include "Weather.h"

#include <algorithm>

#include "PlayerNodes.h"

namespace
{
    /**
     * The sky while a game is loaded, null otherwise.
     */
    RE::Sky* loadedSky()
    {
        return f4cf::game::isPlayerLoaded() ? RE::Sky::GetSingleton() : nullptr;
    }
}

namespace f4cf::game
{
    /**
     * The weather the sky shows now; none while no game is loaded. `current` is null where no weather shows yet.
     */
    std::optional<SkyWeather> getSkyWeather()
    {
        const auto sky = loadedSky();
        if (!sky) {
            return std::nullopt;
        }
        SkyWeather now{ .current = sky->currentWeather };
        if (!now.current) {
            return now;
        }
        now.blended = std::clamp(sky->currentWeatherPct, 0.0f, 1.0f);
        if (sky->lastWeather && now.blended < 1.0f) {
            now.blendingFrom = sky->lastWeather;
            // a weather set to blend in during a blend is kept as the sky's default one, which comes in once that is done
            if (sky->defaultWeather != now.current) {
                now.next = sky->defaultWeather;
            }
        }
        return now;
    }

    /**
     * Sets the weather, at once, or with `blend` coming in from the one now as the game's own do; asked for during another
     * blend, it waits for that one (SkyWeather::next). The game's climate goes on from it and may change it at any time,
     * also one set as the engine's override weather, which it clears in a few hours: holdWeather() keeps one. False while
     * no game is loaded.
     */
    bool setWeather(RE::TESWeather& weather, const bool blend)
    {
        const auto sky = loadedSky();
        if (!sky) {
            return false;
        }
        if (blend) {
            sky->SetWeather(&weather, false, false);
        } else {
            sky->ForceWeather(&weather, false);
        }
        return true;
    }

    /**
     * Keeps a weather while called once a frame: forced back as soon as the game's climate changes it, whose change is the
     * current weather from its first frame, so it never shows. Stop calling to give it back: the climate goes on from this
     * one. Gives back whether it had to force the weather.
     */
    bool holdWeather(RE::TESWeather& weather)
    {
        const auto sky = loadedSky();
        if (!sky || sky->currentWeather == &weather) {
            return false;
        }
        sky->ForceWeather(&weather, false);
        return true;
    }

    /**
     * A weather's kind by its record, as clear, rain or fog: getWeatherKind() of its parts (WeatherKinds.h) says how. Safe
     * on a worker.
     */
    WeatherKind getWeatherKind(const RE::TESWeather& weather)
    {
        constexpr auto CLASSIFICATION = static_cast<std::size_t>(RE::TESWeather::WeatherData::kFlags);
        // the day fog's far distance in its fog data
        constexpr std::size_t DAY_FOG_FAR = 1;
        const auto editorId = weather.GetFormEditorID();
        return getWeatherKind(editorId ? editorId : "", static_cast<std::uint8_t>(weather.weatherData[CLASSIFICATION]), weather.fogData[DAY_FOG_FAR]);
    }
}
