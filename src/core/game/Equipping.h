#pragma once

#include <chrono>
#include <optional>

#include "Inventory.h"

// Equipping what an actor carries, and building again what it wears, as a change of the item in place needs.
namespace f4cf::game
{
    bool equipStack(RE::Actor& actor, const InventoryStack& stack);
    bool reequipItem(RE::Actor& actor, RE::TESBoundObject& object);
    RE::TESObjectWEAP* reequipHeldWeapon(RE::Actor& actor);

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
