#include <catch2/catch_test_macros.hpp>

#include "ZeroedObject.h"
#include "core/game/DamageTypes.h"

using namespace f4cf::game;
using f4cf::tests::ZeroedObject;

TEST_CASE("DamageTypes: a damage type's kind is told by the resistance that stops it")
{
    ZeroedObject<RE::ActorValueInfo> damage, energy, fire, frost, electrical, radExposure, radIngestion, poison, magic;
    ZeroedObject<RE::ActorValue> zeroed;
    auto& values = zeroed.get();
    values.damageResistance = &damage.get();
    values.energyResistance = &energy.get();
    values.fireResistance = &fire.get();
    values.frostResistance = &frost.get();
    values.electricalResistance = &electrical.get();
    values.radExposureResistance = &radExposure.get();
    values.radIngestionResistance = &radIngestion.get();
    values.poisonResistance = &poison.get();
    values.magicResistance = &magic.get();

    CHECK(damageKindOfResistance(&damage.get(), values) == DamageKind::Physical);
    CHECK(damageKindOfResistance(&energy.get(), values) == DamageKind::Energy);
    CHECK(damageKindOfResistance(&fire.get(), values) == DamageKind::Fire);
    CHECK(damageKindOfResistance(&frost.get(), values) == DamageKind::Cryo);
    CHECK(damageKindOfResistance(&electrical.get(), values) == DamageKind::Electrical);
    CHECK(damageKindOfResistance(&radExposure.get(), values) == DamageKind::Radiation);
    CHECK(damageKindOfResistance(&radIngestion.get(), values) == DamageKind::Radiation);
    CHECK(damageKindOfResistance(&poison.get(), values) == DamageKind::Poison);

    // a resistance to none of them, and a type nothing resists
    CHECK_FALSE(damageKindOfResistance(&magic.get(), values));
    CHECK_FALSE(damageKindOfResistance(nullptr, values));
}

TEST_CASE("DamageTypes: a resistance the game has not set is no kind's")
{
    ZeroedObject<RE::ActorValue> unset;
    ZeroedObject<RE::ActorValueInfo> resistance;
    CHECK_FALSE(damageKindOfResistance(&resistance.get(), unset.get()));
    CHECK_FALSE(damageKindOfResistance(nullptr, unset.get()));
}
