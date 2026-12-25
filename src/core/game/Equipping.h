#pragma once

#include <chrono>
#include <optional>
#include <vector>

#include "Inventory.h"

// What an actor holds and wears, equipping what it carries, and building again what it has equipped, as a change of the
// item in place needs.
namespace f4cf::game
{
    /**
     * A weapon an actor has equipped, as getEquippedWeapons() found it. It keeps the game's data alive, so a change made to
     * it can be taken back after another weapon is equipped.
     */
    struct EquippedWeapon
    {
        // never null
        RE::TESObjectWEAP* weapon = nullptr;
        // the weapon as the game built it with its mods, null where it has no data of its own
        RE::BSTSmartPointer<RE::TBO_InstanceData> instance;
        // what the game made as it equipped the weapon: its aim model with a copy of the aim model's data, its muzzle flash,
        // the rounds loaded. Null for a thrown weapon, whose data is not known to be of this type
        RE::NiPointer<RE::EquippedWeaponData> equipped;
        // the place the game's calls tell it by, as Actor::GetCurrentAmmoCount
        RE::BGSEquipIndex equipIndex{};

        /**
         * The weapon's data: its instance's, else its record's, which every copy of the weapon shares, so a change to that is
         * one to all of them.
         */
        [[nodiscard]] RE::TESObjectWEAP::InstanceData& getData() const
        {
            return instance ? *static_cast<RE::TESObjectWEAP::InstanceData*>(instance.get()) : weapon->weaponData;
        }
    };

    std::vector<EquippedWeapon> getEquippedWeapons(const RE::Actor& actor);
    std::optional<EquippedWeapon> getHeldWeapon(const RE::Actor& actor);
    RE::TESObjectARMO* getWornArmor(const RE::Actor& actor, int slot);

    bool equipStack(RE::Actor& actor, const InventoryStack& stack);
    bool reequipItem(RE::Actor& actor, RE::TESBoundObject& object);
    RE::TESObjectWEAP* reequipHeldWeapon(RE::Actor& actor);
    void refreshItemValues(RE::Actor& actor);

    /**
     * Draws the player's weapon again after a re-equip (reequipItem(), reequipHeldWeapon(), and what attachMod() and
     * removeMod() do to an equipped item), which at times leaves the weapon holstered on VR, the hand empty until the
     * trigger draws it. Make one only where the weapon was drawn before the change, and poll() it each frame once the
     * weapon is equipped again. The player's alone. Game thread only.
     */
    class WeaponRedraw
    {
    public:
        bool poll();

    private:
        std::optional<std::chrono::steady_clock::time_point> _lastAsk;
        int _asks = 0;
    };
}
