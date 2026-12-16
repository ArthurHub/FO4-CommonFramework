#include "Headings.h"

#include <cmath>
#include <numbers>

namespace f4cf::game
{
    /**
     * A heading to show or keep in a file: degrees from 0 to under 360, clockwise from the north, from the game's radians
     * about the Z axis (a reference's `data.angle.z`), which may be negative or more than a turn.
     */
    float headingDegrees(const float radians)
    {
        auto degrees = std::fmod(radians * 180.0f / std::numbers::pi_v<float>, 360.0f);
        if (degrees < 0.0f) {
            degrees += 360.0f;
        }
        return degrees >= 360.0f ? 0.0f : degrees;
    }

    /**
     * A heading in degrees, any number of them, as the game takes it: radians from 0 to under 2 pi.
     */
    float headingRadians(const float degrees)
    {
        return headingDegrees(degrees * std::numbers::pi_v<float> / 180.0f) * std::numbers::pi_v<float> / 180.0f;
    }
}
