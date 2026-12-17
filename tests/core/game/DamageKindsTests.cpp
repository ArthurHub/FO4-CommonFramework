#include <catch2/catch_test_macros.hpp>

#include "core/game/DamageKinds.h"

using namespace f4cf::game;

TEST_CASE("DamageKinds: each kind's ID goes both ways")
{
    for (const auto kind : { DamageKind::Physical, DamageKind::Energy, DamageKind::Fire, DamageKind::Cryo, DamageKind::Electrical, DamageKind::Radiation, DamageKind::Poison }) {
        CHECK(damageKindFromId(damageKindId(kind)) == kind);
    }
    CHECK(damageKindId(DamageKind::Physical) == "physical");
    CHECK(damageKindId(DamageKind::Poison) == "poison");
}

TEST_CASE("DamageKinds: any other text is no kind's ID")
{
    CHECK_FALSE(damageKindFromId("Energy"));
    CHECK_FALSE(damageKindFromId("dtEnergy"));
    CHECK_FALSE(damageKindFromId(""));
}

TEST_CASE("DamageKinds: a keyword names the kind of a weapon the game's data has as energy")
{
    CHECK(weaponKeywordDamageKind("WeaponTypeCryolater") == DamageKind::Cryo);
    CHECK(weaponKeywordDamageKind("WeaponTypeFlamer") == DamageKind::Fire);
    CHECK(weaponKeywordDamageKind("WeaponTypeShishkebab") == DamageKind::Fire);
    CHECK(weaponKeywordDamageKind("AnimsLightningGun") == DamageKind::Electrical);
    // an energy weapon that is one, the spelling the game has not, and none
    CHECK_FALSE(weaponKeywordDamageKind("WeaponTypeLaser"));
    CHECK_FALSE(weaponKeywordDamageKind("WeaponTypeCryolator"));
    CHECK_FALSE(weaponKeywordDamageKind(""));
}
