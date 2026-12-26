#pragma once

#include <optional>

#include "GameCalendar.h"

// The game's date and time, how fast its clock runs, how fast the game itself does, and the game time a frame takes. Game
// thread only.
namespace f4cf::game
{
    std::optional<GameTime> getGameTime();
    bool setGameTime(const GameTime& time);
    bool stepDaysPassed(int days);

    std::optional<float> getTimescale();
    bool setTimescale(float timescale);

    float getGameSpeed();
    bool setGameSpeed(float speed);

    bool isGamePaused();
    float getFrameGameTime();
}
