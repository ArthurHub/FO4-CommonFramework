#include "ObjectMods.h"

#include <algorithm>
#include <functional>

#include "Equipping.h"
#include "SpareWrite.h"

namespace
{
    using game::InventoryStack;
    using game::isLiveMod;
    using game::StackCopy;

    /**
     * Moves the dead mods of a stack's instance to the end of its list, the live ones keeping their order, in place under
     * the inventory's write lock: the same entries in the same buffer, each dead one still there. Answers how many live
     * ones were after a dead one.
     */
    std::size_t moveDeadModsLast(RE::TESObjectREFR& reference, const InventoryStack& target)
    {
        if (!reference.inventoryList) {
            return 0;
        }
        const RE::BSAutoWriteLock lock{ reference.inventoryList->rwLock };
        for (auto& item : reference.inventoryList->data) {
            if (item.object != target.object) {
                continue;
            }
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                if (index != target.index) {
                    continue;
                }
                const auto extra = stack->extra.get();
                const auto instance = extra ? extra->GetByType<RE::BGSObjectInstanceExtra>() : nullptr;
                if (!instance || !instance->values) {
                    return 0;
                }
                const auto mods = instance->GetIndexData();
                const auto firstDead = std::ranges::find_if_not(mods, isLiveMod);
                const auto live = std::ranges::count_if(firstDead, mods.end(), isLiveMod);
                std::ranges::stable_partition(mods, isLiveMod);
                return static_cast<std::size_t>(live);
            }
        }
        return 0;
    }

    /**
     * Attaches or removes a mod as the game's own GameScript::ModifyInventoryItemMod does (the Papyrus natives' backend,
     * the VR address library's 608383, read in the VR binary), without its refusal of an item carried more than once:
     * BGSInventoryItem::ModifyModDataFunctor (vtable 1045422; slot 0 to attach, 0xFF to remove) written to the stack at its
     * place through BGSInventoryList::FindAndWriteStackDataForItem (1354005), then an equipped item equipped again.
     */
    bool modifyMod(RE::TESObjectREFR& reference, const InventoryStack& stack, RE::BGSMod::Attachment::Mod& mod, const bool attach, const StackCopy copy)
    {
        // the engine's BGSObjectInstanceExtra::RemoveMod (1136607), which its AddMod and RemoveInvalidMods call too, counts
        // only the live mods before the one it removes, and removes by that count in the whole list: a dead one before it
        // would make it take off the wrong one
        const auto mods = stack.getMods();
        const auto dead = std::ranges::count_if(mods, std::not_fn(isLiveMod));
        if (dead > 0) {
            if (const auto passed = moveDeadModsLast(reference, stack); passed > 0) {
                logger::info("Moved {} dead mods of {:08X} (stack {}) to the end of its list, past {} live ones", dead, stack.object->formID, stack.index, passed);
            }
        }

        const bool equipped = stack.isEquipped() && copy == StackCopy::Equipped;
        const bool spareOfEquipped = stack.isEquipped() && copy == StackCopy::Spare && stack.count > 1;
        bool success = true;
        RE::BGSInventoryItem::CheckStackIDFunctor compare(stack.index);
        RE::BGSInventoryItem::ModifyModDataFunctor write(&mod, attach ? 0 : static_cast<std::int8_t>(-1), attach, &success);
        // BGSInventoryItem::WriteStackData (224388, VR 0x1B0690) copies the stack's flags to the copy it splits off, and only
        // with this takes the equipped ones off the stack left; it does not read it for a single copy, which it does not split
        write.transferEquippedToSplitStack = equipped && stack.count > 1;
        if (spareOfEquipped) {
            game::SpareWrite spare(write);
            reference.FindAndWriteStackDataForInventoryItem(stack.object, compare, spare);
        } else {
            reference.FindAndWriteStackDataForInventoryItem(stack.object, compare, write);
        }

        // a removal's success is the count of live mods before above the count of every mod after, which dead mods, counted
        // after only, make false
        const bool written = success || (!attach && dead > 0);
        if (!written || !equipped) {
            return written;
        }
        if (write.equipLocked) {
            logger::warn("{:08X} is equip-locked, so it is not equipped again after its mod change", stack.object->formID);
            return true;
        }
        if (const auto actor = reference.As<RE::Actor>()) {
            game::reequipItem(*actor, *stack.object);
        }
        return true;
    }
}

namespace f4cf::game
{
    /**
     * Attaches a mod to one copy of a stack as the workbench does, splitting it off a stack of more than one: take the
     * stacks again after. Whether the mod fits is the caller's to check. False where the game did not write it. The mod is
     * on at once; an equipped item is equipped again on a later frame, a weapon the player had drawn then needing a
     * WeaponRedraw. Any reference; game thread only.
     */
    bool attachMod(RE::TESObjectREFR& reference, const InventoryStack& stack, RE::BGSMod::Attachment::Mod& mod, const StackCopy copy)
    {
        return modifyMod(reference, stack, mod, true, copy);
    }

    /**
     * Takes a mod off one copy of a stack, the equipped one of an equipped stack, as attachMod() puts one on. False where
     * the game did not write it. For a stack with dead mods (isLiveMod()) the game cannot tell, so the answer is true: take
     * the stacks again and look.
     */
    bool removeMod(RE::TESObjectREFR& reference, const InventoryStack& stack, RE::BGSMod::Attachment::Mod& mod)
    {
        return modifyMod(reference, stack, mod, false, StackCopy::Equipped);
    }
}
