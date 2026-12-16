#include "WeatherKinds.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace f4cf::game
{
    /**
     * A weather's kind by its editor ID, its classification flags and how far its day fog reaches, the first that fits. A
     * Storm by "storm" in its editor ID, in any case, as no data marks one (Radstorm, DLC03_RadStorm); a Fog by its fog's
     * reach, as no flag marks one either (CommonwealthFoggy is flagged cloudy); then by the flags Rain, Cloudy and Clear.
     */
    WeatherKind getWeatherKind(const std::string_view editorId, const std::uint8_t classification, const float dayFogFar)
    {
        std::string lowered(editorId);
        std::ranges::transform(lowered, lowered.begin(), [](const unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        if (lowered.contains("storm")) {
            return WeatherKind::Storm;
        }
        if (dayFogFar > 0.0f && dayFogFar <= WEATHER_FOG_FAR_MAX) {
            return WeatherKind::Fog;
        }
        if (classification & WEATHER_RAINY) {
            return WeatherKind::Rain;
        }
        if (classification & WEATHER_CLOUDY) {
            return WeatherKind::Cloudy;
        }
        if (classification & WEATHER_PLEASANT) {
            return WeatherKind::Clear;
        }
        return WeatherKind::Other;
    }
}
