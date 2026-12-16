#include <catch2/catch_test_macros.hpp>

#include <algorithm>

#include "ZeroedObject.h"
#include "core/game/Placing.h"
#include "core/game/PowerArmor.h"

using namespace f4cf::game;
using f4cf::tests::ZeroedObject;

TEST_CASE("PowerArmor: an item with no keywords is no piece and fills no slot, one that takes none too")
{
    ZeroedObject<RE::TESObjectARMO> armor;
    ZeroedObject<RE::TESGlobal> global;
    armor.get().formType = RE::ENUM_FORM_ID::kARMO;
    global.get().formType = RE::ENUM_FORM_ID::kGLOB;

    REQUIRE_FALSE(isPowerArmorPiece(armor.get()));
    REQUIRE_FALSE(getPowerArmorSlot(armor.get()));
    REQUIRE_FALSE(isPowerArmorPiece(global.get()));
    REQUIRE_FALSE(getPowerArmorSlot(global.get()));
}

TEST_CASE("PowerArmor: a frame is furniture, and plain furniture is none")
{
    ZeroedObject<RE::TESFurniture> chair;
    ZeroedObject<RE::TESObjectARMO> armor;
    chair.get().formType = RE::ENUM_FORM_ID::kFURN;
    armor.get().formType = RE::ENUM_FORM_ID::kARMO;

    REQUIRE_FALSE(isPowerArmorFrame(chair.get()));
    REQUIRE_FALSE(isPowerArmorFrame(armor.get()));
}

TEST_CASE("PowerArmor: an actor with no inventory wears no piece")
{
    ZeroedObject<RE::Actor> actor;

    REQUIRE(std::ranges::none_of(getWornPowerArmor(actor.get()), [](const auto& piece) {
        return piece.has_value();
    }));
}

TEST_CASE("Placing: a reference that is not there is never shown")
{
    DelayedEnable enable{ RE::ObjectRefHandle() };

    REQUIRE_FALSE(enable.poll());
    REQUIRE_FALSE(enable.poll());
    REQUIRE_FALSE(enable.poll());
}
