#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

#include "core/common/HookBytes.h"

using namespace f4cf::common;

namespace
{
    // HandleEntryPoint in Fallout4VR.exe 1.2.72, as the game maps it at the exe's image base
    constexpr std::uintptr_t START = 0x14054B7E0;

    // HandleEntryPoint's first 4 instructions, the same in VR and flat: mov rax, rsp, then rdx, r8 and r9 to the shadow
    // space
    constexpr std::array<std::uint8_t, 15> PROLOGUE{ 0x48, 0x8B, 0xC4, 0x48, 0x89, 0x50, 0x10, 0x4C, 0x89, 0x40, 0x18, 0x4C, 0x89, 0x48, 0x20 };

    /**
     * A function in memory with what comes before it, at a 16-aligned address as the game's are: the hooks' writes go
     * into it as they would into the game.
     */
    struct FakeFunction
    {
        static constexpr std::size_t AT = BEFORE_START_READ + 16;
        alignas(64) std::array<std::uint8_t, AT + 64> memory{};

        explicit FakeFunction(const std::uint8_t paddingByte = 0xCC)
        {
            std::ranges::fill(memory, 0x90);
            std::fill_n(memory.begin() + AT - BEFORE_START_READ, BEFORE_START_READ, paddingByte);
            std::ranges::copy(PROLOGUE, memory.begin() + AT);
        }

        std::uintptr_t function() const
        {
            return reinterpret_cast<std::uintptr_t>(memory.data() + AT);
        }

        FunctionStartBytes bytes() const
        {
            return { .function = function(),
                .before = std::span<const std::uint8_t>(memory.data() + AT - BEFORE_START_READ, BEFORE_START_READ),
                .start = std::span<const std::uint8_t>(memory.data() + AT, START_READ + 2) };
        }

        void write(const std::vector<PatchWrite>& writes)
        {
            for (const auto& write : writes) {
                std::ranges::copy(write.bytes, memory.begin() + static_cast<std::ptrdiff_t>(write.address - reinterpret_cast<std::uintptr_t>(memory.data())));
            }
        }

        void writeAt(const std::size_t offsetFromFunction, const std::vector<std::uint8_t>& bytes)
        {
            std::ranges::copy(bytes, memory.begin() + static_cast<std::ptrdiff_t>(AT + offsetFromFunction));
        }

        /**
         * Hooks the function as a framework hook does, its jump to `jumpTo`, and returns what it wrote.
         */
        std::vector<PatchWrite> hook(const std::uintptr_t jumpTo)
        {
            const auto plan = planFunctionStartHook(bytes(), PROLOGUE);
            const auto writes = functionStartWrites(plan, jumpTo);
            REQUIRE(writes);
            write(*writes);
            return *writes;
        }
    };

    std::vector<std::uint8_t> longJumpBytes(const std::uintptr_t from, const std::uintptr_t to)
    {
        const auto jump = longJump(from, to);
        REQUIRE(jump);
        return { jump->begin(), jump->end() };
    }

    std::vector<std::uint8_t> offsetBytes(const std::int32_t offset)
    {
        std::vector<std::uint8_t> bytes(4);
        std::memcpy(bytes.data(), &offset, sizeof(offset));
        return bytes;
    }

    // a hook's stub in a trampoline near the game, in reach of a long jump
    constexpr std::uintptr_t STUB_OFFSET = 0x10000;
}

TEST_CASE("HookBytes: the short jump over a function's start lands on the long jump in its padding")
{
    const auto bytes = shortJumpBack(HOT_PATCH_PADDING);
    REQUIRE(bytes);
    CHECK(*bytes == std::array<std::uint8_t, 2>{ 0xEB, 0xF9 });
    // the offset counts from the byte after the short jump
    const auto landing = static_cast<std::int64_t>(START + SHORT_JUMP_SIZE) + static_cast<std::int8_t>((*bytes)[1]);
    CHECK(landing == static_cast<std::int64_t>(START - HOT_PATCH_PADDING));
    // the long jump fills the padding to the start, so 5 bytes of int3 are all it needs
    CHECK(HOT_PATCH_PADDING == LONG_JUMP_SIZE);
}

TEST_CASE("HookBytes: a short jump goes back as far as its 8-bit offset, and never to a long jump over the start")
{
    // flat 1.10.984 and 1.11.240's filler, 0x69 before HandleEntryPoint
    CHECK(shortJumpBack(0x69) == std::array<std::uint8_t, 2>{ 0xEB, 0x95 });
    CHECK(shortJumpBack(MAX_PADDING_BACK) == std::array<std::uint8_t, 2>{ 0xEB, 0x80 });
    CHECK_FALSE(shortJumpBack(MAX_PADDING_BACK + 1));
    CHECK_FALSE(shortJumpBack(HOT_PATCH_PADDING - 1));
    CHECK_FALSE(shortJumpBack(0));
}

TEST_CASE("HookBytes: a long jump counts its offset from the byte after it")
{
    const auto from = START - HOT_PATCH_PADDING;
    const auto forward = longJump(from, from + LONG_JUMP_SIZE + 0x1234);
    REQUIRE(forward);
    CHECK(*forward == std::array<std::uint8_t, 5>{ 0xE9, 0x34, 0x12, 0x00, 0x00 });

    const auto back = longJump(from, from + LONG_JUMP_SIZE - 0x10);
    REQUIRE(back);
    CHECK(*back == std::array<std::uint8_t, 5>{ 0xE9, 0xF0, 0xFF, 0xFF, 0xFF });
}

TEST_CASE("HookBytes: a long jump past the 32-bit offset's reach is none")
{
    const auto from = START - HOT_PATCH_PADDING;
    CHECK_FALSE(longJump(from, from + LONG_JUMP_SIZE + 0x80000000ull));
    CHECK(longJump(from, from + LONG_JUMP_SIZE + 0x7FFFFFFFull));
    CHECK(longJump(from, from + LONG_JUMP_SIZE - 0x80000000ull));
    CHECK_FALSE(longJump(from, from + LONG_JUMP_SIZE - 0x80000001ull));
}

TEST_CASE("HookBytes: an absolute jump reads its address right after it")
{
    const auto bytes = absoluteJump(0x00007FF812345678ull);
    CHECK(bytes == std::array<std::uint8_t, 14>{ 0xFF, 0x25, 0, 0, 0, 0, 0x78, 0x56, 0x34, 0x12, 0xF8, 0x7F, 0, 0 });
}

TEST_CASE("HookBytes: a thunk runs the copied instructions then jumps back past them")
{
    const auto bytes = thunk(PROLOGUE, START + PROLOGUE.size());
    REQUIRE(bytes.size() == PROLOGUE.size() + ABSOLUTE_JUMP_SIZE);
    CHECK(std::ranges::equal(std::span(bytes).first(PROLOGUE.size()), PROLOGUE));
    CHECK(std::ranges::equal(std::span(bytes).subspan(PROLOGUE.size()), absoluteJump(START + PROLOGUE.size())));
}

TEST_CASE("HookBytes: a store is atomic only naturally aligned and of a machine size")
{
    CHECK(isAtomicStore(START, 2));
    CHECK(isAtomicStore(START + 2, 2));
    CHECK_FALSE(isAtomicStore(START + 1, 2));
    // 2 bytes at the last byte of a cache line would split across two
    CHECK_FALSE(isAtomicStore(START + 63, 2));
    CHECK(isAtomicStore(START + 1, 1));
    CHECK(isAtomicStore(START - 4, 4));
    CHECK_FALSE(isAtomicStore(START + 1, 4));
    CHECK(isAtomicStore(START, 8));
    CHECK_FALSE(isAtomicStore(START + 4, 8));
    CHECK_FALSE(isAtomicStore(START, 3));
    CHECK_FALSE(isAtomicStore(START, 16));
    CHECK_FALSE(isAtomicStore(START, 0));
}

TEST_CASE("HookBytes: an untouched function with int3 padding takes a hot patch, safe while the game runs")
{
    FakeFunction game;
    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(plan.state == FunctionStartState::Untouched);
    CHECK(plan.form == FunctionStartForm::HotPatch);
    CHECK(plan.whileRunning);

    const auto stub = game.function() + STUB_OFFSET;
    const auto writes = functionStartWrites(plan, stub);
    REQUIRE(writes);
    REQUIRE(writes->size() == 2);
    // first the long jump into the padding, which no thread runs, as a plain write
    CHECK((*writes)[0].address == game.function() - HOT_PATCH_PADDING);
    CHECK((*writes)[0].bytes == longJumpBytes(game.function() - HOT_PATCH_PADDING, stub));
    CHECK_FALSE((*writes)[0].atomic);
    // then the short jump over the start, one atomic store
    CHECK((*writes)[1].address == game.function());
    CHECK((*writes)[1].bytes == std::vector<std::uint8_t>{ 0xEB, 0xF9 });
    CHECK((*writes)[1].atomic);
}

TEST_CASE("HookBytes: a function whose padding is further back takes a hot patch there, and another chains onto it")
{
    constexpr std::size_t BACK = 0x69;
    FakeFunction game(0x90);
    std::fill_n(game.memory.begin() + FakeFunction::AT - BACK, 9, std::uint8_t{ 0xCC });
    game.memory[FakeFunction::AT - 1] = 0xCC;
    // the padding right before the start is too short, so without the distance it is a long jump at game load
    CHECK(planFunctionStartHook(game.bytes(), PROLOGUE).form == FunctionStartForm::LongJump);

    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE, BACK);
    CHECK(plan.form == FunctionStartForm::HotPatch);
    CHECK(plan.whileRunning);
    const auto stub = game.function() + STUB_OFFSET;
    const auto writes = functionStartWrites(plan, stub);
    REQUIRE(writes);
    REQUIRE(writes->size() == 2);
    CHECK((*writes)[0].address == game.function() - BACK);
    CHECK((*writes)[0].bytes == longJumpBytes(game.function() - BACK, stub));
    CHECK((*writes)[1].bytes == std::vector<std::uint8_t>{ 0xEB, 0x95 });
    CHECK((*writes)[1].atomic);
    game.write(*writes);
    CHECK(placeOfHook(game.bytes(), *writes, PROLOGUE) == HookPlace::InPlace);

    // the next hook follows the short jump, whatever distance it knows, and its write is one atomic store
    const auto next = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(next.state == FunctionStartState::AlreadyHooked);
    CHECK(next.target == stub);
    CHECK(next.whileRunning);
}

TEST_CASE("HookBytes: padding out of a short jump's reach, or not int3, is no hot patch")
{
    FakeFunction game;
    CHECK(planFunctionStartHook(game.bytes(), PROLOGUE, MAX_PADDING_BACK).form == FunctionStartForm::HotPatch);
    CHECK(planFunctionStartHook(game.bytes(), PROLOGUE, MAX_PADDING_BACK + 1).form == FunctionStartForm::LongJump);
    CHECK(planFunctionStartHook(game.bytes(), PROLOGUE, 0).form == FunctionStartForm::LongJump);
    game.memory[FakeFunction::AT - 0x69 + 4] = 0x90;
    CHECK(planFunctionStartHook(game.bytes(), PROLOGUE, 0x69).form == FunctionStartForm::LongJump);
}

TEST_CASE("HookBytes: an untouched function without the padding takes a long jump, only at game load")
{
    FakeFunction game(0x00);
    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(plan.state == FunctionStartState::Untouched);
    CHECK(plan.form == FunctionStartForm::LongJump);
    CHECK_FALSE(plan.whileRunning);

    const auto stub = game.function() + STUB_OFFSET;
    const auto writes = functionStartWrites(plan, stub);
    REQUIRE(writes);
    REQUIRE(writes->size() == 1);
    CHECK((*writes)[0].address == game.function());
    CHECK((*writes)[0].bytes == longJumpBytes(game.function(), stub));
    CHECK_FALSE((*writes)[0].atomic);
}

TEST_CASE("HookBytes: a start not 2-aligned takes no hot patch, its short jump being no atomic store")
{
    FakeFunction game;
    // the same bytes read as if the function were one byte further on
    auto bytes = game.bytes();
    std::array<std::uint8_t, BEFORE_START_READ> before{};
    std::ranges::fill(before, 0xCC);
    bytes.before = before;
    bytes.function += 1;
    const auto plan = planFunctionStartHook(bytes, PROLOGUE);
    CHECK(plan.state == FunctionStartState::Untouched);
    CHECK(plan.form == FunctionStartForm::LongJump);
}

TEST_CASE("HookBytes: a hook chains onto another plugin's long jump at the start, only at game load")
{
    FakeFunction game(0x00);
    const auto other = game.function() + 0x20000;
    // F4SE's write_branch<5>: a long jump over the start to the other plugin's stub
    game.writeAt(0, longJumpBytes(game.function(), other));

    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(plan.state == FunctionStartState::AlreadyHooked);
    CHECK(plan.form == FunctionStartForm::LongJump);
    CHECK(plan.target == other);
    CHECK(plan.offsetAt == game.function() + 1);
    // the offset after E9 at a 16-aligned start is not 4-aligned
    CHECK_FALSE(plan.whileRunning);

    const auto stub = game.function() + STUB_OFFSET;
    const auto writes = functionStartWrites(plan, stub);
    REQUIRE(writes);
    REQUIRE(writes->size() == 1);
    CHECK((*writes)[0].address == game.function() + 1);
    CHECK_FALSE((*writes)[0].atomic);
    game.write(*writes);

    // the form is kept: a long jump at the start, now to this hook, which calls on to the other
    const auto after = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(after.form == FunctionStartForm::LongJump);
    CHECK(after.target == stub);
}

TEST_CASE("HookBytes: a hook chains onto another plugin's absolute jump, through an address of its own")
{
    FakeFunction game(0x00);
    const std::uintptr_t other = 0x00007FF812345678ull;
    const auto jump = absoluteJump(other);
    game.writeAt(0, { jump.begin(), jump.end() });

    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(plan.state == FunctionStartState::AlreadyHooked);
    CHECK(plan.form == FunctionStartForm::IndirectJump);
    CHECK(plan.addressAt == game.function() + INDIRECT_JUMP_SIZE);
    CHECK(plan.target == other);
    CHECK(plan.offsetAt == game.function() + 2);
    CHECK_FALSE(plan.whileRunning);

    // the hook's address sits in its trampoline: only the 4-byte displacement changes, the jump keeps its 6 bytes
    const auto slot = game.function() + STUB_OFFSET;
    const auto writes = functionStartWrites(plan, slot);
    REQUIRE(writes);
    REQUIRE(writes->size() == 1);
    CHECK((*writes)[0].address == game.function() + 2);
    CHECK((*writes)[0].bytes == offsetBytes(static_cast<std::int32_t>(STUB_OFFSET - INDIRECT_JUMP_SIZE)));
    game.write(*writes);

    const auto after = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(after.form == FunctionStartForm::IndirectJump);
    CHECK(after.addressAt == slot);
    // outside the bytes read: the game side reads the address there
    CHECK(after.target == 0);
}

TEST_CASE("HookBytes: an indirect jump through an address elsewhere is read where it points")
{
    FakeFunction game(0x00);
    game.writeAt(0, { 0xFF, 0x25, 0x00, 0x10, 0x00, 0x00 });
    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(plan.state == FunctionStartState::AlreadyHooked);
    CHECK(plan.form == FunctionStartForm::IndirectJump);
    CHECK(plan.addressAt == game.function() + INDIRECT_JUMP_SIZE + 0x1000);
    CHECK(plan.target == 0);
}

TEST_CASE("HookBytes: a hook chains onto another plugin's hot patch by its padding's offset alone, safe while the game runs")
{
    FakeFunction game;
    const auto other = game.function() + 0x20000;
    game.writeAt(0, { 0xEB, 0xF9 });
    // the long jump at the start minus 5
    std::ranges::copy(longJumpBytes(game.function() - 5, other), game.memory.begin() + FakeFunction::AT - 5);

    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(plan.state == FunctionStartState::AlreadyHooked);
    CHECK(plan.form == FunctionStartForm::HotPatch);
    CHECK(plan.target == other);
    CHECK(plan.offsetAt == game.function() - 4);
    // the offset ends at the 16-aligned start, so it is 4-aligned: one atomic store
    CHECK(plan.whileRunning);

    const auto stub = game.function() + STUB_OFFSET;
    const auto writes = functionStartWrites(plan, stub);
    REQUIRE(writes);
    REQUIRE(writes->size() == 1);
    CHECK((*writes)[0].address == game.function() - 4);
    CHECK((*writes)[0].atomic);
    CHECK((*writes)[0].bytes == offsetBytes(static_cast<std::int32_t>(STUB_OFFSET)));
    game.write(*writes);

    // the start's short jump and the long jump's opcode are as they were
    CHECK(game.memory[FakeFunction::AT] == 0xEB);
    CHECK(game.memory[FakeFunction::AT + 1] == 0xF9);
    CHECK(game.memory[FakeFunction::AT - 5] == 0xE9);
    CHECK(planFunctionStartHook(game.bytes(), PROLOGUE).target == stub);
}

TEST_CASE("HookBytes: a hot patch's short jump landing further back in the padding is followed")
{
    FakeFunction game;
    const auto other = game.function() + 0x20000;
    // EB F4: back to the start minus 10
    game.writeAt(0, { 0xEB, 0xF4 });
    std::ranges::copy(longJumpBytes(game.function() - 10, other), game.memory.begin() + FakeFunction::AT - 10);
    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(plan.form == FunctionStartForm::HotPatch);
    CHECK(plan.target == other);
    CHECK(plan.offsetAt == game.function() - 9);
    CHECK_FALSE(plan.whileRunning);
}

TEST_CASE("HookBytes: a hot patch's short jump at its full reach back is followed")
{
    FakeFunction game;
    const auto other = game.function() + 0x20000;
    // EB 95: back to the start minus 0x69, filler between two earlier functions
    game.writeAt(0, { 0xEB, 0x95 });
    std::ranges::copy(longJumpBytes(game.function() - 0x69, other), game.memory.begin() + FakeFunction::AT - 0x69);
    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK(plan.form == FunctionStartForm::HotPatch);
    CHECK(plan.target == other);
    CHECK(plan.offsetAt == game.function() - 0x68);
}

TEST_CASE("HookBytes: a start neither untouched nor a jump is refused")
{
    SECTION("other instructions")
    {
        FakeFunction game;
        game.writeAt(0, { 0x40, 0x53, 0x48, 0x83, 0xEC, 0x20 });
        const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
        CHECK(plan.state == FunctionStartState::Invalid);
        CHECK(plan.problem.starts_with("neither the expected instructions nor a jump: 40 53 48 83 EC 20"));
        CHECK_FALSE(functionStartWrites(plan, game.function() + STUB_OFFSET));
    }
    SECTION("a short jump to int3")
    {
        FakeFunction game;
        game.writeAt(0, { 0xEB, 0xF9 });
        const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
        CHECK(plan.state == FunctionStartState::Invalid);
        CHECK(plan.problem.starts_with("a short jump to no long jump"));
    }
    SECTION("a short jump forward")
    {
        FakeFunction game;
        game.writeAt(0, { 0xEB, 0x10 });
        CHECK(planFunctionStartHook(game.bytes(), PROLOGUE).state == FunctionStartState::Invalid);
    }
    SECTION("a prologue shorter than a long jump")
    {
        FakeFunction game;
        const auto plan = planFunctionStartHook(game.bytes(), std::span(PROLOGUE).first(3));
        CHECK(plan.state == FunctionStartState::Invalid);
    }
}

TEST_CASE("HookBytes: a jump out of reach is no write")
{
    FakeFunction game;
    const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
    CHECK_FALSE(functionStartWrites(plan, game.function() + 0x100000000ull));
}

TEST_CASE("HookBytes: a second framework hook chains onto a first")
{
    SECTION("over a hot patch")
    {
        FakeFunction game;
        const auto first = game.function() + STUB_OFFSET;
        const auto firstWrites = game.hook(first);
        CHECK(placeOfHook(game.bytes(), firstWrites, PROLOGUE) == HookPlace::InPlace);

        const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
        CHECK(plan.state == FunctionStartState::AlreadyHooked);
        CHECK(plan.form == FunctionStartForm::HotPatch);
        CHECK(plan.target == first);
        CHECK(plan.whileRunning);

        const auto second = game.function() + 2 * STUB_OFFSET;
        const auto secondWrites = game.hook(second);
        CHECK(planFunctionStartHook(game.bytes(), PROLOGUE).target == second);
        CHECK(placeOfHook(game.bytes(), secondWrites, PROLOGUE) == HookPlace::InPlace);
        // the first runs where the second calls on: covered, not gone
        CHECK(placeOfHook(game.bytes(), firstWrites, PROLOGUE) == HookPlace::Covered);

        // and a third onto the second
        const auto third = game.function() + 3 * STUB_OFFSET;
        game.hook(third);
        CHECK(planFunctionStartHook(game.bytes(), PROLOGUE).target == third);
        CHECK(placeOfHook(game.bytes(), secondWrites, PROLOGUE) == HookPlace::Covered);
    }
    SECTION("over a long jump")
    {
        FakeFunction game(0x00);
        const auto first = game.function() + STUB_OFFSET;
        const auto firstWrites = game.hook(first);
        const auto plan = planFunctionStartHook(game.bytes(), PROLOGUE);
        CHECK(plan.form == FunctionStartForm::LongJump);
        CHECK(plan.target == first);

        const auto second = game.function() + 2 * STUB_OFFSET;
        game.hook(second);
        CHECK(planFunctionStartHook(game.bytes(), PROLOGUE).target == second);
        CHECK(placeOfHook(game.bytes(), firstWrites, PROLOGUE) == HookPlace::Covered);
    }
}

TEST_CASE("HookBytes: a hook whose start was put back is gone")
{
    FakeFunction game;
    const auto writes = game.hook(game.function() + STUB_OFFSET);
    game.writeAt(0, { PROLOGUE[0], PROLOGUE[1] });
    CHECK(placeOfHook(game.bytes(), writes, PROLOGUE) == HookPlace::Gone);

    // or overwritten with what no hook chains onto
    game.writeAt(0, { 0xC3, 0xCC });
    CHECK(placeOfHook(game.bytes(), writes, PROLOGUE) == HookPlace::Gone);
}
