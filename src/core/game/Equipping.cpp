#include "Equipping.h"

#include <algorithm>

#include "BipedSlots.h"

namespace
{
    // how long a redraw waits for the weapon to be drawn before it asks again: the engine ignores a draw asked just
    // after the weapon's last switch settled
    constexpr std::chrono::milliseconds DRAW_RETRY{ 250 };

    /**
     * The armor of an actor's 3D whose addon, a part of it, fills a slot; null where none has the addon.
     */
    RE::TESObjectARMO* armorOfAddon(const RE::BipedAnim& biped, const RE::TESForm& addon)
    {
        for (int slot = game::FIRST_BIPED_SLOT; slot <= game::LAST_BIPED_SLOT; ++slot) {
            const auto form = biped.object[slot - game::FIRST_BIPED_SLOT].parent.object;
            const auto armor = form ? form->As<RE::TESObjectARMO>() : nullptr;
            if (armor && std::ranges::any_of(armor->modelArray, [&](const RE::TESObjectARMO::ArmorAddon& part) {
                    return part.armorAddon == &addon;
                })) {
                return armor;
            }
        }
        return nullptr;
    }

    /**
     * Whether an armor is an actor's bare skin, its own or its race's, which is an armor record too.
     */
    bool isSkin(const RE::Actor& actor, const RE::TESObjectARMO& armor)
    {
        const auto base = actor.GetObjectReference();
        const auto npc = base ? base->As<RE::TESNPC>() : nullptr;
        return (npc && npc->formSkin == &armor) || (actor.race && actor.race->formSkin == &armor);
    }
}

namespace f4cf::game
{
    /**
     * Every weapon an actor has equipped, its grenade or mine too, in the game's order; none for fists, or an actor with no
     * process, as one far away. It is the game's own list, read under its lock (AIProcess::middleHigh's equippedItems), and
     * the truth where more than one stack of an item reads as InventoryStack::isEquipped(). Game thread only.
     */
    std::vector<EquippedWeapon> getEquippedWeapons(const RE::Actor& actor)
    {
        std::vector<EquippedWeapon> weapons;
        const auto middleHigh = actor.currentProcess ? actor.currentProcess->middleHigh : nullptr;
        if (!middleHigh) {
            return weapons;
        }
        const RE::BSAutoLock lock{ middleHigh->equippedItemsLock };
        for (const auto& item : middleHigh->equippedItems) {
            if (const auto weapon = item.item.object ? item.item.object->As<RE::TESObjectWEAP>() : nullptr) {
                const auto equipped = weapon->IsThrownWeapon() ? nullptr : static_cast<RE::EquippedWeaponData*>(item.data.get());
                weapons.push_back(
                    { .weapon = weapon, .instance = item.item.instanceData, .equipped = RE::NiPointer<RE::EquippedWeaponData>(equipped), .equipIndex = item.equipIndex });
            }
        }
        return weapons;
    }

    /**
     * The gun or melee weapon in an actor's hand, drawn or holstered; none for fists. A grenade or a mine, equipped beside
     * it, is no held weapon: getEquippedWeapons() has those. Game thread only.
     */
    std::optional<EquippedWeapon> getHeldWeapon(const RE::Actor& actor)
    {
        for (auto& equipped : getEquippedWeapons(actor)) {
            if (!equipped.weapon->IsThrownWeapon()) {
                return std::move(equipped);
            }
        }
        return std::nullopt;
    }

    /**
     * The armor an actor wears in a biped slot (BipedSlots.h), as 30 for a hat or a helmet and 60 for the Pip-Boy; null for
     * none, bare skin, or an actor whose 3D is not loaded. Read from the actor's 3D (Actor::biped), quick enough for each
     * frame. An armor of several slots is in one of them, and the others have its addon (F4SE's Actor.psc, GetWornItem): each
     * answers the armor. Its mods are not in the record: getInventoryStacks(actor, *armor) has the stack. Game thread only.
     */
    RE::TESObjectARMO* getWornArmor(const RE::Actor& actor, const int slot)
    {
        const auto biped = actor.biped.get();
        if (!biped || bipedSlotBit(slot) == 0) {
            return nullptr;
        }
        const auto form = biped->object[slot - FIRST_BIPED_SLOT].parent.object;
        if (!form) {
            return nullptr;
        }
        const auto armor = form->Is(RE::ENUM_FORM_ID::kARMA) ? armorOfAddon(*biped, *form) : form->As<RE::TESObjectARMO>();
        return armor && !isSkin(actor, *armor) ? armor : nullptr;
    }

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
        // the weapon alone: what the game made as it equipped it is the game's to free as it unequips it
        const auto held = getHeldWeapon(actor).transform([](const EquippedWeapon& equipped) {
            return equipped.weapon;
        });
        return held && reequipItem(actor, **held) ? *held : nullptr;
    }

    /**
     * Has the game work out again what it keeps of an actor's items, after their data was changed in place: the
     * resistances its worn armor gives, the damage resistance too (ActorUtils::CalculateDamageTypeResistances calls
     * Actor::ResetArmorRating, 1309095), and the weight it carries, which the inventory weighs anew below 0
     * (TESObjectREFR::GetWeightInContainer, 1377567). A weapon's data needs none of it. Game thread only.
     */
    void refreshItemValues(RE::Actor& actor)
    {
        RE::ActorUtils::CalculateDamageTypeResistances(actor);
        if (actor.inventoryList) {
            actor.inventoryList->cachedWeight = -1.0f;
        }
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
