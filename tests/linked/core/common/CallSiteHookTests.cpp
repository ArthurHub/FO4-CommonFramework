#include <catch2/catch_test_macros.hpp>

#include <array>
#include <atomic>
#include <cstring>
#include <thread>

#include <windows.h>

#include "core/common/CallSiteHook.h"

using namespace f4cf;

namespace
{
    using Fn = int (*)(int);

    // what a page starts with: the called function, returning its argument plus 1, and what calls it, returning the same
    constexpr std::array<std::uint8_t, 4> FUNCTION{ 0x8D, 0x41, 0x01, 0xC3 }; // lea eax, [rcx+1]; ret
    constexpr std::size_t CALLER_AT = 0x10;
    constexpr std::size_t CALL_AT = CALLER_AT + 4;
    constexpr std::array<std::uint8_t, 14> CALLER{
        0x48,
        0x83,
        0xEC,
        0x28, // sub rsp, 28h
        0xE8,
        0xE7,
        0xFF,
        0xFF,
        0xFF, // call FUNCTION
        0x48,
        0x83,
        0xC4,
        0x28, // add rsp, 28h
        0xC3 // ret
    };
    constexpr std::size_t TRAMPOLINE_AT = 0x100;

    /**
     * A page of code with a call to hook, and the mod's trampoline on it, of the size given.
     */
    class CodePage
    {
    public:
        explicit CodePage(const std::size_t trampolineSize = 64)
            : _page(static_cast<std::uint8_t*>(VirtualAlloc(nullptr, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE)))
        {
            REQUIRE(_page);
            std::memcpy(_page, FUNCTION.data(), FUNCTION.size());
            std::memcpy(_page + CALLER_AT, CALLER.data(), CALLER.size());
            F4SE::GetTrampoline().set_trampoline(_page + TRAMPOLINE_AT, trampolineSize);
        }

        ~CodePage()
        {
            F4SE::GetTrampoline().set_trampoline(nullptr, 0);
            VirtualFree(_page, 0, MEM_RELEASE);
        }

        CodePage(const CodePage&) = delete;
        CodePage& operator=(const CodePage&) = delete;

        std::uintptr_t function() const
        {
            return reinterpret_cast<std::uintptr_t>(_page);
        }

        std::uintptr_t call() const
        {
            return reinterpret_cast<std::uintptr_t>(_page + CALL_AT);
        }

        int run(const int value) const
        {
            return reinterpret_cast<Fn>(_page + CALLER_AT)(value);
        }

    private:
        std::uint8_t* _page;
    };

    Fn s_original = nullptr;
    std::atomic<int> s_callsWithoutOriginal = 0;

    int hook(const int value)
    {
        if (!s_original) {
            ++s_callsWithoutOriginal;
            return 0;
        }
        return s_original(value) + 100;
    }
}

TEST_CASE("CallSiteHook: a call goes to the hook, which calls on to the function")
{
    const CodePage page;
    s_original = nullptr;
    REQUIRE(page.run(1) == 2);

    REQUIRE(common::writeCallHook(page.call(), page.function(), &hook, s_original, "Test hook", FUNCTION));
    CHECK(reinterpret_cast<std::uintptr_t>(s_original) == page.function());
    CHECK(page.run(1) == 102);
}

TEST_CASE("CallSiteHook: nothing is written, and the original is left alone, where a check fails")
{
    s_original = nullptr;

    SECTION("the function starts otherwise")
    {
        const CodePage page;
        constexpr std::array<std::uint8_t, 2> OTHER{ 0x90, 0x90 };
        CHECK_FALSE(common::writeCallHook(page.call(), page.function(), &hook, s_original, "Test hook", OTHER));
        CHECK(page.run(1) == 2);
    }
    SECTION("there is no call at the site")
    {
        const CodePage page;
        CHECK_FALSE(common::writeCallHook(page.call() + 5, page.function(), &hook, s_original, "Test hook"));
        CHECK(page.run(1) == 2);
    }
    SECTION("the game lacks the call")
    {
        CHECK_FALSE(common::writeCallHook(0, 0, &hook, s_original, "Test hook"));
    }
    SECTION("the trampoline has no room")
    {
        const CodePage page(8);
        CHECK_FALSE(common::writeCallHook(page.call(), page.function(), &hook, s_original, "Test hook"));
        CHECK(page.run(1) == 2);
    }
    CHECK(s_original == nullptr);
}

TEST_CASE("CallSiteHook: a thread that runs the call as it is hooked always finds the original")
{
    s_callsWithoutOriginal = 0;
    int wrong = 0;
    for (int round = 0; round < 200; ++round) {
        const CodePage page;
        s_original = nullptr;
        std::atomic<bool> running = false;
        std::atomic<bool> stop = false;
        int wrongHere = 0;
        std::thread caller([&] {
            while (!stop) {
                const int result = page.run(1);
                wrongHere += result != 2 && result != 102;
                running = true;
            }
        });
        while (!running) {
            std::this_thread::yield();
        }
        const bool written = common::writeCallHook(page.call(), page.function(), &hook, s_original, "Test hook", FUNCTION);
        const int after = page.run(1);
        stop = true;
        caller.join();
        wrong += wrongHere;
        REQUIRE(written);
        REQUIRE(after == 102);
    }
    CHECK(s_callsWithoutOriginal == 0);
    CHECK(wrong == 0);
}
