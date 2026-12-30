#include <catch2/catch_test_macros.hpp>

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/actions/BlockList.h"

using namespace f4cf::actions;

TEST_CASE("BlockList: an action is blocked while one owner blocks it")
{
    BlockList blocks;
    CHECK_FALSE(blocks.isBlocked(GameAction::Jump));
    CHECK(blocks.block("a", GameAction::Jump));
    CHECK_FALSE(blocks.block("b", GameAction::Jump));
    CHECK(blocks.ownersOf(GameAction::Jump) == std::vector<std::string>{ "a", "b" });

    CHECK_FALSE(blocks.allow("a", GameAction::Jump));
    CHECK(blocks.isBlocked(GameAction::Jump));
    CHECK(blocks.allow("b", GameAction::Jump));
    CHECK_FALSE(blocks.isBlocked(GameAction::Jump));
}

TEST_CASE("BlockList: an owner can't take away what isn't his")
{
    BlockList blocks;
    blocks.block("a", GameAction::Vats);
    CHECK_FALSE(blocks.allow("b", GameAction::Vats));
    CHECK_FALSE(blocks.allow("a", GameAction::Pause));
    CHECK(blocks.isBlocked(GameAction::Vats));
}

TEST_CASE("BlockList: a block ends with its token, and each token counts")
{
    BlockList blocks;
    std::optional<ActionBlock> first = blocks.take(GameAction::Jump);
    {
        const auto second = blocks.take(GameAction::Jump);
        CHECK(second);
        first.reset();
        CHECK(blocks.isBlocked(GameAction::Jump));
    }
    CHECK_FALSE(blocks.isBlocked(GameAction::Jump));
}

TEST_CASE("BlockList: a token released ends its block once, not another's")
{
    BlockList blocks;
    auto first = blocks.take(GameAction::Jump);
    const auto second = blocks.take(GameAction::Jump);
    first.release();
    first.release();
    CHECK_FALSE(first);
    CHECK(blocks.isBlocked(GameAction::Jump));
}

TEST_CASE("BlockList: a block goes with its token when that is moved")
{
    BlockList blocks;
    ActionBlock kept;
    CHECK_FALSE(kept);
    {
        auto block = blocks.take(GameAction::Jump);
        kept = std::move(block);
    }
    CHECK(kept);
    CHECK(blocks.isBlocked(GameAction::Jump));

    kept = blocks.take(GameAction::Vats);
    CHECK_FALSE(blocks.isBlocked(GameAction::Jump));
    CHECK(blocks.isBlocked(GameAction::Vats));

    kept = {};
    CHECK_FALSE(blocks.isBlocked(GameAction::Vats));
}

TEST_CASE("BlockList: a suspended list blocks nothing and keeps its blocks")
{
    BlockList list;
    const auto jump = list.take(GameAction::Jump);
    list.suspend(true);
    CHECK_FALSE(list.isBlocked(GameAction::Jump));
    CHECK(jump);

    auto sneak = list.take(GameAction::Sneak);
    CHECK_FALSE(list.isBlocked(GameAction::Sneak));
    list.suspend(false);
    CHECK(list.isBlocked(GameAction::Jump));
    CHECK(list.isBlocked(GameAction::Sneak));
}
