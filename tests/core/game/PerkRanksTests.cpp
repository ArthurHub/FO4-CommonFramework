#include <catch2/catch_test_macros.hpp>

#include "core/game/PerkRanks.h"

using namespace f4cf::game;

TEST_CASE("PerkRanks: the rank held is the last rank the player has")
{
    CHECK(perkRankOf({}) == 0);
    CHECK(perkRankOf({ false, false, false }) == 0);
    CHECK(perkRankOf({ true, true, false }) == 2);
    CHECK(perkRankOf({ false, false, true }) == 3);
}

TEST_CASE("PerkRanks: a rank adds the ranks up to it and removes those above it, the highest first")
{
    CHECK(perkRankChange({ false, false, false }, 2) == PerkRankChange{ .add = { 0, 1 } });
    CHECK(perkRankChange({ true, true, true }, 1) == PerkRankChange{ .remove = { 2, 1 } });
    CHECK(perkRankChange({ false, true, false }, 3) == PerkRankChange{ .add = { 0, 2 } });
    CHECK(perkRankChange({ true, true, true }, 0) == PerkRankChange{ .remove = { 2, 1, 0 } });
    CHECK(perkRankChange({ false, false, true }, 1) == PerkRankChange{ .remove = { 2 }, .add = { 0 } });
}

TEST_CASE("PerkRanks: a rank held changes nothing, one past the last is the last and one below 0 is none")
{
    CHECK(perkRankChange({ true, true, false }, 2) == PerkRankChange{});
    CHECK(perkRankChange({ true, false, false }, 9) == PerkRankChange{ .add = { 1, 2 } });
    CHECK(perkRankChange({ true, false, false }, -1) == PerkRankChange{ .remove = { 0 } });
    CHECK(perkRankChange({}, 1) == PerkRankChange{});
}
