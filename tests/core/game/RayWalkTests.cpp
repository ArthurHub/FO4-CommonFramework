#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <limits>
#include <vector>

#include "core/game/RayWalk.h"

using namespace f4cf::game;

namespace
{
    constexpr float LENGTH = 1000.0f;

    /**
     * The things along a ray, nearest first: a cast gives the first one at or past its start, as the game's does. Keeps the
     * starts it was cast from.
     */
    struct FakeWorld
    {
        std::vector<RayStop> things;
        std::vector<float> starts;

        RayWalk walk(const float length = LENGTH)
        {
            return walkRay(length, [this](const float start) -> std::optional<RayStop> {
                starts.push_back(start);
                for (const auto& thing : things) {
                    if (thing.distance >= start) {
                        return thing;
                    }
                }
                return std::nullopt;
            });
        }
    };

    void checkStarts(const std::vector<float>& starts, const std::vector<float>& expected)
    {
        REQUIRE(starts.size() == expected.size());
        for (std::size_t i = 0; i < starts.size(); ++i) {
            CHECK(starts[i] == Catch::Approx(expected[i]));
        }
    }
}

TEST_CASE("RayWalk: with nothing on it a ray is clear to its end, in one cast")
{
    FakeWorld world;
    const auto walk = world.walk();
    CHECK(walk.end == RayEnd::Clear);
    CHECK(walk.distance == Catch::Approx(LENGTH));
    CHECK(walk.casts == 1);
    checkStarts(world.starts, { 0.0f });
}

TEST_CASE("RayWalk: a thing it does not pass through ends it there")
{
    FakeWorld world{ .things = { { 400.0f, false }, { 600.0f, false } } };
    const auto walk = world.walk();
    CHECK(walk.end == RayEnd::Hit);
    CHECK(walk.distance == Catch::Approx(400.0f));
    CHECK(walk.casts == 1);
}

TEST_CASE("RayWalk: a thing at its start or its very end ends it too")
{
    FakeWorld atStart{ .things = { { 0.0f, false } } };
    CHECK(atStart.walk().end == RayEnd::Hit);

    FakeWorld atEnd{ .things = { { LENGTH, false } } };
    CHECK(atEnd.walk().end == RayEnd::Hit);
}

TEST_CASE("RayWalk: each thing it passes through is stepped over, from just past it")
{
    FakeWorld world{ .things = { { 5.0f, true }, { 300.0f, true }, { 600.0f, true } } };
    const auto walk = world.walk();
    CHECK(walk.end == RayEnd::Clear);
    CHECK(walk.casts == 4);
    checkStarts(world.starts, { 0.0f, 5.0f + RAY_STEP, 300.0f + RAY_STEP, 600.0f + RAY_STEP });
}

TEST_CASE("RayWalk: a thing behind those passed through still ends it")
{
    FakeWorld world{ .things = { { 5.0f, true }, { 500.0f, false } } };
    const auto walk = world.walk();
    CHECK(walk.end == RayEnd::Hit);
    CHECK(walk.distance == Catch::Approx(500.0f));
    CHECK(walk.casts == 2);
}

TEST_CASE("RayWalk: with no more than a step left past a thing it is clear, with no cast more")
{
    FakeWorld world{ .things = { { LENGTH - RAY_STEP, true } } };
    const auto walk = world.walk();
    CHECK(walk.end == RayEnd::Clear);
    CHECK(walk.distance == Catch::Approx(LENGTH));
    CHECK(walk.casts == 1);
}

TEST_CASE("RayWalk: out of casts it says so, neither clear nor a hit, and how far it got")
{
    FakeWorld world;
    for (int i = 1; i <= MAX_RAY_CASTS; ++i) {
        world.things.push_back({ 100.0f * static_cast<float>(i), true });
    }
    world.things.push_back({ 900.0f, false });
    const auto walk = world.walk();
    CHECK(walk.end == RayEnd::CastLimit);
    CHECK(walk.distance == Catch::Approx(100.0f * MAX_RAY_CASTS + RAY_STEP));
    CHECK(walk.casts == MAX_RAY_CASTS);
}

TEST_CASE("RayWalk: the last cast it has can still clear it")
{
    FakeWorld world;
    for (int i = 1; i < MAX_RAY_CASTS; ++i) {
        world.things.push_back({ 100.0f * static_cast<float>(i), true });
    }
    const auto walk = world.walk();
    CHECK(walk.end == RayEnd::Clear);
    CHECK(walk.casts == MAX_RAY_CASTS);
}

TEST_CASE("RayWalk: a ray of no length, or of one that is no number, is clear with no cast")
{
    FakeWorld world{ .things = { { 0.0f, false } } };
    for (const float length : { 0.0f, -5.0f, std::numeric_limits<float>::quiet_NaN() }) {
        const auto walk = world.walk(length);
        CHECK(walk.end == RayEnd::Clear);
        CHECK(walk.casts == 0);
    }
    CHECK(world.starts.empty());
}

TEST_CASE("RayWalk: a stop behind the cast's start never walks it backward")
{
    std::vector<float> starts;
    const auto walk = walkRay(LENGTH, [&starts](const float start) -> std::optional<RayStop> {
        starts.push_back(start);
        switch (starts.size()) {
        case 1:
            return RayStop{ 50.0f, true };
        case 2:
            return RayStop{ 30.0f, true };
        default:
            return std::nullopt;
        }
    });
    CHECK(walk.end == RayEnd::Clear);
    checkStarts(starts, { 0.0f, 50.0f + RAY_STEP, 50.0f + 2.0f * RAY_STEP });
}
