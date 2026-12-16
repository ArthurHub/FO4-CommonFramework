#pragma once

#include <string>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

namespace f4cf::game
{
    // the calendar turns the day as the hour reaches it
    inline constexpr float HOURS_PER_DAY = 24.0f;
    inline constexpr int MONTHS_PER_YEAR = 12;

    /**
     * The game's date and time, as getGameTime() and setGameTime() (GameTime.h) have it.
     */
    struct GameTime
    {
        int year = 2287; // written out: the game's own GameYear is 287
        int month = 10; // 1 to 12
        int day = 23; // from 1
        float hour = 0.0f; // from 0 to under 24, with its minutes: 13.5 is half past one
        float daysPassed = 0.0f; // since the game began, what the game's timers count: whole days it keeps itself, and the hour
    };

    int daysInMonth(int month);
    int dayInMonth(int day, int month);
    std::string clockText(float hour);
}
