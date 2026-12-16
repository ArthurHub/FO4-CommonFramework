#include "GameCalendar.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace f4cf::game
{
    /**
     * How many days a month (1 to 12) has in the game's calendar, which has no leap years: February has 28 in 2288 too,
     * as the game turns the day. 0 for no month.
     */
    int daysInMonth(const int month)
    {
        constexpr std::array<int, MONTHS_PER_YEAR> DAYS{ 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
        return month >= 1 && month <= MONTHS_PER_YEAR ? DAYS[static_cast<std::size_t>(month - 1)] : 0;
    }

    /**
     * A day of the month brought into a month's days: the 31st is the 30th in April and the 28th in February.
     */
    int dayInMonth(const int day, const int month)
    {
        return std::clamp(day, 1, (std::max)(daysInMonth(month), 1));
    }

    /**
     * An hour of the day as a 24-hour clock, rounded to the minute: 13.5 is "13:30", 23.999 is "23:59", never "24:00".
     */
    std::string clockText(const float hour)
    {
        const int minutes = std::clamp(static_cast<int>(std::lround(hour * 60.0f)), 0, 24 * 60 - 1);
        return std::format("{:02}:{:02}", minutes / 60, minutes % 60);
    }
}
