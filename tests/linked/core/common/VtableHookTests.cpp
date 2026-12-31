#include <catch2/catch_test_macros.hpp>

#include <array>
#include <cstdint>

#include <windows.h>

#include "core/common/VtableHook.h"

using namespace f4cf;

namespace
{
    using Fn = int (*)(void*, int);

    int first(void*, const int value)
    {
        return value + 1;
    }

    int second(void*, const int value)
    {
        return value + 2;
    }

    Fn s_original = nullptr;
    Fn s_laterOriginal = nullptr;

    int hook(void* self, const int value)
    {
        return s_original(self, value) + 100;
    }

    int laterHook(void* self, const int value)
    {
        return s_laterOriginal(self, value) + 1000;
    }

    /**
     * A vtable of two functions on a read-only page, as a class's is.
     */
    class Vtable
    {
    public:
        Vtable(const Fn slot0, const Fn slot1)
            : _slots(static_cast<Fn*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE)))
        {
            REQUIRE(_slots);
            _slots[0] = slot0;
            _slots[1] = slot1;
            DWORD before = 0;
            REQUIRE(VirtualProtect(_slots, 0x1000, PAGE_READONLY, &before));
        }

        ~Vtable()
        {
            VirtualFree(_slots, 0, MEM_RELEASE);
        }

        Vtable(const Vtable&) = delete;
        Vtable& operator=(const Vtable&) = delete;

        std::uintptr_t address() const
        {
            return reinterpret_cast<std::uintptr_t>(_slots);
        }

        int call(const std::size_t slot, const int value) const
        {
            return _slots[slot](nullptr, value);
        }

        bool isReadOnly() const
        {
            MEMORY_BASIC_INFORMATION info{};
            VirtualQuery(_slots, &info, sizeof(info));
            return info.Protect == PAGE_READONLY;
        }

    private:
        Fn* _slots;
    };
}

TEST_CASE("VtableHook: a hook takes one slot and calls on to what it held")
{
    const Vtable vtable(&first, &second);
    s_original = nullptr;

    REQUIRE(common::writeVtableHook(vtable.address(), 1, &hook, s_original, "Test hook"));
    CHECK(s_original == &second);
    CHECK(vtable.call(0, 0) == 1);
    CHECK(vtable.call(1, 0) == 102);
    CHECK(vtable.isReadOnly());
}

TEST_CASE("VtableHook: a later hook chains onto the one in the slot")
{
    const Vtable vtable(&first, &second);
    s_original = nullptr;
    s_laterOriginal = nullptr;

    REQUIRE(common::writeVtableHook(vtable.address(), 0, &hook, s_original, "Test hook"));
    REQUIRE(common::writeVtableHook(vtable.address(), 0, &laterHook, s_laterOriginal, "Later hook"));
    CHECK(s_laterOriginal == &hook);
    CHECK(vtable.call(0, 0) == 1101);
}

TEST_CASE("VtableHook: the same hook written again never calls itself")
{
    const Vtable vtable(&first, &second);
    s_original = nullptr;

    REQUIRE(common::writeVtableHook(vtable.address(), 0, &hook, s_original, "Test hook"));
    CHECK(common::writeVtableHook(vtable.address(), 0, &hook, s_original, "Test hook"));
    CHECK(s_original == &first);
    CHECK(vtable.call(0, 0) == 101);

    // in the slot, and the caller has not kept what it calls on to
    Fn lost = nullptr;
    CHECK_FALSE(common::writeVtableHook(vtable.address(), 0, &hook, lost, "Test hook"));
    CHECK(lost == nullptr);
}

TEST_CASE("VtableHook: no vtable, or an empty slot, is left alone")
{
    const Vtable vtable(&first, nullptr);
    s_original = nullptr;

    CHECK_FALSE(common::writeVtableHook(0, 0, &hook, s_original, "Test hook"));
    CHECK_FALSE(common::writeVtableHook(vtable.address(), 1, &hook, s_original, "Test hook"));
    CHECK(s_original == nullptr);
}

TEST_CASE("VtableHook: an object's vtable is the pointer at its start")
{
    const Vtable vtable(&first, &second);
    const std::array<std::uintptr_t, 2> object{ vtable.address(), 7 };

    CHECK(common::vtableOf(object.data()) == vtable.address());
    CHECK(common::vtableOf(nullptr) == 0);
}
