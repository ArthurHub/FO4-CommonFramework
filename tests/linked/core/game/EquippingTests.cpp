#include <catch2/catch_test_macros.hpp>

#include "ZeroedObject.h"
#include "core/game/Equipping.h"

using f4cf::game::EquippedWeapon;
using f4cf::game::getEquippedWeapons;
using f4cf::game::getHeldWeapon;
using f4cf::game::getWornArmor;
using f4cf::game::reequipHeldWeapon;
using f4cf::game::reequipItem;
using f4cf::tests::ZeroedObject;

// The equips themselves are the game's, and so is the lock of the equipped items: here is what answers before either is
// asked for, and the armor an actor's 3D has, which takes neither.

namespace
{
    /**
     * An actor with its 3D's slots, all bare, held as the game holds them, so the test's end frees none.
     */
    class DressedActor
    {
    public:
        DressedActor()
        {
            _biped.get().refCount = 1;
            _actor.get().biped.reset(&_biped.get());
            _actor.get().race = &_race.get();
        }

        RE::Actor& get()
        {
            return _actor.get();
        }

        RE::TESRace& race()
        {
            return _race.get();
        }

        /**
         * Puts a form in a slot, by the Creation Kit's number.
         */
        void dress(const int slot, RE::TESForm& form, const RE::ENUM_FORM_ID type)
        {
            form.formType = type;
            _biped.get().object[slot - 30].parent.object = &form;
        }

    private:
        ZeroedObject<RE::Actor> _actor;
        ZeroedObject<RE::BipedAnim> _biped;
        ZeroedObject<RE::TESRace> _race;
    };

    /**
     * Gives an armor one addon, in the test's memory: the game's array would take the game's.
     */
    void giveAddon(RE::TESObjectARMO& armor, RE::TESObjectARMO::ArmorAddon& addon)
    {
        struct ArrayMemory
        {
            void* data; // 00
            std::uint32_t capacity; // 08
            std::uint32_t pad0C;
            std::uint32_t size; // 10
            std::uint32_t pad14;
        };

        static_assert(sizeof(ArrayMemory) == sizeof(armor.modelArray));
        auto& memory = reinterpret_cast<ArrayMemory&>(armor.modelArray);
        memory.data = &addon;
        memory.capacity = 1;
        memory.size = 1;
    }
}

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
    REQUIRE_FALSE(getHeldWeapon(actor.get()));
    REQUIRE(getEquippedWeapons(actor.get()).empty());
}

TEST_CASE("Equipping: a weapon's data is its instance's, else its record's")
{
    ZeroedObject<RE::TESObjectWEAP> weapon;
    ZeroedObject<RE::TESObjectWEAP::InstanceData> instance;
    instance.get().refCount = 1;
    EquippedWeapon equipped{ .weapon = &weapon.get() };
    REQUIRE(&equipped.getData() == &weapon.get().weaponData);

    equipped.instance.reset(&instance.get());

    REQUIRE(&equipped.getData() == &instance.get());
}

TEST_CASE("Equipping: an actor whose 3D is not loaded wears nothing")
{
    ZeroedObject<RE::Actor> actor;

    REQUIRE_FALSE(getWornArmor(actor.get(), 30));
}

TEST_CASE("Equipping: the armor of a slot is the one worn there")
{
    DressedActor actor;
    ZeroedObject<RE::TESObjectARMO> hat;
    ZeroedObject<RE::TESObjectARMO> pipBoy;
    actor.dress(30, hat.get(), RE::ENUM_FORM_ID::kARMO);
    actor.dress(60, pipBoy.get(), RE::ENUM_FORM_ID::kARMO);

    REQUIRE(getWornArmor(actor.get(), 30) == &hat.get());
    REQUIRE(getWornArmor(actor.get(), 60) == &pipBoy.get());
    REQUIRE_FALSE(getWornArmor(actor.get(), 33));
}

TEST_CASE("Equipping: a number that is no biped slot has no armor, nor has a weapon's place after them")
{
    DressedActor actor;
    ZeroedObject<RE::TESObjectARMO> armor;
    actor.dress(62, armor.get(), RE::ENUM_FORM_ID::kARMO);

    REQUIRE_FALSE(getWornArmor(actor.get(), 62));
    REQUIRE_FALSE(getWornArmor(actor.get(), 29));
}

TEST_CASE("Equipping: each slot an armor fills answers it, also where the slot has its addon")
{
    DressedActor actor;
    ZeroedObject<RE::TESObjectARMO> hat;
    ZeroedObject<RE::TESObjectARMO> outfit;
    ZeroedObject<RE::TESObjectARMA> outfitPart;
    ZeroedObject<RE::TESObjectARMA> strayPart;
    RE::TESObjectARMO::ArmorAddon addon{ .index = 0, .armorAddon = &outfitPart.get() };
    giveAddon(outfit.get(), addon);
    actor.dress(30, hat.get(), RE::ENUM_FORM_ID::kARMO);
    actor.dress(33, outfit.get(), RE::ENUM_FORM_ID::kARMO);
    actor.dress(34, outfitPart.get(), RE::ENUM_FORM_ID::kARMA);
    actor.dress(35, strayPart.get(), RE::ENUM_FORM_ID::kARMA);

    REQUIRE(getWornArmor(actor.get(), 33) == &outfit.get());
    REQUIRE(getWornArmor(actor.get(), 34) == &outfit.get());
    REQUIRE_FALSE(getWornArmor(actor.get(), 35));
}

TEST_CASE("Equipping: bare skin is no armor worn, the race's or the actor's own")
{
    DressedActor actor;
    ZeroedObject<RE::TESObjectARMO> skin;
    actor.dress(33, skin.get(), RE::ENUM_FORM_ID::kARMO);
    REQUIRE(getWornArmor(actor.get(), 33) == &skin.get());

    SECTION("the race's")
    {
        actor.race().formSkin = &skin.get();
        REQUIRE_FALSE(getWornArmor(actor.get(), 33));
    }
    SECTION("the actor's own")
    {
        ZeroedObject<RE::TESNPC> npc;
        npc.get().formType = RE::ENUM_FORM_ID::kNPC_;
        npc.get().formSkin = &skin.get();
        actor.get().data.objectReference = &npc.get();
        REQUIRE_FALSE(getWornArmor(actor.get(), 33));
    }
}
