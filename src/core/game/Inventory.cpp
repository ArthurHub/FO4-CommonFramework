#include "Inventory.h"

#include <ranges>
#include <span>

#include "Forms.h"
#include "GameText.h"
#include "SpareWrite.h"

namespace
{
    using game::InventoryStack;

    /**
     * The stacks of a reference's inventory, of one object where `only` is not null.
     */
    std::vector<InventoryStack> readStacks(RE::TESObjectREFR& reference, const RE::TESBoundObject* only)
    {
        std::vector<InventoryStack> stacks;
        const auto inventory = reference.inventoryList;
        if (!inventory) {
            return stacks;
        }
        const auto handle = reference.GetHandle();
        const RE::BSAutoReadLock lock{ inventory->rwLock };
        for (const auto& item : inventory->data) {
            if (!item.object || (only && item.object != only)) {
                continue;
            }
            std::uint32_t index = 0;
            for (auto stack = item.stackData.get(); stack; stack = stack->nextStack.get(), ++index) {
                stacks.emplace_back(handle, *item.object, *stack, index);
            }
        }
        return stacks;
    }
}

namespace f4cf::game
{
    InventoryStack::InventoryStack(const RE::ObjectRefHandle reference, RE::TESBoundObject& object, RE::BGSInventoryItem::Stack& stack, const std::uint32_t index)
        : object(&object),
          index(index),
          count(stack.GetCount()),
          flags(stack.flags),
          _reference(reference),
          _stack(&stack)
    {}

    /**
     * Whether a quest needs the stack, as the game tells it for the stack and not for the item: one copy of an item can be
     * a quest's and another not.
     */
    bool InventoryStack::isQuestItem() const
    {
        return locked([&] {
            // the game's call walks to the place and reads that stack's extra data only, so the stack is the first of an
            // item of its own, wherever it is in the inventory now; it does not check for a stack with none
            return _stack->extra && RE::BGSInventoryItem{ object, _stack }.IsQuestObject(0);
        });
    }

    /**
     * The stack's name as the game shows it, in UTF-8: the one the player gave it, or the one its mods make, else the
     * record's. Empty for an item with no name, as scripts' tokens are.
     */
    std::string InventoryStack::getName() const
    {
        const auto shown = locked([&] {
            // the first stack of an item of its own, as isQuestItem()
            const auto name = _stack->extra ? RE::BGSInventoryItem{ object, _stack }.GetDisplayFullName(0) : nullptr;
            return std::string(name ? name : "");
        });
        return shown.empty() ? getFormName(*object) : gameTextToUtf8(shown);
    }

    /**
     * The stack's health, 0 to 1: a power armor piece's condition, a fusion core's charge. None where the game keeps none,
     * which is full health for an item that has any.
     */
    std::optional<float> InventoryStack::getHealth() const
    {
        return readExtra<RE::ExtraHealth>([](const RE::ExtraHealth& extra) {
            return extra.health;
        });
    }

    /**
     * The stack's own instance data, the item as the game built it with its mods: a weapon's is a
     * TESObjectWEAP::InstanceData, an armor's a TESObjectARMO::InstanceData. Null where it has none: the item is then as its
     * record, whose data is `object->GetBaseInstanceData()`, a part of the record no smart pointer may take.
     */
    RE::BSTSmartPointer<RE::TBO_InstanceData> InventoryStack::getInstanceData() const
    {
        return readExtra<RE::ExtraInstanceData>([](const RE::ExtraInstanceData& extra) {
            return extra.data;
        }).value_or(nullptr);
    }

    /**
     * The mods on the stack as the game lists them, in its order. Not all are attached: one can be `disabled`, and one can
     * be dead (isLiveMod()).
     */
    std::vector<RE::BGSMod::ObjectIndexData> InventoryStack::getMods() const
    {
        return readExtra<RE::BGSObjectInstanceExtra>([](const RE::BGSObjectInstanceExtra& extra) {
            const auto mods = extra.values ? extra.GetIndexData() : std::span<RE::BGSMod::ObjectIndexData>();
            return std::vector(mods.begin(), mods.end());
        }).value_or(std::vector<RE::BGSMod::ObjectIndexData>());
    }

    /**
     * The stack's legendary effect, the mod that gives it. Null for an item that is not legendary.
     */
    RE::BGSMod::Attachment::Mod* InventoryStack::getLegendaryMod() const
    {
        return locked([&] {
            return _stack->extra ? _stack->extra->GetLegendaryMod() : nullptr;
        });
    }

    /**
     * Every stack of a reference's inventory, each item's one after the other in their places; none for a reference with no
     * inventory. The lock is released on return, so the game may be told to remove or equip them. That changes the places
     * of the item's stacks after the one it acts on: remove from the last to the first, and after any other change take
     * the stacks again. Game thread only.
     */
    std::vector<InventoryStack> getInventoryStacks(RE::TESObjectREFR& reference)
    {
        return readStacks(reference, nullptr);
    }

    /**
     * The stacks of one item in a reference's inventory, in their places; none where it has none of it. As
     * getInventoryStacks(reference).
     */
    std::vector<InventoryStack> getInventoryStacks(RE::TESObjectREFR& reference, const RE::TESBoundObject& object)
    {
        return readStacks(reference, &object);
    }

    /**
     * Adds an amount of an item to a reference's inventory, silently, as RobCo PALM's Spawner does on VR
     * (TESObjectREFR::AddInventoryItem, address library 78185), and gives back how many it has then
     * (GetInventoryObjectCount, 333415). The item's stacks are to be taken again after. Game thread only.
     */
    std::uint32_t addToInventory(RE::TESObjectREFR& reference, RE::TESBoundObject& object, const std::uint32_t count)
    {
        reference.AddInventoryItem(&object, nullptr, count, nullptr, nullptr, nullptr);
        return reference.GetInventoryObjectCount(&object);
    }

    /**
     * Destroys a whole stack of a reference's inventory, whatever it is, equipped or a quest's too
     * (TESObjectREFR::RemoveItem by its place). The item's stacks after it move up a place: go from the last stack to the
     * first, and those still to remove hold. Game thread only.
     */
    void removeStack(RE::TESObjectREFR& reference, const InventoryStack& stack)
    {
        RE::TESObjectREFR::RemoveItemData data(stack.object, static_cast<std::int32_t>(stack.count));
        data.stackData.push_back(stack.index);
        data.reason = RE::ITEM_REMOVE_REASON::kNone;
        reference.RemoveItem(data);
    }

    /**
     * Destroys everything in a reference's inventory (removeStack()), equipped and quest items too. Game thread only.
     */
    void emptyInventory(RE::TESObjectREFR& reference)
    {
        for (const auto& stack : getInventoryStacks(reference) | std::views::reverse) {
            removeStack(reference, stack);
        }
    }

    /**
     * Gives one copy of a stack a custom name, as the workbench's rename does (BGSInventoryItem::WriteTextExtra, vtable
     * 1392075), unless a message or a quest names it. A stack of more than one has the copy split off it, not equipped: take
     * the stacks again after, whose getName() tells whether it took. The game gets the text as it is. Game thread only.
     */
    void renameStack(RE::TESObjectREFR& reference, const InventoryStack& stack, const std::string& name)
    {
        RE::BGSInventoryItem::CheckStackIDFunctor compare(stack.index);
        RE::BGSInventoryItem::WriteTextExtra write(name.c_str());
        if (stack.isEquipped() && stack.count > 1) {
            SpareWrite spare(write);
            reference.FindAndWriteStackDataForInventoryItem(stack.object, compare, spare);
        } else {
            reference.FindAndWriteStackDataForInventoryItem(stack.object, compare, write);
        }
    }

    /**
     * Whether an entry of an item's mods is a mod the game has. A plugin no longer loaded leaves a dead one, its form ID 0,
     * which applies nothing.
     */
    bool isLiveMod(const RE::BGSMod::ObjectIndexData& mod)
    {
        return RE::TESForm::GetFormByID<RE::BGSMod::Attachment::Mod>(mod.objectID) != nullptr;
    }
}
