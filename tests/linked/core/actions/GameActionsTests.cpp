#include <catch2/catch_test_macros.hpp>

#include "core/actions/GameActions.h"

using namespace f4cf::actions;

// what the facade answers before it needs the game

TEST_CASE("GameActions: the queries say which call an action takes")
{
    CHECK(GameActions::canBlock(GameAction::Jump));
    CHECK(GameActions::canPerform(GameAction::Jump));
    CHECK_FALSE(GameActions::canHold(GameAction::Jump));

    CHECK(GameActions::canPerform(GameAction::Attack));
    CHECK(GameActions::canHold(GameAction::Attack));

    CHECK_FALSE(GameActions::canPerform(GameAction::Move));
    CHECK(GameActions::canHold(GameAction::Move));

    CHECK_FALSE(GameActions::canBlock(GameAction::Wait));
    CHECK_FALSE(GameActions::canPerform(GameAction::Teleport));
    CHECK_FALSE(GameActions::canHold(GameAction::Teleport));
}

TEST_CASE("GameActions: an action that can't be blocked gives an empty block that says why")
{
    const auto block = gameActions().block(GameAction::Wait);
    CHECK_FALSE(block);
    CHECK_FALSE(block.problem().empty());
}

TEST_CASE("GameActions: a call an action doesn't take is refused with the reason")
{
    CHECK(gameActions().perform(GameAction::Move));
    CHECK(gameActions().perform(GameAction::Teleport));
    CHECK(gameActions().hold(GameAction::Jump));

    const auto notHeld = gameActions().release(GameAction::Attack);
    REQUIRE(notHeld);
    CHECK_FALSE(notHeld->empty());
}
