#pragma once

#include <optional>

#include "core/game/Pointing.h"

namespace f4cf::game
{
    /**
     * A place on the screen in its pixels (render::screenSize), from the top left corner.
     */
    struct ScreenPixel
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    std::optional<Ray> getScreenRay(const ScreenPixel& pixel);
    std::optional<ScreenPixel> getScreenPixel(const RE::NiPoint3& position);
}
