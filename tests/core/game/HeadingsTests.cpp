#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/game/Headings.h"

using namespace f4cf::game;

TEST_CASE("Headings: the game's radians are degrees from 0 to under 360")
{
    CHECK(headingDegrees(0.0f) == Catch::Approx(0.0f));
    CHECK(headingDegrees(3.14159265f) == Catch::Approx(180.0f));
    CHECK(headingDegrees(-1.57079633f) == Catch::Approx(270.0f));
    CHECK(headingDegrees(7.85398163f) == Catch::Approx(90.0f));
}

TEST_CASE("Headings: a heading a hair under north is never 360")
{
    CHECK(headingDegrees(-1e-9f) < 360.0f);
}

TEST_CASE("Headings: degrees, negative or more than a turn, are radians from 0 to under 2 pi")
{
    CHECK(headingRadians(90.0f) == Catch::Approx(1.57079633f));
    CHECK(headingRadians(-90.0f) == Catch::Approx(4.71238898f));
    CHECK(headingRadians(450.0f) == Catch::Approx(1.57079633f));
}
