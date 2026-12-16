#pragma once

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    float headingDegrees(float radians);
    float headingRadians(float degrees);
}
