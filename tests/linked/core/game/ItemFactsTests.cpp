#include <catch2/catch_test_macros.hpp>

#include "ZeroedObject.h"
#include "core/game/ItemFacts.h"

using f4cf::game::getDefaultMods;
using f4cf::game::getWeaponAmmo;
using f4cf::game::isNonPlayable;
using f4cf::tests::ZeroedObject;

TEST_CASE("ItemFacts: a weapon's ammo and magazine are its record's where it has no instance data")
{
    ZeroedObject<RE::TESObjectWEAP> weapon;
    ZeroedObject<RE::TESAmmo> ammo;
    weapon.get().weaponData.ammo = &ammo.get();
    weapon.get().weaponData.ammoCapacity = 12;

    const auto read = getWeaponAmmo(weapon.get(), nullptr);

    REQUIRE(read.ammo == &ammo.get());
    REQUIRE(read.capacity == 12);
    REQUIRE(read.perMagazine == 12);
}

TEST_CASE("ItemFacts: a weapon's instance data says its ammo and magazine over its record")
{
    ZeroedObject<RE::TESObjectWEAP> weapon;
    ZeroedObject<RE::TESAmmo> recordAmmo;
    ZeroedObject<RE::TESAmmo> builtAmmo;
    ZeroedObject<RE::TESObjectWEAP::InstanceData> instance;
    weapon.get().weaponData.ammo = &recordAmmo.get();
    weapon.get().weaponData.ammoCapacity = 12;
    instance.get().ammo = &builtAmmo.get();
    instance.get().ammoCapacity = 30;

    const auto read = getWeaponAmmo(weapon.get(), &instance.get());

    REQUIRE(read.ammo == &builtAmmo.get());
    REQUIRE(read.perMagazine == 30);
}

TEST_CASE("ItemFacts: ammo that holds charges fills a magazine by itself, whatever its shots")
{
    ZeroedObject<RE::TESObjectWEAP> weapon;
    ZeroedObject<RE::TESAmmo> core;
    core.get().data.health = 100;
    weapon.get().weaponData.ammo = &core.get();
    weapon.get().weaponData.ammoCapacity = 500;

    const auto read = getWeaponAmmo(weapon.get(), nullptr);

    REQUIRE(read.capacity == 500);
    REQUIRE(read.perMagazine == 1);
}

TEST_CASE("ItemFacts: a weapon with ammo and no capacity takes one a magazine, one with no ammo none")
{
    ZeroedObject<RE::TESObjectWEAP> weapon;
    ZeroedObject<RE::TESAmmo> ammo;
    REQUIRE(getWeaponAmmo(weapon.get(), nullptr).ammo == nullptr);
    REQUIRE(getWeaponAmmo(weapon.get(), nullptr).perMagazine == 0);

    weapon.get().weaponData.ammo = &ammo.get();

    REQUIRE(getWeaponAmmo(weapon.get(), nullptr).capacity == 0);
    REQUIRE(getWeaponAmmo(weapon.get(), nullptr).perMagazine == 1);
}

TEST_CASE("ItemFacts: an item with no object template comes with no mods")
{
    ZeroedObject<RE::TESObjectWEAP> weapon;

    REQUIRE(getDefaultMods(weapon.get()).empty());
}

TEST_CASE("ItemFacts: the non-playable flag is read where each type has it")
{
    ZeroedObject<RE::TESObjectWEAP> weapon;
    ZeroedObject<RE::TESObjectARMO> armor;
    ZeroedObject<RE::TESAmmo> ammo;
    ZeroedObject<RE::TESObjectMISC> misc;
    weapon.get().formType = RE::ENUM_FORM_ID::kWEAP;
    armor.get().formType = RE::ENUM_FORM_ID::kARMO;
    ammo.get().formType = RE::ENUM_FORM_ID::kAMMO;
    misc.get().formType = RE::ENUM_FORM_ID::kMISC;
    REQUIRE_FALSE(isNonPlayable(weapon.get()));
    REQUIRE_FALSE(isNonPlayable(armor.get()));
    REQUIRE_FALSE(isNonPlayable(ammo.get()));

    weapon.get().weaponData.flags.set(RE::WEAPON_FLAGS::kNotPlayable);
    armor.get().formFlags = RE::TESObjectARMO::RecordFlags::kNonPlayable;
    ammo.get().data.flags = std::to_underlying(RE::AMMO_DATA::Flag::kNonPlayable);
    misc.get().formFlags = RE::TESObjectARMO::RecordFlags::kNonPlayable;

    REQUIRE(isNonPlayable(weapon.get()));
    REQUIRE(isNonPlayable(armor.get()));
    REQUIRE(isNonPlayable(ammo.get()));
    REQUIRE_FALSE(isNonPlayable(misc.get()));
}
