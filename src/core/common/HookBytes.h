#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

// Plain std: no PCH, F4SE or CommonLibF4, so the unit tests compile it by itself.

// The bytes of a hook on a function's start: the jumps it writes, the jumps another plugin's hook leaves there, and the
// writes that put a hook in or chain one onto another. FunctionStartHook reads the game's bytes and writes them.
namespace f4cf::common
{
    // a long jump, E9 and a 32-bit offset from the instruction after it
    inline constexpr std::size_t LONG_JUMP_SIZE = 5;
    // a short jump, EB and an 8-bit offset
    inline constexpr std::size_t SHORT_JUMP_SIZE = 2;
    // jmp qword ptr [rip+disp32], FF 25 and the 32-bit offset of the address it jumps to
    inline constexpr std::size_t INDIRECT_JUMP_SIZE = 6;
    // jmp qword ptr [rip+0], then the absolute address
    inline constexpr std::size_t ABSOLUTE_JUMP_SIZE = 14;
    // the int3 bytes a hot patch needs before a function: the long jump goes there, right before the start or further back
    inline constexpr std::size_t HOT_PATCH_PADDING = LONG_JUMP_SIZE;
    // how far before a function's start the padding can begin: as far as a short jump at the start reaches
    inline constexpr std::size_t MAX_PADDING_BACK = 126;
    // the bytes before a function's start read for a hot patch: a short jump at the start lands at most 126 bytes back,
    // where a hot patch puts its long jump in alignment filler further back than right before the start
    inline constexpr std::size_t BEFORE_START_READ = 128;
    // the bytes from a function's start read, at least: an absolute jump with its address
    inline constexpr std::size_t START_READ = ABSOLUTE_JUMP_SIZE;

    /**
     * What a function's start holds before a hook patches it.
     */
    enum class FunctionStartState : std::uint8_t
    {
        // neither the expected instructions nor a jump a hook chains onto; nothing may be written
        Invalid,
        // the game's own instructions, as expected
        Untouched,
        // another hook's jump, which a new hook chains onto
        AlreadyHooked,
    };

    /**
     * The jump on a function's start: the one a hook writes on an untouched function, or the one it found and chains
     * onto, keeping its form so a hook after it chains the same way.
     */
    enum class FunctionStartForm : std::uint8_t
    {
        None,
        // a short jump at the start (EB) back to a long jump in the int3 padding before it (E9), Windows' hot patch
        HotPatch,
        // a long jump at the start (E9 rel32), as F4SE's write_branch<5> leaves it
        LongJump,
        // an indirect jump at the start (FF 25 disp32) through an address in memory, right after it or elsewhere
        IndirectJump,
    };

    /**
     * Where a hook written on a function's start stands now.
     */
    enum class HookPlace : std::uint8_t
    {
        // the jump written is there as written
        InPlace,
        // another hook's jump went over it, in a form a hook chains with: the hook runs where that hook calls on
        Covered,
        // the start is no jump anymore, or one in no form a hook chains with: the hook no longer runs
        Gone,
    };

    /**
     * The bytes around a function's start as read from the game.
     */
    struct FunctionStartBytes
    {
        std::uintptr_t function = 0;
        // the bytes right before the start, the last one at function - 1 (BEFORE_START_READ of them)
        std::span<const std::uint8_t> before;
        // the bytes from the start, at least the prologue's and START_READ
        std::span<const std::uint8_t> start;
    };

    /**
     * Bytes to write at an address. An atomic write is one naturally aligned store of 2 or 4 bytes, seen whole by every
     * thread; a write that is not touches only bytes no thread runs, or is made at game load.
     */
    struct PatchWrite
    {
        std::uintptr_t address = 0;
        std::vector<std::uint8_t> bytes;
        bool atomic = false;
    };

    /**
     * How a hook goes on a function's start, read from its bytes: what is there, the form the hook takes, and for another
     * hook's jump, where it lands and the 4-byte offset a chain rewrites.
     */
    struct FunctionStartPlan
    {
        FunctionStartState state = FunctionStartState::Invalid;
        FunctionStartForm form = FunctionStartForm::None;
        std::uintptr_t function = 0;
        // Untouched, HotPatch: where the long jump goes, the padding's first byte
        std::uintptr_t paddingAt = 0;
        // AlreadyHooked: where its jump lands; 0 for an indirect jump whose address is outside the bytes read
        std::uintptr_t target = 0;
        // IndirectJump: where the address it jumps to is
        std::uintptr_t addressAt = 0;
        // AlreadyHooked: the jump's 4-byte offset, counted from the byte after it
        std::uintptr_t offsetAt = 0;
        // whether the writes are safe while other threads run the function
        bool whileRunning = false;
        // Invalid: what was found, for a log
        std::string problem;
    };

    std::optional<std::array<std::uint8_t, SHORT_JUMP_SIZE>> shortJumpBack(std::size_t back);
    std::optional<std::array<std::uint8_t, LONG_JUMP_SIZE>> longJump(std::uintptr_t from, std::uintptr_t to);
    std::array<std::uint8_t, ABSOLUTE_JUMP_SIZE> absoluteJump(std::uintptr_t to);
    std::vector<std::uint8_t> thunk(std::span<const std::uint8_t> copied, std::uintptr_t back);
    bool isAtomicStore(std::uintptr_t address, std::size_t size);
    std::string hexBytes(std::span<const std::uint8_t> bytes);

    FunctionStartPlan planFunctionStartHook(const FunctionStartBytes& bytes, std::span<const std::uint8_t> prologue, std::size_t paddingBack = HOT_PATCH_PADDING);
    std::optional<std::vector<PatchWrite>> functionStartWrites(const FunctionStartPlan& plan, std::uintptr_t jumpTo);
    HookPlace placeOfHook(const FunctionStartBytes& now, std::span<const PatchWrite> written, std::span<const std::uint8_t> prologue);
}
