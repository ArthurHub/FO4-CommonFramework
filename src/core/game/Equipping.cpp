#include "Equipping.h"

#include <algorithm>

namespace
{
    // how long a redraw waits for the weapon to be drawn before it asks again: the engine ignores a draw asked just
    // after the weapon's last switch settled
    constexpr std::chrono::milliseconds DRAW_RETRY{ 250 };

    /**
     * The gun or melee weapon in an actor's hand, null for fists, a grenade or a mine. Read under the equipped items'
     * lock, AIProcess::middleHigh's.
     */
    RE::TESObjectWEAP* findHeldWeapon(const RE::Actor& actor)
    {
        const auto middleHigh = actor.currentProcess ? actor.currentProcess->middleHigh : nullptr;
        if (!middleHigh) {
            return nullptr;
        }
        const RE::BSAutoLock lock{ middleHigh->equippedItemsLock };
        for (const auto& equipped : middleHigh->equippedItems) {
            const auto weapon = equipped.item.object ? equipped.item.object->As<RE::TESObjectWEAP>() : nullptr;
            if (weapon && weapon->weaponData.type != RE::WEAPON_TYPE::kGrenade && weapon->weaponData.type != RE::WEAPON_TYPE::kMine) {
                return weapon;
            }
        }
        return nullptr;
    }
}

namespace f4cf::game
{
    /**
     * Equips a stack an actor carries, in place of what it holds or wears in the stack's slots, with its sound, as RobCo
     * PALM does on VR (ActorEquipManager::EquipObject, address library 988029). False where the game refuses it; else it
     * is done on a later frame: take the stacks again until one of the item is equipped, as its place may change. Not for
     * a power armor piece, which goes on a frame. Game thread only.
     */
    bool equipStack(RE::Actor& actor, const InventoryStack& stack)
    {
        const auto manager = RE::ActorEquipManager::GetSingleton();
        if (!manager) {
            return false;
        }
        const RE::BGSObjectInstance instance(stack.object, stack.getInstanceData().get());
        return manager->EquipObject(&actor, instance, stack.index, 1, nullptr, false, false, true, true, false);
    }

    /**
     * Unequips the equipped stack of an item and equips it again, so the game builds it anew from its data, as its own
     * PostModifyInventoryItemMod (1153963) does after a mod write. The equip is queued: the item is equipped again on a
     * later frame. False where no stack of it is equipped. Where several read as equipped (InventoryStack::isEquipped()), it
     * takes the first, which may not be the one held. A weapon the player had drawn needs a WeaponRedraw. Game thread only.
     */
    bool reequipItem(RE::Actor& actor, RE::TESBoundObject& object)
    {
        const auto stacks = getInventoryStacks(actor, object);
        const auto equipped = std::ranges::find_if(stacks, &InventoryStack::isEquipped);
        if (equipped == stacks.end()) {
            return false;
        }
        const auto manager = RE::ActorEquipManager::GetSingleton();
        if (!manager) {
            return false;
        }
        const RE::BGSObjectInstance unequip(&object, nullptr);
        manager->UnequipObject(&actor, &unequip, 1, nullptr, 0xFFFFFFFF, false, false, true, false, nullptr);
        const RE::BGSObjectInstance equip(&object, nullptr);
        manager->EquipObject(&actor, equip, equipped->index, 1, nullptr, true, false, true, false, false);
        return true;
    }

    /**
     * Equips the gun or melee weapon in an actor's hand again (reequipItem()), so what the game works out only as it equips
     * a weapon is worked out anew, as its aim model's cone of fire from the perk entry points. The weapon, null where none
     * of the inventory is held: fists, a grenade, a mine. Game thread only.
     */
    RE::TESObjectWEAP* reequipHeldWeapon(RE::Actor& actor)
    {
        const auto held = findHeldWeapon(actor);
        return held && reequipItem(actor, *held) ? held : nullptr;
    }

    /**
     * Whether the weapon is drawn, or no player is there. Until it is, asks the game to draw it at the first call and every
     * DRAW_RETRY after (PlayerCharacter::DrawWeaponMagicHands, VR's vtable +0x648, as the game's own equip draw calls it).
     * It never gives up: the caller stops polling after a time of its own, some seconds, and leaves the draw to the trigger.
     */
    bool WeaponRedraw::poll()
    {
        const auto player = RE::PlayerCharacter::GetSingleton();
        if (!player || player->GetWeaponMagicDrawn()) {
            return true;
        }
        const auto now = std::chrono::steady_clock::now();
        if (!_lastAsk || now - *_lastAsk >= DRAW_RETRY) {
            _lastAsk = now;
            ++_asks;
            player->DrawWeaponMagicHands(true);
            logger::info("The weapon is not drawn again after its re-equip, so it is drawn (ask {})", _asks);
        }
        return false;
    }
}
