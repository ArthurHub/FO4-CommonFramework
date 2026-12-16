#include <catch2/catch_test_macros.hpp>

#include "ZeroedObject.h"
#include "core/game/Places.h"
#include "core/game/PlayerTravel.h"

using namespace f4cf::game;
using f4cf::tests::ZeroedObject;

namespace
{
    /**
     * A cell of the game's data, an interior or an exterior one.
     */
    RE::TESObjectCELL& makeCell(ZeroedObject<RE::TESObjectCELL>& memory, const bool interior)
    {
        auto& cell = memory.get();
        cell.formType = RE::ENUM_FORM_ID::kCELL;
        if (interior) {
            cell.cellFlags.set(RE::TESObjectCELL::Flag::kInterior);
        }
        return cell;
    }
}

TEST_CASE("Places: an exterior cell has its worldspace, and an interior's file offset is not taken for one")
{
    ZeroedObject<RE::TESWorldSpace> world;
    ZeroedObject<RE::TESObjectCELL> exteriorMemory;
    ZeroedObject<RE::TESObjectCELL> interiorMemory;
    auto& exterior = makeCell(exteriorMemory, false);
    auto& interior = makeCell(interiorMemory, true);
    exterior.worldSpace = &world.get();
    interior.tempDataOffset = 0x1234;

    CHECK(getWorldspace(exterior) == &world.get());
    CHECK(getWorldspace(interior) == nullptr);
}

TEST_CASE("PlayerTravel: the player goes to a position of a worldspace or an interior, not of an exterior cell or anything else")
{
    ZeroedObject<RE::TESWorldSpace> world;
    ZeroedObject<RE::TESObjectCELL> exteriorMemory;
    ZeroedObject<RE::TESObjectCELL> interiorMemory;
    ZeroedObject<RE::TESObjectARMO> armor;
    world.get().formType = RE::ENUM_FORM_ID::kWRLD;
    armor.get().formType = RE::ENUM_FORM_ID::kARMO;

    CHECK(isPlayerDestination(world.get()));
    CHECK(isPlayerDestination(makeCell(interiorMemory, true)));
    CHECK_FALSE(isPlayerDestination(makeCell(exteriorMemory, false)));
    CHECK_FALSE(isPlayerDestination(armor.get()));
}
