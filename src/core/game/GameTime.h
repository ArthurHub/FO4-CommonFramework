#pragma once

#include <optional>

#include "GameCalendar.h"

// The game's date and time, how fast its clock runs, and how fast the game itself does. Game thread only.
namespace f4cf::game
{
    std::optional<GameTime> getGameTime();
    bool setGameTime(const GameTime& time);

    std::optional<float> getTimescale();
    bool setTimescale(float timescale);

    float getGameSpeed();
    bool setGameSpeed(float speed);
}
