#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

// The inventory of any reference, the player, an actor or a container: its stacks, taken at once under the inventory's lock
// and read after it, so what a mod does with them, which the game locks the inventory for, is never done under the lock;
// and adding, removing and renaming. Equipping is in Equipping.h, object mods in ObjectMods.h.
namespace f4cf::game
{
    /**
     * One stack of an item in an inventory, as getInventoryStacks() found it. It keeps the game's stack alive, so it can be
     * read after the stack left the inventory, but is for the work at hand, not to keep over frames. The fields are those of
     * the time it was taken. Each method reads the stack as it is now, under the inventory's lock, as the game writes a
     * stack's extra data in place under it. Game thread only.
     */
    class InventoryStack
    {
    public:
        using Flag = RE::BGSInventoryItem::Stack::Flag;

        // Internal: made by getInventoryStacks(), under the inventory's lock
        InventoryStack(RE::ObjectRefHandle reference, RE::TESBoundObject& object, RE::BGSInventoryItem::Stack& stack, std::uint32_t index);

        /**
         * Whether the game marks it as held or worn: the whole stack, where one copy of several is. More than one stack of an
         * item can have the mark, with one copy equipped, as a copy split off an equipped stack can keep it (renameStack(),
         * StackCopy::Spare in ObjectMods.h).
         */
        [[nodiscard]] bool isEquipped() const
        {
            return flags.any(Flag::kSlotMask);
        }

        /**
         * Whether the two are one stack of the game's, read at two times, as before and after an add: its place and count
         * may differ.
         */
        [[nodiscard]] bool isSameStack(const InventoryStack& other) const
        {
            return _stack == other._stack;
        }

        [[nodiscard]] bool isQuestItem() const;
        [[nodiscard]] std::string getName() const;
        [[nodiscard]] std::optional<float> getHealth() const;
        [[nodiscard]] RE::BSTSmartPointer<RE::TBO_InstanceData> getInstanceData() const;
        [[nodiscard]] std::vector<RE::BGSMod::ObjectIndexData> getMods() const;
        [[nodiscard]] RE::BGSMod::Attachment::Mod* getLegendaryMod() const;

        /**
         * What `read` makes of the stack's extra data of a type, none where it has none:
         * `stack.readExtra<RE::ExtraHealth>([](const RE::ExtraHealth& extra) { return extra.health; })`. It runs under the
         * inventory's lock: copy the value out, keep no pointer to the extra data, and change no inventory in it.
         */
        template <class Extra, class Read>
        [[nodiscard]] auto readExtra(Read&& read) const -> std::optional<std::decay_t<std::invoke_result_t<Read, const Extra&>>>
        {
            return locked([&]() -> std::optional<std::decay_t<std::invoke_result_t<Read, const Extra&>>> {
                const Extra* extra = _stack->extra ? _stack->extra->template GetByType<Extra>() : nullptr;
                if (!extra) {
                    return std::nullopt;
                }
                return std::forward<Read>(read)(*extra);
            });
        }

        RE::TESBoundObject* object = nullptr; // never null
        std::uint32_t index = 0; // its place in its item's chain of stacks, which the engine's calls tell it by
        std::uint32_t count = 0;
        REX::EnumSet<Flag, std::uint16_t> flags;

    private:
        /**
         * Runs a read under the lock of the inventory the stack was found in, without it where the reference is gone. The
         * reference is held for the read, as the lock is in its inventory.
         */
        template <class Read>
        auto locked(Read&& read) const
        {
            const auto reference = _reference ? _reference.get() : RE::NiPointer<RE::TESObjectREFR>();
            const RE::BSAutoReadLock lock{ reference && reference->inventoryList ? &reference->inventoryList->rwLock : nullptr };
            return std::forward<Read>(read)();
        }

        // a handle, not a pointer per stack: a reference counts its holders in 10 bits, fewer than the stacks of a large inventory
        RE::ObjectRefHandle _reference;
        // the stack, not its extra data list: CommonLib has no destructor for a list, so the last release of one would leak what is in it
        RE::BSTSmartPointer<RE::BGSInventoryItem::Stack> _stack;
    };

    std::vector<InventoryStack> getInventoryStacks(RE::TESObjectREFR& reference);
    std::vector<InventoryStack> getInventoryStacks(RE::TESObjectREFR& reference, const RE::TESBoundObject& object);

    std::uint32_t addToInventory(RE::TESObjectREFR& reference, RE::TESBoundObject& object, std::uint32_t count);
    void removeStack(RE::TESObjectREFR& reference, const InventoryStack& stack);
    void emptyInventory(RE::TESObjectREFR& reference);
    void renameStack(RE::TESObjectREFR& reference, const InventoryStack& stack, const std::string& name);

    bool isLiveMod(const RE::BGSMod::ObjectIndexData& mod);
}
