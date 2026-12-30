#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>

#include "core/actions/ActionTable.h"

using namespace f4cf::actions;

// linked/, as the table is the build's game's: a VR build tests VR's, a flat one flat's

TEST_CASE("ActionTable: every action has its row and a name of its own")
{
    std::set<std::string> names;
    for (std::size_t i = 0; i < ACTION_COUNT; ++i) {
        const auto action = static_cast<GameAction>(i);
        const auto& info = infoOf(action);
        CHECK(info.action == action);
        CHECK(names.insert(std::string(info.name)).second);
        CHECK(actionNamed(info.name) == action);
    }
}

TEST_CASE("ActionTable: a name is found in any case, and only a whole one")
{
    CHECK(actionNamed("jump") == GameAction::Jump);
    CHECK(actionNamed("QUICKSAVE") == GameAction::QuickSave);
    CHECK_FALSE(actionNamed("Quick").has_value());
    CHECK_FALSE(actionNamed("").has_value());
}

TEST_CASE("ActionTable: what only one game has can be used only there")
{
#ifdef ENABLE_FALLOUT_VR
    CHECK(infoOf(GameAction::Teleport).canBlock);
    CHECK(infoOf(GameAction::PipboyLight).canBlock);
    CHECK_FALSE(infoOf(GameAction::AutoMove).canBlock);
    CHECK_FALSE(infoOf(GameAction::Aim).canBlock);
    CHECK(infoOf(GameAction::Aim).start == Start::None);
    CHECK(infoOf(GameAction::PointOfView).start == Start::None);
#else
    CHECK_FALSE(infoOf(GameAction::Teleport).canBlock);
    CHECK_FALSE(infoOf(GameAction::PipboyLight).canBlock);
    CHECK(infoOf(GameAction::AutoMove).canBlock);
    CHECK(infoOf(GameAction::Aim).canBlock);
    CHECK(infoOf(GameAction::Aim).start == Start::Held);
    CHECK(infoOf(GameAction::PointOfView).start == Start::Once);
#endif
    CHECK(infoOf(GameAction::Teleport).start == Start::None);
}
