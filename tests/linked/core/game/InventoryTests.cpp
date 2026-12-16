#include <catch2/catch_test_macros.hpp>

#include <cstddef>

#include "core/game/Inventory.h"

using f4cf::game::getInventoryStacks;
using f4cf::game::InventoryStack;

namespace
{
    /**
     * Memory for one of the game's objects, all zeros, as no game is there to make one: for what reads its fields only.
     */
    template <class T>
    class ZeroedObject
    {
    public:
        T& get()
        {
            return *reinterpret_cast<T*>(_bytes);
        }

    private:
        alignas(16) std::byte _bytes[sizeof(T)]{};
    };

    /**
     * A stack of an inventory, with no extra data. It starts with a holder, the inventory, so the last InventoryStack to go
     * does not have the game delete it.
     */
    class TestStack
    {
    public:
        explicit TestStack(const std::uint32_t count = 1)
        {
            stack().refCount = 1;
            stack().count = count;
        }

        RE::BGSInventoryItem::Stack& stack()
        {
            return _stack.get();
        }

        InventoryStack read(const std::uint32_t index = 0)
        {
            return { RE::ObjectRefHandle(), _object.get(), stack(), index };
        }

    private:
        ZeroedObject<RE::TESObjectMISC> _object;
        ZeroedObject<RE::BGSInventoryItem::Stack> _stack;
    };
}

TEST_CASE("Inventory: a reference with no inventory has no stacks")
{
    ZeroedObject<RE::TESObjectREFR> reference;
    ZeroedObject<RE::TESObjectMISC> object;

    REQUIRE(getInventoryStacks(reference.get()).empty());
    REQUIRE(getInventoryStacks(reference.get(), object.get()).empty());
}

TEST_CASE("Inventory: a stack in any equip slot is equipped, and one only locked is not")
{
    using Flag = InventoryStack::Flag;
    TestStack test;
    REQUIRE_FALSE(test.read().isEquipped());

    for (const auto flag : { Flag::kSlotIndex1, Flag::kSlotIndex2, Flag::kSlotIndex3 }) {
        test.stack().flags = flag;
        REQUIRE(test.read().isEquipped());
    }

    test.stack().flags = Flag::kEquipStateLocked;
    REQUIRE_FALSE(test.read().isEquipped());
}

TEST_CASE("Inventory: a stack read again after it grew is the same one, its fields those of each time")
{
    TestStack test(3);
    TestStack other(3);
    const auto before = test.read(0);

    test.stack().count = 5;
    const auto after = test.read(1);

    REQUIRE(after.isSameStack(before));
    REQUIRE(before.count == 3);
    REQUIRE(before.index == 0);
    REQUIRE(after.count == 5);
    REQUIRE(after.index == 1);
    REQUIRE_FALSE(other.read().isSameStack(before));
}

TEST_CASE("Inventory: a stack is kept alive by each copy read of it, and let go with the last")
{
    TestStack test;
    {
        const auto read = test.read();
        const auto copy = read;
        REQUIRE(test.stack().QRefCount() == 3);
    }
    REQUIRE(test.stack().QRefCount() == 1);
}

TEST_CASE("Inventory: a stack with no extra data has no mods, health or instance data, and is no quest's")
{
    TestStack test;
    const auto stack = test.read();

    REQUIRE_FALSE(stack.isQuestItem());
    REQUIRE_FALSE(stack.getHealth());
    REQUIRE_FALSE(stack.getInstanceData());
    REQUIRE(stack.getMods().empty());
    REQUIRE_FALSE(stack.getLegendaryMod());
}
