#include <catch2/catch_test_macros.hpp>

#include "ZeroedObject.h"
#include "core/game/Equipping.h"

using f4cf::game::reequipHeldWeapon;
using f4cf::game::reequipItem;
using f4cf::tests::ZeroedObject;

// The equips themselves are the game's: here is what answers before any is asked for.

TEST_CASE("Equipping: an item the actor does not carry is not equipped again")
{
    ZeroedObject<RE::Actor> actor;
    ZeroedObject<RE::TESObjectWEAP> weapon;

    REQUIRE_FALSE(reequipItem(actor.get(), weapon.get()));
}

TEST_CASE("Equipping: an actor with no process holds no weapon to equip again")
{
    ZeroedObject<RE::Actor> actor;

    REQUIRE_FALSE(reequipHeldWeapon(actor.get()));
}
