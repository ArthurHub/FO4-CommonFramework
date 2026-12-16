#include <catch2/catch_test_macros.hpp>

#include "core/game/GameCalendar.h"

using namespace f4cf::game;

TEST_CASE("GameCalendar: a month has its days, February 28 in every year, and no month has none")
{
    CHECK(daysInMonth(1) == 31);
    CHECK(daysInMonth(2) == 28);
    CHECK(daysInMonth(4) == 30);
    CHECK(daysInMonth(12) == 31);
    CHECK(daysInMonth(0) == 0);
    CHECK(daysInMonth(13) == 0);
}

TEST_CASE("GameCalendar: a day is brought into its month")
{
    CHECK(dayInMonth(31, 4) == 30);
    CHECK(dayInMonth(30, 2) == 28);
    CHECK(dayInMonth(15, 2) == 15);
    CHECK(dayInMonth(0, 1) == 1);
}

TEST_CASE("GameCalendar: an hour is a 24-hour clock to the minute, never 24:00")
{
    CHECK(clockText(0.0f) == "00:00");
    CHECK(clockText(13.5f) == "13:30");
    CHECK(clockText(9.25f) == "09:15");
    CHECK(clockText(23.999f) == "23:59");
}
