#include <catch2/catch_test_macros.hpp>

#include "core/game/PendingHits.h"

using f4cf::game::PendingHits;

namespace
{
    constexpr std::uint32_t RAIDER = 0x100;
    constexpr std::uint32_t SETTLER = 0x200;
}

TEST_CASE("PendingHits: a loss of a hit's target and amount is the hit's, once")
{
    PendingHits hits;
    hits.add(RAIDER, 1, 25.0f, 10);
    CHECK(hits.take(RAIDER, 25.0f, 10) == 1);
    CHECK(hits.take(RAIDER, 25.0f, 10) == 0);
}

TEST_CASE("PendingHits: with no hit pending on the target a loss is no hit's")
{
    PendingHits hits;
    CHECK(hits.take(RAIDER, 0.02f, 10) == 0);
    hits.add(SETTLER, 1, 25.0f, 10);
    CHECK(hits.take(RAIDER, 25.0f, 10) == 0);
    CHECK(hits.take(SETTLER, 25.0f, 10) == 1);
}

TEST_CASE("PendingHits: a blast's pellets are told apart by their amounts, in any order")
{
    PendingHits hits;
    hits.add(RAIDER, 1, 8.0f, 10);
    hits.add(RAIDER, 2, 12.0f, 10);
    hits.add(RAIDER, 3, 8.0f, 10);
    CHECK(hits.take(RAIDER, 12.0f, 10) == 2);
    CHECK(hits.take(RAIDER, 8.0f, 10) == 1);
    CHECK(hits.take(RAIDER, 8.0f, 10) == 3);
}

TEST_CASE("PendingHits: an amount off by the rounding is the same, at any size")
{
    PendingHits hits;
    hits.add(RAIDER, 1, 5.0f, 10);
    hits.add(RAIDER, 2, 1234.5678f, 10);
    CHECK(hits.take(RAIDER, 1234.5679f, 10) == 2);
}

TEST_CASE("PendingHits: a loss of another amount is the target's oldest hit's")
{
    PendingHits hits;
    hits.add(SETTLER, 1, 40.0f, 10);
    hits.add(RAIDER, 2, 90.0f, 10);
    hits.add(RAIDER, 3, 95.0f, 10);
    // a kill's, stopped at -30
    CHECK(hits.take(RAIDER, 41.0f, 10) == 2);
    CHECK(hits.take(RAIDER, 0.001f, 10) == 3);
    CHECK(hits.take(SETTLER, 40.0f, 10) == 1);
}

TEST_CASE("PendingHits: a hit whose loss never came is forgotten after the next frame")
{
    PendingHits hits;
    hits.add(RAIDER, 1, 25.0f, 10);
    hits.add(RAIDER, 2, 30.0f, 11);
    CHECK(hits.take(RAIDER, 25.0f, 12) == 2);
    CHECK(hits.take(RAIDER, 25.0f, 12) == 0);

    hits.add(RAIDER, 3, 25.0f, 20);
    CHECK(hits.take(RAIDER, 25.0f, 21) == 3);
}

TEST_CASE("PendingHits: past the capacity the oldest is forgotten")
{
    PendingHits hits;
    for (std::uint64_t id = 1; id <= PendingHits::CAPACITY + 1; ++id) {
        hits.add(RAIDER, id, static_cast<float>(id), 10);
    }
    for (std::uint64_t id = 2; id <= PendingHits::CAPACITY + 1; ++id) {
        CHECK(hits.take(RAIDER, static_cast<float>(id), 10) == id);
    }
    CHECK(hits.take(RAIDER, 1.0f, 10) == 0);
}
